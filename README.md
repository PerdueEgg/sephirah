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
| Music and the other sounds | not yet |
| New renderer, high resolution, the Saturn's light | not yet: the picture is drawn as the console draws it |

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

Game controllers work too. F11 or Alt+Enter changes between window and full screen.

## More

- [docs/BUILDING.md](docs/BUILDING.md): how to build it
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): how it works

## Thanks

[Zeptar](https://github.com/verdite-project/zeptar), the PC port of Shadow Tower, is the model for this project, and its
software versions of the console's graphics and geometry processors are used here.

## License

MIT, see [LICENSE](LICENSE). Baroque belongs to its owners; this project is not connected with them.
