# Street Cleaning – zgjidhja për garën

Grupi: Bleron, Donart dhe Edison

E gjithë zgjidhja është në një skedar, [`gara.py`](gara.py). Përdor vetëm librarinë
standarde të Python (3.10 ose më e re). Algoritmi është **polinomial** dhe **pa rastësi**:
e njëjta hyrje jep gjithmonë të njëjtën dalje.

## Rezultatet

| Instanca | Kamionët | Pikët | Kufiri i sipërm | Koha |
|---|---|---:|---:|---:|
| DE-Dortmund | 44 L | 0.483828 | 0.483828 | 0.8 s |
| KR-Gimhae | 40 L | 0.481331 | 0.481331 | 0.3 s |
| ZA-Pretoria | 117 L | 0.483499 | 0.483499 | 2.4 s |

Koha përfshin leximin, zgjidhjen dhe shkrimin, në një laptop me një proces. Zgjidhjet janë
te [`results_2`](results_2).

Të tria zgjidhjet janë valide dhe e arrijnë kufirin e sipërm, pra s'ekziston zgjidhje me më
shumë pikë. Kufiri është rreth 0.48 sepse këto qytete kanë vetëm kamionë L, që harxhojnë ujë
kot në rrugët që kërkojnë pak.

## Algoritmet e përdorura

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
vetëm rrugët e veta, pastaj turet bashkohen në një zgjidhje. Te këto tri instanca ka vetëm
kamionë L, prandaj del vetëm një pjesë. Kur ka disa lloje, ka dy mënyra:

- **Ka kohë të mjaftueshme:** ndërtohet një tur i përbashkët dhe secili lloj e ndjek atë.
  Kjo është më e shpejta.
- **Koha T është e shkurtër:** secili lloj e ndërton turin e vet, që është më i shkurtër.

Programi e zgjedh vetë mënyrën, duke krahasuar kohën e nevojshme me kohën që kanë kamionët.

### 4. Heqja e xhirove të kota

Në turin e përbashkët, nëse kamioni kthehet në një kryqëzim ku ka qenë dhe ndërkohë s'ka
pastruar asgjë, ajo xhiro hiqet.

## Kontrolli

Pas shkrimit, zgjidhja lexohet prapë nga skedari dhe kontrollohet me rregullat e
problemit: nisja dhe kthimi në depo, koha T, drejtimi i rrugëve, lloji i kamionit dhe
rrugët e detyrueshme. Pikët llogariten me formulën zyrtare (`check` dhe `score`).

Kur çdo rrugë e dobishme është pastruar nga kamioni i duhur, pikët janë të barabarta me
kufirin e sipërm dhe programi ndalet.

## Kompleksiteti

N është numri i kryqëzimeve, M numri i rrugëve.

| Hapi | Kompleksiteti |
|---|---|
| Preprocessing | O(M log N) |
| Turi greedy: O(M) kërkime, secili O(M log N) | O(M² log N) |
| Heqja e xhirove | lineare në gjatësinë e turit |

Provohen më së shumti 7 plane, pra një numër konstant. Në total: **O(M² log N)** në rastin më
të keq. Në praktikë është shumë më i shpejtë, sepse rruga e radhës është zakonisht afër.

## Si ekzekutohet

```powershell
python gara.py <instanca.txt ose folderi> --out results
```

Mund të jepen disa instanca njëherësh. Te folderi `results` krijohen
`<qyteti>_solution.txt` për çdo instancë dhe `results.csv` me pikët, kufirin dhe kohën.
