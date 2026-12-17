# SEAT TOLEDO II – FREE RIDE (v1.0)

Gra samochodowa 3D na PSP: swobodna jazda, drift, tuning, garaż, 4 samochody.
Cały kod jest w C (PSPSDK / PSP GU). Modele, tekstury, dźwięki i muzyka są generowane w kodzie,
więc nie ma żadnych zewnętrznych plików poza ikoną.

## Jak zdobyć gotowy EBOOT.PBP (bez instalowania czegokolwiek)

1. Załóż darmowe konto na github.com i utwórz nowe repozytorium (New repository).
2. Wgraj do niego całą zawartość tego folderu (Add file -> Upload files; przeciągnij pliki
   razem z folderami `src`, `.github`, `tools`, `tests`, oraz `Makefile` i `ICON0.PNG`).
3. Wejdź w zakładkę **Actions**. Uruchomi się zadanie „Zbuduj EBOOT dla PSP”
   (jeśli nie – wybierz je i kliknij *Run workflow*).
4. Po ok. 2-3 minutach otwórz zakończone zadanie i na dole pobierz artefakt **SEATFREERIDE**.
5. Rozpakuj. Dostajesz folder `SEATFREERIDE` z plikiem `EBOOT.PBP`.
   - PSP: skopiuj folder do `ms0:/PSP/GAME/`.
   - PPSSPP: Gra -> Wczytaj... -> wskaż `EBOOT.PBP`.

Alternatywa na własnym komputerze z Dockerem:
`docker run --rm -v "$PWD":/src -w /src pspdev/pspdev make`

Zapis gry (`save.dat`) trafia do folderu gry obok `EBOOT.PBP`.

## Sterowanie

| Przycisk | Funkcja |
|---|---|
| Analog / D-pad L-P | Skręcanie |
| X | Gaz |
| O | Hamulec (w automacie na postoju: cofanie) |
| Kwadrat | Sprzęgło (także „kop sprzęgłem” do wejścia w drift) |
| Trójkąt | Hamulec ręczny |
| L / R | Bieg w dół / w górę (w automacie L przy postoju: wsteczny/jazda) |
| D-pad Góra | Klakson |
| D-pad Dół (przytrzymaj) | Ustaw auto na kołach |
| SELECT | Zmiana kamery (za autem, daleko, maska, z góry, filmowa) |
| START | Pauza (reflektory, pora dnia, pogoda, reset, zakończ jazdę) |

## Co jest w grze

- **Model jazdy**: silnik z krzywą momentu, sprzęgło, 4-6 biegów, przeniesienie masy, koło tarcia
  (gaz/hamowanie kosztuje boczną przyczepność), poślizg kół napędowych, hamulec ręczny,
  przegrzewanie silnika, zgaszenie silnika (tryb pełny manual), ogranicznik obrotów, nawierzchnie
  (asfalt, żwir, kałuże, trawa) i deszcz. 3 tryby skrzyni: Automat / Manual z auto-sprzęgłem / Manual ze sprzęgłem.
  Pomoc w kontrze: brak / lekka / mocna.
- **Drift**: punkty za kąt, prędkość i czas; mnożnik do x10; combo z okresem łaski; bonusy
  *Przejście, Duży kąt, Długi drift, Maraton, Idealna linia, Tuż obok, Stożki*; strefy driftu (x2).
  Uderzenie przerywa combo. Punkty zamieniają się w Credits po zbankowaniu.
- **4 samochody**: SEAT Toledo II (start, FWD), Peugeot 206 (FWD), Fiat 126p (RWD, silnik z tyłu),
  BMW E36 325i (RWD). Każdy ma własny model 3D, silnik (inny dźwięk), masę i prowadzenie.
- **Uszkodzenia**: nadwozie, silnik, skrzynia, zawieszenie, hamulce. Karoseria wgniata się
  w miejscu uderzenia. Silnik słabnie, zawieszenie ściąga, hamulce tracą moc. Naprawa w garażu.
- **Tuning mechaniczny** (8 kategorii, 3 poziomy) i **wizualny** (lakier x14, 4 style felg x 6 kolorów,
  spoilery, obniżenie, pasy, neon, lip, ciemne szyby) z podglądem na żywo w garażu.
- **Mapa przemysłowa** 340x260 m: hale, labirynt kontenerów, silosy, komin, szykana z barier,
  żwirowisko, kałuże, tory ze stożkami (przewracają się), okręgi driftu, latarnie.
- **Dzień / Zachód / Noc**, reflektory, deszcz, dym spod kół, ślady opon, iskry, para z maski,
  pop z wydechu, drżenie kamery, szerszy kąt widzenia przy prędkości, minimapa.
- **Dźwięk** (syntezowany na żywo): silnik zależny od obrotów i obciążenia, pisk opon, żwir, wiatr,
  deszcz, kolizje, zmiany biegów, zgrzyt, hamulec ręczny, klakson + 3 utwory muzyczne i muzyka menu.
- **14 osiągnięć**, statystyki, automatyczny zapis (checksum chroni przed uszkodzonym plikiem).

## Struktura kodu

`src/physics.c` model jazdy, `src/drift.c` punktacja i osiągnięcia, `src/world.c` mapa i kolizje,
`src/model.c` modele 3D, `src/render.c` renderer GU i HUD, `src/audio.c` syntezator,
`src/game.c` menu i pętla gry, `src/cars.c` dane samochodów i cennik.
Wszystkie parametry samochodów (masa, moc, przełożenia, przyczepność) są w `src/cars.c`.

## Testy (na komputerze, bez PSP)

`tests/` zawiera testy fizyki, driftu/zapisu, audio i „dymny” test całej gry
(losowe wciskanie przycisków pod AddressSanitizer). Wszystkie przechodzą.
