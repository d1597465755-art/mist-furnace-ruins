#!/bin/bash
set -euo pipefail
umask 077
res="$(cd "$(dirname "$0")" && pwd -P)"
home="$HOME/Library/Application Support/EmberPath-E5-8BED77B7"
mkdir -p "$home"
cd "$home"
export WINEPREFIX="$home/Prefix"
export PATH="$home/Wine Stable.app/Contents/Resources/wine/bin:/usr/bin:/bin:/usr/sbin:/sbin"
export WINEDEBUG=-all
export WINEDLLOVERRIDES='mscoree,mshtml,winemenubuilder.exe=d;opengl32=n'
export GALLIUM_DRIVER=llvmpipe
export LP_NUM_THREADS=3
export LC_ALL=en_US.UTF-8
exec >> "$home/start.log" 2>&1
date
/usr/bin/arch -x86_64 /usr/bin/true || exit 23
winebin="$home/Wine Stable.app/Contents/Resources/wine/bin/wine"
if [[ ! -x "$winebin" || ! -f "$home/.runtime-11.0" ]]; then
    /usr/bin/tar -xJf "$res/wine.tar.xz" -C "$home"
    "$winebin" --version
    touch "$home/.runtime-11.0"
fi
if [[ ! -e "$home/.installed-e5-8bed77b7" || ! -f "$home/Game/EmberPathCocos.exe" ]] ||
   ! (cd "$home/Game" && /usr/bin/shasum -a 256 -c "$res/checks.sha256" > /dev/null); then
    /usr/bin/tar -xzf "$res/play.tar.gz" -C "$home"
    (cd "$home/Game" && /usr/bin/shasum -a 256 -c "$res/checks.sha256" > /dev/null)
    touch "$home/.installed-e5-8bed77b7"
fi
cd "$home/Game"
if [[ ! -f "$WINEPREFIX/.fonts-e5" || ! -e "$WINEPREFIX/user.reg" ]]; then
    for family in 'Microsoft YaHei' 'Microsoft YaHei UI' 'Arial' 'SimSun' 'SimHei' 'Tahoma' 'MS Shell Dlg'; do
        "$winebin" reg add 'HKCU\Software\Wine\Fonts\Replacements' /v "$family" /d 'Heiti SC' /f
    done
    wineserver -w
    touch "$WINEPREFIX/.fonts-e5"
fi
case "${1:-}" in
  --prepare) exit 0;;
  "") exec "$winebin" ./EmberPathCocos.exe;;
  *) exit 64;;
esac
