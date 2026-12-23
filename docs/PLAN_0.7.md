# Evergreen Open 0.7 – Plan

Stand: Version 0.6.0 (2026-12-23). Auf Wunsch des Nutzers (2026-12-24, „Bitte setze all dies um“): Teamspiel, Feste im
Jahreslauf, einrichtbare Terrasse, Wochenpokal, Geist verschicken, Angeln, Freundschaft mit den Begleitern, schönste
Schläge, ausdrucksvollere Gesichter, Schneemänner und Geschenke als Hindernis, Fotomodus am Telefon mit Gehen und Zoomen.

**Schon gemessen (Steam Deck, 1280x800, hoch, 0.6.0, 2026-12-24):** Tag 7,5 ms, Nacht 7,0 ms, Almwiese im Winter mit
Weihnachten bei Tag und Nacht 5,7 ms Median (95 %: 9,0 / 8,4 / 7,4 / 7,5 ms). 60 Bilder je Sekunde brauchen 16,7 ms: kein
Nachbessern nötig, aber 0.7 darf das nicht verspielen.

Leitlinien wie immer: gemütlich und niedlich, klassische Plätze, kein Button-Mashing (Rhythmus und Timing), der Spieler
locht selbst ein, alles offline, keine Käufe, nichts geht je verloren oder verfällt, nichts drängt.

## A. Teamspiel (Zweig `team`)
- *Spielen* bekommt die Zeile **Spielart**: *Jeder für sich* (wie bisher), **Abwechselnd** (ein Ball je Team, die Partner
  schlagen im Wechsel, auch am Abschlag loch-weise im Wechsel) und **Bester Ball** (alle im Team schlagen, der beste Ball
  zählt, alle spielen von dort weiter).
- 2 Spieler: ein Team. 4 Spieler: ein Team zu viert oder zwei Teams zu zweit gegeneinander. 3 Spieler: ein Team.
  **Wer allein spielt**, bekommt einen Computergolfer als Partner (Figur wählbar; am Deck der häufigste Fall).
- *Bester Ball*: nach allen Schlägen eine kurze Auswahl – der Vorschlag ist markiert, links/rechts wechselt, Bestätigen
  nimmt ihn; die anderen Bälle liegen sichtbar da. Auch auf dem Grün und bis ins Loch.
- Anzeige: wer dran ist, welches Team, welcher Ball gilt; Scorekarte je Team. Getrennte Team-Rekorde; persönliche
  Statistik, Medaillen, Geist und Tagesrunde bleiben unberührt.
- Niedlich: Abklatschen nach dem Einlochen, der Partner schaut zu und freut sich oder tröstet, beide Begleiter sind dabei.
- Stickerseite `page:team` „Gemeinsam“ (6), Belohnung: ein Wimpel am Pokalregal. Suite `team`.

## B. Feste im Jahreslauf und feste Weihnachtsdeko (Zweig `feste`)
- Aus der Weihnachtszeit wird ein kleines Festmodul: **Silvester** (30. Dezember bis 1. Januar, zusätzlich zu Weihnachten:
  Feuerwerk nach dem letzten Loch der Runde und abends über der Terrasse, Glücksschwein und Kleeblatt; weich und ohne
  Knallen, keine schnellen Blitze, kein Tier erschrickt), **Ostern** (eine Woche vor bis Ostermontag, Datum gerechnet:
  bemalte Eier versteckt auf jedem Loch, gefunden beim Vorbeikommen mit Ball oder zu Fuß, Körbchen zählt, ein Hase),
  **Laternenfest** (1. bis 15. November: Papierlaternen, die Begleiter tragen eine kleine Laterne) und **Geburtstag** (Tag
  und Monat in den Optionen, anfangs leer: Kuchen, Ballons und Partyhüte auf der Terrasse, ein kleiner Tusch).
- Optionen: *Feste* Automatisch / Aus und eine Zeile, mit der man ein Fest jederzeit selbst einschaltet. Der alte
  Schlüssel `xmas` gilt weiter. Testschalter `--feast NAME`; versteckte Läufe sehen nie auf das Datum.
- **Hindernisse:** Schneemänner, Geschenke, Wimpelpfosten und neue Festdinge am Boden halten den Ball auf (einfache
  Körper, weiches Abprallen, der Schneemann wackelt). Vorschau und Computergolfer kennen sie; kein Ball bleibt stecken.
  Ohne Fest ist jede Ballbahn bitgenau wie in 0.6.
- Stickerseite `page:feasts` „Feste“ (8). Suite `feasts`.

## C. Terrasse einrichten, Freundschaft mit den Begleitern (Zweig `terrasse`)
- **Terrasse:** Seite *Terrasse einrichten* im Hauptmenü bei Clubhaus/Pinnwand. Rund zwölf Plätze (Ecke, Geländer,
  Tisch, Wand, Dachkante, Rasen, neben der Tür …), je Platz eine passende Auswahl, drehbar, sofort in der Szene zu sehen.
  Mindestens 28 Stücke: Möbel, Pflanzen, Lampen, Körbchen oder Häuschen für jeden der sechs Begleiter, Spaßiges
  (Gartenzwerg mit Golfschläger, Windspiel, Radio, Vogeltränke). Jahreszeit, Nacht (Lampen leuchten) und Feste passen dazu.
- Verdient wird mit **Eicheln**: jedes gespielte Loch, jedes Par, jeder Sticker bringt welche; bereits Gespieltes zählt
  zum Start mit. Etwa zehn Stücke sind von Anfang an da, eine 9-Loch-Runde reicht für ein weiteres. Auf der Seite gibt
  es den Schalter *Alle Stücke sofort* (Haltung des Nutzers: wer will, hat alles gleich).
- **Freundschaft:** fünf Herzen je Begleiter, wachsen durch gemeinsame Löcher und Streicheln (höchstens einmal je Loch),
  sinken nie. Mit jedem Herz ein kleines Kunststück (Rolle, Pfote geben, Blume bringen, Tänzchen nach einem Birdie …),
  je Tier passend. Eine Seite *Begleiter* zeigt Herzen und Kunststücke. Auf der Terrasse liegt der Begleiter in seinem
  Körbchen. Nie ein Spielvorteil, nie auf der Spiellinie, nie im Schwung.
- Suiten `terrace` und `friends`.

## D. Wochenpokal, Geist verschicken, schönste Schläge, Telefon (Zweig `pokal`)
- **Wochenpokal:** die sieben Tageslöcher von Montag bis Sonntag ergeben zusammen eine Wertung (Summe zu Par, die besten
  Versuche). Verpasste Tage der laufenden Woche lassen sich nachholen. Bronze, Silber, Gold als kleiner Pokal am Regal;
  die Seite *Tagesrunde* zeigt die Woche als sieben Felder und die letzten Wochen.
- **Geist verschicken:** den eigenen besten Geist (Platz oder Tagesloch) als eine Datei `.evghost` nach
  `Dokumente/EvergreenOpen/Geister` schreiben, Dateien von Freunden dort einlesen und gegen sie spielen (Name am Ball).
  Fremde Dateien gelten als unsicher: Größe, Prüfsumme, jeder Wert geprüft, nie ein Pfad oder Text ungeprüft übernommen.
- **Schönste Schläge:** nach der Runde auf Wunsch die besten drei als Wiederholung (Hole-in-one, Chip-in, langer Putt,
  Annäherung an die Fahne, weitester Drive), jederzeit überspringbar, abschaltbar, mit Fototaste.
- **Telefon:** im Fotomodus gehen (Steuerkreis) und zoomen (Knöpfe, zwei Finger); Knopf für „Putt schenken“ im Lochspiel;
  das Übungsfeld und die Geist-Zeile frei vom „+“ auch auf 16:10.
- Suiten `cup`, `share`, `highlights`.

## E. Angeln beim Spaziergang, Gesichter (Zweig `angeln`)
- **Angeln:** beim *Spaziergang* am Ufer mit einer Taste hinsetzen. Auswerfen mit einem ruhigen Balken, warten, der
  Schwimmer zuckt erst und taucht dann ganz unter: dann drücken. Einholen durch Halten und Loslassen in einem Bereich
  (kein Hämmern). Misserfolg kostet nichts. Zwölf Fische und Fundstücke nach Platz, Jahres- und Tageszeit (auch Meer am
  Dünenkamm; dazu alter Schuh, verlorener Golfball, Flaschenpost), Größe in Zentimetern mit Rekord. **Jeder Fisch wird
  wieder freigelassen.** Der Begleiter sitzt daneben und reagiert. Stickerseite `page:fish` „Am Wasser“ (12).
- **Gesichter:** die acht Figuren unterscheiden sich schon aus Spielabstand (Zwischenbilder, Ergebnis, Terrasse, Hot
  Seat) und zeigen Gefühle: Konzentration, Freude, Staunen, Enttäuschung, Schmunzeln; Blinzeln und Blick zum Ball. Die
  Figuren bleiben dieselben. Vorher/nachher als Bildtafel. Eigene Figuren profitieren mit.
- Suite `fishing`.

## Feste Nummern (stehen im Spielstand, deshalb hier vergeben)

| Liste | team | feste | terrasse | pokal | angeln |
|---|---|---|---|---|---|
| `AlbumRewardE` (letzte: `REWARD_SNOW_GLOBE` 13) | 14 `REWARD_TEAM_PENNANT` | 15 `REWARD_FEAST_BASKET` | – | – | 16 `REWARD_ANGLER_HAT` |
| `BallLookE` (letzte: `BAUBLE` 11) | – | 12 `EASTER_EGG`, 13 `LAMPION` | – | – | 14 `KOI` |
| `BallTrailE` (letzte: `SNOWFLAKES` 8) | – | 9 `SPARKS` | – | – | – |

Jeder Zweig schreibt seine Werte **ausdrücklich** (`EASTER_EGG = 12`), damit nach dem Zusammenführen nichts verrutscht;
Lücken in einem Zweig müssen die Tabellen aushalten (`COUNT` steigt mit). Neue Einstellungsschlüssel tragen den Vorsatz
des Zweigs: `team_`, `feast_`, `terrace_`/`friend:`, `cup_`/`share_`/`best_`, `fish_`.

## Arbeitsregeln für die Zweige

- Eigene Arbeitskopie `G:/Tools/Games/Golf-<zweig>`, nur dort schreiben. Kleine Commits, nicht pushen, kein Deck.
  Commit-Ende: `Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`.
- **Eigene Dateien** für Neues; in gemeinsamen Dateien (`Game.*`, `Menu.*`, `Config.*`, `GameHud.*`, `Stickers.cpp`) nur kurze
  Haken, damit das Zusammenführen leicht bleibt. Neue Dateien und Schlüssel in `saveRules()` / `applyRestored()` eintragen.
- Stil nach `docs/STYLE.md`, alle Texte `L( "deutsch", "english" )`, Zeichen mit `tools/check_glyphs.py` prüfen.
- **Rechner schonen:** bauen mit `--parallel 5`; höchstens ein Spielfenster zur gleichen Zeit, immer versteckt (Test-
  schalter), `--mute`, eigener `--settings-dir` unter `work/`. Der echte Spielstand und `Dokumente/EvergreenOpen` sind
  tabu. Keine neuen Bilder, Klänge oder Modelle aus den Generatoren: vorhandenes Material und Code reichen.
- **Zügig prüfen:** `ctest --preset msvc -j 6` (die Reihen haben eigene Ordner und dürfen gleichzeitig laufen); beim
  Arbeiten nur die betroffenen Reihen, am Ende alle. Eigene Suiten unter einer Minute.
- Fertig heißt: alle Reihen grün, `--shader-check` für `es` und `desktop` ohne Fehler, ein `--soak`-Lauf des neuen
  Teils mit Exit 0, neue Seiten DE/EN bei 1280x800, 1280x720 und `--touch` als Bild angesehen, Bewegungen als Bildfolge von
  nahem. README, ARCHITECTURE und OPEN_POINTS (nur der eigene Abschnitt, ehrlich) nachgeführt.
- Bilder zum Zeigen nach `G:/Tools/Games/Golf/work/shots07/<zweig>/` kopieren (wenige, aussagekräftig).
- Version 0.7.0 setzt die Durchsicht am Ende, nicht die Zweige.

## Reihenfolge
Fünf Zweige parallel, Zusammenführen in der Reihenfolge feste, team, pokal, angeln, terrasse, dann eine Durchsicht
(Zusammenspiel, Dauerläufe auf allen Plätzen, Messung, Pakete), dann das Deck. Silvester soll bis zum 30. Dezember auf dem
Deck sein.
