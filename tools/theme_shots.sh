#!/bin/sh
# Screenshots of one hole of every course (tee, flight, approach, green) into work/shots/<prefix>_c<course>_h<hole>_*.png,
# hidden windows. Usage: tools/theme_shots.sh PREFIX [HOLE] [COURSES] [extra args]
# The landscape can be forced on any course with EVERGREEN_THEME=0..5 (0 parkland, 1 lakes, 2 links, 3 autumn,
# 4 alpine, 5 orchard), the light with EVERGREEN_MOOD=0..3.
cd "$(dirname "$0")/.." || exit 1
P=${1:-th}; H=${2:-1}; C=${3:-"0 1 2 3 4 5"}; shift $(( $# < 3 ? $# : 3 ))
E="bin/msvc/Evergreen.exe --size 1280x720 --mute --settings-dir work/settings $*"
mkdir -p work/shots
for c in $C; do
  O=work/shots/${P}_c${c}_h${H}
  $E --demo --no-intro --course $c --hole $H --screenshot ${O}_tee.png --shot-at 0.9 --quit-after 1.0 >/dev/null 2>&1 &
  $E --demo --no-intro --course $c --hole $H --screenshot ${O}_flight.png --shot-at 5.5 --quit-after 5.6 >/dev/null 2>&1 &
  $E --demo --no-intro --course $c --hole $H --start approach --screenshot ${O}_appr.png --shot-at 0.9 --quit-after 1.0 >/dev/null 2>&1 &
  $E --demo --no-intro --course $c --hole $H --start green --screenshot ${O}_green.png --shot-at 0.9 --quit-after 1.0 >/dev/null 2>&1 &
  wait
done
