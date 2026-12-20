# Strefa Zero 0.7 — iteracja I11

Uruchom `StrefaZero.exe`. Zachowaj `SDL3.dll`, `assets/` oraz `licenses/` w tym samym folderze.

`StrefaZero.exe --help` wypisuje opcje gry. Pokrętła eksperymentów (`--gpu-*`, `--physics-threads`, `--shader-cache`) oraz walidacje przyjmuje `StrefaQA.exe`, budowany ze źródeł obok gry (`./scripts/build.ps1`) i nie dołączany do paczki gracza. Większość tych ustawień jest też dostępna w Laboratorium GPU i ustawieniach gry.

Menu: 01 Misja GPU, 02 Laboratorium GPU, 03 Model referencyjny (CPU), 04 Ustawienia (z podglądem motywu), 05 O projekcie, 06 Zakończ.

## Misja GPU

Wybierz **01 Misja GPU**. Bezpośredni start: `StrefaZero.exe --mission`.

Zniszcz trzy czerwone tarcze i dotrzyj do zielonego wyjścia po prawej. Pomarańczowe przegrody można przestrzelić lub wysadzić. Nad zbiornikiem przeleć plecakiem, otwórz zaporę, a następnie zniszcz dno silosu piasku. Szara konstrukcja pozostaje stała. Postać stoi na usypach, rozpycha ziarna, unosi się w wodzie i opada w lżejszym oleju. Jest niewrażliwa na obrażenia.

A/D lub strzałki — ruch; Spacja — skok; PPM — plecak; LPM — strzał aktywną bronią (karabin, strzelba) lub rzut ładunku C4; 1/2/3 lub kółko — wybór broni; E lub F — detonacja C4; R — przeładuj; G — granat; F5 — reset; Esc — menu. Celowanie oraz plecak działają również z kursorem poza planszą w aktywnym oknie; kontrolki interfejsu zachowują przechwycenie wejścia. Utrata fokusu zatrzymuje symulację.

Przycisk **Arena – Sparing** w HUD misji otwiera pusty ring z nieruchomym sparingpartnerem: próbę ustawienia i ruchu bez broni. Działa ruch, skok, plecak i celowanie; partner nie ma jeszcze kolizji. F5 zaczyna Arenę od nowa, **Klasyczna** wraca do misji z tarczami (także od nowa).

Wymagane OpenGL 4.3; na starszym sterowniku działa tylko model referencyjny (CPU). Misja ma 3096 cząstek początkowych, a gruz powstaje z niszczonych przegród. Pełna pula 32768 cząstek jest limitem pojemności, nie gwarancją utrzymania 120 kroków/s na każdym GPU. Pomiary i ograniczenia: `REPORT.md`.

## Laboratorium GPU

W menu wybierz **02 Laboratorium GPU**. Domyślnie uruchamia się klepsydra. Na liście scen są też „Olej pod wodą” i „Kropla oleju”. Bezpośredni start: `StrefaZero.exe --gpu-laboratory`.

Piasek, popiół i metalowe drobiny poruszają się z ciągłymi pozycjami, zderzają i tworzą usypy. LPM dodaje wybrany materiał, PPM usuwa, kółko zmienia pędzel. Spacja pauzuje, F wykonuje pojedynczy krok. Możesz rysować ściany, wybrać scenę lub zacząć od pustej planszy. Narzędzie „Detonator” (lista „NARZĘDZIE”) zamienia LPM w wybuch pod kursorem: suwaki ustawiają promień i energię, kółko zmienia promień. Lżejsze ziarna lecą dalej (popiół najdalej, metal najbliżej). Na jeden krok przypada do 8 wybuchów, kolejne czekają na następny krok. Podczas nagrywania Detonator jest wyłączony, bo nagranie nie zapisuje wybuchów. Rysowane ściany są niezniszczalne; zniszczalny teren ma scena „Misja treningowa”, w której wybuch działa jak w misji (jeden na krok, gruz startuje bez prędkości). Woda i olej korzystają z PBF; wybierz zbiornik, przerwaną zaporę, naczynia połączone lub mieszankę z piaskiem. Limit: 32768 cząstek łącznie. Panel można przewijać.

GPU wykonuje fizykę i rysowanie; krok czasu wynosi 1/120 s z podkrokami kontaktów. Panel pokazuje czas GPU i ewentualny pominięty czas. Wymagane OpenGL 4.3. Przy starszym sterowniku nadal działa model referencyjny (CPU) na OpenGL 3.3; ten tryb zgodności wymusza parametr `--opengl33`.

**Woda i olej działają na GPU. Ogień, gazy, temperatura i reakcje mają referencyjną wersję w modelu referencyjnym (CPU), a od I10 także opcjonalną, eksperymentalną termikę GPU, domyślnie wyłączoną: włącz ją w Laboratorium GPU albo parametrem `--gpu-thermal on` programu StrefaQA (opis w sekcji o termice poniżej).** Misja GPU używa nowego modelu. Opis i wyniki: REPORT.md w paczce Windows.

## Model referencyjny (CPU)

Wybór scen i map pól znajduje się po prawej. Najedź kursorem na świat, aby obejrzeć temperaturę, ciśnienia, prędkości, masę, paliwo i tlen. Panel można przewijać. LPM rysuje, PPM usuwa, kółko zmienia pędzel, Spacja zatrzymuje czas, F wykonuje pojedynczy krok.

Rozwiń „Diagnostyka”, aby sprawdzić zbieżność solvera ciśnienia (PCG), bilanse oraz czasy cieczy, ciśnienia, gazów i ciepła. Wersja 0.4.2 korzysta domyślnie z maksymalnie dwóch wątków fizyki, zoptymalizowanego PCG oraz poprawionego transportu cieczy. Okno nadal działa niezależnie od symulacji. Ciężka scena może pracować poniżej 60 kroków/s; audyt CPU znajduje się w docs/reports/PERFORMANCE_AUDIT.md paczki źródłowej.

Aby porównać cztery wątki, uruchom `StrefaQA.exe --laboratory --physics-threads 4`. Wybór 1–4 nie zmienia szybkości czasu gry ani współczynników materiałów; zmienia podział pracy CPU.

19 materiałów i gumka: kamień, piasek, woda, olej, drewno, ogień, dym, para, kwas, lawa, gaz, węgiel, proch, termit, nitrogliceryna, metal, lód, stopiony metal, popiół. Temperaturę obliczamy w K, pokazujemy w °C; ciśnienie i masa mają jednostki modelu gry.

„Nagrywaj co 3 kroki” zapisuje klatki BMP i CSV w katalogu profilu, pod `recordings/`. Po zatrzymaniu otwórz `index.html` z tego folderu. Nagranie odtwarza się z szybkością 20 FPS. Dla długich sesji zaplanuj wolne miejsce: około 3,7 MB na sekundę nagrania.

## Sceny i benchmark bez okna

```powershell
./StrefaPhysics.exe --scene all --ticks 180 --output recordings --record
./StrefaPhysics.exe --scene chain --ticks 600 --output benchmark
```

Otwórz `recordings/index.html`. `summary.csv` zawiera percentyle czasu fizyki, bilanse i zbieżność solvera. Brak zbieżności PCG jest raportowany również w laboratorium. Laboratorium oblicza fizykę osobno od obsługi okna. Panel pokazuje rzeczywiste kroki/s; ciężkie sceny mogą działać wolniej niż 60 kroków fizyki/s, przy płynnie działających kontrolkach.

Windows x64, OpenGL 4.3 (na 3.3 tylko model referencyjny CPU). C++23 / SDL 3.4.18 / Dear ImGui 1.93.0. Licencje bibliotek i czcionek: `licenses/`. Kod i dokumentacja modeli są w repozytorium projektu. To prototyp fizyki i misji; nie zawiera botów ani multiplayera.


## Wspólna scena gry i narzędzi (I05)

„Misja GPU” oraz „Laboratorium GPU” otwierają ten sam świat. Na pierwszym wejściu wybierana jest misja lub klepsydra; późniejszy powrót z menu zachowuje stan. W misji użyj przycisku „Laboratorium GPU”, a w laboratorium „Widok gry (Misja GPU)”. Pauza jest wspólna. Reset, wybór innej sceny i rozpoczęcie nowej misji są jawnymi działaniami.

W Laboratorium GPU można malować również na misji, zatrzymać ją i wykonać jeden krok. Arena – Sparing jest tam tylko nieruchomym podglądem; narzędzia wracają po wybraniu innej sceny. Opcjonalna termika i gazy działają w tym samym świecie GPU. Model referencyjny (CPU) jest osobnym narzędziem, tworzonym dopiero po otwarciu; nie dostaje nowych funkcji ([ADR 0001](adr/0001-rola-modelu-cpu.md)).

„Nowe nagranie (reset sceny)” rozpoczyna zapis poleceń. „Zapisz nagranie + obraz” eksportuje `session.txt`, `metrics.csv` i `preview.bmp` do `recordings/gpu-…/` w profilu. „Odtwórz ostatnie nagranie” wykonuje zapis wsadowo i pozostawia scenę zatrzymaną. „Zapisz i zakończ nagrywanie” kończy zapis, a „Zakończ bez zapisu” odrzuca nagranie. Areny nie można nagrywać ani włączyć podczas nagrywania. Limit to 65536 poleceń.

Opcjonalny cache shaderów: `StrefaQA.exe --mission --shader-cache on`. Domyślnie wyłączony; uszkodzone/niezgodne wpisy są odrzucane, po czym programy kompilują się ze źródeł.

## Sterowanie i reguły I06

Amunicja, granaty, przeładowanie i wynik mają wspólny stan dla gry i narzędzi. Krótkie naciśnięcia zachowują się także między krokami symulacji. Skok ma tolerancję około 83 ms po utracie podparcia i bufor 100 ms przed lądowaniem; pauza lub utrata fokusu kasują oczekujący skok. Granaty i ładunki C4 mają wspólny odstęp 250 ms. Strzelba (6 naboi, 0,5 s między strzałami) wystrzeliwuje wachlarz 5 śrucin, które z bliska kruszą przegrody dwa razy mocniej niż karabin; odrzut odpycha żołnierza, a strzał w podłogę podrzuca go do góry. Ładunek C4 (2 sztuki) leci wolno, przykleja się do pierwszej ściany i wybucha mocniej od granatu dopiero po detonacji; zniszczenie ściany pod nim sprawia, że spada. Detonacja odpala tylko ładunki, które już się przykleiły (lub spadają po utracie podparcia); ładunek w locie czeka na następne naciśnięcie E. Każda śrucina trafiająca tarczę odbiera jej 1 punkt, więc strzał z bliska może zniszczyć tarczę od razu.

Skuteczne trafienie potwierdzają cztery krótkie kreski przy celowniku, a zniszczenie tarczy — rozchodzący się podwójny znak z napisem `CEL ZNISZCZONY`. Zniszczona tarcza pozostaje wrakiem, który zatrzymuje pociski. Zachowano efektywne tempo broni poprzedniej wersji: 13 ticków karabinu oraz 181 ticków przeładowania. Bieżące wyniki i ograniczenia wydajności opisuje raport I06. Diagnostyka kontraktu: `StrefaQA.exe --gameplay-check --profile wyniki-i06`.

## I07 — opcjonalna fizyka cieczy

Domyślny profil `legacy` zachowuje ustawienia I06. Eksperymentalny profil `balanced` dodaje ważone granice, napięcie 2D, adhezję i ograniczoną wirowość: `StrefaQA.exe --mission --gpu-fluid-profile balanced`. Profil jest dostępny tylko w StrefaQA (eksperymentalny, poza budżetem). Nagrania v2 zawierają konfigurację fizyki; starsze nagrania v1 wymagają `legacy`.

Walidacja: `StrefaQA.exe --gpu-fluid-check --gpu-fluid-profile balanced --profile wyniki-i07`. Wyniki, koszt i ograniczenia: [I07_FLUID_QUALITY.md](reports/I07_FLUID_QUALITY.md).

## Obraz wody I08

W ustawieniach („Obraz wody”) lub w Laboratorium GPU wybierz jakość obrazu: Podstawowy, Standardowy lub Wysoki. Zmiana nie resetuje sceny i jest zapisywana w `settings.ini`. Przy uruchamianiu StrefaQA można użyć `--gpu-render-quality basic|standard|high`. Podstawowy pozostaje domyślny na podstawie pomiarów GTX 1650. Profile fizyki `legacy`/`balanced` są osobnym ustawieniem. [Raport I08](reports/I08_SCENE_RENDERER.md).

## Efekty I09

Domyślne VFX low mają pulę 16 384. Wybór efektów w ustawieniach, Laboratorium GPU i misji działa bez resetowania fizyki i jest zapisywany w `settings.ini`. Z wiersza poleceń: `StrefaQA.exe --mission --gpu-vfx-quality low`, `high` lub `off`. Jakość wody i fizyki wybiera się osobno. Szczegóły odbioru: [I09_GPU_VFX.md](reports/I09_GPU_VFX.md).

Odbiór wydajności I09 pozostaje otwarty: końcowy najgorszy segment low dodał 0,678 ms przy limicie 0,25 ms. Szczegóły i warunki pomiarów są w raporcie I09.

## Termika I10

Uruchom `StrefaQA.exe --gpu-thermal-scene fire` (albo `oil`, `quench`, `phases`). W Laboratorium GPU można włączyć „Termika i gazy (eksperymentalne)”, wybrać scenę i nacisnąć „Wczytaj scenę termiki”; „Reset sceny” przywraca wczytaną scenę termiki. Włączenie dotyczy tylko bieżącej sesji. Dostępne są grzanie, chłodzenie, dodawanie drewna/lodu/lawy oraz gazów. Widoki pokazują temperaturę, ciśnienie projekcji, prędkość, tlen i paliwo; inspektor podaje tick ostatniej gotowej próbki. Pauza i pojedynczy krok obejmują też termikę.

W misji użyj `StrefaQA.exe --mission --gpu-thermal on`. Domyślnie jest `off`, ponieważ budżet wydajności nie został spełniony. CPU i fallback GL 3.3 zachowują dotychczasową termikę referencyjną. Zakres materiałów, testy i wyniki: [I10_GPU_THERMAL.md](reports/I10_GPU_THERMAL.md).

## Oświetlenie I11

`StrefaQA.exe --mission --gpu-lighting-quality low` włącza światło, HDR, subtelny bloom i styl piasku. `high` dodaje miękkie cienie; `off` zachowuje dotychczasowy obraz. W Laboratorium GPU wybierz „ŚWIATŁO (eksperymentalne)” (albo „Oświetlenie” w ustawieniach); włączenie zapisuje się na stałe dopiero po „Zapisz na stałe”, inaczej działa tylko w tej sesji; bloom, winieta, wstrząs i aberracja mają osobne suwaki. Wstrząs i aberracja są początkowo wyłączone. Wilgoć piasku jest wizualna, utrzymuje się po wyjściu z wody i wysycha w tickach.

I11 pozostaje domyślnie wyłączone; odbiór wydajności: otwarty. Termika I10 jest oddzielną opcją. [Raport I11](reports/I11_LIGHTING.md) opisuje testy, pomiary i ograniczenia.
