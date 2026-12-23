# Offene Punkte

Ehrliche Liste nach der Integrations- und Qualitätsrunde für 0.5.0 (2026-12-18). Was hier steht, ist entweder **nur
automatisch geprüft** (Prüfungen ohne Fenster, Computer-Demos in versteckten Fenstern, Screenshots) oder **bekannt
schwach**. Niemand hat das Spiel bisher von Hand mit Tastatur, Gamepad oder Finger durchgespielt.

## Neu in 0.6 (Tagesrunde, Geist, Statistik, Medaillen) und nur automatisch geprüft

- **Tagesrunde:** Ziehung, Serie, Tagesbestwert und zurückgestellte Uhr per Sim-Prüfung (`daily`), Seite und Runde per
  Screenshot und Soak-Lauf. Windows (MSVC) und Linux (WSL, GCC 11) ziehen dasselbe: fünf feste Tage (Loch, Wind, Wetter,
  Tageszeit) und die Fahnen von 60 Tagen verglichen. Auf dem Telefon (arm64) und auf dem Deck selbst nicht gelaufen.
  Restrisiko: liegt ein Fahnenplatz genau an der Grenze der Gefälle-Prüfung, könnten zwei Geräte verschiedene Fahnen wählen.
  Ein neuer Platz ändert die Ziehung aller Tage. Eine über Mitternacht gespielte Runde zählt für den Tag, an dem sie
  begann (nur nach dem Code, nicht ausprobiert). Mit der Tageszeit „Nacht“ bleibt sie beim Licht des Tages.
- **Tagesrunde und Schwierigkeit:** der Wind ist für alle gleich (mittel), die Schwungfenster folgen der eigenen
  Schwierigkeit; der Tagesbestwert unterscheidet sie nicht.
- **Geist:** Aufnahme, Datei und beschädigte Dateien per Sim-Prüfung; im Flug, am Boden und in der Tagesrunde nur in
  Computer-Demos angesehen (`EVERGREEN_GHOST_TEST=1`). Ob er beim Zielen von Hand stört, ist ungeprüft. Es gibt ihn erst
  ab der ersten Runde mit 0.6 (alte Bestrunden haben keine Bahn), er kann anfangs also schlechter sein als die alte
  Bestrunde. Turniere und Lochspiele nehmen keinen Geist auf. Bei Nacht, mit Linkshänder und sehr großer Schrift in
  Demo-Bildreihen angesehen. Wiederherstellen einer Sicherung mitten in einer Runde: nur nach dem Code.
- **Statistik:** je Platz erst ab 0.6 gezählt; die Gesamtzahlen enthalten auch die Runden davor, die Summe der Plätze ist
  deshalb kleiner. Eagles zählen gesamt erst ab 0.6, frühere stecken in den Birdies.
- **Medaillen:** Schwellen auf „mittel“ an den Computergolfern gemessen (Könner: Gold in 35–46 % der Runden, Clubspieler
  0–4 %); für „leicht“ und „schwer“ geschätzt. Ob das für Menschen passt, muss sich zeigen. Die Meldung beim
  Gewinn wurde nie auf dem Bild gesehen (Demos werten nicht).
- **Tippen auf die Statistik-Hälfte** im Album (Telefon) und das Öffnen mit der Leertaste/A: nur Code und Screenshot.

## Neu in 0.5 und nur automatisch geprüft

- **Begleiter:** Laufen, Fahne halten, Sitzen beim Ball im Rough, Schnuppern, Schütteln, Freude, Trost und Streicheln
  (H / LT / Tippen) nur per Sim-Prüfung (`companions`), Nahaufnahmen und Demo-Bildreihen. Das Streicheln mit echter
  Taste und mit dem Finger ist nie ausgelöst worden. Der Übergang beim Spielerwechsel im Hot Seat (das alte Tier hüpft
  weg, das neue läuft herein) und der Winter-Igel (Mütze, Schal, verschlafen) sind nur per Screenshot und Soak-Lauf
  gesehen, nie als Bewegung von nahem.
- **Clubhaus-Terrasse:** im Winter, am Abend und mit den Figuren in Winterkleidung per Screenshot geprüft. Die Fotos
  auf der Pinnwand sind nur mit dem Testschalter `EVERGREEN_PHOTO_LOOK` entstanden.
- **Stickerheft:** Einkleben, volle Seiten und Belohnungen per Sim-Prüfung (`stickers`) und Screenshot; Ballfarben und
  Spuren öffnen jetzt mit der vollen Stickerheft-Seite (vorher die alte Album-Regel – dieselben Tiere, also kein
  Unterschied für Spieler mit altem Spielstand).
- **Kleine Freuden:** Einloch-Momente je Platz und die vier Überraschungen per Nahaufnahme und Demo gesehen (Bienen am
  Heidekamp, Ente und Schmetterling auf dem Grün); die Bildfolgen nur als Einzelbilder, nicht als Bewegung von nahem.
- **Minigolf:** alle Bahnen in der Sim lochbar, Dauerlauf mit 2 und 4 Spielern, Winter, verschiedene Begleiter und
  Bälle per Bildreihe. Der Rasen des Clubgartens bleibt im Winter grün (nur Bäume und Clubhaus sind verschneit).
  Bälle per Bildreihe. Der Rasen des Clubgartens liegt im Winter unter Schnee
  (neu, nur per Screenshot gesehen).
  Am Telefon werden die Schläger-Knöpfe (+/−) eingeblendet, obwohl es nur den Putter gibt.
- **Spaziergang und Zielspiele:** nur als Computer-Demo (`--soak`; der Spaziergang hat seit dieser Runde ein Ende und
  einen Wachhund) und per Screenshot.
- **Fotomodus im Spaziergang und im Minigolf:** posiert jetzt wie in der Runde (Figur zur Kamera, Begleiter setzt sich,
  Auslöser, Schärfe auf der Figur), dazu „Fotomodus“ im Pause-Menü für Touch. Geprüft per versteckter Bildreihe
  (`--play --show photo` mit `EVERGREEN_PHOTO_LOOK=0,0,1,0`, `EVERGREEN_PHOTO_FRONT=1`); der Test-Schalter öffnet die
  Kamera jetzt erst, wenn die Figur im Bild steht. Von Hand mit F12 / Pause-Menü nie ausprobiert.
- **Bälle im Minigolf:** der gewählte Ball eines Spielers, wenn er die Bälle unterscheidet (sonst Rot/Blau/Gelb/Grün);
  per Bildreihe geprüft.

## Neu aus Abschnitt D (Nacht, Fotoaufgaben, Ton) – nur automatisch geprüft

- **Nacht:** Lesbarkeit nach Screenshots (Lindenhain, Silbersee, Dünenkamm, Goldbuche, Heidekamp: Abschlag/Grün)
  beurteilt, nicht gespielt. Winter bei Nacht, ein Schlagflug mit Leuchtspur und die Terrasse bei Nacht inzwischen per
  Screenshot angesehen (mit Weihnachts-Deko: Lindenhain, Goldbuche, Almwiese); Minigolf/Spaziergang bei Nacht nicht. Frostnacht/Sommerregen nachts ebenfalls ungeprüft.
- **Leistung:** `--bench` mit Deck-Profil auf dem PC (RTX 5090): Nacht gegen Nachmittag Median +0,5 ms (GPU +0,15 ms).
  Auf dem Deck selbst nicht gemessen.
- **Glühwürmchen** der Deko-Ebene nur Sommer/Herbst; die Sticker-Glühwürmchen der Tier-Ebene folgen weiter der alten Regel
  (nicht im Winter).
- **Fotoaufgaben:** Erfüllbarkeit per Sim (`photo`) über alle Löcher; im Spiel nur ein Foto in Pose ausgelöst. Von Hand
  nie gesucht (z. B. wie leicht sich der Dachs finden lässt). Verdeckung kennt Boden und Bäume, nicht Häuser, Figur oder
  Deko. Die Hilfezeile im Fotomodus nennt die Taste 4 nicht (steht im README).
- **Ton:** nur gemessen (`docs/AUDIO.md`), nie gehört.
- **Zusammenführung:** `BallLookE::GLOW` ist hinten angehängt (gespeicherte Zahl!); neue Bälle aus anderen Zweigen dahinter
  einordnen. Das Stickerheft hat jetzt eine Seite mehr (`page:photos`, zählt für den Sticker-Rahmen; ein schon verdienter
  Rahmen bleibt).

## Barrierefreiheit und Spielstand-Sicherung (0.6, 2026-12-23): nur automatisch geprüft

- **Farbenblind-Modus:** Trennbarkeit der Farbpaare nur rechnerisch (Sim `save`, Machado-Simulation) und per
  Screenshot; niemand mit Farbfehlsichtigkeit hat ihn gesehen. Flugspur, Wasser-Ringe und Minigolf-Farben sind nicht
  einzeln per Screenshot angeschaut.
- **Schriftgröße:** vergrößert die ganze Oberfläche. Am Touchscreen bleibt „Sehr groß“ im HUD und auf Seiten mit
  Seitenfeld bei der Stufe „Groß“ (Siegerehrung/Übungsergebnis noch etwas darunter), weil sonst Text abgeschnitten
  wird. Längere Listen werden gewischt bzw. gerollt. Nicht neu, aber weiter so: Meldung und „… hat die Ehre“ liegen
  übereinander, die Tastenzeile unten liegt unter den HUD-Feldern.
- **Linkshänder:** Figur, Stand, Schläger, Tasche und Begleiter gespiegelt, aus der Nähe in Einzelbildern geprüft, nicht
  als Bewegung. Gegner im Lochspiel/Turnier bleiben Rechtshänder; im Spaziergang zählt Spieler 1. Gespiegelte Gesichter
  und Abzeichen sind eben gespiegelt.
- **Gespiegelte Touch-Knöpfe:** nur per Screenshot (1280x800, 1280x720, 2400x1080), nie mit dem Daumen.
- **Sicherung:** Datei, Prüfungen und Wiederherstellen per Sim `save` (nur im Testordner). Nie von Hand über das Menü
  ausgelöst, also auch das Neu-Einlesen im laufenden Spiel (`Game::applyRestored`) nicht. Der echte Dokumente-Ordner
  (Windows, Linux/Deck) wurde nie beschrieben. Fotos und Geister über 32 MB je Datei bzw. 384 MB zusammen bleiben weg;
  Geister-Dateinamen mit anderen Zeichen als Buchstaben, Ziffern und `._- ()+,=@` ebenfalls.
- **Android:** gesichert wird in den App-Ordner auf dem gemeinsamen Speicher (wird beim Deinstallieren gelöscht),
  zusätzlich wenn erlaubt nach `Documents/EvergreenOpen`; nach einer Neuinstallation darf die App diese Kopie
  womöglich nicht mehr lesen. Auf keinem Gerät ausprobiert.

## Weihnachten (0.6, 2026-12-23): nur automatisch geprüft

- **Deko auf den Plätzen:** Standorte per Sim `xmas` auf allen 144 Löchern (nichts im Spielbereich, in der Linie zur
  Fahne oder in einer Laterne); angesehen nur etwa zwölf Löcher, von jedem Platz mindestens eines, bei Tag, Abend und Nacht. 143 Löcher
  haben Wimpel, 140 Bäume mit Lichtern (sonst steht kein passender Baum nah genug). Auf der linken Seite steht der
  Schneemann manchmal zum Teil hinter dem Wegweiser oder dem HUD.
- **Keine Kollision:** Bälle rollen durch Schneemann, Geschenke und Wimpelpfosten (alle außerhalb des Fairways).
- **Glöckchen beim Einlochen:** Rezept im Code, von niemandem gehört. Der Schneefall nur in Einzelbildern gesehen.
- **Datum:** die Automatik ist nur als Funktion geprüft, nie über einen echten Datumswechsel. Wechselt der Tag im
  laufenden Spiel, gilt es ab dem nächsten geladenen Loch.
- **Zeile „Weihnachtszeit“:** nur per Screenshot (DE/EN, 1280x720, Touch, Schriftgröße „Sehr groß“), nie bedient. Nach dem
  Umschalten im Menü erscheint die Terrassen-Deko einen Moment später (sie wird im Hintergrund gebaut).
- **Leistung:** `--bench`, Deck-Profil auf dem PC (RTX 5090, daneben lief anderes): kein Unterschied über der Streuung
  (Median ±0,3 ms). Auf Deck und Telefon nicht gemessen.
- **Name:** die Spur aus dem Plan („Sterne“) heißt „Weihnachtssterne“, weil es „Sternchen“ schon gibt.
- **Dabei aufgefallen, nicht geändert:** das Fenster der Terrasse und das Glas ihrer Laterne leuchten am Abend und bei
  Nacht nicht warm, sondern blass (auch ohne Weihnachten).

## Nie von Hand getestet

- **Spielen mit der Hand überhaupt:** alle Runden, Turniere, Lochspiele, Übungen, Minigolf und der Spaziergang liefen nur
  als Computer-Demo. Gefühl des Schwungbalkens, Tempo der Menüs, Lesbarkeit im echten Spiel: ungeprüft.
- **Menüs mit dem Finger (Telefon):** Wischen in Listen, Tippen auf Zeilen und Pfeile (Aktion beim Loslassen),
  8-mm-Zeilen, Zurück-Kreis mit freiem Rand, Tippen auf Titel/Scorekarte/Anleitung: Logik per Sim-Prüfung (`touch`) und
  Screenshots mit `--touch` (2400x1080, 1280x720, mit Kerbe), aber nie mit einem echten Finger; die Schwelle (2,5 mm) und
  das zeilenweise Mitgehen der Liste sind Schätzungen. Am Telefon sieht man durch die größeren Zeilen weniger auf einmal
  (Hauptmenü: sechs von zehn, der Rest wird gewischt).
- **Gamepad:** Belegung steht im Code und auf der Steuerungsseite, aber kein Controller war angeschlossen. Vibration
  ungetestet.
- **Maus und Gamepad in den Menüs, Tastenbelegung ändern:** nur per Screenshot, Sim-Test und Code.
- **Echtes Telefon:** nur der Emulator (Software-GPU, ~1 Bild/s). Bildrate, Akku, Wärme, Ton, Kerben, arm64-Code:
  ungetestet.
- **Steam Deck:** das Linux-Paket 0.5.0 ist gebaut und in WSL geprüft (physics, settings, touch, rules, career), aber in
  dieser Runde nicht auf dem Deck gestartet.

## Bekannte Schwächen

- **Android-Emulator stürzt beim zweiten Lochaufbau ab (neu in 0.5):** der Emulator-Prozess selbst (SwiftShader, Exit
  139) beendet sich kurz nachdem ein Loch neu gebaut wird – beim Wechsel ins Minigolf, zurück ins Menü und vom Menü in
  eine Runde. Titel, Menüs und Minigolf laufen; das Spiel selbst meldet keinen Absturz, auf dem PC keine GL-Fehler
  (`EVERGREEN_GL_CHECK=1`). Die APK 0.4.0 kommt auf demselben Emulator in die Runde. Ob ein echtes Telefon betroffen ist,
  ist offen; deshalb gibt es von 0.5.0 auf Android keinen Abschlag-Screenshot. Details in `docs/PLATFORMS.md`.
- **Android-Emulator beendet sich (Exit 139) mit 0.5.0 (neu in 0.5, Ursache nicht gefunden):** der Emulator-Prozess
  (SwiftShader) stirbt nach etwa einer Minute Rendern, auch ohne Eingabe und ohne Lochwechsel (0.4.0 kommt in die Runde);
  das Spiel meldet keinen Absturz, auf dem PC keine GL-Fehler (`EVERGREEN_GL_CHECK=1`). Ohne die in 0.5 neue
  Vertex-Zusammenführung (`debug.ev.noidx 1`) hielt er einmal rund 7 Minuten (durch Titel, Menüs, Rundenstart bis zum
  Abschlag, Screenshot gemacht), einmal 3 Minuten, dann starb er genauso: die Zusammenführung ist nicht die Ursache. Vermutung: die Menge der Zeichenarbeit (Leck im GL-Übersetzer des
  Emulators oder im JIT von SwiftShader); ob ein echtes Telefon betroffen ist, ist offen. Was ausgeschlossen ist und was
  noch zu probieren bleibt: `docs/PLATFORMS.md`.
- **Android-Touch:** der Zurück-Kreis der Touch-Ebene überdeckt auf breiten Menüseiten (Spielen, Gemütlich spielen) den
  linken Rand; auf dem Titel liegt der OK-Kreis über „Zum Starten tippen“; die Menüs zeigen unten die Tastatur-Hinweise
  (Leertaste/Esc) auch am Telefon; die Liste der Spieleinstellungen lässt sich nicht mit dem Finger schieben (nur über
  die Pfeile der Touch-Ebene). Menüzeilen sind auf 6,4 Zoll nur etwa 5 mm hoch.
- **Schwungbalken-Weiten und Fahnenhilfen:** nur per Screenshot und Sim-Prüfung; die Skala gilt eben und ohne Wind.
- **Wasser vom Abschlag:** sehr ferne Teiche im Morgennebel (Silbersee 1) bleiben blass; der Wassertropfen hilft.
- **Wasserbänder und Baumformen:** nur per Screenshot und Sim (die unterste Nadelbaum-Etage trifft den Ball jetzt wie gezeichnet, nur per Sim geprüft).
- **Goldbuche, Heidekraut, Winterkleidung, Silhouetten:** nach Standbildern beurteilt, nicht von Hand gespielt; die
  Fäustlinge nie von nahem in der Bewegung angesehen.
- **Gesichter** der Figuren unterscheiden sich erst aus der Nähe.
- **Pause in der Runde:** die Überschrift „Pause“ berührt unten die Windanzeige; am Telefon liegt der Zurück-Kreis über
  der Lochinfo links oben.
- **Regen- und Tierklänge:** synthetisch bzw. aus dem lokalen Generator, nur offline gerendert und numerisch geprüft,
  nie mit Ohren gehört.
- **Steam-Titelbild** (Capsule) ist herbstlich getönt; ein grünerer Prompt liegt bereit (nicht gerechnet).

## Was automatisch geprüft ist (2026-12-18, Version 0.5.0)

- `ctest` (14 Reihen: physics holes settings critters rules touch career balance voices roll companions joys stickers
  minigolf) grün; `--shader-check` GLSL ES und Desktop je 13 Programme, 0 Fehler.
- `--soak --demo --demo-speed 8` (versteckt, ohne Ton), alle mit Exit 0 und ohne WARNING/ERROR im Log: je eine
  18-Loch-Runde auf allen acht Plätzen, Hot Seat 4 Spieler über 9 Loch (Überraschungen an), Turnier und Lochspiel über
  9 Loch bis zur Siegerehrung, Minigolf mit 2 und 4 Spielern (Winter, verschiedene Begleiter und Bälle), alle sechs
  Übungen, ein Zielspiel, der Spaziergang, eine 9-Loch-Runde im MSVC-Debug-Build.
- Linux (WSL): Build und physics settings touch rules career.
- Menüseiten DE/EN bei 1280x800 und 1280x720 (mit Stickerheft, Belohnungen, Pinnwand, Gemütlich spielen, Editor),
  Runden je Platz, Hauptmenü im Winter und am Abend, Minigolf, Mini-Ereignisse und Einloch-Momente angesehen.
- Android: APK 30,8 MiB, im eigenen Emulator Titel (Clubhaus), Menüs und Minigolf ohne Absturz des Spiels (siehe oben).

## Zu entscheiden

- Soll "Freischalten durch Spielen" für neue Spieler doch an sein (jetzt: aus, alles offen)?
- Steam: App-ID, Depots und Store-Seite sind nicht eingerichtet.
- Android: auf einem echten Telefon prüfen, ob 0.5.0 dort läuft (nur der Emulator ist bekannt betroffen); sonst die
  Profil-Schalter (`debug.ev.rp`) und die Zusammenführung (`debug.ev.noidx`) am Emulator weiter durchprobieren.
