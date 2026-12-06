BioTofu
=======

A native PC port of Resident Evil 2, built from a decompilation of the GameCube version. It runs on Windows.

This is an unofficial fan project, not affiliated with Capcom. It is **not** Capcom's PC version of 1998 (Windows; 1999 in
Japan and Europe), the 2006 Sourcenext release, or the 2019 remake.

This repository does **not** contain the game's data. Your own copy of the disc is required.

Game version
------------

Only the US release, Rev 0 (game ID `GHAE08`), as an uncompressed image (ISO/GCM).

| File | SHA-1 |
|---|---|
| Disc image used for development | `7b60cea77ef270f9df61c81837bd3951109d6e98` |
| `main.dol` | `6f637ac92eb90ee605abf36f2ddd574f3e2029d1` |
| `leon.rel` | `82eb11912c92e748907f763482821fcc8dd23ee6` |
| `claire.rel` | `52b9c3e59c720dd455af8962e520f25f092daf51` |

The last three are the game's code. At start the port checks their SHA-1, which takes a fraction of a second, and refuses
a disc where they differ (another region or revision, a modified or bad copy). The whole image is not hashed, so a good
copy that differs only in padding still works. Everything is read from the image while the game runs: nothing has to
be extracted.

Building
--------

32-bit GCC (WinLibs i686) goes in `tools/toolchain/mingw32` and the SDL3 MinGW package in `tools/sdl3`. CMake and Ninja are
needed as well. With `tools/toolchain/mingw32/bin` first in `PATH`:

```sh
cmake -G Ninja -S pc -B build/pc
cmake --build build/pc
```

Running
-------

```sh
cd build/pc
./biotofu.exe
```

It finds the disc image by itself: the one chosen last time, else a disc image next to the exe (any file name
ending in `.iso` or `.gcm`). Without either, it asks for the file.

`biotofu.exe --help` lists all options.

Controls
--------

| GameCube | Keyboard | Gamepad (Xbox names) | In the game (button type A) |
|---|---|---|---|
| D-pad | Arrow keys | D-pad | Walk, turn, aim up and down |
| Stick | W A S D | Left stick | Same as the D-pad |
| C-stick | none | Right stick | |
| A | X | A | Action, shoot while aiming, confirm |
| B | Z | X | Run (with forward), cancel |
| X | C | B | |
| Y | V | Y | Status screen |
| L | Q | Left trigger | |
| R | E | Right trigger | Aim |
| Z | Tab | Right shoulder | Map |
| Start | Enter | Start | Options, skip scenes and movies |
| | Alt, or Alt and a menu's underlined letter | | Menu bar |
| | F11 | | Fullscreen |
| | Esc | | Leave fullscreen |

These are the defaults; Settings > Controls changes them.

Saves
-----

Saves are `.gci` files in the folders `card_a` and `card_b` (the two memory card slots). Their contents are in GameCube byte order and the files in the layout of a memory card, so they should be exchangeable with Dolphin.

Replacement textures
--------------------

Texture packs made for this game (`GHA`) that work in Dolphin also work here; Settings > Texture pack chooses one.
Packs for the PC version don't work.
