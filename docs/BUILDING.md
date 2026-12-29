# Building

You need Python 3, a MinGW-w64 GCC that makes 32-bit Windows programs (`i686-w64-mingw32-gcc`), and SDL 3.

1. Get the source with the decompilation in it:

   ```
   git clone --recurse-submodules https://github.com/PerdueEgg/sephirah
   ```

2. Get `SDL3-devel-3.x.x-mingw` from [SDL's releases](https://github.com/libsdl-org/SDL/releases) and put its folder
   `i686-w64-mingw32` into `third_party/SDL3/` (or name it with `--sdl`). Version 3.2.30 is the one used so far.

3. Build:

   ```
   python tools/build.py
   ```

`build/` then has `sephirah.exe` and `SDL3.dll`. If the compiler has another name, set `SEPHIRAH_CC` to it. It works the same
on Linux; the result runs under Wine.

### The 64-bit program

This one can only be built on Linux (WSL on Windows): the game's side needs Linux's own GCC (`gcc -mx32`; Debian and Ubuntu: packages `gcc`, `libc6-dev` and `gcc-mingw-w64-x86-64`).
See "64 bits" in [ARCHITECTURE.md](ARCHITECTURE.md). SDL's folder is `x86_64-w64-mingw32`.

```
python3 tools/build.py --bits 64
```

The result is in `build64/`. `SEPHIRAH_GAME_CC` names another GCC for the game's side.

### The Linux program

```
python3 tools/build.py --linux
```

It needs GCC (`gcc`, `libc6-dev`) and SDL 3 for Linux in `third_party/SDL3/x86_64-linux/` (`include/SDL3`, `lib/libSDL3.so.0` and a link `lib/libSDL3.so` to it) or named with `--sdl`. The result is in `build-linux/`.

A program built this way asks for a C library as new as the one it was built with. To let it run on older systems too, name a folder with an older system's files in `SEPHIRAH_SYSROOT`; the releases use the
packages of Ubuntu 20.04, for SDL as well.

`build/missing.txt` lists functions of the game that something calls and that neither the decompilation nor the port has.
When the game calls one, the program writes its name to `sephirah.log`, returns 0 for it and goes on.

## Testing

| Option | |
|---|---|
| `--disc FILE` | the disc, without asking |
| `--fast` | does not wait between pictures |
| `--frames N` | ends after so many pictures |
| `--shots 60,120` | saves these pictures as `shot_00060.bmp`, … |
| `--keys FILE` | presses buttons: lines of "picture, buttons in hexadecimal, for how many pictures" |
| | more than the console's 16 buttons: 10000 F1, 20000 / 40000 ahead and back, 80000 / 100000 left and right, 200000 / 400000 look up and down, 800000 / 1000000 the mouse to the right and up |
| `--tour N` | with `--region`: goes from square to square of a floor, looks around, up and down there, N pictures each |
| `--watch ADDRESS` | writes to the log who changes the four bytes there |
| `--items 101,712` | these things are in the bag at the beginning (the numbers in the decompilation's `src/game/data_items.c`), for use with `--region` |
| `--region 104` | a new game begins on this floor (0 = town, 1nn = tower, 2nn = below, hexadecimal), without the films |
| `--fan FILE`, `--remake FILE`, `--remake-japan FILE` | the discs with English conversations; tests with `--frames` do not look for them |
| `--say 2758,1a9` | shows these texts one after the other, by their place in `ETC/ALLMSG.MSB` |
| `--sound FILE` | writes what is to be heard: 44,100 samples a second, two channels of 16 bits |

## Debug pages

The line `debug=1` under `[settings]` in `sephirah.ini` adds two pages to the F1 menu. Releases leave them out.

### Warp

F1, **Warp** takes you to any floor, the training dungeon and the restored features. Saving is disabled after a warp until you return to the title screen.

### Cheats

F1, **Cheats** is for testing and exploring:

- *Unlock Gallery*: every movie, scene and item in the title menu's lists. Your save data is not changed; turn it off and the lists are as before.
- *Give Items*: drops every item of a type around you, identified. *All* comes in batches of about 40, because a floor has no room for more; select it again for the next batch.
- *Invincibility*, *Refill HP and VT*, *Level Up* (10 levels)
- *Story Progress*: warps to the town as if you had seen the selected ending. *Absolute God* on the Warp page then leads to the next ending. Saving is disabled, as after a warp.

Items and levels are part of your game and are saved with it.

