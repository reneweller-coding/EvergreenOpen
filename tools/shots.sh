#!/bin/sh
# Screenshots of all three holes (tee, flight, approach, green) into work/shots/<prefix>_*.png, hidden windows.
# Usage: tools/shots.sh PREFIX [extra args]
cd "$(dirname "$0")/.." || exit 1
P=${1:-cur}; shift
E="bin/msvc/Evergreen.exe --size 1280x720 --mute --settings-dir work/settings $*"
for h in 1 2 3; do
  $E --demo --no-intro --hole $h --screenshot work/shots/${P}_h${h}_tee.png --shot-at 0.9 --quit-after 1.0 >/dev/null 2>&1 &
  $E --demo --no-intro --hole $h --screenshot work/shots/${P}_h${h}_flight.png --shot-at 5.5 --quit-after 5.6 >/dev/null 2>&1 &
  $E --demo --hole $h --start approach --no-intro --screenshot work/shots/${P}_h${h}_appr.png --shot-at 0.9 --quit-after 1.0 >/dev/null 2>&1 &
  $E --demo --hole $h --start green --no-intro --screenshot work/shots/${P}_h${h}_green.png --shot-at 0.9 --quit-after 1.0 >/dev/null 2>&1 &
  wait
done
