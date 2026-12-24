"""Zgjidh instancat sintetike dhe i nxjerr pikët, me një komandë.

    python run.py               zgjidh çdo instancë te instances_sintetike (kërkim i shkurtër)
    python run.py --plote       kërkimi i gjatë, që dha zgjidhjet e ruajtura
    python run.py --kontrollo   s'zgjidh asgjë; vetëm i kontrollon zgjidhjet e ruajtura
    python run.py --kompilo     e kompilon prapë programin, nëse kodi ka ndryshuar

Zgjidhja e re ruhet vetëm nëse është më e mirë se ajo që gjendet te results_sintetike.
Çdo zgjidhje lexohet nga skedari dhe kontrollohet me rregullat e problemit (gara.check).
"""

import csv
import importlib.util
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import gara

ROOT = Path(__file__).resolve().parent
INSTANCES = ROOT / "instances_sintetike"
RESULTS = ROOT / "results_sintetike"
SOURCE = ROOT / "sintetike.cpp"
QUICK = (1500, 15, 0)        # mundi (raunde për rrugë), numri i varianteve, varianti i parë
# Kërkimi i gjatë. Kur ka edhe numër të katërt (pragu), vazhdohet nga zgjidhja e mëparshme.
FULL = {
    "j": [(30000, 2, 8)],
    "k": [(7000, 4, 0)],
    "m": [(8000, 4, 4), (2500, 1, 1, 0.25), (2500, 1, 5, 0.25), (2500, 1, 9, 0.3),
          (2500, 1, 13, 0.35), (2500, 1, 17, 0.4)],
}


def compile_program(update):
    """Kompilon sintetike.cpp nëse duhet. Kthen None kur s'ka kompilues."""
    program = ROOT / ("sintetike.exe" if os.name == "nt" else "sintetike")
    if program.exists() and not (
            update and program.stat().st_mtime < SOURCE.stat().st_mtime):
        return program
    options = ["-O3", "-std=c++17", "-ffp-contract=off", str(SOURCE), "-o", str(program)]
    compilers = [[name, "-march=native", "-pthread"] for name in ("g++", "clang++")
                 if shutil.which(name)]
    if importlib.util.find_spec("ziglang"):
        compilers.append([sys.executable, "-m", "ziglang", "c++"])
    for compiler in compilers:
        print("Po kompilohet sintetike.cpp (zgjat 1-2 minuta) ...", flush=True)
        if subprocess.run(compiler + options).returncode == 0:
            return program
    return None


def points(instance, solution):
    """Pikët e një zgjidhjeje, ose None nëse mungon ose s'është valide."""
    if not solution.exists():
        return None
    try:
        return gara.check(instance, solution)
    except (AssertionError, ValueError, KeyError, IndexError) as error:
        print(f"  {solution.name}: JO VALIDE ({error})")
        return None


def main():
    only_check = "--kontrollo" in sys.argv
    full = "--plote" in sys.argv
    instances = sorted(INSTANCES.glob("*.txt"))
    if not instances:
        print(f"S'ka instanca te {INSTANCES}")
        return 1
    program = None if only_check else compile_program(full or "--kompilo" in sys.argv)
    if program is None and not only_check:
        print("S'u gjet kompilues C++. Ekzekuto nje here:  pip install ziglang\n"
              "Tash po kontrollohen vetem zgjidhjet e ruajtura.\n")
    RESULTS.mkdir(exist_ok=True)

    rows = []
    print(f"{'Instanca':10} {'Tash':>12} {'Me e mira':>12} {'Koha':>8}  Valide")
    for instance in instances:
        name = instance.stem
        saved = RESULTS / f"{name}_solution.txt"
        best, now, seconds = points(instance, saved), None, 0.0
        if program is not None:
            runs = FULL.get(name, [QUICK]) if full else [QUICK]
            with tempfile.TemporaryDirectory() as folder:
                fresh, start = Path(folder) / saved.name, Path(folder) / "fillimi.txt"
                started = time.perf_counter()
                for effort, variants, first, *threshold in runs:
                    command = [program, instance, fresh, effort, variants, first]
                    if threshold:
                        shutil.copyfile(fresh, start)
                        command += [start, threshold[0]]
                    subprocess.run(list(map(str, command)), stdout=subprocess.DEVNULL)
                seconds = time.perf_counter() - started
                now = points(instance, fresh)
                if now is not None and (best is None or now > best + 1e-12):
                    shutil.copyfile(fresh, saved)
                    best = now
        shown = [f"{x:.6f}" if x is not None else "-" for x in (now, best)]
        print(f"{name:10} {shown[0]:>12} {shown[1]:>12} {seconds:7.1f}s  "
              f"{'po' if best is not None else 'JO'}", flush=True)
        rows.append([name, "VALID" if best is not None else "INVALID",
                     f"{best:.9f}" if best is not None else ""])
    with open(RESULTS / "results.csv", "w", newline="", encoding="utf-8") as target:
        writer = csv.writer(target)
        writer.writerow(["instance", "status", "score"])
        writer.writerows(rows)
    print(f"\nZgjidhjet dhe results.csv jane te: {RESULTS.name}")
    return 0 if all(row[1] == "VALID" for row in rows) else 1


if __name__ == "__main__":
    sys.exit(main())
