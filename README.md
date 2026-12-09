# Sportsman's Paradise: native port

The **Sportsman's Paradise Value Classics Collection** CD for **macOS (Apple Silicon)** and **Windows 10/11**
(Linux works too):

* **The title menu** of the collection disc.
* **Sportsman's Paradise** (WizardWorks): six hunting and fishing games and their game menu.

  | Game | By |
  |---|---|
  | Duck Hunt II | Alligator Software |
  | Pheasant Hunt | Alligator Software |
  | Pigeon Hunt | Alligator Software |
  | WinFish 3 – Fly Fishing | Alligator Software |
  | Trap Shooting PRO | Diversions Software |
  | Prairie Dog Hunt PRO | Diversions Software |

* **Sportsman's Paradise 2** (Sunstorm Interactive, 1999): a 3D hunting game. It is built on your own computer
  from your CD: see [Sportsman's Paradise 2](#sportsmans-paradise-2).

The port contains **no game content**. It plays the games from **your own CD**, read from a disc image (an `.iso`
file, or a `.cue`/`.bin` pair). The original *Sportsman's Paradise* CD (the six games only) works too.

## Play it

1. Download the latest build from the [Releases page](https://github.com/vanseters/SportsmansParadise/releases/latest)
   (or build it, below).
2. Start **Sportsman's Paradise**. The first time it asks for your disc image: click **Choose CD image…** (or drag the
   file onto the window). Images named like `SportsmansParadise.iso` in your Downloads, Desktop or Documents folder,
   or next to the app, are found automatically. The six games and the title menu (about 25 MB) are copied from it.
3. The title menu opens. Click **Sportsman's Paradise** for the six games, or **Sportsman's Paradise II**.

On the CD the title menu started each title's installer ("select either title to begin program installation"); here
it starts the game itself. When you leave a game you are back at the title menu. **Esc** closes it. **Alt+Enter**
switches between a window and full screen (**F11** too, except in Sportsman's Paradise 2, which uses F11 itself). Each game's **Help** button
opens its original help file.

### Where your data lives

* Mac: `~/Library/Application Support/WizardWorks/Sportsmans Paradise/` (Sportsman's Paradise 2:
  `~/Library/Application Support/Sunstorm/Sportsmans Paradise 2/`)
* Windows: `%APPDATA%\WizardWorks\Sportsmans Paradise\` (and `%APPDATA%\Sunstorm\Sportsmans Paradise 2\`)

These hold the copied games, high scores, hunters and settings, and a log (`sp1.log`). Sportsman's Paradise 2 reads
its files straight from the disc image, so keep the image where it was when you first chose it (if it moves, the game
asks for it again). To start over, quit and delete the folders.

## Sportsman's Paradise 2

Sportsman's Paradise 2 is compiled from the game's own C++ source code, which Sunstorm put on the CD. That code may not
be redistributed, so it isn't in this repository or in the downloads: you build the game once on your own computer,
from your own disc image, with one command. Until then the title menu explains this when you click it.

**Mac:** install the Xcode command line tools (`xcode-select --install`) and CMake (`brew install cmake`). Then, in this
folder (download it with the green **Code** button):

```sh
./build-sp2.sh ~/Downloads/SportsmansParadise.iso
```

It builds the game and adds it to `/Applications/Sportsman's Paradise.app` (pass the app's path as a second argument
if it is somewhere else).

**Windows:** install Visual Studio (2022 or later) or its Build Tools, with *Desktop development with C++* and *C++ Clang tools
for Windows*, and CMake. Then, in this folder:

```bat
build-sp2.bat C:\Games\SportsmansParadise.iso C:\Games\SportsmansParadise
```

where the second argument is the folder that holds `SportsmansParadise.exe` (the downloaded
`SportsmansParadise-Windows.exe` can be renamed; the game is added as `SportsmansParadise2.exe` next to it).

Sportsman's Paradise 2 can also be built on its own as a separate app: see [sp2/README.md](sp2/README.md).

## Build the collection

You need CMake 3.20+ and a C++17 compiler (Xcode command line tools on a Mac, Visual Studio 2022 or later on Windows). SDL2 and
FreeType are downloaded and built automatically.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The result is `build/SportsmansParadise.app` (Mac), `build/Release/SportsmansParadise.exe` (Windows) or
`build/SportsmansParadise` (Linux). Run `./build-sp2.sh` (or `build-sp2.bat`) afterwards to add Sportsman's Paradise 2.
`.github/workflows/build.yml` builds and publishes the downloads, and checks the parts of Sportsman's Paradise 2 that
can be built without the disc.

## How it works

**The title menu.** On the CD it is a Macromedia Director 8 projector, `Paradise.exe`: a picture and two titles that
light up under the mouse. The port reads the pictures (JPEGs) out of the projector's compressed ("Afterburner") movie
and shows the same screen natively (`src/titlemenu.cpp`). Each title runs as its own process, as on the CD.

**Sportsman's Paradise.** The menu `OUTDOORS.EXE` and the six games are 16-bit Windows 3.1 programs written in Visual
Basic 3, which rely on Microsoft's Visual Basic runtime `VBRUN300.DLL` (on the CD); WinFish 3 also uses the
`THREED.VBX` 3-D controls, and the Alligator games a small helper, `CPUID16.DLL`. The port runs these original files
unchanged in a purpose-built Windows 3.1 environment (`src/`):

* an x86 interpreter (386 instructions, x87 floating point) for the 16-bit code;
* a loader for Windows programs, DLLs and VBX custom controls (imports, exports, relocations, resources, library
  initialization);
* native versions of the parts of Windows 3.1 they use: KERNEL (memory, local heaps, selectors, files, profiles),
  USER (windows, messages, controls, menus, timers, hooks, dialogs), GDI (an 8-bit palettized screen with device
  contexts, bitmaps, DIBs, regions, fonts and raster operations), MMSYSTEM (`sndPlaySound`) and a WinHelp viewer;
* cooperative multitasking, as in Windows 3.1: the game menu starts a game with `WinExec` and waits for it with
  `GetModuleUsage`, so both run at once. Each Windows task runs on its own host thread, and the threads pass a baton so
  that exactly one runs at any time;
* SDL2 for the window, input and sound.

This environment grew out of the one written for The Yukon Trail port. `src/apitable.cpp` lists the ordinals and
argument sizes of the Windows 3.1 API (from published interface definitions), so that a function the port doesn't
implement returns 0 instead of stopping the program; each such call is logged as `STUB` in `sp1.log`.

**Sportsman's Paradise 2** (`sp2/`). The game's source is compiled with a small set of patches. Everything it ran on
was rebuilt: Sunstorm's "Upland" engine (on the CD only as libraries) reimplemented from those libraries; Direct3D 6
replaced by a multithreaded software renderer; MFC and Win32 by a compatibility layer; DirectDraw, DirectInput and
DirectSound by SDL2. Details in [sp2/README.md](sp2/README.md).

## Status

* Tested on Linux without a window (scripted input, screenshots checked by eye):
  * the title menu, and starting both titles from it;
  * the game menu, starting every game from it and returning; rounds of Duck Hunt II, Pheasant Hunt, Pigeon Hunt and
    Trap Shooting PRO; the Prairie Dog Hunt PRO settings; the WinFish 3 fly box and casting; help files; sounds;
    a run of random clicks in every game without errors;
  * Sportsman's Paradise 2: menus, hunters, quick hunts, choosing locations (Western Predators, the target range,
    skeet, Prairie Dog Farm) and weapons, scopes, walking, looking, firing, target hits, the map with animals,
    leaving a hunt and starting another, and quitting.
* **Not yet tried on a real Mac or Windows PC.** The window, sound and input code is the same as in The Yukon Trail
  and Duck Hunter ports.
* Not verified: shooting an animal in Sportsman's Paradise 2 (animals appear, move and show on the map; hits on
  range targets are counted).
* Sportsman's Paradise 2's animated Sunstorm logo at start-up is skipped.
* While a picture with its own colours is shown on top (such as the WinFish 3 fly box), the window behind it shows
  shifted colours, as on a real 256-colour Windows 3.1 screen.

## Developer options

`SportsmansParadise --sp1` skips the title menu; `--run D:\DH2\DH2.EXE` starts one game directly.
`--headless --frames DIR --script FILE --max-ms N` runs without a window, saving screenshots and replaying scripted
input (`<ms> click x y`, `rclick`, `move`, `key vk`, `shot name`, `tree`, `bitmaps`). `--trace` and
`--trace-api A,B` log Windows calls. `--menu-shot FILE N` renders the title menu (with title N lit) to a PPM file.

## Legal

The port is licensed under the GPL-3.0 (see `LICENSE`). The UI fonts are renamed subsets of the Liberation fonts under
the SIL Open Font License (`fonts/`). `third_party/stb_image.h` is public domain. Sportsman's Paradise, Sportsman's
Paradise 2 and the games are © their publishers and developers; you need your own CD.
