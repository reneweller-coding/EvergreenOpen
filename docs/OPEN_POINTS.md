# Offene Punkte

Ehrliche Liste nach der Durchsicht für 0.7.0, ergänzt um die Teile von 0.8 (Stand 2026-12-24). Was hier steht, ist entweder **nur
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
- **Steam Deck:** 0.7.0 ist drauf (2026-12-24). Gemessen bei 1280x800, hoher Grafik, Median / 95 % in ms: Lindenhain 2 am Tag
  7,5 / 9 bis 10, Finale allein 7,0 / 8,4, Finale im Team 7,0 / 10,6, volle Terrasse 7,1 / 8,0 (mit Silvester 7,4 / 8,0), Angeln
  6,8 / 7,7, Loch mit anschließenden schönsten Schlägen 7,0 / 9,1; 16,7 wären erlaubt. Neun Prüfreihen laufen dort durch. Eine Kopie
  des echten Spielstands behält beim Laden und Speichern alle 209 Zeilen. Von Hand gespielt hat es dort niemand.
- **Ton:** Musik, Regen, Tiere, Glöckchen beim Einlochen und die Lautstärken sind nur gemessen (`docs/AUDIO.md`), von
  niemandem gehört.
- **Farbenblind-Modus:** Trennbarkeit der Farbpaare rechnerisch (Sim `save`, Machado-Simulation) und per Bild (Balken,
  Wasserhinweis, Flugspur); niemand mit Farbfehlsichtigkeit hat ihn gesehen.

## 2. Je Thema: was offen oder eingeschränkt ist

**Bäume und Licht** (0.8, Zweig `licht`, erst die Probe für Lindenhain und Silbersee)

- Blattbüschel-Kronen, eigene Lichtstimmung, Kontaktschatten, Sonnenstrahlen und Wolkenhimmel gibt es nur auf diesen beiden
  Plätzen; im Winter und auf „niedrig“ bleiben dort die alten Bäume. Hecken, Obstbäume, Kiefern, Pappeln, Weiden: alt.
- Auf dem Steam Deck ist nur der gemeinsame Stand der Proben gemessen (`PLAN_0.8.md`, „Stufe 2“), auf einem Telefon nichts.
- In Bewegung hat es niemand gesehen (Flimmern der Blattränder, Wechsel zur fernen Fassung): geprüft sind nur Standbilder.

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

**Gras und Boden (0.8, Stufe 1: Lindenhain und Heidekamp)**

- Stufe 1 ist eine Probe der Richtung: das neue Gras haben nur Lindenhain und Heidekamp in ihrer eigenen Jahreszeit
  (`grassLook()`). Alle anderen Plätze und jede umgestellte Jahreszeit (auch der Winter) zeigen den Boden von 0.7.
- **Nicht auf dem Steam Deck und nicht auf einem Telefon gemessen**, nur auf dem PC (auch mit dem Profil des Decks über
  `EVERGREEN_RP`). Die Halme kosten vor allem Eckpunkte; eine kleine Grafikeinheit trifft das anders als die des PCs.
  Stellschrauben: `m_grass` und `m_grassReach` im Render-Profil. Für Telefone ist noch nichts eingestellt.
- Ein Loch dieser beiden Plätze ist auf dem PC etwa 0,1 bis 0,2 s später fertig gebaut als in 0.7.
- Nacht und Regen nur an wenigen Standbildern geprüft: lesbar, aber die Laternen beleuchten die Halme nicht eigens, und die
  Heide wird nachts sehr blau. Farbenblindheit ist nicht geprüft.
- Aus nächster Nähe wirkt der Boden im Semirough und unter der Heide streifig verwischt.
- Halme werfen keinen Schatten und stehen nicht im Spiegelbild. Tiere und die Golftasche drücken das Gras nicht nieder,
  nur Ball, Figur und Puttlinie.
- Ob die gestrichelte Ziellinie und die Ringe im hohen Rough immer frei zu sehen sind, ist nur an den Probebildern geprüft;
  ebenso, ob der Ball nach jeder Landung und in jeder Kamera frei zu sehen bleibt.

**Schlaggefühl, Schwung durch Ziehen, Lieblingsschläge (0.8)**

- **Gespürt, gehört und gezogen hat es niemand.** Alles ist mit künstlichen Kurven (Prüfreihe `swing`) und Eingabe-Skripten
  geprüft (Maus, `--touch` und ein vorgespielter Stick), nie mit einer Hand, einem Finger auf Glas oder einem echten Controller.
- *Fairness gegen die Klicks* hängt an einer Annahme: wie unruhig eine Hand zieht. Stimmt sie nicht, sind die Fenster für Tempo
  und Linie in `SwingStick.cpp` zu verstellen, nicht die des Balkens.
- *Vibration:* raylib kann sie auf dem Rechner gar nicht; die Einstellung war bis 0.7 wirkungslos. `Rumble.*` spricht die Motoren
  jetzt selbst an (Windows XInput, Linux/Deck `evdev`). Gelaufen ist das an keinem Gerät; der Linux-Teil ist nur übersetzt.
  Controller ohne XInput (etwa DualSense ohne Steam) und Android bleiben stumm.
- *Klang:* die Lautheit ist gemessen (`docs/AUDIO.md`), ob ein dünner und ein fetter Treffer richtig klingen, muss jemand hören.
- *Innehalten und Kamera-Ruck* (höchstens 75 ms, 0,17 Grad) sind gezählt und als Bildfolge angesehen. Vom Abschlag aus verdeckt
  der Schwungbalken Figur und Ball: von Funken und Ring sieht man dort kaum etwas.
- *Der Zauber-Lob* lohnt sich selten: für den Computer kostet er im Schnitt etwa 0,1 Schläge, er spielt ihn kaum. *Der weite
  Drive* war in 32 Runden nicht messbar besser (+0,22 Schläge bei etwa 0,9 Streuung). Die Werte der acht sind überhaupt grob.
- Auf schmalen Schirmen (Telefon) steht nach dem Schlag nur das Wort zu Tempo und Linie da, ohne die Balken.
- Minigolf kennt nur die Klicks.

**Meisterlöcher** (0.8, Reihe `master`; Computergolfer, auf jeden Weg gezwungen, je Loch, Weg und Stufe 400 Runden, Gewinn des
mutigen Wegs in Schlägen, je Loch auf etwa ±0,06 genau)

| Loch | Einsteiger | Könner | Profi |
|---|---|---|---|
| Lindenhain 11, Tempelteich | -0,22 | +0,42 | +0,47 |
| Silbersee 10, Silberkap | -0,14 | +0,19 | +0,26 |
| Dünenkamm 4, Kuttertal | +0,01 | +0,20 | +0,25 |
| Goldbuche 10, Burgblick | -0,12 | +0,19 | +0,31 |
| Almwiese 8, Kapellenbach | +0,01 | +0,25 | +0,52 |
| Kirschgarten 16, Schwanenhals | -0,04 | +0,23 | +0,36 |
| Heidekamp 13, Mühlengabel | -0,02 | +0,16 | +0,28 |
| Rebenhang 9, Drei Terrassen | -0,29 | +0,26 | +0,42 |
| alle acht | -0,10 | +0,24 | +0,36 |

- *Knapp:* Silberkap, Burgblick und Mühlengabel liegen für Könner am unteren Rand des Gewünschten (0,2 bis 0,5). An Kuttertal,
  Kapellenbach, Schwanenhals und Mühlengabel ist es für Einsteiger im Mittel gleich, welchen Weg sie nehmen; mutig kostet sie
  dort mehr Strafschläge und schwankt mehr, aber nicht mehr Schläge.
- Gemessen haben Computergolfer. Ob sich die Entscheidung für Menschen lohnt und reizvoll ist, muss jemand spielen. In einer
  normalen Runde wählt der Computer frei und kennt die beiden Wege nicht.
- Wer am Tempelteich oder am Silberkap ins Wasser schlägt, legt vor dem Wasser ab, bis zu 150 m zurück: richtig, aber hart.
- Der Sticker verlangt einen Schlag über das Hindernis, der im Spiel und nahe am mutigen Ziel endet. Wer zu kurz bleibt, aber
  trocken liegt, bekommt ihn nicht; das Spiel sagt nicht, warum.
- Bestwerte je Platz gelten weiter, obwohl acht Löcher jetzt anders sind: ein alter Rekord kann leichter oder schwerer zu
  schlagen sein.
- *Alte Geister:* mit acht in 0.7.0 aufgezeichneten Neun-Loch-Runden geprüft: auf allen acht Meisterlöchern bleiben sie weg,
  auf den 64 anderen Löchern laufen sie mit. Verglichen wird, ob ihre Bälle auf dem heutigen Boden liegen (halber Meter);
  neue Bäume allein würde die Prüfung nicht bemerken.
- *Bildzeit* (`--bench`, hohe Grafik, 1280x800, RTX 5090, gegen 0.7.0 im Wechsel, je drei Läufe, Median): vom Abschlag 3,3 bis
  3,8 ms statt 3,1 bis 3,7, im Überflug 2,6 bis 3,6 statt 2,0 bis 3,2; davon GPU höchstens 0,7 ms mehr (Spiegel an Löchern, die
  jetzt Wasser haben). Niedrige Grafik (vier Löcher): am Abschlag gleich, der Überflug 0,15 bis 0,25 ms GPU mehr, weil
  er höher fliegt und mehr sieht; er bleibt billiger als der Abschlag. Auf dem Steam Deck nur der Tempelteich: Median 8,0, 95 %
  10,9 ms (0.7: 7,0 / 9,8; mit allem Neuen von 0.8).
- Angesehen in versteckten Fenstern: alle acht vom Abschlag, vor dem Grün, am Grün, aus der Luft, bei Nacht, zur Weihnachtszeit
  und in anderen Jahreszeiten, auf Englisch bei 1280x720 mit niedriger Grafik und mit `--touch`. Am Kuttertal steht die Tafel
  halb hinter dem Schlagbalken; am Touchscreen verdecken die Knöpfe sie meist.

**Zuschauer und Geschichten der Rivalen (0.8)**

- Kein Mensch hat ein Turnier mit Zuschauern gespielt. Gespielt haben der Computer (Dauerläufe, auch zu viert, in beiden
  Teamarten und auf den hinteren neun) und Eingabe-Skripte (drei Loch im Turnier mit gezogenen Schwüngen, drei Loch im
  Lochspiel mit dem Stick, beide bis zur Siegerehrung und zur Seite *Freunde auf der Tour*; danach steht die Geschichte im
  Spielstand).
- *Plätze:* die Reihe `crowd` rechnet alle 144 Löcher in drei Stufen durch (Spiellinie, Grün, Bunker, Wasser, Bäume, Bälle,
  die hineinfliegen). Angesehen sind rund zwanzig Löcher. In etwa jedem fünftausendsten Blick von hinter dem Ball stünde
  jemand im Bild; der wird ausgeblendet.
- *Applaus von der Seite:* nur gerechnet (Pegel links und rechts), von niemandem gehört. Es ist der vorhandene Applaus an
  einer anderen Stelle, kein neuer Klang.
- *Leistung:* am PC gemessen (RTX 5090, 1280x800, hohe Grafik, letztes Loch mit vollem Haus, je fünf Läufe im Wechsel, Median).
  Der Rechner war nicht allein, einzelne Läufe streuen stark. Auf dem Deck kosten sie höchstens 0,4 ms; auf Telefonen **nicht
  gemessen**, dort lässt sich die Zahl der Leute über `RenderProfileS::m_crowd` senken.

  | GPU gesamt (Szene) in ms | 0.7.0 | ohne Zuschauer | volles letztes Grün |
  |---|---|---|---|
  | Lindenhain 18, Putt | 1,00 (0,82) | 1,00 (0,83) | 1,00 (0,82) |
  | Silbersee 18, Annäherung | 1,83 (0,97) | 1,85 (0,99) | 2,03 (1,12) |

- In tiefem Waldschatten leuchten die Figuren wie die Golfer etwas aus dem Dunkel heraus (derselbe Shader).
- Im Wasserspiegel sieht man sie nicht. Im Fotomodus halten sie still und schauen nicht in die Kamera.
- *Geschichten:* 16 mal 5 Kapitel, Grüße und Sätze nach der Runde sind automatisch auf Vollständigkeit, Länge und Zeichen
  geprüft und bei der Durchsicht einmal ganz gelesen und verbessert, aber nicht von einem Menschen; das Englische hat
  niemand gesehen, der damit aufgewachsen ist. Bis alle erzählt sind, braucht es im
  Modell rund 75 Turniere und Lochspiele. Was gewonnen oder verloren wurde, steht im Satz nach der Runde; die Kapitel
  selbst sind immer dieselben.
- Mit den Stimmen sind die Rivalen nicht verbunden: ihre Sätze stehen nur da.
- Das Feld eines Turniers wird ohne Zuschauer, Wahrzeichen und Festsachen ausgerechnet; nur wer am Gerät spielt, trifft darauf.
- In einem Turnier über zwei Runden merkt sich jedes Loch nur die Zuschauer des letzten Besuchs.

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
  angesehen (vier Runden). Beim Bauen eines Lochs steht eine Karte da (am PC meist unter
  einer Sekunde, unter Last bis 1,7; auf Deck und Telefon nicht gemessen).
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
- Bildzeiten am PC (Angeln wie Spaziergang, knapp 4 ms) und auf dem Deck (6,8 ms) gemessen, nicht auf einem Telefon.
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

## 4. Was automatisch geprüft ist (0.7.0, 2026-12-24)

- `ctest --preset msvc`: 27 von 27 Reihen grün (Liste im README). `--shader-check --glsl es` und `desktop`: je 13 Programme,
  0 Fehler. `tools/check_glyphs.py`: 330 Zeichen, keines fehlt in der Schrift. Alle Quelldateien gehen durch gcc 11 (nur
  Syntax; der Linux- und der Android-Bau sind eigene Schritte).
- **Dauerläufe** (`--soak --demo --demo-speed 8`, versteckt, stumm, mit `EVERGREEN_GL_CHECK=1`): 24 Läufe auf allen acht
  Plätzen, alle Exit 0 ohne WARNING/ERROR: beide Teamarten zu zweit, zu dritt, zu viert und als zwei Teams, jedes Fest,
  Geburtstag an Silvester, Laternenfest zur Weihnachtszeit, Ostern im Winter, Turnier, Lochspiel, Minigolf, Zielspiel,
  Spaziergang mit Angeln (auch nachts), Hot Seat, Touch mit „Sehr groß“, Englisch; danach die schönsten Schläge.
- **MSVC-Debug-Build:** drei Dauerläufe (Team mit Silvester und Geburtstag, Angeln an Ostern, vier Spieler mit Laternenfest
  und Weihnachten) ohne Meldung; die Reihen team, feasts, fishing, share, highlights,
  friends, terrace, save und settings laufen darin fehlerfrei.
- **Spielstände:** ein Stand aus 0.6.0 (volles Stickerheft, eigene Figuren, Medaillen, 163 Löcher) behält beim Laden in 0.7
  jede Zeile, das Heft bleibt voll, das Startguthaben kommt genau einmal. Ein voller Stand aus 0.7 lädt in 0.6.0 und spielt
  dort drei Loch ohne Meldung. Sicherung hin und zurück mit allen neuen Schlüsseln und Geistern von Freunden: Reihe `save`.
- **Leistung** (`--bench`, hohe Grafik, 1280x800, RTX 5090, 0.7.0 und 0.6.0 im Wechsel, je vier Läufe, Median der Bildzeit;
  einzelne Läufe streuen um bis zu 30 %, der Rechner war nicht allein):

  | Fall | 0.7.0 | 0.6.0 |
  |---|---|---|
  | Tag, erster Abschlag | 5,0 ms | 5,4 ms |
  | Nacht | 5,1 | 4,7 |
  | Weihnachten im Winter | 4,1 | 3,9 |
  | Laternenfest (0.6: Herbstabend ohne Fest) | 4,5 | 4,5 |
  | Teamrunde, zwei Begleiter (0.6: zwei Spieler) | 3,8 | 3,6 |
  | Terrasse wie früher | 3,1 | 3,0 |
  | Terrasse voll eingerichtet | 3,0 | 2,7 |
  | Silvester-Finale (dagegen 0.7.0 ohne Silvester, je zwei Läufe) | 3,9 | 3,6 |

- **Angesehen** (Bilder und Bildfolgen): zwei Feste zugleich auf Terrasse und Begleiter-Seite, Finale zu zweit, schönste
  Schläge nach Teamrunde, Silvester, Ostern und Laternenfest, Scorekarten zu viert mit Knopf und Meldungen, HUD mit
  Geist-, Team- und Osterzeile (1280x800, 1280x720 und 2400x1080 mit Touch, gespiegelt, „Sehr groß“), Angeln in der
  Dämmerung und im Schnee, Menüs bei 1280x720 mit „Sehr groß“.
- **Pakete** für 0.7.0: noch nicht gebaut. Bei 0.6.0 enthielten Windows, Linux (WSL) und Android (Emulator, bis zum Titel)
  alle Dateien aus `assets/` und starteten (`docs/PLATFORMS.md`).

## 5. Zu entscheiden

- Soll „Freischalten durch Spielen“ für neue Spieler doch an sein (jetzt: aus, alles offen)?
- Steam: App-ID, Depots und Store-Seite sind nicht eingerichtet.
- Android: auf einem echten Telefon prüfen, ob das Spiel dort läuft (bekannt betroffen ist nur der Emulator).
- **Android-Signatur festlegen:** jede Arbeitskopie macht sich einen eigenen Debug-Schlüssel. Eine APK mit anderem
  Schlüssel lässt sich nicht über eine vorhandene Installation spielen, und Deinstallieren löscht den Spielstand. Für das
  Telefon immer mit demselben, gesicherten Schlüssel bauen (`docs/PLATFORMS.md`).
