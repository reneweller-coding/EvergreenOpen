# Evergreen Open 0.8 – Plan

Stand: Version 0.7.0 (2026-12-24). Der Nutzer hat aus neun Vorschlägen die Punkte 1 bis 8 bestellt („1-8 sollten wir
unbedingt einbauen“): Bild freiräumen, Gras, Laub, Licht, Schlaggefühl, Lieblingsschläge, Meisterlöcher, Publikum und
Rivalen. Der Locheditor (9) kommt nicht in 0.8.

Leitlinien wie immer: gemütlich und niedlich, klassische Plätze (nichts Abgefahrenes), kein Button-Mashing, der Spieler
locht selbst ein, alles offline, nichts geht verloren, nichts drängt. Alles Neue ist von Anfang an da.

**Ausgangsbilder:** `work/shots08/vorher.png` (neun feste Ansichten, 0.7.0). Vergleich immer mit
`python tools/views.py OUT.png --against G:/Tools/Games/Golf/work/ref07/Evergreen.exe` (links vorher, rechts nachher).

**Bildzeit (Steam Deck, 1280x800, hoch, 0.7.0):** Median 7 bis 7,5 ms, 95 % bis 10,6 ms; erlaubt sind 16,7 ms. Für 0.8 gilt
auf dem Deck: Median höchstens 11 ms, 95 % höchstens 14,5 ms. Richtwerte für den Aufschlag: Gras 1,2 ms, Laub und Licht
1,8 ms, Publikum 0,5 ms (nur wo Zuschauer stehen). Was teuer ist, hängt am `RenderProfileS`; auf Telefonen bleibt es klein
oder aus. Auf „niedrig“ kostet 0.8 nichts zusätzlich.

## 1. Figur und Landschaft freiräumen (Zweig `bild`)
- Beim Zielen steht die Figur **ganz sichtbar** (Mütze bis Schuhe, Ball, Schlägerkopf) im linken unteren Drittel, die
  Landschaft gehört dem Rest. Kein Panel liegt je über Figur, Ball oder dem Weg zur Fahne. Gilt für alle acht Figuren, große
  und kleine, beide Hände, Hang auf und ab, alle Plätze, auch beim Putten.
- **Schlanke Anzeige** als neuer Standard: ein flacher Schlagbalken am unteren Rand (Meterangaben, Fahnenmarke, grünes Feld
  und Live-Weite bleiben so gut lesbar wie heute), Schläger und Schlagart als eine kleine Zeile, Loch/Par/Schlag als eine Zeile
  oben links, Wind klein, Karte klein (wird beim Vorausschauen groß), Wetter nur kurz bei Lochbeginn und Wechsel,
  Tastenhinweise nur auf den ersten Löchern und nach langem Zögern, „Entdeckt“ als kleine Meldung am Rand.
- Der Nutzer hat ausdrücklich verlangt, immer zu sehen, **wie fest** und **wohin** er schlägt: Fahnenmarke, Lichtsäule,
  Randpfeil, Meterangaben, Gefällefarben bleiben. Schlank heißt weniger Fläche, nicht weniger Auskunft.
- Option *Anzeige*: Schlank / Ausführlich (die bisherige). Großer Text, Spiegelung, `--touch`, 1280x720, 1280x800, 2400x1080.
- Zwischenbilder, Banner und Meldungen bekommen dieselbe ruhige Handschrift. Schlüsselvorsatz `hud_`.

## 2. Echtes Gras (Zweig `gras`)
- Spielbahn, Semirough, Rough und Grün sind **auf einen Blick** zu unterscheiden, vom Abschlag bis zur Fahne: Helligkeit,
  Höhe und Struktur, deutliche Mähstreifen, saubere, leicht erhabene Kanten; auch bei Nacht, im Schnee und farbenblind.
- Dichtes, kurzes Gras in Kameranähe mit Halmen, die im Wind wogen (Böen laufen als Welle durch), hohes Gras im Rough, das den
  Ball sichtbar umschließt (er bleibt immer zu finden), feiner Flor auf Bahn und Grün. Kein Halm auf der Puttlinie.
- Je Platz eigen: Heide, Strandhafer, Blumenwiese, Laub, Reif und Schnee, Weinhang. Schatten und Licht wie der Boden.
- Weiche Übergänge ohne Aufploppen. Physik, Lage und Untergründe bleiben **bitgenau** gleich.

## 3. Bäume mit Laub, 4. Licht mit Stimmung (Zweig `licht`)
- Kronen aus Blattbüscheln statt glatter Kugeln: lebendige Umrisse, heller Rand gegen die Sonne, durchscheinendes Licht,
  ruhiges Wiegen; Nadelbäume, Birken, Pappeln, Weiden, Kiefern, Kirschblüte, Herbstlaub, Schnee. Weiterhin Spielzeug, kein
  Fotorealismus. **Die Umrisse, die der Ball trifft, bleiben** (Suite `physics` prüft gezeichnet gegen getroffen).
- Licht: weiche Kontaktschatten (Baumfuß, Figur, Bauten), Sonnenstrahlen durch Kronen und Dunst, wo die Sonne passt, tiefere
  Farben ohne trübe Löcher (heute z. B. Silbersee 3 und 4 im Schatten), Wolkenschatten, die langsam ziehen.
- Je Platz eine eigene, wiedererkennbare Stimmung (Farbe, Dunst, Himmel, Sonnenstand); Abend, Nacht, Regen, Nebel, Schnee und
  Feste passen dazu. Figuren, Ball, Fahne und Gefällefarben bleiben klar lesbar.

## 5. Schlaggefühl, 6. Lieblingsschläge (Zweig `schlag`)
- **Treffer:** ein perfekter Schlag ist sofort zu spüren: ein Innehalten von höchstens 0,08 s, ein kaum merklicher Kamerastoß,
  satter geschichteter Klang nach Schläger und Lage, passende Vibration, Funken, eine schönere Flugspur. Gute Schläge
  bekommen etwas davon, dünne und fette klingen und wirken anders. Einlochen mit eigenem Höhepunkt. Option *Schlagwirkung*
  voll / sanft / aus.
- **Schwung mit Stick oder Finger** als Wahl (Option *Schwung*: Klick wie bisher, Stick/Finger): zurückziehen legt die Kraft
  fest (der Balken zeigt sie mit denselben Metern und derselben Fahnenmarke), durchziehen schlägt; Takt und Geradheit
  entscheiden über den Fehler, mit denselben Fenstern wie beim Klick. Abbrechen durch langsames Zurückführen. Auch beim Putt.
  Rechter Stick, Finger, Maus. Kein Hämmern, kein Reißen. Standard bleibt der Klick.
- **Lieblingsschlag je Figur**, ein echter Golfschlag: Ole der flache Lange unter dem Wind, Tilda der Stopper mit Rückdrall,
  Hinnerk der sichere Gerade, Mats der Zauber-Lob ums Grün, Frieda der ruhige Putt (sieht die ganze Linie), Juna der Bogen um
  Bäume, Bruno der weite Drive, Selma der Windleser. Verdient durch saubere Treffer (drei gute füllen ihn), wählbar wie der
  Power-Schlag, die Vorschau zeigt ihn ehrlich. Eigene Figuren wählen einen. Gilt wie der Power-Schlag auch in Tagesrunde und
  Turnier; Rivalen haben ihn auch. Fünf Sekunden reichen, ihn zu verstehen.
- Schlüsselvorsätze `swing_`, `fav_`. Suite `swing` (künstliche Stick- und Fingerkurven, 30/60/144 Bilder, Fairness gegen Klick).

## 7. Meisterlöcher (Zweig `meister`)
- Je Platz **ein** bestehendes Loch wird zum Meisterloch mit echter Entscheidung am Abschlag oder vor dem Grün: sicher außen
  herum oder mutig direkt. Klassische Vorbilder als Idee, keine Kopien: übers Wasser abkürzen, geteilte Bahn, Par 4, dessen
  Grün man erreichen kann, Abschlag hoch über dem Tal, Bach vor dem Grün, Grün auf der Halbinsel, Dünental, Terrassen.
- Beide Wege sind gleichwertig gemeint: mutig bringt Könnern im Mittel 0,2 bis 0,5 Schläge und schwankt mehr; sicher bringt
  Anfängern weniger Ärger (an den Computergolfern gemessen). Par und Lochzahl bleiben, auch die Platzsumme 70 bis 72.
- Man sieht es: eigener Blickfang, der Überflug zeigt beide Wege, die Karte auch; ein Schild am Abschlag; Hinweis nur beim
  ersten Mal. Die Bestwerte bleiben; der alte Geist fliegt nicht durch neue Bäume (nur an diesem Loch weggelassen).
- Stickerseite `page:master` „Meisterlöcher“ (8: je eines mutig bewältigt), Suite `master`. Alle anderen Löcher bleiben
  bitgenau (Fingerabdruck, Suite `terrain`).

## 8. Publikum und Rivalen (Zweig `publikum`)
- **Zuschauer** in derselben Machart wie die Figuren, klein und niedlich (auch mit Hund, Picknickdecke, Fähnchen): im Turnier
  und Lochspiel an den letzten Löchern, am letzten Grün die meisten; in freien Runden keine oder wenige (Option *Zuschauer*
  Turniere / Immer / Aus). Sie schauen dem Ball nach, halten beim Schwung still, klatschen, staunen, seufzen freundlich, nie
  Spott. Nie auf der Spiellinie, der Puttlinie, im Bild zwischen Kamera und Ball; Bälle prallen weich von der Absperrung ab
  oder werden nie dorthin gelenkt. Der vorhandene Applaus kommt von dort, wo sie stehen.
- **Rivalen:** alle 16 bekommen eine kleine Geschichte in fünf Schritten (je zwei, drei Sätze, DE/EN), die durch gemeinsame
  Turniere und Lochspiele weitergeht, gleich ob man gewinnt oder verliert; ein Gruß vor der Runde, ein Satz danach, der sich
  auf das Gespielte bezieht. Eine Seite *Freunde auf der Tour* sammelt sie. Am letzten Loch steht der Zwischenstand, der
  engste Rivale schaut am Grün zu.
- Schlüsselvorsätze `crowd_`, `story:`. Stickerseite `page:tour` „Auf der Tour“ (8). Suite `crowd`.

## Feste Nummern (stehen im Spielstand)

| Liste | schlag | meister | publikum |
|---|---|---|---|
| `AlbumRewardE` (letzte: `REWARD_ANGLER_HAT` 16) | – | 17 `REWARD_MASTER_PLATE` (Regal) | 18 `REWARD_TOUR_SCARF` (Kleidung) |
| `BallLookE` (letzte: `KOI` 14) | – | 15 `MASTER_GOLD` | – |
| `BallTrailE` (letzte: `SPARKS` 9) | 10 `RIBBON` | – | – |

Werte **ausdrücklich** schreiben, Lücken aushalten. Neue Stickerseiten sind `extra` (ein volles Heft bleibt voll).

## Wem was gehört

| Zweig | Dateien, in denen er frei arbeitet | nur kurze Haken |
|---|---|---|
| `bild` | `GameHud.*`, `HudWater.cpp`, `CameraRig.*`, `Touch.*`-Anordnung, Zeilen in `TeamHud`, `FeastHud`, `GhostPlay`, `Events` (nur ihre Lage) | `Game.*`, `Showcase.*`, `Menu*` |
| `gras` | Boden- und Halmteile von `Scenery.*` und `Shaders.h`, neue Dateien `Grass*` | `Renderer.*` |
| `licht` | Baum- und Laubteile von `Scenery.*`, Himmel, Licht, Nachbearbeitung in `Renderer.*`/`Shaders.h`, neue Dateien `Foliage*`, `Light*` | `Weather.*`, `Night.h` |
| `schlag` | `Shot.*`, `Effects.*`, `Sfx.cpp` (Treffer), `Input.*`, neue Dateien `SwingStick*`, `Favourite*`, `Impact*` | `Game.*`, `GameHud.cpp` (nur `swingMeter()` lesen; Eigenes als eigenes HUD-Element), `Touch.*` |
| `meister` | `Holes_*.cpp`, Neues in `Course.*`, neue Dateien `Master*` | `Terrain.cpp`, `CameraRig` (Überflug), `Ghost*`, `Autopilot.*` |
| `publikum` | `Rivals.*`, `Events.*`, `MenuEvents.cpp`, neue Dateien `Crowd*`, `Story*` | `Career.*`, `Voice.*`, `Audio.*` |

## Arbeitsregeln

- Eigene Arbeitskopie `G:/Tools/Games/Golf-<zweig>`, nur dort schreiben. Kleine Commits, nicht pushen, kein Deck. Commit-Ende
  `Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`. Nicht `git stash` (die Kopien teilen ihn sich).
- Stil `docs/STYLE.md`, Texte `L( "deutsch", "english" )`, `tools/check_glyphs.py`. Neue Schlüssel und Dateien in `saveRules()` /
  `applyRestored()`. gcc 11 ist strenger als MSVC: jede benutzte Kopfdatei selbst einbinden.
- **Zügig prüfen:** `python tools/check_all.py` ist alles auf einmal (rund 90 s; wartet, wenn ein anderer Zweig gerade
  prüft), am Ende eines Schrittes, nicht nach jeder Zeile; dazwischen `--only 'name|name'`. Eigene Suiten unter 30 s, eigene
  Skripte rund eine Minute: Langes in unabhängige Teile zerlegen und nebeneinander laufen lassen, ohne etwas wegzulassen.
- **Rechner schonen:** bauen mit `--parallel 6`; höchstens zwei Spielfenster je Zweig zugleich, versteckt, `--mute`, immer mit
  eigenem `--settings-dir` unter `work/`. Kein `find /` oder Ähnliches über ganze Laufwerke. Generatoren (Bilder, Klänge, Musik)
  nicht benutzen. Der echte Spielstand und `Dokumente/EvergreenOpen` sind tabu. Nur eigene Prozesse beenden.
- Bewegtes als Bildfolge von nahem ansehen, Seiten DE/EN bei 1280x800, 1280x720 und `--touch`. Bildzeit mit `--bench` gegen
  `work/ref07`, abwechselnd, mehrere Läufe, GPU-Zeiten je Durchgang nennen.
- Fertig heißt: `check_all.py` ohne Fehler, ein `--soak`-Lauf des Neuen mit Exit 0, README, ARCHITECTURE und OPEN_POINTS (nur
  der eigene Abschnitt, ehrlich) nachgeführt. Bilder zum Zeigen nach `G:/Tools/Games/Golf/work/shots08/<zweig>/`.

## Ablauf
1. Sechs Zweige parallel. `bild`, `gras` und `licht` liefern **zuerst eine Probe** (zwei bis drei Ansichten vorher/nachher) und
   halten an: der Nutzer sieht die Richtung, bevor sie auf alle Plätze geht.
2. Zusammenführen in der Reihenfolge gras, licht, bild, schlag, meister, publikum; nach den Grafikzweigen eine Messung auf dem
   Deck.
3. Durchsicht (Zusammenspiel, Dauerläufe auf allen Plätzen, Spielstand aus 0.7, Messung), Pakete, Deck. GitHub nur auf
   „Hochladen“.

## Stufe 2 (ab 2026-12-24, 09:30): der neue Look auf alle Plätze

Der Besitzer hat die drei Proben gesehen und „Ja, alle Plätze" gesagt. Gemeinsamer Ausgangsstand ist `ec5f124`: alle sechs Zweige
sind zusammengeführt (35 Reihen grün, 26 Shader). `bild`, `gras` und `licht` arbeiten von dort gleichzeitig weiter.

**Deck, gemeinsamer Stand** (1280x800, hoch; Median / 95 %, in Klammern 0.7): Lindenhain 1 7,9 / 11,4 (7,1 / 10,2), Lindenhain 5 im
Flug 8,8 / 13,3 (7,6 / 9,9), Lindenhain 18 im Flug 9,8 / 14,2, Silbersee 3 7,9 / 11,6 (6,7 / 10,0), Tempelteich 8,0 / 10,9
(7,0 / 9,8), Heidekamp 4 5,2 / 8,0 (5,2 / 7,9). Zuschauer kosten höchstens 0,4 ms. Der Schattendurchgang ist der Treiber: in
Lindenhain 18 im Flug 2,2 Median / 4,4 bei 95 % (0.7: rund 1,0 / 1,9). Die Nachbearbeitung kostet 0,85 statt 0,46.

| Zweig | Gebiet | Eigene Dateien |
|---|---|---|
| `bild` | alle Tafeln, Kameras, Touch, Texte im Spielbild | `HudSlim.*`, `HudStyle.h`, `GameHud.cpp`, `CameraRig.*`, `Touch.*`, `SwingHud.*`, die HUD-Teile von `StoryGame.*`, `MasterPlay.cpp`, `TeamHud` und Verwandten |
| `gras` | Boden, Halme, Heide, Bewuchs | `Grass*`, die Bewuchs-Teile von `Scenery.*`, Boden in `Shaders.h` |
| `licht` | Bäume, Hecken, Himmel, Stimmung, Schatten, Nachbearbeitung | `Foliage*`, `Light*`, `lightMood()`, Baum-Teile von `Scenery.*`, `CompositeFs` und Schattendurchgang |

In `Renderer.*`, `Shaders.h`, `Scenery.*` arbeiten `gras` und `licht` beide: kleine, örtliche Änderungen, nichts umsortieren, nichts
umformatieren. Wer in einem fremden Gebiet etwas braucht, ändert so wenig wie möglich und nennt es im Bericht.

**Für alle:** Zielmarke auf dem Deck ist **95 % höchstens 13 ms** im Flug auf dem schwersten Loch; `licht` senkt dafür den Schatten.
Auf Telefonen und bei „niedrig" bleibt der Aufwand wie in 0.7. Mutige und sichere Linie, Puttlinie, Ball, Fahne und Landepunkt
bleiben auf jedem Platz, in jeder Jahreszeit und bei Nacht gut zu sehen. Raw-Strings nie in ein `#define` (gcc 11). Am Ende:
`check_all.py`, `--soak` auf jedem veränderten Platz, Vorher-Nachher-Bilder gegen `ref07` in `work/shots08/<zweig>/stufe2_*.png`.
