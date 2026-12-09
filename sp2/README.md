# Sportsman's Paradise 2 — native port

A native build of **Sportsman's Paradise 2** (Sunstorm Interactive / WizardWorks, 1999) from the
*Sportsman's Paradise Value Classics Collection*, for **Windows 11** and **macOS on Apple Silicon**
(Linux works too).

The game's original C++ code is compiled as-is, with a small set of patches. Everything it ran on
in 1999 has been rebuilt:

* **The Sunstorm "Upland" engine** (shipped on the CD only as `.lib` files): resource catalog,
  sprites, fonts, UI widgets, sound, input, textures, SSM animated meshes, the GMX map format, and
  the 3D world (terrain, tree seeding and billboards, animals and static models, sky box, the weapon
  in hand, collision). Each piece was reverse-engineered from the debug libraries and follows the
  original logic, including its quirks, so tree layouts, collisions and timing match.
* **Direct3D 6**, replaced by a software renderer that implements the device features the game uses:
  perspective-correct, MIP-mapped, bilinear/trilinear texturing, depth buffer, alpha test, colour key,
  alpha blending and table fog. It runs on all CPU cores.
* **MFC and Win32**, replaced by a small compatibility layer; **DirectDraw, DirectInput and
  DirectSound** by SDL2.

Nothing from the CD is in this repository. The build reads the game's sources from **your own CD
image**, and the game reads its data from the same image at run time.

## What you need

* The *Sportsman's Paradise* CD as an image, e.g. `SportsmansParadise.iso` (a plain ISO is enough;
  the disc has no audio tracks).
* CMake 3.20 or later and Clang:
  * **Windows:** Visual Studio 2022 (or the Build Tools) with *C++ Clang tools for Windows*.
  * **macOS:** Xcode command line tools (`xcode-select --install`) and CMake (`brew install cmake`).
* Internet access during the first build (SDL2 is downloaded unless it is already installed).

## Building

As part of the collection (recommended): run `build-sp2.sh` or `build-sp2.bat` at the top of this repository; see the
main [README](../README.md#sportsmans-paradise-2). It builds `SportsmansParadise2` with `-DSP2_EMBED=ON` and puts it
next to the collection's program, whose title menu starts it.

As a separate app: `cmake -S sp2 -B build-sp2 -DSP2_DISC=/path/to/SportsmansParadise.iso && cmake --build build-sp2`
(on Windows add `-G "Visual Studio 17 2022" -A x64 -T ClangCL`). This makes `Sportsman's Paradise 2.app` on a Mac.
At configure time the `sp2prep` tool extracts `Source/` and `Source/AppHeaders/` from the image into
`build-sp2/sp2src`, applies `patches/`, and generates the string table. A folder holding the CD's files works in
place of the image.

## Playing

Keep `SportsmansParadise.iso` next to the program (on macOS, next to the `.app`), pass its path as the
first argument, or pick it when asked — the choice is remembered. Saves, hunters and settings go to:

* Windows: `%APPDATA%\Sunstorm\Sportsmans Paradise 2\`
* macOS: `~/Library/Application Support/Sunstorm/Sportsmans Paradise 2/`

The window opens at twice the original 640×480 and can be resized; **Alt+Enter** toggles full screen.
Controls are the original ones: click **LOOK** (or the weapon) to aim with the mouse, arrow keys to
walk, left button to fire.

## Layout

| Path | Contents |
|---|---|
| `engine/src/` | The rebuilt Upland engine and the software Direct3D device |
| `compat/` | MFC/Win32/DirectX stand-ins, the CD-image file system, program entry |
| `platform/` | SDL2 platform layer, and a headless one for automated tests |
| `patches/` | Changes to the original game sources (`game/`) and engine headers (`engine/`) |
| `tools/prep/` | `sp2prep`: extracts and patches the sources from the CD image |
| `tests/` | Unit test for the software renderer |
| `tools/dev/` | Developer scripts (regenerating patches) |

## Status and known gaps

* Tested on Linux with the headless platform, screenshots checked by eye: menus, hunter selection,
  quick hunts, choosing locations and weapons, scopes, walking, looking around, aiming and firing, hits
  on range targets, the map with the animals, leaving a hunt and starting another, and quitting.
  Shooting an animal has not been verified. The Windows/macOS builds **have not been run on a real
  Windows PC or Mac yet**; CI builds the parts that don't need the disc.
* The animated 3D Sunstorm logo shown at start-up is not ported yet (it is skipped).
* Only the Direct3D render path exists; the game's software-renderer option uses it too.
* Blood and track overlays are drawn with the same y/z mix-up as the original engine (the game does not
  place them, so nothing is visible either way).
