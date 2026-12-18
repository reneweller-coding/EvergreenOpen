# Offene Punkte

Ehrliche Liste nach der Integrations- und Qualitätsrunde (2026-12-11). Was hier steht, ist entweder **nur automatisch
geprüft** (Prüfungen ohne Fenster, Computer-Demos in versteckten Fenstern, Screenshots) oder **bekannt schwach**.
Niemand hat das Spiel bisher von Hand mit Tastatur, Gamepad oder Finger durchgespielt.

## Nie von Hand getestet

- **Spielen mit der Hand überhaupt:** alle Runden, Turniere, Lochspiele und Übungen liefen nur als Computer-Demo
  (`--soak`). Gefühl des Schwungbalkens, Tempo der Menüs, Lesbarkeit im echten Spiel: ungeprüft.
- **Gamepad:** Belegung steht im Code und auf der Steuerungsseite, aber kein Controller war angeschlossen.
  Vibration (Rumble) ist ungetestet.
- **Maus und Gamepad in den Menüs:** die Zeilen nehmen Klicks an (Hit-Test), aber nur per Screenshot und Code gelesen.
- **Tastenbelegung ändern:** die Steuerungsseite belegt Tasten und Pad-Knöpfe neu (Tausch bei Konflikt, Standard wiederherstellen,
  gespeichert in der Settings-Datei); nur per Screenshot und Sim-Test geprüft, das Drücken einer Taste in der Seite nie von Hand.
- **Hot Seat mit zwei gleichen Figuren:** der zweite Spieler bekommt automatisch das nächste Outfit; nur im Code und in
  der Demo geprüft, nicht im Menü durchgeklickt.
- **Echtes Telefon:** nur der Emulator (Software-GPU, ~1 Bild/s). Bildrate, Akku, Wärme, Ton, Kerben/Kameraausschnitte
  anderer Geräte, arm64-Code: ungetestet.
- **Steam Deck:** das Linux-Paket ist gebaut und in WSL geprüft, aber nicht auf dem Deck gestartet (nicht Aufgabe dieser
  Runde).

## Bekannte Schwächen

- **Schwungbalken-Weiten und Fahnenhilfen (neu):** die Meterskala, die Fahnenmarke, die Live-Zahl, das Ergebnis unter den
  Weiten, Leuchtturm, Randpfeil, Hilfslinie, Zielabweichung und die Taste F sind nur per Screenshot (1280x800, 1280x720,
  `--touch`) und Sim-Prüfung (Skala gegen geflogene Weite, Vorzeichen links/rechts) geprüft, nicht von Hand. Die Skala
  gilt eben und ohne Wind (wie die Vorschau); am Hang oder im Wind landet der Ball woanders. Auf Doglegs zeigt die
  Zielabweichung die geplante Linie (Auto-Zielen) weit links/rechts der Fahne. Mit Touch liegt der Randpfeil links
  zwischen den Schläger-Knöpfen; Alt-Einstellungen ohne die neuen Schlüssel behalten auf *schwer* Hilfslinie und
  Zielabweichung an. Der Fahnen-Knopf der Touch-Ebene und die neue Taste in der Steuerungsseite sind nie angetippt worden.
- **Wasser vom Abschlag:** Bäume in der Sichtlinie vom Abschlag zum Wasser nahe der Spiellinie sind ausgedünnt, die
  Zielkamera steht höher, wo sie das Wasser sonst nicht sähe, und ein heller Uferstreifen zeichnet die Ufer nahe der
  Spiellinie (Heidekamp 3, Silbersee 1 und 5, Kirschgarten 2, Lindenhain 2 per Screenshot geprüft). Sehr ferne Teiche im
  Morgennebel (Silbersee 1) bleiben blass; der Wassertropfen hilft dort weiter.
- **Wasserbänder und Baumformen (neu):** Rebenhang-Fluss und Dünenkamm-Meer sind durchgehende Bänder mit einer Höhe;
  Bäume treffen den Ball, wie sie gezeichnet sind (Physik-Prüfung je Form). Nur per Screenshot und Sim geprüft; die
  untersten Nadelbaum-Etagen (unter 18 % der Höhe) sind gezeichnet, treffen den Ball aber nicht (wie bisher).
- **Goldbuche:** Annäherungen sind heller und wärmer (mehr Himmels-/Bodenlicht, wärmeres Fairway); in der Abendrunde
  hebt die Dämmerung dort das Himmelslicht (bis +30 %) und nimmt dem Bodenlicht das Orange, die Goldene Stunde wärmt
  dort nur halb so stark. Nach Standbildern der Löcher 1, 5, 9, 14, 18 beurteilt, nicht von Hand gespielt.
- **Heidekraut (neu):** weiche Büschel aus Blütenrispen statt Polster, im Winter bereift; nur per Screenshot geprüft.
- **Winterkleidung (neu):** Mütze oder Ohrenschützer, Schal, Fäustlinge, lange Ärmel und Strumpfhosen automatisch im
  Winter, leichte Jacke statt Polo im Herbst; nur per Screenshot (Aufstellung aller Figuren, Spielkamera) geprüft. Die
  Fäustlinge greifen den Schläger wie die Hand (nicht von nahem in der Bewegung angesehen).
- **Gesichter** der Figuren unterscheiden sich erst aus der Nähe.
- **Eigenheiten der Figuren** (Gewohnheit, Jubel, Ärger) jetzt als Bildreihen (alle 0,1 s) gesehen, aber nur bei ca. 200 px Figurenhöhe:
  keine klaren Fehler gefunden, nichts geändert. Kleinigkeit: Selmas Siegerpose führt die Hand kurz vor dem Gesicht vorbei.
- **Regengeräusch:** synthetisch (Prasseln folgt dem Schauer, Tropfen danach, leisere Vögel, Nieselregen, böigerer Wind bei Brise);
  nur offline gerendert und numerisch geprüft (`--audio-test amb_rain`), nie mit Ohren gehört, Lautstärke gegen den Wind ungeprüft.
- **Steam-Titelbild** (Capsule) ist herbstlich getönt; ein grünerer Prompt liegt bereit in
  `G:/Tools/Games/Golf-art/work/art/flux/round2.json` (nicht gerechnet, die GPU war mit dem Ton beschäftigt).
- **Android:** Immersive-Modus und sicherer Bereich sind umgesetzt (im Emulator geprüft). Offen: echtes Gerät
  (Leistung, Ton, Touch mit Fingern), Aus- und Einschalten des Bildschirms (der Emulator stürzte beim Test ab,
  Ursache unbekannt), der Zurück-Kreis der Touch-Ebene überdeckt auf breiten Menüseiten den linken Rand, die
  Wetteranzeige berührt den Schlagknopf, Menüzeilen sind auf 6,4 Zoll nur etwa 5 mm hoch, `versionName` im
  Manifest steht noch auf 0.1.0.
- **Tiere im Album:** Funde vor dieser Version zählen (aus dem Zähler `critter:<id>`), das Album zeigt sie; die Toast-
  Meldung "Neu im Album" kommt für Tiere nicht zusätzlich (sie haben ihre eigene "Entdeckt: …").

## Was automatisch geprüft ist (2026-12-11)

- `--soak --demo-speed 8` (versteckt, ohne Ton): je eine 18-Loch-Runde auf allen sechs Plätzen, Hot Seat 2 und 4
  Spieler über 9 Loch, Turnier und Lochspiel über 9 Loch bis zur Siegerehrung, alle sechs Übungen – alle mit Exit-Code
  0, kein Hänger, keine Fehler im Log. Eine 9-Loch-Runde lief zusätzlich im MSVC-Debug-Build (Iterator-Prüfungen).
- `ctest` (physics holes settings critters rules touch career balance), `--shader-check` GLSL ES und Desktop.
- Linux (WSL): Build, `physics settings touch rules career`.
- Menüseiten DE/EN bei 1280x800 (Stichproben bei 1280x720) und Runden-Screenshots je Platz angesehen.

## Zu entscheiden

- Soll "Freischalten durch Spielen" für neue Spieler doch an sein (jetzt: aus, alles offen)? Die Tour meldet ihre
  Freischaltungen weiterhin.
- Android: `versionName` im Manifest steht noch auf `0.1.0` (Versionsquelle ist sonst `CMakeLists.txt`, jetzt 0.2.0).
- Steam: App-ID, Depots und Store-Seite sind nicht eingerichtet.
