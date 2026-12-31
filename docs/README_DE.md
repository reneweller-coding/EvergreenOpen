# Evergreen Open (ausführlich, auf Deutsch)

[English readme](../README.md)

Ein gemütliches, niedliches Arcade-Golfspiel: Drei-Klick-Schwung, acht Plätze in warmen Landschaften, runde
Spielzeugfiguren mit eigenen Outfits, Begleiter-Tiere, Tiere am Wegesrand, Wetter und Jahreszeiten, Turniere, Training,
Minigolf und Spaziergänge. C++20 mit raylib 5.5, für Windows, Linux/Steam Deck und Android. Version 0.9.1. Der Plan steht
in `docs/PLAN.md` und `docs/PLAN_0.5.md` bis `docs/PLAN_0.8.md`, der Aufbau des Codes in `docs/ARCHITECTURE.md`, die Plattformen in
`docs/PLATFORMS.md`, offene Punkte in `docs/OPEN_POINTS.md`.

## Spielen

| Modus | Was |
|---|---|
| Spielen | freie Runde: Platz, 3 Loch / vordere 9 / hintere 9 / 18, 1–4 Spieler reihum an einem Gerät (Hot Seat), Figur und Outfit je Spieler, Schwierigkeit, Tageszeit, Jahreszeit, Wetter, Übungsrunde; mit der **Spielart** auch gemeinsam im Team |
| Turnier | Zählspiel gegen ein Feld von Computergolfern mit Zwischenstand; Lochspiel 1 gegen 1 gegen einen Rivalen; die **Evergreen Tour** (eine Saison über alle acht Plätze mit Punkten und Siegerehrung) |
| Training | Driving Range, Putten, Annäherung, Longest Drive, Nearest to the Pin, Tagesrunde |
| Gemütlich spielen | die **Tagesrunde** (jeden Tag ein anderes Loch), **Minigolf im Clubgarten** (9 Bahnen, 1–4 Spieler), **Spaziergang** über einen Platz ohne Zählen, **Zielspiele** je Platz (Heuballen, Strandkorb, Weinfass …) und Nearest to the Pin |
| Figuren | acht Figuren, links/rechts wechselt das Outfit, Bestätigen wählt die Figur; dazu bis zu vier **eigene Figuren** (*+ Eigene Figur gestalten*) |
| Stickerheft & Statistik | das **Stickerheft** (je Platz eine Seite Tiere, die Seiten besonderer Momente, die Belohnungen), Erfolge, Rekorde und Statistik |
| Pinnwand | die Zettel und Fotos der Clubhaus-Pinnwand aus der Nähe |
| Terrasse einrichten | Möbel, Blumen, Lampen und Körbchen auf die Clubhaus-Terrasse stellen; dazu die Seite *Begleiter & Kunststücke* |

Die acht Plätze: **Lindenhain** (Parklandschaft), **Silbersee** (Seen und Nadelwald), **Dünenkamm** (Links an der
Küste), **Goldbuche** (Herbstwald), **Almwiese** (Berge), **Kirschgarten** (Obstgarten im Frühling), **Heidekamp**
(Heide mit Schafen), **Rebenhang** (Weinberg am Fluss) – je 18 Löcher.

## Neu in 0.9

- **Grafik automatisch:** Beim ersten Start wählt das Spiel eine Stufe passend zum Grafikchip. Läuft es zu langsam, stellt es sich
  zum nächsten Loch eine Stufe zurück und sagt das auch. *Optionen → Anzeige & Sprache → Grafik* wählt fest; wer schon eine Stufe
  hatte, behält sie.
- **Niedrig und mittel sparen jetzt wirklich:** Die Landschaft wird gröber gezeichnet, Schrift und Anzeige bleiben scharf. Auf dem
  Deck in Full HD braucht *niedrig* noch 4,4 statt 9,3 ms je Bild.
- **Laptops mit zwei Grafikchips:** das Spiel bittet um den schnelleren.
- **Wenn etwas schiefgeht:** `evergreen.log` im Ordner des Spielstands beschreibt den letzten Lauf, nach einem Absturz bleibt
  `crash.log` liegen, und der nächste Start weist darauf hin. Verschickt wird nichts. Fehlt OpenGL 3.3, sagt das jetzt eine Meldung.
- **Optionen → Über das Spiel:** Version, Mitwirkende und alle Lizenzen im Wortlaut.
- **LIESMICH.txt / README.txt** für Spieler in den Paketen.
- **Kamera am Grün:** schaut nie steiler als 24° nach unten und zeigt Ball und Loch zusammen (vorher bis 43°).
- **Touch:** Figur und Golftasche stehen frei neben den Knöpfen, auch gespiegelt und in der ausführlichen Anzeige.
- **Anzeige:** Schriftbänder wie „Birdie!“ weichen der Fahne aus, das Kraftschild hält bei kurzen Putts Abstand zur Fahne.
- **Heller Ball auf hellem Gras:** ein feiner dunkler Saum, solange er rollt oder liegt.
- **Sprache (0.9.1):** Beim ersten Start spricht das Spiel die Sprache des Systems, Deutsch oder sonst Englisch.
- **Zeitlupe am Loch (0.9.1):** ein Moment von höchstens 2,4 Sekunden; vorher blieb sie an, bis ein langsam ausrollender Ball lag, bis zu
  zwölf Sekunden lang.
- **Lizenz (0.9.1):** Das Spiel ist freie Software unter der AGPL-3.0; `LICENSE` und `docs/CREDITS.txt` liegen den Paketen bei.

## Neu in 0.8

### Freies Bild

- **Schlanke Anzeige:** Die großen Tafeln sind weg. Unten steht ein einziger Streifen mit Schläger, Lage und Kraftbalken, oben eine
  kleine Zeile zum Loch, der Wind mit der Zielabweichung und die Karte. Was etwas zu sagen hat (Spielstand, Übung, Entdeckung,
  Gruß eines Rivalen), steht als kleiner Zettel links unter der Lochzeile und geht wieder. Die Fahne mit ihrer
  Entfernung, die Meter am Balken und die Farben des Gefälles bleiben so deutlich wie bisher.
- **Figur und Ball sind ganz im Bild,** auch zwischen Bäumen; ein heller Ring zeigt den Ball, wenn der Schläger davor steht.
- **Kameras nach dem Schlag** suchen sich einen Platz, von dem man den Ball bis zum Liegenbleiben sieht, und steigen höher, wenn
  doch etwas davor gerät.
- **Touch neu geordnet:** Schwungknopf rechts, Schläger und Ball links, dazwischen freie Sicht. Der Finger auf dem kleinen Ball öffnet
  das Spin-Feld, ein Tipp auf die Karte vergrößert sie. *Optionen → Barrierefreiheit → Schwungknopf* tauscht die Seiten.
- **Lesbar auf 7 Zoll und auf dem Telefon:** keine Schrift im Spiel ist mehr kleiner als 18 Punkte bei 800 Zeilen.
- Wer die Tafeln mag: *Optionen → Anzeige & Sprache → Anzeige: Ausführlich*.

### Neues Gras auf allen acht Plätzen

- **Man sieht jetzt, wo man liegt:** Fairway, Semirough, Rough, Grün, Sand und Waldboden haben eigene Farben, Höhen und
  klare Kanten, auch weit vorn auf der Bahn. Im Rough stehen echte Halme, die sich in den Böen neigen.
- **Jeder Platz hat seinen Bewuchs:** Tau und Schilfgras am Silbersee, Strandhafer mit Sand dazwischen am Dünenkamm, Laub im Gras
  der Goldbuche, die Blumenwiese auf der Almwiese, Blütenblätter im Kirschgarten, Heidekraut in Heidekamp, trockenes Gras
  zwischen den Terrassen am Rebenhang.
- **Jahreszeiten:** frisches Grün im Frühling, Stroh und Laub im Herbst, im Winter Schnee im Rough und Reif auf dem
  Gemähten. Nachts leuchten die Laternen ins Gras.
- **Der Ball bleibt zu finden:** er liegt in einer kleinen Mulde, die zur Kamera hin offen ist; ringsum liegen weder
  Blüten noch Blätter.
- *Grafik: niedrig* und Telefone zeigen den neuen Boden ohne Halme.

### Neue Bäume, eigenes Licht für jeden Platz

- **Kronen aus Laub statt Kugeln:** Laubbäume, Birken, Tannen, Kiefern, Pappeln, Weiden, Wacholder, Obst- und Kirschbäume,
  Reben, Hecken und Büsche, auf allen acht Plätzen und in jeder Jahreszeit: blühend im Frühling, bunt im Herbst, kahl und
  verschneit im Winter. Fallende Blätter haben die Farbe der Krone, aus der sie kommen. Der Ball trifft dieselben Kronen
  wie bisher.
- **Jeder Platz hat seine Stimmung:** Lindenhain warmer Nachmittag, Silbersee klarer Morgen, Dünenkamm helles Seelicht,
  Goldbuche goldener Abend unter blauem Himmel, Almwiese klarer Mittag, Kirschgarten zartrosa Morgen, Heidekamp violettes Spätlicht,
  Rebenhang Honiglicht über blauem Tal. Dazu weiche Schatten am Boden, Sonnenstrahlen durch die Wipfel und Haufenwolken.
- Die Grafikstufe *niedrig* und Telefone behalten die einfachen Bäume von 0.7 und deren Aufwand; die Stimmungen haben auch sie.

### Schlaggefühl, Schwung mit Stick oder Finger, Lieblingsschläge

- **Ein perfekter Treffer ist sofort zu spüren:** der Moment des Treffens steht für ein paar Bilder still, die Kamera gibt um ein
  Haar nach, unter dem Klang des Schlägers liegen ein satter Schlag und ein helles Knacken, Funken fliegen, das Gamepad
  soll antworten (Vibration unter Windows und Linux, noch an keinem Controller ausprobiert). Gute Treffer haben etwas davon;
  ein *dünner* (zu spät) klackt hart, ein *fetter* (zu früh) dumpft und wirft Gras.
  Das Einlochen hat sein eigenes kleines Leuchten. *Optionen → Steuerung → Schlagwirkung*: voll, sanft (nichts hält an, alles
  leiser) oder aus (wie bisher). Auf den Ball, den Wind und den Balken hat das keinen Einfluss.
- **Schwung durch Ziehen** (*Optionen → Steuerung → Schwung*; die drei Klicks bleiben die Voreinstellung): den rechten Stick, den
  Finger auf dem Schwung-Knopf oder die Maus mit gehaltener linker Taste zurückziehen, bis die Marke auf dem Balken stimmt, und ruhig
  nach vorn durchschwingen. Wie weit zurück bestimmt die Kraft, nicht wie schnell; gleichmäßig und gerade ist genau, hastig
  zieht nach links, zaghaft nach rechts. Langsam zurückführen bricht ab. Danach steht da, wie Tempo und Linie waren. Beim Putten
  geht es genauso. *Ziehen mit links* tauscht die Sticks.
- **Lieblingsschläge:** drei gute Treffer füllen den eigenen Schlag der Figur (der Stern neben dem Schläger), dann gilt
  er für einen Schlag, mit ehrlicher Vorschau:

  | Figur | Schlag | |
  |---|---|---|
  | Ole | Der flache Lange | bleibt unter dem Wind und rollt lange aus |
  | Tilda | Der Stopper | kommt steil herunter und bleibt auf dem Grün liegen |
  | Hinnerk | Der sichere Gerade | verzeiht fast alles, etwas kürzer |
  | Mats | Der Zauber-Lob | steil hoch und weich aufs Grün (bis etwa 45 m) |
  | Frieda | Der ruhige Putt | zeigt die ganze Linie, verzeiht eine unruhige Hand |
  | Juna | Der Bogen | um Bäume herum, links oder rechts, und zurück aufs Ziel |
  | Bruno | Der weite Drive | vom Abschlag ein gutes Stück weiter, das Fenster ist schmaler |
  | Selma | Der Windleser | rechnet den Seitenwind ein |

  Eigene Figuren wählen ihren im Editor. Auch Rivalen spielen ihren, aber selten. Er gilt überall wie der Power-Schlag, auch in
  Tagesrunde, Wochenpokal und Turnier. Zehn Stück öffnen die Ballspur *Seidenband*.

### Meisterlöcher

Jeder Platz hat jetzt **ein Meisterloch**, an dem man sich am Abschlag (oder vor dem Grün) entscheidet: sicher außen herum
oder mutig direkt. Der Überflug und die Karte zeigen beide Wege (sicher blau gestrichelt, mutig orange), am Abschlag
steht eine Tafel, und beim ersten Mal sagt ein Satz, worum es geht.

| Platz | Loch | Name | Die Entscheidung |
|---|---|---|---|
| Lindenhain | 11, Par 4 | **Tempelteich** | außen um die Teichwiese oder über das Wasser gleich aufs Grün |
| Silbersee | 10, Par 4 | **Silberkap** | am Ufer entlang oder ein Stück See abkürzen |
| Dünenkamm | 4, Par 5 | **Kuttertal** | die breite Bahn hinter den Dünen oder das schmale Tal am Strand |
| Goldbuche | 10, Par 4 | **Burgblick** | hoch über dem Tal: um die Buchen herum oder über ihre Wipfel |
| Almwiese | 8, Par 5 | **Kapellenbach** | vor dem Bach ablegen oder mit dem zweiten Schlag drüber |
| Kirschgarten | 16, Par 3 | **Schwanenhals** | rechts auf den Rasen oder aufs Grün auf der Halbinsel |
| Heidekamp | 13, Par 4 | **Mühlengabel** | die geteilte Bahn: rechts an der Mühle vorbei oder links übers Moorwasser |
| Rebenhang | 9, Par 4 | **Drei Terrassen** | unten breit oder hinauf auf die mittlere Terrasse |

Mutig lohnt sich für gute Spieler und schwankt mehr; wer noch übt, kommt außen herum genauso gut oder besser ans Ziel. Wer den mutigen
Weg schafft (über das Hindernis und im Spiel geblieben), findet den Sticker des Lochs; die volle Seite *Meisterlöcher*
bringt die **Meisterplakette** fürs Regal und den Ball **Meistergold**. Für den Sticker-Rahmen des ganzen Hefts zählt sie nicht.

Bestwerte bleiben, auch auf diesen acht Löchern; dort läuft ein Geist von früher nicht mit, weil der Boden ein anderer ist.
Alle anderen 136 Löcher sind unverändert.

### Zuschauer und die Freunde auf der Tour

In Turnieren und Lochspielen stehen an den letzten Löchern **Zuschauer**, die meisten am letzten Grün: kleine
Spielzeugleute mit Fähnchen, Teebechern, Picknickdecke und manchmal einem Hund. Sie schauen dem Ball nach, halten beim
Schwung still, klatschen, halten den Atem an und seufzen mit. Bei Regen kommen sie mit Schirm, im Winter mit Mütze und
Schal, abends mit Laterne. Sie stehen nie auf der Spiellinie; einen Ball, der zu ihnen fliegt, hält das Seil weich auf, und
wer direkt an ihnen liegt, bekommt einen freien Drop. Der Applaus kommt von dort, wo sie stehen. *Optionen → Anzeige & Sprache → Zuschauer*:
Turniere, Immer (auf jedem Loch ein paar) oder Aus. In Tagesrunde und Übungen steht nie jemand, damit alle dasselbe Loch
spielen.

Die **sechzehn Rivalen** haben jeder eine kleine Geschichte in fünf Kapiteln. Vor der Runde grüßt jemand aus dem Feld (im
Lochspiel der Gegner), danach sagt er etwas zu dem, was gespielt wurde, und erzählt ein Kapitel weiter, egal wer gewonnen
hat. *Wettspiele → Freunde auf der Tour* sammelt alles: wen du getroffen hast, wie oft du vorn lagst, die Kapitel und wer sich
mit wem gut versteht. Auf dem letzten Loch steht, wie es steht, und wer dir am nächsten ist, schaut am Grün zu.

Die Stickerheft-Seite *Auf der Tour* hat acht Sticker und bringt den **Tour-Schal** für alle Figuren; für den Sticker-Rahmen
zählt sie nicht.

## Neu in 0.7

### Gemeinsam spielen

Unter *Spielen* gibt es die Zeile **Spielart**:

- **Jeder für sich:** wie bisher.
- **Abwechselnd:** ein Ball je Team, die Partner schlagen reihum; wer abschlägt, wechselt von Loch zu Loch.
- **Bester Ball:** alle im Team schlagen von derselben Stelle, dann wählt das Team, von welchem Ball es weitergeht. Der
  Vorschlag ist markiert; links/rechts wechselt, die Schlagtaste (A) nimmt ihn, am Touchscreen tippt man auf die Karte
  und noch einmal zum Nehmen. Liegt ein Ball im Loch, zählt er sofort.

Zu zweit und zu dritt bildet ihr ein Team, zu viert eines oder zwei Zweierteams gegeneinander (Zeile *Teams*: Klee gegen
Mohn). **Allein** spielt ein Computergolfer als Partner mit (Zeile *Partner*: jede Figur, auch eine eigene). Er spielt
etwa so gut wie die gewählte Schwierigkeit, eher etwas schwächer; **X** (LB, Finger halten) beschleunigt seinen Schlag.

Der Partner steht dabei, schaut dem Ball nach, freut sich oder tröstet, und nach dem Einlochen klatschen beide ab. Die
Begleiter von beiden laufen mit. Unter der Lochtafel steht, welches Team dran ist und was zählt; die Scorekarte hat eine
Zeile je Team. *Schlag zurücknehmen* gilt bei *Abwechselnd* für das ganze Team (gemeinsamer Vorrat).

Teamrunden haben **eigene Rekorde** (je Spielart, Teamgröße, Platz und Länge). Persönliche Rekorde, Statistik, Erfolge,
Medaillen, Geist und Tagesrunde bleiben unberührt; Tiere und Sticker zählen weiter. Die Stickerheft-Seite *Gemeinsam*
bringt einen Wimpel neben das Pokalregal; für den Sticker-Rahmen des ganzen Hefts zählt sie nicht.

### Feste im Jahreslauf

Vier kleine Feste kommen von selbst (Datum des Geräts). *Optionen → Feste & Geburtstag* schaltet sie ab, holt mit *Jetzt feiern* jedes
davon an jedem Tag herbei und nimmt den Geburtstag auf (anfangs leer).

| Fest | Wann | Was es gibt |
|---|---|---|
| **Silvester** | 30. Dezember bis 1. Januar, mitten in der Weihnachtszeit | nach dem letzten Loch der Runde wird es Nacht und ein leises Feuerwerk steigt auf (Leertaste: weiter zur Scorekarte); abends auch über der Terrasse; Glücksschwein und Klee am Abschlag |
| **Ostern** | eine Woche vorher bis Ostermontag, jedes Jahr neu gerechnet | acht bemalte Eier auf jedem Loch, gefunden im Vorbeikommen mit dem Ball oder zu Fuß (auch beim Spaziergang), das Körbchen zählt mit; ein Hase am Abschlag |
| **Laternenfest** | 1. bis 15. November | Papierlaternen an Leinen und Stäben, Dämmerung vom ersten Loch an, der Begleiter trägt seine eigene kleine Laterne |
| **Geburtstag** | der eingetragene Tag | Torte, Ballons und Partyhüte auf der Terrasse, ein kleiner Tusch, Ballons am Abschlag |

Dazu die Bälle **Osterei** und **Lampion**, die Spur **Funken** (bleiben für immer) und die Stickerheft-Seite *Feste* mit acht
Stickern und einem Festkörbchen fürs Regal; sie zählt wie *Weihnachten* nicht für den Sticker-Rahmen.

Fallen zwei Feste auf einen Tag, wird beides gefeiert: Auf der Terrasse behält die Torte ihren Platz, Glücksschwein, Hase
oder Laterne rücken daneben, und der Gruß gilt beidem.

**Der Ball prallt ab:** Schneemänner, Geschenke, Wimpelpfosten und die neuen Festsachen am Boden halten den Ball auf, der
Schneemann wackelt. Die Vorschau zeigt es vorher, der Computer weiß es auch. Bleibt ein Ball dicht daneben liegen, wird er
straflos ein Stück weiter abgelegt, nie näher zur Fahne. In der **Tagesrunde** steht davon nichts auf dem Platz: sie ist auf
jedem Gerät dieselbe, ob dort gefeiert wird oder nicht.

### Terrasse einrichten, Freundschaft

- **Terrasse einrichten** (Hauptmenü): vierzehn Plätze – auf den Dielen, am Geländer, auf dem Tisch, unter dem Vordach,
  auf dem Rasen … – und 44 Stücke: Bänke, Schaukelstuhl, Hollywoodschaukel, Zitronenbaum, Lavendel, Lampions,
  Feuerschale, Mondlampe, ein Bettchen für jeden der sechs Begleiter, Gartenzwerg, Windspiel, Radio, Vogeltränke und
  mehr. Platz wählen, Stück wählen, drehen: man sieht es sofort, die Kamera schaut hin. Lampen leuchten abends, Pflanzen
  folgen der Jahreszeit, im Winter liegt Schnee darauf. *Wie es war* zeigt die Terrasse von früher (und auf Knopfdruck
  wieder die eigene).
- **Eicheln:** jedes gespielte Loch bringt drei, ein Par eine mehr, ein Birdie zwei, jeder Sticker (auch ein neuer Fang)
  drei, eine Runde Minigolf neun; Teamlöcher zählen wie jedes Loch, von der Tagesrunde jeder Tag einmal mit dem besten
  Versuch. Beim Eichhörnchen werden daraus neue Stücke – etwa eines je Neun-Loch-Runde. Elf Stücke sind von Anfang an da,
  alles früher Gespielte zählt mit. Nichts geht verloren, nichts kostet Geld. *Alle Stücke sofort* öffnet alles.
- **Freundschaft:** jeder Begleiter hat fünf Herzen. Sie wachsen mit jedem gemeinsamen Loch und mit dem Streicheln (einmal
  je Loch) und werden nie weniger. Mit jedem Herz lernt er ein Kunststück – der Dackel Pfötchen, Männchen und Rolle, der
  Igel Kuckuck und Purzelbaum, das Lamm Bocksprünge – und zeigt es in ruhigen Momenten, nach dem Streicheln oder nach
  einem Birdie; nie im Schwung, nie auf der Linie. Die Seite *Begleiter & Kunststücke* zeigt Herzen und Kunststücke. Auf
  der Terrasse schläft er in seinem Bettchen. Zum Laternenfest steckt er für ein Kunststück seine Laterne in die Wiese; wer
  angelt, hat einen stillen Begleiter neben sich. Kein Spielvorteil.

### Angeln beim Spaziergang, Gesichter

Am Teich, Bach, Fluss oder Meer mit der Leertaste (A, Tippen) ans Wasser setzen; nahe Angelplätze (Eimer und Rute am Ufer
oder auf dem Steg) zeigt ein kleiner Pfeil. Auswerfen, warten: erst zupft der
Schwimmer, dann taucht er ganz ab – jetzt drücken. Eingeholt wird mit Halten und Loslassen in einem breiten Feld, ohne
Hämmern; wer zu früh oder zu spät ist, verliert nichts. Neun Fische und drei Fundstücke je nach Gewässer, Jahreszeit
und Tageszeit, mit Länge und Rekord; jeder Fisch darf wieder schwimmen. S (B, „Aufstehen“) beendet es.

Was am Wasser gefunden ist, sammelt die Stickerheft-Seite *Am Wasser*; voll bringt sie den Anglerhut und den Ball *Koi*.
Die Figuren haben deutlichere Gesichter: Jede ist an Augen, Brauen, Nase und Mund zu erkennen, und die Augen folgen dem
Ball, dem Schwimmer und dem Fang.

### Wochenpokal, Geister von Freunden, schönste Schläge

- **Wochenpokal:** die sieben Tageslöcher einer Woche (Montag bis Sonntag) ergeben zusammen einen kleinen Pokal: Bronze
  für alle sieben Tage, Silber für Par, Gold ab drei unter Par. Die Seite *Tagesrunde* zeigt die Woche; links/rechts wählt
  einen Tag, verpasste Tage der laufenden Woche lassen sich nachholen. Gewonnene Pokale stehen neben dem Pokalregal und
  bleiben. Tagesbestwert und Serie zählen weiter nur, was am Tag selbst gespielt wurde.
- **Geister verschicken:** *Gemütlich spielen* → *Geister von Freunden*. Deine beste Runde auf einem Platz oder dein Versuch
  vom Tag wird eine kleine Datei (`.evghost`), die du verschickst, wie du magst. Legt jemand dir eine in den Ordner
  `Dokumente/EvergreenOpen/Geister`, spielst du gegen ihren Ball – mit Namen am Ball und dem Stand oben links. Kaputte
  Dateien nennt die Seite beim Namen, sie richten nichts an.
- **Die schönsten Schläge:** nach der Runde zeigt ein Knopf auf der Scorekarte bis zu drei davon noch einmal – das Ass, den
  Chip, den langen Putt, die Annäherung, den weiten Abschlag – mit eigenen Kameras. Leertaste oder Tippen: weiter, Esc:
  fertig, F12: Foto mittendrin. Abschalten unter *Optionen* → *Anzeige*.

### Kleineres

- **Am Telefon:** im Fotomodus gehen (Kreis links unten) und zoomen (Lupen oder zwei Finger), im Lochspiel dem Rivalen den
  Putt schenken; auf 16:9 und 16:10 liegen die Schlägerknöpfe nicht mehr auf den Anzeigen.
- **Meldungen** stehen nicht mehr über der Überschrift der Scorekarte und nicht unter den Touch-Knöpfen.
- **Spielstand sichern** nimmt auch die Geister von Freunden mit.
- **Kommandozeile:** `--help` listet die Optionen, `--version` nennt die Version; bei einem unbekannten Schalter startet das
  Spiel nicht.

## Neu in 0.6

### Tagesrunde, Geist, Statistik, Medaillen

- **Tagesrunde:** jeden Tag ein anderes Loch, auf PC, Deck und Telefon dasselbe – mit eigener Fahnenposition, eigenem
  Wind, Wetter und Licht. Beliebig viele Versuche, der beste zählt; die Seite zeigt deine Serie. Ohne Netz.
- **Geist:** allein gespielt fliegt der Ball deiner besten Runde auf diesem Platz (oder deines besten Versuchs von heute)
  durchscheinend mit, Schlag für Schlag. Nur zum Anschauen; abschaltbar unter *Spielen* in der Zeile *Geist*.
- **Statistik:** unter *Stickerheft & Statistik* → *Rekorde & Statistik*, je Platz und gesamt.
- **Medaillen:** Bronze, Silber und Gold je Platz für 9 oder 18 Loch; sie hängen am Pokalregal und schalten nichts frei.

### Nacht, Fotoaufgaben, Mix

**Nacht:** Tageszeit *Nacht* unter *Spielen* (die dunkle Stufe der Abendrunde): Mond und Sterne, kühles Licht, Laternen
mit Lichtschein am Weg und hinter dem Grün, leuchtende Fahne, eine Leuchtspur hinter dem Ball. Dazu der **Glühball**
(Zeile *Ball*, frei). Glühwürmchen gibt es abends im Sommer und Herbst.

**Fotoaufgaben:** der Fotomodus zeigt oben eine Aufgabe (Dachs, Eichhörnchen, Ente, Begleiter, Jubelpose, Schnee,
Herbstlaub, Abend, Laterne, Brücke, Bank, Fahne). Jedes Foto, das eine offene Aufgabe erfüllt, bringt ihren Sticker
(Stickerheft-Seite *Fotoaufgaben*). **4** (rechter Stick drücken, auf die Karte tippen) zeigt die nächste Aufgabe.

**Ton:** die Pegel der Gruppen sind angeglichen (gemessen, nicht gehört), siehe `docs/AUDIO.md`.

### Weihnachtszeit

Vom **20. Dezember bis 6. Januar** (Datum des Geräts) ist im Spiel Weihnachten; die Zeile *Spielen → Weihnachtszeit*
stellt auf *Automatisch*, *An* oder *Aus*. Steht die Jahreszeit auf *Wie der Platz*, liegt dann überall Schnee: Schneemann
und Geschenke am Abschlag, rot-grüne Wimpel, Lichterketten an Brücken, Bäumen und Clubhaus, geschmückte Tannen. Wer eine
andere Jahreszeit wählt, behält sie; dann sind nur die Clubhaus-Terrasse und die Zipfelmützen von Figuren und
Begleitern weihnachtlich. Nach dem Einlochen fällt ein wenig Schnee, und Glöckchen klingeln.

Dazu der Ball **Zuckerstange** und die Spur **Weihnachtssterne** (bleiben nach dem ersten Weihnachtsloch für immer) und
für die volle Stickerheft-Seite *Weihnachten* der Ball **Christbaumkugel**, die Spur **Schneeflocken** und eine
Schneekugel fürs Regal. Die Seite zählt nicht für den Sticker-Rahmen: niemand muss auf Dezember warten.

### Barrierefreiheit und Spielstand-Sicherung

Unter *Optionen → Barrierefreiheit*: Farbenblind-Modus (Rot-Grün oder Blau-Gelb, mit zusätzlichen Formen und Zeichen),
Schriftgröße (Normal, Groß, Sehr groß) und die Seite des Schwungknopfs am Touchscreen. Linkshänder wählt jeder Spieler
selbst in der Spielauswahl („Händigkeit“).

Unter *Optionen → Spielstand sichern*: alles in eine Datei `evergreen-save-<Datum>.evsave` (Ordner
`Dokumente/EvergreenOpen`, am Telefon der Ordner, den das Spiel anzeigt) und von dort wiederherstellen. Grafik, Fenster
und Tastenbelegung bleiben beim Gerät; vor dem Wiederherstellen wird der bisherige Stand gesichert.

## Neu in 0.5: Gemütliches zwischen den Schlägen

**Das Clubhaus ist das Hauptmenü:** hinter dem Menü steht die Terrasse des Clubhauses am Platz der letzten Runde – in
ihrer Jahreszeit und Tageszeit, mit Trophäenregal (Pokale aus Turnieren und Lochspielen, Album-Belohnungen), der
Pinnwand (Rekorde, Tagesrunde, letzte Runde als Zettel, die neuesten Fotos als Polaroids), der Katze auf der Bank,
Spatzen am Vogelhaus, Rauch aus dem Kamin; die eigenen Figuren und ein Rivale stehen auf der Terrasse und winken (im
Winter in Mütze, Schal und Fäustlingen). Nach einer Runde geht es zurück auf die Terrasse.

**Begleiter:** jede Figur hat ein Tier dabei – **Dackel** (immer), **Dachs**, **Fuchswelpe**, **Igel**, **Ente** und
**Lamm** (kommen, sobald das Tier im Album ist, mit *Alles freigeschaltet* gleich). Gewählt wird unter *Spielen* in der
Zeile *Begleiter* unter jedem Spieler. Der Begleiter läuft auf seine Art mit (der Igel rollt, die Ente fliegt weite
Wege), hält beim Putten die Fahne und geht rechtzeitig zur Seite, setzt sich zu einem Ball im Rough, schnuppert in den
Wind, schüttelt sich nach dem Regen, freut sich über ein Par und tröstet nach einem Bogey. Auf *leicht* bellt (quakt,
blökt) er einmal, wenn Schläger oder Richtung deutlich danebenliegen. **Streicheln** zwischen den Schlägen: **H**
(Gamepad **LT**, Touch: auf das Tier tippen) – er kommt, wackelt, Herzchen steigen auf. Kein Spielvorteil, nur Herz; nie
auf der Spiellinie. Im Hot Seat hat jeder Spieler seinen eigenen.

**Bälle und Spuren:** unter jedem Spieler die Zeilen *Ball* (Klassisch weiß, Rosa, Himmelblau, Zitronengelb, Flieder;
Marienkäfer, Erdbeere, Tennisball, Schneeball) und *Spur* (keine, Sanft weiß, Blüten, Blätter, Sternchen,
Seifenblasen, Gold). Die besonderen kommen mit einer vollen Stickerheft-Seite (Marienkäfer: Lindenhain, Erdbeere:
Kirschgarten, Tennisball: Dünenkamm, Schneeball: Almwiese oder jede Winterrunde, Blüten: Rebenhang, Blätter:
Goldbuche, Sternchen: Heidekamp, Seifenblasen: Silbersee, Gold: alle Tiere). Nur Optik; wo ein Ball seinem Boden zu
ähnlich ist (weiß im Schnee), bekommt er einen feinen Rand.

**Einloch-Momente und kleine Überraschungen:** nach dem Einlochen flattern in Lindenhain Spatzen auf, springt am
Silbersee ein Fisch, kreisen am Dünenkamm Möwen, fällt in Goldbuche Laub, pfeift auf der Almwiese ein Murmeltier,
platzen im Kirschgarten Blüten aus dem Loch, blökt am Heidekamp ein Schaf, läutet am Rebenhang die Dorfglocke. Selten
und kurz (Zeile *Kleine Überraschungen*, an/aus): ein Eichhörnchen holt sich bei langem Zögern den Ball vom Tee und legt
ihn verlegen zurück (Schlagtaste: es beeilt sich), eine Ente watschelt höflich neben die Puttlinie, ein Maulwurf
schaut neben einem knapp verpassten Putt heraus, ein Schmetterling setzt sich auf den Ball. Nie ballbeeinflussend.

**Stickerheft:** das Album ist ein Heft mit Stickern – je Platz die Tiere seiner Landschaft, dazu besondere Schläge
(erstes Birdie, Chip-in …), besondere Runden (Regenbogen, Schneerunde, Abendrunde bis zu den Sternen) und schöne Tage.
Neue Sticker lösen sich beim Aufschlagen der Seite vom Bogen und werden eingeklebt. Volle Seiten bringen Outfit-Teile,
Ballfarben und Spuren, die vollen Moment-Seiten einen goldenen Fotorahmen, Wimpelketten und eine Wetterfahne fürs
Clubhaus, die Seite *Am Wasser* (Angeln) den Anglerhut und den Ball *Koi*, das ganze Heft einen Sticker-Rahmen. Links/rechts blättert, hoch/runter wählt einen Sticker, Tab/X wechselt
den Reiter.

**Gemütlich spielen:**
- *Minigolf im Clubgarten:* neun Bahnen aus Holz und Hecken (Welle, Brücke, Schnecke, Tunnel, Slalom, Rampe, Bande,
  Teich, Windmühle) hinter dem Clubhaus, nur mit dem Putter und dem Schwungbalken, abwechselnd für 1–4 Spieler (die
  unter *Spielen* gewählten Figuren, Begleiter und Bälle), höchstens sechs Schläge je Bahn. Steuerung: ←/→ zielen
  (X fein), Leertaste putten, F gerade aufs Loch, C Überblick, H streicheln, F12 Foto, P Pause (Gamepad: Stick, A, RS,
  Y, LT, Start).
- *Spaziergang* (seit 0.7 auch mit Angeln): ein Platz ohne Zählen – WASD/Pfeile (linker Stick, Touch: ziehen) gehen, Q/E (rechter Stick) schauen,
  Umschalt (LB) laufen, Leertaste (A, Tippen) auf einer Bank oder Picknickdecke rasten, den Ball spielen oder einen
  hinlegen und schlagen, Tab (X) nächstes Loch, H (LT) streicheln, F12 (Select) Foto, P (Start) Pause.
- *Zielspiele:* je Platz ein Ding im Fairway eines Par 4 (Heuballen, Strandkorb, Weinfass, Picknickdecke, Steg,
  Kürbisse, Bienenkörbe, Schäferwagen) mit Ringen für 10, 6, 3 und 1 Punkte, fünf Bälle; dazu Nearest to the Pin auf
  den Par 3 des Platzes.

**Fotomodus:** F12 (Gamepad Select, im Pause-Menü *Fotomodus*) – in der Runde, beim Spaziergang und im Minigolf. Freie
Kamera, **1** Filter (warm, Pastell, Abend), **2** Rahmen (Polaroid mit Platz und Datum, Postkarte „Grüße vom
Silbersee“, vergoldet und Sticker-Rahmen, sobald verdient), **3** oder **P** Pose (die Figur dreht sich zur Kamera und
jubelt, der Begleiter setzt sich dazu, die Tiere schauen in die Kamera), Leertaste speichert (Telefon: Knöpfe am Rand, Ziehen schaut umher, der Kreis links geht, Lupen und zwei Finger zoomen). Die Fotos landen im Ordner
`photos` und auf der Pinnwand im Clubhaus.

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

**Album-Belohnungen:** Wer alle Tiere eines Platzes hat (die volle Seite im Stickerheft), bekommt ein Stück zum Anziehen – für die eigenen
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
| Schwung durch Ziehen (Option) | linke Maustaste halten, zurück, durch | rechter (oder linker) Stick zurück, durch | den Knopf *Ziehen* nach unten, dann hoch durch |
| Schlagart | Tab | X | Knopf mit der Flugkurve (*Normal*, *Hoch* …) |
| Treffpunkt am Ball (Spin) | W A S D | rechter Stick (beim Schwung durch Ziehen: LB halten + rechter Stick) | Finger auf den kleinen Ball, im Feld ziehen |
| Power-Schlag | Q | RB | *Power* |
| Lieblingsschlag (gefüllt) | E | RB noch einmal | *Power* noch einmal; auf dem Grün der Stern |
| Blick zum Landepunkt; nach dem Schlag: Wiederholung | C | Y | auf die Karte tippen |
| Auf die Fahne zielen (oder die geplante Linie) | F | rechten Stick drücken | Fahnen-Knopf oben |
| Schlag zurücknehmen | M | linken Stick drücken | Pause-Menü |
| Überspringen / schneller | X (halten) | LB | Finger halten |
| Dem Rivalen den Putt schenken (Lochspiel) | Tab | X | *Putt schenken* |
| Die schönsten Schläge (auf der Scorekarte) | C | Y | den Knopf antippen |
| Begleiter streicheln (zwischen den Schlägen) | H | LT | auf das Tier tippen |
| Fotomodus | F12 | Select/View | Pause-Menü *Fotomodus* |
| Pause / zurück | Esc, P | Start / B | Pause-Knopf, Zurück-Taste |
| Vollbild | F11, Alt+Enter | – | – |

Menüs gehen mit Tastatur, Gamepad, Maus und Fingertipp. Im Fotomodus: Pfeile/rechter Stick drehen, W A S D/linker
Stick fahren, R/F hoch/runter, Mausrad oder −/= zoomt, T/Y schaltet die Tiefenschärfe, 1 Filter, 2 Rahmen, 3/P Pose,
4 nächste Fotoaufgabe (Gamepad: Steuerkreuz links/rechts, hoch/runter, X, rechten Stick drücken), Leertaste/A speichert das Foto, Esc/F12 beendet.

## Bauen

Windows (Visual Studio 2026):

    cmake --preset msvc
    cmake --build --preset msvc --parallel 6
    ctest --preset msvc                      # Prüfungen: physics holes settings critters rules touch career balance
                                             #   voices roll companions joys stickers minigolf photo save daily stats xmas
                                             #   cup share highlights team feasts fishing terrace friends
                                             #   swing master crowd camera terrain
    bin\msvc\Evergreen.exe

oder alles auf einmal: `.\build.ps1 -Test -Run`.

Linux / Steam Deck (in WSL, Build-Ordner auf der WSL-Platte, siehe `docs/PLATFORMS.md`):

    wsl -d Ubuntu-22.04 -- bash -c "mkdir -p ~/build/evergreen && cd ~/build/evergreen && \
        cmake -S /mnt/g/Tools/Games/Golf -B . -DCMAKE_BUILD_TYPE=Release && make -j4"

Android (NDK 27, Build-Tools in `C:\Android-Buildtools`, kein Gradle):

    .\tools\build_android.ps1                # zum Testen: bin\android\EvergreenOpen.apk (arm64-v8a + x86_64)
    .\tools\build_android.ps1 -Release       # für Telefone, noch ohne Unterschrift
    .\tools\sign_android.ps1                 # unterschreibt sie; fragt nach dem Passwort des Schlüssels

`sign_android.ps1` legt beim ersten Mal den Schlüssel an (`%USERPROFILE%\EvergreenOpen-Key`, nie im Git). Ein Telefon nimmt Updates
nur mit demselben Schlüssel an: den Ordner sichern, das Passwort aufschreiben.

Die Version (`<version>`, jetzt 0.9.1) steht an einer Stelle: `project( Evergreen VERSION ... )` in `CMakeLists.txt`; daraus kommen
`EVERGREEN_VERSION` im Code (klein auf dem Titelbild) und die beiden Versionsangaben der Android-Version (1.2.3 wird 10203).

Pakete nach `dist/` (nicht im Git), jedes gegen `assets/` geprüft:

    MSYS_NO_PATHCONV=1 wsl -d Ubuntu-22.04 -- bash /mnt/<Ordner>/tools/build_linux.sh
    python tools/pack.py windows linux android

Darin liegen das Programm, `assets/` und die Texte aus `package/`. Was `tools/crash_lines.py` braucht, um ein `crash.log` in
Quellzeilen zu übersetzen, kommt nach `dist/symbols/<version>/`; das gehört aufgehoben, solange die Version im Umlauf ist.

## Wichtige Kommandozeilen-Optionen

| Option | Bedeutung |
|---|---|
| `--help`, `--version` | die Liste der Optionen, die Version; ein unbekannter Schalter endet mit Code 2, bevor Fenster oder Spielstand angefasst sind |
| `--lang de\|en`, `--size WxH`, `--windowed`, `--fullscreen`, `--graphics 0..2`, `--mute` | nur für diesen Start |
| `--demo` | der Computer spielt Runden in Folge (mit `--players N` mehrere) |
| `--play`, `--course N`, `--hole N`, `--holes 3\|9\|9b\|18`, `--no-intro`, `--weather N`, `--season N` (0 Frühling … 3 Winter) | direkt in eine Runde |
| `--settings-dir PFAD` | anderer Einstellungsordner (auch `EVERGREEN_SETTINGS_DIR`) |
| `--xmas 0\|1` | Weihnachtszeit aus/an für diesen Lauf (Demos, Prüfungen und versteckte Läufe kennen nur diesen Schalter, nie das Datum) |
| `--feast newyear\|easter\|lantern\|birthday\|none` | dieses Fest für diesen Lauf (Silvester sieht mit `--xmas 1` aus wie am Kalendertag) |
| `--sim --check [--suite NAME]` | die Prüfungen ohne Fenster |
| `--shader-check [--glsl es\|desktop]` | alle Shader übersetzen und binden |
| `--touch` | die Touch-Steuerung am PC (Maus = Finger) |
| `--aim-offset GRAD` | das Ziel jedes Schlags um GRAD von der Fahne weggedreht (Screenshots der Fahnenhilfen) |
| `--meter P [--meter-set]` | der Balken bei Kraft P (0..1) angehalten; mit `--meter-set` ist die Kraft gesetzt |
| `--page NAME` | eine Menüseite mit Beispieldaten (für Screenshots, `tools/shots_pages.ps1`); `editor`, `editorname`, `lineup` (drei Zufallsfiguren nebeneinander; `EVERGREEN_EDITOR_SEED`, `EVERGREEN_EDITOR_ROW`, `EVERGREEN_EDITOR_ACT`) |
| `--character N\|customK` | Spieler 1 spielt Figur N oder die eigene Figur K (0..3; ein freier Platz bekommt für diesen Start eine Zufallsfigur) |
| `--script DATEI\|"BEFEHLE"` | Testlauf mit echten Tasten und Mausklicks im versteckten Fenster: Menüs bedienen, Schläge ausführen, Bilder und Spielstand ablegen (Befehle in `src/InputScript.h`; nur mit eigenem `--settings-dir`) |
| `--soak --demo-speed 8` | Testlauf: eine Runde/ein Ereignis bis zum Ende, Wachhund, Exit-Code (mit `EVERGREEN_EVENT=tournament9\|match9\|range\|…\|target\|minigolf\|walk`; `EVERGREEN_BEST=1`: die schönsten Schläge laufen auf der Scorekarte von selbst) |
| `--critter-closeup crowd1` … `crowd9`, `crowd-face3`, `crowd-dog`, `crowd-picnic` | die Zuschauer aus der Nähe (`EVERGREEN_CROWD=0..3`: so viele kommen; `EVERGREEN_CROWD_CUE=clap\|cheer\|gasp\|sigh\|duck\|wave`) |
| `--critter-closeup caddie:<id>` | ein Begleiter aus der Nähe (`EVERGREEN_CADDIE_ACT=walk\|pet\|flag\|trick1…trick5\|…`); `joys:squirrel\|duck\|mole\|butterfly\|holeout` die kleinen Freuden |

Testläufe mit `--screenshot`, `--quit-after` oder `--soak` öffnen ein verstecktes Fenster ohne Fokus und speichern keine
Einstellungen. Alle Optionen: `docs/ARCHITECTURE.md`.

## Wo liegt was

- Einstellungen, Rekorde, Album: Windows `%APPDATA%\Evergreen\settings.ini`, Linux/Deck
  `~/.config/evergreen/settings.ini`, Android im internen Speicher der App.
- Fotos (Fotomodus): Unterordner `photos` im selben Ordner.
- Geister zum Verschicken und von Freunden: `Dokumente/EvergreenOpen/Geister` (Android: im App-Ordner, siehe die Seite selbst).

## Grafik und Ton neu erzeugen

- Icon (Windows, Fenster, Android): `python tools/make_icon.py`
- Gemalte Detailtexturen: `python tools/make_textures.py` (lokaler Bildgenerator in WSL, siehe `docs/ARCHITECTURE.md`)
- Bilder für die Ladenseiten: `python tools/make_store_art.py`; Videos: `python tools/make_video.py`; Steam-Vorschauen in `docs/steam/`
- Musik und Stimmen: `tools/make_music.py` und `tools/make_voices.py` (lokale Modelle; kommen mit dem Audio-Zweig),
  die Klänge sind im Code synthetisiert (`--audio-test all --out work\audio`, `tools/audio_check.py`)

## Herkunft und Lizenzen

- **raylib 5.5** (zlib-Lizenz), mitgeliefert in `third_party/raylib` mit wenigen markierten Änderungen.
- **Quaternius** Figuren und Bewegungsdaten (CC0), `assets/models/quaternius`.
- **Barlow** Schrift (SIL Open Font License, `assets/fonts/Barlow-OFL.txt`).
- Alle Texte in `assets/licenses/licenses.txt` (`tools/make_licenses.py`), im Spiel unter *Optionen → Über das Spiel*.
- Detailtexturen, Steam-Bilder, Musik und Stimmen: mit lokalen Modellen auf diesem Rechner erzeugt; Klänge,
  Plätze, Figuren, Tiere und Landschaften sind im Code gebaut.
