# Screenshots of every menu page (hidden, unfocused windows; scratch settings).
# Usage: .\tools\shots_pages.ps1 [-Sizes 1280x800,1280x720] [-Langs de,en] [-Pages main,setup]
param(
    [string[]]$Sizes = @( "1280x800", "1280x720" ),
    [string[]]$Langs = @( "de", "en" ),
    [string[]]$Pages = @( "title", "main", "setup", "setup4", "tournament", "training", "characters", "album", "achievements", "records",
                          "options", "assists", "display", "sound", "controls", "pause", "tutorial", "card", "card9", "interim", "hud", "note", "toast",
                          "career", "tourney", "match", "standings", "prizes", "prizesmatch", "trainingdone",
                          "stickers", "rewards", "clubhouse", "cosy", "daily", "ghosts", "stats", "statscourse", "editor", "editorname", "lineup",
                          "access", "save", "restore",
                          "feasts", "terrace", "companions", "teamsetup", "teamhud", "teamchoice", "teaminterim", "teamcard" )
)
$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root "bin\msvc\Evergreen.exe"
$out = Join-Path $root "work\shots"
New-Item -ItemType Directory -Force $out | Out-Null
foreach ($size in $Sizes) {
    foreach ($lang in $Langs) {
        foreach ($page in $Pages) {
            $settings = Join-Path $root "work\settings"
            New-Item -ItemType Directory -Force $settings | Out-Null
            $file = Join-Path $out "$page`_$lang`_$size.png"
            & $exe --page $page --lang $lang --size $size --mute --no-intro --settings-dir $settings --screenshot $file --shot-at 1.2 --quit-after 1.4 | Out-Null
        }
    }
}
Write-Host "done: $out"
