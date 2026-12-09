#!/bin/sh
# Builds Sportsman's Paradise 2 from your own CD image and adds it to the collection app, where the
# title menu finds it. The game is compiled from the source code on the CD, which may not be shared,
# so it is never part of the downloads.
#
#   ./build-sp2.sh /path/to/SportsmansParadise.iso ["/Applications/Sportsman's Paradise.app"]
#
# Needs CMake (brew install cmake) and the Xcode command line tools (xcode-select --install) on a
# Mac, or CMake and Clang on Linux. The first build downloads SDL2.
set -e
ISO="$1"
APP="$2"
if [ -z "$ISO" ] || [ ! -e "$ISO" ]; then
    echo "usage: $0 /path/to/SportsmansParadise.iso [path to Sportsman's Paradise.app or build folder]"
    exit 1
fi
HERE="$(cd "$(dirname "$0")" && pwd)"
case "$ISO" in /*) ;; *) ISO="$(pwd)/$ISO" ;; esac
cmake -S "$HERE/sp2" -B "$HERE/build-sp2" -DCMAKE_BUILD_TYPE=Release -DSP2_EMBED=ON -DSP2_DISC="$ISO"
cmake --build "$HERE/build-sp2" --parallel
EXE="$HERE/build-sp2/SportsmansParadise2"

if [ -z "$APP" ]; then
    for c in "/Applications/Sportsman's Paradise.app" "$HERE/build/SportsmansParadise.app" "$HERE/build"; do
        if [ -e "$c" ]; then APP="$c"; break; fi
    done
fi
if [ -z "$APP" ]; then
    echo "Built $EXE. Put it next to the SportsmansParadise program."
    exit 0
fi
case "$APP" in
    *.app|*.app/)
        cp "$EXE" "$APP/Contents/MacOS/SportsmansParadise2"
        codesign --force --deep -s - "$APP" 2>/dev/null || true
        ;;
    *)
        cp "$EXE" "$APP/SportsmansParadise2"
        ;;
esac
echo "Sportsman's Paradise 2 added to $APP"
