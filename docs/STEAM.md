# Evergreen Open auf Steam

Was im Spiel vorbereitet ist und was für die Veröffentlichung noch von außen kommen muss. Aufgebaut wie bei Cold Gold
(`G:\Tools\Games\SkiJump\docs\STEAM.md`).

## Im Code vorbereitet

- `src/Steam.h/.cpp`: Start (`SteamAPI_Init`), Callbacks einmal pro Bild, Erfolge, Statistiken, Bestenlisten, Rich Presence.
  Ohne Steamworks-SDK tun die Funktionen nichts (die normale Version ist unverändert). Mit SDK, aber ohne laufendes
  Steam (oder ohne App-ID) schlägt `SteamAPI_Init` fehl, und das Spiel läuft genauso weiter; Erfolge und Rekorde bleiben dann
  in der Einstellungsdatei.
- Bauen mit Steam (Windows und Linux, nicht Android):
  `cmake --preset msvc -DEVERGREEN_STEAM=ON -DSTEAMWORKS_SDK=C:/pfad/zum/steamworks_sdk/sdk`
  (Linux: `cmake --preset linux` mit denselben `-D`-Werten). Der Pfad muss den `sdk`-Ordner treffen
  (`public/steam/steam_api.h` darin); sonst bricht CMake mit einer Fehlermeldung ab. Gelinkt wird `steam_api64.lib` bzw.
  `libsteam_api.so`; `steam_api64.dll` bzw. `libsteam_api.so` wird nach dem Bauen neben das Programm kopiert.
- Steam startet nur bei echten Läufen: nicht bei `--demo`, `--soak`, `--screenshot`, `--page`, `--sim` und Läufen mit
  `--quit-after`. Hochgeladen wird nur, wo das Spiel auch Rekorde und Erfolge schreibt (kein Demo, kein Training, keine
  Rechnerspieler).
- Erfolge, die schon vor Steam (oder offline) erreicht wurden, und die Statistiken werden beim Start nachgereicht
  (`steamCatchUp`).
- **Nicht geprüft:** der Steam-Zweig (`#ifdef EVERGREEN_STEAM`) wurde ohne SDK nur gegen eine selbstgeschriebene
  Attrappe von `steam/steam_api.h` übersetzt (Tippfehler und Typen), nie gelinkt oder gegen echtes Steam gestartet.

Eingehängt ist das an wenigen Stellen: `Achievements.cpp` (`achievementUnlock` -> `steamUnlock`), `Records.cpp`
(`recordHole`: längster Abschlag und Statistiken; `recordRound`: Bestenliste der Runde und Statistiken), `Events.cpp`
(Tagesrunde -> `steamDaily`), `Game.cpp` (Start, Ende, `steamUpdate` und Rich Presence im Bild). Turnier- und
Karrierepartien laufen über dieselben Runden und gehen deshalb ebenso in die Bestenlisten ein.

## Erfolge (API-Namen für Steamworks)

Die API-Namen sind genau die Ids aus `src/Achievements.cpp` (klein geschrieben, Groß-/Kleinschreibung zählt). Name und
Beschreibung stehen für die Partnerseite in beiden Sprachen da; alle 32 sind sichtbar (nicht „versteckt").

| API-Name | Deutsch (Name) | English (name) | Beschreibung (DE) | Description (EN) |
|---|---|---|---|---|
| `first_round` | Erste Runde | First Round | Eine Runde zu Ende spielen. | Finish a round. |
| `first_birdie` | Erster Birdie | First Birdie | Ein Loch einen Schlag unter Par spielen. | Play a hole one under par. |
| `first_eagle` | Adlerauge | Eagle Eye | Ein Loch zwei Schläge unter Par spielen. | Play a hole two under par. |
| `hole_in_one` | Ass! | Hole in One! | Mit dem Abschlag einlochen. | Hole out from the tee. |
| `chip_in` | Eingechippt | Chip-in | Vom Vorgrün oder Rough direkt einlochen. | Hole out from off the green. |
| `dry_round` | Trockene Füße | Dry Feet | Eine Runde ohne einen Wasserball beenden. | Finish a round without a splash. |
| `under_par` | Unter Par | Under Par | Eine Runde unter Par beenden. | Finish a round under par. |
| `full_round` | Die ganze Runde | The Full Round | Alle 18 Löcher eines Platzes spielen. | Play all 18 holes of a course. |
| `long_drive` | Weitschuss | Long Drive | Einen Abschlag über 250 m schlagen. | Hit a tee shot over 250 m. |
| `long_putt` | Langer Atem | Long Putt | Einen Putt aus über 10 m einlochen. | Hole a putt from over 10 m. |
| `fairway_fan` | Fairway-Fan | Fairway Fan | 25 Fairways treffen. | Hit 25 fairways. |
| `green_gardener` | Grün-Gärtner | Green Gardener | 25 Grüns mit Par minus 2 Schlägen erreichen. | Reach 25 greens in regulation. |
| `all_animals` | Alle Tiere gefunden | All Animals Found | Jedes Tier im Album entdecken. | Find every animal in the album. |
| `explorer` | Entdecker | Explorer | 10 Einträge im Album finden. | Find 10 album entries. |
| `course_tour` | Platzkenner | Course Connoisseur | Auf jedem Platz eine Runde spielen. | Play a round on every course. |
| `together` | Gemeinsam unterwegs | Playing Together | Eine Runde mit mehreren Spielern beenden. | Finish a round with several players. |
| `foursome` | Ein Vierer | A Foursome | Zu viert eine Runde spielen. | Play a round with four players. |
| `second_chance` | Zweite Chance | Second Chance | Einen Schlag zurücknehmen. | Take a shot back. |
| `gimme` | Geschenkt! | Gimme! | Einen Putt geschenkt bekommen. | Be given a short putt. |
| `pick_up` | Auch das gehört dazu | It Happens | Ein Loch aufnehmen – ganz ohne Schande. | Pick up a hole – no shame in it. |
| `perfect_touch` | Fingerspitzengefühl | Fine Touch | 25 perfekte Schläge. | Hit 25 perfect shots. |
| `tough_nut` | Harte Nuss | Tough Nut | Eine Runde auf „schwer“ beenden. | Finish a round on hard. |
| `good_listener` | Gut zugehört | Good Listener | Die kurze Anleitung durchlesen. | Read the short how-to. |
| `evening_round` | Abendrunde | Evening Round | Eine Runde in der Abendsonne beenden. | Finish a round in the evening sun. |
| `record_hunter` | Rekordjäger | Record Hunter | 5 persönliche Bestleistungen aufstellen. | Set 5 personal bests. |
| `tour_event` | Auf Tour | On Tour | Ein Turnier der Evergreen Tour beenden. | Finish an event of the Evergreen Tour. |
| `tour_win` | Pokal im Schrank | Trophy Cabinet | Ein Turnier gewinnen. | Win a tournament. |
| `match_win` | Kopf an Kopf | Head to Head | Ein Lochspiel gewinnen. | Win a match. |
| `tour_champion` | Evergreen-Champion | Evergreen Champion | Eine Saison der Evergreen Tour als Erster beenden. | Finish a season of the Evergreen Tour on top. |
| `practice` | Übung macht Spaß | Practice Is Fun | Eine Trainingseinheit beenden. | Finish a practice session. |
| `putting_streak` | Heißer Putter | Hot Putter | Auf dem Putting-Grün fünf Putts nacheinander lochen. | Hole five putts in a row on the putting green. |
| `daily_done` | Tagwerk | Day's Work | Eine Tagesrunde spielen. | Play a daily round. |

## Statistiken

Im Partnerbereich unter „Statistiken" anlegen (Typ INT, „Aggregation: Set", d. h. das Spiel schreibt den Wert selbst;
nicht „Sum"/„Max"). Die Namen müssen genau stimmen, sonst ignoriert Steam das Schreiben. Die Erfolge brauchen keine
Statistik; ein Fortschrittsbalken ist nicht vorgesehen.

| Statistik | Typ | Bedeutung |
|---|---|---|
| `rounds_played` | INT | gespielte Runden |
| `holes_in_one` | INT | Löcher mit einem Schlag (alle Plätze) |
| `longest_drive` | INT | weitester Abschlag in Metern (alle Plätze) |
| `animals_found` | INT | im Album entdeckte Tiere |
| `best18_almwiese` | INT | beste 18-Loch-Runde auf Almwiese (Schläge; fehlt, bis eine gespielt ist) |
| `best18_duenenkamm` | INT | beste 18-Loch-Runde auf Dünenkamm (Schläge; fehlt, bis eine gespielt ist) |
| `best18_goldbuche` | INT | beste 18-Loch-Runde auf Goldbuche (Schläge; fehlt, bis eine gespielt ist) |
| `best18_kirschgarten` | INT | beste 18-Loch-Runde auf Kirschgarten (Schläge; fehlt, bis eine gespielt ist) |
| `best18_heidekamp` | INT | beste 18-Loch-Runde auf Heidekamp (Schläge; fehlt, bis eine gespielt ist) |
| `best18_rebenhang` | INT | beste 18-Loch-Runde auf Rebenhang (Schläge; fehlt, bis eine gespielt ist) |
| `best18_lindenhain` | INT | beste 18-Loch-Runde auf Lindenhain (Schläge; fehlt, bis eine gespielt ist) |
| `best18_silbersee` | INT | beste 18-Loch-Runde auf Silbersee (Schläge; fehlt, bis eine gespielt ist) |

## Bestenlisten

Das Spiel legt jede Liste beim ersten Eintrag selbst an (`FindOrCreateLeaderboard`) und behält nur das beste Ergebnis
eines Spielers (`KeepBest`). Sie können sie auch vorher im Partnerbereich (Statistiken & Erfolge -> Bestenlisten) mit den
Werten dieser Tabelle von Hand anlegen. Nur Runden mit einem Spieler und genau 18 Löchern zählen für `round18_*`.

| Name | Sortierung | Anzeige | Inhalt |
|---|---|---|---|
| `round18_almwiese` | aufsteigend (niedrigster Wert ist am besten) | Zahl | beste 18-Loch-Runde auf Almwiese, Schläge |
| `round18_duenenkamm` | aufsteigend (niedrigster Wert ist am besten) | Zahl | beste 18-Loch-Runde auf Dünenkamm, Schläge |
| `round18_goldbuche` | aufsteigend (niedrigster Wert ist am besten) | Zahl | beste 18-Loch-Runde auf Goldbuche, Schläge |
| `round18_kirschgarten` | aufsteigend (niedrigster Wert ist am besten) | Zahl | beste 18-Loch-Runde auf Kirschgarten, Schläge |
| `round18_heidekamp` | aufsteigend (niedrigster Wert ist am besten) | Zahl | beste 18-Loch-Runde auf Heidekamp, Schläge |
| `round18_rebenhang` | aufsteigend (niedrigster Wert ist am besten) | Zahl | beste 18-Loch-Runde auf Rebenhang, Schläge |
| `round18_lindenhain` | aufsteigend (niedrigster Wert ist am besten) | Zahl | beste 18-Loch-Runde auf Lindenhain, Schläge |
| `round18_silbersee` | aufsteigend (niedrigster Wert ist am besten) | Zahl | beste 18-Loch-Runde auf Silbersee, Schläge |
| `longest_drive` | absteigend | Zahl | weitester Abschlag in Metern |
| `daily_YYYYMMDD` (z. B. `daily_20261215`) | aufsteigend | Zahl | Tagesrunde dieses Tages, Schläge (gesendet, wenn es der Tagesbestwert ist) |

Die Tagesliste ergibt eine Liste pro Tag; alte Tage bleiben stehen. Das Datum ist der lokale Tag des Spielers, wie die
Tagesrunde selbst.

## Rich Presence

Das Spiel setzt die Schlüssel `steam_display`, `course` und `hole`. Im Partnerbereich unter „Rich Presence"
(Localization) folgende Zeichenketten eintragen (Datei `richpresence_german.vdf`/`english`; Steam wählt je nach Sprache
des Betrachters):

    "lang" { "english" {
        "Status_Menu" "In the menu"
        "Status_Hole" "Playing hole %hole% on %course%"
        "Course_almwiese" "Almwiese"
        "Course_duenenkamm" "Dünenkamm"
        "Course_goldbuche" "Goldbuche"
        "Course_heidekamp" "Heidekamp"
        "Course_kirschgarten" "Kirschgarten"
        "Course_lindenhain" "Lindenhain"
        "Course_rebenhang" "Rebenhang"
        "Course_silbersee" "Silbersee"
    } }

    deutsch: "Status_Menu" "Im Menü", "Status_Hole" "Spielt Loch %hole% auf %course%", Plätze wie oben.

Ohne diese Einträge zeigt Steam nur nichts an; dem Spiel schadet das nicht.

## Steam Input

Auf dem Steam Deck läuft das Spiel über Steam Input. Das Spiel selbst nutzt raylibs Gamepad-Abfrage, die Steam als
virtuellen Xbox-Controller sieht; das funktioniert, ohne dass die Steam-Input-API eingebunden ist. Empfehlung für die
Partnerseite: Controller-Konfiguration „Gamepad" (Vorlage „Gamepad mit Joystick-Maus" nicht nötig), Eingabe „Vollständige
Controller-Unterstützung" ankreuzen. Eine eigene Aktionsliste (Steam-Input-API mit Glyphen) ist **nicht** gebaut.

## Was Sie auf partner.steamgames.com tun müssen

1. Partnerkonto, Steam Direct-Gebühr und die App anlegen; die **App-ID** notieren.
2. Das Steamworks-SDK herunterladen (Partnerbereich -> Dokumentation) und beim Bauen mit `-DSTEAMWORKS_SDK=` angeben.
3. Zum lokalen Testen eine Textdatei `steam_appid.txt` mit der App-ID neben `Evergreen.exe` legen (nicht in den
   Steam-Build aufnehmen!), Steam-Client starten und angemeldet sein, das Spiel starten. Prüfen: ein Erfolg erscheint im
   Steam-Overlay, die Statistiken und Listen im Partnerbereich bzw. im Profil. Ohne Steam-Client läuft das Spiel normal
   weiter. Optional kann später `SteamAPI_RestartAppIfNecessary( AppId )` vor `steamInit()` das Starten außerhalb von Steam
   auf Steam umleiten; das ist bewusst nicht eingebaut, weil die App-ID fehlt.
4. Die 32 Erfolge anlegen (Tabelle oben; Symbole 256 x 256, erreicht/nicht erreicht, noch zu zeichnen), die Statistiken
   und (wenn nicht automatisch) die 8 Bestenlisten, dazu die Rich-Presence-Texte.
5. Steam Cloud (Auto-Cloud): Windows `%APPDATA%/Evergreen/`, Linux `~/.config/evergreen/`
   mit der Einstellungsdatei (Einstellungen, Rekorde, Erfolge).
6. Depots: eines für Windows (`Evergreen.exe`, `steam_api64.dll`, Ordner `assets` falls neben dem Programm erwartet), eines für
   Linux (`Evergreen`, `libsteam_api.so`, Assets); Startoptionen je Betriebssystem; Linux als „Steam Deck: spielbar" einreichen.
7. Shop-Bilder aus `G:/Tools/Games/_SteamArt/EvergreenOpen/` (vorhanden): `capsule_600x900.png` (Hochformat-Kapsel
   600 x 900), `wide_920x430.png` (Kapsel Breit 920 x 430), `hero_1920x620.png` (Hero), `logo.png` (Logo 1243 x 720),
   `icon.png`/`icon_256.png` (Symbol). Es fehlen: die kleine Kapsel 462 x 174 und 231 x 87, das Header-Bild 460 x 215,
   Screenshots (mindestens 5, 1920 x 1080) und der Trailer.
8. Shop-Seite, Altersfreigabe-Fragebogen, Preis und Release-Termin liegen ebenfalls bei Ihnen.

## Was noch fehlt

- App-ID und SDK (nicht auf diesem Rechner), daher nie mit echtem Steam gelaufen.
- Symbole der Erfolge, Rich-Presence-Texte und die Listen auf der Partnerseite.
- Steam-Input-Aktionsliste und Glyphen, Steam-Overlay-Prüfung, Cloud-Konflikte (zwei Geräte mit verschiedenen Ständen).
- Android bleibt ohne Steam.
