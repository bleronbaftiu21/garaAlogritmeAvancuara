// Street Cleaning - instancat sintetike, ku kamionet s'kane kohe per te gjitha rruget.
//
// Kompilimi (Linux):    g++ -O3 -march=native -std=c++17 -pthread sintetike.cpp -o sintetike
// Kompilimi (Windows):  pip install ziglang
//                       python -m ziglang c++ -O3 -std=c++17 sintetike.cpp -o sintetike.exe
// Ekzekutimi:           sintetike instanca.txt zgjidhja.txt [mundi] [variante] [varianti i pare] [zgjidhja fillestare] [pragu]
//
// 1. PREPROCESSING. Dijkstra nga cdo kryqezim: koha dhe hapi i pare i rruges me te shkurter.
// 2. GREEDY INSERTION. Cdo rruge futet ne turin dhe ne vendin ku ia vlen me se shumti: piket
//    qe sjell minus kohen shtese qe kushton. Rruget qe kamioni i pershkon gjithsesi
//    pastrohen falas.
// 3. PERMIRESIM LOKAL (threshold accepting). Ne nje vend te qytetit priten copa te shkurtra
//    nga turet me te aferta dhe rruget futen perseri me hapin 2. Ndryshimi pranohet nese
//    s'eshte me i keq se nje prag, qe zvogelohet deri ne zero.
//      Faza 1: vetem rruget e detyrueshme, derisa te gjitha te kene vend.
//      Faza 2: edhe opsionalet, pa hequr asnje te detyrueshme.
//    Me nje zgjidhje fillestare, faza 2 vazhdon prej saj me prag me te ulet.
//
// PA RASTESI: vendi, gjatesia e copave dhe renditja ndjekin cikle fikse sipas numrit te
// raundit; variantet ndryshojne vetem ne konstante fikse. S'ka limit kohe.
// POLINOMIAL: raundet jane mundi * M (mundi eshte konstante). Nje raund shikon me se shumti
// O(M) rruge dhe O(M + C) vende per secilen, pra O(M^2 * (M + C)) gjithsej; Dijkstra kushton
// O(N * M log N).
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <numeric>
#include <queue>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
using namespace std;
typedef long long ll;
static const int INF = 1000000000;

struct City {
    int n, m, T, C, depot;
    double alpha;
    vector<int> a, b, t, len, need, cap;
    vector<char> both, kind;
    vector<int> D, R, H;            // D[u*n+v] koha u->v; R = e transponuara; H = rruga e pare
    vector<vector<double>> gain;    // gain[lloji][rruga]; NAN nese s'lejohet
    vector<int> cls;                // lloji i cdo kamioni (indeksi ne classes)
    vector<int> classes, wanted;
    vector<double> bestGain;
    ll total = 0, worst = 0;
    double bound = 0;

    void load(const string& path) {
        ifstream f(path);
        if (!f) { cerr << "nuk hapet " << path << "\n"; exit(2); }
        vector<string> w((istream_iterator<string>(f)), istream_iterator<string>());
        n = stoi(w[0]); m = stoi(w[1]); T = stoi(w[2]); C = stoi(w[3]); depot = stoi(w[4]); alpha = stod(w[5]);
        size_t p = 6;
        if (w.size() == size_t(6 + 2 * n + 7 * m + C)) p += 2 * n;
        for (int j = 0; j < m; j++, p += 7) {
            a.push_back(stoi(w[p])); b.push_back(stoi(w[p + 1])); both.push_back(w[p + 2] == "2");
            t.push_back(stoi(w[p + 3])); len.push_back(stoi(w[p + 4])); kind.push_back(w[p + 5][0]); need.push_back(stoi(w[p + 6]));
        }
        for (int v = 0; v < C; v++) { char c = w[p + v][0]; cap.push_back(c == 'S' ? 10 : c == 'M' ? 20 : 30); }
        classes = cap; sort(classes.begin(), classes.end()); classes.erase(unique(classes.begin(), classes.end()), classes.end());
        for (int c : cap) cls.push_back(int(lower_bound(classes.begin(), classes.end(), c) - classes.begin()));
    }

    void prepare(int threads) {
        struct Arc { int t, to, id; };
        vector<vector<Arc>> out(n);
        for (int j = 0; j < m; j++) { out[a[j]].push_back({t[j], b[j], j}); if (both[j]) out[b[j]].push_back({t[j], a[j], j}); }
        D.assign(size_t(n) * n, INF); R.assign(size_t(n) * n, INF); H.assign(size_t(n) * n, -1);
        auto work = [&](int k) {
            vector<int> order;
            for (int s = k; s < n; s += threads) {
                int* d = &D[size_t(s) * n]; int* h = &H[size_t(s) * n];
                priority_queue<pair<int, int>, vector<pair<int, int>>, greater<pair<int, int>>> q;
                d[s] = 0; q.push({0, s});
                while (!q.empty()) {
                    auto [x, u] = q.top(); q.pop();
                    if (x > d[u]) continue;
                    for (auto& e : out[u]) if (x + e.t < d[e.to]) {
                        d[e.to] = x + e.t; h[e.to] = u == s ? e.id : h[u]; q.push({d[e.to], e.to});
                    }
                }
            }
        };
        vector<thread> pool; for (int k = 0; k < threads; k++) pool.emplace_back(work, k); for (auto& x : pool) x.join();
        for (int u = 0; u < n; u++) for (int v = 0; v < n; v++) R[size_t(v) * n + u] = D[size_t(u) * n + v];

        for (int j = 0; j < m; j++) if (kind[j] != 'C') { total += len[j]; worst += ll(30 - need[j]) * len[j]; }
        gain.assign(classes.size(), vector<double>(m, NAN)); bestGain.assign(m, -1e9);
        bound = 1 - alpha;
        for (int j = 0; j < m; j++) {
            if (kind[j] == 'C') continue;
            ll trip = min(ll(D[size_t(depot) * n + a[j]]) + t[j] + D[size_t(b[j]) * n + depot],
                          both[j] ? ll(D[size_t(depot) * n + b[j]]) + t[j] + D[size_t(a[j]) * n + depot] : ll(INF) * 4);
            if (trip > T) { if (kind[j] == 'M') impossible.push_back(j); continue; }
            for (size_t q = 0; q < classes.size(); q++) if (classes[q] >= need[j]) {
                double g = (alpha / max(total, 1LL) - (worst ? (1 - alpha) * (classes[q] - need[j]) / worst : 0.0)) * len[j];
                if (kind[j] == 'M' || g > 1e-15) { gain[q][j] = g; bestGain[j] = max(bestGain[j], g); }
            }
            if (bestGain[j] > -1e8) { wanted.push_back(j); bound += bestGain[j]; }
            else if (kind[j] == 'M') impossible.push_back(j);
        }
    }
    vector<int> impossible;
    inline int d(int u, int v) const { return D[size_t(u) * n + v]; }
};

struct Route {              // detyrat x = 2*j + kthyer; E = ku mbaron hapi, S = ku nis tjetri
    vector<int> x, E, S, L; // L[i] = koha e kalimit prej E[i] te S[i]
    int time = 0;
};

struct Search {
    const City& c;
    const int n;
    vector<Route> r;
    vector<int> where;      // turi i cdo rruge, -1 nese s'pastrohet
    double unit, density, price, press, PEN;
    double value = 0;       // pike + PEN per cdo te detyrueshme
    ll clock = 0;
    int missing = 0;
    vector<Route> best; double bestObj = -1e300; int bestMissing = 0;

    Search(const City& c) : c(c), n(c.n), r(c.C), where(c.m, -1) {
        double s = 0, w = 0; int k = 0;
        for (int j : c.wanted) {    // sa vlen mesatarisht nje rruge
            double g = 0;
            for (auto& q : c.gain) if (q[j] == q[j]) g = max(g, fabs(q[j]));
            if (g > 0) { s += g; w += c.t[j]; k++; }
        }
        unit = k ? s / k : 1e-3; density = w ? s / w : 1e-6;
        PEN = 5000 * unit;
        for (auto& q : r) { q.E = {c.depot}; q.S = {c.depot}; q.L = {0}; }
        for (int j : c.wanted) missing += c.kind[j] == 'M';
    }
    int from(int x) const { return x & 1 ? c.b[x >> 1] : c.a[x >> 1]; }
    int to(int x) const { return x & 1 ? c.a[x >> 1] : c.b[x >> 1]; }
    double worth(int j, int v) const { return c.gain[c.cls[v]][j] + (c.kind[j] == 'M' ? PEN : 0); }
    double objective() const { return value - price * clock; }

    void cut(int v, int lo, int hi, vector<int>& pool) {
        Route& q = r[v];
        for (int i = lo; i < hi; i++) {
            int j = q.x[i] >> 1; pool.push_back(j); where[j] = -1; value -= worth(j, v); missing += c.kind[j] == 'M';
        }
        int old = 0;
        for (int i = lo; i <= hi; i++) old += q.L[i];
        for (int i = lo; i < hi; i++) old += c.t[q.x[i] >> 1];
        int link = c.d(q.E[lo], q.S[hi]);
        q.x.erase(q.x.begin() + lo, q.x.begin() + hi);
        q.E.erase(q.E.begin() + lo + 1, q.E.begin() + hi + 1);
        q.S.erase(q.S.begin() + lo, q.S.begin() + hi);
        q.L.erase(q.L.begin() + lo, q.L.begin() + hi);
        q.L[lo] = link; q.time += link - old; clock += link - old;
    }
    void put(int v, int i, int x) {
        Route& q = r[v]; int j = x >> 1, u = from(x), w = to(x);
        int l1 = c.d(q.E[i], u), l2 = c.d(w, q.S[i]), add = l1 + c.t[j] + l2 - q.L[i];
        q.x.insert(q.x.begin() + i, x);
        q.E.insert(q.E.begin() + i + 1, w);
        q.S.insert(q.S.begin() + i, u);
        q.L.insert(q.L.begin() + i, l1); q.L[i + 1] = l2;
        q.time += add; clock += add; where[j] = v; value += worth(j, v); missing -= c.kind[j] == 'M';
    }
    // Vendi me i mire per rrugen j; kthen false nese s'futet askund.
    bool place(int j, double fuss, int skip) {
        const int t = c.t[j]; const bool must = c.kind[j] == 'M';
        double top = -1e300; int bv = -1, bi = 0, bx = 0, be = 0; double bg = 0;
        for (int v = 0; v < c.C; v++) {
            const Route& q = r[v]; double g = c.gain[c.cls[v]][j];
            int spare = c.T - q.time - t;
            if (!(g == g) || spare < 0 || v == skip) continue;
            const int k = int(q.L.size()); const int *E = q.E.data(), *S = q.S.data(), *L = q.L.data();
            for (int o = 0; o <= c.both[j]; o++) {
                int x = 2 * j + o; const int* in = &c.R[size_t(from(x)) * n]; const int* out = &c.D[size_t(to(x)) * n];
                int lowest = INF;
                for (int i = 0; i < k; i++) { int e = in[E[i]] + out[S[i]] - L[i]; lowest = e < lowest ? e : lowest; }
                if (lowest > spare) continue;
                double merit = g - press * (lowest + t);
                if (merit > top) {
                    int i = 0; while (in[E[i]] + out[S[i]] - L[i] != lowest) i++;
                    top = merit; bv = v; bi = i; bx = x; be = lowest + t; bg = g;
                }
            }
        }
        if (bv < 0 || (!must && bg < fuss * be)) return false;
        put(bv, bi, bx);
        return true;
    }
    // Rruget qe kamioni i pershkon gjithsesi pastrohen falas.
    void sweep(int v) {
        Route& q = r[v]; const vector<double>& g = c.gain[c.cls[v]];
        for (size_t i = 0; i < q.L.size(); i++) {
            int u = q.E[i], w = q.S[i];
            while (u != w) {
                int j = c.H[size_t(u) * n + w], x = 2 * j + (c.a[j] != u);
                if (where[j] < 0 && g[j] == g[j]) { put(v, int(i), x); i++; }
                u = to(x);
            }
        }
    }
    void keep() { best = r; bestObj = objective(); bestMissing = missing; }
    void restore(const vector<Route>& s) {
        r = s; fill(where.begin(), where.end(), -1); value = 0; clock = 0; missing = 0;
        for (int j : c.wanted) missing += c.kind[j] == 'M';
        for (int v = 0; v < c.C; v++) { clock += r[v].time; for (int x : r[v].x) { where[x >> 1] = v; value += worth(x >> 1, v); missing -= c.kind[x >> 1] == 'M'; } }
    }
    // Te detyrueshmet te parat; me strict, ato qe kerkojne kamion te madh para te tjerave.
    void order(vector<int>& pool, int style, const int* near, bool strict = false) {
        vector<pair<pair<int, double>, int>> k;
        for (int j : pool) {
            double g = max(c.bestGain[j], 0.0) + 1e-12, s;
            if (style == 0) s = -g / c.t[j];
            else if (style == 1) s = -g;
            else if (style == 2) s = -double(c.d(c.depot, c.a[j]));
            else if (style == 3) s = near ? near[c.a[j]] : -g / c.t[j];
            else s = near ? -near[c.a[j]] : -g / c.t[j];
            int first = c.kind[j] != 'M' ? 100 : strict ? -c.need[j] : 0;
            k.push_back({{first, s}, j});
        }
        sort(k.begin(), k.end());
        for (size_t i = 0; i < k.size(); i++) pool[i] = k[i].second;
    }

    void run(ll rounds, int variant) {
        vector<int> must, all = c.wanted;
        for (int j : all) if (c.kind[j] == 'M') must.push_back(j);
        // Faza 1: vetem te detyrueshmet, me kohe sa me te shkurter.
        if (!must.empty()) { only = true; improve(must, rounds * 3, variant); only = false; restore(best); bestObj = -1e300; }
        // Faza 2: te gjitha.
        improve(all, rounds, variant);
    }
    bool only = false;
    double heat = 1;

    // Vazhdon prej nje zgjidhjeje te ruajtur, me prag me te ulet.
    void resume(const string& path, ll rounds, int variant, double scale) {
        ifstream f(path); string line; getline(f, line);
        for (int v = 0; v < c.C; v++) {
            getline(f, line); getline(f, line); istringstream a(line); vector<int> nodes((istream_iterator<int>(a)), istream_iterator<int>());
            getline(f, line); istringstream b(line); vector<int> k((istream_iterator<int>(b)), istream_iterator<int>());
            sort(k.begin(), k.end());
            for (size_t i = 0; i + 1 < nodes.size(); i++) for (int j : k) {
                bool ahead = c.a[j] == nodes[i] && c.b[j] == nodes[i + 1], back = c.both[j] && c.b[j] == nodes[i] && c.a[j] == nodes[i + 1];
                if ((ahead || back) && where[j] < 0) put(v, int(r[v].x.size()), 2 * j + (ahead ? 0 : 1));
            }
        }
        heat = scale; keep(); improve(c.wanted, rounds, variant);
    }

    void improve(const vector<int>& wanted, ll rounds, int variant) {
        price = (only ? 1.0 : 0.05) * density; press = (only ? 1.0 : variant % 4 < 3 ? 1.3 : 0.9) * density;
        vector<int> pool;
        for (int j : wanted) if (where[j] < 0) pool.push_back(j);
        order(pool, variant % 3, nullptr, true);
        for (int j : pool) place(j, 0, -1);
        if (!only) for (int v = 0; v < c.C; v++) sweep(v);
        keep();
        const int cnt = int(wanted.size());
        ll stride = max(1LL, ll(cnt * 0.6180339887) + variant);
        while (std::gcd(stride, ll(cnt)) != 1) stride++;
        ll pos = variant * 7 % cnt; size_t open = 0;
        static const double HOT[4] = {1.0, 0.8, 1.2, 1.0};
        const double hot = heat * unit * HOT[variant % 4];
        static const double FUSS[5] = {0, 0.04, 0.2, 0.45, 0.8};
        double current = objective();
        // Sa here ka mbetur jashte secila rruge e detyrueshme: ato qe mbeten shpesh kane perparesi.
        vector<int> absent(c.m, 0); double misses = 1e300;
        vector<Route> saved(c.C); vector<char> touched(c.C); vector<int> list, removed;
        vector<pair<int, int>> rank; vector<int> loose, lost;
        for (ll it = 0; it < rounds; it++) {
            const double p = double(it) / rounds, limit = hot * (1 - p) * (1 - p);
            loose.clear();
            for (int j : wanted) if (where[j] < 0) loose.push_back(j);
            if (missing) { lost.clear(); for (int j : loose) if (c.kind[j] == 'M') lost.push_back(j); }
            if (loose.empty() && !only && missing == 0 && allExact()) { keep(); return; }
            if (only && missing == 0 && it > rounds / 30) { keep(); return; }
            int s;
            if (missing && (it & 1)) s = lost[(it / 2) % lost.size()];
            else if (!loose.empty() && (it & 1)) { open = (open + 1 + size_t(loose.size() * 0.38)) % loose.size(); s = loose[open]; }
            else { pos = (pos + stride) % cnt; s = wanted[pos]; }
            const ll h = it / 2;
            const int len = 1 + int(h % 11), k = 1 + int((h / 11) % 3), style = int((h / 3) % 5);
            const double fuss = FUSS[(h / 5) % 5] * density;
            const int* near = &c.D[size_t(c.a[s]) * n];
            // Turet me te aferta me vendin s
            rank.clear();
            for (int v = 0; v < c.C; v++) {
                const Route& q = r[v]; int low = INF;
                if (q.x.empty()) low = near[c.depot]; else for (int e : q.S) if (near[e] < low) low = near[e];
                rank.push_back({low, v});
            }
            sort(rank.begin(), rank.end());
            const int shift = (h / 7) % 4 == 3 && c.C > k ? 1 : 0;
            list.clear(); removed.clear();
            const double value0 = value; const ll clock0 = clock; const int missing0 = missing;
            auto touch = [&](int v) { if (!touched[v]) { touched[v] = 1; saved[v] = r[v]; list.push_back(v); } };
            for (int i = shift; i < k + shift && i < c.C; i++) {
                int v = rank[i].second; Route& q = r[v];
                if (q.x.empty()) continue;
                touch(v);
                int at = 0, low = INF; for (size_t e = 0; e < q.x.size(); e++) if (near[q.S[e]] < low) { low = near[q.S[e]]; at = int(e); }
                int size = min(len, int(q.x.size())), lo = max(0, min(at - int((h + i) % size), int(q.x.size()) - size));
                cut(v, lo, lo + size, removed);
            }
            pool = removed;
            if (loose.size() > 40) nth_element(loose.begin(), loose.begin() + 40, loose.end(), [&](int x, int y) { return make_pair(near[c.a[x]], x) < make_pair(near[c.a[y]], y); });
            for (size_t i = 0; i < loose.size() && i < 40; i++) pool.push_back(loose[i]);
            order(pool, style, near, (h / 17) % 3 != 2);
            const int skip = (h / 13) % 5 == 4 && !list.empty() && c.C > 1 ? list[0] : -1;
            // Para cdo ndryshimi ruhet turi, qe te mund te kthehet mbrapsht.
            for (int j : pool) {
                if (where[j] >= 0) continue;
                placeSaved(j, fuss, skip, touch);
            }
            if (!only) for (size_t i = 0; i < list.size(); i++) sweep(list[i]);
            const double now = objective();
            double newMisses = 0;
            if (only) for (int j : wanted) if (where[j] < 0) newMisses += ++absent[j];
            if (now >= current - limit || (only && missing <= missing0 && newMisses < misses)) {
                current = now; misses = newMisses;
                if (now > bestObj + 1e-12) keep();
            } else {
                // kthimi mbrapsht
                for (int v : list) for (int x : r[v].x) where[x >> 1] = -1;
                for (int v : list) { swap(r[v], saved[v]); for (int x : r[v].x) where[x >> 1] = v; }
                value = value0; clock = clock0; missing = missing0;
            }
            for (int v : list) touched[v] = 0;
            if ((it & 0xffff) == 0) { restore(vector<Route>(r)); current = objective(); }
        }
    }
    bool allExact() const {
        for (int j : c.wanted) if (c.gain[c.cls[where[j]]][j] < c.bestGain[j] - 1e-15) return false;
        return true;
    }
    template <class F> void placeSaved(int j, double fuss, int skip, F& touch) {
        const int t = c.t[j]; const bool must = c.kind[j] == 'M';
        double top = -1e300; int bv = -1, bi = 0, bx = 0, be = 0; double bg = 0;
        for (int v = 0; v < c.C; v++) {
            const Route& q = r[v]; double g = c.gain[c.cls[v]][j];
            int spare = c.T - q.time - t;
            if (!(g == g) || spare < 0 || v == skip) continue;
            const int k = int(q.L.size()); const int *E = q.E.data(), *S = q.S.data(), *L = q.L.data();
            for (int o = 0; o <= c.both[j]; o++) {
                int x = 2 * j + o; const int* in = &c.R[size_t(from(x)) * n]; const int* out = &c.D[size_t(to(x)) * n];
                int lowest = INF;
                for (int i = 0; i < k; i++) { int e = in[E[i]] + out[S[i]] - L[i]; lowest = e < lowest ? e : lowest; }
                if (lowest > spare) continue;
                double merit = g - press * (lowest + t);
                if (merit > top) {
                    int i = 0; while (in[E[i]] + out[S[i]] - L[i] != lowest) i++;
                    top = merit; bv = v; bi = i; bx = x; be = lowest + t; bg = g;
                }
            }
        }
        if (bv < 0 || (!must && bg < fuss * be)) return;
        touch(bv);
        put(bv, bi, bx);
    }
};

struct Result { double score = -1; int missing = 1 << 30; vector<vector<int>> nodes, cleaned; };

// Zgjidhja e plote: cdo rruge i jepet kamionit me te vogel qe kalon aty.
Result finish(const City& c, const vector<Route>& r) {
    Result z; z.nodes.resize(c.C); z.cleaned.resize(c.C);
    vector<vector<int>> roads(c.C);
    for (int v = 0; v < c.C; v++) {
        int at = c.depot; z.nodes[v].push_back(at);
        auto drive = [&](int j) { at = c.a[j] == at ? c.b[j] : c.a[j]; z.nodes[v].push_back(at); roads[v].push_back(j); };
        for (size_t i = 0; i <= r[v].x.size(); i++) {
            int goal = r[v].S[i];
            while (at != goal) drive(c.H[size_t(at) * c.n + goal]);
            if (i < r[v].x.size()) { int j = r[v].x[i] >> 1; int to = r[v].x[i] & 1 ? c.a[j] : c.b[j]; at = to; z.nodes[v].push_back(at); roads[v].push_back(j); }
        }
        if (roads[v].empty()) {     // formati kerkon se paku nje hap
            int bj = -1, bt = INF;
            for (int j = 0; j < c.m; j++) {
                if (c.a[j] == c.depot && c.t[j] + c.d(c.b[j], c.depot) < bt) { bt = c.t[j] + c.d(c.b[j], c.depot); bj = j; }
                if (c.both[j] && c.b[j] == c.depot && c.t[j] + c.d(c.a[j], c.depot) < bt) { bt = c.t[j] + c.d(c.a[j], c.depot); bj = j; }
            }
            if (bj >= 0 && bt <= c.T) { drive(bj); while (at != c.depot) drive(c.H[size_t(at) * c.n + c.depot]); }
        }
    }
    vector<int> by(c.C); iota(by.begin(), by.end(), 0); stable_sort(by.begin(), by.end(), [&](int x, int y) { return c.cap[x] < c.cap[y]; });
    vector<char> done(c.m); ll covered = 0, lost = 0;
    for (int v : by) for (int j : roads[v]) if (!done[j] && c.kind[j] != 'C') {
        double g = c.gain[c.cls[v]][j];
        if (!(g == g)) continue;
        done[j] = 1; z.cleaned[v].push_back(j); covered += c.len[j]; lost += ll(c.cap[v] - c.need[j]) * c.len[j];
    }
    z.missing = 0;
    for (int j = 0; j < c.m; j++) z.missing += c.kind[j] == 'M' && !done[j];
    z.score = c.alpha * (c.total ? double(covered) / c.total : 0) + (1 - c.alpha) * (1 - (c.worst ? double(lost) / c.worst : 0));
    for (auto& k : z.cleaned) sort(k.begin(), k.end());
    return z;
}

int main(int argc, char** argv) {
    if (argc < 3) { cerr << "perdorimi: sintetike instanca.txt zgjidhja.txt [mundi] [variante] [varianti i pare] [zgjidhja fillestare] [pragu]\n"; return 2; }
    const double effort = argc > 3 ? atof(argv[3]) : 2000;
    const int variants = argc > 4 ? atoi(argv[4]) : 8;
    const int first = argc > 5 ? atoi(argv[5]) : 0;
    const string from = argc > 6 ? argv[6] : "";
    const double scale = argc > 7 ? atof(argv[7]) : 0.4;
    const int threads = max(1u, thread::hardware_concurrency());
    auto t0 = chrono::steady_clock::now();
    City c; c.load(argv[1]); c.prepare(threads);
    if (!c.impossible.empty()) printf("KUJDES: %zu rruge te detyrueshme s'arrihen brenda T\n", c.impossible.size());
    vector<Result> all(variants);
    vector<thread> pool; atomic_int next{0};
    for (int k = 0; k < min(threads, variants); k++) pool.emplace_back([&] {
        for (int i; (i = next++) < variants;) {
            Search s(c); if (from.empty()) s.run(ll(effort * c.wanted.size()), first + i); else s.resume(from, ll(effort * c.wanted.size()), first + i, scale * (1 + 0.5 * (i % 3))); all[i] = finish(c, s.best);
        }
    });
    for (auto& x : pool) x.join();
    int w = 0;
    for (int i = 0; i < variants; i++) {
        if (all[i].missing < all[w].missing || (all[i].missing == all[w].missing && all[i].score > all[w].score + 1e-12)) w = i;
    }
    printf("%s: piket %.9f, kufiri %.9f, mungojne %d, %.1fs |", argv[1], all[w].score, c.bound, all[w].missing,
           chrono::duration<double>(chrono::steady_clock::now() - t0).count());
    for (auto& z : all) { printf(" %.4f", z.score); if (z.missing) printf("(-%d)", z.missing); }
    printf(" | varianti %d\n", first + w);
    ofstream f(argv[2], ios::binary); f << c.C << "\n";
    for (int v = 0; v < c.C; v++) {
        f << all[w].nodes[v].size() - 1 << "\n";
        for (size_t i = 0; i < all[w].nodes[v].size(); i++) f << (i ? " " : "") << all[w].nodes[v][i];
        f << "\n";
        for (size_t i = 0; i < all[w].cleaned[v].size(); i++) f << (i ? " " : "") << all[w].cleaned[v][i];
        f << "\n";
    }
    return all[w].missing ? 1 : 0;
}
