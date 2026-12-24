# Street Cleaning – zgjidhja për garën

Grupi: Bleron, Donart dhe Edison

Ka dy programe, secili në një skedar dhe pa librari të jashtme:

- [`gara.py`](gara.py) (Python 3.10 ose më e re): për qytetet e mëdha, ku kamionët kanë kohë
  të mjaftueshme.
- [`sintetike.cpp`](sintetike.cpp) (C++17): për instancat sintetike, ku kamionët s'kanë kohë
  për të gjitha rrugët dhe duhet zgjedhur cilat ia vlejnë.

Të dy algoritmet janë **polinomialë** dhe **pa rastësi**: i njëjti program me të njëjtën
hyrje jep gjithmonë të njëjtën dalje.

## Rezultatet

### Instancat sintetike (j, k, m)

| Instanca | Kryqëzime | Rrugë | Kamionë | α | Pikët | Kufi i sipërm |
|---|---:|---:|---:|---:|---:|---:|
| j | 100 | 400 | 8 | 0.3 | **0.848212** | 0.949 |
| k | 140 | 700 | 10 | 0.5 | **0.843472** | 0.939 |
| m | 200 | 1200 | 12 | 0.7 | **0.803334** | 0.918 |

Të tria zgjidhjet janë valide: pastrohen të gjitha rrugët e detyrueshme dhe çdo kamion
kthehet brenda kohës T. Zgjidhjet janë te [`results_sintetike`](results_sintetike).

Këtu 1.0 s'arrihet, sepse koha e kamionëve s'mjafton për të gjitha rrugët. Kufiri i sipërm në
tabelë supozon se kamionët s'lëvizin asnjëherë bosh, prandaj as ai s'arrihet në të vërtetë.
Zgjidhjet tona janë heuristike: s'pretendojmë se janë optimale.

### Me kamionë të përzier (S, M dhe L)

| Instanca | Kamionët | Pikët | Kufiri i sipërm |
|---|---|---:|---:|
| DE-Dortmund | 15 S, 15 M, 14 L | **1.000000** | 1.000000 |
| KR-Gimhae | 14 S, 13 M, 13 L | **1.000000** | 1.000000 |
| ZA-Pretoria | 39 S, 39 M, 39 L | **1.000000** | 1.000000 |

Këto instanca janë te [`instances_sml`](instances_sml). Janë krijuar nga instancat origjinale
duke ndryshuar vetëm rreshtin e fundit: i njëjti numër kamionësh, por i ndarë në pjesë të
barabarta S, M dhe L, si te Brasilia, Chongqing dhe Hanoi. Rrugët, koha T dhe α = 0.4 janë të
njëjta. Zgjidhjet janë te [`results_sml`](results_sml).

### Me instancat origjinale (vetëm kamionë L)

| Instanca | Kamionët | Pikët | Kufiri i sipërm | Koha |
|---|---|---:|---:|---:|
| DE-Dortmund | 44 L | 0.483828 | 0.483828 | 0.8 s |
| KR-Gimhae | 40 L | 0.481331 | 0.481331 | 0.3 s |
| ZA-Pretoria | 117 L | 0.483499 | 0.483499 | 2.4 s |

Zgjidhjet janë te [`results_2`](results_2). Koha përfshin leximin, zgjidhjen dhe shkrimin, në
një laptop me një proces.

Të gjitha zgjidhjet janë valide dhe e arrijnë kufirin e sipërm, pra s'ekziston zgjidhje me më
shumë pikë. Me vetëm kamionë L kufiri është rreth 0.48, sepse ata harxhojnë ujë kot në rrugët
që kërkojnë pak. Me S, M dhe L çdo rrugë pastrohet nga kamioni i duhur dhe s'humbet ujë.

## Algoritmet te `gara.py` (qytetet e mëdha)

| Nr. | Algoritmi | Për çka shërben | Në kod |
|---:|---|---|---|
| 1 | Preprocessing me **Dijkstra** | Largësitë nga depoja dhe kufiri i sipërm i pikëve | `City.prepare`, `dijkstra` |
| 2 | **Greedy me look-ahead** | Ndërton turet, rrugë pas rruge | `tour` |
| 3 | **Divide and conquer** | E ndan problemin sipas kamionëve S, M dhe L | `plan_shared`, `plan_by_class` |
| 4 | Heqja e xhirove të kota | I shkurton turet pa kërkim shtesë | `without_detours` |

### 1. Preprocessing me Dijkstra

Dijkstra ekzekutohet dy herë nga depoja: një herë për vajtjen dhe një herë për kthimin.
Kështu dihet për çdo rrugë sa zgjat të shkohet deri aty dhe të kthehet.

Pastaj çdo rrugë i caktohet kamionit më të vogël që mund ta pastrojë, që të mos ketë ujë të
humbur. Rrugët opsionale merren vetëm nëse i rrisin pikët.

### 2. Greedy me look-ahead

Kamioni është në një kryqëzim dhe zgjedh një rrugë të papastër. Para se ta zgjedhë, shikon
përpara:

- **Kthimi:** a arrin të kthehet në depo brenda kohës T pasi ta pastrojë?
- **Çka mbetet pas:** rrugicat pa vazhdim merren të parat, që të mos kthehet veçmas për to.
- **Rruga e radhës:** nëse në kryqëzim s'ka më rrugë të papastra, Dijkstra gjen më të
  afërtën. Kërkimi ndalet pas 1000 kryqëzimesh; atëherë kamioni niset te rruga më e largët
  nga depoja.

### 3. Divide and conquer sipas kamionëve

Problemi ndahet në pjesë të pavarura, një për secilin lloj kamioni. Secili lloj i pastron
vetëm rrugët e veta, pastaj turet bashkohen në një zgjidhje. Kur ka vetëm kamionë L, del një
pjesë e vetme. Kur ka disa lloje, ka dy mënyra:

- **Ka kohë të mjaftueshme:** ndërtohet një tur i përbashkët dhe secili lloj e ndjek atë.
  Kjo është më e shpejta.
- **Koha T është e shkurtër:** secili lloj e ndërton turin e vet, që është më i shkurtër.

Programi e zgjedh vetë mënyrën, duke krahasuar kohën e nevojshme me kohën që kanë kamionët.

### 4. Heqja e xhirove të kota

Në turin e përbashkët, nëse kamioni kthehet në një kryqëzim ku ka qenë dhe ndërkohë s'ka
pastruar asgjë, ajo xhiro hiqet.

## Algoritmet te `sintetike.cpp` (koha s'mjafton)

| Nr. | Algoritmi | Për çka shërben |
|---:|---|---|
| 1 | Preprocessing me **Dijkstra** | Koha më e shkurtër ndërmjet çdo dy kryqëzimeve |
| 2 | **Greedy insertion** | E fut çdo rrugë në turin dhe në vendin ku ia vlen më së shumti |
| 3 | **Përmirësim lokal** (threshold accepting) | I rregullon turet pjesë-pjesë |

**Greedy insertion.** Për çdo rrugë shikohen të gjitha turet dhe të gjitha vendet në to.
Zgjidhet vendi me vlerën më të lartë: pikët që sjell rruga, minus koha shtesë që kushton. Së
pari futen rrugët e detyrueshme, pastaj opsionalet. Rrugët që kamioni i përshkon gjithsesi
pastrohen falas.

**Përmirësimi lokal.** Në një vend të qytetit priten copa të shkurtra nga turet më të afërta
dhe rrugët futen përsëri me greedy insertion. Ndryshimi pranohet nëse s'është më i keq se një
prag. Pragu zvogëlohet deri në zero, prandaj në fund pranohen vetëm ndryshimet që s'e
përkeqësojnë zgjidhjen. Punohet në dy faza:

1. Vetëm rrugët e detyrueshme, derisa të gjitha të kenë vend.
2. Edhe rrugët opsionale, pa hequr asnjë të detyrueshme.

Te `m` faza e dytë vazhdoi edhe pesë herë nga zgjidhja më e mirë, me prag më të ulët. Kjo i
rriti pikët nga 0.799 në 0.803.

**Pa rastësi.** Vendi ku pritet, gjatësia e copave dhe renditja ndjekin cikle fikse sipas
numrit të raundit. Provohen disa variante me konstante të ndryshme fikse dhe merret më i miri.

**Kompleksiteti.** Numri i raundeve është një konstante herë M. Një raund shikon më së shumti
O(M) rrugë dhe O(M + C) vende për secilën. Gjithsej O(M² · (M + C)), pra polinomial.

## Kontrolli

Pas shkrimit, zgjidhja lexohet prapë nga skedari dhe kontrollohet me rregullat e
problemit: nisja dhe kthimi në depo, koha T, drejtimi i rrugëve, lloji i kamionit dhe
rrugët e detyrueshme. Pikët llogariten me formulën zyrtare (`check` dhe `score`).

Kur çdo rrugë e dobishme është pastruar nga kamioni i duhur, pikët janë të barabarta me
kufirin e sipërm dhe programi ndalet.

## Kompleksiteti i `gara.py`

N është numri i kryqëzimeve, M numri i rrugëve.

| Hapi | Kompleksiteti |
|---|---|
| Preprocessing | O(M log N) |
| Turi greedy: O(M) kërkime, secili O(M log N) | O(M² log N) |
| Heqja e xhirove | lineare në gjatësinë e turit |

Provohen më së shumti 7 plane, pra një numër konstant. Në total: **O(M² log N)** në rastin më
të keq. Në praktikë është shumë më i shpejtë, sepse rruga e radhës është zakonisht afër.

## Si ekzekutohet

Instancat sintetike, me një komandë:

```powershell
pip install ziglang      # vetëm një herë, nëse s'ka kompilues C++
python run.py
```

Skripti e kompilon `sintetike.cpp`, i zgjidh instancat te `instances_sintetike`, i kontrollon
zgjidhjet dhe i shkruan pikët në ekran dhe te `results_sintetike/results.csv`. Zgjidhja e re
ruhet vetëm nëse është më e mirë se ajo e ruajtur. Ka edhe dy mënyra tjera:

- `python run.py --kontrollo` vetëm i kontrollon zgjidhjet e ruajtura dhe tregon pikët.
- `python run.py --plote` e përsërit kërkimin e gjatë që dha rezultatet në tabelë (disa minuta).

Qytetet e mëdha:

```powershell
python gara.py instances_sml --out results_sml
```

Në vend të folderit mund të jepet edhe një ose disa skedarë `.txt`.
