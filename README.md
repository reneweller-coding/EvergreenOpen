# Evergreen Open

Ein gemütliches Arcade-Golfspiel: Drei-Klick-Schwung, warme Parklandschaften, freundliche Figuren. C++20 mit
raylib 5.5, für Windows und Linux (Steam Deck), später Android. Der Plan steht in `docs/PLAN.md`, der Aufbau des Codes
in `docs/ARCHITECTURE.md`.

## Bauen und starten

    .\build.ps1 -Test -Run

oder von Hand:

    cmake --preset msvc
    cmake --build --preset msvc --parallel 8
    ctest --preset msvc
    bin\msvc\Evergreen.exe

## Steuerung

| Was | Tastatur/Maus | Gamepad |
|---|---|---|
| Zielen | Pfeil links/rechts | linker Stick |
| Schläger | Pfeil hoch/runter, Mausrad | Steuerkreuz hoch/runter |
| Schwung (Start, Kraft, Treffpunkt) | Leertaste, Enter, linke Maustaste | A |
| Schlagart | Tab | X |
| Treffpunkt am Ball (Spin) | W A S D | rechter Stick |
| Power-Schlag | Q | RB |
| Blick zum Landepunkt | C | Y |
| Ball schneller rollen lassen | X (halten) | LB |
| Pause / zurück | Esc | Start / B |

## Stand (Welle 0)

- Platz *Lindenhain* mit drei Löchern: Lindenteich (Par 3 über einen Teich), Waldknick (Par 4, Dogleg durch den
  Wald), Bachlauf (Par 5 entlang eines Bachs).
- Zwei Golfer (Ole, Tilda), drei Schwierigkeitsgrade, einzeln schaltbare Hilfen, Deutsch und Englisch.
- Schnelle Runde mit Scorekarte, Demo (`--demo`), Prüfungen ohne Fenster (`--sim --check`).
