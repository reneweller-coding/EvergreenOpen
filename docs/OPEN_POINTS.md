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
- **Tastenbelegung ändern:** gibt es nicht; die Steuerungsseite zeigt die Belegung nur an.
- **Hot Seat mit zwei gleichen Figuren:** der zweite Spieler bekommt automatisch das nächste Outfit; nur im Code und in
  der Demo geprüft, nicht im Menü durchgeklickt.
- **Echtes Telefon:** nur der Emulator (Software-GPU, ~1 Bild/s). Bildrate, Akku, Wärme, Ton, Kerben/Kameraausschnitte
  anderer Geräte, arm64-Code: ungetestet.
- **Steam Deck:** das Linux-Paket ist gebaut und in WSL geprüft, aber nicht auf dem Deck gestartet (nicht Aufgabe dieser
  Runde).

## Bekannte Schwächen

- **Wasser vom Abschlag** kaum zu sehen, wenn Bäume davor stehen (die Minikarte zeigt es).
- **Goldbuche:** Annäherungen wirken dunkel (niedrige Herbstsonne).
- **Gesichter** der Figuren unterscheiden sich erst aus der Nähe.
- **Eigenheiten der Figuren** (Jubel, Ärger, Gesten) nur an Standbildern beurteilt, nicht in Bewegung.
- **Kein Regengeräusch** (Regen ist zu sehen, aber nicht zu hören).
- **Steam-Titelbild** (Capsule) ist herbstlich getönt; ein grünerer Prompt liegt bereit in
  `G:/Tools/Games/Golf-art/work/art/flux/round2.json` (nicht gerechnet, die GPU war mit dem Ton beschäftigt).
- **Android:** Immersive-Modus und sicherer Bereich sind umgesetzt (Emulator gepr�ft). Offen: echtes Ger�t (Leistung, Ton), Aus-/Einschalten des Bildschirms, der Zur�ck-Kreis der Touch-Ebene �berdeckt auf breiten Men�seiten den linken Panelrand, die Wetter-Anzeige unter der Minikarte ber�hrt den Rand des Schlag-Knopfs.
- **Modell-Texturen:** raylib meldet beim Laden der Quaternius-Körper fehlende Haar-Texturen (`T_Hair_*_BaseColor.png`)
  und "No more than 2 texture coordinates"; harmlos (die Figuren sind eigene Körper), aber unschön im Log.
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
- Versionsnummer: die Pakete heißen `0.1.0`; es gibt noch keine Versionsquelle im Code.
- Steam: App-ID, Depots und Store-Seite sind nicht eingerichtet.
