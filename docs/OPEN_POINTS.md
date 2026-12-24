# Offene Punkte

Ehrliche Liste nach der Durchsicht für 0.7.0 (2026-12-24). Was hier steht, ist entweder **nur
automatisch geprüft** (Prüfungen ohne Fenster, Computer-Demos und Eingabe-Skripte in versteckten Fenstern, Bilder) oder
**bekannt schwach**. Niemand hat das Spiel bisher von Hand mit Tastatur, Gamepad oder Finger durchgespielt.

## 1. Nie von Hand, mit Ohr oder auf dem Gerät geprüft

- **Spielen mit der Hand überhaupt:** Runden, Turniere, Lochspiele, Übungen, Minigolf und Spaziergang liefen nur als
  Computer-Demo oder über `--script` (echte Tasten- und Mausereignisse, aber ohne Mensch). Gefühl des Schwungbalkens, Tempo
  der Menüs, Lesbarkeit bei Nacht, Streicheln des Begleiters, ob der Geist beim Zielen stört: ungeprüft.
- **Gamepad:** Belegung steht im Code und auf der Steuerungsseite, aber kein Controller war angeschlossen. Vibration
  ungetestet.
- **Finger:** Wischen, Tippen auf Zeilen, Pfeile, Titel, Statistik-Hälfte, gespiegelte Knöpfe: Logik per Sim (`touch`) und
  Bilder mit `--touch` (2400x1080, 1280x800, 1280x720), nie mit einem Finger. Die Schwelle (2,5 mm) und das zeilenweise
  Mitgehen der Liste sind Schätzungen.
- **Echtes Telefon:** nur der Emulator (Software-GPU, ~1 Bild/s). Bildrate, Akku, Wärme, Ton, Kerben, arm64-Code: ungetestet.
- **Steam Deck:** in dieser Durchsicht nicht angefasst; Bildzeiten hier nur vom PC (Abschnitt 4).
- **Ton:** Musik, Regen, Tiere, Glöckchen beim Einlochen und die Lautstärken sind nur gemessen (`docs/AUDIO.md`), von
  niemandem gehört.
- **Farbenblind-Modus:** Trennbarkeit der Farbpaare rechnerisch (Sim `save`, Machado-Simulation) und per Bild (Balken,
  Wasserhinweis, Flugspur); niemand mit Farbfehlsichtigkeit hat ihn gesehen.

## 2. Je Thema: was offen oder eingeschränkt ist

**Spielstand-Sicherung** (am Windows- und Linux-Programm über das echte Menü durchgefahren, siehe Abschnitt 4)

- Der echte Ordner `Dokumente/EvergreenOpen` wurde nie beschrieben: jeder Testlauf ohne sichtbares Fenster schreibt in
  seinen eigenen `--settings-dir`. Der erste echte Klick auf „Jetzt sichern“ ist also der erste dort.
- Die Geister von Freunden kommen seit 0.7 mit in die Sicherung und beim Wiederherstellen in ihren Ordner zurück
  (`Dokumente/EvergreenOpen/Geister`); geprüft nur mit eigenem `--settings-dir`, wo der Ordner daneben liegt.
- Wer 0.6.0 mit einem Stand aus 0.7 startet: es läuft, vergisst aber Geburtstag, Festschalter, Teamwahl und Absendername;
  Sticker, Eicheln, Herzen, Pokale und Fänge bleiben.
- Fotos und Geister über 32 MB je Datei bzw. 384 MB zusammen bleiben weg; Geister-Dateinamen mit anderen Zeichen als
  Buchstaben, Ziffern und `._- ()+,=@` ebenfalls.
- Gerätewerte (Fenster, Grafik, Bildrate, Vibration, Tasten, Schriftgröße) kommen mit Absicht nicht zurück.
- Mitten in einer Runde gibt es die Seite mit Absicht nicht (nur vom Hauptmenü aus).
- **Android:** gesichert wird in den App-Ordner auf dem gemeinsamen Speicher (wird beim Deinstallieren gelöscht),
  zusätzlich wenn erlaubt nach `Documents/EvergreenOpen`; nach einer Neuinstallation darf die App diese Kopie womöglich
  nicht mehr lesen. Auf keinem Gerät ausprobiert.
- Seit 0.6.0 speichert das Spiel seinen Stand am PC und auf dem Deck alle 30 s (vorher dort nur beim Beenden: ein Absturz
  oder ein leerer Akku kostete die ganze Sitzung).

**Tagesrunde**

- Windows (MSVC) und Linux (GCC 11) ziehen dasselbe (fünf feste Tage, Fahnen von 60 Tagen verglichen); arm64 und Deck
  nicht verglichen. Liegt ein Fahnenplatz genau an der Grenze der Gefälle-Prüfung, könnten zwei Geräte verschiedene Fahnen
  wählen. Ein neuer Platz ändert die Ziehung aller Tage.
- Eine über Mitternacht gespielte Runde zählt für den Tag, an dem sie begann (nur nach dem Code). Mit der Tageszeit
  „Nacht“ bleibt sie beim Licht des Tages.
- Der Wind ist für alle gleich (mittel), die Schwungfenster folgen der eigenen Schwierigkeit; der Tagesbestwert
  unterscheidet sie nicht.

**Geist, Statistik, Medaillen**

- Den Geist gibt es erst ab der ersten Runde mit 0.6; er kann anfangs schlechter sein als die alte Bestrunde. Turniere und
  Lochspiele nehmen keinen auf.
- Statistik je Platz erst ab 0.6; die Gesamtzahlen enthalten auch die Runden davor. Frühere Eagles stecken in den Birdies.
- Medaillen-Schwellen auf „mittel“ an den Computergolfern gemessen (Könner: Gold in 35–46 % der Runden, Clubspieler
  0–4 %), für „leicht“ und „schwer“ geschätzt. Ob das für Menschen passt, muss sich zeigen.

**Teamspiel (0.7)**

- Nie von einem Menschen gespielt: ob der Partner sich freundlich anfühlt, ob seine Schläge zu lange dauern und ob die
  Wahl des Balls schnell genug geht, ist offen. Seine Stärke (0,42 / 0,55 / 0,70) liegt nach Rechnung knapp unter den
  Rivalen; sie ist geschätzt, nicht an Menschen gemessen.
- Gamepad: die Wahl des Balls und das Zurücknehmen laufen über dieselben Aktionen wie die Tasten, ein Controller war nicht
  angeschlossen. Touch: per Mausklick (`--touch`) geprüft, nicht mit einem Finger.
- Das Abklatschen ist für alle Paare der acht Figuren gerechnet und für zehn Paare angesehen. Sehr ungleiche eigene
  Figuren am Hang jubeln manchmal nur.
- Freude und Trost des Partners sieht man nur, wenn der Ball in seiner Nähe bleibt (Putts, Chips); bei weiten Schlägen
  ist die Kamera beim Ball, dann bleiben nur seine Worte unter der Lochtafel.
- Die Begleiter können beim Gehen kurz durch Schuhe oder Schläger des Partners laufen.
- Bei sehr kurzen Putts kann der Kopf einer großen Figur oben aus dem Bild ragen (auch in den schönsten Schlägen).
- Der Partner dreht den Kopf nach dem Ball, seine Augen folgen ihm nicht (die des Schlagenden schon).
- Sticker für Feste, Weihnachten und besondere Runden (Schnee, Sterne, Regenbogen) gibt es jetzt auch in Teamrunden.
- Mit den Touch-Knöpfen steht der Teamname bei einem einzigen Team nicht auf dem Schirm, nur wer dran ist und was folgt.

**Barrierefreiheit**

- „Sehr groß“ bleibt am Touchscreen im HUD und auf Seiten mit Seitenfeld bei „Groß“, weil sonst Text abgeschnitten wird.
- Linkshänder: Gegner im Lochspiel/Turnier bleiben Rechtshänder, im Spaziergang zählt Spieler 1; Gesichter und
  Abzeichen sind mitgespiegelt.

**Nacht und Fotoaufgaben**

- Fotoaufgaben: Erfüllbarkeit per Sim (`photo`) über alle Löcher; von Hand nie gesucht. Die Verdeckung kennt Boden und
  Bäume, nicht Häuser, Figur oder Deko.

**Weihnachten**

- Etwa zwölf von 144 Löchern angesehen (Standorte aller Löcher per Sim `xmas`). Links steht der Schneemann manchmal zum
  Teil hinter Wegweiser oder HUD. (Seit 0.7 prallen Bälle ab, siehe „Feste und Hindernisse“.)
- Die Datums-Automatik ist nur als Funktion geprüft; wechselt der Tag im laufenden Spiel, gilt es ab dem nächsten Loch.
- Nach dem Umschalten im Menü erscheint die Terrassen-Deko einen Moment später (sie wird im Hintergrund gebaut).

**Feste und Hindernisse (0.7)**

- Kein Fest wurde von Hand gespielt oder gehört. Raketen, Puff, Eierton und Tusch sind nur gemessen (Spitzen 0,09 bis
  0,4; das Aufgehen steigt in 30 ms an). Ob das Feuerwerk leise genug und nicht zu leise ist, muss ein Ohr sagen.
- **Lichtempfindlichkeit:** höchstens zwei Öffnungen je Sekunde, nie bildfüllend, weich an- und abschwellend (Sim
  `feasts`); keine Messung mit einem Prüfprogramm für Lichtblitze.
- **Datum:** die Automatik lief im Programm an acht gestellten Tagen (`EVERGREEN_FEAST_DAY`), nie an einem echten Festtag.
  Wechselt der Tag im laufenden Spiel, gilt es ab dem nächsten Loch.
- **Tagesrunde:** Schneemann, Geschenke und Wimpel stehen dort auch zu Weihnachten nicht mehr (in 0.6 standen sie da, der
  Ball rollte hindurch), damit jedes Gerät dieselbe Runde hat.
- **Abprallen** ist im normalen Spiel selten: alles steht mit Absicht neben der Bahn. In 432 Löchern traf der Computer
  nichts davon; geprüft ist es mit 26 772 gezielten Bällen und einem angesehenen Treffer auf den Schneemann.
- **Eier:** im Schnitt 2,9 von 8 je Loch beim bloßen Spielen; alle acht findet man fast nur beim Spaziergang. Sie sind
  jedes Jahr an denselben Stellen versteckt. In der Winter-Tagesrunde liegen sie im Schnee.
- **Laternenfest** im Minigolf: dort bleibt es Tag, die Laternen leuchten nicht.
- **Zwei Feste zugleich** (Geburtstag mit Silvester, Neujahr, Heiligabend, Ostern, Laternenfest; Laternenfest mit
  Weihnachtszeit): Terrasse angesehen und alle Paare per Sim (`terrace`) vermessen; auf dem Platz nur per Dauerlauf.
- Angesehen: Terrasse und erster Abschlag bei allen vier Festen, das Finale auf drei Plätzen, sechs Begleiter mit Laterne;
  nicht jedes Loch (die Plätze aller 144 per Sim). Ganz nah zeigen Umrisse vereinzelt dunkle Pünktchen.

**Wochenpokal, Geister von Freunden, schönste Schläge, Telefon (0.7)**

- *Wochenpokal:* Jahreswechsel, Zeitumstellung, Nachholen und Serie nur per Sim (`cup`) und mit `--daily-date`; keine
  echte Woche gespielt. Die Grenzen (Silber Par, Gold drei unter Par) sind geschätzt. Wer die Uhr zurückstellt, kann Tage
  nachholen: Absicht, es schadet niemandem.
- *Geister verschicken:* Schreiben, Lesen und Gegenspielen über das echte Menü durchgefahren, aber immer im Testordner. In
  `Dokumente/EvergreenOpen/Geister` wurde nie geschrieben, der Dateimanager nie wirklich geöffnet. Auf Android ist der
  Weg ungeprüft (dort öffnet sich kein Ordner; neuere Versionen zeigen der App fremde Dateien in `Documents` womöglich
  nicht). Ein „Teilen“-Menü gibt es nicht. Ändert eine spätere Version die Löcher eines Platzes, passen alte Dateien nicht mehr.
- *Schönste Schläge:* der Knopf steht nur auf der Scorekarte freier Runden, der Tagesrunde und des Lochspiels; mehrtägige
  Turniere und Übungen haben ihn nicht. Der Schwung ist der übliche der Figur, nicht der genaue von damals; Wetter und
  Licht sind die des Lochs, Tiere und Mitspieler nicht. Nach Teamrunden, dem Silvester-Finale, Ostern und Laternenfest
  angesehen (vier Runden). Beim Bauen eines Lochs steht eine Karte da (am PC unter einer
  Sekunde; auf Deck und Telefon nicht gemessen).
- *Telefon:* Fingerkneifen, Gehen mit einem und Umschauen mit einem zweiten Finger nur per Sim (`touch`), nie auf Glas. Die
  Geschwindigkeiten sind geschätzt. Der Knopf „Putt schenken“ steht 2,6 s da, bevor der Rivale puttet.

**Aus 0.5, weiter nur per Bild und Sim**

- Begleiter: der Wechsel im Hot Seat und der Winter-Igel nie als Bewegung von nahem gesehen.
- Kleine Freuden: Einloch-Momente und Überraschungen nur als Einzelbilder.
- Schwungbalken-Weiten gelten eben und ohne Wind.

**Angeln beim Spaziergang, Gesichter (0.7)**

- Geangelt haben nur der Computer und Eingabe-Skripte (Tastatur und Finger, versteckte Fenster). Ob das Tempo der Leiste,
  die Zeit zum Anschlagen (1,5 bis 2,6 s, nach Verpassen länger) und das Feld beim Einholen sich gemütlich
  anfühlen, hat niemand mit der Hand geprüft. **Gamepad und Vibration** sind im Code, aber ohne Controller gelaufen.
- Die Geräusche (Auswerfen, Zupfen, Abtauchen, Platschen) sind vorhandene Klänge des Spiels, von niemandem gehört.
- Aus der Spielkamera angesehen sind 30 der 119 Angelplätze; die übrigen kennt nur die Prüfung `fishing`.
- Beim Hinsetzen verschwindet der Putter von einem Bild aufs nächste. Der Griff nach der Rute und der Wechsel zum Fang
  sind in den Bildfolgen glatt, dauern aber nur ein paar Zehntel.
- Im Fotomodus bleibt der sitzende Angler bei „Pose!“ dem Wasser zugewandt; nur der Begleiter schaut in die Kamera.
- Bildzeiten nur am PC gemessen (Angeln wie Spaziergang, knapp 4 ms), nicht auf dem Deck oder einem Telefon.
- Gras der Umgebung wächst an manchen Stegen durch die Planken (schon vorher so).
- Das Regal im Clubhaus hat Platz für acht verdiente Belohnungen: wer mehr hat, sieht die acht neuesten.
- Der Rock (Tilda, eigene Figuren) folgt jetzt im Sitzen den Schenkeln; in sehr tiefen Posen steht der Saum seitlich ab.
- Die neuen Gesichtsausdrücke sind auf Kontaktbögen (1,7 m und 8 m) beurteilt, nicht im Spielverlauf von jemandem.

**Terrasse einrichten, Freundschaft (0.7)**

- Eingerichtet haben nur Eingabe-Skripte (Tastatur und Tippen, versteckte Fenster), niemand mit der Hand, mit einem
  Gamepad, auf dem Deck oder auf Glas. Ob das Tauschen beim Eichhörnchen Freude macht, muss jemand spielen.
- *Balance* ist gerechnet (Sim `terrace`: 1,1 bis 1,4 neue Stücke je Neun-Loch-Runde, alle 44 nach 24 bis 29 Runden),
  nicht erspielt. Wer schon viel gespielt hat, kann gleich fast alles tauschen (163 Löcher sind rund 600 Eicheln).
- Voll eingerichtet steht das Titelbild rund 0,4 s später fertig da.
- „Wie es war“ ist nicht ganz wie früher: die Buchskugeln tragen im Winter eine Schneehaube.
- Kleine Stücke (Zwerg, Töpfe) werfen kaum einen Schatten; sie wirken bei flachem Licht etwas leicht.
- Alles unter der Dachkante (Lampions, Futterhäuschen) verdeckt vom Titel aus den Teamwimpel dahinter zum Teil. An der Wand
  ist kein anderer freier Platz: daneben Regal, Pokalbrett, Katzenbank und der eigene Wandplatz.
- Das Gemälde ist klein: es teilt sich die Wand mit dem Teamwimpel.
- *Freundschaft:* das früher Gespielte zählt einmal für die Begleiter aller vier Spieler (höchstens vier Herzen), auch wenn
  einer davon nie mitgespielt hat: die Statistik weiß das nicht.
- *Kunststücke:* als Bildfolgen von nahem und per Sim geprüft (`friends`, `companions`), nicht im Spielverlauf von jemandem.
  Im Hot Seat und beim Stehen am steilen Hang nicht angesehen. Der Begleiter des Partners zeigt keine.
- Mit abgestellter Laterne sind alle sechs angesehen (je zwei bis fünf Kunststücke), nur auf flachem Rasen.
- Feste mit voller und mit sparsamer Terrasse angesehen, im Titelbild; aus den Kameras der Einrichten-Seite nicht.

## 3. Bekannte Schwächen

- **Android-Emulator beendet sich (Exit 139), seit 0.5:** der Emulator-Prozess selbst (SwiftShader) stirbt nach etwa einer
  Minute Rendern oder beim Aufbau des zweiten Lochs; das Spiel meldet keinen Absturz, auf dem PC keine GL-Fehler. Die
  Vertex-Zusammenführung ist nicht die Ursache. Vermutung: die Menge der Zeichenarbeit. Ob ein echtes Telefon betroffen
  ist, ist offen. Einzelheiten und was noch zu probieren bleibt: `docs/PLATFORMS.md`.
- **Wasser vom Abschlag:** sehr ferne Teiche im Morgennebel (Silbersee 1) bleiben blass; der Wassertropfen hilft.
- **Gesichter:** bis etwa 8 m sind die acht jetzt an Augen, Mund, Nase, Bart und Brille zu unterscheiden; Brauen und das
  ruhige Lächeln bleiben auf 8 m klein, Selmas Augen sind im Ruhezustand fast zu.
- **Regen- und Tierklänge** sind synthetisch bzw. aus dem lokalen Generator.
- **Steam-Titelbild** (Capsule) ist herbstlich getönt; ein grünerer Prompt liegt bereit (nicht gerechnet).

## 4. Was automatisch geprüft ist (0.6.0, 2026-12-23)

- `ctest --preset msvc`: 19 von 19 Reihen grün (physics holes settings critters rules touch career balance voices roll
  companions joys stickers minigolf photo save daily stats xmas). `--shader-check --glsl es` und `desktop`: je 13
  Programme, 0 Fehler. Ein Lauf mit `EVERGREEN_GL_CHECK=1` ohne Meldung. `tools/check_glyphs.py`: 330 Zeichen, keines
  fehlt in der Schrift.
- **Spielstand-Sicherung im laufenden Programm** (`--script`, echte Tasten durch das Menü, Windows und Linux, eigener
  Ordner): sichern, 14 Werte ändern, abbrechen (nichts verändert), wiederherstellen (alles wie vorher), zurücknehmen
  (geänderter Stand wieder da), nochmals wiederherstellen, Runde beginnen, beenden, neu starten (496 von 496 Werten
  gleich). Gekipptes Byte, halbe, fremde und leere Datei: Meldung, nichts verändert. Leerer Ordner plus Sicherung:
  alles da bis auf die Gerätewerte.
- **Spielstand aus 0.5.1** (mit dem dort gebauten Programm geschrieben): 483 von 483 Werten nach Laden und Speichern
  gleich, auch Bälle, Spuren, Begleiter, Sticker, Karriere, Rekorde und eigene Figuren.
- `--soak --demo --demo-speed 8` (versteckt, stumm), alle Exit 0 ohne WARNING/ERROR: je 18 Loch auf allen acht Plätzen
  (Tag, Abend, Nacht, mit und ohne Weihnachten, Geist an), Hot Seat zu viert mit Linkshänder, Turnier und Lochspiel über
  9 Loch, Minigolf mit 2 und 4 Spielern (auch nachts), alle sechs Übungen mit Zielspiel, Spaziergang bei Tag und Nacht,
  Tagesrunde am 23.12., 31.12. und 1.1..
- **MSVC-Debug-Build:** 9 Loch (Goldbuche, Nacht, Weihnachten, Geist, Linkshänder) mit Exit 0 ohne WARNING/ERROR; die
  Reihen physics, rules, touch, career, voices und save laufen darin fehlerfrei.
- **Leistung** (`--bench`, Deck-Profil auf dem PC mit RTX 5090, je drei Läufe im Wechsel, Median der Bildzeit):
  Tag 4,0–4,6 ms (0.5.1: 4,1–4,3), Winter 3,7–4,1 (0.5.1: 3,9–4,6), Nacht 4,1–4,9, Nacht mit Weihnachten 4,2–4,8. Kein
  Unterschied über der Streuung zwischen 0.5.1 und 0.6.0 am Tag; die Nacht kostet auf der GPU etwa 0,1 ms.
- **Angesehen** (Bilder und Bildfolgen): Nacht im Sommer und Winter, Leuchtspur im Flug, Minigolf, Spaziergang und
  Terrasse bei Nacht, Medaillen-Meldung, Geist mit Weihnachtsdeko bei Tag und Nacht, Fotokarte auf Englisch,
  Farbenblind-Palette mit Flugspur und Wasserhinweis, Linkshänder-Schwung aus vier Richtungen, die neuen Menüseiten
  DE/EN bei 1280x800, 1280x720, Touch und „Sehr groß“.
- **Pakete:** Windows, Linux (WSL) und Android (Emulator, bis zum Titel) enthalten alle 471 Dateien aus `assets/` und
  starten. Auf dem Emulator blieb einer von zehn Starts beim Startbild des Systems stehen (nicht wiederholbar, siehe
  `docs/PLATFORMS.md`).

## 5. Zu entscheiden

- Soll „Freischalten durch Spielen“ für neue Spieler doch an sein (jetzt: aus, alles offen)?
- Steam: App-ID, Depots und Store-Seite sind nicht eingerichtet.
- Android: auf einem echten Telefon prüfen, ob das Spiel dort läuft (bekannt betroffen ist nur der Emulator).
- **Android-Signatur festlegen:** jede Arbeitskopie macht sich einen eigenen Debug-Schlüssel. Eine APK mit anderem
  Schlüssel lässt sich nicht über eine vorhandene Installation spielen, und Deinstallieren löscht den Spielstand. Für das
  Telefon immer mit demselben, gesicherten Schlüssel bauen (`docs/PLATFORMS.md`).
