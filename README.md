# ChessGL (OpenGL / GLSL 1.30)

Interaktywna aplikacja 3D czasu rzeczywistego umożliwiająca rozegranie partii szachów dla dwóch graczy (*hot-seat*) na trójwymiarowej scenie z obsługą kamery orbitalnej, selekcji obiektów myszą, cieni, odbić lustrzanych oraz mapowania normalnych.

---

## Funkcjonalności

- **Logika szachowa:**
  - Pełna walidacja legalnych ruchów i bić dla wszystkich 6 typów figur (pion, wieża, skoczek, goniec, hetman, król).
  - Wykrywanie szacha (czerwone podświetlenie pola króla + baner `SZACH!`), szach-mata oraz pata.
  - Automatyczna promocja piona do hetmana po dotarciu na ostatnią linię.
  - Historia ruchów z możliwością cofania (`Z`), restartem partii (`F5`) oraz odkładaniem zbitych bierek po bokach planszy.
- **Grafika 3D i shadery (GLSL 1.30):**
  - Programowalny potok renderowania (`phong.vert`, `phong.frag`, `flat.vert`, `flat.frag`).
  - Oświetlenie **Blinna-Phonga** z dwoma źródłami światła (główne światło kierunkowe/punktowe nad planszą + ruchome światło akcentujące).
  - Proceduralnie generowane modele figur (bryły obrotowe + fazowany skoczek) i tekstury drewna/marmuru z mipmapami oraz **mapowaniem normalnych (*Normal Mapping*)** w przestrzeni stycznych (`TBN`).
  - Lustrzane odbicia figur na powierzchni wypolerowanej szachownicy z wykorzystaniem **bufora szablonowego (`stencil buffer`)** i mieszania kolorów (`GL_BLEND`).
  - Płaskie cienie rzucane na planszę z użyciem macierzy projekcji cienia oraz bufora szablonowego zapobiegającego podwójnemu przyciemnieniu.
  - Opcjonalny efekt mgły dystansowej i tryb podglądu siatki (*wireframe*).
- **Interakcja i kamera:**
  - Selekcja figur i pól docelowych lewym przyciskiem myszy metodą *color-picking* (`glReadPixels`).
  - Kamera orbitalna sterowana prawym przyciskiem myszy, rolką oraz klawiaturą, z predefiniowanymi widokami i przełączaniem rzutu **perspektywiczny ↔ ortogonalny**.
  - Płynne animacje ruchu figur (w tym skok skoczka po łuku).
  - Ekranowy interfejs HUD (aktualna tura, komunikaty o szachu/macie/pacie, legenda skrótów).

---

## Wymagania i zależności

- **System operacyjny:** Windows
- **Kompilator:** C++17 (np. MinGW-w64 / GCC lub MSVC)
- **Narzędzie budowania:** CMake >= 3.20
- **Biblioteki** *(pobierane automatycznie przez CMake `FetchContent` i linkowane statycznie)*:
  - `FreeGLUT` (v3.6.0)
  - `GLEW` (`glew-cmake` 2.2.0)
  - `GLM` (1.0.1)

---

## Budowanie i uruchomienie

### Wariant 1: CMake + Ninja / MinGW
```powershell
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 8
```

### Wariant 2: Visual Studio (MSVC)
```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

### Uruchomienie
Po zbudowaniu plik wykonywalny `ChessGL.exe` oraz skopiowany katalog `shaders/` znajdują się w folderze `build/` (lub `build/Release/` w przypadku MSVC).

```powershell
cd build
.\ChessGL.exe
```

> **Uwaga:** Katalog `shaders/` musi znajdować się w bieżącym katalogu roboczym obok `ChessGL.exe`.

---

## Sterowanie

### Mysz
| Akcja | Działanie |
| :--- | :--- |
| **LPM** | Zaznaczenie figury / wybór podświetlonego pola docelowego |
| **PPM + ruch** | Obrót kamery orbitalnej wokół planszy |
| **Rolka myszy** | Przybliżanie / oddalanie kamery |

### Klawiatura
| Klawisz | Działanie |
| :--- | :--- |
| `1` / `2` / `3` | Kamera od strony białych / czarnych / widok z góry |
| `Strzałki` | Obrót i pochylenie kamery |
| `P` | Przełączenie rzutu: perspektywiczny / ortogonalny |
| `N` | Włączenie / wyłączenie mapowania normalnych (*Normal Mapping*) |
| `R` | Włączenie / wyłączenie odbić na planszy (bufor szablonowy) |
| `C` | Włączenie / wyłączenie cieni na planszy |
| `F` | Włączenie / wyłączenie mgły |
| `L` | Włączenie / zatrzymanie animacji dodatkowego światła |
| `M` | Tryb wyświetlania siatki trójkątów (*wireframe*) |
| `Z` | Cofnięcie ostatniego ruchu |
| `F5` | Nowa gra (reset planszy) |
| `Esc` | Wyjście z programu |

---

## Struktura projektu

```text
.
├── CMakeLists.txt          # Konfiguracja CMake i automatyczne pobieranie bibliotek
├── shaders/
│   ├── phong.vert          # Vertex shader (transformacje, macierz TBN)
│   ├── phong.frag          # Fragment shader (Blinn-Phong, tekstury, normal map, mgła)
│   ├── flat.vert           # Vertex shader dla cieni i selekcji
│   └── flat.frag           # Fragment shader jednolitego koloru
└── src/
    ├── ChessGame.h         # Definicje typów i interfejs logiki szachowej
    ├── ChessGame.cpp       # Zasady gry, walidacja ruchów, szach/mat/pat, undo
    ├── Graphics.h          # Interfejs meshów, shaderów, tekstur i generatora figur
    ├── Graphics.cpp        # Obsługa VAO/VBO/EBO, kompilacja GLSL, geometria i tekstury
    └── main.cpp            # Pętla główna, kamera, renderowanie wieloprzebiegowe, HUD, wejście
```

---

## Architektura renderowania (przebiegi klatki)

Każda klatka w `displayCallback()` w `src/main.cpp` jest rysowana w następującej kolejności:
1. **Odbicia lustrzane:** zapisanie maski pól szachownicy do bufora szablonowego (`stencil = 1`), następnie wyrenderowanie odbitych w osi Y figur (`glFrontFace(GL_CW)`) i wyczyszczenie bufora głębi.
2. **Szachownica:** narysowanie 64 pól z teksturą marmuru, mapą normalnych oraz podświetleniem wybranego pola, dozwolonych ruchów i szachowanego króla (z użyciem `GL_BLEND`, gdy odbicia są aktywne).
3. **Obramowanie planszy:** drewniana rama z własną teksturą i mapą normalnych.
4. **Cienie płaskie:** rzutowanie sylwetek figur na płaszczyznę planszy za pomocą macierzy cienia i bufora szablonowego (`GL_INCR` zapobiega wielokrotnemu przyciemnianiu nakładających się trójkątów).
5. **Figury 3D:** właściwe figury na planszy, figura w trakcie animacji oraz zbite figury odłożone po bokach.
6. **Interfejs 2D (HUD):** wskaźnik tury, komunikaty o szachu/macie/pacie oraz pasek skrótów.

---

## Możliwości rozbudowy

- **Zasady specjalne szachów:** dopisanie roszady i bicia w przelocie (*en passant*) w `ChessGame::pseudoMoves()` i `ChessGame::makeMove()`.
- **Zewnętrzne modele i tekstury:** podmiana funkcji `create*Mesh()` w `Graphics.cpp` na loader plików `.obj` oraz zastąpienie proceduralnych tekstur wczytywaniem plików `.png`/`.jpg` (np. przez `stb_image.h`).
- **Zegar szachowy / AI:** dodanie prostego algorytmu *minimax* z odcinaniem alfa-beta jako opcjonalnego przeciwnika komputerowego.
