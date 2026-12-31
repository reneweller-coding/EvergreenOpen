<h1 align="center"><img src="docs/logo.png" width="560" alt="Evergreen Open" /></h1>

<p align="center">
<a href="https://reneweller-coding.itch.io/evergreen-open"><b>itch.io</b></a> ·
<a href="https://github.com/reneweller-coding/EvergreenOpen/releases/latest"><b>Download</b></a> ·
<a href="https://youtu.be/I84c29X2VKQ"><b>Trailer</b></a> ·
<a href="https://youtu.be/_3vymRPHpMk">Gameplay video</a> ·
<a href="docs/README_DE.md">Deutsch</a> ·
<a href="LICENSE">AGPL-3.0</a>
</p>

A cosy arcade golf game. Eight classic courses with woods, lakes, greens and nothing silly in the way, eight round little
golfers with outfits and a favourite shot each, an animal that trots along and holds the flag for you, and a clubhouse
terrace to come home to. Three clicks make a swing, the metres stand on the bar, and the pin is always in the picture.

**Windows, Linux and the Steam Deck**, free and open source under the AGPL-3.0. In English and German. For one to four
players on one device. No accounts, no internet, nothing to buy: every course and golfer is open from the first start.

![Castle View, the tenth hole of the beech wood course](docs/shots/beech.jpg)

> **Early access.** Version 0.9 is complete to play, but it has been tested far more by the computer than by people. If a
> club feels wrong, a text is too small or something breaks, please
> [tell me](https://github.com/reneweller-coding/EvergreenOpen/issues). It becomes 1.0 with your help.

## Download

**[EvergreenOpen-0.9.1-windows-x64.zip](https://github.com/reneweller-coding/EvergreenOpen/releases/download/v0.9.1/EvergreenOpen-0.9.1-windows-x64.zip)**
for Windows 10 and 11: unpack it anywhere and start `Evergreen.exe`, nothing to install. The
**[Linux archive](https://github.com/reneweller-coding/EvergreenOpen/releases/download/v0.9.1/EvergreenOpen-0.9.1-linux-x86_64.tar.gz)**
runs on x86-64 distributions with glibc 2.35 or newer, SteamOS included (add `Evergreen` to Steam as a non-Steam game).
The same packages are on **[itch.io](https://reneweller-coding.itch.io/evergreen-open)**.

Requirements: a graphics chip with OpenGL 3.3; keyboard, mouse or gamepad. The program is not code-signed: Windows'
SmartScreen may warn once ("More info", "Run anyway").

## Videos

| | |
|:---:|:---:|
| [![Trailer](https://img.youtube.com/vi/I84c29X2VKQ/maxresdefault.jpg)](https://youtu.be/I84c29X2VKQ) | [![Gameplay video](https://img.youtube.com/vi/_3vymRPHpMk/maxresdefault.jpg)](https://youtu.be/_3vymRPHpMk) |
| The trailer (one minute) | Gameplay (several minutes, the game's autopilot at the controls) |

## Pictures

| | |
|:---:|:---:|
| ![Lindenhain](docs/shots/park.jpg) | ![Silbersee](docs/shots/lakes.jpg) |
| Lindenhain, the parkland | Silbersee, lakes and firs |
| ![Dünenkamm](docs/shots/dune.jpg) | ![Almwiese](docs/shots/alm.jpg) |
| Dünenkamm, links on the coast | Almwiese, up in the mountains |
| ![Kirschgarten](docs/shots/cherry.jpg) | ![Heidekamp](docs/shots/heath.jpg) |
| Kirschgarten, an orchard in blossom | Heidekamp, the heath |
| ![Rebenhang](docs/shots/vine.jpg) | ![Winter](docs/shots/winter.jpg) |
| Rebenhang, a vineyard above the river | Every course knows four seasons |
| ![Putting](docs/shots/putt.jpg) | ![The terrace](docs/shots/title.jpg) |
| The green shows its slopes | The clubhouse terrace |

## The game

- **A swing you can read:** click, hold the power, hit the green field. The bar carries metres, a flag marks the pin, and the
  preview shows flight, bounce and roll. Prefer to pull? The stick, the mouse or a finger can draw the club back instead.
- **Eight courses, 144 holes:** parkland, lakes, links, an autumn wood, mountains, an orchard, heath and vineyard, each in its
  own light. One signature hole per course asks a question at the tee: safely round, or boldly across?
- **Eight golfers and up to four of your own** from the editor, with outfits, voices and a favourite shot that fills up with
  good hits: the stopper, the bender around the trees, the calm putt with the whole line.
- **Companions:** a dachshund, a badger, a fox cub, a hedgehog, a duck or a lamb walks with you, holds the flag, sniffs the wind,
  comforts you after a bogey and learns tricks. You can pet it. You should.
- **Weather and seasons:** drifting clouds, summer showers with a rainbow, morning mist, a golden evening, snow, and rounds
  under the stars with lanterns along the way.
- **Something to win:** stroke play and match play against sixteen friends of the tour who each have a story to tell, a season
  over all eight courses, spectators at the last holes.
- **Something to do together:** one to four players take turns, or play as a team, alternately or with the best ball. Alone, the
  computer is your partner.
- **Something for in between:** a hole of the day (the same for everybody, without internet), nine lanes of minigolf in the
  club garden, target games, a driving range, a walk over the course without counting, a rod by the water.
- **A sticker book** with 23 animals and many small moments, 34 achievements, a terrace to furnish with 44 pieces, a photo mode
  with frames and little tasks, and four small feasts that come by themselves.
- **As easy as you like:** three difficulties and single aids for club, aim and green; a colour-blind mode, larger text,
  left-handed golfers, no button-mashing anywhere.

## Controls

| | Keyboard / mouse | Gamepad / Steam Deck |
|---|---|---|
| Aim | left/right arrow | left stick |
| Club | up/down arrow, wheel | D-pad |
| Swing | Space, left button | A |
| Kind of shot | Tab | X |
| Spin | W A S D | right stick |
| Power shot / favourite shot | Q / E | RB / RB once more |
| Look at the landing spot | C | Y |
| Aim at the pin | F | press the right stick |
| Take a shot back | M | press the left stick |
| Pet your companion | H | LT |
| Photo mode | F12 | View |
| Pause | Esc | Menu |

Everything can be rebound under *Options > Controls*. Settings, records and the sticker book live in `%APPDATA%\Evergreen`
(Windows) or `~/.config/evergreen` (Linux); *Options > Back up your game* puts them into one file for another device. The game
sends nothing anywhere.

## Building

    cmake --preset msvc                       # Windows, Visual Studio with C++20
    cmake --build build/msvc --config Release # bin\msvc\Evergreen.exe

    cmake --preset linux && cmake --build build/linux   # Linux, gcc 11 or newer

    Evergreen --sim --check                   # the checks, without a window

C++20 on raylib 5.5 (its sources are in `third_party/raylib`, no download). Courses, figures, animals, plants and most sounds are
built in code. How it hangs together: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md); what is untested or weak:
[docs/OPEN_POINTS.md](docs/OPEN_POINTS.md) (German); everything in detail, with the history of the versions, in German:
[docs/README_DE.md](docs/README_DE.md). There is an Android version in the sources; it is not released yet.

## Credits and licence

[docs/CREDITS.txt](docs/CREDITS.txt) lists what the game is made from: raylib, the Quaternius animation library, the Barlow typeface,
and the AI models used for music (ACE-Step 1.5), voices (Qwen3-TTS), some sounds (Stable Audio Open 1.0) and two ground textures
(FLUX.2 [dev]), all run on the author's own computer. The code was written together with Claude, an AI model by Anthropic. The
licences are in the game under *Options > About the game* and in `assets/licenses/licenses.txt`.

Evergreen Open is free software under the GNU Affero General Public License 3.0 ([LICENSE](LICENSE)): use it, change it, pass it on,
with the source of what you change.
