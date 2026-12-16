# Evergreen Open

Ein gemütliches, niedliches Arcade-Golfspiel: Drei-Klick-Schwung, sechs Plätze in warmen Landschaften, runde
Spielzeugfiguren mit eigenen Outfits, Tiere am Wegesrand, Wetter, Turniere und Training. C++20 mit raylib 5.5, für
Windows, Linux/Steam Deck und Android. Der Plan steht in `docs/PLAN.md`, der Aufbau des Codes in `docs/ARCHITECTURE.md`,
die Plattformen in `docs/PLATFORMS.md`, offene Punkte in `docs/OPEN_POINTS.md`.

## Spielen

| Modus | Was |
|---|---|
| Spielen | freie Runde: Platz, 3 Loch / vordere 9 / hintere 9 / 18, 1–4 Spieler reihum an einem Gerät (Hot Seat), Figur und Outfit je Spieler, Schwierigkeit, Tageszeit, Jahreszeit, Wetter, Übungsrunde |
| Turnier | Zählspiel gegen ein Feld von Computergolfern mit Zwischenstand; Lochspiel 1 gegen 1 gegen einen Rivalen; die **Evergreen Tour** (eine Saison über alle sechs Plätze mit Punkten und Siegerehrung) |
| Training | Driving Range, Putten, Annäherung, Longest Drive, Nearest to the Pin, Tagesaufgabe |
| Figuren | acht Figuren, links/rechts wechselt das Outfit, Bestätigen wählt die Figur; dazu bis zu vier **eigene Figuren** (*+ Eigene Figur gestalten*) |
| Album & Rekorde | Sammlung (Album-Belohnungen je Platz, Plätze, entdeckte Tiere), Erfolge, Rekorde und Statistik |

Die sechs Plätze: **Lindenhain** (Parklandschaft), **Silbersee** (Seen und Nadelwald), **Dünenkamm** (Links an der
Küste), **Goldbuche** (Herbstwald), **Almwiese** (Berge), **Kirschgarten** (Obstgarten im Frühling) – je 18 Löcher.

**Eigene Figur:** unter *Figuren → + Eigene Figur gestalten* entsteht eine Figur aus denselben Bausteinen wie die acht:
Gestalt, Größe, Rundlichkeit, Kopf, Arme & Beine, Bauch, Hautton; Augen, Brauen, Mund, Lächeln, Wangen (Sommersprossen,
Grübchen), Nase, Ohren, Brille, Lachfältchen; Frisur, Haarfarbe, Bart; Kopfbedeckung, Oberteil mit Muster, Hose/Rock,
Socken, Schuhe, Handschuh, Accessoire und ihre Farben, die Golftasche; Angewohnheit, Jubel und „Oh je“; Name (Buchstaben
auf dem Schirm für Gamepad und Touch, die Tastatur tippt auch). Die Werte sind 22 Punkte zum Verteilen (höchstens 10 je
Wert) – so stark wie ein guter Profi, nie stärker als die besten der acht. *Zufall* würfelt eine ganz neue Figur, die
Vorschau dreht sich und zeigt Angewohnheit, Jubel und „Oh je“ (Tab / X oder die Knöpfe). *Speichern & spielen* legt sie
ab (bis zu vier, in `settings.ini` als `custom0` … `custom3`) und wählt sie für Spieler 1; in der Spielauswahl, im Turnier,
im Lochspiel und auf der Tour steht sie allen Spielern offen. Links/Rechts auf einer eigenen Figur öffnet sie wieder im
Editor (dort auch *Figur löschen*).

**Album-Belohnungen:** Wer alle Tiere eines Platzes im Album hat, bekommt ein Stück zum Anziehen – für die eigenen
Figuren im Editor und für die acht als zusätzliches Outfit: Lindenhain die Eichhörnchenmütze, Silbersee den
entengelben Regenhut, Dünenkamm die möwenweiße Kappe, Goldbuche den Eichelpulli, Almwiese den Edelweiß-Anstecker,
Kirschgarten die Kirschblüten-Spange, Heidekamp die Schafwollmütze mit Heidezweig, Rebenhang den Weinblatt-Strohhut; alle Tiere zusammen die goldene Ballspur (an/aus im Album). Das Album zeigt je Platz
„Lindenhain: 7 von 9 Tieren“ und die Belohnung, die wartet. Mit *Alles freigeschaltet* (Standard) sind die Belohnungen
gleich tragbar und als „Album-Belohnung“ markiert; mit *Freischalten durch Spielen* warten sie auf die Tiere.

**Jahreszeiten und Abendrunde:** *Spielen → Jahreszeit* lässt jeden Platz im **Frühling** (frisches Grün, Blüten,
Rapsfelder), **Sommer**, **Herbst** (Laubfarben, fallende Blätter) oder **Winter** spielen (Schnee auf Rough und Bäumen,
geräumte, leicht bereifte Fairways und Grüns, Eis am Teichrand bei offenem Wasser, Schneefall; die Fairways rollen
etwas weiter); *Wie der Platz* zeigt ihn, wie er gebaut ist. Mit der Tageszeit *Abend* wird die Runde zur
**Abendrunde**: die Sonne sinkt von Loch zu Loch, auf den letzten Löchern Dämmerung mit ersten Sternen, erleuchteten
Fenstern, Laternen am Abschlag, dem Clubhaus und Glühwürmchen.
**Wasser ist zu sehen:** liegt Wasser in Reichweite des Landekreises, die Kamera sieht es aber nicht (hinter einer
Kuppe, hinter Bäumen, nur ein schmaler Streif), färbt sich der Landekreis blau und ein Wassertropfen mit „Wasser“ zeigt,
wo es liegt; beim Zielen leuchtet das Ufer in der Nähe der Spiellinie sanft auf.

Alles ist von Anfang an spielbar. Wer es lieber verdient: *Spielen → Freischalten durch Spielen* (oder unter
*Turnier*) sperrt die Plätze 3–6 und die Figuren 5–8, bis die Evergreen Tour sie freischaltet; die Tour meldet ihre
Freischaltungen in beiden Fällen.

**Hilfen und Schwierigkeit:** *leicht / mittel / schwer* stellt das Treffer-Fenster, das Tempo des Balkens, Wind und
Rough ein und setzt die Hilfen voreingestellt; jede Hilfe lässt sich unter *Optionen → Hilfen & Regeln* einzeln
schalten: Schlägerwahl, Schlagart, Flugbahn-Vorschau (voll / Landekreis / aus), Wind in der Vorschau, Putt-Linie,
Gefälle auf dem Grün (Farben und Pfeile), Kraft-Marke, Zielpunkt beim Putten, Fahnen-Leuchtturm, Fahnen-Pfeil am Rand, Hilfslinie zur Fahne, Zielabweichung,
automatisch zielen, Zwei-Klick-Schwung, Zurücknahmen (Mulligans), geschenkte Putts,
Aufnehmen bei dreifachem Par. Eine ältere Einstellungsdatei ohne die neueren Hilfen übernimmt diese aus ihrer
Schwierigkeit.

**Der Schwungbalken sagt dir die Weite:** unter dem Balken stehen Meter (bei Viertel, Dreiviertel und voller Kraft; beim
Putten die Rolllänge), eine Fahne auf dem Balken zeigt die Kraft, die bis zur Fahne reicht (Kraft-Marke; reicht der
Schläger nicht, sitzt sie am rechten Ende mit „Volle Kraft · noch X m bis zur Fahne“). Der Wind, wie er beim
Aufsetzen des Schlags weht, ist immer eingerechnet (Böen danach verschieben die Marke nicht); „Wind in der Vorschau“
biegt nur noch die gezeigte Flugbahn. Beim Steigen zeigt eine große
Zahl, wie weit der Ball so ginge (grün im Ziel, orange „zu weit“, blaugrau „zu kurz“), der Landekreis in der Szene
wandert mit; nach dem Kraft-Klick bleibt sie mit dem Unterschied zur Fahne stehen. Nach dem Schlag steht unter den
Weiten, wo der Ball zur Fahne liegt („12 m zu kurz, 4 m rechts“).
**Die Fahne ist immer zu finden:** Fahnen-Leuchtturm (Lichtstrahl mit Fahne und Entfernung, auch hinter Bäumen),
Fahnen-Pfeil am Bildrand, wenn die Fahne nicht im Bild ist, gestrichelte Hilfslinie vom Ball zur Fahne,
Zielabweichung („Ziel: 9 m rechts der Fahne“) und die Taste **F** (rechter Stick drücken, Fahnen-Knopf), die das Ziel auf
die Fahne – mit den Zielhilfen auf die geplante Linie – zurückdreht. Auf *schwer* bleiben Leuchtturm und Pfeil an,
Hilfslinie, Zielabweichung, Kraft-Marke und Zielpunkt aus.
**Zielpunkt beim Putten** (leicht und mittel): das Spiel liest den Putt auf dem echten Grün bei der Kraft-Marke und
zeigt mit einem türkisen Ring und Fähnchen, wohin du zielen musst, damit das Gefälle den Ball ins Loch bringt, dazu eine
dünne Linie vom Ball dorthin; die Zielabweichung misst dann gegen den Zielpunkt („Ziel: auf den Zielpunkt“), und **F**
zielt genau darauf.

## Steuerung

| Was | Tastatur/Maus | Gamepad | Touch |
|---|---|---|---|
| Zielen | Pfeil links/rechts | linker Stick | über die Szene wischen |
| Schläger | Pfeil hoch/runter, Mausrad | Steuerkreuz hoch/runter | **+** / **−** |
| Schwung (Start, Kraft, Treffpunkt) | Leertaste, Enter, linke Maustaste | A | großer Knopf *Schlag*, dann tippen |
| Schlagart | Tab | X | *Typ* |
| Treffpunkt am Ball (Spin) | W A S D | rechter Stick | den Punkt auf dem Ball ziehen |
| Power-Schlag | Q | RB | *Power* |
| Blick zum Landepunkt; nach dem Schlag: Wiederholung | C | Y | *Blick* |
| Auf die Fahne zielen (oder die geplante Linie) | F | rechten Stick drücken | Fahnen-Knopf oben |
| Schlag zurücknehmen | M | linken Stick drücken | Pause-Menü |
| Überspringen / schneller | X (halten) | LB | Finger halten |
| Fotomodus | F12 | Select/View | – |
| Pause / zurück | Esc, P | Start / B | Pause-Knopf, Zurück-Taste |
| Vollbild | F11, Alt+Enter | – | – |

Menüs gehen mit Tastatur, Gamepad, Maus und Fingertipp. Im Fotomodus: Pfeile/rechter Stick drehen, W A S D/linker
Stick fahren, R/F hoch/runter, Mausrad oder −/= zoomt, T/Y schaltet die Tiefenschärfe, Leertaste/A speichert das Foto, Esc/F12 beendet.

## Bauen

Windows (Visual Studio 2026):

    cmake --preset msvc
    cmake --build --preset msvc --parallel 6
    ctest --preset msvc                      # Prüfungen: physics holes settings critters rules touch career balance
    bin\msvc\Evergreen.exe

oder alles auf einmal: `.\build.ps1 -Test -Run`.

Linux / Steam Deck (in WSL, Build-Ordner auf der WSL-Platte, siehe `docs/PLATFORMS.md`):

    wsl -d Ubuntu-22.04 -- bash -c "mkdir -p ~/build/evergreen && cd ~/build/evergreen && \
        cmake -S /mnt/g/Tools/Games/Golf -B . -DCMAKE_BUILD_TYPE=Release && make -j4"

Android (NDK 27, Build-Tools in `C:\Android-Buildtools`, kein Gradle):

    .\tools\build_android.ps1                # bin\android\EvergreenOpen.apk (arm64-v8a + x86_64)

Die Version (`<version>`, jetzt 0.2.0) steht an einer Stelle: `project( Evergreen VERSION ... )` in `CMakeLists.txt`; daraus kommt
`EVERGREEN_VERSION` im Code (klein auf dem Titelbild). Der Android-Manifest-Eintrag `versionName` ist davon getrennt und von Hand zu pflegen.

Pakete: `dist/EvergreenOpen-<version>-linux-x86_64.tar.gz` (Programm, `assets/`, README) und
`dist/EvergreenOpen-<version>-windows-x64.zip`; `dist/` ist nicht im Git.

## Wichtige Kommandozeilen-Optionen

| Option | Bedeutung |
|---|---|
| `--lang de\|en`, `--size WxH`, `--windowed`, `--fullscreen`, `--graphics 0..2`, `--mute` | nur für diesen Start |
| `--demo` | der Computer spielt Runden in Folge (mit `--players N` mehrere) |
| `--play`, `--course N`, `--hole N`, `--holes 3\|9\|9b\|18`, `--no-intro`, `--weather N`, `--season N` (0 Frühling … 3 Winter) | direkt in eine Runde |
| `--settings-dir PFAD` | anderer Einstellungsordner (auch `EVERGREEN_SETTINGS_DIR`) |
| `--sim --check [--suite NAME]` | die Prüfungen ohne Fenster |
| `--shader-check [--glsl es\|desktop]` | alle Shader übersetzen und binden |
| `--touch` | die Touch-Steuerung am PC (Maus = Finger) |
| `--aim-offset GRAD` | das Ziel jedes Schlags um GRAD von der Fahne weggedreht (Screenshots der Fahnenhilfen) |
| `--meter P [--meter-set]` | der Balken bei Kraft P (0..1) angehalten; mit `--meter-set` ist die Kraft gesetzt |
| `--page NAME` | eine Menüseite mit Beispieldaten (für Screenshots, `tools/shots_pages.ps1`); `editor`, `editorname`, `lineup` (drei Zufallsfiguren nebeneinander; `EVERGREEN_EDITOR_SEED`, `EVERGREEN_EDITOR_ROW`, `EVERGREEN_EDITOR_ACT`) |
| `--character N\|customK` | Spieler 1 spielt Figur N oder die eigene Figur K (0..3; ein freier Platz bekommt für diesen Start eine Zufallsfigur) |
| `--soak --demo-speed 8` | Testlauf: eine Runde/ein Ereignis bis zum Ende, Wachhund, Exit-Code (mit `EVERGREEN_EVENT=tournament9\|match9\|range\|…`) |

Testläufe mit `--screenshot`, `--quit-after` oder `--soak` öffnen ein verstecktes Fenster ohne Fokus und speichern keine
Einstellungen. Alle Optionen: `docs/ARCHITECTURE.md`.

## Wo liegt was

- Einstellungen, Rekorde, Album: Windows `%APPDATA%\Evergreen\settings.ini`, Linux/Deck
  `~/.config/evergreen/settings.ini`, Android im internen Speicher der App.
- Fotos (Fotomodus): Unterordner `photos` im selben Ordner.

## Grafik und Ton neu erzeugen

- Icon (Windows, Fenster, Android): `python tools/make_icon.py`
- Gemalte Detailtexturen: `python tools/make_textures.py` (lokaler Bildgenerator in WSL, siehe `docs/ARCHITECTURE.md`)
- Steam-Bilder: im Arbeitsbaum der Grafik (`G:\Tools\Games\Golf-art\work\art`), Vorschauen in `docs/steam/`
- Musik und Stimmen: `tools/make_music.py` und `tools/make_voices.py` (lokale Modelle; kommen mit dem Audio-Zweig),
  die Klänge sind im Code synthetisiert (`--audio-test all --out work\audio`, `tools/audio_check.py`)

## Herkunft und Lizenzen

- **raylib 5.5** (zlib-Lizenz), mitgeliefert in `third_party/raylib` mit wenigen markierten Änderungen.
- **Quaternius** Figuren und Bewegungsdaten (CC0), `assets/models/quaternius`.
- **Barlow** Schrift (SIL Open Font License, `assets/fonts/Barlow-OFL.txt`).
- Detailtexturen, Steam-Bilder, Musik und Stimmen: mit lokalen Modellen auf diesem Rechner erzeugt; Klänge,
  Plätze, Figuren, Tiere und Landschaften sind im Code gebaut.
