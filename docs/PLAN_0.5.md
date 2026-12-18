# Evergreen Open 0.5 – Plan

Stand: Version 0.4.0 (acht Plätze, Figuren-Editor, Jahreszeiten, Abendrunde, Tiere, Musik und Stimmen).

## Stand 0.5.0 (2026-12-18): was umgesetzt ist

| Punkt | Stand |
|---|---|
| 1A Caddie-Tiere | **erledigt:** Dackel, Dachs, Fuchswelpe, Igel, Ente, Lamm je Figur; Fahne halten, Sitzen beim Ball im Rough, Wind schnuppern, Schütteln nach Regen, Freude/Trost, Streicheln (H / LT / Tippen), Tipp auf „leicht“. *Apportieren aus dem Rough* ist zu „setzt sich zum Ball“ geworden (der Ball wird nie berührt). |
| 1B Clubhaus als Zuhause | **erledigt:** Terrasse als Hauptmenü in Jahreszeit und Tageszeit der letzten Runde, Trophäenregal, Pinnwand mit Zetteln und Fotos, Katze, Spatzen, Kaminrauch, winkende Figuren (im Winter warm angezogen). |
| 1C Stickerheft | **erledigt:** Seiten je Platz und drei Moment-Seiten, Einklebe-Effekt mit Geräusch, Belohnungen (Outfit-Teile, Ballfarben und Spuren über `stickerPageComplete()`, Rahmen, Wimpel, Wetterfahne). |
| 1D Bälle, Spuren, kleine Freuden | **erledigt:** neun Bälle, sieben Spuren, Einloch-Moment je Platz, Eichhörnchen/Ente/Maulwurf/Schmetterling (abschaltbar). |
| 1E Gemütliche Modi | **erledigt:** Spaziergang, Minigolf mit 9 Bahnen (Welle, Brücke, Schnecke, Tunnel, Slalom, Rampe, Bande, Teich, Windmühle) für 1–4, Zielspiele je Platz und Nearest to the Pin. |
| 1F Fotomodus mit Rahmen | **erledigt:** Filter, Rahmen (Polaroid, Postkarte, vergoldet, Sticker), Pose mit Begleiter, Bilder an der Pinnwand; seit der Durchsicht auch im Spaziergang und im Minigolf (mit Pause-Menü-Zeile für Touch). |
| 2.1 Wasserbänder | **erledigt** (Rebenhang-Fluss mit Lastkahn, Dünenkamm-Meer). |
| 2.2 Bäume wie gezeichnet | **erledigt.** |
| 2.3 Heidekraut | **erledigt.** |
| 2.4 Teiche vom Abschlag | **erledigt** (Uferstreifen, höhere Zielkamera, ausgedünnte Bäume). |
| 2.5 Goldbuche | **erledigt** (nach Standbildern). |
| 2.6 Figuren aus der Ferne, Winterkleidung | **erledigt.** |
| 2.7 Erfolgsmeldungen beim Zielen | aus 0.4 (Meldungen weichen nach links aus); keine neue Überlappung gefunden, nicht weiter bearbeitet. |
| 2.8 Touch | **offen:** Menüzeilen am Telefon weiter ~5 mm, Zurück-Kreis über breiten Seiten (siehe `OPEN_POINTS.md`). |
| 2.9 Regen- und Tierklänge | **erledigt** (lokaler Generator, abgemischt; nie mit Ohren gehört). |
| 2.10 Rebenhang-Musik | **erledigt** (dritter Take, 137 s). |
| 3.1 Steam Deck „hoch“ | **erledigt:** 95 % 8,5 ms auf Lindenhain 2 (war 15,2 ms). |
| 3.2 Startzeit | **erledigt:** Deck 1,4 s, Windows 0,9 s bis zum Titel. |
| 3.3 Android | **teilweise:** Profile nach Gerät, 30/60-Schalter, APK 30,8 MiB; im Emulator stürzt der Emulator beim zweiten Lochaufbau ab (offen). |
| 3.4 Paketgröße | **erledigt** (Quaternius-Texturen entfernt, Clip-Bibliotheken gekürzt). |
| Durchsicht (Welle 3) | **erledigt** mit dieser Runde: Zusammenspiel der Zweige geprüft und behoben, alle Prüfungen und Dauerläufe, Bildreihen, Pakete 0.5.0. Deck-Messung und echtes Telefon nicht in dieser Runde. |
Ziel von 0.5: mehr **Niedliches und Gemütliches** zwischen den Schlägen, dazu die bekannten Schwächen aus
`OPEN_POINTS.md` beheben und das Steam Deck auf „hoch“ flüssig bekommen. Keine Fantasiewelten, kein Button-Mashing.

## 1. Niedliche Erweiterungen

### A. Caddie-Tiere
Der Dackel bekommt Gesellschaft: **wählbarer Begleiter** je Spieler – Dackel, Dachs, Fuchswelpe, Igel, Ente, Schaf
(neue im Album freispielbar). Jeder mit eigener Art zu laufen, zu sitzen, sich zu freuen und zu trösten.

- **Kleine Aufgaben:** hält die Fahne beim Putten (zieht sie rechtzeitig), apportiert den Ball aus leichtem Rough
  zurück zur Tasche, zeigt mit der Schnauze in Windrichtung, schüttelt sich nach Regen.
- **Streicheln:** zwischen den Schlägen eine Taste – der Begleiter freut sich (kein Spielvorteil, nur Herz).
- **Tipps:** auf „leicht“ bellt/quakt er einmal, wenn Schläger oder Richtung deutlich danebenliegen.

### B. Clubhaus als Zuhause
Statt nur Menü ein **kleines begehbares Bild**: das Clubhaus mit Terrasse als Hauptmenü-Kulisse.

- **Trophäenregal:** Pokale der Tour und der Turniere, die goldene Ballspur, Album-Belohnungen stehen sichtbar da.
- **Pinnwand:** Rekorde, Tagesaufgabe, letzte Runde als Zettel; Fotos aus dem Fotomodus als Polaroids.
- **Leben:** die Katze auf der Bank, Spatzen am Vogelhaus, Rauch aus dem Kamin, Jahreszeit und Tageszeit wie zuletzt
  gespielt; die eigenen Figuren und Rivalen sitzen auf der Terrasse und winken.

### C. Sammelheft mit Stickern
Das Album wird zum **Stickerheft**: Tiere, Plätze, besondere Schläge (erstes Birdie, Chip-in, Regenbogen gesehen,
Schneerunde, Abendrunde bis zu den Sternen) als gezeichnete Sticker mit kleinem Einklebe-Effekt und Geräusch.
Seiten je Platz; volle Seiten geben Outfit-Teile, Ballfarben und Begleiter.

### D. Bälle, Spuren und kleine Freuden
- **Ballauswahl:** Farben und Muster (Marienkäfer, Erdbeere, Tennisball-Look, Schneeball im Winter), Spuren
  (Blüten, Blätter, Sternchen, Seifenblasen) – nur Optik.
- **Einloch-Momente:** je nach Platz springt ein Frosch, flattern Spatzen auf, läutet das Dorf, fällt Laub.
- **Mini-Ereignisse:** ein Eichhörnchen klaut bei langem Zögern den Ball vom Tee und legt ihn verlegen zurück;
  eine Ente watschelt übers Grün und wartet höflich; ein Maulwurfshügel entsteht neben einem verpassten Putt.
  Selten, kurz, nie ballbeeinflussend, abschaltbar.

### E. Gemütliche Modi
- **Spaziergang:** ein Platz ohne Zählen – frei herumlaufen (Figur mit Stick steuern), Tiere beobachten, fotografieren,
  Picknickplätze finden; Bälle schlagen, wo man mag.
- **Minigolf im Clubgarten:** 9 kurze Putt-Bahnen aus Holz und Hecken (klassisch: Brücke, Welle, Schnecke, Mühle),
  nur mit Putter und dem vorhandenen Schwungbalken; Hot-Seat für 1–4.
- **Zielspiele:** Nearest-to-the-Pin-Reihe und „Triff den Heuballen/Strandkorb/Weinfass“ je Platz, als schnelle
  Runde für zwischendurch.

### F. Fotomodus mit Rahmen
Filter (warm, Pastell, Abend), Rahmen (Polaroid, Postkarte „Grüße vom Silbersee“), Figur und Begleiter posieren
auf Knopfdruck, Tiere schauen in die Kamera. Bilder landen an der Clubhaus-Pinnwand.

## 2. Verbesserungen an Bestehendem

1. **Wasser als echte Flüsse und Seen:** Rebenhang-Fluss und Dünenkamm-Meer sind Ketten aus Teichen mit Stufen.
   Neue Wasserform „Band“ im Gelände (durchgehende Uferlinie, eine Höhe, sanfte Strömung), Lastkahn fährt.
2. **Bäume, wie der Ball sie trifft:** Pappeln und Weiden zeichnen und kollidieren gleich (heute schmaler gezeichnet).
3. **Heidekraut:** Polster als weiche Büschel statt „Steinen“, im Winter bereift statt dunkel.
4. **Moor- und Gartenteiche vom Abschlag sichtbar:** Uferzone und Kamera weiter anheben, wo der Wasserhinweis
   heute nur per Tropfen hilft.
5. **Goldbuche:** Annäherungen im Abendlicht ein letztes Mal im Spiel beurteilen und nachziehen.
6. **Figuren aus der Ferne unterscheidbar:** kräftigere Silhouetten-Merkmale (Mützenformen, Schals, Taschenfarben),
   Winter-Outfits automatisch bei Schnee (Schal, Handschuhe, Mütze).
7. **Erfolgsmeldungen** weichen beim Zielen der Zielanzeige aus (letzte bekannte Überlappung).
8. **Touch:** restliche Berührungen bei 1280×800 beheben, Menüzeilen auf Telefonen höher (≥ 7 mm).
9. **Regen- und Tierklänge:** Schaf, Rabe, Kirchenglocke und Regen gegen aufgenommene Betten aus dem lokalen
   Generator prüfen und abmischen (über die GPU-Karte).
10. **Rebenhang-Musik** ist mit 77 s die kürzeste Schleife: dritten Take anhängen.

## 3. Optimierungen

1. **Steam Deck „hoch“ flüssig:** Ziel 95 %-Bildzeit unter 16 ms auf Teich-Löchern (heute ~22 ms).
   Spiegelung in Viertelauflösung und nur jeden zweiten Frame, Schattenkarte 2048 auf dem Deck, Rebzeilen und
   Heidepolster stärker instanziert, Baum-LODs früher. Messen mit `--bench` auf dem Deck vor und nach.
2. **Startzeit:** Tiere und Figuren beim Laden des Lochs im Hintergrund aufbauen; Ziel unter 2 s bis zum Titel.
3. **Android:** Texturen und Schattenkarte nach Gerätespeicher wählen, 30/60-fps-Schalter, APK unter 40 MB halten.
4. **Speicher und Paketgröße:** unbenutzte Quaternius-Texturen entfernen (die Körper liefern nur Skelett und Clips).

## 4. Umsetzung mit Opus 5.5

Wie bisher: jeder Agent im eigenen Git-Worktree und Zweig, Zusammenführung zentral auf `master`, Tests versteckt
und einzeln, GPU-Arbeit nur über `gpu_card.py` mit niedriger Priorität. Alle Agenten **Opus 5.5**.

| Welle | Agent | Aufgabe | Dateibereich |
|---|---|---|---|
| 1 | Begleiter | A: Caddie-Tiere, Aufgaben, Streicheln, Tipps | Critters, Critter_Caddie (neu), kleine Haken in Game |
| 1 | Wasser & Gelände | 2.1, 2.2, 2.4: Wasserbänder, Baumkollision, Teichsicht | Terrain, Scenery, Ball (Bäume), Holes_Rebenhang/Duenenkamm |
| 1 | Leistung | 3.1–3.4: Deck-Profil, Startzeit, Android-Stufen | Renderer, Shaders, Platform, main |
| 1 | Klang | 2.9, 2.10 und Klänge für A–E | Audio, Ambience, Music, tools |
| 2 | Clubhaus & Sticker | B, C, F: Clubhaus-Szene, Stickerheft, Fotomodus-Rahmen | Menu, Album, Showcase (Foto), neue Dateien |
| 2 | Kleine Freuden | D: Bälle, Spuren, Einloch-Momente, Mini-Ereignisse | Effects, Critters (Ereignisse), Config |
| 2 | Figuren & Heide | 2.3, 2.5, 2.6: Heidekraut, Goldbuche, Silhouetten, Winter-Outfits | Scenery (Heide), Outfit, Characters |
| 3 | Gemütliche Modi | E: Spaziergang, Minigolf (9 Bahnen), Zielspiele | neue Dateien, Round/Events, Holes_Minigolf (neu) |
| 3 | Durchsicht | 2.7, 2.8, alle Prüfungen, Dauerläufe, Deck-Messung, APK im Emulator, README/OPEN_POINTS | übergreifend |

**Reihenfolge der Wichtigkeit**, falls das Budget knapp wird: Leistung auf dem Deck → Begleiter → Wasserbänder →
Clubhaus und Sticker → kleine Freuden → Minigolf → Spaziergang → Rest.

**Fertig heißt** je Agent: baut, alle Testreihen grün (neue Prüfungen für neue Regeln, etwa Minigolf-Bahnen spielbar,
Begleiter nie auf der Spiellinie, Wasserband ohne Stufen), Shader in beiden Varianten, Bildreihen aus der Nähe
angesehen (Animationen!), ein Dauerlauf mit Exit 0.

**Schätzung:** neun Opus-Agenten, zusammen etwa 20–25 Prozentpunkte des Wochenvolumens, verteilt auf drei Wellen.

## 5. Braucht dich

- Welche Begleiter-Tiere sollen es sein (Vorschlag oben), und soll der Dackel der Standard bleiben?
- Minigolf: eher klassisch-schlicht (Holz, Hecken) oder verspielter (Windmühle, Looping)?
- Nach wie vor: Spielen von Hand und Anhören – besonders die neuen Tierklänge und das Streicheln.
