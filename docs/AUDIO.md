# Ton: Pegel im Mix

Gemessen mit `tools/loudness.py` (Lautheit nach ITU-R BS.1770, selbst mit numpy/scipy gerechnet; lange Dateien mit
Gating integriert, kurze Effekte als lauteste 400 ms). **Gehört wurde nichts** – die Werte sind Messungen, ob es sich
richtig anfühlt, muss jemand mit Ohren prüfen.

Die Angaben sind „am Ausgang“: Datei bzw. Klang, mal Gewicht aus `src/Mix.cpp`, mal Standard-Lautstärken (Gesamt 0,8,
Musik 0,8, Effekte/Umgebung/Stimmen 1). Die Dateien selbst sind unverändert.

    bin\msvc\Evergreen.exe --audio-test all --out work\audio
    bin\msvc\Evergreen.exe --audio-test raw --out work\audio
    python tools\loudness.py work\audio --compare work\audio\before.json

## Zielwerte

| Gruppe | Ziel (LUFS) | Warum |
|---|---|---|
| Stimme | etwa -18 | die Bezugsgröße: klar über der Musik (-24, unter einer Zeile weitere -4 dB), ohne Jingles zu übertönen |
| Jingles, Applaus | -30 bis -19 | kurze Belohnung, nicht lauter als die Ansage; kleiner Applaus bleibt leise |
| Spiel (Ball, Schläger) | -29 bis -18 | die Rückmeldung zur Eingabe; Wasser war mit -15,7 der Ausreißer |
| Tiere nah (Begleiter) | -28 bis -23 | hörbar, aber unter Schlag und Stimme |
| Menü, Papier | -30 bis -22 | Klicks leise; Auswählen/Zurück waren mit -17 bis -20 laut |
| Musik | -24 | unverändert: unter Stimme und Schlag, über der Umgebung |
| Umgebung, Regen, Tiere fern | -36 bis -24 | Kulisse, unverändert (mindestens 6 dB unter der Stimme) |

`sfx_*` sind bei voller Stärke gemessen; im Spiel sind viele leiser (Stärke < 1).

## Der Schlag in Schichten (0.8)

Lauteste 400 ms in LUFS, vor der Gesamtlautstärke; 0.7 und *Schlagwirkung voll*. Gemischt gerechnet, nicht aufgenommen.

| Treffer | 0.7 | voll |
|---|---|---|
| Driver perfekt | -15,0 | -13,3 (sanft etwa -14,1) |
| Driver gut / mäßig / dünn / fett | | -15,8 / -16,6 / -17,4 / -17,1 |
| Eisen perfekt | -16,4 | -14,5 |
| Eisen gut / mäßig / dünn / fett | | -17,9 / -19,0 / -18,0 / -17,2 |
| Putt perfekt | -25,9 | -23,1 |
| Einlochen | -15,0 | -12,9 |

Der perfekte Driver hat Spitzen von +2,3 dB vor Gesamtlautstärke (0,8) und weichem Begrenzer.

## Vorher / nachher

| group | files | before: median (min .. max) | after: median (min .. max) | loudest peak |
|---|---|---|---|---|
| ambience | 22 | -30.4 (-34.8 .. -24.3) | -30.4 (-34.8 .. -24.3) | 0.24 |
| ambience bed | 7 | -35.2 (-36.4 .. -34.7) | -35.2 (-36.4 .. -34.7) | 0.36 |
| animals (far) | 15 | -30.7 (-36.1 .. -24.8) | -30.7 (-36.1 .. -24.8) | 0.12 |
| animals (near) | 15 | -24.3 (-29.2 .. -19.7) | -24.7 (-27.7 .. -23.0) | 0.34 |
| jingles and gallery | 16 | -19.1 (-30.3 .. -15.0) | -19.9 (-30.3 .. -18.7) | 0.48 |
| menu and paper | 11 | -25.1 (-30.3 .. -17.1) | -25.6 (-30.3 .. -21.8) | 0.24 |
| music | 11 | -24.3 (-24.9 .. -20.3) | -24.3 (-24.9 .. -20.3) | 0.36 |
| music (synth) | 8 | -24.1 (-24.3 .. -20.6) | -24.1 (-24.3 .. -20.6) | 0.35 |
| play (ball, club) | 24 | -22.8 (-28.8 .. -15.7) | -22.8 (-28.8 .. -18.0) | 0.72 |
| rain | 3 | -30.1 (-30.6 .. -29.3) | -30.1 (-30.6 .. -29.3) | 0.27 |
| voice | 411 | -15.9 (-18.2 .. -15.5) | -18.0 (-20.3 .. -17.6) | 0.59 |

| file | before | after |
|---|---|---|
| amb_alpine_afternoon | -31.7 | -31.7 |
| amb_alpine_evening | -31.6 | -31.6 |
| amb_autumn_afternoon | -28.4 | -28.4 |
| amb_autumn_evening | -30.1 | -30.1 |
| amb_breezy | -24.3 | -24.3 |
| amb_creature_bee | -34.2 | -34.2 |
| amb_creature_blackbird | -24.8 | -24.8 |
| amb_creature_bluetit | -34.2 | -34.2 |
| amb_creature_churchbell | -31.2 | -31.2 |
| amb_creature_cowbell | -28.8 | -28.8 |
| amb_creature_cuckoo | -29.9 | -29.9 |
| amb_creature_gull | -28.5 | -28.5 |
| amb_creature_lark | -31.7 | -31.7 |
| amb_creature_marmot | -25.4 | -25.4 |
| amb_creature_raven | -30.2 | -30.2 |
| amb_creature_sheep | -30.7 | -30.7 |
| amb_creature_sparrow | -30.0 | -30.0 |
| amb_creature_swallow | -31.8 | -31.8 |
| amb_creature_tit | -31.5 | -31.5 |
| amb_creature_woodpecker | -36.1 | -36.1 |
| amb_heath_afternoon | -33.3 | -33.3 |
| amb_heath_evening | -29.4 | -29.4 |
| amb_heath_midday | -31.6 | -31.6 |
| amb_lakes_afternoon | -31.9 | -31.9 |
| amb_lakes_evening | -33.5 | -33.5 |
| amb_links_afternoon | -30.1 | -30.1 |
| amb_links_evening | -30.2 | -30.2 |
| amb_orchard_afternoon | -30.8 | -30.8 |
| amb_orchard_evening | -30.5 | -30.5 |
| amb_orchard_midday | -34.8 | -34.8 |
| amb_parkland_afternoon | -29.9 | -29.9 |
| amb_parkland_evening | -32.6 | -32.6 |
| amb_parkland_morning | -28.7 | -28.7 |
| amb_rain_drizzle | -30.6 | -30.6 |
| amb_rain_heavy | -29.3 | -29.3 |
| amb_rain_shower | -30.1 | -30.1 |
| amb_vineyard_afternoon | -32.4 | -32.4 |
| amb_vineyard_evening | -30.2 | -30.2 |
| amb_vineyard_midday | -30.3 | -30.3 |
| amb_vineyard_morning | -30.3 | -30.3 |
| music_alpine | -24.1 | -24.1 |
| music_autumn | -24.3 | -24.3 |
| music_fanfare | -20.6 | -20.6 |
| music_lakes | -24.1 | -24.1 |
| music_links | -24.0 | -24.0 |
| music_orchard | -24.0 | -24.0 |
| music_parkland | -24.2 | -24.2 |
| music_title | -23.7 | -23.7 |
| rawbed_alpine | -36.4 | -36.4 |
| rawbed_autumn | -34.7 | -34.7 |
| rawbed_heath | -35.9 | -35.9 |
| rawbed_lakes | -35.1 | -35.1 |
| rawbed_orchard | -35.2 | -35.2 |
| rawbed_parkland | -35.0 | -35.0 |
| rawbed_vineyard | -35.2 | -35.2 |
| rawmusic_alpine | -24.3 | -24.3 |
| rawmusic_autumn | -24.3 | -24.3 |
| rawmusic_fanfare | -20.3 | -20.3 |
| rawmusic_heath | -24.3 | -24.3 |
| rawmusic_lakes | -24.3 | -24.3 |
| rawmusic_links | -24.3 | -24.3 |
| rawmusic_orchard | -24.3 | -24.3 |
| rawmusic_parkland | -24.3 | -24.3 |
| rawmusic_results | -24.9 | -24.9 |
| rawmusic_title | -23.8 | -23.8 |
| rawmusic_vineyard | -24.3 | -24.3 |
| sfx_applause_l | -21.9 | -21.9 |
| sfx_applause_m | -25.1 | -25.1 |
| sfx_applause_s | -30.3 | -30.3 |
| sfx_aww | -19.4 | -22.4 |
| sfx_badger_huff | -25.3 | -25.3 |
| sfx_ball_pick | -24.6 | -24.6 |
| sfx_bounce | -21.3 | -21.3 |
| sfx_bounce_green | -26.9 | -26.9 |
| sfx_bounce_hard | -28.8 | -28.8 |
| sfx_bounce_rough | -23.6 | -23.6 |
| sfx_cheer | -27.1 | -27.1 |
| sfx_chirp | -21.8 | -24.8 |
| sfx_cup | -18.3 | -18.3 |
| sfx_dog_bark | -23.0 | -23.0 |
| sfx_dog_whine | -19.7 | -23.7 |
| sfx_dog_yip | -29.2 | -26.2 |
| sfx_duck_quack | -25.8 | -25.8 |
| sfx_fanfare_round | -15.7 | -18.7 |
| sfx_flagstick | -18.9 | -18.9 |
| sfx_fox_yip | -20.9 | -23.9 |
| sfx_frog_jump | -24.3 | -24.3 |
| sfx_hedgehog_huff | -29.0 | -26.0 |
| sfx_hedgehog_sniff | -25.6 | -25.6 |
| sfx_hit_iron | -20.9 | -20.9 |
| sfx_hit_putt | -23.4 | -23.4 |
| sfx_hit_sand | -16.8 | -18.8 |
| sfx_hit_wedge | -18.0 | -18.0 |
| sfx_hit_wood | -18.5 | -18.5 |
| sfx_jingle_ace | -16.3 | -19.3 |
| sfx_jingle_birdie | -16.0 | -19.0 |
| sfx_jingle_eagle | -15.0 | -19.0 |
| sfx_jingle_par | -18.9 | -19.9 |
| sfx_leaves | -22.8 | -22.8 |
| sfx_lip_out | -23.3 | -23.3 |
| sfx_menu_back | -19.6 | -25.6 |
| sfx_menu_move | -28.6 | -28.6 |
| sfx_menu_select | -17.1 | -24.1 |
| sfx_meter | -28.6 | -28.6 |
| sfx_meter_confirm | -17.8 | -21.8 |
| sfx_mini_bridge | -22.8 | -22.8 |
| sfx_mini_cup | -20.4 | -20.4 |
| sfx_mini_rail | -23.8 | -23.8 |
| sfx_mini_windmill | -22.8 | -22.8 |
| sfx_motif_bogey | -17.9 | -18.9 |
| sfx_ooh | -22.5 | -22.5 |
| sfx_page_turn | -25.1 | -25.1 |
| sfx_perfect | -17.7 | -19.7 |
| sfx_pet_happy | -21.2 | -24.2 |
| sfx_photo_pin | -30.3 | -30.3 |
| sfx_photo_shutter | -27.3 | -27.3 |
| sfx_plop | -25.8 | -25.8 |
| sfx_quack | -27.7 | -27.7 |
| sfx_roll | -22.2 | -22.2 |
| sfx_sand | -25.9 | -25.9 |
| sfx_sheep_bleat | -24.1 | -24.1 |
| sfx_splash | -15.7 | -18.7 |
| sfx_squeak | -24.7 | -24.7 |
| sfx_squirrel_chitter | -23.5 | -23.5 |
| sfx_sticker_peel | -28.4 | -28.4 |
| sfx_sticker_stick | -28.9 | -28.9 |
| sfx_sting_hole | -19.9 | -19.9 |
| sfx_sting_unlock | -17.3 | -19.3 |
| sfx_swing | -23.1 | -23.1 |
| sfx_toast | -22.4 | -25.4 |
| sfx_trunk | -20.3 | -20.3 |
| sfx_village_bell | -20.3 | -20.3 |
