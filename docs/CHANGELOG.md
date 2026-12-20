# Historia zmian

Od najnowszych. Szczegóły, pomiary i ograniczenia każdego etapu są w [raportach](reports/); surowe dane w repozytorium [strefa-zero-measurements](https://github.com/maershal/strefa-zero-measurements).

## Arena – Sparing, część 2: wybór w HUD, odmowy nagrywania i podgląd w laboratorium

W HUD misji jest przycisk „Arena – Sparing”, a w Arenie „Klasyczna”. Oba zaczynają wybrany wariant od nowa; F5 powtarza
wybrany wariant w nowej generacji, a sama zmiana widoku niczego nie resetuje. HUD Areny nie pokazuje tarcz, amunicji
ani podpowiedzi o broni. W Laboratorium GPU Arena jest nieruchomym podglądem: bez kroków, pędzla i Detonatora; narzędzia
wracają po wybraniu innej sceny.

Nagrania v1–v3 nie zapisują wariantu, więc Arena nie włącza się podczas nagrywania, a nagrania nie można zacząć
w Arenie. Odmowa podaje powód i nie resetuje sceny. Nowe przyciski „Zapisz i zakończ nagrywanie” i „Zakończ bez zapisu”
w laboratorium kończą nagranie (wcześniej trwało do odtworzenia lub zamknięcia świata). HUD misji pokazuje teraz
komunikaty aplikacji przez 8 s na planszy, bez zmiany jej rozmiaru.
Przebiegi GPU na tick bez zmian (misja klasyczna 100, Arena 74). Sprawdzenia: `gpu.arena`, `gpu.mission_ui_quick`,
`app.shared_session`.

## Arena – Sparing, część 1: stan w buforze 6 i stojący rywal (tylko QA)

Nowy wariant sceny misji `game::MissionVariant::arena` (w `SceneConfiguration`, `MissionConfig` i `GameplaySession`):
pusty ring ze stałą podłogą, gracz i nieruchomy rywal w czerwonym stroju z uniesioną gardą. Ruch, skok, plecak
i celowanie działają jak w misji; wejście broni nie dociera do reguł, broni nie widać, a tarcz, wyjścia i wyniku nie ma.
Rywal jest na razie tylko rysowany: nie ma kolizji, więc gracz przez niego przechodzi.
Wariantu nie można jeszcze wybrać w HUD, a nagrywanie go nie obsługuje: wybór, odmowy nagrywania i nieruchomy podgląd
w laboratorium to część 2.

Za sekcją wybuchów bufora 6 jest nowa sekcja `ArenaState` (bajty 14464–15760, +1296 B): nagłówek i 16 miejsc na rywali
po 80 B. ID 0 to gracz z `MissionState`, aktywny jest tylko ID 1. Poza Areną sekcja jest wyzerowana. Dotychczasowe
offsety, bindingi 0–7, `MissionSnapshot`, komunikaty 64 B i odczyt nagrań v1–v3 bez zmian. Przebiegi GPU na tick:
misja klasyczna 100 -> 100, Arena 74 (ring nie ma cieczy, więc ich przebiegi odpadają). Po powrocie z Areny misja
klasyczna ma tyle samo przebiegów i uniformów na tick oraz wywołań GL na klatkę co przed wejściem. Nowe sprawdzenie
`StrefaQA --gpu-check arena` (CTest `gpu.arena`).

## Geometria trafień żołnierza (C01)

Nowa funkcja `soldierHit` (`assets/shaders/soldier_hit.glsl`, w C++ `game::body_hit`) zwraca dla pozy z ticka
i odcinka ataku brak trafienia albo pierwsze wejście: `u` od 0 do 1, punkt i strefę (głowa z hełmem, tułów, plecak,
bliższa i dalsza ręka, bliższa i dalsza noga). Kształty to kapsuły wpisane w prostokąty rysowane przez `mission.vert`;
broń, płomień i cień nie są ciałem. Wygrywa najmniejsze `u`, a remis (do 0,001 px, także start wewnątrz ciała)
rozstrzyga kolejność rysowania od przodu: bliższa ręka, głowa, kamizelka, bliższa noga, biodro (tułów), plecak,
dalsza ręka, dalsza noga. Styczność liczy się jako trafienie. Ten sam kod kompilują testy (`game.input_pose`)
i `mission.comp`, ale misja jeszcze go nie wywołuje: rozgrywka, kapsuła ruchu i przebiegi GPU na tick bez zmian.

## Potwierdzenie trafienia przy celowniku w Misji GPU (A1)

Przy celowniku pojawia się znak, gdy strzał lub wybuch naprawdę odebrał tarczy HP: cztery krótkie kreski dla
trafienia (12 ticków), rozchodzący się podwójny znak i napis `CEL ZNISZCZONY` dla zniszczenia (24 ticki; przy kilku
tarczach w jednym ticku z liczbą, np. `×2`). Śruciny jednego ticku dają jedno potwierdzenie, a zniszczenie ma
pierwszeństwo: zwykłe trafienie nie skraca widocznego znaku zniszczenia. Trafienie we wrak, ściana, odrzucony strzał,
powtórzony pakiet i pakiet sprzed F5 niczego nie pokazują. Stan (`game::HitConfirmation` w `GameplayState`) powstaje
w `GameplaySession::consume`, a wiek liczy się od `acknowledged_tick`, więc nie zależy od FPS, jakości efektów ani
asynchronicznego HUD. Błysk tarczy, wynik, zdarzenia, nagrania i obraz renderera świata bez zmian; przebiegi GPU na
tick bez zmian. Przypadki sprawdzają `game.protocol` i `ui.input_clamp`.

## Poprawki po GAME-3 część 1: zasięg C4, shotgun jump, strzały z bliska, efekty awaryjne

- Przy `Efekty = Wyłączone` awaryjny błysk lufy, płomień plecaka i fala wybuchu znów są widoczne: shader aktorów
  ukrywa je tylko wtedy, gdy system VFX jest naprawdę włączony.
- Wybuch rani tarcze i odpycha gracza w swoim promieniu (granat 20, C4 28) zamiast stałych 20 px; przy wybuchach
  wsadowych (`batched_blasts`) każdy wybuch ticku działa na gracza i tarcze, a tarcza dostaje co najwyżej jedno
  trafienie na tick. Bez wsadów granat działa jak dotąd; laboratorium bez zmian.
- Ciąg plecaka nadal kończy się na 90 px/s w górę, ale nie ścina już odrzutu strzelby ani impulsu wybuchu; górny
  limit prędkości to 120 px/s, jak przy pomiarze prędkości ciała. Strzał w podłogę podnosi gracza wyraźnie wyżej
  niż skok, strzał w trakcie skoku jeszcze wyżej.
- Strzał z bliska: strzelba z lufą w ścianie uszkadza ją za 10 (5 śrucin po 2), a karabin i strzelba trafiają
  tarczę leżącą między barkiem a wylotem lufy zamiast wypuszczać pocisk za nią.
- Broń przy celowaniu w lewo nie jest już rysowana do góry nogami.

`StrefaQA --gpu-check weapons` sprawdza też zasięg C4 (tarcza 24 px trafiona, 32 px nie) i wysokość skoku ze
strzelbą względem zwykłego skoku. Liczba przebiegów GPU na tick się nie zmienia.

## GAME-3, część 1: strzelba i ładunek C4 w Misji GPU

Gracz ma trzy bronie: karabin (1), strzelbę (2) i ładunek C4 (3), przełączane klawiszami lub kółkiem; pasek broni
w HUD pokazuje zapasy i uzbrojone ładunki. Strzelba (`CommandKind::shotgun`, 6 naboi, 0,5 s, przeładowanie R)
wystrzeliwuje 5 śrucin w stałym wachlarzu (bez losowości) z puli pocisków; przez pierwsze 0,1 s lotu śruciny
uszkadzają przegrody za 2 zamiast 1. Odrzut 110 px/s przeciwnie do celowania pozwala na „shotgun jump”. C4
(`c4_place`, 2 sztuki) leci z prędkością 60 px/s, przykleja się do pierwszej ściany w puli granatów (stan w `info.x`,
bez nowych buforów) i wybucha tylko po `c4_detonate` (E lub F) przez tę samą ścieżkę wybuchu misji co granat
(promień 28, impuls 110) ze zdarzeniem `EventKind::explosion`. Detonacja odpala tylko ładunki przyklejone (albo
spadające po zniszczeniu podparcia); ładunek jeszcze w locie czeka na następną detonację, więc E w chwili rzutu nie
odpala C4 w ręku żołnierza. Każda śrucina trafiająca tarczę zadaje 1 punkt, więc pełny strzał z bliska niszczy
tarczę (3 HP) naraz. Kontrakty bez zmian: `WorldCommand`/`WorldEvent`
64 B, `CommandBatch` 256 B, `MissionSnapshot` 272 B; zapas strzelby i C4 jest spakowany w `inventory[1]`
(`game::Stock`). Wybór broni i detonacja to nowe bity przycisków (32–256); nagrania v1–v3 mają tylko bity 1–16
i odtwarzają się bez zmian, a wczytywanie przyjmuje teraz wartości do 511. Liczba przebiegów GPU na tick się
nie zmienia. Nowe sprawdzenie `StrefaQA --gpu-check weapons` (CTest `gpu.weapons`).

## QA poza binarką gracza, krok 2: skrypty testów okna, próbki profilu i lista scen benchmarku (#39)

`ScenarioRunner` (przyjaciel `Application`) zniknął. Skrypty testów okna dostają aplikację przez jawny
`ScenarioContext` (`src/app/scenario_context.hpp`: pola, które skrypt może czytać lub zmieniać) zamiast dostępu do
jej prywatnych pól. W `strefa_app` zostały tylko dwa testy `StrefaZero` (`--smoke-test`, `--mission-smoke-test`)
i zapis `progress.txt` (`WindowTest`, `src/app/window_test.cpp`); testy laboratorium CPU i GPU, wspólnej sesji,
`mission_quick` i błędów trybów są obserwatorami klatki w `strefa_diagnostics` (`qa_window_scripts.cpp`), z nowymi
haczykami `before_frame`, `check` i `progress_stage`. `gpu::write_profile_samples` jest w `strefa_diagnostics`
i wywołuje go rejestrator profilu klatek. Parser opcji przechowuje listę `--scene-benchmark` jako tekst; listę scen
sprawdza `StrefaQA` zaraz po parsowaniu (`QaHooks::options`, ten sam komunikat i kod wyjścia co błąd parsera),
a `BenchmarkScene` i parser listy są w `strefa_benchmark_report`. Pliki i kolumny raportów bez zmian. Krótki
przebieg testu okna GPU (mniej niż 30 klatek) kończy się teraz błędem z komunikatem zamiast awarii (#124). Symbole QA
w `StrefaZero` 21 → 0, `application.cpp` 1126 → 1111 linii, `Application::run()` 443 → 415, krawędzie
`launch -> gpu` 3 → 2 i `launch -> sim` 2 → 1.

## Ogień v2: dwustopniowe spalanie drewna w termice GPU (#112)

Rozgrzane drewno w termice GPU najpierw pirolizuje (bez tlenu oddaje gaz palny i zostawia węgiel drzewny), a gaz
spala istniejąca reakcja gazu palnego, więc płomień siedzi nad drewnem i gaśnie bez tlenu. Węgiel drzewny (materiał
`coal`) utlenia się powoli do popiołu. Parametry są w rejestrze (`[[pyrolysis]]` w `src/sim/materials.toml`,
makra `WOOD_PYROLYSIS_*` w `materials.glsl`). Liczba przebiegów GPU na tick się nie zmienia. Nowe sprawdzenie
`StrefaQA --gpu-check thermal-kiln` (CTest `gpu.thermal_kiln`): w zamkniętej komorze płomień gaśnie i zostaje węgiel,
w otwartej gaz z pirolizy spala się na bieżąco, a bilanse masy i energii trzymają się z błędem ≤ 3·10⁻⁷.
Licznik paliwa termiki liczy węgiel drzewny w rekordzie drewna. Naprawiony błąd bilansu energii
w spalaniu gazu palnego (od I10, bez testu): reakcja odejmowała entalpię zużytego tlenu, której nie dodawała.
Termika pozostaje domyślnie wyłączona. Model nie ma odpowiednika w modelu CPU (#111). Raport:
[FIRE_V2_WOOD](reports/FIRE_V2_WOOD.md).

## QA poza binarką gracza, krok 1: benchmark scen i profil klatek (#39, #52)

Pętla klatki `Application` ma punkt rozszerzenia dla kodu QA: obserwatory klatki (`FrameObserver`,
`src/app/frame_observer.hpp`) przekazywane przez `LaunchConfig::observers`, z haczykami po aktualizacji symulacji,
na końcu klatki (wiersz profilu) i po pętli. Widzą aplikację tylko przez `FrameView`. Rejestrator i sterownik
benchmarku scen (`scene_benchmark_run.cpp`) oraz zapis `frame-timings.csv` (wcześniej w `ScenarioRunner`) są teraz
w `strefa_diagnostics`; `StrefaQA` podaje je do `app::run` jako `QaHooks::window`. Statystyki i wiersze CSV benchmarku
są w nowej bibliotece `strefa_benchmark_report` (bez SDL, test `app.scene_benchmark`); w `strefa_launch` zostaje
tylko parser listy scen. Pliki i kolumny raportów bez zmian. Symbole QA w `StrefaZero` (`strefa_zero_qa_symbols`)
35 → 21, `application.cpp` 1196 → 1126 linii. Zostają `ScenarioRunner`, `write_profile_samples` i parser scen
benchmarku w opcjach gracza.

## B3: pozostałe shadery termiki i `thermal_phase()` na nazwach z rejestru

`thermal.comp`, `thermal_reduce.comp`, `thermal_draw.frag` i `lighting_thermal.comp` używają makr `MATERIAL_*` i `*_TRANSITION_*`
z `materials.glsl` zamiast numerów materiałów i literałów 373.15/2256/1400/1811. Mapowanie rodzaju cząstki GPU na
materiał (`physicalMaterial` w `thermal.comp`) jest nowym generowanym makrem `PARTICLE_MATERIAL(k)`, z tej samej listy
`particle_materials` co `gpu::thermal_material()`. `gpu::thermal_phase()` czyta temperatury i ciepła utajone
z `sim::transitions`, a pojemności cieplne z `sim::properties()`. `thermal_events.comp` nie zawierał numerów
materiałów. Wartości są te same: skróty `thermal-bits` (GTX 1650) są identyczne przed zmianą i po niej. Bez zmiany
zachowania, opcji domyślnych i liczby przebiegów GPU. Zostają (#110): literały przemian w
`src/gpu/thermal_validation.inl` i numery rodzajów cząstek GPU w shaderach.

## B2: przemiany fazowe i stałe GLSL z rejestru materiałów

Rejestr `src/sim/materials.toml` opisuje teraz także przemiany fazowe (`[[transition]]`: lód → woda → para,
metal → stopiony metal, kamień → lawa, z temperaturą i ciepłem utajonym) oraz materiał modelu CPU dla każdego
materiału cząstek GPU (`particle_materials`). `scripts/gen_materials.py` generuje z nich tabelę `enthalpy_offsets`
(wyrażenie offset(from) + (c_from − c_to)·T + ciepło utajone, liczone przez kompilator), tabele `transitions`
i `particle_materials` oraz nowy plik `assets/shaders/materials.glsl` z makrami `MATERIAL_*` i `*_TRANSITION_*`. Są to makra, a nie zmienne
`const`, żeby shader kompilował się tak, jakby literały były wpisane wprost.
`sim::enthalpy_offset()` i `gpu::thermal_material()` czytają tabele zamiast ręcznych literałów, a
`thermal_common.glsl` używa nazw zamiast numerów materiałów i literałów 273.15/334/2256/1811/1400. Wartości są te
same co do bitu: `physics.thermal_contract` porównuje offsety z dawnymi wyrażeniami przez `static_assert`,
`sim.golden_master` się nie zmienia, a skróty `--gpu-check thermal-bits` (sceny `fire`, `control`, `idle`, 600
ticków, GTX 1650) są identyczne przed zmianą i po niej. `material_defines()` bez zmian. Zostaje w
[#110](https://github.com/maershal/strefa-zero/issues/110): numery materiałów w pozostałych shaderach termiki
i literały przemian w `gpu::thermal_phase()`.

## B1: rejestr materiałów w TOML

Identyfikatory materiałów modelu CPU (`sim::Material`) oraz tabele `materials` i `physical` nie są już pisane ręcznie:
źródłem jest `src/sim/materials.toml` (kolejność tabel `[[material]]` to ID), a `scripts/gen_materials.py` generuje
z niego `src/sim/material_tables.hpp`, który leży w repozytorium. Job `format` uruchamia skrypt z `--check` i pada,
gdy wygenerowany plik nie odpowiada rejestrowi. ID są tylko dopisywane: rejestr musi zaczynać się od listy
`PINNED_IDS` ze skryptu (ID są w nagraniach i indeksują tablice shaderów termiki), a ścieżki błędów skryptu sprawdza
`scripts/test-gen-materials.sh`. Typy wierszy są w `sim/material_types.hpp`, a `sim/material.hpp`
zostawia tylko funkcje dostępu i `enthalpy_offset`. Wartości są te same co do bitu (rejestr powstał skryptem z dawnych
tabel i został z nimi porównany), więc `sim.golden_master` i `material_defines()` się nie zmieniają. Zostaje do
zrobienia w [#110](https://github.com/maershal/strefa-zero/issues/110): `enthalpy_offset`, mapowanie
`thermal_material()` i indeksy materiałów w GLSL.

## Z10: indeks sąsiadów w kolejności stabilnych ID (determinizm solvera, krok 1)

Budowa indeksu sąsiadów dostała szósty przebieg (`neighbors.comp`, operacja 8): atomowy rozrzut zapisuje ID do bufora
roboczego, a nowy przebieg ustawia każdą cząstkę w jej komórce według rangi stabilnego ID. Kolejność wpisów komórki,
a z nią kolejność sum float w PBF i kontaktach, nie zależy już od wyścigu wątków GPU. Scena `control`
(`--gpu-check thermal-bits`: piasek i woda bez termiki) powtarza się bit w bit w jednym procesie i między procesami
(GTX 1650, 600 ticków); test `gpu.thermal_bits` teraz tego wymaga. Sceny z termiką nadal się rozjeżdżają (lista
aktywnych, przydział slotów przy narodzinach, dowiązania termiki; #95). Przebiegi na tick: misja 98 → 100, bo indeks
jest budowany dwa razy na tick. Wyniki solvera zmieniają się w granicach kolejności sumowania.

## Z09: rozbiór `ParticleWorld`, krok 2 — `Impl` we własnym nagłówku

Definicja `ParticleWorld::Impl` i jej pomocniki (`hash`, `seeded_position`, kontrola aliasów banków PBF) przeniesione
bez zmian z `world.cpp` do `gpu/world_impl.hpp`; pomocniki są teraz funkcjami `inline` w `strefa::gpu::detail`.
`world.cpp` 2054 → 1576 linii. Przygotowuje krok 3: ciała haków testowych mogą przejść do `strefa_diagnostics`.
Zachowanie, wywołania GL i liczniki bez zmian.

## Z09: rozbiór `ParticleWorld`, krok 1 — haki testowe poza klasą

21 z 30 haków testowych `ParticleWorld` (odczyty indeksu, ciał, cieczy, śladu diagnostycznego, termiki, próby PBF,
`restore_coupling_checkpoint`) to teraz funkcje wolne `strefa::gpu::test::*` w nowym nagłówku
`gpu/world_test_access.hpp`, z dostępem do stanu przez `detail::WorldAccess` (przyjaciel klasy). Deklaracje publiczne
klasy 88 → 67, haki 30 → 9; ciała funkcji bez zmian i na razie w `world.cpp`. Zachowanie, wywołania GL i liczniki bez
zmian. Plan dalszych kroków: [PLAN_ROZBIOR_PARTICLE_WORLD.md](plans/PLAN_ROZBIOR_PARTICLE_WORLD.md).

## Z09: domyślne iteracje solvera 5/11

Domyślna konfiguracja cieczy i ziaren to teraz 2 podkroki × 5 iteracji PBF / 11 kontaktu (było 8/12): najtańsza
konfiguracja, która w Z08 przeszła wszystkie bramki jakości we wszystkich powtórzeniach z zapasem. Tick misji ma 98
zamiast 114 dispatchy (GTX 1650: ok. −0,66 ms, −24%). `--gpu-fluid-substeps 2` daje nową konfigurację domyślną.
Nowa opcja StrefaQA `--gpu-fluid-iterations <PBF>/<kontakt>` (np. `8/12`) przywraca dawną liczbę iteracji, żeby
odtworzyć starsze nagrania: v2/v3 zapisują konfigurację cieczy i wymagają jej zgodności, v1 wymaga teraz jawnie 8/12
(`FluidOptions::legacy_iterations()`). Oczekiwane liczniki `gpu.instrumentation` i `gpu.neighbors` (dispatche,
przebudowy indeksu, redukcje sprzężenia) są liczone z liczby iteracji, nie wpisane na sztywno. `--gpu-check
iteration-sweep` sprawdza konfigurację domyślną zamiast 8/12. Miary I07 bez progów pogarszają się (energia kinetyczna
spoczywającego zbiornika ok. 2,4×, skupienia ok. 2,5×; [raport Z08](reports/Z08_SOLVER_ITERATIONS.md), sekcja
„Decyzja”).

## Z08: ile iteracji solvera trzeba (`--gpu-check iteration-sweep`)

Nowy pomiar `StrefaQA --gpu-check iteration-sweep` (`src/gpu/iteration_sweep.cpp`, CTest `gpu.iteration_sweep` w planie
quick): dla iteracji PBF/kontaktu 8/12, 7/11, 6/10, 6/8, 5/8, 4/6 przy 2 podkrokach uruchamia bez zmian istniejące
walidacje cieczy (I07 i `--gpu-liquid-test`), ziaren, przepływu, sprzężenia Q i misji, zapisuje PASS/FAIL per bramka,
miary I07 oraz GPU ms/tick i dispatche na tick misji i przerwania tamy (`STREFA_ITERATION_SWEEP_CONFIGS` i
`_GATES` zawężają przebieg; `scripts/profiling/profile-iteration-sweep.ps1`, `analyze-iteration-sweep.py`). GTX 1650:
ciecze przechodzą wszystkie bramki już przy 4 iteracjach PBF, wiąże penetracja ziaren (11 kontaktów zawsze, 10 na
granicy); najtańsza konfiguracja ze wszystkimi bramkami w powtórzeniach to 5/10 (114 → 94 dispatchy misji, −0,72 ms),
z zapasem 5/11 (−16 dispatchy, −0,66 ms) ([raport Z08](reports/Z08_SOLVER_ITERATIONS.md)).
Ustawienia domyślne, shadery i symulacja bez zmian.

## Termika GPU: dokładna bramka etapu gazu

Etap gazu termiki GPU (ops 9, 14, 10 × 32, 11, 12, 13) jest pomijany przez komendy indirect z zerem grup, gdy wiadomo, że nie zmieniłby ani jednego słowa: jego wejście (`gas0`, `gas1`, `flow`) jest bitowo równe wejściu ostatniego uruchomienia (migawka w osobnym buforze, 64 B na komórkę, przypiętym do bindingu 3 tylko dla op 8, który ją porównuje i odświeża; zadeklarowana w bloku `ThermalAux` podnosiła pamięć procesu na Mesa llvmpipe o gigabajty), ostatnie uruchomienie niczego nie zmieniło (ops 9, 11, 12, 13 zgłaszają zmiany), teren się nie zmienił (op 2), op 8 nie zmienił rekordu (oba banki komórek są wtedy równe) i CPU nie wymusił uruchomienia. Decyzję zapisuje jeden wątek nowego `thermal_gate.comp`. Nowe pola `ThermalOptions::gas_gate` (domyślnie włączona, gdy termika działa) i `gate_audit` (etap liczy się zawsze, bramka liczy zmiany etapów, które by pominęła) oraz liczniki `ThermalTotals::gate_*` (tylko `ThermalSystem::snapshot`). `thermal-bits` liczy też przebieg audytu i wymaga 0 naruszeń we wszystkich scenach; skróty `fire` i `idle` są identyczne z `main`. Nowy pomiar `StrefaQA --gpu-check thermal-gate` (ABBA w jednym procesie z sondami Z01, `scripts/profiling/profile-thermal-gate.ps1`, `analyze-thermal-gate.py`, CTest `gpu.thermal_gate` w planie quick). GTX 1650: tick −1,17 ms w scenie zimnej (−17,1%), −1,18 ms w pustym świecie (−33,3%), +0,15 ms w ogniu (+4,3%) i +0,16 ms w gaszeniu (+2,7%), gdzie gaz nigdy nie stoi ([raport](reports/THERMAL_GAS_GATE.md)). Dispatchy termiki na tick 51 → 52; domyślna ścieżka gry (termika wyłączona) bez zmian. Wyjątek od reguły „bez dispatchy z zerem grup” zapisany w `CLAUDE.md` (decyzja właściciela). Pamięć termiki rośnie o 3,9 MB (migawka). Benchmark termiki I10 (`--gpu-thermal-benchmark`) mierzy dalej etap gazu bez bramki (`gas_gate = false`), bo `analyze-thermal.py` używa `gas_ms` jako sondy zegara niezależnej od sceny. `thermal-bits` wymaga też, żeby bramka pomijała etapy w pustym świecie; drugi przebieg każdej sceny to przebieg audytu (14 światów zamiast 21, bo każdy świat w procesie zostawia pamięć), a szybki plan `thermal-gate` liczy tylko odcinki A i B. Reset termiki wymusza uruchomienie etapu w następnym ticku. W trybie profilu dispatch bramki ma własny znacznik (indeks 22).

## Skróty bitowe termiki GPU (`--gpu-check thermal-bits`)

Nowe narzędzie `StrefaQA --gpu-check thermal-bits` (`src/gpu/thermal_bits.cpp`, CTest `gpu.thermal_bits`) przygotowuje optymalizacje termiki GPU do dowodu bitowego: po ustalonej liczbie ticków w scenach cold (sand_water z termiką), fire, oil, quench, phases, control (bez termiki) i idle (pusty świat z termiką) zapisuje skróty komórek i cząstek termiki oraz cząstek świata i terenu, per pole rekordu, i próbę punktu stałego (słowa zmienione przez jeden kolejny tick). Każda scena liczy się dwa razy w jednym procesie; tylko sceny, które się powtarzają, trafiają do pliku porównywanego między buildami. Na `main` (GTX 1650) powtarzają się tylko sceny bez cząstek (fire, idle): solver cząstek jest niedeterministyczny między przebiegami (atomowe dopisywanie do listy aktywnych i indeksu sąsiadów), także bez termiki. Tick termiki w pustym świecie jest dokładnym punktem stałym; w scenie cold zmienia się tylko pole `extra` komórek (temperatura i materiał cząstki w komórce), bo cząstki wciąż się ruszają. `ParticleWorld::readback()` i `read_terrain()` czytają przez bufor pośredni (`detail::read_staged`); `world.cpp` krótszy o 5 linii. Symulacja i ustawienia domyślne bez zmian; procedura w `docs/maintenance/GPU_CHECK.md`, sekcja 4c.

## Z06, część 2: ekran „Kompilacja shaderów… n/m”, raport startu GPU

Podczas otwierania trybu GPU okno pokazuje „Kompilacja shaderów… n/m” z paskiem postępu, najwyżej co 100 ms (pierwszą klatkę też po 100 ms, więc start z cache zwykle nie rysuje żadnej), i obsługuje zdarzenia (`app::ShaderProgressScreen` w nowym `src/app/gpu_startup.cpp`, klatka w `src/ui/shader_progress.cpp`). Zamknięcie okna podczas kompilacji przerywa otwieranie świata błędem i kończy program: w trakcie kerneli lub renderera od razu, w trakcie VFX (budowanych w konstruktorze `RenderDevice`, którego nie da się przerwać) po ich zakończeniu, przy pierwszym programie kerneli. `gpu-startup.txt` (zapis przeniesiony do `gpu_startup.cpp`) ma nowe pola `parallel_compile`, `submit_ms`, `progress_ms`, `progress_gap_ms`, `progress_frames`. `gpu.mission_ui_quick` startuje z pustym cache shaderów sterownika (nowy `gpu.mission_ui_quick_clean`), a nowy `gpu.shader_progress_frames` wymaga co najmniej jednej klatki ekranu, gdy kompilacja trwała dłużej niż 500 ms ponad najdłuższą przerwę między wywołaniami postępu. Nowe narzędzie `scripts/profiling/shader-startup.ps1` mierzy start A/B w kolejności ABBA na zimno, z cache sterownika i z cache binarnym, z telemetrią GPU i dyskwalifikacją przebiegów według protokołu pomiaru. [Raport Z06](reports/Z06_SHADER_STARTUP.md): na GTX 1650 najdłuższa przerwa okna na zimno ok. 0,5 s (wcześniej cały start, ok. 10 s), na Mesie 0,24 s (wcześniej ok. 3 s); cache binarny (ok. 260 ms) jest wolniejszy od cache sterownika (ok. 82 ms), więc raport nie zaleca włączania go domyślnie w StrefaZero. `application.cpp` krótszy o 3 linie. Ustawienia domyślne, opcje StrefaZero i symulacja bez zmian.

## Z06, część 1: równoległa kompilacja shaderów, czytelne błędy kompilacji

`ShaderLibrary` rozdziela zlecenie kompilacji (`submit`) od sprawdzenia wyniku (`finish`); `program()` robi jedno i drugie. Przy `GL_KHR_parallel_shader_compile` (albo wariancie ARB) biblioteka ustawia maksymalną liczbę wątków kompilatora sterownika, a z ustawioną funkcją postępu (`set_progress`) odpytuje `GL_COMPLETION_STATUS` i wywołuje ją między odpytaniami oraz po każdym zleconym programie; bez rozszerzenia każdy program kompiluje się i jest sprawdzany od razu, jak dotąd. Kernele świata (przeniesione z `world.cpp` do `src/gpu/compute_kernels.cpp`), renderer, oświetlenie i VFX zlecają swoje programy razem i czytają uniformy po `finish()`; programy, ich kolejność i definicje bez zmian (te same klucze cache binarnego). Błąd kompilacji podaje plik, etap, definicje (z liczbą linii, o którą przesuwają numery w logu sterownika) i pełny log; błąd linkowania podaje pliki i etapy; po błędzie (także wyjątku z funkcji postępu) biblioteka usuwa całą partię, a binarki programów zapisuje dopiero po udanej całej partii. Tryb `ParallelCompile::off` w konstruktorze wymusza kompilację po kolei. `ShaderCacheStats` ma pola `parallel`, `submit_ms`, `progress_ms`, `progress_gap_ms`; `compile_ms` obejmuje teraz także `glCreateProgram`, który przy kompilacji równoległej czeka na wątki sterownika. `gpu.shader_cache` sprawdza partię równoległą (wymaganą, gdy sterownik zgłasza rozszerzenie) i wymuszoną sekwencyjną, treść błędu kompilacji i przerwanie partii z funkcji postępu. Pomiar startu (część 1 razem z częścią 2, która dodaje tylko klatki ekranu postępu) jest w raporcie Z06 dołączonym w części 2. `world.cpp` krótszy o 65 linii. Ustawienia domyślne i symulacja bez zmian.

## Z05: jeden przebieg sprzężenia postaci na redukcję

W trybach sprzężenia `local` i `combined` redukcja kolejki reakcji postaci (`coupling.comp`) to jeden dispatch indirect zamiast dwóch (redukcja w grupach + finalizacja). Komenda `body_reduce_command` ma nadal ⌈n/L⌉ grup, ale pracuje tylko grupa 0, z tą samą kolejnością sumowania co wcześniej: drzewo na blok `REDUCTION_LOCAL_SIZE` wpisów (kroki L/2 … 1); przy kilku blokach pas k sumuje od zera bloki k, k+L, … (dawniej `bodyPartial`), a to samo drzewo łączy pasy. Wynik jest więc bitowo identyczny dla każdej liczby wpisów. Żeby jedna grupa nie przechodziła bloków po kolei (pierwsza wersja: `gpu.mission_ui` gubił 11,7 s z 26 s trasy), do L bloków liczy się naraz: węzeł drzewa na kroku `width` zależy tylko od wpisów co `width`, więc wątek liczy go sam (liście w odwróconej kolejności bitów, scalane licznikiem binarnym — te same dodawania), a resztę drzewa kończy pamięć współdzielona. Pamięć współdzielona bez zmian (L × 16 B). `bodyQueue` i `bodyStats` mają to samo znaczenie (`bodyStats.z` = liczba bloków, `.w` = łączenia wielu bloków); `body_final_command` jest nadal zapisywany i zerowany, ale nie jest już uruchamiany, a `bodyPartial` jest nieużywany — układ komend i metadanych bez zmian. Przebiegi fizyki na tick misji: 140 → 114 (`gpu.instrumentation`). Pomiar ABBA misji na GTX 1650 (6 + 6 przebiegów po 60 s, przerwa 120 s i sonda CPU przed każdym): mediana czasu fizyki GPU 3,32 → 3,23 ms na tick (−2,9%), każdy przebieg B szybszy od każdego A, 0 s utraconych; więcej niż ok. 0,03 ms, które raport Z01 przypisuje 26 dispatchom z zerem grup. `world.cpp` krótszy o 5 linii.

Nowy test `gpu.coupling_bitwise` (`StrefaQA --gpu-check coupling-bitwise`) porównuje bit po bicie sumę, sumę całkowitą i pozycję postaci z emulacją CPU (float) kolejności dawnych dwóch przebiegów, w kolejności kolejki odczytanej z GPU: paczki 0, 1, L−1, L, L+1, 2L+1, 5L+1, 1000, L²+L+1 (do 65 536) i 65 536 reakcji dla L = 64, 128, 256 w obu trybach oraz co 100 ticków skryptowej trasy misji (zawartość kanałów reakcji `terms[N, 3N)`, ok. 60 tys. wpisów). Na starym shaderze test przechodzi tak samo, więc emulacja odtwarza starą ścieżkę. Model CPU bez zmian.

## Z04: światło off bez przebiegów prezentacji

Przy oświetleniu `off` (domyślnie) `LightingSystem::tick` i `LightingSystem::prepare_birth` nie wykonują żadnego wywołania GL: przebiegi prezentacji na tick misji 4 dispatche + 1 rysowanie → 0. Jakość ustawia `SceneRenderer::set_options` (`LightingSystem::set_enabled`); bariera po prezentacji termiki przeszła z `world.cpp` do ticku światła. Konsekwencja wizualna: włączenie światła po co najmniej jednym ticku przy `off` zaczyna stan prezentacji od zera (suchy piasek, pusta lista świateł, cienie JFA od nowa); szczegóły w [raporcie I11, sekcja Z04](reports/I11_LIGHTING.md#z04-światło-off-bez-przebiegów-prezentacji). `gpu.instrumentation` oczekuje 0 dispatchy prezentacji przy `off` i 4 przy `low`, przy tej samej liczbie dispatchy fizycznych. Benchmark I11 przygotowuje sceny przy `low`; jego referencja off odpowiada teraz grze. Fizyka i ustawienia domyślne bez zmian.

## Z03: odczyty diagnostyczne benchmarków przez bufor pośredni

Nowy nagłówek `src/gpu/diagnostic_read.hpp`: `detail::read_staged` kopiuje zakres bufora do świeżego bufora `GL_STREAM_READ` i czyta kopię, tak jak wcześniej `read_body`. Używają go `ThermalSystem::snapshot()` i odczyt sum z bufora redukcji, `VfxPool::snapshot()` i nowe `VfxPool::read_counters()`, `LightingSystem::snapshot()`, lambda `bytes()` benchmarku oświetlenia oraz trzy istniejące odczyty przez bufor pośredni w `world.cpp` (`read_body`, `audit_hot_view`, `read_phase_mask`). `ParticleWorld::read_thermal` przyjmuje `ThermalRead` (domyślnie `all`, jak dotąd); benchmark termiki czyta same sumy zamiast ok. 10 MB komórek i cząstek, a benchmark efektów same liczniki puli. Faza i liczba komunikatów 131186 dziennika `--gl-debug` są dostępne w całym procesie (`platform::gl_debug_phase`, `gl_debug_migrations`); `detail::SegmentMigrations` (tylko dla benchmarków, `src/gpu/segment_migrations.hpp`) przełącza benchmark między fazą `runtime` (mierzone ticki i klatki) a `validation` (przygotowanie, odczyty) i dopisuje kolumny `id131186_runtime`, `id131186_readback` do `thermal-pool-segments.csv`, `thermal-profile-segments.csv`, `lighting-sources.csv` i nowego `vfx-debug-segments.csv` (podział na fazy przybliżony, bo wyjście debugowania jest asynchroniczne). Stan symulacji bez zmian (golden master bez zmian), ścieżka gry bez zmian; `world.cpp` krótszy.

## Z01, uzupełnienie: CPU czy GPU dla PBF

Mikrobenchmark `experiments/pbf_cpu_bench.cpp` (`StrefaPbfCpuBench`, opcja `STREFA_EXPERIMENT_PBF_CPU`, domyślnie wyłączona, poza paczką; w `scripts/check_architecture.py` jako moduł `experiments`) liczy na CPU te same dwa przebiegi co `liquids.comp` op 0 i op 1 (h = 2, komórki posortowane jak w `neighbors.comp`, SoA) dla 250–32 000 cząstek wody w zbiorniku Z01, na 1, 2 i 4 wątkach, z sondą zegara CPU przed każdym tickiem. Wynik na i5-9300HF ([raport Z01, sekcja 5](reports/Z01_GPU_COST_MODEL.md#5-cpu-czy-gpu-te-same-dwa-przebiegi-pbf-na-cpu)): GPU jest szybsze od ok. 400 cząstek; przy skali misji (ok. 3 tys.) same dwa przebiegi PBF na 4 wątkach to ok. 11,6 ms na tick, ok. 7× więcej niż cały tick wody GPU. Narzędzie pomiarowe, nie zmiana modelu referencyjnego: `src/sim` bez zmian (ADR 0001).

## Z01: model kosztu ticka GPU

Nowy test `gpu.cost_model` (`StrefaQA --gpu-check cost-model`) i [raport Z01](reports/Z01_GPU_COST_MODEL.md). Część 1 to serie M przebiegów syntetycznych bez `ParticleWorld` (pusty dispatch z barierą, indirect z zerem grup, łańcuch L zależnych odczytów SSBO przy T wątkach, ta sama praca w jednym przebiegu), każda w trzech trybach: do bezczynnego GPU, za długim przebiegiem trzymającym GPU zajęte i z `glFinish` po każdym przebiegu; zapisuje czas GPU z pary `GL_TIMESTAMP`, czas CPU zlecenia i czas ścienny. Część 2 to sweep liczby cząstek (same ziarna, sama woda, 1k–32k w tym samym zbiorniku, świeży świat na punkt, 120 + 240 ticków) z dopasowaniem a + b·N. Część 3 to sondy kalibracyjne (stała pętla CPU i stała seria GPU) przed i po każdym odcinku: `gpu::CalibrationProbe` w `src/gpu/synthetic_passes.hpp` (biblioteka `strefa_diagnostics`, przywraca wiązania programu i SSBO, więc może jej użyć benchmark termiki, a benchmark scen po #39). Narzędzie czeka przed odcinkiem, aż sonda CPU wróci do 15% najlepszego odczytu: laptop z GTX 1650 po ok. 40 s obciążenia GPU zwalnia CPU nawet 5× bez śladu w `nvidia-smi`. Pomiar: `scripts/profiling/profile-cost-model.ps1` (telemetria, zasilanie, plan) i `analyze-cost-model.py`; `STREFA_COST_MODEL_PLAN` = `full` | `part1` | `quick` (CTest). Wynik na GTX 1650: pusty przebieg kosztuje 1,4 µs, sterownik w trybie domyślnym nie zostawia przerw między przebiegami, a przebieg gry (14–30 µs) jest ograniczony opóźnieniem zależnych odczytów; tick jest stały do ok. 5,1 tys. ziaren i 4,4 tys. cząstek wody. Ścieżka produkcyjna, ustawienia domyślne i `world.cpp` bez zmian; model CPU bez zmian.

## Zgodność termiki CPU: wpis CTest na scenę, zgłoszenia nocnego TSan

`physics.thermal_conformance_cpu` jest rozbity na 11 wpisów CTest: `physics.thermal_conformance_cpu.thresholds` (parser progów, spójność pliku `tests/conformance/thermal_thresholds.txt` z obserwablami, lista scen w `CMakeLists.txt` zgodna z kodem; bez symulacji) i po jednym wpisie na scenę (`….rod`, `….chamber`, …, `PROCESSORS 2` jak `sim::World`). `run_thermal_conformance` przyjmuje opcjonalny filtr sceny, binarka testu argument `--scene <id>`; nieznana scena kończy się błędem. Pod TSan każdy wpis trwa 54–184 s lokalnie i 60–220 s na runnerze CI (limit wpisu 480 s), zamiast 1405 s całego testu, który przekraczał limit 1200 s nocnego przebiegu; w Release 1–7 s, więc żaden nie ma etykiety `slow`. Progi i tolerancje bez zmian; nagłówek pliku progów opisuje uczciwy status (szkic dla termiki v2, dziś niczego nie sprawdza, strona GPU #48 odłożona do K35/K36).

Nocny `nightly.yml` (pełny TSan) ma job `report` jak `nightly-gpu.yml`: nieudany przebieg z harmonogramu (albo ręczny z `report_issue`) otwiera albo aktualizuje zgłoszenie z etykietą `nightly`. Wspólna logika jest w `scripts/nightly-issue.sh` (jedno otwarte zgłoszenie na tytuł, czyli na workflow), sucha próba w `scripts/test-nightly-issue.sh` w jobie `format`. Oba workflowy mają `concurrency` i start o :17 i :47 zamiast pełnej godziny. Gra i symulacja bez zmian.

## Detonator w Laboratorium GPU, wybuchy wsadowe

Laboratorium GPU ma narzędzie „Detonator” (lista „NARZĘDZIE”): LPM wywołuje wybuch pod kursorem, suwaki ustawiają promień (2–32 komórki) i energię (impuls 1–80), kółko zmienia promień. Wcześniej wybuchy działały tylko przy aktywnej misji. Bez misji `ExplosionSystem` wgrywa do 8 wybuchów na tick (nowa lista za `EventBatch` w buforze misji, wiązanie 6); nadmiar zostaje w kolejce na kolejny tick, a jeden przebieg po cząstkach (operacja 7), jeden po komórkach (operacja 5) i jeden przebieg gruzu (operacja 6) obsługują wszystkie wybuchy ticku w ustalonej kolejności. Impuls jest mnożony przez odwrotną masę cząstki (`motion.z`: popiół 4, piasek 1, metal 0,35, ciecze jak w PBF), a gruz startuje z prędkością od środka wybuchu z udziałem w górę jak w modelu CPU (`sim/reactions.cpp`: −0,35 siły). Host zapisuje dla każdego wybuchu `WorldEvent` rodzaju 4 (ten sam układ co w misji); zdarzenia czytają VFX, światło (błysk) i termika, a błysk i wstrząs kamery wygasają przez 0,3 s jak `MissionSnapshot::flash`. Kliknięcia trafiają do kolejki w kolejności; gdy kolejka świata (32) jest pełna, czekają na kolejną klatkę. Podczas nagrywania Detonator jest wyłączony, bo nagrania v1–v3 nie mają wpisu wybuchu.

Misja domyślnie się nie zmienia: nadal jeden wybuch na tick, impuls bez masy i gruz w spoczynku. Nowe zachowanie dla misji włącza `ExecutionOptions::batched_blasts` (StrefaQA `--gpu-batched-blasts on`, domyślnie wyłączone; kod shadera za `BATCHED_BLASTS`, przy 0 gałęzie misji są te same co wcześniej). Wtedy operacja 0 emituje zdarzenia wybuchów z listy, a granat misji jest dodatkowym źródłem tych samych przebiegów. `WorldCommand`, `WorldEvent` i nagrania bez zmian. Rysowane w laboratorium ściany pozostają niezniszczalne.

Nowy test `gpu.lab_blast` (`StrefaQA --gpu-check lab-blast`): 3 wybuchy w jednym ticku niszczą 3 pierścienie i odpychają ziarna, każdy z 24 kawałków gruzu ma prędkość skierowaną od środka, liczba cząstek = ziarna + gruz, VFX dostaje 3 efekty wybuchu; z 10 wybuchów w jednym ticku działa 8, a 2 w następnym; impuls na tej samej odległości ma kolejność popiół > piasek > metal. `gpu.lab_blast_mission` (z `--gpu-batched-blasts on`) sprawdza 3 wybuchy w jednym ticku misji. `--gpu-check <nazwa>` to nazwany wybór testu GPU zamiast kolejnej flagi logicznej. Ratchet: `application.cpp` 1199 linii, `Application::run()` 443. Model CPU bez zmian (`sim.golden_master` bez zmian).

## ExplosionSystem poza `world.cpp`, gruz misji przez `spawnParticle`

Ścieżka wybuchu nie siedzi już w `ParticleWorld::step`. `ExplosionSystem` (`src/gpu/explosion_system.*`) ma kolejkę wybuchów z walidacją i limitem 32, wgrywa jeden wybuch na tick do bufora misji i uruchamia przebiegi w tej samej kolejności co wcześniej: misja 7, misja 5, bufor narodzin prezentacji, misja 6, przebudowa listy aktywnych. Same dispatche nadal wykonują pomocniki `ParticleWorld::Impl` (interfejs `ExplosionPasses`), więc bufory, bariery, ślad i liczniki są te same. Nowy kod dostaje `PassContext` (wiązania 0–7, bieżący bank cząstek, tryb pracy warunkowej) zamiast `std::array<GLuint, 8>&` i `unsigned&`. Budżet `world.cpp` spada do 2159 linii; `ParticleWorld` ma nadal 88 deklaracji publicznych.

Gruz misji (`mission.comp`, operacja 6) tworzy cząstki przez `spawnParticle()` zamiast `storeParticle()` ([#23](https://github.com/maershal/strefa-zero/issues/23)). Wcześniej podnosił granicę ponownego użycia indeksu sąsiadów o odległość od kotwicy poprzedniego właściciela slotu: w nowym teście z 0,0625 do 207 komórek. Do następnej budowy indeksu nic tej granicy nie czytało, więc wynik misji się nie zmienia; zapis do pamięci podręcznej `hot` był już wcześniej zablokowany przez `hotValid = 0` dla tej operacji. Ślad diagnostyczny (`CostMode::bounds`) odczytuje teraz granicę także po operacjach misji 5 i 6 (`DispatchSample::bounded`; znaczenie `indexed` bez zmian).

`StrefaQA --gpu-brush-check` (`gpu.brush_history`, `gpu.brush_history_sorted_aos`) ma 6 nowych rund gruzu: zasypany i wymazany piasek zostawia wolne sloty z nieaktualnymi kotwicami, potem wybuch niszczy pierścień 8 komórek. Liczba gruzu, teren i położenia muszą się zgadzać z pierścieniem jeden do jednego, a w indeksie `reused` granica po operacji 6 musi równać się tej po operacji 5. Raport zapisuje też skróty sekwencji przebiegów ticku wybuchu, stanu misji i położeń gruzu: przed przeniesieniem i po nim są identyczne. Gra i symulacja bez zmian (`sim.golden_master` bez zmian).

## Tracy w buildach deweloperskich, RenderDoc w StrefaQA

Nowa opcja CMake `STREFA_TRACY` (domyślnie OFF; presety `dev` i `linux-dev`) dołącza klienta Tracy v0.14.1 (przypięty SHA-256, `licenses/Tracy-LICENSE.txt`) w trybie na żądanie i tylko na localhost. Strefy CPU obejmują klatkę `Application`, `SimulationWorld::advance`, `ParticleWorld::step` z etapami, `ThermalSystem::tick`, `LightingSystem::tick` i `sim::World::step`. Strefy GPU (`STREFA_GPU_ZONE`, `TracyOpenGL.hpp` z własną tabelą wskaźników GL, więc liczniki wywołań w profilach bez zmian) obejmują każdy przebieg PBD/PBF/sąsiedztwa/misji, tick fizyki, render, kernele termiki, oświetlenie i VFX. `FrameMark` i zebranie kwerend są po `present`, a wykresy `physics_ms` i `gpu_ms` mają te same wartości co HUD. Przy OFF makra są puste: `StrefaZero` nie ma żadnego symbolu Tracy, co sprawdza nowa miara ratchetu `strefa_zero_tracy_symbols = 0` (`nm -C`, job `build-and-test`). Nowy job `tracy` buduje StrefaQA z `STREFA_TRACY=ON`. `cmake --install` z włączonym Tracy kończy się błędem. StrefaQA przechwytuje klatkę RenderDoc klawiszem F11 (`renderdoc_app.h` v1.47 z SHA-256, biblioteka ładowana dynamicznie, gdy RenderDoc jest już w procesie albo wskazuje ją `STREFA_RENDERDOC`); pliki trafiają do `<profil>/renderdoc/`. `ElapsedQueryGuard` przeniesiono z `world.cpp` do `gpu/gl_api.hpp`. Decyzja: [ADR 0002](adr/0002-narzedzia-profilowania.md); procedura na GTX 1650: `GPU_CHECK.md`, sekcja 6. Gra i symulacja bez zmian (`sim.golden_master` bez zmian).

## Porządki po usunięciu Poligonu CPU, czcionki UTF-8, ADR roli modelu CPU

Menu ma pozycje 01–06: Misja GPU, Laboratorium GPU, **Model referencyjny (CPU)** (dawniej „Laboratorium CPU”), Ustawienia, O projekcie, Zakończ. „04 Podgląd areny”, który po usunięciu poligonu pokazywał już tylko tło, jest teraz przyciskiem „Podgląd motywu” w Ustawieniach: pokazuje motyw wybrany w formularzu (jeszcze niezastosowany), a Esc wraca do Ustawień z zachowanym formularzem. Kolejność `ui::Screen` się nie zmienia, więc kolumna `screen` w `frame-profile.csv` i pole `screen=` w `progress.txt` mają te same numery co po #22 (Ustawienia 1, podgląd 2, Laboratorium GPU 5, Misja GPU 6), a smoke test menu nadal odwiedza 7/7 ekranów; zmieniają się tylko numery pozycji menu. Nazwa „Model referencyjny (CPU)” obowiązuje też w komunikatach (`errors.log`, brak OpenGL 4.3, `--scene lab:<id>`) i dokumentacji.

`VfxPool` nie ma już martwego płótna CPU (2 × 960 × 576 RGBA8, 4,4 MB liczone w `memory_bytes`, gałąź `copyMode` w `vfx_canvas.frag`). Ścieżka zdarzeń hosta w SSBO 5, z której korzystają walidacja i benchmark efektów, zostaje pod nazwą `hostSource`/`hostEvents`. HUD misji to `ui/mission_hud` (`MissionHudView`, `MissionHudFrame`) z wymiarami świata z nowego `gpu/dimensions.hpp` zamiast `sim::World`. `strefa_game` zastąpiła `strefa_input` (`game/input.hpp`: `InputBuffer`, `TickInput`, `PlayerState`), która nie linkuje modelu CPU, a `-ffp-contract=off` / `/fp:precise` i `-Werror` / `/WX` dostaje wprost z `strefa_options`. Usunięto nieużywane `sim::World::queue_explosion(Point, int)` oraz `blocks_actor`/`blocks_projectile`; gałąź „odprysk” `projectile_hit` zostaje (pokrywa ją `sim.golden_master`). Ratchet architektury: znikają krawędzie `link game sim` i jedna `include ui sim`.

Czcionki ImGui są wczytywane ze ścieżki UTF-8 (`u8string()`), więc gra startuje także z folderu z polskimi znakami (np. `C:\Users\Michał`); wcześniej `path::string()` dawał na Windows stronę kodową ANSI. `CellAllocator` ma `static_assert(alignof(T) <= 64)`, `max_size()` i `[[nodiscard]]` oraz test `sim.cell_allocator`. Decyzję o roli modelu CPU (wyrocznia testów, prototypy reguł, `StrefaPhysics`; laboratorium CPU funkcjonalnie zamrożone; GL 3.3 zamrożony, usunięcie tylko za zgodą właściciela) zapisuje [ADR 0001](adr/0001-rola-modelu-cpu.md). `INVENTORY.md` jest oznaczony jako historyczny. Symulacja CPU i GPU bez zmian (`sim.golden_master` bez zmian).

## Szkielet zgodności termiki GPU z wyrocznią CPU

Nowy tryb `StrefaQA --gpu-thermal-conformance <plik progów>` zapisuje 44 obserwable 10 scen modelu CPU w ustalonych chwilach (`thermal-conformance-cpu.csv`): pręt z gorącym końcem, komora z gorącym gazem, impuls ciśnienia, belka przy otwartej górze, ściana z drzwiami 1 px, woda z grzałką, lawa na wodzie, lód przy grzałce, linia prochu i kwas na kamieniu. Grzałki to bloki metalu ustawione gorące na starcie. Progi (tolerancja bezwzględna i względna dla każdej obserwabli) są w `tests/conformance/thermal_thresholds.txt` już teraz, przed jakąkolwiek zmianą termiki GPU; tryb kończy się błędem, gdy plik nie pokrywa dokładnie obserwabli zapisywanych przez kod. Strony GPU jeszcze nie ma (`gpu=not_implemented` w raporcie). Progi są tymczasowe do czasu strony GPU: dla temperatur tolerancja względna liczy się od przyrostu ponad otoczenie. Część CPU to biblioteka `strefa_conformance` zależna tylko od modelu CPU, więc test `physics.thermal_conformance_cpu` biegnie także w buildach core-only i z sanitizerami; test `gpu.thermal_conformance` dojdzie razem ze stroną GPU (#48). Gra i symulacja bez zmian.

## Protokół benchmarku termiki

`--gpu-thermal-benchmark` nie mierzy już nagrzewania laptopa zamiast scen. Bloki są pętlą zewnętrzną, a każdy blok losuje kolejność scen (Fisher–Yates na SplitMix64); ziarno jest w każdym wierszu CSV i w `thermal-benchmark-info.txt`, a `STREFA_BENCHMARK_SEED` je powtarza. Po każdej scenie bloku odcinek profilu zapisuje czasy etapów, znacznik czasu po każdym kernelu (`thermal-op-samples.csv`) oraz liczbę dispatchy i barier na tick (`ThermalTiming::dispatches`, `barriers`, `operations`). Benchmark przeniesiono z `ParticleWorld` (`thermal_benchmark.inl`) do `strefa_diagnostics` (`gpu::benchmark_thermal`); `ParticleWorld` zyskał `take_thermal_timings()` i traci hak `run_thermal_benchmark`. `analyze-thermal.py` (schemat 2) dyskwalifikuje odcinek, w którym etap gazu odbiega od mediany o > 10%, i — z opcjonalnym `telemetry.csv` (`profile-thermal.ps1 -Telemetry`, nvidia-smi co 100 ms) — próbę albo odcinek z aktywnym `hw_*` albo `sw_thermal_slowdown` lub z medianą zegara grafiki poniżej 90% maksimum sesji (`--clock-fraction`); odniesieniem etapu gazu są wtedy tylko odcinki, które przeszły te warunki. Kryterium zegara wzięło się z pomiaru na GTX 1650, w którym karta po 85 °C zeszła do 1395 MHz i połowy limitu mocy bez żadnego powodu ograniczenia. Symulacja CPU i GPU bez zmian (te same dispatche i bariery w tej samej kolejności, znaczniki czasu tylko w trybie profilu).

## Ważność pomiarów benchmarku scen na Windows

`--scene-benchmark` nie omija już klatek z zminimalizowanym oknem: liczą się do okna pomiaru sceny i oznaczają ją jako `invalid` (wcześniej gałąź minimalizacji robiła `continue` przed zapisem klatki, więc pomiar kończył się po powrocie okna ze statusem `ok`, [#44](https://github.com/maershal/strefa-zero/issues/44)). SDL 3.4 nie zgłasza na Windows zasłonięcia okna, więc benchmark sprawdza tam co klatkę `IsIconic` i `DwmGetWindowAttribute(DWMWA_CLOAKED)` (nowe kolumny `cloaked` i `cloaked_frames`, dopisane na końcu plików CSV); liczba klatek bez fokusu jest w wierszu podsumowania. Okno poza ekranem w czasie rozgrzewki (która nie ma wierszy klatek) też unieważnia scenę (kolumna `warmup_away_frames`). Zamknięcie okna (`SDL_EVENT_QUIT`) przerywa cały benchmark, nie tylko bieżącą scenę (kod wyjścia 1, `result=quit`). `scene-benchmark-info.txt` (`schema=3`) trafia na dysk przed pierwszą sceną, a na końcu dostaje `result=completed|quit|exit_code_<n>`. `gpu.scene_benchmark_content` jest pomijany zamiast padać, gdy benchmark wyszedł z kodem 77. Wybór klatki restartu trasy misji (`RouteResetMarker`) ma test jednostkowy, a `BenchmarkScene::id()` nie czyta już poza tablicą identyfikatorów dla indeksu 0 sceny termiki (UB). Sterownik benchmarku przeniesiono z `application.cpp` do `scene_benchmark_run.cpp`. Gra i symulacja bez zmian.

## Strażnicy architektury w CI

Nowy job `architecture` (`scripts/check_architecture.py`, sam Python, bez buildu) pilnuje, żeby dług architektury nie rósł. Sprawdza graf `#include` i `target_link_libraries` z regułami warstw: GPU nie zależy od rozgrywki, UI, aplikacji ani modelu CPU; model CPU nie zależy od GPU, UI ani aplikacji; GPU i model CPU składają tylko StrefaZero/StrefaQA (oraz `StrefaPhysics` dla modelu CPU); kod QA nie trafia do gry. Dzisiejsze naruszenia (9 par, policzone krawędziami) są w `tools/architecture_allowlist.txt`. `tools/architecture_budget.json` zapisuje 14 miar (m.in. `world.cpp` 2163 linii, jednostka kompilacji z `.inl` 4223, 88 publicznych deklaracji `ParticleWorld`, w tym 31 haków testowych). Job `build-and-test` buduje dodatkowo `StrefaZero` bez IPO (nowa opcja CMake `STREFA_IPO`, domyślnie ON) i liczy symbole QA przez `nm -C`. Każda wartość może tylko maleć: wzrost albo nowa krawędź wywala CI, a spadek trzeba zapisać (`--update`) w tym samym PR. Na PR budżety i lista są porównywane z gałęzią bazową. Gra i symulacja bez zmian.

## Proces PR: recenzja po CI, higiena opisu, ccache tylko z main

`/review-pr` najpierw czeka na zakończenie checków (`gh pr checks --watch`), więc recenzja nie zgłasza już „CI w toku”. Recenzent `pr-reviewer` czyta diff przed opisem, przegląda każdy commit od poprzedniej recenzji automatycznej i ma nowy punkt: obietnica w dokumentacji ↔ zachowanie na platformie docelowej (Windows/Linux). Uwagi od `minor` wzwyż, których kolejny push nie naprawił, stają się zgłoszeniami z etykietą `review-followup`, podlinkowanymi w PR. `scripts/pr-hygiene.sh` wymaga teraz URL komentarza ze zgodą przy każdym zaznaczonym kontrakcie, zgłoszenia (`#NNN`) przy każdej pozycji „Out of scope” i wpisu w `docs/CHANGELOG.md` w PR zmieniającym `src/`; pliki `linguist-generated` nadal nie wliczają się do limitu 800 linii. `scripts/ci-changes.sh` używa `--no-renames`, więc przeniesienie pliku z `src/` do `docs/` nie omija już buildu. Testy obu skryptów (`scripts/test-pr-hygiene.sh`, `scripts/test-ci-changes.sh`) biegną w jobie `format`. Cache ccache zapisuje tylko `main`, a PR-y go odtwarzają. `CODEOWNERS` obejmuje `src/sim/`, `tests/` i skrypty CI. `CLAUDE.md` opisuje docelowy ruleset `main` (wymagane `linux-status`, `windows-status`, `hygiene`; tylko squash; jeszcze niewłączony, #31) i merge wyłącznie przez squash, dopiero po akceptacji właściciela: do włączenia rulesetu `gh pr merge --squash` po zakończeniu wszystkich checków, potem `--squash --auto`. Gra i symulacja bez zmian.

## Złoty wzorzec v2

`sim.golden_master` obejmuje teraz partię wybuchów (`chain`: płyta prochu z `StrefaPhysics`, przeniesiona do `sim/fixtures.hpp`) i gałąź „odprysk” `projectile_hit` (`chip`: pocisk w drewno), obie przy 1 i 4 wątkach, obok sześciu scen. Zamiast jednego hasha każdy przebieg zapisuje osobne skróty pól (materiał, masa, entalpia, gazy, prędkości, reszta) i dawny `checksum`; dawne wartości sześciu scen się nie zmieniły. Wzorce leżą w `tests/golden/<toolchain>.txt` (gcc, clang, msvc), bo test porównuje surowe bity IEEE, a biblioteki matematyczne kompilatorów się różnią. Porażka wymienia przypadek i zmienione pola oraz zapisuje `Testing/Temporary/golden-actual.txt`, a `scripts/golden.py` regeneruje wzorzec i wypisuje raport różnic. Test działa też na MSVC ([#15](https://github.com/maershal/strefa-zero/issues/15)). Warunek wejścia `detonate_pending` (świeża pojemność cieplna) jest opisany w `physics.hpp`, a test sprawdza go po każdym ticku także w Release (`World::detonation_ready`). Na 5eec70c (przed CPU-01/CPU-02) wszystkie skróty są identyczne, więc P06 jest bitowo neutralny. Symulacja bez zmian.

## Pędzel GPU niezależny od historii świata, podzielony nocny przebieg GPU

Pędzel GPU tworzył zależnie od historii świata i kolejności wątków mniej cząstek niż komórek w obrysie (na llvmpipe 111 lub 103 zamiast 112). Przyczyna: tworzenie w wolnym slocie podnosiło granicę ponownego użycia indeksu sąsiadów o odległość od kotwicy poprzedniego właściciela slotu. Okno zapytań innych kandydatów tego samego przebiegu sięgało wtedy ostatniego wiersza siatki. Tam koniec zakresu brał bieżący `aliveCount`, który rośnie podczas tworzenia, więc kandydaci porównywali się z nieaktualnymi wpisami `order[]`. Teraz:
- nowa cząstka dostaje własną kotwicę i nie zmienia granicy;
- koniec indeksu to liczba cząstek z jego budowy;
- `load()` (więc i `reset()`) zeruje listy slotów i indeks sąsiadów.

Nowe testy `gpu.brush_history` i `gpu.brush_history_sorted_aos` (`StrefaQA --gpu-brush-check`) porównują pędzel po historii fikstur z liczbą komórek. `STREFA_GPU_TIMEOUT_SCALE` wydłuża też wewnętrzny limit `gpu.mission_ui`. `nightly-gpu.yml` dzieli testy `graphics` na 4 części według czasów poprzedniego przebiegu i przy porażce otwiera albo aktualizuje zgłoszenie z etykietą `nightly`. Testy z progiem czasu ściennego mają etykietę `perf-wallclock` i podsumowanie wymienia je osobno.

Na rendererze programowym (llvmpipe, softpipe, SwiftShader) testy okna (`gpu.laboratory_ui`, `gpu.thermal_ui`, `gpu.mission_ui`, `app.laboratory_*`) nadal mierzą p95 klatki UI, ale nie oceniają go. Raport ma wtedy `p95_limit=none_software_renderer`, tak jak `dropped_limit` w misji. Wszystkie kryteria funkcjonalne zostają, a na sprzętowym GPU próg 100 ms obowiązuje bez zmian (zgoda właściciela w PR #24).

## Usunięcie Poligonu CPU

Poligon CPU (`--arena`, pozycja menu 03) był drugą, równoległą grą na modelu CPU: gracz, pociski, granaty i tarcze w `game::GameSession`, z osobnym adapterem efektów GPU. Jego rolę przejęła Misja GPU, więc usunięto ekran, opcję `--arena`, `game::GameSession`, adapter `CpuVfxAdapter` i jego kontrolę w `--gpu-vfx-check` (`cpu-vfx-tests.txt`, `cpu-vfx-samples.csv`) oraz scenę `arena` w `StrefaPhysics` (pakiet CI sprawdza teraz `--scene chain`). Menu ma pozycje 01–07; StrefaZero ma 10 opcji gracza. Model CPU, Laboratorium CPU, `--scene lab:<id>` i GPU bez zmian. `sim.golden_master` traci przypadek `arena_session`; sześć hashy scen pozostaje bez zmian. `game.training` zastąpił krótszy `game.input_pose` (bufor wejścia, IK), `game.vfx_contract` porównuje lekkie i pełne próbki cieczy na scenie laboratorium zamiast świata poligonu. Smoke test menu odwiedza 7/7 ekranów, `app.mode_faults` sprawdza 3 tryby (bez GPU: 1). Kolumna `screen` w `frame-profile.csv` i pole `screen=` w `progress.txt` testów okna numerują ekrany GPU o jeden niżej (Laboratorium GPU 5, Misja GPU 6). Na OpenGL 3.3 działa już tylko Laboratorium CPU. Atlas `soldier_pl.bmp` nie jest już wczytywany (rysował go tylko poligon); raport smoke testu nie ma pola `actor_atlas`, a brak pliku nie blokuje startu. Ścieżka zdarzeń CPU w `VfxPool` (`cpu_canvas`, `cpuSource` w `vfx_events.comp`) pozostaje do osobnego usunięcia.

## Model CPU: kolorowanie tablic w stronie i jedno odświeżenie termiki na partię wybuchów (P06)

Dwie bitowo neutralne poprawki wydajności modelu CPU ([#21](https://github.com/maershal/strefa-zero/pull/21)). **CPU-01:** ok. 100 tablic per komórka (po ~480 KiB) w `State`, `LiquidFields` i `AirFields` dostawała pamięć wprost z systemu, więc element `i` każdej tablicy leżał pod tym samym przesunięciem w stronie 4 KiB (konflikty zbiorów L1D, aliasing 4K), a czasy `StrefaPhysics --scene all` zależały od kolejności scen. `CellVector<T>` (`sim/cell_vector.hpp`) przydziela blok wyrównany do 4 KiB i przesuwa tablicę o „kolor” × 64 B (licznik przydziałów mod 64, zerowany w `State::allocate()`). **CPU-02:** `detonate()` liczył przed każdym wybuchem pełne `refresh_thermal`, do 16 razy na tick; teraz `detonate_pending` planuje partię i odświeża termikę raz, przed ostatnim wybuchem z niezerową wagą (kontrakt: wybuch nie zmienia masy ani materiału; asercja w buildach debug). Nowy przypadek `StrefaPhysics --scene chain` (płyta prochu) i test łańcucha w `sim.materials`. Mediana kroku na i5-9300HF (WSL2, GCC 13.3, 1 wątek): wood-fire 20,3 → 15,5 ms, chain 76,8 → 24,9 ms; sumy kontrolne wszystkich scen identyczne przy 1 i 2 wątkach. API `World`, GPU i domyślne opcje bez zmian.

## Start w wybranej scenie

`StrefaZero --scene gpu:<id>` startuje w scenie Laboratorium GPU, a `--scene lab:<id>` w scenie Laboratorium CPU (identyfikatory jak w `--scene-benchmark`; zły identyfikator wypisuje listę). Jedna opcja zajmuje jedno miejsce z limitu 15 opcji gracza (jest ich 11).

## Benchmark scen

Jeden powtarzalny pomiar scen w oknie: `StrefaQA --scene-benchmark <lista|all> [--seconds 60] [--vsync on|off] [--repeat N | --loop-minutes M]` uruchamia każdą scenę (12 scen Laboratorium GPU, misja, 4 sceny termiki, 15 scen Laboratorium CPU) z ustawieniami domyślnymi w widocznym oknie i odrzuca rozgrzewkę. Zapisuje rozkład czasu klatki (także osobno dla klatek z 0, 1 i 2+ tickami), wszystkie próbki GPU fizyki, prezentacji i renderu (zbierane co klatkę, bez limitu 10 000), koszt GPU na sekundę symulacji i udział budżetu 60 FPS, fazy 0–10 s i dalszą, ticki, utracony czas, zaległość zegara i flagi okna SDL (`scene-benchmark.csv`, klatki w `scene-benchmark-frames.csv` ze znacznikiem `utc_unix_ns`). Scena z oknem ukrytym, zminimalizowanym lub zasłoniętym ma status `invalid`, a scena z błędem `failed`; przebieg trwa dalej i kończy się kodem 1. Trasa misji zaczyna się od nowa po 1340 tickach. `metrics.gpu_ms` obejmuje teraz cały tick (fizyka + prezentacja termiki, tick oświetlenia, aktualizacja VFX), a monitor spowolnienia GPU w HUD nadal porównuje samą fizykę; `take_timings()`, `gpu_step_ms` i kolumna `gpu_ms` w `metrics.csv` nagrań nadal mierzą samą fizykę, a `metrics.csv` ma nowe kolumny `gpu_physics_ms` i `gpu_tick_ms`. Windows: moduł telemetrii `scripts/profiling/GpuTelemetry.psm1` (pstate, zegary, moc, limit, temperatura, powody ograniczenia zegara) i `soak.ps1` (15 min scen GPU; kryterium względne, bezwzględne `-Baseline` i telemetryczne; `-SingleProcess`). Błąd składni opcji StrefaQA trafia na stderr zamiast okna dialogowego, a konsola Windows dostaje UTF-8. Procedura: [GPU_CHECK.md](maintenance/GPU_CHECK.md).

## CI: testy GPU na Mesa bez cichych pominięć

`STREFA_REQUIRE_GL43=1` (ustawione w kroku Mesa CI) sprawia, że test GPU bez kontekstu OpenGL 4.3 kończy się kodem 1 zamiast 77; dotyczy `StrefaQA`, `StrefaZero` i binarek testów GPU (`platform::missing_gl43_exit_code()`). `gpu.thermal_edges` sprawdza wersję GL jak inne testy GPU, a `gpu.shader_cache` bez binariów programów zwraca 77 zamiast PASS. Krok CI zawodzi też przy każdym innym pominiętym teście okna (`junit-summary.py --fail-on-skipped`). `ci-smoke` obejmuje 13 testów zamiast 6 (doszły `gpu.shader_cache`, `gpu.lighting_pressure`, `gpu.readback_ring`, `gpu.instrumentation`, `gpu.renderer`, `app.laboratory_responsiveness`, `app.laboratory_four_threads`). Testy okna co sekundę zapisują `progress.txt` w profilu, więc timeout zostawia diagnozę. Nowy workflow `nightly-gpu.yml` (co noc i ręcznie) uruchamia wszystkie testy `graphics` na llvmpipe po jednym, z limitami x3 (`STREFA_GPU_TIMEOUT_SCALE`) i profilami jako artefakt. Progi i kryteria testów bez zmian.

## CI: sanitizery, Clang/libc++, `-ffp-contract=off`

Nowe joby CI Linux (core-only, blokujące): `sanitizers` (ASan + UBSan + `_GLIBCXX_ASSERTIONS`, RelWithDebInfo, wszystkie testy CPU), `tsan` (ThreadSanitizer dla `sim.numerics_parallel`, `sim.laboratory_worker` i `sim.golden_master`), `clang` (Clang 18 + libc++, Debug) i `gcc-debug` (GCC, Debug); dwa ostatnie kompilują ścieżki zależne od `NDEBUG`, z `-O2`, bo przy `-O0` `game.training` i `sim.golden_master` zajmują ok. 85% swoich limitów czasu. Z `STREFA_SANITIZE` limity czasu testów CPU rosną (TSan ×4, ASan/UBSan ×2): pod TSan `sim.golden_master` trwa ok. 510 s, `sim.numerics_parallel` ok. 190 s; progi wyników bez zmian. libc++ 18 nie ma zmiennoprzecinkowego `std::from_chars`, więc ustawienia i `--gpu-fluid-*` parsują liczby przez `core::from_chars` (`src/core/charconv.hpp`): z libstdc++ i MSVC to `std::from_chars`, z libc++ < 20 niezależna od locale rezerwa z tą samą gramatyką dziesiętną (przez `long double`, więc przyjmuje też liczby subnormalne); przy każdym błędzie wrapper zostawia wartość bez zmian, czego MSVC STL przy przepełnieniu nie robi (test w `core.settings`); `std::jthread` wymaga tam `-fexperimental-library`. Pełny TSan wszystkich testów CPU uruchamia co noc workflow `nightly.yml`. Opcja CMake `STREFA_SANITIZE=address,undefined|thread` odtwarza te joby lokalnie, a `build.sh` przyjmuje `--configuration RelWithDebInfo`. `strefa_options` ustawia jawnie `-ffp-contract=off` (GCC/Clang) i `/fp:precise` (MSVC): domyślna kontrakcja FMA GCC zmieniłaby hashe `sim.golden_master` po włączeniu `-march`. Hashe na GCC bez zmian (także z `-march=native`). Zachowanie gry na GCC i MSVC bez zmian.

## CI i rejestracja testów

Każdy test CTest ma etykietę i limit czasu; konfiguracja zawodzi, gdy któregoś brakuje. Testy CPU mają etykiety `unit`/`physics`/`determinism`/`golden` (+ `slow`), limit 120 s (`slow` 300 s) i `PROCESSORS` równe liczbie wątków roboczych; `ui.input_clamp` buduje się także bez SDL/OpenGL. Testy `graphics` mają `RESOURCE_LOCK gpu`, więc `build.sh` i presety uruchamiają CTest równolegle. Zestaw okienkowy CI to etykieta `ci-smoke` zamiast dwóch rozjechanych wyrażeń regularnych (`build.sh` nie uruchamia już w nim `gpu.laboratory_ui`, którego CI nie sprawdzało). Opcje i nagrania sesji są w bibliotece `strefa_launch` (bez SDL/GL) zamiast kompilacji w pięciu celach. CI Linux: `ccache`, cache archiwów zależności (pobieranych przez CMake do `STREFA_DOWNLOAD_CACHE`), wszystkie rdzenie, raport JUnit w podsumowaniu, osobny job `core-only`; Windows: macierz Release + core-only. `build.ps1 -CoreOnly` respektuje `-Configuration` i buduje w `build/<konfiguracja>-core`, a na MSVC pomija `sim.golden_master` do czasu P11 ([#15](https://github.com/maershal/strefa-zero/issues/15)). Zmiany samej dokumentacji pomijają kompilację w jobie `changes`, ale `linux-status`/`windows-status` zawsze raportują wynik; `docs/LINUX_WSL.md` i `docs/QUICKSTART.md` trafiają do paczki, więc uruchamiają pełne CI. Kod gry bez zmian.

## Higiena PR i recenzja przed scaleniem

Szablon PR (`.github/pull_request_template.md`) wymaga sekcji Goal / Changes / Tests / Risks / Out of scope, deklaracji dotkniętych kontraktów, listy testów GPU nieuruchomionych lokalnie i kontroli przed scaleniem. Workflow `pr-hygiene` (`scripts/pr-hygiene.sh`) zawodzi przy brakującej sekcji, dodanym pliku > 1 MB, surowych danych pomiarowych w repozytorium i zmianie > 800 linii kodu bez etykiety `large-pr-approved`. `/review-pr <numer>` uruchamia subagenta `pr-reviewer` (tylko odczyt) i publikuje recenzję jako komentarz. `CODEOWNERS` obejmuje `src/gpu`, shadery, CMake, `.github` i `CLAUDE.md`. Kod gry bez zmian.

## Zegar i tempo dema

Po przestoju gra nie przyspiesza, a w przeciążeniu nie wpada w długie slow-motion. Tryb interaktywny przycina deltę klatki do 0,1 s, ogranicza dług do 0,25 s i wykonuje w klatce najwyżej nominalną liczbę kroków + 1 (maks. 4). Przy VSync delta jest przyciągana do okresu odświeżania, więc 60 Hz daje stałe 2 kroki. Pominięty czas jest liczony. HUD misji i Laboratorium GPU pokazuje tempo, utracony czas, czas GPU na krok i ostrzeżenie o spowolnieniu GPU. Nagrania i walidacje zachowują pełny dług. `gpu.mission_ui` kończy się po 1700 krokach niezależnie od FPS, ma wewnętrzny limit czasu z raportem postępu i od razu zapisuje `gpu-startup.txt`. [Raport](reports/DEMO_CLOCK.md).

## Teksty i spójność dema

Menu ma numerację 01–08 i nazwy trybów zgodne z README, QUICKSTART i LINUX_WSL: Misja GPU, Laboratorium GPU, Poligon CPU, Laboratorium CPU. UI nie pokazuje kodów iteracji; żargon (Div RMS, generacja HUD, PCG, liczniki efektów) trafił do sekcji „Diagnostyka” z podpowiedziami. Komunikaty wyjątków są po polsku. „O projekcie” opisuje demo silnika, a ukończona Misja GPU pokazuje „MISJA UKOŃCZONA”. Obraz wody i efekty zapisują się w `settings.ini` jak światło. Oświetlenie i termika są oznaczone jako eksperymentalne z kosztem z raportów; podniesienie oświetlenia trafia do `settings.ini` dopiero po „Zapisz na stałe”, a termika działa tylko w bieżącej sesji. Domyślne wartości bez zmian.

## Stabilność dema

Błąd w trybie (świat GPU, laboratorium CPU, poligon) nie kończy już programu: tryb zostaje zwolniony, menu pokazuje komunikat, a wpis trafia do `errors.log` w katalogu profilu. Suwaki przycinają wartości wpisane Ctrl+klikiem (wcześniej „kJ/s”, „Masa/s” i „Pędzel” termiki kończyły proces). Na OpenGL 3.3 pozycje wymagające 4.3 są wyszarzone z wyjaśnieniem, a `--mission`/`--gpu-laboratory` wracają do menu. „Reset sceny” przywraca ostatnio wczytaną scenę, także termiki. `settings.ini` zapisuje się po zakończeniu edycji suwaka, nie w każdej klatce. Testy: złoty wzorzec CPU (`sim.golden_master`), `ui.input_clamp`, `--smoke-test` odwiedza 8/8 ekranów, nowe `gpu.mission_ui_quick` i `app.mode_faults` (StrefaQA, także w CI). Symulacja bez zmian.

## Porządki — podział StrefaZero / StrefaQA

`StrefaZero` zawiera grę i 10 opcji gracza (`--help`); walidacje, benchmarki, profile i pokrętła eksperymentów przeszły do osobnego programu `StrefaQA` (biblioteka `strefa_diagnostics`) z niezmienioną semantyką. CTest uruchamia tryby QA przez `StrefaQA` bez zmiany nazw, etykiet i limitów czasu; `app.opengl_smoke`, `app.opengl33_smoke` i `gpu.mission_ui` nadal sprawdzają `StrefaZero`. `Application` przyjmuje `LaunchConfig` zamiast 21 parametrów. Stan wyjściowy: [INVENTORY.md](maintenance/INVENTORY.md).

## Porządki — osobne repozytorium pomiarów

Surowe dane z `docs/measurements/` (12 312 plików, 679 MB) przeniesiono bajt w bajt do [strefa-zero-measurements](https://github.com/maershal/strefa-zero-measurements/tree/88ba1601a3c6ab19b0e97a3ed8e679a593e09539); katalogi bez manifestu dostały tam własne `SHA256SUMS.txt`. Linki w raportach i planach są permalinkami do tego commita. Historii repozytorium nie przepisywano, więc starsze commity nadal zawierają dane. Usunięto hook Claude Code blokujący odczyt pomiarów wraz z jego testem w CI.

## Wydanie I11 Preview

Gotowy program dla Windows i pełne surowe obrazy QA znajdują się w [wydaniu I11 Preview](https://github.com/maershal/strefa-zero/releases/tag/v0.7.0-i11-preview.1). [Instrukcja pobrania i odtworzenia obrazów](QA_IMAGES.md) opisuje układ archiwum. Kod oraz raporty obejmują etapy I05–I11; oświetlenie i termika pozostają domyślnie wyłączone z powodu niespełnionych budżetów.

## I11 — oświetlenie i styl

Opcjonalne `--gpu-lighting-quality off|low|high` dodaje światła 2D, cienie reagujące na destrukcję, liniowy HDR, bloom oraz paletę i wizualną wilgoć piasku. Misja i narzędzia korzystają ze wspólnego stanu; ustawienia światła są niezależne od jakości wody. Windows 67/68, GCC 11/11. Low osiąga do +1.028 ms przy limicie 0,35 ms; domyślne `off` pozostaje, a odbiór aktywnego okna: otwarty. Wstrząs i aberracja są osobno wyłączalne. [Raport I11](reports/I11_LIGHTING.md) zawiera kontrakt, sposób uruchomienia i wyniki.

## I10 — termika, gazy i ogień GPU

Opcjonalny moduł wspólnego świata GPU dodaje zachowawczy transport ciepła i gazów, spalanie drewna/oleju/gazu, parowanie/skraplanie oraz fazy lodu, lawy i metalu. Narzędzia pokazują temperaturę, tlen, paliwo, prędkość i ciśnienie projekcji. Sceny: `--gpu-thermal-scene fire|oil|quench|phases`; w misji: `--gpu-thermal on`. Nagrania v3 zapisują źródła energii; v1/v2 pozostają zgodne.

Termika jest domyślnie wyłączona: końcowa macierz nie spełnia budżetu 0,70 ms/tick dla scen gorących ani 0,05 ms dla zimnej włączonej termiki. Funkcjonalny zakres, testy, koszty i ograniczenia materiałów opisuje [raport I10](reports/I10_GPU_THERMAL.md). Kontrola: `--gpu-thermal-check --profile wyniki`; pomiar: `--gpu-thermal-benchmark --profile pomiary`.

## I09 — wspólne efekty GPU

`--gpu-vfx-quality off|low|high` steruje eksplozjami, trafieniami, plecakiem oraz wtórnymi cząstkami wody. Misja, laboratorium GPU i poligon CPU na GL 4.3 współdzielą pulę 16 384 slotów. Fizyka pozostaje domyślnie legacy, obraz wody basic. Na GL 3.3 działa uproszczony fallback.

Kontrole: `--gpu-vfx-check --profile wyniki`, pomiary: `--gpu-vfx-benchmark --profile pomiary`. [Raport I09](reports/I09_GPU_VFX.md) opisuje architekturę, LOD low, testy, budżet i ograniczenia.

Odbiór wydajności I09 pozostaje otwarty: końcowy najgorszy segment low dodał 0,678 ms przy limicie 0,25 ms. Szczegóły i warunki pomiarów są w raporcie I09.

## I08 — renderer i optyka cieczy

Renderer gry i narzędzi składa tło, teren, materiały i postać przed wodą. Woda oraz olej podbarwiają zanurzone obiekty i korzystają z refrakcji sprawdzającej cały odcinek próbkowania. Tarcze mają czytelny znak, HP i potwierdzony błysk trafienia.

`--gpu-render-quality basic|standard|high` zmienia wyłącznie obraz, także bez resetu w narzędziach. Domyślne `basic` wynika z pomiarów GTX 1650; `standard` dodaje filtr bilateralny, grubość segmentową i połysk, `high` także pianę i kaustyki. Rozdzielczość renderu pozostaje 960 × 576 niezależnie od rozmiaru okna. Fizyka nadal domyślnie `legacy`.

Kontrole i pomiary: `--gpu-render-check --profile wyniki`, `--gpu-render-benchmark --profile pomiary`. [Raport I08](reports/I08_SCENE_RENDERER.md) opisuje kontrakt przebiegów, testy, budżet i ograniczenia.

## I07 — opcjonalna fizyka cieczy

Domyślny profil `legacy` zachowuje ustawienia I06. Eksperymentalny profil `balanced` dodaje ważone granice, napięcie 2D, adhezję i ograniczoną wirowość: `StrefaZero.exe --mission --gpu-fluid-profile balanced`. Te same ustawienia działają w narzędziach świata. Nagrania v2 zawierają konfigurację fizyki; starsze nagrania v1 wymagają `legacy`.

Walidacja: `StrefaZero.exe --gpu-fluid-check --gpu-fluid-profile balanced --profile wyniki-i07`. Wyniki, koszt i ograniczenia: [I07_FLUID_QUALITY.md](reports/I07_FLUID_QUALITY.md).

## I00–I06 — rozwój GPU i protokół gry

**I06 (2026-10-30):** dodano jedną sesję reguł CPU, numerowane komendy i niezawodne zdarzenia, potwierdzenia i zwroty amunicji, tolerancję skoku, wejście poza areną oraz wspólną pozę/IK. [Raport I06](reports/I06_GAMEPLAY_PROTOCOL.md) zawiera walidację i jawne ograniczenia. Końcowe serie direct osiągają p95 CPU submit 0,029–0,042 ms/tick; wcześniejsze wyższe wyniki pozostają w raporcie, a stabilność wydajności jest nadal otwarta.

**Aktualizacja 2026-10-30:** decyzją użytkownika **I04.5 odłożono** z niespełnionym celem 1,5 ms i nierozpoznaną przyczyną skoków GPU. G3-C nie jest kontynuowane. Wdrożono **[I05 — jeden świat gry i narzędzi](reports/I05_SHARED_WORLD.md)**: jeden komplet 42 programów, zachowanie sceny między widokami, leniwe tworzenie CPU, opcjonalny cache shaderów i nagrywanie/odtwarzanie wspólnej sesji. Regresja Windows: 53/54, timeout okna misji wystąpił także na poprzedniej I04.5; szczegóły w raporcie I05.

**Eksperyment I04.5-C:** przeprowadzono 16 z 16 zaplanowanych pomiarów przepustowości [wariantów maski faz i lokalnego potwierdzenia projekcji](reports/I04_5C_GPU_WORK.md). Nie potwierdzono przyspieszenia. Opcje `phase_gating` i `skip_zero_projection` pozostają domyślnie OFF; wyniki QA są prowadzone w raporcie C. Poprawiono przekazywanie początkowej polityki odczytów do świata, także w starszych helperach. Badanie transportu opisuje [raport I04.5-B](reports/I04_5B_GPU_TRANSPORT.md); Wyniki późniejszego badania odczytów są w raporcie D poniżej.

**I04.5-B — transport:** dodano eksperymentalny UploadRing i ścieżki staged/immutable/auto z fallbackiem GL 4.3. Pełne QA **28/28 PASS**, porównanie **36/36 procesów**. Brak spójnej przewagi uzasadniającej zmianę domyślnego `direct`; duża zmienność między sesjami wystąpiła na identycznym EXE. Historyczne błędy C i ograniczenia są zachowane w [raporcie B](reports/I04_5B_GPU_TRANSPORT.md).

**I04.5-D — odczyty sąsiadów:** dodano eksperymentalne narrow i aktualizowany cache sorted. **35/35 QA**, **18/18 procesów porównawczych** i **7 okien bez utraty czasu**. Domyślne pozostają full/direct i obie opcje C OFF: cache +2 MiB spowalnia większe sceny, a niewielki zysk narrow nie jest spójny między scenami. [Raport D](reports/I04_5D_GPU_NEIGHBOR_READS.md) opisuje wyniki i warunki dalszego E.

**Stan po I04.5-E0, przed Q — profil kosztów i Dmax:** **16/16 pomiarów**, **6/6 kontroli**, 384 snapshoty. Profil wskazuje PBF w misji i kontakt ziaren w dużych scenach; lokalny Dmax odroczono, sondy pozostają OFF. Pełne QA **37/38**: zmienność wcześniejszego testu sprzężenia odtworzono także na niezmienionym D. Najpierw wymaga wyjaśnienia baza QA, potem punktowe strojenie PBF. [Raport E0](reports/I04_5E0_GPU_COSTS.md).

**I04.5-Q — metoda QA sprzężenia:** stara reguła odrzuciła identyczne referencje 1/16. Nowe odtwarzanie wspólnych stanów i stałe budżety przeszły **12/12** powtórek, wykrywając każde celowe wyłączenie sprzężenia. **38/38 w nowym protokole Q**; dawna reguła pozostaje diagnostyką, solver nie został zmieniony. Późniejsze badanie grup opisuje G1 poniżej. [Raport Q](reports/I04_5Q_GPU_COUPLING_QA.md).

**I04.5-G1 — niezależne grupy PBF:** `--gpu-pbf-size 64|128|256`, przy zachowaniu ziaren i redukcji 256. **44/44 QA**, po trzy powtórki Q na konfigurację, **16/16** końcowych pomiarów i **8/8** widocznych okien z fokusem bez utraty czasu. Brak powtarzalnego zysku: misja G 256/64 **2,83006/2,82413 ms**, więc domyślne 256 pozostaje bez zmian. Cel GPU 1,5 ms otwarty. [Raport G1](reports/I04_5G_GPU_PBF_GROUPS.md) zawiera kompletne dane, próby wstępne i odrębną propozycję G2; `scripts/profiling/profile-pbf.ps1` i `scripts/profiling/analyze-pbf.py` odtwarzają porównanie z opublikowaną Q.

**I04.5-G2 — kontrakt dostępu do banków PBF:** `--gpu-pbf-restrict on|off` obejmuje wyłącznie korektę i XSPH; domyślnie OFF. **52/52 QA**, 128/128 odrzuconych błędów wiązań, 8/8 Q i usterek, 6/6 widocznych okien z fokusem. Dwie serie po 18/18 procesów nie potwierdziły powtarzalnego przyspieszenia; w szybszej OFF/ON **2,81512/2,81293 ms**. Ta sama niezmieniona G1 miała około **2,8→12→2,8 ms**; przyczyna otwarta. [Raport G2](reports/I04_5G2_GPU_PBF_RESTRICT.md) zachowuje obie serie, faktyczne źródła GL, ograniczenia i punkt wyjścia do diagnozy G3.

**I04.5-G3-A — obserwacja zmienności:** runtime bez zmian; nowy harness zapisuje stan okna/fokusu, CPU, AC, priorytet i liczniki silników GPU. **25/25 procesów + 2/2 kontrole**, 13/13 negatywnych kontroli analyzera, 384 rekonstrukcje bez pominiętych par. Ukryta misja G1 bez sond **2,785–2,898 ms**; skoku do 12 ms nie odtworzono. Przyczyna i cel 1,5 ms nadal otwarte. [Raport G3-A](reports/I04_5G3_GPU_VARIANCE.md) zachowuje narzut, dane i wynik pierwszej ograniczonej próby; dalsze odtworzenie opisuje G3-B poniżej.

**I04.5-G3-B — wolny reżim odtworzony:** niezmieniona G1 po pełnym QA + Q zmieniła misję z **2,77 na 11,34 ms/tick**, a później wróciła do około 2,8 ms przed pokazaniem okna. **52/52 świeżego QA**, 6/6 dodatkowych Q, 192 rekonstrukcje w wolnym reżimie bez pominiętych par; histogramy i CSV 16k/32k identyczne z szybkimi próbami. To postęp diagnostyczny, bez nowej optymalizacji. Przyczyna pozostaje otwarta; następne G3-C rozdziela czas bezczynności i proces nadzorujący. [Raport G3-B](reports/I04_5G3B_GPU_REPLAY.md).

[Plan rozwoju GPU, wspólnego świata, wody i efektów](plans/PLAN_ROZWOJU_GPU.md) zawiera analizę review architektury z 2026-10-28, kolejność wdrożenia, zależności, cele pomiarowe i rejestr postępu. Wdrożono [instrumentację I00](reports/I00_GPU_PROFILING.md) i [pierścień odczytów I01](reports/I01_GPU_READBACK.md). Domyślny HUD korzysta z trzech slotów i odczytu na poziomie klatki, z trwałym mapowaniem lub fallbackiem GL 4.3. Wdrożono również [I02 — przebiegi, wiązania i FIFO](reports/I02_GPU_EXECUTION.md): 27 programów compute, około 72% mniej wywołań GL w porównywanym ticku i około 7% krótszy krok GPU misji w kontrolowanej serii. Wdrożono [I03 — dane i kompletne sąsiedztwo](reports/I03_GPU_NEIGHBORS.md): sortowane zakresy stabilnych ID, SoA, 42/43 → 2 budowy indeksu na tick i około 15% krótszy krok GPU misji względem ścieżki I02 w kontrolowanym A/B. Wdrożono [I04 — lokalne reakcje postaci](reports/I04_GPU_COUPLING.md): zwarta kolejka rzeczywistych reakcji, osobne kanały, redukcja hierarchiczna i ograniczenie próbek kapsuły do jej otoczenia. Domyślny combined łączy redukcję PBF i kontaktu, z osobnymi kanałami reakcji. Historyczny zakres review obejmował eksperyment PBF G po jawnej zmianie metody QA w Q; dalsze strojenie odłożono. Lokalny E pozostaje warunkowy. B/D zakończono jako badania; full/direct pozostają domyślne. Obie opcje C pozostają OFF. Decyzja użytkownika z 2026-10-30 zdejmuje blokadę I05; nie stanowi odbioru wydajności I04.5. Końcowa regresja I04: 21/21, okna combined 3/3; 16k/32k ziaren około 29%/33% krócej na GPU. Zysk małej misji nie jest potwierdzony, a cel 1,5 ms pozostaje otwarty. Historyczne spowolnienia opisano i zachowano w raportach.

## Misja GPU 0.7

Wybierz **Misja GPU — rozpocznij grę** albo `StrefaZero.exe --mission`. Zniszcz trzy tarcze i dotrzyj do zielonego wyjścia. Przestrzel zaporę oraz podporę silosu, aby uwolnić wodę i piasek. Postać, broń i materiały współdziałają na GPU; gracz chodzi po usypach, rozpycha ziarna i doświadcza wyporności. Pomarańczowe przegrody są zniszczalne. Sterowanie jak na poligonie; F5 odtwarza misję.

Aktywne ID oraz pośrednie uruchamianie obliczeń i rysowania zastępują przetwarzanie całej puli po użyciu pędzla. Modele, architektura, ograniczenia i pomiary: [GPU_MISSION_070.md](reports/GPU_MISSION_070.md). Testy: `--mission-test --profile <folder>` i `--mission-smoke-test --profile <folder>`.

## Laboratorium GPU 0.6.1

W menu wybierz **Laboratorium GPU — ciecze i ziarna** lub uruchom `StrefaZero.exe --gpu-laboratory`. Woda i olej korzystają z solvera PBF, a piasek, popiół i metalowe drobiny z kontaktów PBD. Krok czasu wynosi 1/120 s i zawiera dwa podkroki. Ruch oraz powierzchnie cieczy są interpolowane; cząstki nie przeskakują całymi rzędami siatki.

LPM rysuje, PPM usuwa, kółko zmienia pędzel, Spacja pauzuje, F wykonuje krok. Nowe sceny: **Klepsydra**, **Olej pod wodą**, **Kropla oleju**. Przegląd zmian i testy: [PHYSICS_REVIEW_061.md](reports/PHYSICS_REVIEW_061.md). Oprócz trzech scen ziaren i pustej planszy dostępne są zbiornik wody, przerwana zapora, naczynia połączone, olej na wodzie i piasek w wodzie. Limit 32768 obejmuje wspólnie ciecze i ziarna. Stan, edycja, wyszukiwanie sąsiadów i renderowanie pozostają na GPU. Panel podaje czas obliczeń karty, błąd gęstości cieczy oraz pominięty czas przy przeciążeniu.

Gazy, temperatura, reakcje oraz referencyjny poligon CPU pozostają w poprzednim modelu. Misja GPU korzysta ze wspólnego świata postaci i materiałów. Światy nie wymieniają jeszcze stanu. Ciecze GPU używają innego modelu niż CPU/MAC. Matematyka, ograniczenia, testy i pomiary: [GPU_LIQUIDS.md](reports/GPU_LIQUIDS.md). Historia ziaren 0.5: [GPU_MIGRATION.md](reports/GPU_MIGRATION.md).

Aplikacja próbuje utworzyć kontekst OpenGL 4.3 i wraca do 3.3, jeśli sterownik go nie udostępnia. `--opengl33` wymusza starszy kontekst do kontroli zgodności; tryb ziaren GPU jest wtedy niedostępny. Nie jest wymagana instalacja CUDA ani Vulkan.

## Wydajność i matematyka 0.4.2

Stała pula CPU, MIC(0), ograniczenie skanowania cieczy, pomijanie pustych kanałów i ponowne używanie buforów. Poprawione CFL, wymiana ciepła wielu sąsiadów, szczelne składowe ciśnienia i aktywacja gorącego paliwa. Testy porównują bitowo 1/2/4 wątki. Pomiary fizyki, źródła metod i ocena GPU: [PERFORMANCE_AUDIT.md](reports/PERFORMANCE_AUDIT.md).

Fizyka laboratorium pracuje w osobnym wątku, a okno dostaje niezmienne obrazy świata. Nie ma nadrabiania ośmiu kroków przed kolejną obsługą wejścia. Panel pokazuje faktyczne kroki fizyki/s osobno od FPS okna. Ciężka scena może spowolnić czas symulacji, ale nie zatrzymuje menu i kontrolek. Szczegóły i wyniki: [LAB_PERFORMANCE.md](reports/LAB_PERFORMANCE.md).
