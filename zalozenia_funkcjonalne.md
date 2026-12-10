# Założenia funkcjonalne: Szachy 3D

**Platforma:** Windows (C++)  
**Technologia:** OpenGL 3.0, GLSL 1.30

---

## 1. Opis projektu
Projekt polega na stworzeniu trójwymiarowej gry szachowej działającej w czasie rzeczywistym. Aplikacja umożliwia rozegranie partii szachów przez dwóch graczy przy jednym komputerze na interaktywnej scenie 3D ze swobodną pracą kamery, animacjami ruchów oraz efektami oświetlenia, odbić i cieni.

---

## 2. Scena i obiekty 3D
- **Plansza szachowa:**
  - Szachownica 8×8 z obramowaniem, podzielona na osobne pola reagujące na wybór myszą i podświetlanie.
  - Miejsce po bokach planszy przeznaczone na odkładanie zbitych figur.
- **Bierki:**
  - Pełny zestaw 32 figur (pion, wieża, skoczek, goniec, hetman, król) w dwóch wariantach kolorystyczno-materiałowych (jasne i ciemne).
  - Modele przechowywane w buforach wierzchołków (VBO) wraz z wektorami normalnymi i współrzędnymi tekstur.

---

## 3. Grafika i efekty wizualne
- **Oświetlenie i materiały (GLSL 1.30):**
  - Własne shadery wierzchołków i fragmentów realizujące cieniowanie w modelu Blinna-Phonga.
  - Obsługa głównego oświetlenia sceny oraz dodatkowego, ruchomego źródła światła punktowego.
  - Zróżnicowane materiały dla jasnych i ciemnych figur, pól szachownicy oraz drewnianej ramy.
- **Tekstury i detale powierzchni:**
  - Teksturowanie planszy i obramowania z użyciem mipmap.
  - Mapowanie normalnych (*normal mapping*) nadające powierzchni szachownicy i ramy wyczuwalną pod światło fakturę (np. drewno lub kamień).
- **Odbicia i cienie:**
  - Efekt wypolerowanej powierzchni szachownicy odbijającej stojące na niej figury (zrealizowany przy użyciu bufora szablonowego i półprzezroczystości).
  - Cienie rzucane przez bierki na planszę.
  - Opcjonalny efekt mgły wygaszający tło sceny.

---

## 4. Sterowanie, kamera i interakcja
- **Wybór i wykonywanie ruchów myszą:**
  - Kliknięcie lewym przyciskiem myszy na własną figurę zaznacza ją i podświetla na szachownicy pola, na które może się ruszyć lub wykonać bicie.
  - Kliknięcie na jedno z podświetlonych pól uruchamia ruch figury.
  - Kliknięcie w inne miejsce anuluje wybór.
- **Animacje:**
  - Płynne przesuwanie figur pomiędzy polami (ruch po linii prostej dla większości figur oraz ruch po łuku nad innymi bierkami dla skoczka).
  - Odsuwanie zbitych figur na bok planszy.
- **Praca kamery:**
  - Kamera orbitalna sterowana prawym przyciskiem myszy (obrót wokół planszy) oraz rolką (przybliżanie i oddalanie).
  - Szybkie przełączanie widoków: od strony białych, od strony czarnych oraz widok z góry.
  - Możliwość przełączania widoku między rzutem perspektywicznym a ortogonalnym.

---

## 5. Zasady rozgrywki
- **Tryb gry:** gra dla dwóch osób przy jednym komputerze (*hot-seat*) z podziałem na tury białych i czarnych.
- **Logika szachowa:**
  - Sprawdzanie poprawnych ruchów i bić dla każdego typu figury z uwzględnieniem blokowania drogi przez inne bierki.
  - Wykrywanie szacha oraz końca partii.
  - Promocja piona po dotarciu na ostatnią linię.
- **Obsługa partii:**
  - Możliwość cofnięcia ostatniego ruchu.
  - Reset planszy do ustawienia początkowego w dowolnym momencie.

---

## 6. Skróty klawiszowe i ustawienia widoku
Podczas działania programu użytkownik może z klawiatury przełączać ustawienia widoku oraz efekty graficzne:
- `1` / `2` / `3` – kamera od strony białych / czarnych / widok z góry,
- `P` – przełączenie rzutu perspektywicznego i ortogonalnego,
- `N` – włączenie / wyłączenie mapowania normalnych,
- `R` – włączenie / wyłączenie odbić na powierzchni planszy,
- `C` – włączenie / wyłączenie cieni,
- `F` – włączenie / wyłączenie mgły,
- `L` – włączenie / zatrzymanie ruchu dodatkowego światła,
- `M` – podgląd siatki modeli (*wireframe*),
- `Z` – cofnięcie ostatniego ruchu,
- `F5` – nowa gra.
