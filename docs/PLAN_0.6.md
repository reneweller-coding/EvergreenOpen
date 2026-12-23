# Evergreen Open 0.6 – Plan

## Stand 0.6.0 (2026-12-23): was umgesetzt ist

| Punkt | Stand |
|---|---|
| A Weihnachtszeit | **erledigt:** automatisch 20. Dezember bis 6. Januar, Zeile *Weihnachtszeit* (Automatisch/An/Aus), `--xmas 0\|1`. |
| A Plätze und Clubhaus | **erledigt:** Schneemänner, Geschenke, Wimpel, Lichterketten an Brücken und Bäumen, geschmückte Tannen (Sterne sitzen jetzt auf den Spitzen); Terrasse mit Kranz, Lichterkette und Schneemann. |
| A Mützen, Bälle, Sticker | **erledigt:** Zipfelmützen für Figuren und Begleiter, Zuckerstange und Christbaumkugel, Spuren Weihnachtssterne und Schneeflocken, Stickerseite *Weihnachten*, Schneefall und Glöckchen beim Einlochen (nie gehört). |
| B Tagesrunde | **erledigt:** ein Loch je Tag aus dem Datum, Seite mit Bestwert und Serie. |
| B Geist | **anders gelöst:** gespeichert wird die Ballbahn, nicht die Eingabe (spielt überall gleich ab); nur ein Geist-Ball, keine Geist-Figur. |
| B Statistik, Medaillen | **erledigt:** je Platz und gesamt; Bronze/Silber/Gold am Pokalregal. |
| C Farbenblind-Modus | **erledigt:** Rot-Grün und Blau-Gelb, dazu Formen und Zeichen. |
| C Schriftgröße | **erledigt:** Normal/Groß/Sehr groß; am Touchscreen im HUD höchstens „Groß“. |
| C Linkshänder, Touch-Seite | **erledigt:** Figur und Schwung gespiegelt je Spieler, Schwungknopf links. |
| C Spielstand-Sicherung | **erledigt** und in dieser Runde im laufenden Programm über das Menü durchgespielt (`--script`). |
| D Abend und Nacht | **erledigt:** Tageszeit *Nacht*, Laternen, Glühball, Leuchtspur, Glühwürmchen. |
| D Fotoaufgaben | **erledigt:** zwölf Aufgaben mit Stickerseite. |
| D Tonabgleich | **erledigt**, nur gemessen (`docs/AUDIO.md`). |
| Integrationsrunde | **erledigt:** Zusammenspiel, bekannte Anzeigefehler, Prüfungen, Dauerläufe, Pakete 0.6.0. Offen bleibt, was in `OPEN_POINTS.md` steht (Hand, Ohr, Telefon, Deck). |

Stand: Version 0.5.1 (2026-12-18). Auf Wunsch des Nutzers (2026-12-23): Weihnachtsstimmung, Tagesrunde mit Geist,
Statistik und Medaillen, Barrierefreiheit, Fotoaufgaben, Abend und Nacht, Tonabgleich und Spielstand-Sicherung.
Nicht gewünscht: eine Notizfunktion fürs Selbstspielen.

Leitlinien wie immer: gemütlich und niedlich, klassische Plätze, kein Button-Mashing, alles offline, Testfenster
versteckt, nichts auf der GPU außer dem Spiel selbst.

## A. Weihnachten (Zweig `xmas`)
- Weihnachtszeit **automatisch 20. Dezember bis 6. Januar** (Systemdatum), einstellbar: Auto / An / Aus. Testschalter
  `--xmas 0|1`.
- Plätze und Clubhaus: Lichterketten an Clubhaus, Bäumen und Brücken (warm, leicht funkelnd, am Abend heller),
  Schneemänner und kleine Geschenke an Abschlägen, geschmückte Nadelbäume, Wimpel in Rot und Grün. Kein Kitsch, wenig
  Draw-Calls (instanziert, Profile beachten, Telefon bekommt weniger).
- Begleiter und Figuren tragen Zipfelmützen (Begleiter), Figuren Weihnachtsmützen als Kopfteil.
- Ball: Spur „Sterne“ und „Schneeflocken“, Ball „Zuckerstange“ und „Christbaumkugel“ (Sticker-Seite „Weihnachten“
  mit 6 Stickern; Belohnung nur kosmetisch). Einloch-Moment: kleiner Schneefall oder Glöckchen.
- Titel/Clubhaus-Terrasse im Weihnachtslook, dezent: Kranz an der Tür, Lichterkette, Schneemann im Garten.
- Musik und Ton: nichts Neues generieren, nur vorhandenes Material (kurzes Glöckchen darf aus dem lokalen
  Generator kommen; GPU-Karte-Regel beachten, ein Job zur Zeit).

## B. Tagesrunde, Geist, Statistik, Medaillen (Zweig `daily`)
- **Tagesrunde:** jeden Tag (lokales Datum) ein festes Loch: Platz, Loch, Wind, Wetter, Tageszeit aus dem Datum
  (deterministischer Zufall, kein Netz). Eine Seite „Tagesrunde“ im Menü (Gemütlich spielen oder Spielen), zeigt
  das heutige Loch, deine beste Wertung heute und die Serie (Tage in Folge). Drei Versuche sind nicht nötig:
  beliebig oft, die beste zählt.
- **Geist:** die beste Runde je Platz (und je Tagesloch) wird als Schlagfolge (Schläger, Zielpunkt, Kraft, Seed)
  gespeichert und beim Spielen als durchscheinender Geist-Ball mit Geist-Figur eingeblendet, nur wenn eingeschaltet
  (Option „Geist“). Aufgezeichnet wird die Eingabe, nicht das Bild; Wiedergabe über die Sim, damit Wind-Seeds stimmen.
- **Statistik:** je Platz und gesamt: gespielte Runden, bester Score, Fairways, Greens in Regulation, Putts je Loch,
  weitester Schlag, längster Putt, Birdies, Eagles, Hole-in-One. Seite „Statistik“ im Menü, DE/EN.
- **Medaillen:** je Platz Bronze/Silber/Gold nach Score zu Par (Schwierigkeit zählt); Anzeige im Trophäenregal und im
  Album, kein Freischaltzwang.
- Alles lokal im Spielstand; neue Schlüssel in `Config`, alte Spielstände laden weiter.

## C. Barrierefreiheit und Spielstand-Sicherung (Zweig `access`)
- **Farbenblind-Modus** (Auto aus, Optionen: Protanopie/Deuteranopie, Tritanopie): Hilfslinie, Spuren, Grün-Neigung
  (Slope-Karte), Wasser-/Rough-Hinweise, Schwungbalkenzonen und Punktefarben bekommen unterscheidbare Farben und
  zusätzlich Muster/Formen, wo Farbe allein trägt.
- **Schriftgröße** (Normal/Groß/Sehr groß) für HUD und Menüs, ohne dass Text abgeschnitten wird (Seiten prüfen,
  1280x720 und Telefon).
- **Linkshänder-Spiegelung:** Golfer spiegeln (Figur steht auf der anderen Seite, Schwung gespiegelt), Touch-Schwungleiste
  auf die andere Seite.
- **Spielstand-Sicherung:** Menü „Sichern“: einzelne Datei `evergreen-save-<datum>.evsave` (Einstellungen, Spielstand,
  Alben, Sticker, Statistik, Geister; nicht die Tastenbelegung dieses Geräts) im Ordner der Spieleinstellungen bzw.
  Dokumente exportieren; „Wiederherstellen“ liest sie ein (vorher Zustand als `.bak`). Versionierter Aufbau,
  Prüfsumme, alte und neue Dateien lesbar. Android: Ordner `Documents/EvergreenOpen` per Dateiname (kein SAF nötig,
  Pfad anzeigen). Sim-Suite `save`: Hin- und Rückweg, beschädigte Datei, alte Version.

## D. Abend und Nacht, Fotoaufgaben, Ton (Zweig `night`)
- **Abend und Nacht:** Abendrunde bekommt Glühwürmchen (Sommer/Herbst), Laternen entlang der Wege und am Clubhaus
  (weiches Licht, wenige Quads), leuchtender Ball (Leuchtspur im Dunkeln, „Glühball“ als Ballvariante), neue
  Tageszeit „Nacht“ (Mond, Sterne, kühle Töne) nur für die Abendrunde als dunklere Stufe, Lesbarkeit von Hilfslinie
  und Pin muss erhalten bleiben. Profile beachten (Telefon: weniger).
- **Fotoaufgaben:** im Fotomodus kleine Aufgaben, z. B. „Fotografiere den Dachs“, „Dein Begleiter auf dem Foto“,
  „Ein Foto im Schnee“, „Ein Foto am Abend“, „Ein Foto mit Brücke“. Eine Aufgabe zeigt der Fotomodus oben als kleine
  Karte, Erfüllung vergibt einen Sticker (Seite „Fotoaufgaben“ im Stickerheft, 12 Aufgaben). Erkennung über Szene
  (Tier im Bildfeld, Jahreszeit, Tageszeit, Objekt), nicht über Bildanalyse; Prüfung per Sim-Suite.
- **Tonabgleich:** Lautheit von Musik, Tiergeräuschen, Regen, Menüklicks und Stimmen messen (Python, ITU-ähnlich,
  Werkzeug `tools/audio_check.py` erweitern) und die Pegel im Mix (`Audio`-Gewichte) angleichen, so dass keine
  Gruppe laut herausfällt; Ergebnis in `docs/AUDIO.md` (Tabelle vorher/nachher). Kein Neugenerieren.

## Querschnitt
- Jede neue Seite DE/EN, auch bei 1280x720 und Telefon geprüft (`tools/shots_pages.ps1`).
- Neue Sim-Suiten in ctest, `ctest --preset msvc` bleibt grün, `--shader-check` ES und Desktop ohne Fehler.
- `docs/OPEN_POINTS.md` ehrlich nachführen, `README.md` kurz ergänzen.
- Version 0.6.0 setzt die Integration, nicht die Zweige.

## Reihenfolge
Vier Zweige parallel, ein Integrationslauf danach (Zusammenspiel, Dauerläufe auf allen Plätzen, Pakete, Deck).
