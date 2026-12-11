#!/bin/sh
# Screenshot series of the presentation (hidden windows) into work/shots/<prefix>_*.png:
# flyover, the ball cameras, a putt, slow motion, a replay, the banners in DE and EN.
# Usage: tools/show_shots.sh PREFIX [extra args]
cd "$(dirname "$0")/.." || exit 1
P=${1:-show}; shift
E="bin/msvc/Evergreen.exe --size 1280x800 --mute --settings-dir work/settings $*"
mkdir -p work/shots
$E --demo --hole 2 --screenshot work/shots/${P}_fly.png --shot-at 0.3 --shot-every 0.8 --quit-after 6.4 >/dev/null 2>&1 &
for c in follow landing side green; do
  $E --demo --no-intro --hole 1 --cam $c --screenshot work/shots/${P}_cam_$c.png --shot-at 3.0 --shot-every 1.0 --quit-after 12.5 >/dev/null 2>&1 &
done
wait
$E --demo --no-intro --hole 1 --start green --screenshot work/shots/${P}_putt.png --shot-at 1.5 --shot-every 0.6 --quit-after 9 >/dev/null 2>&1 &
$E --demo --no-intro --hole 1 --start approach --show slowmo,replay --screenshot work/shots/${P}_slow.png --shot-at 2.0 --shot-every 0.7 --quit-after 16 >/dev/null 2>&1 &
$E --play --no-intro --hole 1 --show banners --lang de --screenshot work/shots/${P}_banner_de.png --shot-at 0.5 --shot-every 1.6 --quit-after 16.5 >/dev/null 2>&1 &
$E --play --no-intro --hole 1 --show banners --lang en --screenshot work/shots/${P}_banner_en.png --shot-at 0.5 --shot-every 1.6 --quit-after 16.5 >/dev/null 2>&1 &
wait
