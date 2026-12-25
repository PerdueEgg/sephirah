# Sephirah

A PC port of **Baroque: Yuganda Mousou** (Sting, PlayStation, 1999), built on the
[decompilation of the game](https://github.com/PerdueEgg/baroque-decomp). The aim is one version with the best of the
two original ones: the PlayStation's additional content, with the Saturn's look and balance as options.

**You need your own copy of the game.** Nothing from the disc is in this repository or in the program: it reads
everything from an image of the disc `SLPM-86341` (a `.cue` with its `.bin` files).

## Where it is

This is an early stage. The program starts, reads the disc, and runs the game's own code:

| | |
|---|---|
| Depth adjustment (明暗調整) with its menus, the test, and the corridor in 3D | works |
| Films, with their sound | work |
| Title screen, name, settings, ranking, lists of what has been seen | work |
| Memory card | works: `baroque.mcd` beside the program, in the form that emulators use too |
| Town, tower, creatures, items | playable; every floor of the tower starts and runs, little of it is checked closely yet |
| Music and sound effects | work |
| English | menus, items, messages; the conversations are still in Japanese |
| Settings menu (F1) | works |
| New picture | works: high resolution, straight edges, smooth colors; the Saturn's light as an option. The PlayStation's own picture stays selectable |
| Shape of the picture | 16:10 is the console's picture with nothing bent (a television pressed it into 4:3); 16:9, 21:9, 32:9 or any window show more of the world at the sides. Gauges stay in their corner, films and menus in the middle |
| View | field of view; the world drawn as far as anything can be seen, so nothing pops up; how far the dark is |
| Effects | anti-aliasing, anisotropic filtering, ambient occlusion, vignette, film grain, chromatic aberration, deeper shadows, brightness, television |
| Smooth motion | as many pictures a second as the screen shows; the game itself keeps its speed |
| Depth | dot by dot, so nothing far shows in front of something near; the console's order of drawing stays selectable |

## Playing

Start `sephirah.exe` and choose the disc's `.cue` file; it is remembered after that.

| Button | Keyboard | |
|---|---|---|
| Directions | Arrow keys | |
| ○ | X | OK |
| × | Z | cancel |
| □ / △ | A / S | |
| L1 / R1 | Q / W | |
| L2 / R2 | 1 / 2 | |
| Start / Select | Enter / Backspace | |

The new picture needs a graphics card with OpenGL 3.3 (any of the last fifteen years); without one there is the PlayStation's own picture.

Game controllers work too. F11 or Alt+Enter changes between window and full screen.

**F1** (or both sticks pressed in) opens the settings, and the game waits meanwhile: language, films, picture, light, window, sound, keys and buttons.
They are kept in `sephirah.ini` beside the program. **Start** (Enter) ends any film; that can be turned off.

## English

The translation of the menus, items and messages is this project's own, with the official English names of items and creatures. It is one text file,
[port/text/english.txt](port/text/english.txt), which explains itself in its first lines. Put a changed copy of it beside `sephirah.exe` to try something out.

## More

- [docs/BUILDING.md](docs/BUILDING.md): how to build it
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): how it works

## Thanks

[Zeptar](https://github.com/verdite-project/zeptar), the PC port of Shadow Tower, is the model for this project, and its
software versions of the console's graphics and geometry processors are used here.

The narrow letters of the English texts are made from [Liberation Sans](https://github.com/liberationfonts) (SIL Open Font License, [third_party/liberation-LICENSE](third_party/liberation-LICENSE)).

## License

MIT, see [LICENSE](LICENSE). Baroque belongs to its owners; this project is not connected with them.
