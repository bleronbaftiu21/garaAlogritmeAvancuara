"""Street Cleaning - zgjidhja për garën. Një skedar i vetëm, vetëm Python standard.

    python gara.py instancat --out results_final

SI PUNON
  1. Preprocessing. Dy Dijkstra nga depoja: sa larg është çdo kryqëzim dhe sa zgjat
     kthimi. Çdo rrugë i caktohet kamionit më të vogël që e pastron, që të mos ketë
     ujë të humbur. Rrugët opsionale merren vetëm nëse i rrisin pikët.
  2. Greedy me look-ahead: një tur i përbashkët nëpër të gjitha rrugët. Para se ta
     zgjedhë një rrugë, algoritmi shikon përpara:
       a) a arrihet kthimi në depo brenda kohës T;
       b) a mbetet diçka e papastër pas saj. Rrugicat pa vazhdim merren të parat,
          që të mos kthehemi veçmas për to;
       c) nëse këtu s'ka më rrugë të papastra, Dijkstra gjen më të afërtën. Nëse
          s'ka asnjë afër, vazhdohet te rruga më e largët nga depoja.
  3. Divide and conquer sipas kamionëve. Turi ndahet në tri probleme të pavarura:
     S, M dhe L. Nëse ka kohë të mjaftueshme, secili kamion e ndjek të njëjtin
     tur, por i kapërcen xhirot ku s'ka asnjë rrugë për të. Nëse koha T është e
     shkurtër, secili lloj e bën turin e vet me hapin 2.
  4. Kontrolli. Zgjidhja lexohet prapë nga skedari dhe verifikohet me rregullat e
     problemit, pa përdorur asgjë nga hapat 1-3.

  Nëse çdo rrugë e dobishme është pastruar nga kamioni më i vogël i përshtatshëm,
  pikët janë të barabarta me kufirin e sipërm: s'ekziston zgjidhje më e mirë.

KOMPLEKSITETI (N kryqëzime, M rrugë): POLINOMIAL
  Preprocessing O(M log N). Turi bën më së shumti M kërkime, secili O(M log N), pra
  O(M^2 log N) në rastin më të keq. Plani i parë i ndal kërkimet pas REACH
  kryqëzimesh, prandaj në praktikë koha rritet pothuajse linearisht. Ndarja sipas
  kamionëve është lineare. Provohen më së shumti 7 plane, pra një numër konstant.

PA RASTËSI
  S'ka numra të rastit dhe s'ka limit kohe. E njëjta hyrje jep gjithmonë të njëjtën
  dalje.
"""

import argparse
import csv
import gc
import sys
import time
from heapq import heappop, heappush
from math import fsum
from pathlib import Path

CAPACITY = {"S": 10, "M": 20, "L": 30}
INF = 1 << 60
REACH = 1000        # sa kryqëzime shikon një kërkim para se të heqë dorë


# ------------------------------------------------------------ 1. preprocessing

class City:
    def __init__(self, path):
        with open(path, encoding="utf-8-sig") as source:
            data = source.read().split()
        self.n, self.m, self.T, count, self.depot = map(int, data[:5])
        self.alpha = float(data[5])
        start = 6
        if len(data) == 6 + 2 * self.n + 7 * self.m + count:
            start += 2 * self.n             # formati me koordinata
        end = start + 7 * self.m
        if len(data) != end + count:
            raise ValueError("formati i instancës nuk është i saktë")

        def column(k):
            return list(map(int, data[start + k:end:7]))

        self.a, self.b = column(0), column(1)
        self.both = [x == "2" for x in data[start + 2:end:7]]
        self.time, self.length = column(3), column(4)
        self.kind = data[start + 5:end:7]
        self.need = column(6)
        self.trucks = [CAPACITY[x] for x in data[end:]]
        self.classes = sorted(set(self.trucks))

    def prepare(self):
        n, m, T = self.n, self.m, self.T
        out = [[] for _ in range(n)]
        into = [[] for _ in range(n)]
        for j, (a, b, t, both) in enumerate(zip(self.a, self.b, self.time, self.both)):
            there, back = (t, b, j), (t, a, j)
            out[a].append(there)
            into[b].append(back)
            if both:
                out[b].append(back)
                into[a].append(there)
        for row in out:
            row.sort()                      # rruga më e shkurtër e para
        self.out = out
        self.go, self.go_prev = dijkstra(out, self.depot)       # depo -> kryqëzim
        self.home, self.home_next = dijkstra(into, self.depot)  # kryqëzim -> depo

        # Ndikimi i saktë i çdo rruge në pikë, me kamionin më të vogël që e pastron.
        eligible = [j for j in range(m) if self.kind[j] != "C"]
        total = sum(self.length[j] for j in eligible) or 1
        waste = sum((30 - self.need[j]) * self.length[j] for j in eligible) or 1
        truck = {r: next((q for q in self.classes if q >= r), 0) for r in set(self.need)}
        value = {r: self.alpha / total - (1 - self.alpha) * (truck[r] - r) / waste
                 for r in truck}            # pikë për metër
        go, home = self.go, self.home
        self.fit, self.trip = fit, trip = [0] * m, [INF] * m
        self.wanted = wanted = []
        self.impossible = []
        gains = [1 - self.alpha]
        for j in eligible:
            a, b, t, r = self.a[j], self.b[j], self.time[j], self.need[j]
            x = go[a] + t + home[b]
            if self.both[j]:
                x = min(x, go[b] + t + home[a])
            must = self.kind[j] == "M"
            if not truck[r] or x > T:
                if must:
                    self.impossible.append(j)
            elif must or value[r] > 0:
                fit[j], trip[j] = truck[r], x
                wanted.append(j)
                gains.append(value[r] * self.length[j])
        self.bound = fsum(gains)            # kufiri i sipërm i pikëve


def dijkstra(roads, source):
    """Koha më e shkurtër nga ``source`` dhe hapi i fundit (kryqëzimi, rruga)."""
    dist = [INF] * len(roads)
    prev = [None] * len(roads)
    dist[source] = 0
    heap = [(0, source)]
    while heap:
        d, u = heappop(heap)
        if d > dist[u]:
            continue
        for t, v, j in roads[u]:
            x = d + t
            if x < dist[v]:
                dist[v] = x
                prev[v] = (u, j)
                heappush(heap, (x, v))
    return dist, prev


# ------------------------------------------------------ 2. greedy me look-ahead

class Route:
    def __init__(self, depot):
        self.nodes = [depot]        # kryqëzimet me radhë
        self.roads = []             # rrugët me radhë
        self.cleaned = []           # ato që i pastron
        self.time = 0


def tour(city, streets, routes, reach, farthest):
    """I shton rrugët ``streets`` në turet ``routes``; kthen ato që s'u arritën."""
    T, depot, out = city.T, city.depot, city.out
    a, b, both, dur, trip = city.a, city.b, city.both, city.time, city.trip
    go, go_prev, home, home_next = city.go, city.go_prev, city.home, city.home_next
    todo = bytearray(city.m)
    dirty = [0] * city.n            # sa rrugë të papastra nisen nga kryqëzimi
    for j in streets:
        todo[j] = 1
        dirty[a[j]] += 1
        if both[j]:
            dirty[b[j]] += 1
    left = len(streets)
    far = sorted(streets, key=trip.__getitem__)     # më e largëta në fund
    dist, mark, prev, search = [0] * city.n, [0] * city.n, [None] * city.n, 0

    def clean(j):
        todo[j] = 0
        dirty[a[j]] -= 1
        if both[j]:
            dirty[b[j]] -= 1

    for route in routes:
        if not left:
            break
        nodes, roads, used = route.nodes, route.roads, route.time
        cleaned = route.cleaned
        at = nodes[-1]
        jump = farthest and not used
        while left:
            if jump:
                # Përmes deposë te rruga më e largët; të dy pjesët dihen nga hapi 1.
                jump = False
                while not todo[far[-1]]:
                    far.pop()
                j = far[-1]
                if used + home[at] + trip[j] > T:
                    break
                path = []
                while at != depot:
                    at, k = home_next[at]
                    path.append((at, k))
                x, y = a[j], b[j]
                if both[j] and go[y] + home[x] < go[x] + home[y]:
                    x = y
                back = []
                while x != depot:
                    u, k = go_prev[x]
                    back.append((x, k))
                    x = u
                path += reversed(back)
                for at, k in path:
                    nodes.append(at)
                    roads.append(k)
                    used += dur[k]
                    if todo[k]:
                        clean(k)
                        cleaned.append(k)
                        left -= 1
                continue

            budget = T - used
            pick = None
            if dirty[at]:
                for step in out[at]:
                    t, v, j = step
                    if todo[j] and t + home[v] <= budget:           # a) kthimi
                        if dirty[v] == both[j]:                     # b) pa vazhdim
                            pick = step
                            break
                        if pick is None:
                            pick = step
            if pick is not None:
                t, at, j = pick
                nodes.append(at)
                roads.append(j)
                cleaned.append(j)
                used += t
                left -= 1
                todo[j] = 0
                dirty[a[j]] -= 1
                if both[j]:
                    dirty[b[j]] -= 1
                continue

            # c) kryqëzimi më i afërt me një rrugë të papastër që arrihet me kohë
            search += 1
            mark[at] = search
            dist[at] = 0
            heap = [(0, at)]
            goal, seen = -1, 0
            while heap:
                d, u = heappop(heap)
                if d > dist[u]:
                    continue
                if dirty[u]:
                    for t, v, j in out[u]:
                        if todo[j] and d + t + home[v] <= budget:
                            goal = u
                            break
                    if goal >= 0:
                        break
                seen += 1
                if seen == reach:
                    jump = True             # asgjë afër
                    break
                for t, v, j in out[u]:
                    x = d + t
                    if (mark[v] != search or x < dist[v]) and x + home[v] <= budget:
                        mark[v] = search
                        dist[v] = x
                        prev[v] = (u, j)
                        heappush(heap, (x, v))
            if goal >= 0:
                used += d
                path = []
                x = goal
                while x != at:
                    u, k = prev[x]
                    path.append((x, k))
                    x = u
                for x, k in reversed(path):
                    nodes.append(x)
                    roads.append(k)
                at = goal
            elif not jump:
                break                       # s'ka më kohë: kamioni tjetër
        route.time = used
    return [j for j in streets if todo[j]] if left else []


def go_home(city, route):
    at = route.nodes[-1]
    while at != city.depot:
        at, j = city.home_next[at]
        route.nodes.append(at)
        route.roads.append(j)
        route.time += city.time[j]


# --------------------------------------------- 3. divide and conquer: S, M dhe L

def without_detours(route, mine, last):
    """Turi i një kamioni: pa xhirot e mbyllura ku s'ka rrugë për të (``mine``).

    Kur kamioni kthehet në një kryqëzim ku ka qenë dhe ndërkohë s'ka pastruar asgjë,
    pjesa ndërmjet hiqet. Çdo hap shtohet dhe hiqet më së shumti një herë.
    """
    nodes, cleaned, base = [route.nodes[0]], [], 0
    for v, j in zip(route.nodes[1:], route.roads):
        if mine[j]:
            mine[j] = 0
            cleaned.append(j)
            base = last[v] = len(nodes)
            nodes.append(v)
        else:
            p = last[v]
            if base <= p < len(nodes) and nodes[p] == v:
                del nodes[p + 1:]
            else:
                last[v] = len(nodes)
                nodes.append(v)
    return nodes, cleaned


def plan_shared(city, reach, farthest):
    """Një tur i përbashkët; secili lloj kamioni i pastron rrugët e veta."""
    used = sorted({city.fit[j] for j in city.wanted})
    fleet = {q: [v for v, c in enumerate(city.trucks) if c == q] for q in used}
    routes = [Route(city.depot) for _ in range(min(map(len, fleet.values()), default=0))]
    # Turi zgjat zakonisht rreth 2.2 herë sa vetë pastrimi. Nëse kaq kohë s'ka,
    # ky plan s'ka shans dhe kalohet menjëherë te tjetri.
    if 2.2 * sum(city.time[j] for j in city.wanted) > len(routes) * city.T:
        return None
    if tour(city, city.wanted, routes, reach, farthest):
        return None                         # s'mjaftoi koha: provohet plani tjetër
    for route in routes:
        go_home(city, route)
    result = [([city.depot], []) for _ in city.trucks]
    last = [0] * city.n
    for q in used:
        mine = bytearray(f == q for f in city.fit)
        for vehicle, route in zip(fleet[q], routes):
            result[vehicle] = without_detours(route, mine, last)
    return result


def plan_by_class(city, reach, farthest, mandatory_first):
    """Kur koha është e shkurtër: çdo lloj kamioni e bën turin e vet, më të shkurtër."""
    routes = [Route(city.depot) for _ in city.trucks]
    fleet = {q: [r for r, c in zip(routes, city.trucks) if c == q] for q in city.classes}
    rest, optional = [], []
    for q in city.classes:
        streets = [j for j in city.wanted if city.fit[j] == q
                   and (city.kind[j] == "M" or not mandatory_first)]
        left = tour(city, streets + rest, fleet[q], reach, farthest)
        rest = [j for j in left if city.kind[j] == "M"]     # te kamioni më i madh
    if mandatory_first:
        optional = [j for j in city.wanted if city.kind[j] == "O"]
    for q in city.classes:
        streets = [j for j in optional if city.fit[j] == q]
        if streets:
            tour(city, streets, fleet[q], reach, False)
    for route in routes:
        go_home(city, route)
    if sum(len(route.cleaned) for route in routes) == len(city.wanted):
        return [(route.nodes, route.cleaned) for route in routes]
    # S'u arritën të gjitha: çdo rrugë i jepet kamionit më të vogël që kalon aty.
    result = [(route.nodes, []) for route in routes]
    free = bytearray(f > 0 for f in city.fit)
    for v in sorted(range(len(routes)), key=lambda v: city.trucks[v]):
        q = city.trucks[v]
        for j in routes[v].roads:
            if free[j] and q >= city.need[j] and (city.kind[j] == "M" or q == city.fit[j]):
                free[j] = 0
                result[v][1].append(j)
    return result


def solve(city):
    """Planet provohen me radhë; ndalet te i pari që e arrin kufirin e sipërm."""
    city.prepare()
    if city.impossible:
        raise ValueError(f"s'ka zgjidhje: {len(city.impossible)} rrugë të detyrueshme "
                         "nuk arrihen me asnjë kamion brenda kohës T")
    plans = [(plan_shared, (REACH, False)),
             (plan_by_class, (REACH, True, False)),
             (plan_by_class, (INF, True, False)),
             (plan_by_class, (INF, False, False)),
             (plan_by_class, (REACH, True, True)),
             (plan_by_class, (INF, True, True)),
             (plan_by_class, (INF, False, True))]
    best, best_key = None, None
    for number, (plan, options) in enumerate(plans, 1):
        result = plan(city, *options)
        if result is None:
            continue
        done = [j for _, cleaned in result for j in cleaned]
        if len(done) == len(city.wanted) and all(
                city.fit[j] == truck for truck, (_, cleaned) in zip(city.trucks, result)
                for j in cleaned):
            best, best_key = result, (0, 0)
            break                           # optimale: më mirë s'bëhet
        done = set(done)
        missing = sum(1 for j in city.wanted if city.kind[j] == "M" and j not in done)
        key = (missing, -score(city, result))
        if best_key is None or key < best_key:
            best, best_key = result, key
    if best is None or best_key[0]:
        raise ValueError("nuk u gjet zgjidhje për të gjitha rrugët e detyrueshme")
    return park_idle(city, best), number


def park_idle(city, result):
    """Formati kërkon së paku një hap: kamioni pa punë bën xhiron më të shkurtër."""
    t, v, _ = min(city.out[city.depot], key=lambda s: s[0] + city.home[s[1]])
    loop = [city.depot, v]
    while v != city.depot:
        v = city.home_next[v][0]
        loop.append(v)
    return [(nodes, cleaned) if len(nodes) > 1 else (loop, []) for nodes, cleaned in result]


def score(city, result):
    """Formula zyrtare: alpha * mbulimi + (1 - alpha) * (1 - uji i humbur)."""
    eligible = [j for j in range(city.m) if city.kind[j] != "C"]
    total = sum(city.length[j] for j in eligible)
    worst = sum((30 - city.need[j]) * city.length[j] for j in eligible)
    covered = lost = 0
    for truck, (_, cleaned) in zip(city.trucks, result):
        for j in cleaned:
            covered += city.length[j]
            lost += (truck - city.need[j]) * city.length[j]
    return (city.alpha * (covered / total if total else 0)
            + (1 - city.alpha) * (1 - (lost / worst if worst else 0)))


# ------------------------------------------------------- 4. skedari dhe kontrolli

def write(path, result):
    lines = [str(len(result))]
    for nodes, cleaned in result:
        lines += [str(len(nodes) - 1), " ".join(map(str, nodes)),
                  " ".join(map(str, sorted(cleaned)))]
    with open(path, "w", encoding="utf-8", newline="\n") as target:
        target.write("\n".join(lines) + "\n")


def check(instance_path, solution_path):
    """Lexon të dy skedarët nga fillimi dhe kontrollon çdo rregull. Kthen pikët."""
    city = City(instance_path)
    street = {}
    for j in range(city.m):
        street[city.a[j], city.b[j]] = j
        if city.both[j]:
            street[city.b[j], city.a[j]] = j
    lines = Path(solution_path).read_text(encoding="utf-8").split("\n")
    assert int(lines[0]) == len(city.trucks), "numri i kamionëve"
    done, result = set(), []
    for v, truck in enumerate(city.trucks):
        steps = int(lines[1 + 3 * v])
        nodes = list(map(int, lines[2 + 3 * v].split()))
        cleaned = list(map(int, lines[3 + 3 * v].split()))
        assert steps == len(nodes) - 1 >= 1, "numri i hapave"
        assert nodes[0] == nodes[-1] == city.depot, "nisja dhe kthimi në depo"
        roads = [street[x] for x in zip(nodes, nodes[1:])]      # gabim nëse s'ka rrugë
        assert sum(city.time[j] for j in roads) <= city.T, "koha T"
        assert set(cleaned) <= set(roads), "pastron vetëm ku kalon"
        assert len(set(cleaned)) == len(cleaned) and done.isdisjoint(cleaned), "një herë"
        assert all(truck >= city.need[j] and city.kind[j] != "C" for j in cleaned), "kamioni"
        done.update(cleaned)
        result.append((nodes, cleaned))
    assert all(j in done for j in range(city.m) if city.kind[j] == "M"), "të detyrueshmet"
    return score(city, result)


def instances(items):
    found = []
    for item in map(Path, items):
        files = sorted(item.rglob("*.txt")) if item.is_dir() else [item]
        for path in files:
            with open(path, encoding="utf-8-sig") as source:
                if len(source.readline().split()) == 6:
                    found.append(path)
    return found


def main():
    parser = argparse.ArgumentParser(description="Street Cleaning: greedy look-ahead")
    parser.add_argument("instances", nargs="*", default=["instancat"])
    parser.add_argument("--out", default="results_final")
    args = parser.parse_args()
    paths = instances(args.instances)
    if not paths:
        print("Nuk u gjet asnje instance (.txt).")
        return 1
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    gc.disable()                # s'ka cikle në memorie; kontrolli i GC vetëm ngadalëson
    rows, failed = [], 0
    print(f"{'Instanca':34} {'Piket':>12} {'Kufiri':>12} {'Zgjidhja':>10} {'Totali':>9}")
    for path in paths:
        name = path.parent.name if path.stem == "instance" else path.stem
        t0 = time.perf_counter()
        try:
            city = City(path)
            t1 = time.perf_counter()
            result, plan = solve(city)
            t2 = time.perf_counter()
            target = out / f"{name}_solution.txt"
            write(target, result)
            t3 = time.perf_counter()
            points = check(path, target)
        except (ValueError, AssertionError, KeyError) as error:
            failed += 1
            print(f"{name:34} DESHTOI: {error}", flush=True)
            continue
        best = abs(points - city.bound) < 1e-9
        rows.append([name, f"{points:.9f}", f"{city.bound:.9f}", "po" if best else "jo",
                     f"{t2 - t1:.3f}", f"{t3 - t0:.3f}", plan])
        print(f"{name:34} {points:12.9f} {city.bound:12.9f} {t2 - t1:9.2f}s {t3 - t0:8.2f}s"
              f"{'  = maksimumi' if best else ''}", flush=True)
        del city, result
    with open(out / "results.csv", "w", newline="", encoding="utf-8") as target:
        writer = csv.writer(target)
        writer.writerow(["instance", "score", "upper_bound", "optimal", "solve_seconds",
                         "total_seconds", "plan"])
        writer.writerows(rows)
    print(f"\nValide: {len(rows)}/{len(paths)}, ne maksimum: "
          f"{sum(r[3] == 'po' for r in rows)}. Skedaret jane te: {out}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
