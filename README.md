[![Listed on Decomp Buddy](https://decompbuddy.com/badge.svg)](https://decompbuddy.com/games/baroque-sephirah-playstation)
<p align="center"><img src="docs/logo.png" alt="Sephirah" width="680"></p>

An AI-driven PC port of **Baroque: Yuganda Mousou** (Sting, PlayStation, 1999), built on the
[decompilation of the game](https://github.com/PerdueEgg/baroque-decomp). The aim is one version with the best of the
two original ones: the PlayStation's additional content, with the Saturn's look and balance as options.

**You need your own copy of the game.** No game files are in this repository or in the program: it reads
everything from an image of the disc `SLPM-86341` or `SLPM-86328` (the limited edition, the same game; a `.cue` with its `.bin` files), either as it is or with the English patch 1.0.2 applied.

## Screenshots

| PS1 Original | Enhanced | Saturn Lighting |
| :---: | :---: | :---: |
| ![PS1 Original](docs/screenshots/town-ps1.jpg) | ![Enhanced](docs/screenshots/town-enhanced.jpg) | ![Saturn Lighting](docs/screenshots/town-saturn.jpg) |
| ![PS1 Original](docs/screenshots/corridor-ps1.jpg) | ![Enhanced](docs/screenshots/corridor-enhanced.jpg) | ![Saturn Lighting](docs/screenshots/corridor-saturn.jpg) |
| ![PS1 Original](docs/screenshots/arches-ps1.jpg) | ![Enhanced](docs/screenshots/arches-enhanced.jpg) | ![Saturn Lighting](docs/screenshots/arches-saturn.jpg) |
| ![PS1 Original](docs/screenshots/pool-ps1.jpg) | ![Enhanced](docs/screenshots/pool-enhanced.jpg) | ![Saturn Lighting](docs/screenshots/pool-saturn.jpg) |

Click a picture to see it in full size. All three are taken in Sephirah from the same spot, with the gauges hidden: PS1 Original
is its recreation of the console's picture. Saturn Lighting works without a Saturn disc.

## Status

**Version 0.9.10, a test release.** The whole game runs: title, movies, town, every floor of the tower, the training dungeons, the endings, and saving, in Japanese or English. So far it has been
played by few people; every floor and ending has been started in automated runs, but nobody has yet reported a complete playthrough. Expect bugs, and keep a backup of your saves (`baroque.mcd` and the folder `saves`).

If something goes wrong, please open an [issue](https://github.com/PerdueEgg/sephirah/issues) and attach `sephirah.log` from the program's folder. It is written anew at every start and holds the version, the discs that were found, and what went wrong.

**Requirements:** 64-bit Windows 10 or 11, or 64-bit Linux (see [Linux and Steam Deck](#linux-and-steam-deck)), and a disc image of the game. The Enhanced renderer needs OpenGL 3.3. A controller is optional.

**Download:** the zip under [Releases](https://github.com/PerdueEgg/sephirah/releases). Unpack it anywhere you can save files, and put your disc images in or near that folder.

What is in it, beside the game as it was:

- high resolution, widescreen (16:10, 16:9, 21:9, 32:9), anti-aliasing, per-pixel depth, a longer draw distance, optional effects; the PS1's own picture stays selectable
- geometry fixes: beams, ladders, grates, lamps and pipes have all their sides, and other rooms no longer show through grates and gaps in the walls (one switch: F1, Graphics)
- interpolation to the display's refresh rate; the game keeps its own speed
- a HUD closer to the corner, and optional head bob
- mouse and keyboard or twin-stick controls with vertical look, or the PS1's; every action can be rebound
- English menus, items, dialogue and movie subtitles, fan-translated or official, and the PS2 version's English or Japanese voice acting, read from your own discs
- the Saturn version's lighting, restored as an option (no Saturn disc needed)
- from the Saturn disc, as options: its ruleset, movies, dialogue and training dungeon
- save slots, cut items and bug fixes

## Playing

Start `sephirah.exe`. The first start opens a setup:

1. *Discs*: the PS1 disc image (required) and the optional ones. Disc images near the program are found automatically.

   | Disc | Adds |
   |---|---|
   | English patch 1.0.2: the patch file itself (`.xdelta`), or a PS1 disc image with it applied | fan-translated dialogue, if the game disc is the Japanese one |
   | Japanese PS1 | movies without built-in text, if the game disc is the patched one |
   | Saturn version (Japan, T-33901G) | Saturn ruleset, dialogue, movies and movie audio |
   | English patch for the Saturn version, 1.0.0 or 1.0.1: the patch file itself (`.xdelta`), or a Saturn disc image with it applied | the fan translation's subtitles in the Saturn movies, and fan-translated Saturn dialogue |
   | PS2 version (USA) | official English dialogue and English voice acting |
   | PS2 version (Japan) | Japanese voice acting |

2. *Presets*: Recommended, Modern, PS1, Saturn or PS2, see [Presets](#presets)
3. *Graphics*: Original (240p, 16:10, 20 to 30 FPS) or Enhanced (high resolution, widescreen, high FPS)
4. *Controls*: Classic (PS1 buttons) or Modern (mouse or two sticks)
5. *Finish*

Every option can be changed on its own there, and later with F1. *Setup Guide* (F1, System) opens the setup again.

| On a floor | Mouse and keyboard | Controller |
|---|---|---|
| Walk | W A S D | left stick |
| Look around, up and down | mouse (or arrow keys, R / V) | right stick |
| Look straight ahead again | middle button, Home | right stick pressed in |
| Attack, talk | left button, Space | RT, A |
| Items | Tab | Y |
| Throw the item in the slot | right button, F | LT |
| Previous / next item | mouse wheel, Z / X | LB / RB |
| Map | M | Back |
| Pause | Escape, Enter | Start |

| In menus | Mouse and keyboard | Controller |
|---|---|---|
| Choose | mouse, W A S D, arrow keys | D-pad, left stick |
| Scroll | mouse wheel | right stick |
| Accept | left button, Space, Enter | A, RT |
| Cancel | right button, Backspace, Escape | B |
| Sort items | F | X |
| Previous / next page | Q / R | LB / RB |

In the game's menus, point at a choice and click it; the arrows of the lists and galleries can be clicked, and the brightness bar can be dragged. The mouse wheel moves long lists and turns the pages of the bag. The buttons for Items and Map also close what they opened.

*Swap Accept/Cancel* (F1, Controls) makes B accept and A cancel, as in the Japanese original, in the game's menus, the settings and the keybinds. The Classic controls begin with it on.
**Quick throw:** the slot in the lower right corner shows the item last selected in the inventory, as in the PS2 version. It can be switched and thrown without opening the inventory. Equipped items cannot be thrown this way. *Quick Throw* (F1, Controls) turns it off; it needs the Modern controls.

Every action can be changed (F1, Keybinds), for keyboard and mouse and for the controller. A key can do one thing on a floor and another in the menus. F1, Controls has the speeds, and brings back the PlayStation's controls if you prefer them; walking and the picture are then as they were on the console.

Walking has the game's own speeds. *Diagonal Speed Fix* (F1, Gameplay; on by default) stops the original's faster movement when you walk and strafe at the same time with keys or buttons. A strike goes straight ahead, as always, wherever you look.

The new picture needs a graphics card with OpenGL 3.3 (any of the last fifteen years); without one there is the PlayStation's own picture.

F11 or Alt+Enter changes between window and full screen.

**HDR:** the picture is SDR. If full screen looks too dark on an HDR display, or the desktop's colors are wrong afterwards, and you have an NVIDIA card: set *Vulkan/OpenGL present method* to *Prefer layered on DXGI Swapchain* in the NVIDIA Control Panel (Manage 3D settings).

**F1** (or both sticks pressed in) opens the settings and pauses the game. *Quit game* in the title menu, or *Quit Game* there (F1, System), closes the program.

**Pause** (Esc, Enter or the Start button) has a small menu: *Resume*, *Settings* (the same as F1), *Return to Title* and *Quit Game*. Progress that is not saved is lost with the last two.

**Updates:** at launch, Sephirah asks GitHub for the list of releases. If there is a newer version, the title screen offers to install it: the download is checked against GitHub's checksum, replaces the program's files and starts again. Saves and settings stay. Nothing else is sent. *Check for Updates* (on the setup's last page, or F1, System) turns it off. On Linux it needs libcurl, which most systems have.
They are kept in `sephirah.ini` beside the program. **Start** (Enter) ends any film; that can be turned off.

## Linux and Steam Deck

The download ending in `-linux.tar.gz` is a native Linux version with the same features as the Windows one. It needs a 64-bit PC, glibc 2.29 or newer (Ubuntu 20.04, Debian 11, Fedora 30, SteamOS 3 and anything later), and a graphics driver with OpenGL 3.3. X11 and Wayland both work.

It is new. We have only checked it on one Ubuntu 24.04 system, without a real graphics card, sound device or controller. A first player reports that it works well on a Steam Deck. [Reports](https://github.com/PerdueEgg/sephirah/issues) are very welcome, working or not. Please attach `sephirah.log` and name your distribution, desktop and graphics card.

**Any PC**

1. Unpack the archive somewhere you can save files, such as your home folder.
2. Put your disc images in that folder or in a folder next to it, so the setup finds them by itself.
3. Start `sephirah`: open a terminal in the folder and enter `./sephirah`. Many file managers also start it with a double click; GNOME's does not.

To choose a disc image by hand, a file dialog is needed. Most desktops have one; otherwise install `zenity`.

**Steam Deck, or any PC with Steam**

1. On a Steam Deck, switch to Desktop Mode. Unpack the archive in your home folder and put the disc images there too.
2. In Steam: *Games*, *Add a Non-Steam Game*, *Browse*, and choose `sephirah`. If it is not shown, set the file type to all files. Leave Proton off; no compatibility tool is needed.
3. Start it once in Desktop Mode to finish the setup. After that it can be started from Gaming Mode.

**Moving from Windows or Wine:** copy `baroque.mcd`, `saves` and `sephirah.ini` over. Saves work on both. Discs chosen under Windows have to be chosen again.

If the native version does not start, the Windows download also runs with Proton or 64-bit Wine.

## Saturn Features

Some features of the Saturn original are missing from the PS1 version. These are always restored:

- the swaying Hungones, the spinning fans on floor 16 and the Absolute God's feathers
- room ambience on floors 10 to 16 and the Tower enemy's rumble
- music that keeps playing between floors

*Lighting* (F1, Graphics): the Saturn's lighting, with deeper blacks and stronger colors, or the PS1's. No Saturn disc is needed.

*Grates* (F1, Graphics): the metal grates of floors 1 to 9. PS1 has a redrawn lattice, Saturn the original slats. No Saturn disc is needed.

*Bug Fixes* (F1, Gameplay; on by default) mends mistakes in the original game's code that show in play. Off is how the original game behaves.

- Temperance's fourth strike in a row confuses you, as it was meant to. It never did, on the Saturn either.
- When a Fool dies, its circling flames burst apart. Before, they vanished, and for a moment no other effect could appear.
- PS1 lighting no longer has a sudden step into darkness at 35 units. The console stopped drawing just behind it; with a longer view it showed as a dark band.
- At the end of Doctor Angelicus' vision the picture fades out as it faded in, where it used to go blank at once.

*Scene List Fix* (F1, Gameplay; on by default) prevents a scene from being permanently missed. Off is how the original game behaves.

*Cut Items* (off by default) adds eight items that were cut. Five are finished in the Saturn version, but no version ever lets you find one:

- *Spirit Wings*: HP, VT, ATK, DEF and critical rate +2, or +4 together with the sword and the coat of three elements
- *Chaos Torturer*: moves everyone else on the floor to other rooms
- *Stairs Bone*: takes you to the way down, even if you have not found it yet
- *Treasure Bone*: takes you to a room with an item
- *Probe Parasite*: attach it to a box to learn what is inside and whether it is trapped

Of three more, only the names and descriptions are left on the discs. These are reconstructions that follow the descriptions:

- *Emission Wings*: protect you from lust
- *Warp Box*: warps you to another room or to the floor below, with even odds
- *Align Torturer*: lines up the enemies in the room in a single row, in front of you if there is space

All eight are about as common as other items of their kind, and stay usable if you turn the option off. They do not count toward the item collection. Their names follow the Translation setting; the fan names are Wings of the Holy Ghost, Chaos Torturer, Stair Bone, Treasure Bone, Box Worm,
Emission Wings, Flight Box and Alignment Torturer, from nervetower.neocities.org.

The game's own *Settings* and *Brightness* (title screen, Options) and the F1 menu change the same settings: brightness, music and effects volume, stereo or mono, menu memory and vibration. They apply to all save slots and are kept in `sephirah.ini`. *Controller* there opens the keybinds. A controller vibrates like on the PS2: a jolt when you are hit, a longer rumble while you are knocked back, one on death, and a light tick when poison hurts you.

## Save Slots

Every *New Game* gets a slot of its own, so several playthroughs can go on side by side. *Load Awakening* and *Resume* list them with name, run, ruleset, endings, play time and date. Slots can be deleted there. A slot is created when its game is first saved.

- Each slot has its own awakening data and its own suspended game. As in the original, a suspended game is deleted when it is loaded.
- The system data is shared by all slots: scenes, movies, item list, ranking, and the Collector's storage with the items in it. A new game therefore starts with what earlier ones have put there. Only stored crystals belong to their own slot.
- A suspended game that is older than a newly saved awakening is deleted. *Old Suspends* (F1, Gameplay), Keep: it stays, as in the original; if you resume it and save after it, the slot goes back to that point. *Resume* warns about such games.
- The system data is written together with an awakening or a suspended game; never on its own. Returning to the title without saving takes back everything since then, just as closing the program does. (The original kept the system data in memory.)

Slot 1 is the save on the memory card (`baroque.mcd`), together with the system data. The others are files in the folder `saves`. For a backup, copy both.

## Rulesets

With a disc image of the Saturn version (Japan, T-33901G), every new game asks for a ruleset. The save keeps it, and it cannot be changed later.

- *PS1*: the original PS1 balance
- *Saturn*: the progression and balance of the Saturn version
  - 21 floors in the Saturn's order, with its story steps and music
  - the Saturn's enemies on each floor, with their stats
  - larger floors, and the Saturn's numbers of enemies and items
  - 166 HP at the start, and the Saturn's item chances
  - the Cursebringer on floor 4, no Collector in the town, and no Archangel who stops you at the beginning
  - the Saturn's training dungeon instead of the three PS1 lessons: random floors with the Coffin Man's voice as a guide. It is 3, then 6, then 9 floors deep, with an item at the end each time
  - the Coffin Man's and the Archangel's Saturn dialogue in the town, and the lines that only the Saturn has for the Sentry Angel, Longneck and other characters. Lines that only the PS1 version has are left out
  - items you give to a Sense Sphere lie next to one in the town in your next life (up to ten)
- *Custom*: a mix of both. A list lets you set each difference to PS1 or Saturn, and the last mix is remembered for the next new game

  | Setting | PS1 | Saturn |
  |---|---|---|
  | Tower | 31 floors with additional story | 21 floors in the Saturn's order, with its music |
  | Floor Size | smaller floors, fewer enemies and items | larger floors, more enemies and items |
  | Enemy Placement | the PS1's enemies on each floor | the Saturn's enemies on each floor |
  | Enemy Stats | less health, higher defense, more experience | more health, lower defense, less experience |
  | Starting HP | 99 | 166 |
  | Item Chances | the PS1's | the Saturn's |
  | Collector | in the town | not there; items given to Sense Spheres lie in the town |
  | Training | three lessons | the Saturn's training dungeon |
  | Dialogue | lines only the PS1 has; the Archangel stops you at the beginning | lines only the Saturn has; the Archangel does not stop you |

  Only *Tower* changes the way through the story; both ways lead to all endings. The additional story is on the PS1's extra floors, so it needs *Tower* on PS1. Lines about something that a mix leaves out, such as the Collector, are left out or replaced too

The Saturn values are read from your disc image. The Japanese disc is recommended, with the English patch beside it (*Saturn Fan Patch*); a patched disc image alone works too. The lines that only the Saturn has are the fan translation's if the patch is there, else this project's own. Sephirah finds the disc and the patch in the folders around it, or you can set them under F1, System. The patch file needs Track 1 and Track 2 of the disc in the same folder.

## Movies

The PS1 movies have the better picture, the Saturn's the better sound: six of them are about nine times louder there, and without the PS1's hiss. So the PS1 movies play with the Saturn's sound if you have its disc
(F1, Audio, Movie Audio). To see the Saturn's movies, with their different opening, choose them under F1, Graphics, Movies.

Movies are shown without the black bars that both consoles have above and below them. Two options under F1, Graphics improve the picture, for the movies of both versions:

- *Movie Filter* removes blocks and noise left by the compression, smooths the low-resolution colors and scales the picture up along its edges.
- *Movie Contrast*: most movies were made for the limited brightness range of TVs, so black is dark gray on a PC. *Corrected* restores full black and white.

The PS1 movies have the Japanese lines in the picture. *Movie Subtitles* (F1, Language) paints them over and writes English ones at the resolution of your window. They follow *Translation*: with *Official* they are the
remake's, read from its disc, and fit the voices; with *Fan Translation* they are the ones of [The Nerve Tower](https://nervetower.neocities.org/cutscenes), whose lines are built in, because the fan patch has its movie lines only as pictures. The last 18 lines of the last movie, which the
remake only speaks, were written down by ear for *Official*. The Saturn movies follow *Translation* and *Language* in the same way: Japanese, the fan translation's own subtitles (with the Saturn patch), or the official text. For that Sephirah needs the Japanese Saturn disc; a patched disc image alone always shows the fan subtitles.

This needs the movies of the Japanese PS1 disc, because the patched disc has large English letters in all of its PS1 movies. If you play with the patched disc, Sephirah takes only the movies from the Japanese one:
it finds it in the folders around it, or you can set it under F1, System, Japanese Disc. Without it the patched disc's movies are shown as they are. With the Japanese disc as the game's disc and *Official*, the patched one is not needed at all.

## Presets

A preset sets nearly every option at once, in the setup or with *Preset* (F1, System). It leaves the personal ones alone: volume, brightness, sensitivity, vibration, language, window and keybinds (these only change with the control scheme). Once an option differs from the preset it shows *Custom*, and choosing a preset then asks first, as the current settings would be lost.

| | Recommended | Modern | PS1 | Saturn | PS2 |
|---|---|---|---|---|---|
| Default Ruleset | PS1 | PS1 | PS1 | Saturn | PS1 |
| Lighting | Saturn | Saturn | PS1 | Saturn | PS1 |
| Grates, Movies | PS1 | PS1 | PS1 | Saturn | PS1 |
| Movie Audio | Saturn | Saturn | PS1 | Saturn | Saturn |
| Translation | Fan Translation | Official | Fan Translation | Fan Translation | Official |
| Voice Acting | Off | English | Off | Off | English |
| Collected Marker | Dot | Dot | Dot | Dot | Color |
| Depth Display | Floors | Floors | Floors | Floors | Cubits |
| Map Mode | Toggle | Toggle | Hold | Hold | Toggle |
| Item Icons | Off | On | Off | Off | On |
| Cut Items, Vertical Look, Quick Throw | Off | On | Off | Off | Off |
| HUD Position | Corner | Corner | Original | Original | Corner |
| Field of View | 53 | 70 | 53 | 53 | 53 |
| Anti-Aliasing / Anisotropic Filtering | 4x / 4x | 8x / 16x | 4x / 4x | 4x / 4x | 4x / 4x |
| Extend Draw Distance | Max | Max | To Fog | Max | To Fog |
| Ambient Occlusion | 0% | 60% | 0% | 0% | 0% |
| Vignette | 0% | 60% | 0% | 0% | 35% |
| Film Grain | 0% | 15% | 0% | 0% | 15% |
| Chromatic Aberration | 0% | 45% | 0% | 0% | 0% |

All of them use the Enhanced renderer, widescreen, interpolation and the modern controls. Saturn, PS2 and Modern need their discs for part of this; options without their disc are marked *No Disc*. If only the PS2 disc is there, *Fan Translation* becomes *Official*, and the other way round.

*Original* on the setup's Graphics page shows the PS1's picture in 16:10, its undistorted shape. *Aspect Ratio* (F1, Display) also has 4:3, squeezed as on a CRT TV.

*HUD Position* (F1, Display): Corner moves the HUD, item messages and names closer to the edge of the screen, and PAUSE below them. Original keeps the distance the PS1 left for CRT TVs. Requires the Enhanced renderer.

*Head Bob* (F1, Effects; 0% in every preset) moves the camera up and down while you walk, lowest at each footstep you hear.

*Default Ruleset* is the one that is highlighted when a new game asks for its ruleset.

## Collected Marker

The inventory marks items that are already on the Item List, above the description: with a dot in front of the name, as on PS1, or with a red name instead of a white one, as on PS2 (F1, Gameplay).

## Depth Display and Map Mode

Two features of the PS2 version (F1, Gameplay):

- *Depth Display*, Cubits: shows the depth in Cubits instead of floors. The room where you enter the tower is 0, and each floor below it is another 100 down: BF1 is -100. The Absolute God's place is no floor and shows -99999, as on PS2 ("Bottom Layer" on the screen before it), so the first two descents end at -400 and -1600.
- *Map Mode*, Toggle: the Map button turns the map on and off, and the game goes on under it. Hold is the PS1's way: the map is there while the button is held, and the game pauses.

## English

The translation of the menus, items and messages is this project's own, with the official English names of items and creatures. It is one text file,
[port/text/english.txt](port/text/english.txt), which explains itself in its first lines. Put a changed copy of it beside `sephirah.exe` to try something out.

**The conversations** are not part of this project. Sephirah reads them from a disc image of yours, and you can change between them at any time (F1, Language, Translation):

- *Fan translation*: the English patch 1.0.2, either its `.xdelta` file as it is downloaded or a PlayStation disc image with it applied. **This is the recommended way to play in English.** With the Japanese disc as the game's disc the patch file is all that is needed: Sephirah reads the texts and item icons out of it and leaves its movies, which have English letters built in, so the Japanese movies get Sephirah's own subtitles with the same translation. The translation is by [The Nerve Tower](https://nervetower.neocities.org/), whose site also has
  notes on the game's story and words; the patch is by Plissken. The names of things follow it too.
- *Official*: the American disc of the PlayStation 2 remake (`.iso`). It has about nine of ten of the lines, those of its cutscenes included; where the remake says something else, the fan translation fills the gap. Without the fan translation, this project's own lines do.

*Voice Acting* (F1, Audio; off by default) lets the characters speak, with the English voices of the remake from the American `.iso` or the Japanese ones from the Japanese `.iso`. Both discs go in the row *PS2 Disc*, one or both of them. The voices go with either translation: English fits the wording of *Official*, Japanese suits *Fan Translation* and Japanese text. A text stays until its voice is through and half a second longer;
the attack button skips both. The player is silent there too, and so are the lines that the remake does not have. The movies are voiced as well,
from either disc.

The disc with the English patch also works as the game's disc, so you do not need the Japanese one beside it. The menus, items and messages follow its wording then; with *Official* they have this project's own. Its small pictures for the kinds of items can be shown in front of their names (F1, Language, Item Icons). Sephirah looks for the other discs in its own folder, the folder above and the folders beside it, and beside the game's disc;
if it does not find them, set them under F1, System. Without either, the conversations stay in Japanese.

## More

- [docs/BUILDING.md](docs/BUILDING.md): how to build it
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): how it works

## Thanks

[Zeptar](https://github.com/verdite-project/zeptar), the PC port of Shadow Tower, is the model for this project, and its
software versions of the console's graphics and geometry processors are used here.

The movie subtitles of *Fan Translation* are the translation of [The Nerve Tower](https://nervetower.neocities.org/), with "Sephirah" as the spelling ([port/text/film_lines.h](port/text/film_lines.h)). They are not this project's own work and not under its license.

The movie subtitles use [Belleza](https://github.com/etunni/belleza) (SIL Open Font License, [third_party/fonts](third_party/fonts)), drawn by [stb_truetype](https://github.com/nothings/stb) (public domain). The letters of the game's English text and of the settings menu are drawn for this project ([port/text/letters.txt](port/text/letters.txt)); the names of places between two floors are drawn with [TeX Gyre Schola](https://www.gust.org.pl/projects/e-foundry/tex-gyre/schola) (GUST Font License). The logo's letters are [Cinzel](https://github.com/NDISCOVER/Cinzel) (SIL Open Font License); its pearl, also the program's icon, is drawn for this project.

## License

MIT, see [LICENSE](LICENSE), except for the movie lines of The Nerve Tower (see above). Baroque belongs to its owners; this project is not connected with them.
