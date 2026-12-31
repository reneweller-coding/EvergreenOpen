# Evergreen Open – architecture

The foundation ("wave 0") of an original, cosy arcade golf game. C++20 on raylib 5.5 (sources in
`third_party/raylib`), CMake presets `msvc` and `linux`, code style in `docs/STYLE.md`, product plan in
`docs/PLAN.md` (German).

## Build, run, test

    cmake --preset msvc
    cmake --build --preset msvc --parallel 8      # at most 8 jobs: the machine is shared
    ctest --preset msvc                           # the sim suites: physics, holes, settings
    .\build.ps1 -Test -Run                        # all of it in one go

The game lands in `bin/msvc/Evergreen.exe`; assets are read from `assets/` beside the exe, else from the source tree.

## Module map (`src/`)

| Module | What it does | Needs a window |
|---|---|---|
| `main` | command line, window (hidden for test runs), game loop, `--sim`, `--skeleton` | – |
| `CommandLine` | what `--help`, `--version` and a wrong option say, before anything is opened | no |
| `Config` | `SettingsS` (incl. `AssistsS`), `DifficultyS`, `LaunchS`, settings folder and file | no |
| `Lang` | `L( "deutsch", "english" )` for every shown text | no |
| `Master`, `MasterPlay.cpp`, `MasterMarks.cpp`, `StickerArtMaster.cpp` | the master holes: the two ways and the gate; lines on the map and in the flyover, legend, hint, the bold way done; the tee board and the landmarks (solid ones: `masterObstacles()`); their stickers (see "A master hole") | `Master.cpp`: no; the others: yes |
| `Course`, `Holes_*.cpp` | hole data (`HoleSpecS`), course data (`CourseSpecS`), the course registry | no |
| `Surface` | `SurfaceE` and how each surface plays (bounce, grip, rolling, meter window, distance) | no |
| `Terrain` | builds the height grid, surface map, water levels, trees from a `HoleSpecS`; `heightAt`, `normalAt`, `surfaceAt`, `waterLevelAt` | no |
| `Grass`, `GrassShaders.h` | the grass of a hole: edges as distance fields, stripes, blades round the camera, gusts, the places pressed down (see "The grass"); only reads the `Terrain` | yes |
| `Ball` | ball physics in fixed steps (drag, Magnus, wind, bounce/roll, slopes, trees, flagstick, cup and lip-outs, water) | no |
| `Clubs` | the 14 clubs; ball speed per carry, calibrated by flying the ball once | no |
| `Wind` | hole wind with gusts and a height profile | no |
| `Shot` | shot setup, three-click `SwingMeter` (two-click assist; the drawn swing sets it), `computeLaunch`, club/type suggestions | no |
| `Favourite`, `SwingStick`, `Impact` | the eight favourite shots and their charge; the drawn swing's measure; what a strike does to picture, sound and hand (see "The strike, the drawn swing, the favourite shots") | no; `Impact`'s layer: yes |
| `Rumble` | the gamepad's motors by platform (XInput, evdev; none on Android) | no |
| `GameSwing.cpp`, `SwingStage.h`, `SwingHud` | the three of them in the game: the stage kept per round, the hooks, the two slips | yes |
| `Round` | `HolePlay` (strokes, penalties, drops, holing out, pick-up at triple par, gimmies, mulligans, putts/fairway/GIR counters), `RoundS` (1-4 players, per-player `HoleScoreS` cards, honour order), `nextToPlay()` (turn order), game-mode registry | no |
| `Records`, `Achievements`, `Album`, `CritterAlbum` | personal records and statistics in `SettingsS`; ~30 achievements, `achievementUnlock()`, toasts; the album registry with the sources "courses" (`Album.cpp`), "critters" (`CritterAlbum.cpp`) and "moments" (`Stickers.cpp`) | no |
| `Daily`, `MenuDaily.cpp` | the daily round ("Tagesrunde"): a date's hole, pin, wind, weather, tee time and season; the day's best and the streak; its page (see "Daily round, ghost, statistics, medals") | no; page: yes |
| `Ghost`, `GhostPlay` | the ghost ball: recorded ball paths, packing, the files; following the round and drawing it | no; `GhostPlay`: yes |
| `WeekCup`, `WeekCupShelf.cpp` | the weekly cup ("Wochenpokal"): the week, what a day counts, catching up, the cups won; the cups on their bracket beside the trophy shelf (see "The weekly cup") | no; shelf: yes |
| `GhostShare`, `MenuGhosts.cpp`, `Documents.cpp` | ghosts as `.evghost` files: writing, reading and checking a stranger's file; the page `PageE::GHOSTS`; opening the folder (see "Ghosts from friends") | no; page: yes |
| `Highlights`, `HighlightShow` | the round's best shots: collecting, choosing three, planning the cameras; the show behind the scorecard's button (see "The best shots") | no; show: yes |
| `Stats`, `MenuStats.cpp` | the statistics per course and overall, the medals; their page | no; page: yes |
| `TeamPlay`, `GameTeam`, `TeamHud`, `MenuTeam.cpp` | playing together ("Spielart"): the rules, the computer partner and the team records; the partner's figure, the high five and the choice of the best ball; the HUD line and the choice's cards; the setup's rows (see "Team rounds") | rules: no |
| `BallLook` | the ball's looks (twelve colours and patterns) and trails (ten), what opens them, their readability on every ground and the halo rim, the balls' meshes, the particle trails (a decor layer) | meshes: yes |
| `MiniEvents` | the little joys: each course's hole-out moment and the rare mini-events (squirrel, duck, mole, butterfly) in a decor layer of their own; `MiniDirector` and `SquirrelScriptS` (the rules, no GPU) | layer: yes |
| `Stickers`, `StickerArt`, `MenuStickers.cpp` | the sticker book: pages (a course's animals, five of moments), found and stuck stickers, the moments (`stickerMoment()`), `stickerPageComplete()`; the stickers drawn in code; the book's page and the clubhouse's notice board page | logic no, art yes |
| `Clubhouse`, `ClubhouseNotes.cpp` | the title's and the main menu's terrace (meshes on a worker, a site on the hole, its life, the board's polaroids); what it remembers, the trophy shelf, the board's notes (window-free) | yes |
| `Terrace`, `TerraceItems`, `TerraceDecor`, `TerraceMates` | the furnished terrace: places, pieces, acorns and choices (window-free); the pieces' shapes; their meshes merged on a worker; the companions in their beds and on the page's stage (see "The furnished terrace") | model no, art yes |
| `Friends`, `GameFriends.cpp`, `CompanionRig.h`, `Critter_Tricks.cpp` | the friendship's hearts and the companions' tricks: points and table (window-free), what a hole and a pat add, the motions | points no, motions yes |
| `Xmas`, `XmasDecor`, `XmasProps`, `ClubhouseXmas` | Christmas time: whether it is (date, setting, switch), the courses' decoration (plan without GPU + decor layer), the things' shapes, the terrace (see "Christmas time") | logic and plan no, art yes |
| `Feasts`, `FeastDecor`, `FeastProps`, `FeastHud`, `Fireworks`, `ClubhouseFeasts`, `MenuFeasts.cpp` | the feasts through the year: dates and rules, what stands on a hole, the shapes, the basket's line, New Year's rockets, the terrace, the options page | rules and plans no, drawing yes |
| `Obstacles`, `GroundSpots`, `Wobble.h` | the solid things on a hole and the free drop beside them, where such things may stand, how they sway | no |
| `Crowd`, `CrowdGame` | the spectators: who comes to a hole, where they stand, their soft bodies, who would be in a camera's way; what the running round says about it | no |
| `CrowdWear`, `CrowdActing`, `CrowdMesh`, `CrowdShaders.h`, `CrowdLayer`, `CrowdSound` | what they wear and hold, what they do, their pieces, the shading, the decor layer that draws them, their side of the applause (see "Spectators") | wear, acting, sound: no; drawing: yes |
| `Story`, `StoryTexts`, `StoryGame`, `StoryPage.cpp`, `StoryStickers` | the rivals' stories: how far each is told, the lines around a round; the texts; what a competition sets off, the cards on the screen; the page `PageE::TOUR_FRIENDS`; the sticker page "On the tour" (see "The rivals' stories") | rules and texts: no |
| `PhotoFrames` | the photo mode's filters, frames and buttons | yes |
| `PhotoPad` | the photo mode's fingers: the stick, the zoom buttons, looking around, the pinch (on given fingers) | no; `draw()`: yes |
| `Scorecard` | the classic card (out/in/total, circles and squares), sums, verdicts | draw: yes |
| `Menu`, `MenuPages`, `MenuUtil.h` | the menu pages (title, main, setup, characters, sticker book/achievements/records, the clubhouse's notice board, options, pause, how-to) | yes |
| `Autopilot` | computer golfer: plans by simulating candidate shots, swings with skill-dependent errors | no |
| `Characters` | `CharacterS` (stats, colours) and the character registry | no |
| `Sim`, `Sim_*.cpp` | the checks without a window, suite registry | no |
| `Renderer`, `Shaders.h` | lit/instanced/skinned programs, shadow map, sky, HDR + bloom + tone curve + warm grade | yes |
| `Scenery` | meshes of a hole: ground chunks (fine around the green), water, instanced trees, flag, cup, tee markers, backdrop | yes |
| `Golfer`, `Skin` | the golfer on the Quaternius skeleton with the procedural swing and putting stroke, reactions, faces | yes |
| `FigureBody`, `FigureMesh`, `Outfit`, `FigureShaders.h` | the round toy bodies built as one skinned mesh per character (clothes, hair, headwear), the painted face, cel shading | yes |
| `CameraRig` | aim, follow, landing, side, green-side, putt, flyover (green back to the tee), closeup, title, free cameras; `clearView()`, `sees()` | yes |
| `Showcase` | the presentation: per-shot camera choice, slow motion near the cup, instant replays (depth of field), banners, shot tags, distance read-out, longest-drive markers, confetti, divots, photo mode (F12) | yes |
| `Decor` | the decoration/critter seam and the foundation's furniture layer | yes |
| `Audio` | the engine: mixes event sounds (`SoundE`), the ambience and the music, three mixer volumes + master | audio device |
| `Synth`, `Sfx`, `Ambience`, `Music` | the sound itself, all synthesized in code: building blocks and instruments, the event recipes, the soundscapes, the scores and the band | no |
| `Samples` | the generated short sounds and the rain loop (OGG through raylib's decoder), standing in for a recipe where they were judged clearly more natural | assets |
| `Voice` | the spoken lines: which line next (queue, variants), the shot's classification, the game's hooks | no |
| `AudioTest` | `--audio-test`: every sound, ambience and piece as a WAV file; the generated music and voices listed | no |
| `Input` | keyboard/mouse/gamepad onto abstract `ActionE`s (touch later fills the same `InputS`) | yes |
| `Ui`, `GameHud` | text and panels; the HUD element registry, minimap, the weather pill under it | yes |
| `HudStyle.h`, `HudSlim`, `HudBall`, `CosyHud` | the slim display: its handwriting, its pieces, the ring round the ball at address, the panels of minigolf, walk and fishing in it | yes |
| `Touch`, `TouchSlim` | the touch controls; the slim display's layout of them | partly |
| `Cosy`, `Minigolf*`, `Walk`, `TargetGames`, `MenuCosy` | "Gemütlich spielen": minigolf in the clubhouse garden, the walk, the target games, their menu page (see "Cosy play") | partly |
| `Fishing`, `WalkFishing`, `GolferFishing`, `FishMesh`, `StickerArtFish` | fishing on the walk: what swims where, the places by the water and the calm game; its picture and panels; the figure's poses; the fish and the tackle; the stickers (see "Fishing") | `Fishing`: no; the others: yes |
| `Game`, `GamePage.cpp`, `GameSoak.cpp` | the flow: menus, intro flyover, aim, swing, flight, result, hole done, scorecard, pause; hot seat (a player with the same character as an earlier one wears another outfit: `playerOutfit()`); `--page` sample screens; `--soak` | yes |

Coordinates: metres, y up. A hole's own frame is the world frame: +z runs from the tee towards the green, +x is the
player's LEFT (looking down the hole). Aim yaw is the angle from +z towards +x. The golfer's model space has x towards
the target, y up, z towards the ball (see `Golfer.h`).

## The seams

`evergreen_core` is a CMake **OBJECT** library, so every object file is linked into the exe and static registrar
objects always run. All registries sort by an explicit `m_order`, so the static-initialisation order does not matter.
New files under `src/` are picked up by the glob (re-run `cmake --preset msvc`).

### A course or a hole

Courses live one per file, `src/Holes_<Name>.cpp` (see `src/Holes_Lindenhain.cpp`):

```cpp
CourseSpecS silbersee() { CourseSpecS c; c.m_id = "silbersee"; c.m_order = 1; ...; c.m_holes = { ... }; return c; }
const CourseRegistrarS g_silbersee( &silbersee );
```

Read with `courseCount()`, `course( i )`, `holeName()`, `courseName()`, `holeLength()`. A `HoleSpecS` holds tees,
the fairway centre line (`FairwayPointS`: position, width, terrain height; width 0 = no fairway, e.g. over a pond),
`GreenS` (outline with lobes, pin, tilt, bumps, stripe direction), bunkers, ponds, streams, water bands, tree groups,
forest edges, hills, a path, decor spots, wind, par, out-of-bounds distance, bank slope, roughness and a seed (the
registry stamps the course's `ThemeE` and woods' conifer share on each hole: the trees' forms come from them). The
`holes` sim suite checks every registered hole automatically (dry tee and pin, puttable pin area, reachable fairway, the
computer's average within par + 2, never stuck, a water band one level all along without gaps and with banks without
cliffs); add a tee/green/water/tree layout and run `--sim --check --suite holes`.

### A master hole

One hole a course has a real choice, `HoleSpecS::m_master` (`MasterS` in `Course.h`), filled in the `Holes_*.cpp` file:

```cpp
makeMaster( h, { { -24, 200 } }, { { 78, 240 } }, { 26, 206 }, { 104, 214 }, "Meisterloch: ...", "Master hole: ..." );
setMark( h, "temple", 108, 166, 215, 14 );   // landmark, x, z, angle, radius without trees
addClearing( h, 40, 78, 14 );                // no trees in a sight line
addPlateau( h, 24, 212, 15, 27, 19.5f, 0, 11 );   // level ground with steep faces (terraces)
```

The safe way's landing spots, the bold way's, and the **gate**: a line over the trouble that the bold stroke has to cross.
All of it is optional data: a hole without `m_master`, plateaus and clearings is built to the bit as before (`terrain`:
`EVERGREEN_FINGERPRINTS=1` lists every hole's own fingerprint; only the eight differ from 0.7).

- **Shown:** `masterMapLines()` (map), `masterWaysDraw()` and `masterCamera()` (flyover, 1.4 times as long), the legend (HUD
  element `master`), the board at the tee and the landmark (a decor layer, `MasterMarks.cpp`; table `Marks[]`: builder,
  size, scale on the course). The hint comes once a course (`stat:master_hint:<course id>`).
- **Bold way done:** `masterFlight()` watches the player's stroke: struck from clearly farther than the last safe spot
  (`masterFromAfar()`), over the gate (`masterGateCrossed()`), ended in play within 45 m of a bold spot or the green
  (`masterBoldDone()`). It finds the sticker `moment:master_<course id>`; page `page:master` (extra) = `REWARD_MASTER_PLATE`
  (17) and the ball `BallLookE::MASTER_GOLD` (15).
- **Old ghosts:** `ghostFits()` compares where a ghost's balls lay with the ground there; half a metre off and the ghost stays
  away on that hole.
- **Is it worth it?** Suite `master`. `Autopilot::setRoute()` sends a computer golfer along a way (the full strokes are drawn
  to the next spot; the bold one only when it is in reach, laying up only when the green is). It checks all eight together
  (20 rounds a way and level, about 15 s): a single hole needs some 400 rounds to be sure to 0.06 strokes. For one hole:

      set EVERGREEN_SIM_COURSES=3
      set EVERGREEN_MASTER_ROUNDS=400
      bin\msvc\Evergreen.exe --sim --suite master

  `EVERGREEN_MASTER_SHOTS=1` prints every stroke's end. What the measuring taught: water far to the side of the line (8 to 11
  degrees) costs beginners and hardly touches good golfers; whatever brings the ball nearer to the green helps both alike;
  a very broad safe way helps beginners only.
- **Looking:** `--critter-closeup master:mark` or `master:sign` with `--angle DEG`.

**Water bands** (`WaterBandS`): a river or the sea as one sheet of water. `m_path` is the centre line (`BandPointS`:
position and full width), in the current's direction; `m_level` one level for the whole band (`WaterBandS::FromTerrain`:
the low quarter of the ground along both shores, less 0.35 m); `m_depth` the bed below it; `m_bank` how far the banks
blend into the terrain (plus 2.5 m per metre of height they make up: the ground near the shore is lowered or raised to
just above the level, never under the green or a tee); `m_sway` how far the shoreline sways; `m_flow` the current (0..1,
the water shader's drift and glitter run downstream, per vertex); `m_sea` surf on the shore instead. The `Terrain` puts
them into its coarse fields (signed distance to the shore, level, current), so the ball reads a band like a pond
(`surfaceAt` WATER, `waterLevelAt` its level). Rebenhang's river (`river()`) and Duenenkamm's sea (`sea()`) are bands;
on the vineyard the willows stand on their banks and the barge glides up and down the hole's river.

### A character

```cpp
CharacterS mira() { CharacterS c; c.m_id = "mira"; c.m_name = "Mira"; c.m_order = 2; c.m_power = 0.55f; ...; return c; }
const CharacterRegistrarS g_mira( &mira );
```

Stats are 0..1, 0.5 average (power 0.5 → driver carry 230 m). `character( i )`, `characterCount()`. The looks go
through `Golfer::draw( renderer, world, character )`; the characters agent can replace `Golfer`'s insides (proportions,
cel shading, outfits) behind `Golfer::update( const SwingPoseS &, const CharacterS &, dt )`, `draw`, `ballOffset`.

**Faces** (`FigureShaders.h`, `paintFace()`; the figures' own shapes in `Characters.cpp`; `GolferMoves.cpp`,
`GolferFishing.cpp` the expressions). The face is painted in the fragment shader from `Golfer::ExprS` (eyes, brows,
mouth, blush). From further away it is drawn like a caricature: `px` is the head's angle a pixel covers, `away` goes 0
close up .. 1 at a head of some fifty pixels; no stroke gets thinner than the picture can show, and brows, mouth, nose
and what they say grow with `away`. `SwingPoseS::m_gaze`/`m_gazeW` is what the eyes follow (model space: the ball in
flight, a float, a catch); each golfer blinks in a rhythm of their own. **Look at them** with `tools/face_sheet.py EXE
OUTDIR both` (env `EVERGREEN_FACESHEET=near|far`, `FaceSheet.*`): eight golfers and two custom ones, nine moments, from
1.7 m and from 8 m, always the same camera, so before and after can be laid side by side.

The custom golfers (`CharacterEditor.*`): a `CustomS` is one choice per `FieldE` (body, face, hair, clothes, habits,
stats as points: `StatBudget` 22, at most `StatMaxPoints` 10 each, `StatBase` 0.30 + `StatStep` 0.04 a point, so never
stronger than the best built-in; the settings suite checks it). Settings keys `custom0`..`custom3`, compact
`1|Name|v0.v1...` in `FieldE`'s order (append fields, never reorder). `customLoadAll()` puts them into the registry after
the built-in ones (`setCustomCharacters()`, ids `custom0`... by slot, slots packed to the front; `customRemove()` moves the
later ones and the players up). `CharacterS::m_rev` (a hash of the choices) makes `Golfer` rebuild a changed figure. The
editor pages are `PageE::EDITOR` / `EDITOR_NAME` (`MenuEditor.cpp`); `Menu::previewGolfer()` / `previewAction()` tell the
game what to show in 3D.

The album rewards (`CritterAlbum.h`, `AlbumRewardE`): `themeCritters( theme )` lists a landscape's animals; all of them
found earns its reward (`albumRewardEarned()`), `albumRewardOpen()` is earned or "Alles freigeschaltet"; announced once
by `albumRewardsCheck()` (stats `reward:<n>`; the golden trail keeps `reward:6`, Heidekamp's and Rebenhang's are
`reward:7` and `reward:8`; achievement `album_reward`). The eight pieces (HeadwearE EARHAT, SOUWESTER, SKIPPER, WOOLHAT,
STRAWHAT; pattern 5 acorns; ACC_EDELWEISS, ACC_BLOSSOM) are choices in the editor and, for the built-in golfers, extra
outfits after their own (`baseOutfitCount()`, `outfitReward()`, `nextOutfit()` skips locked ones). Every animal: the
golden ball trail (settings `golden_trail`, `goldenTrailOn()`).

### Little joys (PLAN_0.5 1D)

**Ball looks** (`BallLook.*`): `BallLookE` classic, rose, sky, lemon, lilac (free), ladybird, strawberry, tennis ball,
snowball; `BallTrailE` none, soft (default), blossoms, leaves, little stars, soap bubbles, golden. Chosen per player in
the play setup (rows "Ball" and "Spur" under each player, `BALL_PICK`), kept as `ball0..ball3`, `trail0..trail3`. The
locked ones open with a course's album page (`ballPageDone( AlbumRewardE )`: ladybird Lindenhain, bubbles Silbersee,
tennis Dünenkamm, leaves Goldbuche, snowball Almwiese or any winter setup, strawberry Kirschgarten, stars Heidekamp,
blossoms Rebenhang, golden every animal) or "Alles freigeschaltet"; `ballPageDone()` asks the sticker book
(`stickerPageComplete()` of the page whose `m_reward` it is; the golden trail, without a page, `albumRewardEarned()`). `golden_trail` on turns the soft trail golden. The looks are vertex colours on a fine sphere
(one mesh each, `ballLooksInit()`), rolled with the ball (`ballRoll()`); other players' balls show their own look.
Readability: `ballGroundColours()` lists how each surface looks per season and landscape, `ballReadable()` (WCAG
contrast 1.6 or CIELAB distance 35), `ballHalo()` picks a dark or light rim where a look is too like its ground (a white
ball in snowy rough or a bunker), drawn as a back-face shell (`ballDrawRim()`); env `EVERGREEN_BALL_HALO=1` draws it
everywhere. On mown grass in the sun a light ball gets a fine dark edge instead (`ballEdge()`, `ballDrawEdge()`: 1.2 pixels
at 800 lines), none in the shade and none in the air. The trails: the soft and golden ribbons as before, the others a faint ribbon and particles along the path
(`BallTrailLayer`).

**Hole-out moments** (`MiniEvents.cpp`, half a second after `HOLED`): Lindenhain sparrows flutter up (`CHIRP`),
Silbersee a fish jumps from the nearest open water with splash rings (`PLOP`), Dünenkamm three gulls glide in and circle
crying, Goldbuche a gust brings leaves down over the green from the nearest broadleaf (`LEAVES`), Almwiese a marmot pops
out of a mound and whistles, Kirschgarten petals burst from the cup (a soft `PERFECT` chime), Heidekamp a sheep bleats
twice and bees rise (`SHEEP_BLEAT`), Rebenhang the village bell rings three times (`VILLAGE_BELL`). In winter the fish,
the marmot and the bees sleep (sparrows stand in), leaves and petals turn to snow. At Christmas time snow falls on the green to small bells (`SLEIGH_BELLS`) before the
course's own moment (Kirschgarten and Rebenhang: instead of it).

**Mini-events** (setting `surprises`, setup row "Kleine Überraschungen", on by default): each once a round at most, by
the round's dice (`joysRoundStart()`), for the player's own turns, never started during the swing or the flight
(`JoyPlayS::m_busy`); one under way ends when the swing starts. The squirrel: 14 s hesitating on the tee, it hops over,
takes the ball (the game does not draw it, `joysBallHidden()`; the ball itself is never touched), sits with it a few
metres off, lowers its ears and brings it back; the swing waits meanwhile (`joysHoldSwing()`), pressing swing makes it
hurry back (`joysHurry()`). The duck: a putt aimed for 2.5 s, it waddles in beside the line (never across it), bows,
waits and watches the putt, then waddles off. The mole: a putt stopping within 2.5 m, a molehill rises behind and beside
the ball, the mole peeks and shakes its head, and both sink again. The butterfly: a putt aimed for 5 s, it lands on the
ball and flies off when the swing starts. The animals are the critters' own models and moves (`kindOps()`, their states
driven from the layer; the layer moves them itself where the kinds may not walk: the tee box, the green), sculpted on a
worker thread three seconds into the run and uploaded on the main thread. Game hooks: `joysSetPlay()` each frame before
the decor layers move, `joysRoundStart()` in `startRound()`, `joysHoldSwing()`/`joysHurry()` at the swing,
`joysBallHidden()` in `drawScene()`. The states and rig nodes the layer drives are the kinds' own enums, public in
`CritterRigs.h` (append, never reorder: the kinds' files use the same ones).

### A sound

Add an entry to `SoundE` (`src/Audio.h`, before `COUNT`), a name in `soundName()` and a recipe in `renderSfx()`'s switch
(`src/Sfx.cpp`), and call `m_audio.play( SoundE::X, strength )` where it happens. Ambience: `setScene( theme, mood, wind,
pond, stream )` once a hole is loaded (`setAmbience` is the old, smaller call); music: `setMusic( MusicE )`. See
"Sound" below.

### A game mode

```cpp
GameModeS nineHoles() { GameModeS m; m.m_id = "nine"; m.m_nameDe = "9 Loch"; m.m_nameEn = "9 holes"; m.m_order = 1;
    m.m_setup = []( int c ) { RoundS r; r.m_course = c; for ( int i = 0; i < 9; ++i ) r.m_holes.push_back( i ); return r; };
    return m; }
const GameModeRegistrarS g_nine( &nineHoles );
```

The title menu lists `gameModeCount()` modes (left/right on the first line). A mode with more than a list of holes
(match play, rivals, hot seat) extends `RoundS` and `Game::finishHole()`.

### A HUD element

```cpp
void drawStreak( const HudContextS &h ) { h.m_ui->text( ..., ... ); }
const HudRegistrarS g_streak( "streak", 70, &drawStreak );
```

`HudContextS` (`src/GameHud.h`) is a read-only snapshot of what the game shows (hole, strokes, wind, setup, meter,
round, minimap, banner, flags). Built-in orders: hole 10, wind 20, shot 30, impact point 40, meter 50, minimap 60,
banner 80, hints 90. While aiming the toasts go left under the hole panel
(`m_toastX`, `m_toastY`), else clear of the pin beacon (`beaconPlace()`); with touch (`m_touchControls`) the wind gauge,
the edge arrow, the weather pill and the water hint keep clear of the buttons (`clearOfTouch()`); the water hint also of
the panels. A message (`say()`: "Mats hat die Ehre") goes under a standing note; the key line sits right of the shot panel
and takes two lines when it is long. Paused on a phone the hole panel moves right of the Back circle (`HudContextS::m_left`).
What belongs to the hole panel (the ghost, the daily round, a match, a drill) hangs under it, with touch beside it, up to
the wind gauge (`holeLineRect()`).

Two displays (`SettingsS::m_hudStyle`, key `hud_style`, option "Anzeige", device's own in a backup): the slim one (0, the
default, `src/HudSlim.cpp`, ids `slim:...`) and the detailed panels (1). `slimHud()` decides (`HudContextS::m_slim`; with
touch too); `drawHud()` leaves out the other one's elements, whatever is in
neither list shows in both. The slim handwriting is `src/HudStyle.h` (`hud::glass()`, the text colours, `hud::strip()` the
places along the lower edge): draw new things with it. The key card shows on the first three holes (`stat:holes`) and
after 14 s without input (`m_idle`), the weather for 4.5 s on the tee, on a change and before each shot it matters for.
`HudContextS::m_figure` is where the golfer stands in the picture, `hud::keysPlace()` the key card: marks keep clear of both.
The aiming and putting cameras compose the picture (`standPlace()` in `CameraRig.cpp`): the shoes on `hudFootLine()` over the
lower panels, the golfer two fifths aside (a left-hander on the right; nearer the middle beside touch buttons:
`CamInputS::m_corner`), the horizon in the upper half; of the places in `tries[]` the first that sees ball and golfer from shoes to
hat: closer, higher, low under the crowns, at last turned round the ball. Never inside a crown as drawn (`inCrown()`), never
lifted over a tree. `HudBall.cpp` draws the ring round the ball while a club head stands before it.
The fixed cameras (LANDING, GREENSIDE) take the first place that sees the landing, the ball coming in and the whole roll
(`CamInputS::m_rest`) with no bird house, hut or vines before it (`thingBefore()`); while the ball moves `keepInSight()` lifts
them and SIDE over what hides it, or cuts to another place. GREENSIDE never looks down more steeply than 24 degrees
(`GreenSteep`), has ball and hole within 56 (`GreenApart`) and counts the high grass before a lying ball (`overGrass()`); a
place with spectators close before it (`crowdClose()`) loses points, but never against one that sees the ball better.
Suite: `camera` (1050 balls in the rough on all courses; the green's camera: steepness, ball hidden, ball or hole outside).

**The column.** Everything that says something for a while stands under the hole's line, one under the other, in the order
of the registry: `hud::slip()` for lines, `hud::underHole()` for a piece of one's own size (`drawHud()` starts it with
`hud::beginColumn()`, the cosy modes do so themselves). It keeps clear of the touch buttons (`HudContextS::m_thumbs`) and says
what it took (`underHoleTaken()`). A new note goes there, never over the middle. A message while aiming (`banner()`) goes there
too; after the shot it stands beside the flag, never on it.

**Shared pieces.** `hud::powerBar()`, `powerSet()`, `powerMarker()` are the bar of the shot, the putt and minigolf;
`hud::keyCard()` the list of keys (rows with the names of keyboard or gamepad); `hud::panelLook()` gives a cosy mode glass or
paper, as the player's display is.

**The smallest letters.** `Ui::LeastText` = 18 design pixels (800 lines) is the floor in the whole game: 2 mm on the Deck; on a
phone `slimTouchScale()` enlarges the display until they are 2.05 mm. In the HUD write sizes with `hud::pt()`, which keeps it.
`EVERGREEN_TEXTS=1` prints every text drawn smaller, once; a run over all pages must print none.

`tools/check_glyphs.py` finds characters in the texts that the font is not loaded with (they would show as "?").

### Decoration and critters

`src/Decor.h`: subclass `DecorLayer` (`loadHole( terrain )`, `unloadHole()`, `update( dt, DecorContextS )`,
`onEvent( DecorEventS )` for HOLE_START, SHOT_STRUCK, BALL_LANDED, BALL_REST, SPLASH, HOLED with strokes and par,
`draw( renderer )`), register it with `DecorRegistrarS`. Hole data carries `DecorSpotS` spots (`m_decor`, free-form
`m_kind` tags such as "bench", "ducks", "heron", "squirrels", "birdhouse", "picnic", "bridge"). The foundation's
`FurnitureLayer` builds benches, bird houses, a picnic blanket and a footbridge from them. Layers never touch the ball. `src/Critters.*` and `Critter_*.cpp` are the animal layer (rig of `NodeS` parts, per-kind state machines (the states and nodes other layers drive in `CritterRigs.h`), `planCritters()` placement from the terrain, the album in `CritterAlbum.*`; sim suite `critters`).

### The caddie companions

`src/Companion.h` (no GPU): `CompanionE` (dachshund, badger, fox cub, hedgehog, duck, lamb; append only), names and
lines, `companionUnlocked()` (the dachshund always; the others when their kind is in the animal album - `critter:badger`,
`critter:fox`, `critter:hedgehog`, `critter:duck`, `critter:sheep` - or with "Alles freigeschaltet", then marked " · Album"),
the choice per character in `SettingsS::m_companions` (settings keys `companion:<character id>`, the setup's row
"Begleiter" under each player), `companionVoice()` (the 0.5 sounds). `Game::companionFrame()` (`GameCompanion.cpp`) fills
`DecorContextS::m_companion` (`CompanionFrameS`: the phase, ball, golfer, pin, aim, putt, wind, rain, the pet action and,
on easy, whether the club is more than 25 % off or the aim more than 20 degrees off both the pin and the auto aim's line).
`Critter_Caddie.cpp` carries it out on the caddie critter (the hole's DACHSHUND plan; `CritterS::m_companion`,
`CaddieStateS`): heel beside the ball on the far side from the golfer; on putts over 2.2 m it holds the flag (sits by the
pin, a paw on the pole) and steps aside as the putt starts, at the latest when the ball is 3.2 m from the hole (while a
ball rolls it otherwise keeps still); a ball at rest
in the semi-rough or rough gets it sitting beside it; while aiming a sniff into the wind now and then; a shake when a
shower stops; joy at a par or better, comfort after a bogey, a splash or out of bounds; petting (action `PET`: H, LT, or a
tap on it with touch) brings it behind the golfer's back, wiggling, hearts puff up. While a shot is set up and swung it
walks round the golfer and behind the ball (`routeVia()`), never across the line or through the swing. Gaits without
sliding feet (the stride follows the speed, the legs' sweep follows the stride); the hedgehog rolls and the duck flies
for the long way; far away at a new shot it trots in from beside the camera. When the next player has another companion
(hot seat, minigolf) the old one hops out and shrinks away (0.5 s, `CritterS::m_pop`/`m_hop`, `CaddieStateS::m_swapT`), the
new one runs in from further out (`companionStart( ..., comeFrom )`) and pops in (`m_inT`). Pure presentation, never the ball. Sim suite
`companions` (every hole x every companion, a played hole with petting and rain: never in water/out of bounds, on the
line, in the swing or a rolling ball's way, the flag let go in time; the unlock rules). Close-ups:
`--play --critter-closeup caddie:<id> --start green` with env `EVERGREEN_CADDIE_ACT=walk|trot|sit|happy|pet|comfort|shake|sniff|flag|bark|trick1..trick5`;
`EVERGREEN_CADDIE_LOG=1` logs its place and job twice a second. The wild badger (`CritterKindE::BADGER`) snuffles at the
forest's edge on parkland, autumn and heath courses (every third hole by day, all at dusk).

### Friendship and tricks

`src/Friends.h` (no GPU): points per companion in `m_stats["friend:<id>"]`; a hole finished together is one
(`Game::friendsHole()`, `GameFriends.cpp`: every person's companion, not the computer's), petting one more, once a hole
(`friendPet()`, the mark `friend:petted:<id>` falls with the next hole). Hearts at 4, 14, 32, 60, 100 points
(`friendNeeds()`); nothing ever takes points away. `friendStart()` runs once a save (`friend:start`, also in
`applyRestored()`): half of the holes played before, at most 60 points, for the companions the four players' golfers have now.
`friendTrick( companion, heart )` is the table of the thirty tricks with names and lines (appending a companion: five rows
there and a case each in `Critter_Tricks.cpp`).

`CompanionFrameS::m_hearts` tells the caddie critter what it has learned, `m_salt` changes from hole to hole (which trick
comes first). It shows one (`Critter_Caddie.cpp`): by itself after nine quiet seconds of aiming a full shot, at most one a
shot, only the first three; after petting, any but the dance; the fifth heart's dance after a birdie or better; the
fourth's gift now and then after a par. Always beside the ball at its own place with `trickRoom()` round it, never for a
computer player, at a putt only when petted; the swing and the flight end it at once. `companionTrickMove()` moves the
root (what rolls travels as far as it turns), `companionTrickPose()` poses over the standing or sitting pose, and
`onGround()` keeps every paw and the nose out of the ground by bending the leg. Sim suites `friends` (points, once a hole,
the start, the table; all thirty motions vertex by vertex: nothing through the floor, nothing hanging in the air, no
joint jumping) and `companions` (where and when on eight courses; none beside an angler).

Beside an angler (`CompanionFrameS::m_sitBy`) and on a jetty (`CaddieStateS::m_deck`) it shows no tricks, one that runs
ends. At the lantern festival it sticks its lantern into the ground on its right for a trick (`CaddieStateS::m_rodDown`;
rod and ribbon are two meshes) and takes it up again afterwards. The partner's companion in a team round has its own
hearts, but shows no tricks (`m_computer`).

### The furnished terrace

`src/Terrace.h` (no GPU) has the fourteen places (`TerracePlaceS`: where, which way, the room a piece may take, how many
turns, what stood there before, where the page's camera stands) and the pieces (`TerraceItemS`: names, a line, the acorns,
whose bed, the places it fits). **Numbers of `TerraceItemE` are kept in the settings: append.** A layout is what
`terraceLayout( settings )` says: `terrace_at:<place>` / `terrace_turn:<place>`, else what stood there before (so an old
save sees its terrace). `terraceReset()` ("Wie es war") puts the player's own arrangement by (`terrace_mine:`),
`terraceMine()` brings it back.

**Acorns are not a purse.** `terraceEarned()` works them out from the statistics (`holes`, `pars`, `birdies`, `aces`,
`mini:rounds`, stickers found), `terraceSpent()` from the pieces owned (`terrace_own:<id>`). So what was played before
counts at once, and no restart and no restored backup can count anything twice. A hole brings three, a par one more, a
birdie two, a sticker three (a new catch is one: `fish:<id>`), a round of minigolf nine; a piece takes 20 to 35 (the suite
plays it: 1.1 to 1.4 new pieces a nine-hole round). The daily round is no recorded round: `daysAcorns()` counts every day
played (`m_best`: `daily:<date>`, `cup_late:<date>`) as one hole with its best score, however many tries it took, also the
days from before. A team's hole is in nobody's statistics, so `terraceTeamHole()` adds its acorns to a counter of their own
(`terrace_team`, once a team with somebody at the controls). `terrace_all` opens everything and leaves no trace.

**A new piece:** a number at the end of `TerraceItemE`, a row in `Items[]` (`Terrace.cpp`), a `case` in `terraceShape()`
(`TerraceItems.cpp`: `m_plain` timber and pots, `m_soft` toy-shaded, `m_lamp` glows at dusk, movers, halos, `m_bed` where a
companion lies; +z is its front, it stands on y = 0). The suite `terrace` then checks it in every place, turn and season:
inside the place's room with its moving parts, standing on the floor, hiding no note, trophy, cat or golfer from the
title's camera. `TerraceDecor` builds what is shown on a worker, merged into at most three meshes for the whole terrace
plus the movers; a change swaps when the new ones are ready (hidden runs wait).

`Clubhouse::show( TerraceShowS )` is what the pages want to see: a place (the camera goes there), a piece not yet owned as a
preview, a companion on the stage with a trick.

**Guests.** `terraceGuests()` says who else is there (`TerraceGuestE`), `terraceFoot( place, guests )` where a place is then:
Christmas time's snowman moves the lawn's hump, a feast's pig, hare, lantern or cake (`ClubhouseFeasts.cpp`: `Middle`) what
lies on the boards in front. Eggs hang in the bush and lie in the flower box only while these stand there
(`ClubhouseFeasts::hosts()`). On the house's wall the player's place, the team's pennant (`WallPennant`) and the weekly
cups' bracket (`WallCups`) each have their own stretch. The suite `terrace` measures it: every corner of every feast's and
of Christmas time's things (`ClubhouseFeasts::corners()`, `ClubhouseXmas::corners()`) keeps 2.5 cm off every piece in every
place, turn and season. The trophy shelf, its boards and the air over the terrace are no place of the player's. The lower
board holds eight rewards: with more, what hangs elsewhere anyway goes first, then the oldest.

The pages are in `MenuTerrace.cpp` (`PageE::TERRACE`, `PageE::COMPANIONS`; `--page terrace`, `--page companions`). Debug env:
`EVERGREEN_TERRACE="place item turn"` puts a piece somewhere and looks at it, `EVERGREEN_MATE="companion trick"` a
companion (trick -1: it sits).

### The album, achievements, toasts

`src/Album.h`: a source of "discoverable things" registers a count and an entry function; the album page lists all
sources (found ones by name, the others as "???"). On a scorecard the messages stand above the card (`drawScorecard()` returns its
rectangle), or in the top right corner when it fills the screen (`toastsDraw()`):

```cpp
AlbumEntryS critterEntry( int i ) { /* build from critterAlbumEntry( i ) */ }
const AlbumRegistrarS g_critters( "critters", &critterAlbumCount, &critterEntry );
...
albumDiscover( "critter:squirrel" );   // marks it found, toast "New in the album!"
```

The critters register themselves (`CritterAlbum.cpp`, ids `critter:<kind>`; a discovery also sets the counter of the same name). When every entry of the source "critters" is found, the achievement `all_animals` unlocks. `src/Achievements.h`:
`achievementUnlock( "id" )` from anywhere (kept in `SettingsS::m_achieved`, announced by `toastShow()`; its `first` puts a message, a medal, before the ones that wait); the list is
`g_list` in `Achievements.cpp`. Records: `recordHole()` / `recordRound()` (`Records.h`).

### The clubhouse, the sticker book, the photo looks

**The clubhouse** (`Clubhouse.*`): on the title (`Game::clubhouseShown()`: the title's screen, no golfer preview) the
camera stands on a terrace beside the hole behind the menu. `startBuild()` makes every mesh once on a worker
(`MeshBuilder::deferUploads()`) in the terrace's frame (+z to the pin, +x left); `place( terrain, season, evening )`
chooses a site (along the hole from the tee, clear of trees and water over the house and the terrace, the pin in
view; the floor 1.1 m over the highest ground, a grassy knoll below) and uploads the meshes the first time. The hole's
decor layers are neither drawn nor updated there (they would stand in the knoll; no animal is "seen" from the
terrace). The view: the course, season and tee time of the last round (`clubhouseRemember()` at each hole of a
recorded round, `clubhouseRecall()` when the setup says "as the course"; an evening shows the last holes' twilight
with lit windows and lanterns). The trophy shelf (`clubhouseTrophies()`): gold cups for tournaments won (stats
`wins:tournament`, counted in `Events.cpp`), silver ones for matches (`wins:match`), the champion's cup, a plaque, a
rosette, the courses' medals hanging from the upper board's edge, and the album rewards earned as little things; the bunting and the weathervane are rewards too. The notice
board's notes (`clubhouseNotes()`: records, the daily round, the last round, stats `last:*` from `recordRound()`)
and the last photos (`refreshPhotos()`: the newest four PNGs of `<data>/photos`, decoded and shrunk on a worker,
textures on the main thread; a new one drops in with `PHOTO_PIN`) are drawn over the board's projected corners
(`drawBoard()`); the main menu's row "Pinnwand" opens them up close (`PageE::CLUBHOUSE`). The golfers on the terrace
are the players' and a rival, posed by the one `Golfer` (`Golfer::poseOther()`: the player's own clocks and ponytail
stay as they were, so a round or the minigolf garden behind goes on without a jump; `SwingPoseS::m_reactClock`), dressed
for the terrace's season, waving now and then (`ReactionE::WAVE`). The hot seat's lineup poses with `poseOther()` too.

**The sticker book** (`Stickers.*`, `StickerArt.*`, `MenuStickers.cpp`): the album's first tab. Pages: one per course
(its landscape's animals, `themeCritters()`; full = its album reward), three of moments ("Schöne Schläge", "Besondere
Runden", "Schöne Tage"; 24 moments from the achievements, `stickerFromAchievement()`, and from the round:
`stickerMoment( "rainbow" | "snow_round" | "starry_evening" | "putts_100" )` in `Records.cpp`), then the rewards' page.
Found = the album entry (`disc:critter:<kind>`, `disc:moment:<id>`), stuck = stats `stuck:<id>`; a found sticker not yet
stuck peels off its sheet and is pressed on when its page opens (`STICKER_PEEL`, `STICKER_STICK`, `PAGE_TURN`, `TOAST`
for a full page; at most four one by one). Left/right turn the pages (past the last the achievements, before the first
the records), up/down choose a sticker, Tab / X the next tab, the page's corners and the tabs take clicks and taps. The
new rewards (`AlbumRewardE` after the golden trail, stats `reward:9`..`reward:12`): the gilded photo frame, the bunting,
the weathervane, the sticker frame (every page). Other features ask `stickerPageComplete( page )` /
`stickerPageComplete( "page:shots" )` for their own rewards (a ball colour, a pattern). The sim suite `stickers` checks
the pages, finding and sticking, the moments, the rewards and the settings' round trip.

The page "Am Wasser" (`page:fish`, twelve stickers `fish:<id>` from `fishStickers()`; full = `REWARD_ANGLER_HAT`, 16, and
the ball `BallLookE::KOI`, 14) belongs to the fishing (see "Fishing"); the side of the book shows a fish's record
(`fishBookLine()`). `StickerPen.h` has the drawing helpers the art files share. Numbers kept for other branches (rewards
14, 15; ball looks 12, 13) may be missing: the tables skip entries without a name.

**The photo looks** (`PhotoFrames.*`, `Showcase`): in the photo mode 1 / d-pad left-right the filter (warm, pastel,
evening), 2 / d-pad up-down the frame (polaroid with the course and the date, postcard "Grüße vom Silbersee" /
"Greetings from Silbersee" with a stamp and a postmark, gilded, stickers; the last two once earned), 3 or P / X the
pose (the golfer turns to the camera and celebrates in its own way, the dachshund sits by: `critterPhotoLook()`; the
animals within 22 m turn their heads to the camera), a column of buttons for the mouse and touch; the pause menu's row
"Fotomodus" opens it without F12. Filter and frame are drawn over the picture, so they are in the saved PNG, and kept
(stats `photo:filter`, `photo:frame`). `PHOTO_SHUTTER` when a photo is taken.

### The menu pages

`Menu` keeps a stack of `PageE` pages; each list page is a function building `RowS` rows (label, value, an action
taking -1/0/+1), shared by the keyboard/gamepad/mouse handling and the drawing. Add an option: one `add( ... )` line in
`Menu::rows()`. The competition and training pages live in `MenuEvents.cpp` (see the last section).

### Accessibility

`src/Palette.*` holds every colour with a meaning (`PaletteE`), one column per `VisionE`; the NORMAL column is the
original look, so draw code takes `paletteColor()` or `paletteOr( what, ownShade )` and adds a shape or pattern when
`colourAid()`. The text size is `Ui::setTextScale()` (a factor on the whole layout, set each frame in `Game::draw`;
`Menu::touchTextCap()` limits it on crowded touch pages; a panel beside a list takes `TextFit` and `listWidthBeside()`
from MenuUtil.h, so its content is only as large as fits). Left-handed is per player slot (`m_leftHanded`,
`Game::leftHanded()`): the golfer stands on the other side and the model matrix is mirrored (`Golfer::draw` flips the
face culling then). The pages are in `MenuAccess.cpp`.

### Touch

`Touch` (window-free but for `draw()`) fills the same `InputS` as the keys, by mode (`TouchModeE`); `WATCH` is the rival's turn
in match play, with the button that concedes the putt (`ControlE::CONCEDE`, the keys' `ActionE::SHOT_TYPE`). `layout()` knows
the HUD's scale and how far the map reaches in (`TouchViewS::m_hud`, `m_map`): where no line fits beside the hole's panel
(16:9, 16:10), the clubs stand between the line under it and the shot panel; mirrored they stand left of the map. **Who
makes a HUD panel at the left or right larger adds it to the suite `touch`** (`panels()`), which holds every button
against every panel on six screens. In the photo mode the layer is off; `PhotoPad` has the fingers then, and one that was
down when a mode ends grabs nothing in the next.

The slim display has a layout of its own (`Touch::slimLayout()` in `TouchSlim.cpp`): the swing button at the right thumb with
shot type and power round it, clubs and spin at the left, PAUSE and PIN beside the map, the map itself is LOOK (without
a map a round button). The large ball for the spin opens beside the finger while it holds the small one (`Touch::thumbs()` tells the HUD what the thumbs take: the bar,
the column and the camera's corner keep clear of it). `Touch::golferCorner()` (detailed: `golferCornerDetailed()`) says how
far beside the middle the golfer stands so that golfer and bag are free of the buttons, `mirror()` turns the detailed layout. With the drawn swing the swing button is where the finger starts, so
it stands higher. In English the drawn swing is "drag" ("draw" is a ball's flight in golf); turning the aim is "swipe".
The suite `touch` holds all of it apart on six screens, in three text sizes, mirrored and for left-handers.

### The save backup

`src/SaveBackup.*`: one `.evsave` file with a checksum. **A new file or folder of the game's goes into the table
`saveRules()`**, or it is not backed up; a new settings key that belongs to the device goes into `saveDeviceKey()`.
Restoring checks the whole file, saves the present state to `backup/`, then replaces; `Game::applyRestored()`
(`GameSave.cpp`) reads again what was kept from the settings (add there anything new that caches them); a round under way
takes its ghost from the file again (`ghostRestored()`), statistics, medals and streak are never cached. The friends' ghosts
are the one thing that lives outside the settings folder (`Geister/`, among the documents: `placeOf()`); if the documents cannot
be written, they stay away and everything else comes back. Suite: `save`.

### A sim suite

```cpp
void greensSuite( SimLog &log, unsigned seed ) { log.check( ok, "what was checked (%d)", n ); }
const SimSuiteRegistrarS g_greens( "greens", &greensSuite );
```

Run it with `Evergreen --sim --check --suite greens`; add its name to the `foreach( suite ... )` list in
`CMakeLists.txt` to put it under ctest.

### Assists and difficulty

`AssistsS` in `src/Config.h` is the one struct the shot code, the HUD and the autopilot read: auto club, auto shot
type, preview (full / landing circle / off), wind in the preview, putt line, slope grid, power mark, putt aim point, pin
beacon, edge arrow, guide line, aim offset, auto aim, mulligans, two-click swing. `assistsFor( difficulty )` presets them; the options page changes each. `difficultyFor()` gives the
window width, meter speed, wind and rough factors and the rivals' skill. A settings file without the keys of the later assists (`assist_pin_beacon`, `assist_edge_arrow`,
`assist_guide_line`, `assist_aim_offset`, `assist_putt_aim`) takes them from `assistsFor( difficulty )` (`readSettings()`;
the settings suite checks it). Mulligans are wired
(`HolePlay::takeBack()`, M / left stick press / pause menu). Auto aim takes the line, the club and (with the auto shot type) the shot from an error-free `Autopilot`'s plan for the player's character.

### The strike, the drawn swing, the favourite shots

**The strike** (`src/Impact.*`, option *Schlagwirkung*, `swing_impact`): `strikeFeel( facts, level )` is one window-free
table from how the ball was met (`strikeKind()`: perfect, good, decent, thin = late, fat = early, missed), the club, the lie
and the power to a hold, a nudge of the camera, sounds under the club's own, a rumble, sparks, turf and a ring.
`Game::strikeFelt()` (`GameSwing.cpp`) carries it out. **The hold leaves out whole frames of `updateFlight()` before its
first one** (`HoldS`, at most `ImpactHoldMost` = 0.08 s): the ball, the wind's clock, the ghosts and the replay's recorder all
start together a moment later and see the same steps, so nothing may be "caught up" afterwards. A computer golfer's shot has
no hold, no nudge, no rumble; *off* asks for 0.7's sound and rumble exactly. Holing out: `holedFelt()`. The motors are run by
`src/Rumble.*` (XInput, evdev), since raylib's `SetGamepadVibration()` is empty on the desktop; it stays silent in hidden runs. A new sound for a strike: a
`SoundE`, a recipe in `Sfx.cpp`, a line in the table; its loudness by `--audio-test` and `tools/loudness.py` against the
clubs' hits. The flight trail is `flightTrail()` (0.75 s long at every frame rate: a halo, a line, a bright core; the satin
ribbon `BallTrailE::RIBBON` as two strands).

**The drawn swing** (`src/SwingStick.*`, option *Schwung*, `swing_mode` 0 clicks, 1 right stick, 2 left stick; finger and
mouse are the same with 1 and 2): `SwingStroke` measures a movement and gives a power and an error **in the meter's own
windows**; `Game::strokeSwing()` sets them on the `SwingMeter`, so everything behind the meter (assists, difficulty, the
strike) is the same code. `Input::setStroke()` and `TouchViewS::m_stroke` say when a device may draw; `InputS::m_stroke` is
where the club is. The clicks (key, A) go on working beside it.

| Device | draws the club | the spin point | aiming and looking |
|---|---|---|---|
| right stick (1) | right stick | LB held + right stick; W A S D | left stick; right stick pressed: at the pin |
| left stick (2) | left stick | LB held + right stick; W A S D | right stick |
| finger | from the swing button only | its pad | swiping anywhere else, as before |
| mouse | left button held | W A S D | keys, wheel |

In flight the stick nudges the spin only after it stood in the middle once (`spinSettled()`): a swing's follow-through is never
spin. Leading the club slowly back, letting go before the way through, back, pause and take-back cancel. The left-handed
figure changes nothing here: left stays left on the screen. Minigolf has the clicks only.

**The favourite shots** (`src/Favourite.*`; the table of the eight is in the header) are a part of `ShotSetupS`
(`m_favourite`, `m_side`, `m_lead`), and `computeLaunch()` is the only place that knows what they do; preview, power mark,
planner and strike ask it, so what is shown is what flies. A setup without one launches bit for bit as 0.7. The charge
(`FavouriteChargeS`) belongs to a player and a round (`SwingStageS::m_charge`); a taken-back shot gives it back. **A new
one**: a number at the end of `FavouriteE`, a row in `favouriteShape()`, the texts, `favouriteFits()` and `favouriteClub()`, a
case in the suite. Computer golfers carry their own charge (`Autopilot::charge()`) and take the shot only where its plan is a
tenth of a stroke better (`considerFavourite()`); it draws no random number, so a golfer without one (the balance table's
average) plays as before.

The HUD's parts are elements of their own (`src/SwingHud.*`: `favourite` 31, `stroke` 51). Suite: `swing`
(`EVERGREEN_SWING_ROUNDS=4` measures the favourites' worth over all courses). Test runs without a hand:
`--script "set swing_mode=1; until AIM 20; draw 0.8"` (the mouse; the finger with `--touch`; `pad on` before it: a gamepad's stick).

## Command line

| Option | Meaning |
|---|---|
| `--help` (`-h`), `--version` | the list of options, the version; exit code 0. An unknown option, a stray word or an option that has lost its value prints one line and ends with exit code 2 (`LaunchS::m_wrong`). All of it before the window, the settings or the assets are touched (`main.cpp`): a mistyped test run must never become a game with the player's own save. **A new option goes into `parseCommandLine()` and, if a player may want it, into the list in `CommandLine.cpp`** |
| `--sim [--check] [--suite NAME] [--seed N]` | the checks without a window; `--check` fails on a failed check |
| `--demo` | the computer plays rounds over and over |
| `--play` | straight into a round |
| `--course N`, `--hole N` | course (0-based), start hole (1-based) |
| `--start tee\|approach\|green\|rough\|edge` | where the ball lies when a hole starts (approach: 115 m before the green's end; rough, edge: beside the fairway 100 m before it, deep in the rough or just over the edge) |
| `--no-intro` | no flyover |
| `--closeup [--angle A]` | the camera close by the golfer (0 behind, 180 face-on, 270 a side view) |
| `--pose P [--putt]` | the golfer held at swing phase P (0 address, 1 top, 2 impact, 3 finish) |
| `--character N`, `--difficulty N`, `--lang de\|en`, `--graphics N` | this run only; `--character customK` plays custom golfer K (a free slot gets a random one) |
| `--size WxH`, `--windowed`, `--fullscreen`, `--mute`, `--bench` | display, sound; `--bench` prints at the end the frame times (median, 95 %), the GPU time of each pass (shadow map, mirror, scene, post, HUD; mean and 95 %, desktop GL timestamp queries, `src/Bench.*`), the CPU's update/draw/swap and the start's moments (window, renderer, golfer, terrain, scenery, decor, title or first frame); `EVERGREEN_BENCH_DONE=1` counts only the frames after the last putt (New Year's finale) |
| `--screenshot F.png --shot-at S [--shot-every S]` | one picture at S seconds, or a series `F_000.png ...` |
| `--quit-after S` | end after S seconds |
| `--script FILE\|"COMMANDS" [--out DIR]` | a test player in a hidden window that uses the real input: keys and mouse go in as raylib automation events, so the menus, the meter and the restore path run exactly as for a person (`src/InputScript.*`, the commands are listed in its header: `choose TEXT`, `page NAME`, `expect TEXT`, `swing`, `play N`, `tap X Y`, `set KEY=VALUE`, `shot NAME`, `dump NAME` ...). Rounds played this way count (records, medals, ghosts, stickers) and the settings are saved at the end, so it refuses to start without a settings folder of its own. Exit code 4 when a command failed. With `--demo-speed N` it fast-forwards |
| `--title`, `--scorecard` | stay on the title; jump to the scorecard after the first hole |
| `--page NAME` | one menu page / card / HUD state with sample data (see `GamePage.cpp`), for screenshots; `tools/shots_pages.ps1` takes them all. `stickers` opens the sticker book (three of Lindenhain's stickers arrive; env `EVERGREEN_STICKER_PAGE=n` another page, `EVERGREEN_STICKERS=full` every sticker found), `rewards` its rewards' page, `clubhouse` the notice board |
| `--players N` | hot-seat players 1-4 (with `--demo` the computer plays them all) |
| `--holes 3\|9\|9b\|18` | the round's length |
| `--daily-date JJJJ-MM-TT` | pretends this day for the daily round (page, round, streak); a wrong date ends with exit code 1 |
| `--settings-dir PATH` | the settings folder (also env `EVERGREEN_SETTINGS_DIR`) |
| `--critter-closeup KIND [--angle A]` | camera 2-3 m from one animal (squirrel, sparrow, duck, swan, mole, rabbit, hedgehog, frog, fish, dachshund, butterfly, dragonfly, firefly, deer, heron, gull, fox, sheep, marmot, bee, cat, owl; `decor:hut`, `decor:bridge`, `decor:jetty`, `decor:signpost`, `decor:beehive`, `decor:haybale`, `decor:strandkorb`, `decor:pumpkins`, `decor:mushrooms`, `decor:harvest`, `decor:vines` ... look at a decor piece; `joys:squirrel`, `joys:duck`, `joys:mole`, `joys:butterfly` force that mini-event at its first chance and watch it, `joys:holeout` plays the course's hole-out moment 2 s into the hole, `joys:ball` looks at the ball); env `EVERGREEN_CRITTER_THEME=0..7` plays a hole with another landscape's animals, `EVERGREEN_CRITTER_VARIANT=N` picks a variant (lamb, fawn); scripted shot/landing/birdie/bogey events from 4.5 s on, every 17 s; env `EVERGREEN_CRITTER_DIST=0.6` moves the camera closer |
| `--skeleton` | print the rig, the body's meshes and the clip count |
| `--show slowmo,replay,banners,fx,photo` | force presentation moments for screenshots: slow motion from the first bounce, a replay after every shot, every banner in turn while aiming (use `--play`), effects in front of the camera, the photo mode (env `EVERGREEN_PHOTO_LOOK=filter,frame,pose,snap`, e.g. `1,2,1,1`: warm, postcard, posing, a photo saved after a second; `EVERGREEN_PHOTO_FRONT=1` opens the camera in front of the golfer; in the walk and the minigolf (`EVERGREEN_EVENT=walk|minigolf --play --show photo`) the hook waits until the figure is in the picture: 1.5 s in the walk, an aimed lane in the minigolf) |
| `--cam follow\|landing\|side\|green` | every long shot watched by that camera |
| `--audio-test NAME\|all [--out DIR]` | render sounds to WAV files without a window or a sound device (see "Sound") |
| `--season N` | the season (0 spring, 1 summer, 2 autumn, 3 winter; see "Seasons"); this run only, the setup's row is `SettingsS::m_season` |
| `--xmas 0\|1` | Christmas time off/on for this run (see "Christmas time") |
| `--feast newyear\|easter\|lantern\|birthday\|none` | this feast for this run (see "The feasts"); env `EVERGREEN_FEAST_DAY=2026-12-31`: the calendar's feasts and Christmas of that day, in a hidden run too |
| `--weather N` | the round's weather (0 clear, 1 fair, 2 breezy, 3 summer rain, 4 morning mist, 5 golden hour, 6 drizzle; see "Weather"); env `EVERGREEN_WEATHER=N`, `EVERGREEN_WEATHER_T=S` (the weather clock's start: a shower is u = S mod 170 - 10, rain 0..60, rainbow 55..150), `EVERGREEN_WEATHER_SPEED=K` |
| `--film SOUND.f32` | the run films itself for the trailers (`src/Film.h`, `tools/make_video.py`): every picture raw (RGBA) to the standard output, 60 a second, the game's own mix (32 bit float, stereo, 44100) into the file; no "Demo" on the picture |
| `--soak`, `--demo-speed N` | test runs: the computer plays one round or event (`EVERGREEN_EVENT=...`) to its end, exit code 0; a screen held for 60 simulated seconds fails with a dump (exit 2), `--quit-after` first: exit 3. `--demo-speed N` runs N fixed steps per drawn frame without vsync |

Runs with `--screenshot`, `--script` or `--quit-after` open a **hidden, unfocused** window, use fixed 1/60 s time steps (so the
same command gives the same picture) and never save settings (only `--script` does, in its own folder). A real run saves
the settings when it ends and every 30 s in between (Android every 4 s), so a crash or a pulled plug costs little.

## Sound

The event sounds, the ambience's layers and events, the stingers and the fallback music are synthesized in code. The
music, the ambience beds, a few short animal and foley sounds, the rain and the voices are generated locally by the
sibling tools (ACE-Step, Stable Audio Open, Qwen3-TTS) into OGG files under `assets/music`, `assets/sound`,
`assets/voice` (see "Generated audio" below); every one of them is optional: a missing file falls back to the
synthesized sound or to silence. Nothing is downloaded at run time.

| File | Role |
|---|---|
| `Synth.*` | `Rng`, `Svf`, `Stereo`, the voices (`noiseVoice`, `ringVoice` for wood, metal and bars, `glideVoice`, `formantVoice` for animal calls: a band-limited buzz at a moving pitch with breath and hoarseness through a few formants) and instruments: `pluckGuitar` (Karplus-Strong with a tuned loop), `marimba` (modal, 1 : 4 : 10), `bell`, `flute`, `epiano` (FM), `softBass`, `pad`; `reverb` (Freeverb-like), `echo`, `lowpass`, `writeWav` |
| `Sfx.*` | `renderSfx( SoundE, strength, seed )`: a recipe a sound (swing whoosh by club speed; impact by club family: driver crack, iron click with turf, wedge thump, bunker blast, putter tock; the perfect-strike sparkle; landings per surface; water splash by speed; leaves, trunk, flagstick, the cup's rattle, lip-out; meter ticks stepping up in pitch, the soft confirm; menu move/select/back, toast; applause of an unseen gallery in three sizes, the "ooh"; jingles for par, birdie, eagle, ace, a kind motif for a bogey; stingers; the 0.5 sounds below); `makeSound()` is what the game plays: a generated take where `tools/make_sfx.py` kept one for the sound (a variant, never the same twice in a row, detuned by up to 4 %), else the recipe |
| `Samples.*` | the generated short sounds `assets/sound/sfx/<name>_<n>.ogg`, decoded once (preloaded by the sound builder's thread) and kept as mono at 44.1 kHz; `sampleLoop()` the generated rain loop; `setSamplesEnabled(false)` gives the recipes alone (`--audio-test` writes both) |
| `Ambience.*` | the soundscape of a course: continuous layers (wind following the hole's wind, leaves, pond lapping, a brook's babble, surf, dry leaves, crickets, the rolling ball) and random events rendered ahead (blackbird, tits, cuckoo, woodpecker, gulls, marmot, cowbells, bees, owl; heath: larks, sheep, a raven; vineyard: swallows, sparrows, the village clock striking far away, a broad river murmur instead of a brook's babble); species and rates per `ThemeE` and `MoodE` (dawn chorus, bees at midday, crickets and an owl in the evening). The sheep, the raven, the larks and the gulls play generated takes placed far away (darker, an echo, a pan) where there are files, else their recipes (the sheep with SHEEP_BLEAT's voice); the church bell stays synthesized (bronze partials, doubled ones beating). Rain: synthesized drops on leaves and grass over the generated rain loop (`assets/sound/rain.ogg`, following the rain's strength), without it a filtered hiss. Nothing else loops. |
| `Music.*` | the scores and the band. A piece is a mode (major or Lydian), a tempo, chord degrees a bar and a melody in scale degrees (`"3/2 5/2 1'/3 7/1 \| ..."`, bars checked by `checkScores()`), a style (guitar pattern, chord instrument, lead instruments for the first and second time through). Pieces: title (D major, 92 bpm), one a theme (Parkland G major, Lakes A Lydian, Links E major, Autumn F major, Alpine C major in three, Orchard B flat Lydian), the round-won fanfare and seven stingers. Themes are 32 bars, rendered with their reverb tail folded onto the start, so the loop has no seam. |
| `Audio.*` | the engine and the API. The audio callback only mixes: it never builds a sound. One-shots are built when asked for (a few ms), the slow ones (jingles, applause, the sparkle, ~20 to 450 ms) and the ambience's events in a background thread, the jingles once and kept; a music piece is either a generated OGG decoded as it plays (raylib's stb_vorbis on bytes read with `LoadFileData`, so also from the APK; the decoder is opened and closed in the worker thread, the callback only decodes) or the synthesized score rendered by the worker (1 to 2 s, kept as 16 bit, two pieces at most); either is crossfaded in over 1.6 s. ROUND_SOFT is the same piece at 0.28 with its highs rolled off above 2.6 kHz (a darker bed). The music ducks by 4 dB while a line is spoken. The landscape's ambience bed (where one exists) loops under the synthesized ambience |
| `Voice.*` | the spoken lines: `VoiceCatalogue` (assets/voice/voices.txt), `VoiceQueue` (one line at a time, a 0.25 s gap, the more important first: golfer reaction > hole call > result > comment, a line forgotten when it waited too long, routine comments at most every 5 s, variants from a shuffled bag so none repeats back to back), `voiceClassify()` (the shot's outcome as Game::shotEnded()'s banners), and the hooks `voiceWelcome`, `voiceHole`, `voicePerfect`, `voiceLipOut`, `voiceShotEnded`, `voiceRoundEnd`, `voiceCritter` (no-ops until Audio runs, silent for missing files). The language follows `Lang` when a line is asked for |

Game-facing calls: `play( SoundE, strength )`, `playImpact( club, lie, power, perfect )`, `playLanding( surface, strength )`,
`playScore( strokes, par )`, `playShotReaction( distanceToPin, onGreen, putt )`, `setRoll( speed, lie )` (every frame the ball
moves), `setScene(...)`, `setMusic( NONE | TITLE | ROUND | ROUND_SOFT | RESULTS )` (ROUND is the course theme's piece for
between holes, ROUND_SOFT the same quieter and darker as a bed under the play, RESULTS the final scorecard's piece),
`setVolume` (master), `setMixer( music, effects, ambience )`, `setVoice( on, volume )` and `setMusicSynth( synth )`. The
settings file has `musicvolume`, `effectsvolume`, `ambiencevolume` (0..1, default 0.8, 1, 1; `music=0` mutes the music),
`voices` (1), `voicevolume` (1) and `musicsynth` (0; 1 = always the synthesized score). The sound options page lists
the volume, the music and the voices.

### Generated audio

| What | Tool (run every GPU step through `G:\Tools\Games\gpu_card.py run`) | Files |
|---|---|---|
| Music | `tools/music.json` -> `tools/make_music.py` (AudioGenerator's soundtrack mode, ACE-Step 1.5): two takes a cue (a cue's `"more": {"takes", "bars"}` adds takes from a second soundtrack folder `<name>_more`, seeds after the main ones; the vineyard has a third take of 36 bars: 137 s) chained into one seamless loop of whole bars, levelled (-20.5 LUFS, title -20, results -21, fanfare -16.5, like the synthesized pieces), resampled to 44.1 kHz, OGG q3; `--check` decodes every file and reports length, LUFS, mono loss, holes and the wrap | `assets/music/<cue>.ogg`: title, parkland, lakes, links, autumn, alpine, orchard, heath, vineyard, results (loops), fanfare (once, replaces FANFARE_ROUND) |
| Ambience beds | `tools/ambience.txt` -> `tools/make_ambience.py generate` (TextureGen, Stable Audio Open) -> `judge` (CLAP on the CPU compares the synthesized ambience alone and with the bed under it) -> `encode` (only the beds judged a clear gain) | `assets/sound/amb_<theme>.ogg`, 28 s loops at -33 LUFS |
| Short sounds | `tools/sfx.txt` -> `tools/make_sfx.py generate` (TextureGen, Stable Audio Open, four takes a prompt) -> `cut` (the calls out of every take: an onset follower) -> `judge` (CLAP on the CPU: how surely each cut names itself among its group's descriptions and "synthetic", against the synthesized sound rendered by `--audio-test sfx amb --out work/audio_synth`; kept only where clearly better) -> `encode` (levelled to the synthesized sound's loudness, the far creatures to -20 LUFS) -> `verify` (the game's renders: each as played against `<ref>_synth.wav`) | `assets/sound/sfx/<name>_<n>.ogg` mono one-shots (sheep, raven, lark, gull, dog_bark, badger, fox, hedgehog, duck, squirrel, windmill); `assets/sound/rain.ogg` (a 10 s stereo loop, judged in the mix) |
| Voices | `tools/voice_lines.json` (every line in German and English) + `tools/voices.json` (a description, pitch range and sample per speaker) -> `tools/make_voices.py [--lang] [--who] [--only] [--force]` (Qwen3-TTS: a voice designed per speaker and language, kept in `tools/voices/`, every line cloned from it, length-checked, trimmed, levelled to -17 LUFS, golfers -18, OGG mono 24 kHz) -> `tools/check_voices.py` (faster-whisper on the CPU hears every take, writes `work/voice/redo_<lang>.txt` for `--only ... --force`) | `assets/voice/<lang>/<who>/<category>_<n>.ogg`, listed in `assets/voice/voices.txt` |

The sim suite `voices` (in ctest) runs the queue's rules and checks that every line the hooks can ask for has a file in
both languages (a missing variant is listed, a whole missing category fails).

### Looking at the sound without a speaker

    bin\msvc\Evergreen.exe --audio-test all --out work\audio      # about 40 s, ~170 WAV files
    bin\msvc\Evergreen.exe --audio-test sfx_hit --out work\audio   # a name prefix; groups: sfx, amb, music, tune, stem, gen, voice, engine, size
    python tools\audio_check.py work\audio                         # numbers for every file, exit 1 on a problem

`--audio-test` writes every sound at full and low strength (`sfx_*`, `*_soft`; the 0.5 sounds also as two more variants
`*_v2`, `*_v3`; where a generated take plays, the recipe alone as `*_synth`, likewise `amb_creature_*_synth` and
`amb_rain_*_synth`), 20 s of every ambience (`amb_<theme>_<mood>`,
`amb_creature_*`), every piece of music as its full loop (`music_*`), single notes of the instruments (`tune_*`), the
players of two pieces alone (`stem_*`), and `engine_mix.wav`: the engine itself pulled without a device (`Audio::initOffline()`
and `pull()`), with a scene, music crossfades, hits, a roll, the reactions, the mixer and spoken lines over the ducked
music. `gen` lists the generated music as the game's decoder reads it (length, rate, level, peak, mono loss, the step at
the loop's wrap) and writes 20 s around each loop's seam (`gen_<cue>_seam.wav`); `voice` runs the voice queue's rules
offline and lists every line per language and speaker (files, seconds, size, shortest and longest); `size` adds up the
audio in the package (music, sound, voice; the whole APK must stay under 40 MB). It also prints the slowest sound
to build and the slowest engine block. `tools/audio_check.py` reports per file the peak, RMS, DC offset, clipped samples, NaNs,
clicks at the ends, and for music the loop seam, the share of the energy on the scale's notes ("in key") and for the
instruments their tuning in cents.

### The 0.5 sounds (for the game code)

Call `audio.play( SoundE::..., strength )`; every one is short and soft, comes in variants by itself (each call a new
one) and is numerically checked by `--audio-test sfx` and `tools/audio_check.py`. Strength 0..1 makes the calls and
knocks softer (a sleepy companion, a gentle tap); the UI and paper sounds keep their level.

| Sound | Use it when | Source |
|---|---|---|
| `DOG_BARK` | the dachshund: the tip on "easy" (club or aim clearly off), greeting the player | generated (3) |
| `DOG_YIP` | the dachshund happy: a good shot, the ball fetched back | synthesized |
| `DOG_WHINE` | the dachshund: petted, or comforting after a bad hole | synthesized |
| `BADGER_HUFF` | the badger: its tip, its joy, petted | generated (3) |
| `FOX_YIP` | the fox cub: its tip, its joy | generated (3) |
| `HEDGEHOG_SNIFF` | the hedgehog curious: sniffing the wind (pointing the wind), at the flag | generated (3) |
| `HEDGEHOG_HUFF` | the hedgehog: its tip, its joy | synthesized |
| `DUCK_QUACK` | the duck companion: its tip, its joy (the pond's ducks keep `QUACK`, now the same takes a little farther) | generated (3) |
| `SHEEP_BLEAT` | the sheep companion: its tip, its joy | generated (3, the heath's takes, softer) |
| `PET_HAPPY` | petting, together with the animal's own happy call (`DOG_WHINE`, `BADGER_HUFF`, `FOX_YIP`, `HEDGEHOG_HUFF`, `DUCK_QUACK`, `SHEEP_BLEAT`) | synthesized |
| `STICKER_PEEL`, `STICKER_STICK` | the album: a sticker taken off its sheet, pressed onto its page (then `TOAST` for a full page) | synthesized |
| `PAGE_TURN` | the album's or a scorecard's page turned | synthesized |
| `PHOTO_SHUTTER` | the photo mode takes a picture (an instant camera and its motor, ~0.9 s) | synthesized |
| `PHOTO_PIN` | a photo or a note pinned to the clubhouse's cork board | synthesized |
| `BALL_PICK` | choosing a ball colour, a pattern or a trail | synthesized |
| `MINI_RAIL` | minigolf: the ball off a wooden rail (strength: the ball's speed) | synthesized |
| `MINI_WINDMILL` | minigolf: a windmill sail sweeping past (once a turn, or when the ball goes through) | generated (1) |
| `MINI_CUP` | minigolf: holed (instead of `CUP`) | synthesized |
| `MINI_BRIDGE` | minigolf: the ball onto the little wooden bridge (strength: its speed) | synthesized |
| `FROG_JUMP` | a hole-out moment: the frog's croak and plop | synthesized |
| `VILLAGE_BELL` | a hole-out moment on Rebenhang: the village bell's ding (built in the background, ~45 ms) | synthesized |
| `SQUIRREL_CHITTER` | the squirrel steals the ball from the tee, and again when it brings it back | generated (2) |
| `SLEIGH_BELLS` | Christmas time: small harness bells after holing out | recipe |
| `SNOW_BUMP`, `PARCEL_BUMP` | the ball into a snowman, off a present (strength) | recipe |
| `FIREWORK_RISE`, `FIREWORK_BURST` | New Year: an airy whistle, a soft far puff with a shimmer; peaks 0.09 and 0.2, 30 ms to rise: never a bang | recipe |
| `EGG_FOUND`, `TUSCH` | an Easter egg into the basket; the birthday's flourish on the terrace, once a session | recipe |

The other hole-out moments use what is there: sparrows flutter up with `CHIRP`, falling leaves with `LEAVES`.

## Screenshots

    bin\msvc\Evergreen.exe --demo --no-intro --hole 2 --size 1280x720 --mute --settings-dir work\settings ^
        --screenshot work\shots\h2_tee.png --shot-at 0.9 --quit-after 1.1
    bin\msvc\Evergreen.exe --demo --hole 1 --start green --size 1280x720 --mute --settings-dir work\settings ^
        --screenshot work\shots\h1_green.png --shot-at 0.9 --quit-after 1.1
    bin\msvc\Evergreen.exe --demo --no-intro --hole 2 --closeup --angle 270 --pose 1 --size 640x640 --mute ^
        --settings-dir work\settings --screenshot work\shots\top.png --shot-at 0.5 --quit-after 0.6

In a demo hole the AI aims for about 1.1 s, the meter runs about 1.8 s, the ball flies 5–8 s (tee shots).
`work/` is git-ignored.

## Rendering notes

- **Render profiles** (`RenderProfileS`, `pickRenderProfile()` in `Renderer.*`): what high and medium spend on this
  machine. Desktop: the full look (shadow map 4096 on high, the mirror at half the frame's size every frame). Steam Deck
  (`runningOnSteamDeck()`): shadow map 2048, the mirror at a quarter of the frame's size drawn every second frame (shown
  again in between unless the view jumped; a frame that redrew the shadow map waits one more frame for it), the trees'
  far versions at 0.75 of the distance, grass tufts 0.8 as far and 0.75 as dense. Android: `phone-low` / `phone-mid` /
  `phone-high` by `deviceMemoryMb()` and the GPU's name (shadow map 1024-2048, detail textures 256-512, the 3D scene
  drawn at 0.67-0.8 of the screen and scaled up, 30 or 60 fps). The environment variable `EVERGREEN_RP` overrides any
  field for tests, e.g. `EVERGREEN_RP=shadow=4096,rdiv=2,revery=1,lod=1,tuft=1,dens=1` is the desktop profile on the
  Deck (keys: shadow, rdiv, revery, lod, tuft, dens, grass, greach, hw, tex, fps, scale, mesh, leaf, ltex, ao, shafts, mood, crowd, srep). `srep=N` draws the shadow map N times over in every frame, to measure it. `mesh=0` draws no scene at all: the
  game's logic, menus and HUD then run fast enough on the CPU (llvmpipe in WSL) for scripted runs without a graphics card.
- The frame-rate setting (`fps_cap`: automatic, 30, 60; Options -> Display) caps with `SetTargetFPS`; automatic is the
  profile's (phones) or vsync alone (desktop, Deck).
- `MeshBuilder::build()` merges equal vertices and draws through 16-bit indices where the mesh stays below 65536 of
  them (the blobs of the crowns and the animals: about 6.5 times fewer vertices to transform).
- The shadow taps read the map through a comparing, filtering sampler object on slot 15 (`shadowCmp`, one fetch
  instead of four; `hw=0` in `EVERGREEN_RP` goes back to the manual taps, the picture is the same).
- The grass tufts, flowers and heather of the cells in view are gathered into one instanced draw each (landscapes with
  the new grass keep them in fixed buffers instead, see "The grass").
- The start: `critterPrebuildStart()` sculpts every animal on two worker threads (`MeshBuilder::deferUploads()`: no GL
  there, the layer uploads at its first spawn), `Golfer::prefetch()` reads the clip libraries on worker threads, the
  title hole's `Terrain` is built on a worker while the renderer and the golfers load (`Game::init()`). GL work stays on
  the main thread.

- One shader source per program (`Shaders.h`); `shaderSource( GlslE, body )` adds the prelude for GLSL 330 or GLSL ES
  3.00. ES notes in the file (bone array size). The renderer currently always compiles the desktop dialect.
- Trees are instanced (`DrawMeshInstanced`; raylib 5.5 binds the per-instance matrix at the shader's
  `SHADER_LOC_MATRIX_MODEL` location, which `Renderer::init()` points at the `instanceTransform` attribute).
- **Trees of leaf clusters** (`Foliage.*`, `FoliageTiles.*`, `FoliageShaders.h`; all courses and seasons on medium and
  high; low and every phone profile keep the plain crowns of 0.7): `makeLeafTexture()` paints a 4 x 8 atlas at the start
  (`LeafTileE`: clusters of round leaves, birch, willow, vine, fir boughs, needles, blossom, bare twigs, bark; r shade,
  g towards yellow or, on twigs, the snow, b thin, a shape; every smaller copy keeps the share the cut leaves).
  `buildFoliage()` builds a tree near, far and for the shadow map in one of the forms of `FoliageE` (broadleaf, birch, fir,
  Scots and coastal pine, poplar, willow, juniper, bush, hedge, vine); `Scenery::foliageOf()` says which prototypes grow so
  and in which colours (season, blossom, berries, bare, snow). A cluster is a card that the vertex stage turns to the eye;
  its light, shadow, haze and the glow against the sun are worked out per corner, the fragment stage is one fetch. uv2
  holds a corner's offset, or from 8 up the kind (9 bark, 10 the crown's dark core, 11 a bough). `foliageShape()` gives the
  outline to the physics suite: a new form has to fill the crown the ball meets, no more and no less.
- **Their shadow:** one or a few large cards per crown (`SHADE` pictures, turned to the sun as a whole), a fir a few ragged
  tiers without a cut-out; each tree outside the shadow map's area is left out (`Scenery::drawTrees()`).
- **Near to far:** in the last sixth of the near distance both versions are drawn, each with a share of its clusters
  (`instanceTransform[0].w`, a hash per card in `FoliageVs`), so a tree never changes at once.
- Falling leaves and petals ask `Scenery::leafColorOf()` for the colour of the crown they come from (`Effects.cpp`).
- **Light** (`LightPost.*`, `LightShaders.h`): `lightMood()` gives every course its own mood at its own time of day (a
  fifth of it at the others) and sets
  `LightS::m_rich`; only with it come contact shadows (half size, four opposite pairs of one over the distance, which is
  straight over a plane, so flat ground stays clean), sun shafts (quarter size, only with the sun near the view) and the sky
  with heaped clouds from a baked noise (cheaper than `SkyFs`). The composite adds them with a tint for dark and bright tones.
  `EVERGREEN_RP=leaf=0,ao=0,shafts=0,mood=0` is the look of 0.7. `EVERGREEN_CAM="x,h,z,yaw,pitch[,fov]"` (`LightTest.*`)
  puts the camera anywhere (metres from the tee), with `--closeup` without the HUD.
- The ground is indexed chunks of a tensor grid (0.5 m bands through the green, 1 m elsewhere on high quality).
- Physics and rendering read the same `Terrain` grid (0.5 m); the water surface is a plane per level cut by the
  terrain, faded by depth at the banks; its vertices carry the current of a band or a brook in uv2 (zero: the
  landscape's own, `GroundLookS::m_flow`).
- **Trees as the ball meets them:** the `Terrain` gives every tree its form (`TreeFormE`: broadleaf, birch, conifer,
  poplar, willow, Scots pine, coastal pine, juniper) from the hole's landscape and a hash of its place, the prototype's
  scale (`TreeS::m_scale`) and the crown the ball meets, measured off the prototype as drawn (`m_crownLo`/`m_crownHi`,
  the widest radius `m_crown`, a column's top `m_crownTop`, the leaning pines' and the willow's offset `m_crownOff`,
  `m_trunkTop`; `crownReach()` gives the radius at a height: a ball, a flat-bottomed clump, a cone or a column; a
  conifer's lowest tier, drooping to a tenth of its height, keeps its full width down to `m_crownLo`). The
  scenery draws exactly that (`Scenery::prototypeOf()`); the woods beyond out of bounds are thinned in the `Terrain` as
  the landscape wants, so no invisible tree stops a ball. The physics suite flies a ball through and one beside the
  drawn crown of each form (`Scenery::prototypeShape()` gives the prototype's vertices without a window;
  `EVERGREEN_TREE_PROFILE=1` prints drawn against met radius by height).

### The grass

`src/Grass.*` (data, tiles, the places pressed down) and `src/GrassShaders.h` (GLSL). It only reads the `Terrain`; lies,
surfaces and roll stay the Terrain's. `grassLook( theme, season )` (`GrassLookS`) says what grows: `nativeLook()` has the
eight landscapes in their own season (the colours from fairway to forest floor, the heights, straw, heather, flowers,
leaves or petals, clumps with bare ground between them, sedge by the water, dew), another season is laid over it. `m_on`
false keeps the older ground of `LitFs` (still the garden's: minigolf, clubhouse).

| Landscape | What stands in the rough |
|---|---|
| PARKLAND, LAKES | meadow with daisies; by the lakes sedge along the banks (`m_sedge`), dew in the morning, white and blue flowers |
| LINKS | marram in clumps (`m_clumps`), sand between them (`m_between`) and a sandy fringe along the beach, heather patches |
| AUTUMN, ORCHARD | fallen leaves / petals (`m_leaf`, `m_leaves`): thick under the trees, thin in the open |
| ALPINE | the meadow in flower (`m_flower`, `m_blossoms`) |
| HEATH, VINEYARD | heather with russet or purple spikes; dry straw-coloured grass over stony earth |

Seasons: spring greener and with more blossoms, autumn yellower with the woods' leaves (none on the coast), winter with
snow on all wild grass (`snowAt()`, thin under trees; mown grass keeps its green under rime) out of which single straws
stand. How much follows `GroundLookS`/`seasonLook`, as for the trees.

- **Per hole** `Grass::build()` makes three textures: `grassField` (0.5 m; signed distances to the edges of the mown
  grass, the green and the sand, +-4 m, and the wild grass's height), `grassTone` (1 m; the wild ground's colour, the
  share of heather), `grassGrid` (1 m, 32-bit floats, filtered by hand in the vertex stage; height, stripe coordinate,
  shade at the trees' feet, baked sun). Slots 7, 8, 9. The shade is 0..0.996; the whole numbers above it are the lanterns'
  light (`Grass::setLamps()`, 0..255, evenings and nights from medium on).
- **The ground** is its own program (`groundSource()`): `LitFs` with `mode` fixed to 8 and `grassGround()` put in, so
  light, shadows, weather and haze are LitFs's own and follow every change there. Edges come out of the distance field
  (sharp at any distance, a round lip, a soft shade at the foot, a thin line from afar); the stripes run along the hole
  (`Grass::stripeAt()`, 5 m on the fairway, 1.4 m on the tee), the green has its checker.
- **The blades**: one tile of 4 m with 2800 blades, drawn again for every tile in view up to 70 m (Deck 56 m). All that
  differs from place to place is worked out in the vertex stage: height, colour, lean, light (LitFs's formula, one
  shadow tap). Every blade has a rank; the higher ranks sink into the ground first with the distance, the rest get wider:
  nothing pops. Tiles farther off draw only the first part of the mesh (`Fractions`), beyond 13 m plain triangles. On mown
  grass blades end at 15 m, on the green, sand, paths and water there are none. A blade may stand for something else:
  a sprig of heather, a blossom at the blades' height, a leaf or petal lying flat (the same mesh, the kind drawn from the
  blade's number and the place). Close by they are narrower.
- **Drawing** goes through `Renderer::drawGrass()`, not raylib's `DrawMeshInstanced()` (that makes and frees a buffer a
  draw): the tiles go up once a frame (16 bytes each), the plants (`GrassPlantVs`) lie in one fixed buffer a kind, cell
  after cell. Blades and plants are drawn before the ground, which then is not shaded where they hide it. Not in the
  shadow map nor in the mirror.
- **Gusts** (`gustAt()`): fronts across the wind that drift downwind (`Renderer::frameUniforms()` sums the way up); they
  bend blades and plants and run over the ground as a sheen.
- **Pressed down** (`grassRound()`, `grassNest()`, called by `Game` before the scene): the ball's nest, open towards the camera
  and growing with the ball's drawn size (it opens as the ball comes down), the other players' balls, the golfer's feet,
  the line of a putt to the pin. At most `GrassPresses` places. Round the ball the ground is calm (`calmAt()`): no
  blossoms, petals or leaves that could be taken for it. The ball's halo (`ballGroundColours()`) knows the grounds.
- **Cost**: `m_grass` (density) and `m_grassReach` in the render profile (`grass`, `greach` in `EVERGREEN_RP`); medium
  has half the blades up to 45 m, low none (the heather's cushions are painted on the ground then), phones none.

## Landscapes (themes)

`CourseSpecS::m_look` (`Course.h`) picks the landscape (`ThemeE`) and tints it; `Scenery::setLook()` builds trees,
ground colours, rough plants (tufts, marram, heather, flower clumps), the backdrop (wooded hills; a lake; dunes and the
sea with a lighthouse and sailboats; mountains with huts and fences) and the orchard's hedges from it, `lightFor( mood,
look )` shifts the light (cool lakes, windy coast, low warm autumn sun, crisp mountains, soft spring), the effects take
leaf fall and petals from `activeLook()`. `LightS::m_figureSky`/`m_figureGround` scale the light the figures (golfers, animals) get: the autumn
landscape lifts its sky and ground light for the shaded fairways but takes the lift back for the figures. `m_sunHeight` scales the mood's sun elevation (0.5 keeps it).

- **HEATH** (Heidekamp): heather over the rough and the semirough (the ground shader's cushions with a green-brown
  undertone, `GroundLookS::m_bloom` / `m_russet` through the year, plus 3D clumps near the camera:
  `heatherClump()`, a low speckled dome with flower spikes all over it, lighter to the tips; copper in autumn, frosted
  tips in winter), sandy paths and unraked natural sand
  scrapes for bunkers (`m_sandy`), birches and Scots pines (`PaletteS::m_scots`: orange-red upper trunks, flat crowns),
  dark junipers scattered in the rough (trees of the `Terrain`: the ball meets them), peat-brown moor ponds with a peaty edge and cotton grass, the
  woods beyond out of bounds thinned to pine and birch groups; backdrop `BackdropE::HEATH`: low swells, heather and
  grass patches, sandy blow-outs, two thatched farmsteads. Decor: bee skeps by the bench, a thatched shepherd's hut.
- **VINEYARD** (Rebenhang): its own season is autumn, the vintage (`nativeSeason()`). Walnuts, limes, low fruit trees,
  poplars (the conifers and every broadleaf of 19 m or more), willows among the broadleaves and on the river's banks;
  the hole's "vines" spots are blocks of 4 rows x 16 m (`Scenery::buildSpots()`, instanced `VINE` segments of 3.2 m
  standing on the ground at their place, so the rows step down the slopes, a cheap strip from 56 m (high) / 38 m
  (medium)), "wall" spots 12 m of dry-stone wall (`WALL`, drawn PLAIN), "heather" spots extra heather. The vine and wall
  meshes hang below their origin so the instanced shader's wind leaves them still. Backdrop `BackdropE::VALLEY`: a broad
  river along one side, the far bank rising steep with vineyard parcels (the TERRAIN shader draws their rows from
  uv = row coordinate, vine amount; `VINE_FAR` strips near the hole and out of bounds), a wine village with slate roofs
  and a slender spire, a castle ruin, a barge gliding up and down (`Scenery::bargeAt()`: on the hole's own river when
  it has one, smaller there, else now and then on the broad river); the water's current (`m_flow`, `m_flowDir`, a
  band's own in uv2) drifts ripples and glitter downstream. Decor: a wine barrel (grape crates in autumn) by the tee, a stone vineyard hut.

To judge a landscape on any course, two environment variables override the course:

    set EVERGREEN_THEME=2      (0 parkland, 1 lakes, 2 links, 3 autumn, 4 alpine, 5 orchard, 6 heath, 7 vineyard; themeLook() supplies tints)
    set EVERGREEN_MOOD=3       (0 morning, 1 midday, 2 afternoon, 3 evening)

`tools/show_shots.sh PREFIX` takes the presentation's series (flyover, each ball camera, a putt, slow motion and a replay, the banners in DE and EN); `EVERGREEN_FX=1` puffs, splashes and divots in front of the camera every 2 s; `EVERGREEN_NO_PAINT=1` leaves out the painted detail textures (to compare).

`tools/theme_shots.sh PREFIX [HOLE] ["COURSES"]` takes tee, flight, approach and green shots of every course (hidden
windows), `tools/sheet.py OUT.png IN...` puts shots on a contact sheet.

### Seasons

`src/Season.*`: `SeasonE` (spring, summer, autumn, winter). The wish is `SettingsS::m_season` (settings key `season`,
-1 "Wie der Platz" / "As the course", the setup's row "Jahreszeit"), `--season N` overrides it for a run.
`resolveSeason( wish, theme )` gives the season to show; a landscape's own season is `nativeSeason()` (ORCHARD spring,
AUTUMN and VINEYARD autumn, the others summer: HEATH's is the heather's late-summer bloom), and in its own season every course looks exactly as it was made. `Game::loadHole()`
hands the season to `Scenery::setSeason( season, hole, holes )` (rebuilds the hole when it changes; `activeSeason()` for
the effects and the critters) and to `weatherSetSeason()` before `weatherForHole()`.

- Scenery (`Scenery.cpp`): `seasonLook()` lets go of a look's seasonal tint (Goldbuche's orange, Kirschgarten's pink)
  and sets the leaf fall; `seasonPalette()` shifts the palette: spring fresh light greens, blossoming accent trees,
  more flowers, a rapeseed field; autumn gold/orange/red woods (one in three still half green), golden birches and
  larches, a red maple, stubble and ploughed fields, leaf litter; winter `PaletteS::m_bare`: the broadleaves, birches
  and orchard trees are built bare (`bareTree()`: limbs, forks, snowy twig tufts, snow along the limbs), the accent is a
  holly with red berries, frosted straw tufts (fewer), no flowers or water lilies, snowy fields, roofs and spires, the
  mountains white down to the valley. The ground's snow, the frost on mown grass, the ice and spring's fresh green are
  the shader's (`GroundLookS::m_snow`, `m_frost`, `m_ice`, `m_fresh` -> uniform `seasonLook`): snow on the rough and
  the woods' floor (thinner under trees, on steep banks and towards the cleared fairway, glitter close by), snow on the
  upward faces of all foliage (conifers' tiers, twig tufts, bushes), a frosty sheen on fairways, tees and greens, a rim
  of ice along the banks with open water in the middle (the ball still splashes).
- Light (`Weather.cpp`, `seasonLight()` in `weatherLight()`, only where the season is not the course's own): spring
  softer and fresher, summer clearer (the autumn course), autumn warmer and hazier, winter a lower pale warm sun, much
  light thrown back by the snow, a faint frost mist, cold but cosy grade. `lightFor()` itself is untouched.
- Weather: in winter the showers fall as snow ("Schneeschauer", "Leichter Schneefall", `WeatherNowS::m_snow`), the grass
  stays dry; `WeatherLayer` draws the snowfall (flakes in a box wrapping round the camera) and the golfer's breath.
  Leaves follow the season (autumn colours, spring petals and young leaves, a little snow slipping off bare branches).
- Play: winter only, `ConditionsS::m_fairwayRoll` 0.86 on fairways and tees (the ball's weather hook in `Ball.cpp`; the
  HUD's weather line says "Gefrorener Boden: Fairways rollen weiter"). The sims never set a season.
- Critters: in winter no butterflies, bees, dragonflies, fireflies, frogs, fish, and the hedgehog, marmot and mole
  sleep (`Critters.cpp`, after `planCritters()`). The hedgehog *companion* walks on, in a knitted cap and a scarf, slower and
  sleepy (`buildCompanion( m, k, winter )`, `CompanionFrameS::m_winter`: the critter layer sets it from `activeSeason()`).
- The minigolf's garden (`HoleSpecS::m_garden`): the mown lawn lies under snow too (`GroundLookS::m_lawnSnow` -> uniform
  `lawnSnow`; the rough's snow was always there). The same goes for the course seen from the clubhouse
  (`Scenery::setLawnSnow()`, set for the title screen only; a round clears its fairways). The garden's beds and hedges
  follow the season (`miniSceneBuild()`: fir sprigs, berries and snow in winter).
- Golfers: in play they wear the season's dress over their outfit (`seasonDressed()` in `Outfit.cpp`, set by
  `Golfer::setSeasonDress()`; each dress is a figure of its own in the golfer's cache). Winter: a knitted set in the
  character's own colours (the knitted hat's or the scarf's colour, else the first of hat, towel, bag, second colour
  that stands apart from the top and the hair), a bobble hat or ear muffs (`HeadwearE::EARMUFFS`: over buns, a visor's
  band, loose long hair; warm hats stay), a scarf, mittens on both hands (`FigureS::m_mittens`), long sleeves under a
  polo or a vest and tights under shorts and skirts (`FigureS::m_warm`). Autumn: a light zipped jacket instead of a
  polo. The menus (characters page, editor) show the outfit as chosen. `--page lineup` with `EVERGREEN_LINEUP_ALL=1`
  lines up all eight and two custom golfers, `EVERGREEN_LINEUP_DIST=M` moves the camera back, `EVERGREEN_LINEUP_BACK=1`
  turns them round (as the game's camera sees them).

### The evening round

The tee time "Abend" (or a course whose mood is evening) makes `weatherForHole()` set `WeatherNowS::m_dusk` from the
hole's place in the course (0.12 on hole 1 rising to 1 on hole 18; `LightS::m_dusk`, `weatherFx.w` in the shaders).
`weatherLight()` lets the sun sink from about 17 degrees to 2.5 degrees over the round; `twilight()` dims and reddens
the sun, deepens the zenith to blue, lays a violet haze, turns the clouds to dusk colours and keeps a floor under the
sky light (the course, the ball and the flag stay readable; the figures have their own floor). The sky shader shows
faint twinkling stars from about hole 12 on and a wider glow on the sunset's side. `LitModeE::LAMP` windows (villages,
mountain huts, the lighthouse's lamp, the clubhouse, the tee's lanterns) are dark glass by day and glow warm at dusk (a
few stay dark), with soft halos (`Scenery::m_glows`). Two lanterns stand by every tee of an evening round; the
clubhouse stands in a clearing behind the first tee and the last green (`Scenery::findClubhouse()`). The
`FireflyLayer` (`Effects.cpp`) puts fireflies over the rough and the banks as the dusk comes; the critters' own
fireflies and owls now follow the tee time too.

**The night** (`Night.*`, tee time "Nacht", `SettingsS::m_teeMood` 4, env `EVERGREEN_NIGHT=1` with
`EVERGREEN_MOOD=3`; `Game::nightWished()`, for the rounds and the minigolf): `weatherSetNight()` before `weatherForHole()`, `moonlight()` in `Weather.cpp`, `LightS::m_night`; the
shaders get it as `weatherFx.w` = dusk + night (the sky's moon, the water's moonlit rim). `LanternLayer` (a decor layer
of every dusk) stands lanterns on `nightLanternSpots()` (behind the green, along the path, else beside the fairway; no
collision; 18, 8 on Android and low) with additive light pools, no shader lights. `nightBallGlow()`, `nightBallTrail()`,
`nightPinGlow()`; the glow ball is `BallLookE::GLOW`.

**Photo tasks** (`PhotoTasks.*` window-free, `PhotoCard.cpp`): twelve tasks met by the scene (subjects in view, big
enough, not behind a hill or a tree; season; dusk), checked on the shutter in the round, the walk and the minigolf; the
critter layer lists its animals (`photoCritters()`) while the photo mode updates it. Stickers `moment:photo_*` on
`page:photos`. Sim suite `photo`. **The mix's levels** are in `Mix.*`, measured with `tools/loudness.py`
(`docs/AUDIO.md`).

### Christmas time

`Xmas.*` decides once per loaded hole (`xmasBegin()`): the switch `--xmas 0|1` beats everything; sims, demos and hidden
runs know only the switch; else the setting (`SettingsS::m_xmas`, key `xmas`: automatic, on, off), automatic being the
system date from 20 December to 6 January. `xmasActive()`: the terrace, the pointed caps, the hole-out moment.
`xmasCourse()`: the same and winter is shown -- only then the courses are decorated. `xmasSeasonWish()` turns "as the
course" into winter; a season the player picked stays, and so does the daily round's (`eventSeason()` comes first, so its
hole, weather and wind are the same with and without Christmas; suites `daily` and `save` pass with `--xmas 1` too).

- **Courses** (`XmasDecor.*`, a decor layer): `xmasPlan( terrain, level )` works out from the terrain alone what stands
  where (a snowman by every tee with presents or a sled, a line of pennants and lights on the other side, the footbridges'
  rails, the nearest firs in view of the tee and by the green, else lights round trunks). Nothing within 0.8 m of the
  fairway, 3.3 m of the straight line to the flag, or on a lantern's place (`nightLanternSpots()`); solid since 0.7 (see
  "Things in the ball's way"), so the set no longer depends on the graphics level. Suite
  `xmas` checks it on all holes. The meshes are made on a worker (`unloadHole()` waits for it, it reads the terrain):
  three merged ones (toon, plain, bulbs unlit), the firs' ornaments instanced with the trees' own transforms (they
  sway along), the glow one batch of soft dots, wider with `m_dusk`. Level = graphics, on phones at most 1.
- **Terrace** (`ClubhouseXmas.*`): one call in `Clubhouse::draw()`; its pennants take the bunting's place, the wreath keeps
  clear of the shelf with the medals.
- **The clubhouse of the courses:** bulbs in `Scenery::buildLanterns()`' lamp mesh (no draw call more).
- **Caps:** `HeadwearE::POINTED` through `xmasDressed()` (golfers), `buildCompanionCap()` on the head node (companions).
- **Balls, trails, stickers:** candy cane and Christmas stars open at Christmas and stay (`stat:xmas:gift`); bauble and
  snowflakes with the page `page:xmas` (`StickerPageS::m_extra`: it does not count for the whole book).
- **Close-ups:** `--critter-closeup xmas:snowman|gift|sled|line|bridge|fir|trunk` (`--angle 180`: from the front).

### The feasts

`Feasts.*` holds the rules without a window: `easterSunday()` (Gregorian computus), `feastDate()`, `feastsDecide()` (pure)
and `feastsBegin()`, called once per loaded hole in the place `xmasBegin()` had: it decides Christmas too. The switch
`--feast` beats everything; sims, demos and hidden runs know only the switches; else the settings `feast_auto` (0 by the date,
1 off), `feast_pick` (0 none, else FeastE + 1: this feast now), `feast_birth_day`, `feast_birth_month`. A feast picked by hand
sets *automatic* Christmas aside where it does not fit (no eggs in the snow) and brings it for New Year's Eve; the key `xmas`
on "on" or "off" always counts. "As the course" becomes spring at Easter, an autumn evening at the lantern festival (the dusk
raised to 0.6 from the first hole on); what the player picked stays.

- **What stands on a hole** (`FeastDecor.*`, a decor layer): `feastPlan( terrain, state )` from the terrain alone, the same
  every time and on every graphics level. `GroundSpots.*` has the rules (off tee, fairway, green, sand, water; 3 m and more
  off the line to the flag; not on a lantern's place), shared by all feasts. Shapes: `FeastProps.*`.
- **Easter:** eight eggs (`FeastPlanS::m_eggs`), found by a ball passing within `EggBall` (3.5 m) low over the ground, by the
  golfer walking to the next ball within `EggStand` (7 m), on the walk within `EggFoot` (1.7 m). They never touch a ball. A
  club player finds 2.9 of 8 just by playing. `BasketS` counts, `FeastHud.*` shows it for a few seconds.
- **New Year:** `feastFinaleView()` finds the camera on the last green, `feastFinaleStart()` in `Game` when the round is over;
  `HOLE_DONE` lasts 17 s then (9 s in a demo) or until a press; the night falls through `weatherRaiseDusk( dusk, night )`
  (`WeatherNowS::m_deep`); only HUD elements from order 80 on are drawn. `Fireworks.*` plans the rockets from a seed and
  draws soft dots (additive in the dark), no lights, no full-screen effect; openings are never closer than `FireworkGap`
  (0.62 s). In a `--script`, `play` leaves the finale running: `until SCORECARD 20`, or `key space`.
- **Lantern festival:** `buildCompanionRod()` and `swingLantern()`: the companion's lantern on a rod tied round its
  shoulders (its mouth may hold the flag or a ball), swinging with its steps.
- **Terrace** (`ClubhouseFeasts.*`): one hook each in `Clubhouse`'s build, update and draw; the places are constants at the
  top of the file. Party hats: `HeadwearE::PARTY` (40, not in the wardrobe) through `partyDressed()`; they go before Christmas
  caps, those before the season's.
- **Two feasts at once** (a birthday at New Year, at Easter, in the lantern days): the cake keeps the middle of the boards, the
  other's thing (`PartS::m_middle`) stands at `Aside`, in front between the golfers (`makesRoom()`). Only one hangs its things
  over the terrace: lanterns before the birthday's flags before Christmas's pennants (`ClubhouseXmas`: `m_over`) before the
  reward's bunting. `feastGreeting()` has a line for each pair. The suite `terrace` measures every pair.
- **Presents, stickers:** Easter egg (12 eggs), lampion and the trail of sparks (a hole at the feast) open and stay; the page
  `page:feasts` (`m_extra`) gives `REWARD_FEAST_BASKET` (15).
- **Close-ups:** `--critter-closeup feast:pig|hare|basket|egg|crook|line|balloons` with the feast on. Suite `feasts`.

### Things in the ball's way

`Obstacles.*`: upright capsules and boxes with round edges (`ObstacleS`) that hang on the `Terrain`
(`Terrain::setObstacles()`), so the ball, the preview, the power mark and the computer golfer all meet the same ones.
`Game` sets `feastGroundObstacles()` when a hole is loaded: Christmas's snowmen, presents, sleds and posts, the feasts' pig,
basket, present with balloons, crooks and posts. The hare leaps aside instead. `obstacleStep()` in `Ball.cpp` runs only when
the list is not empty: **with nothing standing there every path is bit for bit 0.6's** (suite `feasts`, and `physics`, `roll`,
`balance` print the same numbers). The spectators' stands ("Spectators") and a master hole's landmark (`masterObstacles()`) hang
on the same list, always in the order feast, crowd, master; the best shots build it the same way (`HighlightShow.cpp`). Balls
bounce off softly, tilt off a flat top, and come to rest against a thing only for a moment:
one that rests within `ReliefAt` (1 m) is dropped free of penalty at least `ReliefTo` (1.35 m) away, not nearer the hole
(`HolePlay::relieved()`). `Wobble.h`: what was hit sways and settles.

**The daily round** must give every device the same hole whatever is set there: `setFeastGround( false )` takes everything
solid away (it is not drawn either). Caps, lights in the trees, the terrace, the hare and the eggs stay, the ball never
touches them. The minigolf's garden has feast things on its edges only, off every lane and without bodies.

### Water you can see

`src/WaterHint.*`: `Game::drawScene()` calls `waterHintUpdate()` every frame while a shot with a preview is set up. It
finds the nearest water within reach of the landing point, its roll and the flight's last 40 % (the reach grows with
the shot, 12 to 50 m) and judges whether the camera sees it: rays to points of the pond against the terrain and the
trees, and how tall the sheet stands in the picture (under about a degree it is a sliver). Hidden water turns the
landing ring blue (`Game::drawPreview()`) and the HUD element `waterdrop` (order 9, `HudWater.cpp`) draws a water drop
with "Wasser" / "Water" at its place. `WaterHintS::m_near` (water within 40-70 m of the shot's line) widens and
brightens the ponds' shore band with a gentle glint (`Renderer::setWaterHint()`, uniform `waterHint`); the water is a
little lighter at grazing angles anyway, and the banks near the line of play carry more and taller reeds and a pale
band of gravel and dried mud (`Scenery::buildGround()`, from a chamfered distance to the water). Hidden water makes the
band wider and brighter still. From the tee: the `Terrain` thins the trees that stand in the sight lines from the
aiming camera's usual place to water near the line of play (`thinSightLines()`: about two of three go, physics and
drawing alike), and the aiming camera (`aimPlace()` in `CameraRig.cpp`) stands higher and further back by how much of
the water out to the shot's landing zone that usual place would not see (`hiddenWaterAhead()`: behind a rise or
trees, or under a degree and a half).

## Weather and the time of day

`src/Weather.*`: one `WeatherE` per round (clear, fair clouds, breezy, summer rain, morning mist, golden hour, drizzle -
drizzle only on AUTUMN/ALPINE courses, mist only chosen in the morning, golden hour never at midday), picked by
`chooseWeather( theme, mood, seed )` with weights per landscape, or wished for: `SettingsS::m_weather` (settings key
`weather`, -1 = as the course likes; a menu row can list `weatherCount()` entries named by `weatherName( i )`, -1 included),
`--weather N`, env `EVERGREEN_WEATHER`. `Game::loadHole()` calls `weatherForHole()` (stores it in `RoundS::m_weather`)
before the hole's light and wind are made. Over a round the sun moves within the mood (or the tee time): a little west,
higher in the morning, lower in the afternoon and evening, hole 1 to 18.

- Look: `Renderer` turns every frame's light into `weatherLight( light )` (clouds, veiled sun under a light grey sky,
  drifting mist banks that lift from hole to hole, a low golden sun, the rainbow in the sky shader opposite the sun,
  wet sheen on mown grass, rain rings on ponds). `Effects.cpp` (`WeatherLayer`) draws the rain streaks and splashes and
  sends seeds/fluff and leaves along the wind; grass tufts lean and flutter with it (`InstVs`).
- Play: `activeConditions()` (`ConditionsS`): rain 1.25x rolling resistance and 0.86x bounce on grass (drizzle 1.12 /
  0.93) through the marked weather hook in `Ball.cpp`; breezy 1.2x wind and 1.7x gusts in `Wind::reset()`. All 1 in
  clear weather and in the sims. `weatherHud()` (`WeatherHudS`) gives the HUD the name, a condition line and the numbers.
- Presentation: `Showcase::quiet()` / `hudQuiet()` is true during replays, banners, slow motion and the photo mode;
  toasts and the critter discoveries wait meanwhile.

## Painted detail and the water's mirror

`tools/make_textures.py` paints eight pictures with the local image generator (FLUX in WSL, always under
`G:\Tools\Games\gpu_card.py`), makes them seamless and packs their brightness into `assets/textures/ground_detail.png`
(turf, meadow, sand, rock) and `nature_detail.png` (bark, leaves, ripples, blossom). The shaders only modulate the
course's own colours with them (slots 13 and 14; missing files: the procedural look alone). On high quality
`Scenery::reflect()` has the renderer draw the hole mirrored about the pond nearest the view (slot 12); medium and low
keep the painted sky and the woods' band. The setting `flyover=0` in settings.ini (Options -> Display) switches the hole flyover off.

## Competitions, the tour and training

| Module | What it does | Needs a window |
|---|---|---|
| `Autopilot` | also the error model (distance and direction scatter by club, lie and skill; putting reads that miss some break; fluffed shots; pressure), `SkillLevelE` with `skillOf()` (calibrated by the `balance` suite), `PlayStyleS`, `pilotPlayHole()` | no |
| `Rivals` | sixteen rivals (`RivalS`: names, a line, look, colours, level, style), `RivalRegistrarS`, `rivalCharacter()`, `rivalPilot()` | no |
| `Tournament` | `TournamentS`, `pickField()`, `leaderboard()` with shared places, `podiumLines()` (without the first three where the podium is drawn), `FieldSim` (the field's rounds on a worker thread, deterministic per seed) | no |
| `MatchPlay` | `MatchS`, holes won/lost/halved, "2 auf", dormie, "3 & 2", `matchConcedes()` | no |
| `Career` | the Evergreen Tour's season (`tourEvent()`), points, unlocks, "Alles freigeschaltet" (`unlockAll()`, on by default; the menu row "Freischalten durch Spielen" turns it off), menu choices; all in `SettingsS::m_stats` (`career:*`, `unlock:*`, `opt:*`) | no |
| `Training` | the drills (range, putting, approach, longest drive, nearest to the pin, the daily round), scoring, records (`train:*`, `ld:*`, `ntp:*` in `m_best`; the daily round's: `Daily`), the drill's HUD panel and the range's target rings (a `DecorLayer`) | rules: no |
| `Events` | the running event and the hooks `Game.cpp` calls (`eventSetupRound`, `eventPilot`, `eventHoleSpec`, `eventHoleSeed`, `eventHoleStart`, `eventShotDone`, `eventConcedes`, `eventCanConcede`, `eventHoleDone`, `eventDrawBetween`, `eventRoundOver`, `eventSkipScorecard`, `eventAfterPages`, `eventAbandon`); the event's HUD line | draw: yes |
| `MenuEvents` | the pages TOURNAMENT (hub), CAREER, STANDINGS, TOURNEY_SETUP, MATCH_SETUP, PRIZES, TRAINING, TRAINING_DONE (TOUR_FRIENDS: `StoryPage.cpp`) | yes |

A match's rival is a hot-seat player with `RoundS::m_computer[1]` and their own golfer in `RoundS::m_look[1]`; the game
lets the rival's `Autopilot` swing (hold X to hurry it along; Tab concedes the rival's putt). Test runs pick an event
with the environment variable `EVERGREEN_EVENT=tournament|match|career|range|putting|approach|longest|nearest|daily|target`
(and the cosy modes `minigolf|walk`, see "Cosy play")
together with `--demo`. Pages for screenshots: `career`, `tourney`, `match`, `standings`, `prizes`, `prizesmatch`,
`trainingdone` (the result pages with sample results). Sim suites: `balance` (course x skill table), `career` (the
rules above).

### Spectators

**Who comes** (`crowdLevel()`, no GPU): `SettingsS::m_crowd` (`crowd_show`: events, always, off), the kind of round and the
hole's place in it; `CrowdGame.cpp` asks the running round before a hole is loaded (in a match it counts back from the first
hole that can end it). Never in the daily round, a drill, practice, the tutorial or a cosy mode.

**Where** (`crowdPlan()`): the same every time for a hole and a level, worked out from the `Terrain`: stands around the green
and off the fairway, clear of greens, fairways, bunkers, water, trees, paths, the feasts' things, a master hole's board
(`masterBoardAt()`) and the lines from tee, landing spots and approach to the pin. Who was there is kept per hole, so the best shots
show the same people. Suite `crowd` checks all of it on every hole of every course at every level.

**The ball**: each stand is one soft body (`ObstacleKindE::CROWD`, see "Things in the ball's way"): the ball is kept off at the
rope, never touches anybody, and gets a free drop when it rests against a stand; a drop from the water never lies behind one. Preview and computer golfers know them. With
nobody there the list is empty and every flight is bit for bit the same (checked).

**The picture** (`CrowdLayer`): a person is about ten pieces (torso, legs, arms, head, hair, hat, what is held ...); every piece is
drawn once for all who wear it. An instance's 16 numbers are no matrix but place, lean, head, both hands and the face
(`packCrowd()`), the colours come from a row of a small palette. The fragment stage is the golfers' `FigureFs` with its uniforms
turned into variables (`crowdFragment()`): **a new uniform in `FigureFs` that differs from figure to figure must be added to
`CrowdOwn`** and set in `CrowdFsMain`; the suite fails when one of the names is no longer found. All instances of a pass lie in
one buffer (`InstancesS`). No outline beyond 26 m, no small pieces beyond 42 m, no shadow beyond 45 m, nothing in the water's
mirror. Whoever stands between a camera and the ball, the golfer or the cup is thinned out of the picture (`crowdBlocks()`), in the
replays and the best shots too; in the photo mode only somebody right before the lens (`critterPhotoOn()`).

**What they do** (`CrowdActor`): eyes, head and body follow the ball; hush while somebody swings; cues (`CrowdCueE`)
from the decor events, each on their own beat. `Audio::setGallery()` gets the side and the nearness of the stands; the applause
that the game plays anyway then comes from there (`galleryGains()`), and with nobody there it is as before.

`RenderProfileS::m_crowd` is the share that comes: 1 on PC and Deck, 0.75 and 0.5 on faster phones, 0 on slow ones (then without
bodies too). For looking: `EVERGREEN_CROWD=0..3` (the level), `EVERGREEN_CROWD_RIVAL=<id>`, `EVERGREEN_CROWD_CUE=clap|cheer|gasp|
sigh|duck|wave`, `--closeup --critter-closeup crowd1..9|crowd-face0..|crowd-dog|crowd-picnic|crowd-rival [--angle A]` together
with `--start green`.

### The rivals' stories

`StoryTexts.cpp` holds sixteen `RivalStoryS` (in both languages): a title, five chapters, three greetings (the first one for the
first meeting), lines for after the round (`{m}`: how it ended, "Du warst drei Schläge besser", `{b}`: the birdies) and a friend among the others.
**A new rival needs a story there**; the suite `crowd` checks that everybody has one, that friendships are mutual, the length, two or
three sentences a chapter, the marks and the glyphs.

`Story.*` keeps in `SettingsS::m_stats` (so in the save and its backup): `story:<id>` chapters told, `story:read:<id>` read on the
page, `story:met:<id>` rounds together, `story:won:<id>` how often the player was ahead. `storyTell()` is the only place that moves
a story on: one chapter a competition, whoever won, never skipping one.

`StoryGame.*` is what `Events.cpp` calls: `storyEventStart()` chooses the host (somebody of the field whose story is not through,
rather one that has begun), `storyTournamentOver()` / `storyMatchOver()` say the line on the prize-giving (`EventResultS::m_says`,
`m_sayer`), tell the chapters (the host's and that of whoever watched at the last green; in a match the opponent's) and give the
stickers; an event that is left early tells nothing, a demo counts nothing. The HUD element "story" shows the greeting on the
first hole and the state of play on the last one (in a match: on any hole that can end it). After the prize-giving the page
"Freunde auf der Tour" opens by itself when there is a new chapter (`storyNews()`). Page for screenshots: `friends`
(`EVERGREEN_STORY="rival chapter"` opens a card, `none` nobody met). `EVERGREEN_EVENT=tournament3|match3` plays only the last three
holes.

## Team rounds

"Spielart" in the play setup (`team_mode`: 0 everybody for themselves, 1 alternate shot, 2 best ball; `team_split`: four
players as two teams of two; `team_partner`: who partners somebody playing alone). Only a free round can be one:
`teamRoundStart()` is asked by `Game::startRound()` with `free` false for events, the tour, the daily round and the drills.

**The rules** (`src/TeamPlay.*`, no window). A team round is an ordinary `RoundS`. After a stroke the team's `HolePlay` is
copied to all members, so every member's card says the team's score and the rest of the game (drops, penalties, pick-up,
holing out, the hole's end) needs no second set of rules; `teamCards()` gives the round with one row per team for the
scorecard and the winner. `teamShotDone()` returns what comes next (`TeamStepS`: a player, a choice, the hole's end),
`teamChoose()` takes a ball, `teamTakeBackShared()` / `teamTakeBackBall()` undo. Who begins alternates by hole inside a
team; a team strikes all its shots of a spot and chooses before the other team plays; between the teams the honour and
the distance decide. One candidate, or a holed ball, skips the choice.

**The partner** (`teamPilot()`) is an `Autopilot` with the skill 0.42 / 0.55 / 0.70 by difficulty, a little below the
rivals (0.45 / 0.6 / 0.8). It plays through the same meter as a rival; X hurries it.

**What is kept.** `Game::recording()` (personal records, statistics, achievements, ghost, medals) is false in a team
round, `Game::keeping()` (album, stickers, team records) is not. The feasts' and Christmas's stickers and presents and the
moments of a round (snow, stars, rainbow) count there too: `holeMoments()`, `roundMoments()` (`Records.h`). Team records are best scores with keys of their own
(`best:team_alt2:<course>:<length>`), one per way of playing and team size. The keys are lines of `settings.ini`, so the
save backup has them.

**On the screen** (`src/GameTeam.*`, `src/TeamHud.*`). `Game::ScreenE::CHOICE` is the choice: one still overview from
behind the rearmost ball (`teamChoiceCamera()`), a tag on each ball, the cards. `teamWatchPlace()` finds the partner's place
(in the picture, off the line, out of the swing, dry); the second figure is the same `Golfer` with a swapped pose
(`poseOther()`, `swapPose()`), not a second skeleton. The high five (`ReactionE::HIGH_FIVE`): `teamFivePlan()` works out
from both figures' arms (`Golfer::armOf()`) how far apart they stand and at what height the palms meet; the arms are then
solved to that point (`SwingPoseS::m_handAt`, `m_handW`). When no place is found (very unequal custom figures on a slope)
they only cheer. Under New Year's fireworks the two stand side by side and look up (`teamFinale()`). The partner's companion is a second caddie (`CaddieStateS::m_second`, `DecorContextS::m_partner`).
The HUD element is `team` (order 14); while the touch buttons need its place, the hole's panel says it (`teamTurnText()`).

Test runs: `EVERGREEN_TEAM=alt|ball[,split]` makes `--demo`, `--soak` and the sample pages team rounds (with
`--players N`; pages: `EVERGREEN_TEAM_PLAYERS=1..4`); `EVERGREEN_TEAM_FIVE=1` counts the first shot as holed, so that the
high five comes at once, and logs how far the palms are from their meeting point. Pages: `teamsetup`, `teamhud`,
`teamchoice` (`EVERGREEN_TEAM_SPOT=green`), `teaminterim`, `teamcard`; the sticker page is `EVERGREEN_STICKER_PAGE=14`.
Sim suite `team`: the rules of both ways of playing with penalties, take-backs, pick-up and two teams, records, what a
team round must not touch, the partner's places on every hole, the high five of every pair of figures.

## Daily round, ghost, statistics, medals

**The daily round** (`Daily.*`, page `PageE::DAILY` from "Gemütlich spielen" and "Training"). `dailyOf( date )` works a
local date out: the hole (a shuffle of all holes per turn of as many days, so that every hole comes once before any
comes again), the pin (up to six candidates on a flat spot of the green, rounded to 5 cm), wind, gusts, weather, tee
time and the calendar's season. Everything comes from `Rng.h` with whole numbers wherever a choice is made, never from
`std::uniform_*_distribution` (every library has its own), so the PC, the Deck and the phone agree; the `daily` suite
holds a few dates to fixed results, so a build that draws differently fails, and prints a fingerprint of 60 days' pins
to compare (Windows and Linux: the same). A new course or a changed draw changes
the days for everybody: then note the new values there. The pin needs the hole's ground (up to a second), so the pages
ask `dailyReady()`, which works on a thread. The round runs as the drill `DrillE::DAILY`; `Game` asks the hooks
`eventHoleSpec`, `eventHoleSeed`, `eventWindScale`, `eventSeason`, `eventWeather`, `eventMood` and gets the day's
conditions whatever the settings say. The difficulty stays the player's, but the wind is always medium's.
Any number of tries; the best is `m_best["daily:<yyyymmdd>"]`, one key per day played. The streak is worked out from
the set of those keys alone (`dailyStreak()`): a clock set back or forward can add a day but never break anything.

**The ghost** ("Geist", `Ghost.*`, `GhostPlay.*`, setting `ghost`). The ball of the best round on this course and length,
or of today's best try, flies along: my k-th swing starts its k-th shot. It is drawn only (nothing collides with it, the
camera and the aim do not know it), fades near my ball and the lens, and shows in rounds of one player and in the daily
round. *Paths, not inputs:* replaying the inputs through the simulation would need the same wind clock, frame times (the
spin nudges) and `sin`/`cos` to the last bit; MSVC, GCC and the NDK differ there (and contract multiply-adds
differently on ARM), a tree or the cup's lip makes metres of it (the `stats` suite's computer rounds with the same seeds already score a
little differently under MSVC and GCC), and every later change of the physics would send old
ghosts into the woods. Sampled paths (10 per second and every bounce, centimetres) are right everywhere and for ever
and cost about 4 bytes a point. A golfer figure for the ghost would mean a second skinned body per frame; a tiny
ghost floating over the resting ball does the job for a few hundred triangles.
Recorded is every player's own round that counts (`Game::recording()`) and the daily round; not tournaments, matches,
drills, practice, minigolf, the walk or the demo. `EVERGREEN_GHOST_TEST=1` records and shows it in `--demo` runs (use a
scratch `--settings-dir`: this writes files even in test runs).

**The statistics** (`Stats.*`, page `PageE::STATS`, opened from the album's tab "Rekorde & Statistik"). `recordHole()` calls
`statsHole()`, so they count what the records count. **The medals** (`medalFor()`): 9 and 18 holes by strokes against
par, more generous on hard, stricter on easy; looks only. The limits are held against the computer golfers by the
`stats` suite: on medium a good player (+1 on average) wins gold in roughly two rounds of five, a club player (+7)
silver or bronze. Old saves: the best rounds they hold count by the strictest limits (the difficulty is not known).

**The weekly cup** (`WeekCup.*`, on the daily round's page). A week is seven whole days from its Monday, worked out on day
numbers, so neither the clocks' change nor the turn of the year matters. A day counts with its fewest strokes, on the day
(`daily:<date>`, as ever) or caught up later in the same week (`cup_late:<date>`): kept apart, so `dailyStreak()` and the
day's best never see a day caught up. A day's par is written down with its result (`cup_par:<date>`), so a week in the past keeps its
cup when a later version draws other holes. Bronze is all seven days, silver level par, gold three under
(`CupSilverToPar`, `CupGoldToPar`); looks only. A try belongs to the day it was started for (`DrillSessionS::m_daily`), and
to the cup only if it was started in that week (`cupRecord()`). The page asks `dailyPlace()` for the seven holes (no
ground needed). The terrace has one line for it, `cupShelfDraw()`: a bracket of its own right of the shelf, because the
shelf's next free place lies behind the porch post. Suite: `cup`.

**Ghosts from friends** (`GhostShare.*`, page name `ghosts`). `shareExport()` packs a ghost with a name (`share_name`) and a
random number of 24 bits (`share_id`, made at the first file; it only tells the own files from the others') into one
file, reads it back and renames it. **A file from outside is untrusted**: the size before reading, every length before
taking, the checksum, then `shareCheckRun()`: course, length, holes, par, strokes, finite paths near the hole and no
faster than a ball. No name or key from a file ever becomes a path. What does not pass is listed with its reason.
`shareFolders()` gives `Documents/EvergreenOpen/Geister`; a test, a hidden run or one with `--settings-dir` gets `Geister`
in its own folder, never the documents. `ghostChallenge()` (GhostPlay.h) arms the friend's ghost for the next round:
one player, that stretch; the own ghost is recorded as ever, the friend's is never copied into `ghosts/`. A daily hole
of another week can be played against a friend; it counts for nothing then. Suite: `share` (damaged, cut, flipped and
random files among it).

**The best shots** (`Highlights.*`, `HighlightShow.*`, setting `best_shots`). Nothing is recorded for them while playing: when a
shot has ended, `Highlights::add()` looks once at the frames the instant replay has kept anyway, judges the shot, and keeps a
nice one's path thinned to 1.5 cm; four of a kind at most, so the memory does not grow with the round (the suite's worst
case: 0.5 MB). `choose()` takes three, with a penalty for the same kind and the same hole, the best last. Not kept: the
computer's shots, given putts, tap-ins, lost balls, drills. `highlightPlan()` looks for the cameras in the terrain
alone: one for a putt or a short chip, one at the strike and one at the landing for the rest, each with room to every
crown and trunk, over the ground and the water, and with the ball in view. The show takes whole frames of the game
(`Game::m_best`, like `Cosy`): the card, the hole built behind it (ground and cameras on a worker), the shot, the next one.
The golfer's eyes follow the ball (`gazeAtBall()`), the light is the hole's own (no finale's night), messages wait in the top right
corner. `EVERGREEN_BEST=1` starts it by itself on the scorecard, for demo and soak runs; on the pages `card`, `card9`,
`interim`, `teamcard` and `teaminterim` it shows the button, the hint and a message. Suite: `highlights` (real rounds on every
course: room, order, view).

### Files in the settings folder

| File or key | Holds |
|---|---|
| `settings.ini`, `ghost=0/1` | the option "Geist" |
| `best:daily:<yyyymmdd>=N` | the fewest strokes of a day (the streak follows from these) |
| `best:long:<course>=N`, `best:medal:<course>=1..3` | the longest shot (dm); bronze, silver, gold |
| `stat:cs:<course>:<what>=N` | per course: `holes strokes putts fwh fw gir birdies eagles aces`; `stat:eagles` overall |
| `best:cup_late:<yyyymmdd>=N`, `best:cup_par:<yyyymmdd>=N` | the weekly cup: a day caught up; the par of a day played |
| `share_name=`, `share_id=` | the name and the number that go with a ghost to a friend |
| `best_shots=0/1` | the scorecard offers the best shots |
| `ghosts/<course>_<3\|9\|9b\|18>.ghost`, `ghosts/daily.ghost`, `ghosts/late.ghost` | a ghost each (the daily one and the one of a day caught up hold their date; another day's is ignored and overwritten) |

A ghost file is binary, little endian, at most 128 KB (18 holes of a club player: about 19 KB): `EGGH`, version, date,
difficulty, key, then per hole its strokes and per shot the points as differences to a straight prediction in 7-bit
groups, at the end an FNV-1a checksum; the exact layout is in `Ghost.h`. It is written beside and renamed. Files that do
not read cleanly are ignored. A backup needs `settings.ini` and the folder `ghosts/`; without the latter only the
ghosts are lost.

Sim suites: `daily` (dates, draw, streak, ghost), `stats` (counting, old saves, medals), `cup`, `share`, `highlights`. Pages for
screenshots: `daily`, `ghosts`, `stats`, `statscourse`.

## Cosy play (Gemütlich spielen)

The main menu's "Gemütlich spielen" / "Cosy play" (`PageE::COSY`, `MenuCosy.cpp`) offers minigolf in the clubhouse garden
(with the setup's players), the walk on a course, and per course its target game and nearest to the pin. Minigolf and the
walk are `Cosy` modes: the menu asks with `cosyRequest( mode, course )` and `MenuEventE::START_COSY`; `Game::frame()` then
hands the whole frame to `Cosy::frame()` (after the input and the toasts). `Cosy` is a friend of `Game` and drives its
renderer, scenery, terrain, golfer, camera (`CamModeE::FREE`), decor layers (the critters and the companion), meter,
audio and showcase (the photo mode, F12). The target games are drills (`DrillE::TARGET`, `NEAREST`) played through the
ordinary round; after them the menu goes back to the cosy page (`cosySetReturn()`, `eventAfterPages()`).

Hooks outside the cosy files: `Game.h` (friend, member `Cosy m_cosy`), `Game.cpp` (`init()`: `startFromEnv()`;
`shutdown()`; `frame()`: the hand-over; `handleMenu()`: `START_COSY`; `beginShot()`, `updatePinPower()`, `aimAtPin()`,
`draw()`: a target game aims, marks and measures at its object, `drillAimPoint()`), `Menu.h/.cpp`, `MenuPages.cpp` (the
page, the main menu's row), `Training.h/.cpp` (`DrillE::TARGET`, `DrillSessionS::m_target`, its scoring, records
`tgt:<course>`, the HUD panel), `Events.cpp` (`EVERGREEN_EVENT=target`, the way back to the cosy page), `Golfer.h/.cpp`
(`SwingPoseS::m_carry/m_walk/m_stride/m_sit`: the walk's gait and sitting), `CMakeLists.txt` (suite `minigolf`).

### Minigolf

- `Minigolf.h/.cpp`: the lanes as data (`MiniHoleS`: the felt as polygons, timber rails as segments `MiniSegS` with a
  thickness and a bounce, posts, height pieces `MiniShapeS` - wave, ramp, bowl, arch -, ponds, the bridge, the tunnel,
  the windmill: door, depth, a turn of the sails in 8 s, a sail closes the door when it hangs within 12.6 degrees of
  straight down) and the ball's own physics (`miniStep()`, 240 Hz in two halves: the felt's rolling resistance
  0.55 m/s^2, the slope, rails and posts, the sail, the cup takes a ball slower than 1.35 m/s, the pond, the bridge;
  a ball found off the felt is put back and counted). Full power is 4.4 m/s. A lane's rails are looked up in a 25 cm
  grid (`miniPrepare()`). `miniWayLeft()` is the way to the cup round the rails (Dijkstra on 4 cm cells);
  `miniPlan()` tries every direction and power (coarse, then fine) and keeps the holing stroke whose neighbours hole
  too, else the shortest way left; `miniPlanPower()` the power mark along an aim; `miniStrikeTime()` waits for the
  sails. The computer plans on a worker thread.
- `MinigolfHoles.cpp`: 1 Welle/wave, 2 Brücke/bridge over a moat, 3 Schnecke/snail (round arena, an inner shell open at
  the top, the right-hand gutter closed: in round the left), 4 Tunnel (a hollow log off the middle), 5 Slalom, 6
  Rampe/ramp up to a ledge, 7 Bande/bank shot (an L with a 45 degree corner), 8 Teich/pond (a penalty stroke, again from
  where it was played), 9 Windmühle/windmill. Three rows of three, 7.5 m apart.
- `MinigolfScene.cpp`: the garden is a hole of its own (`miniGardenSpec()`: a lawn in front of the first tee of the
  course's landscape; trees, benches, a bird house, a picnic). The clubhouse terrace (`Clubhouse::placeAt()`,
  `MiniTerraceAt`) stands at the garden's far end looking over the lanes, its golfers watching; the final card's camera
  looks at it. The lanes stand
  on timber frames 0.14 m over the highest ground under them; meshes: felt (lighter on the rises), rails with caps,
  red-and-white posts, the bridge's planks and rails over its moat, the pond with stones and a lily pad, the log, the
  white windmill with a red cap (its sails a mesh of their own, turned by the clock), gravel paths, low hedges, flower
  beds, the lanes' number posts.
- `MinigolfPlay.cpp`: every player plays a lane out before the next (hot seat, one to four, the setup's golfers; two
  alike wear different outfits), the game's `SwingMeter` with the putter's window (the timing error turns the putt up
  to 1.8 degrees), aim with the aim keys (X fine, F straight at the cup, C the lane from above), the power mark and the
  putt line (assists; on easy the whole way, else to the first rail), at most six strokes (then 7 on the card), the
  card after each lane and at the end, records `mini:best` (fewest strokes), counters `mini:rounds`, `mini:aces`. The
  companion of the player at the lane watches from beside it. Each ball wears its player's look where that tells the
  balls apart (`Cosy::miniBallLook()`; the classic white or a look two players share keep the minigolf colours red,
  blue, yellow, green); the card's dots follow. Sounds: `MINI_RAIL` (rails and posts, by the speed into them), `MINI_BRIDGE`,
  `MINI_CUP`, `MINI_WINDMILL` (each sail sweeping past, softer from afar, and a ball off a sail), `SPLASH` in the pond.
- Sim suite `minigolf`: every lane holed by a planned sequence within three strokes (the sails turning), 260 random
  putts per lane never off the felt and all coming to rest, the sails closing the door 28 % of the time, a putt through
  the door getting through at some moments and turned back at others.

### The walk

`Walk.cpp`: WASD/arrows or the left stick walk (seen from the camera), Q/E, the right stick or the right mouse button
turn the camera, Shift/X (LB) runs, a drag walks with touch. The camera follows behind at walking height; trees' trunks
and water stop the feet. Space/A (a tap): sit on a bench or a picnic blanket near by (the camera comes round to the
front), play the ball lying near, or drop one and play it (the game's own shot screens, then back on foot); Tab/X the
next hole; H/LT pets the companion (it heels beside the walking golfer: `Cosy::companion()` tells it a shot is set up
just ahead of the feet); F12 the photo mode (as in a round: the pose, the shutter, the focus on the golfer,
`Cosy::photo()`; the same in the minigolf garden); the golfers wear the season's dress (`Cosy::frame()`); the ball
lying out there wears the player's look; the animals are noticed for the album as ever. Nothing is counted: a ball
played on the walk shows no stroke count, no score banners or calls (`Game::m_cosyShot`).

### Fishing

"Angeln" on the walk: near water the action key says "ans Wasser setzen und angeln"; a chip with an arrow points to the
hole's next fishing place within 26 m (a bucket, a rod in its fork).

- **Places** (`Fishing.*`, no window): `fishPlaces()` finds at most three a hole: the ends of jetties (`jettyAt()` in
  `Decor.*` is where they are drawn), then banks near the line of play: a dry, flat seat a step from the edge, open water
  for the shortest and the longest cast at one level, room for the companion on either side. `fishSpotNear()` is the
  same for wherever the golfer stands. Both keep 1.3 m from what a feast has put on the ground, the companion's seat 0.35 m.
  `fishLane()` keeps reeds and lily pads out of the water in front (`Scenery.cpp`).
- **What bites:** the table `Fish[]` (`FishE`, saved by id): water (pond, brook, river, sea), landscape, seasons, times
  of day, length, weight; what is missing on the page bites 2.5 times as often; the old shoe is always there.
- **The game** (`fishUpdate()`, a state machine `FishStepE`): READY (a calm bar, any press casts), CAST, WAIT (twitches:
  a sign with three dots; pressing too early only startles), BITE (the float right under, a "!" with rings, a line in
  words, a long rumble; it stays 1.5 s and longer, longer still after a miss), REEL (hold and let go inside a wide
  zone; 5 s outside in one go and it slips off), LAND, SHOW, RELEASE. Every fish goes back, a find into the bucket;
  nothing is ever taken away. `fishHands()` is the computer's hand (demo, suite).
- **The picture** (`WalkFishing.*`): members of `Cosy` (state `WalkFishingS`, the phases GO, DOWN, PLAY, UP, BACK). The
  rod lies in its fork until the hands take it (`FishPoseS::m_take`) and goes back there while they hold a catch
  (`m_show`); the float hangs from the tip as a pendulum, flies, bobs, drifts with `Terrain::flowAt()`; rings and drops
  are drawn after the water (`Cosy::m_afterWater`). A left-hander's side is mirrored (`leadSide()`).
- **The figure** (`GolferFishing.cpp`, `Golfer::solve()`): the torso, the lead hand and the rod mixed from four poses,
  both hands by IK on the rod or round the catch, held low enough for the face to stay over it (`FishPoseS::m_tall`).
- **The companion** sits by on the trail side (`CompanionFrameS::m_sitBy`, `m_sitAt`, `m_sitLook`, `m_sitCue`;
  `fishPetSeat()`), on a jetty it walks along the planks (`m_deck`, `m_deckA`, `m_deckB`: `onDeck()` in
  `Critter_Caddie.cpp` lifts it onto them) and barks instead of spinning for joy.
- **Kept:** `disc:fish:<id>`, stats `fish_cm_<id>` (record), `fish_n_<id>` (how often), `fish_casts`: all in
  `settings.ini`, so the save backup has them.
- Sim suite `fishing` (about 16 s): every hole's places on foot from the tee, dry, with open water for every cast and a
  dry spot for the companion; each of the twelve caught in twenty of twenty new books at a place, season and time the
  game offers; a slow hand (1.3 s to answer, 0.35 s behind the zone); no two presses close together; misses cost
  nothing; records, page, rewards and the settings' round trip.
- Test runs (with `EVERGREEN_EVENT=walk`): `EVERGREEN_FISH=N` starts behind the hole's N-th place (with `--demo` the
  computer fishes; `--demo --soak` ends after two catches), `EVERGREEN_FISH_KIND=pike` lets only that bite and soon,
  `EVERGREEN_FISH_CAM=side|far|front|back|hands|float` looks from close by without the HUD.

### Target games

`TargetGames.cpp`: per landscape a thing in a par 4's fairway about 130 m out (hay bales on Almwiese, the beach chair on
Dünenkamm, a wine barrel on Rebenhang, a picnic blanket on Lindenhain, the jetty on the near bank of Silbersee's pond,
pumpkins on Goldbuche, bee skeps on Kirschgarten, the shepherd's hut on Heidekamp), twice life size, with a yellow
pennant and rings at 2.5, 5, 10, 15 m (10, 6, 3, 1 points); five balls, record `tgt:<course>`. The thing is a
plain cylinder for the ball (`targetBlocks()`, checked in `Game::updateFlight()`): a ball flying low into it or rolling
against it stops at its foot. Nearest to the pin is
the training's drill on the course's par 3s (`ntp:<course>`).

### Test runs

    set EVERGREEN_EVENT=minigolf
    bin\msvc\Evergreen.exe --demo --hole 9 --players 2 --size 1280x720 --mute --settings-dir work\settings ^
        --screenshot work\shots\mini9.png --shot-at 2 --shot-every 1.5 --quit-after 20
    bin\msvc\Evergreen.exe --demo --soak --players 2 --demo-speed 8 --mute --settings-dir work\settings --quit-after 1500
    set EVERGREEN_EVENT=walk      (--demo walks to the first bench, sits, walks down the fairway, plays a ball)
    set EVERGREEN_WALK_CAM=side   (the gait from the side, 2.4 m)
    set EVERGREEN_EVENT=target    (--course N: that course's thing)

`--hole N` starts minigolf at lane N and the walk on hole N. The soak run prints `SOAK OK` with every player's card.

## The ball on the ground

- **Landing** (`Ball.cpp`): the turf takes some speed, then friction (`TurfFriction`, Coulomb) works against the slip of
  the ball's lowest point and takes from the spin what it takes from the speed. The ball never runs back by itself; only
  a lofted club with backspin asked for draws back a little.
- **On the green** a ball out of the air skids first (`Skid`, `SkidSpeed`), putts roll from the start.
- **The power mark** (`powerToPin()` in `Shot.cpp`) is simulated on the hole: the run-out, slopes and wet grass are in it;
  putts are meant to get up to 0.4 m past the hole. The wind is always in it: the wind's clock is frozen when the shot
  is set up (`Game::m_shotWindTime`), so gusts while aiming do not move the mark; the assist "wind in the preview" only
  bends the drawn flight. The meter's scale stays in flat metres; a line above it says so when the pin plays longer or
  shorter than it is.
- **The putt aim point** (`puttAimPoint()` in `Shot.cpp`, assist `m_puttAim`, easy and medium): the putt rolled on the
  real green at the mark's power with the cup taken away, the aim turned until the ball passes through the hole; drawn
  as a teal ring and pennant (`Game::drawPuttAim()`), the aim offset read-out measures against it, the pin key aims at
  it. Worked out in `Game::clubChanged()` (a new ball, club, range or mark), never per frame.
- **The help at the cup** (`BallWorldS::m_cupHelp`): the player's dying balls tumble in (easy 1, medium 0.75, hard 0.35);
  computer golfers and the suites play without it.
- Sim suite `roll`: no club runs back, putts at the mark seldom die just short, approaches end at the pin, putts aimed
  at the aim point at the mark's power drop, shots at the mark in a steady 6 m/s wind end at the pin.

## Log, licences, automatic graphics (0.9)

* **`CrashLog.h`**: `CrashLog.cpp` keeps `evergreen.log` in the settings folder (Android: the app's folder on the shared storage, where a
  cable reaches it): version, system, GPU, profile and level, every hole loaded, raylib's warnings; unbuffered, at most 512 KB. A run
  that ended without its last line leaves its log as `crash.log`, and the next start says so (`logLastCrashed()`). Hidden test runs write
  one only with a settings folder of their own. `CrashTrap.cpp` (alone with `windows.h`) adds the calls of a crash: Windows' filter for
  unhandled exceptions with the unwind tables, elsewhere signal handlers on a stack of their own. Places are `module+0x...`, without
  folders. `tools/crash_lines.py` turns them into source lines. `EVERGREEN_CRASH=null|abort|throw|stack` (Android: `debug.ev.crash`)
  breaks a run off after a second.
* **No OpenGL 3.3**: `InitWindow()` returns early (a marked change in `rcore.c`), `main()` shows a message and ends with code 5.
* **`GraphicsAuto.h`**: `graphicsGuess()` picks the level at the very first start by the GPU's name; `GraphicsWatch` looks at stretches of
  3 s of real play (aim, swing, flight; window in front) and gives its verdict when the next hole is built: below 75 % of the wanted rate
  in most stretches one level down, below 45 % two. It never goes up. `graphics_auto` in `settings.ini`; a file from before 0.9 has only
  `graphics` and keeps it. `EVERGREEN_WATCH=20` lets a hidden test run take part as if it ran at 20 frames a second. `sceneScale()`: low draws the scene with 648 lines, medium
  with 900, high with the screen's; the composite scales it up, so low now goes through the target as well (no bloom, no blur).
  Built-in GPUs get the profile `integrated` (the Deck's savings). Suite `settings`.
* **`MenuAbout.cpp`**: the pages `about` and `licence`; the works and texts come from `assets/licenses/licenses.txt`, made by
  `tools/make_licenses.py` from the texts beside the sources.

ms per frame on the Deck (Lindenhain 18, demo; median / 95 %):

| Level | 1920x1080, 0.8 | 1920x1080, 0.9 | 1280x800, 0.8 | 1280x800, 0.9 |
|---|---|---|---|---|
| low | 9.3 / 13.7 | 4.4 / 6.6 | 5.8 / 8.7 | 3.7 / 5.6 |
| medium | 11.0 / 14.7 | 9.1 / 12.0 | 7.0 / 9.2 | 7.0 / 9.2 |
| high | 12.4 / 16.4 | 12.5 / 16.4 | 8.1 / 10.4 | 8.1 / 11.0 |
