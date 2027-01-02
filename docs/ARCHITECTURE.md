# How it works

## The console's memory at the console's addresses

The first thing the program does is to take 2 MB at `0x80000000`, where the console has its memory
(followed by three more views of the same 2 MB, as on the console), and 1 KB at `0x1f800000`, the fast memory. The game's program files and data are loaded from the disc to where the console loads
them. So every pointer in the game's data is right as it is, and tables, models and scripts can be used straight from the disc.

Those pointers have 4 bytes, so the simplest program for them is a 32-bit one. There is a 64-bit one from the same source as well.

## 64 bits

The 64-bit program has two sides:

- **The game's side** (`decomp/`, `port/sdk/`) is compiled for x32: instructions of 64 bits, pointers of 4 bytes. The game's structures are laid out as in the disc's files, and its code is
  still compiled as it is. Only Linux's GCC makes such code, so `tools/build.py` (`as_mingw`, `assemble`) brings its assembly into the form that MinGW's assembler takes.
- **The host's side** (everything else in `port/`) is an ordinary 64-bit Windows program.

What follows from that:

- The two sides hand over arguments differently. A function that one has and the other calls is marked `EITHER_SIDE`, which means the game's way on both. The build stops when a mark is missing
  (`sides_checked`): without it the program runs and is wrong in small things.
- A pointer in a structure that both use is a `NARROW_POINTER`: 4 bytes on both sides, read with `WIDEN` and written with `NARROW` by the host.
- Whatever the game's side gets to see must lie below 4 GB: the program itself, the stack and what `malloc` gives (`port/host/low.c`).
- The game's side cannot call the PC's C library, whose pointers have 8 bytes. The few functions it needs are in `port/wide/plain.c`; the mathematics is the host's (`port/host/plain.c`).

**Linux.** The Linux program is made the same way, and there both sides hand over arguments alike. `as_linux` in `tools/build.py` brings the assembly into the form of Linux's assembler. The host's side stays as it is written
for Windows: `port/linux/windows.h` and `windows.c` give it the few functions of Windows that it uses (memory at fixed places, `sephirah.ini`, files, dialogs, what happens at a division by 0), made of Linux's own and SDL's.
Paths on the PC are put together with `SLASH`; the backslashes that are left belong to the names on the discs. Since Linux 6.9 the C library's heap begins at random up to 1 GB behind the program. If something uses it before `main` (Steam's overlay does), it may lie in a place that we need; then the program begins once more without that chance (`start_again`).

All of them play the same game from the same buttons and make the same sound, to the last bit, and draw the same pictures (a few dots may be one step brighter or darker). That is how changes to either are checked.

## The game's code

`decomp/` is the decompilation, compiled **as it is**. No file in it is changed for the port, so that a function that is
finished or corrected there arrives here with the next update of the submodule.

`tools/build.py` compiles each unit to assembly and gives the names their meaning:

- a function of ours is linked as `n_NAME` (`n_game_NAME` in GAME.BIN, `n_bright_NAME` in BRIGHT.BIN, `n_movie_NAME` in MOVIE.BIN);
- everyone who uses `NAME` gets `c_NAME`, its address on the console, from the lists in `decomp/config`.

When a program file has been loaded, `port/host/patch.c` writes a jump to our function over the start of each original one.
A call goes through the console's address and lands in our code. The game's tables of functions work without a special
case, and a pointer from a table is equal to the same function's name in the code. Functions that nobody has written yet get a
stub that says so in the log, once, and returns 0.

## The floor files

65 files hold what is special about each floor. They are loaded to the same place, and share most of their code: the same creature is in up to 33 of them,
each time at other addresses. The decompilation has it once. `port/floor_places.tsv` lists for every file where its functions are and where the
things are that they use; the build makes a copy of each function for each file from it, with that file's addresses (5,302 copies of about 1,500 functions).
`tools/places.py` makes the list from the disc's files, by comparing what the copies' instructions refer to.

## Sony's part

| | |
|---|---|
| `port/sdk` | what the game calls of Sony's libraries, written anew: graphics, geometry, disc, controllers, films, the memory card, sound |
| `port/gte` | the geometry processor, from Zeptar |
| `port/mdec` | the picture processor and the films' sound, from Zeptar |
| `port/spu` | the sound chip, from Zeptar |
| `port/gpu` | the graphics processor in software, from Zeptar |
| `port/host` | the PC's side: memory, disc image, window, keyboard and controllers, speakers, the memory card's file |

`port/override/sdk/gte.h` stands in for the decompilation's header of the same name, whose instructions only the original
compiler knows.

## Sound

The game has four voices of the sound chip for samples of its own, leaves 17 to Sony's sound library, which plays short pieces of notes on them, and has
its music on the disc between other data. `port/sdk/sound.c` is the library: 240 times a second it goes on in the pieces and sets the chip's registers.
It was compared with the library on the disc, running in an emulator: all 184 pieces of the game, alone and several at once, set every register to the same
values at the same moments. `port/sdk/cd.c` reads the music as the disc turns, and `port/host/audio.c` lets the chip run along with the pictures and gives
its sound to the PC.

## The two pictures

Every drawing command of the game goes to two places: to the console's graphics chip in software (`port/gpu`), which always runs, and to `port/render/render.c`, which
draws it with OpenGL into a copy of the video memory that is up to nine times as large each way. The first one is what "PlayStation's own" shows, and what the game
reads back or takes as a picture for something else. Textures and tables of colors are read by the shader from the console's video memory, in its own formats.

The commands have whole dots and bytes only. What was rounded away is kept beside them (`port/render/exact.c`): when the geometry processor puts a point, or a
lit color, into a primitive, the exact point with its distance, and the color before the light, are stored under the address of that word, and the renderer
finds them there. So surfaces do not shake or bend, and light can be worked out anew: `saturn_light` uses the formula of the Saturn version (`docs/saturn.md` in the
decompilation). `port/sdk/render.c` stands in for the game's functions that cut faces up, so that nothing is rounded there either.

**One-sided faces** (`port/sdk/around.c`). The console draws every face from the front only. Drawn to where the light ends, that shows in two ways. Beams, ladders, rails and grates are boxes of pictures with holes, and one looked through the holes and out at the
back: when a floor is loaded, its faces whose picture has holes get a flag (`EXACT_BOTH`), and `exact_nclip` keeps their backs, except within 1.6 units of the camera, which can stand inside a pillar. And from a corridor of grates one saw all rooms around it from
behind: black walls stand around every room and corridor, on each side of a square that has no way through. That is worked out from the finished map: two squares of one room are open to each other; else a way through is where neither piece has a wall across the
middle; a piece that reaches out of its square has none on that side. They look inward and lie behind everything else in their plane. Solid faces get their backs too (`EXACT_SOLID`, up to 12 squares away): lamps, pipes, brackets, stairs and the plates of beams have none where they meet a wall. Not the walls, floors and ceilings of a whole square, which nobody gets behind, and not models with a half transparent face: BF15 has a wall that is open from one side on purpose, and the domes in town would show what is in them. The caps of the lamps in town are cups without an inner side; `around_more` draws two faces of our own after them. With PS1 depth sorting all this is off.
Tests: `--warp "900 87 999"` puts the player on a free square (thousands: which one, millions: direction in eighths), and the log says if anybody goes through a black wall.

**The shape of the picture.** The game's 384 x 240 dots are square, in the 3D view and in the drawings, so 16:10 shows it undistorted. For a wider picture
`render_scene_begin` presses the 3D view together across, so more of the world falls on the same 384 dots and the game's own tests at the edges stay right;
the renderer's picture has more dots across and pulls it apart again. Creatures and smoke, which always face the camera, are pressed too (`render_job_run`).
What is flat is pressed around the left edge (gauges), the middle (text, menus, map) or repeated (the sky); `render_group` tells them apart by the layer they are in.
Films, the title and its menus are shown with square dots in the middle. The disc's code still has the Saturn's switch between a 4:3 and a 16:9 television (`game_program`, 0x8010ba1e), but no code that sets it was found, and forcing it on does not change the picture.

More of the world needs more room: the faces of the world go into memory behind the console's (`MORE_START`), which the drawing lists can still point to, and
the list of models is another one (`render_scene_begin`, `render_job_run`).

**What is drawn.** With the new picture `port/sdk/render.c` decides what is to be seen: `render_floor_draw` goes through all squares of the floor, `enough_seen`
and `may_be_seen` ask whether a model or a thing is in the picture and nearer than `g_reach` (`reach_find`). "Extend Draw Distance" says how far that is. To Fog: where the light table reaches black, about 7 squares; the Saturn's
light never ends by itself, so there the shader takes the rest of it away over the last fifth. Max: 16 squares, or to the fog if that is farther. `exact_open` lets the geometry processor keep faces it would give up (a corner behind the camera or more
than 64 units away): corners are handed on undivided, and the graphics card cuts at the camera. Farther than 30 units the depths in the drawing order get closer
together, as there are only 1,023. The field of view makes the view's rows smaller or larger, like the wide picture. The dark can be moved: "Fog Distance" says
where the light ends, and near the player it stays as it is, so that only the way in between gets longer (`render_fog_bend`, `bent` in `port/render/shaders.h`). None of this happens with the PlayStation's own picture.

**Light at any distance.** The game lights a face at its four corners, and cuts it up only when it is near, so a pool of light had streaks from afar. Now each face carries the
colors of all four corners, and the graphics card blends between them and looks up the light table (`darkness`) at every dot of the screen (`own` and `dark_at` in
`port/render/shaders.h`). For a flat rectangle that is what the game gets by cutting it up very finely.

**Pictures in between.** The game draws 20 to 30 pictures a second. While it draws one, render.c writes the steps down instead (`Record`), with a copy of the video
memory. `exact.c` gives every corner its place in its model and the way from the model to the camera (`Way`). `draw_again` draws the last record as often as the
screen shows a picture (`show_often` in port/host/video.c), and `port/render/between.c` moves the camera and the things a part of the way from the picture before:
the floor goes with the camera only, things are found again in the picture before by their model and place, pictures that face the camera only change their place.
When the camera jumps, nothing is put in between. Faces beside the picture are kept (`exact_project`, `in_picture`), as they may come in before the next one. With mouse look that is everything around the player (`all_around`), as
a quick hand turns right around in that time. The game puts a see-through face just before the nearest solid one that it overlaps, so what is behind the camera counts as far away
(`BEHIND` in exact.c); else it would push such faces out of the drawing order.
If the computer is too slow, pictures are left out and the game keeps its speed.

The town is about 18,000 faces. Their corners go to the graphics chip once for each picture of the game, and the vertex shader puts them where they are in between (`ways` and `again` in
port/render/shaders.h); only what one can see through is sorted by the processor. The game works out such a picture in one go, longer than a screen shows one: `video_breathe` (port/host/video.c)
shows pictures in between meanwhile, from the last two whole ones. `port/host/pace.c` measures it (F1, Display, Performance Display) and writes uneven seconds to sephirah.log. When the game is held up (by the window, the graphics chip or a file), the sound chip plays on by itself, as on the console: `speakers_empty` in `port/host/audio.c`, called by the speakers' thread; `port/spu/spu.c` has a lock for that. Afterwards the game's sound is left out for as long as it catches up. Each time is in the log, with what took so long. Audio Drops counts what even this could not cover (more than three seconds).

**Depth.** With "Exact" the graphics card compares distances. Of two faces in one plane the one that the game marks as lying on top is seen (`level` in
`port/render/exact.c`, `Corner.front`), at any distance; the console decides that together with the distance, so it could change with a step. Creatures are
several flat pictures in one plane, so there each face is a clear step before the one drawn before it (`thing_faces`). Flat pictures of
round things count as a little nearer, so their feet do not sink into the floor; so does a thing that lies flat on the floor (`lies_flat` in
`port/sdk/render.c`: blood, footprints), as the rounding of its place may tilt it a little into the floor; what can be seen through is
drawn after everything solid, the farthest first (`draw_see_through`).

**The same detail at any distance.** The console cuts a face into 4 or 16 pieces when it is near, as its pictures bend. For a parallelogram (four of five faces) that changes nothing here; any other face
changed its shape and picture a little at that moment. `render_face_finish_picture` cuts these always, as from close up, and the parallelograms never. A square far away kept only some of its parts; that is off.

**Seams.** When a floor is loaded, `corners_meet` in `port/sdk/render.c` puts corners that end up to 9/64 of a unit before the edge of their square on it, so that one cannot see through between two squares.
The red picture of the domes in town had two dark columns at its edge; `picture_to_its_edge` fills them.
Many creatures are one half and its mirror image, which end exactly in the middle; `halves_closer` lets them overlap by half a dot while they are drawn, in their shadows by a little more, so that no line stays open.

**Triangles.** A triangle is stored as a face with one corner twice. The console asks three of the four corners which way a face looks; if the two equal ones are among them it cannot tell, and shows the
face from both sides. 34 models have such triangles: beside the arches of nearly every floor, where they flickered with the wall of the next room, and in the domes in town, whose solid inner shell showed
through. `exact_nclip` asks the fourth corner then.

**The effects.** The game's 384 x 240 are drawn into a scene of their own (`scene_open` in render.c) with several samples, 10 bits a color and the distance.
When the first flat thing after the world comes, `world_effects` works the effects in, so gauges and texts stay clean; `scene_close` puts the picture where the
console has it. The television is put on when the picture goes into the window. Several of the shaders are written after Zeptar's (shaders.h says which).

**Which face covers which.** With "Depth Sorting" on Per-Pixel the scene has the distance of every dot (`gl_FragDepth`, 1 / the distance, a little more for what lies on a wall: `level` in exact.c). `draw_again` draws the solid faces
first, from the last to the first: the game goes from far to near, so what is near comes first, and among equally near ones the game's later one still wins (`draw_backwards`). The vertex shader gives a limit that is never farther than
the true distance (`early_depth` in shaders.h), so the graphics chip leaves out covered dots before it works them out; in open places that is more than half of them. `early_depth=0` in sephirah.ini turns the limit off, should a driver
have trouble with it. Then comes what one can see through, the farthest first (`draw_see_through`). With the PlayStation's order the faces come as the game sends them.

**The HUD.** The gauges, messages and names are all on the game's second layer of tiles. `render_group` in `port/sdk/render.c` says how far that is moved into the corner (*HUD Position*), and takes the word PAUSE from above the gauges to below them.

**Head Bob** (`bob` in `port/sdk/walk.c`) lowers the game's own camera by the way walked since the last step sound (`own58`), so it is exactly in time with the sound at every speed and with both control schemes.

**Over the picture.** The settings menu, the item to throw and the performance display are drawn on 480 x 270 dots (`port/host/pixel.c`); the graphics chip makes them as large as the window (`render_layer`).

## English

The game's texts are numbers of letters in its font, 16 x 16 dots each, and every text goes through a few functions. `port/sdk/language.c` has functions that
stand in for those (`port/host/patch.c` puts them in, by name). They make a number from the Japanese text's bytes and look for it in `port/text/english.txt`
(`port/text/find.c`); without an English text they call the game's own function. So nothing in the game's memory changes, the language can change while the game
runs, and no Japanese text has to be in this repository.

English needs narrower letters: a line is laid out dot by dot (`port/text/letters.c`) and then cut into pieces of 8 x 16 dots, which take the places of tiles.
Messages that the game puts together from pieces ("Junk Sword" + "obtained") become one line first, because the words come in another order.

**Conversations** (`port/text/dialogue.c`): `port/text/dialogue.txt` has only numbers: for the Japanese text's number, the place of the English one in a file of the fan-patched disc, and which of the
remake's files it is, or which piece of one. The fan patch moved the texts and changed the pointers to them, but not the size of the programs, so the pairs were found by comparing the same word of a
program on both discs: the old value is the place of the Japanese text, the new one that of the English. (The patch splits its texts over four files; each program uses one of them.) The remake's
Japanese was compared with the PlayStation's. The five text files of the patch are checked by a sum, since another version would have other places.

The game writes a conversation letter by letter (`text_start`, `text_write`). Ours lets the game set everything up for the Japanese text and leaves its pointer at the beginning until the English one is
all there, in the time the Japanese one would have taken; then it goes to the end, and the game does the rest: how long the text stays, the button, and what the conversation changes.
**The disc with the English patch as the game's disc** (`port/text/patched.c`): the patch has its own texts and letters where the Japanese ones were, and other numbers in the tables that
say where a text is. The port expects the original files, so they are put back while they are read: `port/text/patched.txt` has the old value of every word that the patch has changed
(checked: the files come out bit for bit), and in place of the Japanese texts there are made-up letters of the same lengths, each with the number by which its English is found. The game's font is
put together from our letters. So everything above works as with the Japanese disc.

**The letters** (`port/text/letters.txt`, made into `letters.h` by `tools/letters.py`) each have their own width. Equal pieces of 8 x 16 dots share a tile, because the game has set aside only so
many for each part of its menus. The numbers beside swords and coats stand four tiles farther right than on the console, for the longer names. Signs from U+E077 on are the patch's pictures of the
kinds of things, from its own font.

**The Saturn's films** (`port/host/saturn_film.c`): Sega's FILM files with Cinepak pictures and ADX sound. `film_play_either` in `port/sdk/film.c` stands in for the game's `film_play`.

Films with subtitles are the same size at the same place on the patched disc, so a sector of a film is simply read from there (`disc_read_raw`).

### The voices

`port/text/voice.c` plays the remake's voices. Its file for a text has the number of the recording (at 1036; -1 = the player, who does not speak), and `SOUND_EN/BRQSOUND.SFS` begins with the places of all recordings, 186 before the first voice.
Where the PlayStation game has several texts for one of the remake's, `dialogue.txt` also says from when to when each of them is heard. These times were measured by laying the English words over the recordings with a speech recognizer
(PocketSphinx) and cutting at the quietest moment between two of them. Lines called out by a crowd share one recording; the first of them plays all of it.

The Japanese disc of the remake (`SOUND/BRQSOUND.SFS`) has the same 1,934 recordings with the same numbers, so its voices need no list of their own but for the times: `voices_japanese.txt` says for each text which
recording it is and from when to when. It was made by a Japanese speech recognizer that gives a time for every letter, laid over the game's text by its sounds, and cut in the pauses. Over the films a Japanese line can be
longer than the time until the next one; then its pauses are made shorter (`voice_fit`).

The scenes that the remake made into cutscenes have files of their own (`EVENT_EN`): 2,048 bytes of text, then a list of steps, where 27 shows a line and 132 plays a recording. The port only reads the texts; which recordings belong to which line was taken from
those lists once and is in `dialogue.txt` (its first lines explain the signs). Where the game breaks a sentence over several texts, the recording runs on into the next one.

Films have written lines and music, no voices, and all of their scenes are among the remake's. `port/text/film_voices.c` says at which tenth of a second a recording begins; the times come from comparing the Japanese Saturn films with those that have
English subtitles, dot by dot. The same file spells "Sephirah" in the two subtitles of the fans that have "Sefirah"; in their texts `from_fan` does it. Test option: `--film END03A,795` (its number of pictures).

`port/text/film_words.c` puts written English lines over the PlayStation's films: the remake's from the player's disc, or those of the fans' site (`port/text/film_lines.h`, one for each entry of the tables). The Japanese ones are part of the pictures: a table says when and in which rectangle they stand; there the letters (bright, without color, on a dark edge) are looked
for in each picture and filled from what is around them. The new ones are drawn at the window's resolution into a picture that goes over the game's (`words_picture` in `port/host/video.c`), and only when something about them
changes. What was behind the letters is worked out from the picture above and below them (`letters_go`). `port/sdk/cd.c` can put the Saturn's sound in the place of the film's own: for each sector of sound, as much of the other one, so that both stay together.

**Better pictures** (`port/host/film_look.c`, after the letters have gone). All films have 224 lines; the 8 black ones above and below are cut off when the picture is put into the window, and the subtitles go by where the whole picture would be. *Movie Filter*: shifted 8 x 8 transforms, whose threshold goes by the PlayStation's own quantizer scale of each picture (`mdec_packed`), color blended by brightness, and `film_fragment` in `port/render/shaders.h` for enlarging. *Movie Contrast* stretches 15 to 234; `film_look_begin` has the films with another range. About 4 ms for each new picture, 15 a second.

With voices the game's times for reading (mostly 10 seconds) do not count: `language_text_update` takes a text away half a second after its voice is through; at once where the recording is cut within a sentence. Texts without a voice keep their time. The game has the next line of a conversation ready as soon as one is
*written*, so three of its functions wait while somebody speaks (`someone_speaks` in `port/sdk/language.c`): `character_met` (whoever is near or looked at begins; reactions with `ALSO_LATER` do not wait), `direction_within` (looking away does not end a line; going away does), and `coffin_man_player_passes`
(he calls after the player when he has finished; `port/sdk/below.c` for the Saturn's rules). One line still cuts in, as it is meant to: "Hold on, let me measure your height" (`coffin_man_cuts_in`). With voices off all of this is as in the original. The game ending the text (the button, or whoever spoke has gone: `text_set_wait`, `text_erase`) ends the voice as well. While somebody speaks the music is a little lower.

## The settings

`port/host/menu.c` draws them with the letters of the English texts and frames like the game's into a picture of 480 x 270 dots, `port/host/pixel.c` makes that as large as the
window and lays it over the finished picture, and `port/host/video.c` keeps the game waiting inside the blank of a picture until they are closed: the
game does not notice. `port/host/settings.c` keeps them in `sephirah.ini`.

Its sounds are the game's own (`menu_sound` in `port/host/audio.c`), but the game's sound stands still too meanwhile. So each one is made once, when it is first needed: `sound_apart` in `port/sdk/sound.c` puts the state of the sound library and the chip aside, plays the piece alone, and puts everything back. The result goes to the speakers over a stream of its own. In the setup before the game there is none, because the game's sounds are not loaded yet.

The game's pause has a menu of its own (`menu_pause` in `port/host/menu.c`), drawn over the picture like a question (`ask`), but the game's pause loop goes on below it, and the music with it: `pause_frame_end` in `port/sdk/language.c` asks for the answer once a frame. *Settings* puts the F1 menu in its place. *Return to Title* does what the console's reset buttons do, at the same moment.

The program's own menus hear the controller itself (`menu_held` in `port/host/video.c`): the left stick counts as the D-pad, the right one as the mouse wheel (`controls_scroll`, in the game's menus too), and `swap_accept` says which button is yes. For the game's menus the same option exchanges A and B in the keybinds (`settings_swap_accept`).

**Updates.** `port/host/update.c` reads the list of releases in the background (`port/host/net.c`: WinHTTP, on Linux libcurl if it is there), pre-releases too, and takes the highest version that has a file for this system (`-win.zip`, `-linux.tar.gz`: the names have to end like this) with a SHA-256 from GitHub. `update_offer` asks at the title screen. The files of the archive (`port/host/unpack.c`) are written as `.new` first, then put in place one by one, the old ones as `.old`; if one cannot be, all go back. `--updates URL` takes another list, for tests; with `--frames` there is no look without it.

The setup of the first start is the same menu with other pages (`steps` in `port/host/menu.c`). `setup` in `port/host/main.c` runs it before the game: when `sephirah.ini` has neither a disc nor `setup=1`, when it has `setup=0` (written by *Setup Guide*), or with `--setup`. What a preset sets is one table, `parts` (one column a preset); an option that is not in it is personal and stays. What the setup's *Original* and *Enhanced* set is `look_parts`.

The question for the ruleset is not a part of them: `port/sdk/ruleset.c` is a screen of the title program itself, with the program's own frames, that stands before `name_screen`.

`port/sdk/grates.c` changes one picture of the floors BF01 to BF09 and its colors before they go to the video memory. The Saturn's grates are still on the PlayStation's disc, in
the pictures of the tower's entrance (`MAP\TURO.TXD`).

## Two habits of the console

`port/host/main.c` takes care of two things that a PC does not let pass:

- **Dividing by 0.** The console goes on with -1 (or 1); so do we.
- **Reading at address 0.** The console has its memory there as well, and the game does read through empty pointers. The one
  instruction is carried out at `0x80000000` instead.

And two that cost a crash until the warps found them: the four words that the console leaves at address 0 (`port/host/memory.c`; the first must not be 0, the shafts of the story read it), and a
small array in the last floor that the game writes past the end of (`tools/build.py`, `source`).

## Checking names

Running the code tests something that comparing bytes cannot: whether a function of Sony's has the right name. Three did not,
and showed themselves here at once (a corridor without depth, for one). They were corrected in the decompilation.

## Looking and walking

The game knows four directions, two buttons to step aside, and no looking up. `port/sdk/walk.c` stands in for its `player_walk`: a step in any direction, put
together from the game's speeds, and then the game's own `player_step` with its walls, holes and creatures. `port/host/controls.c` collects what the mouse, the
keys and the sticks want. The game's side tells it whether one walks or is in a menu, because the same key means different things there.

- **Up and down** goes into the angle of the camera, which the game always leaves at 0. Its eye stands 1.2 units behind the player's place and would swing around
  that; it is moved so that it only turns. Whatever else moves the player (a scene, the lift, death) brings the eyes back to straight ahead.
- **The mouse at once.** The game takes 20 to 30 pictures a second. What the mouse has moved since the last of them is added to the camera of each picture shown
  (`Lead` in `port/render/between.c`), so turning is as quick as the screen.
- **Actions, not buttons.** What the player binds are actions (`port/host/settings.h`), those on a floor and those in menus. `buttons_now` in `port/host/controls.c` makes the console's buttons of them, by what the
  game is doing: its side says so in every frame (`controls_doing`), with the five buttons that the save has for striking, the bag, back, the map and sorting. What is held when one state ends does nothing in the next.
- **The mouse in the menus** (`port/sdk/pointer.c`). The mouse belongs to the camera only while the player walks. A function of ours stands before each of the game's menus, looks what lies
  under the pointer, and puts the choice there, or presses a direction where the game draws only the step from one line to the next. A click is then the game's button for "yes"
  (`controls_pad`), and only counts over something that can be chosen. The places are those the game gives its texts. For tests, `--mouse` moves and clicks at given pictures.
- **No trembling.** The console keeps angles in steps of 0.09 degrees and rounds the place of every part of the world anew in each picture. The renderer gets the camera
  without that (`Eye.fine`), and what is where it was in the picture before, as nearly as the rounding, stays exactly there (`hold_still`).
- **Creatures** are flat pictures that face the camera. They stay upright when one looks up or down, however far one may look.
- **The sky** of the town is a flat picture behind everything, moved sideways as one turns, and the tower is another. The renderer takes both from the video memory
  as the game has them and draws the sky as a band around the world, which fades to black above, and the tower as a figure far away in it.
- With the PlayStation's controls, or looking up and down turned off, the game's own walking and its flat sky are used.

## Restored from the Saturn, and warps

`docs/saturn.md` in the decompilation says what got lost. `port/sdk/restored.c` brings it back without a change to the game's code: a list in `port/host/patch.c` puts a function of
ours before the game's, by name, whenever a floor's file is loaded, and `before_NAME` is the game's own one of that floor. All of it is always on. The lost movements are angles converted by the wrong amount,
so that every step is a whole turn; the game's function still adds that, and ours adds the right one. The sounds are entries of a table that are 0 on the PlayStation.

The music between floors is in `port/sdk/cd.c`: when the screen between two floors stops the disc, the piece moves into a player of its own. If the next floor asks for the same piece,
it is handed back where it is; if not, it fades out in three quarters of a second and the new one begins.

`port/sdk/warp.c` leaves the floor by the game's own way and answers for `floor_choose` with another one. Floors are made by chance, so where a certain room is wanted the floor is made
again until it has it. After a warp `save_store` writes the state from before it, until a save is read again.

The cheats (`port/sdk/cheats.c`) are asked for the same way. The lists of the title program are unlocked by the three functions that read a bit of them, so nothing is written; test option `--unlock`.

`--warp "900 2 0,1500 0 14"` does the same for tests: when, where to (`port/host/warp.h`), which floor.

## Rulesets

`port/text/saturn.c` reads the tables of the Saturn version from the player's disc (`BRQ.BIN` as it is, the floor files unpacked), and `port/sdk/rules.c` writes them over the PlayStation's
tables when a game begins, and over a floor's own list (`FloorData`) before the floor is made. The ruleset is `g_progress.unused_36` in the saved game: 0 = PS1, 1 = Saturn, and with bit 1 a mix, which has a bit for each of the nine differences, and one that is not used any more (`port/sdk/rules.h`). Every place asks for its own one with `rule()`. The Saturn's creatures on this
version's way go by the number in the floor file's name (`files_of` in progress.c); this version's creatures on the Saturn's way are the floor's own, and only the Cursebringer comes to his floor as a guest. Only addresses are in this
repository, no numbers. Item numbers differ by the five items that were cut. Test options: `--saturn FILE`, `--rules 1` (2 = ask, 16 + bits = a mix).

`port/sdk/progress.c` has the way through the tower. This version visits the same floor files in another order, some twice, and asks for `g_region` all over its code to know which floor it is on. So
`g_region` keeps this version's number of the file, and only what is shown or goes by depth uses the Saturn's (`progress_number`). `progress_leave` decides what comes next.

**Guests.** Most floors have other creatures on the Saturn, and a floor file only holds the code, tables and models of its own ones. Ten floor files that together have every creature can be loaded a second
time, into memory of our own from `0x80c00000` on (`port/host/guests.c`): every word that points into the file is moved, and `tools/build.py` compiles their functions once more with the addresses there. A
guest's entry then takes the place of one of the floor's own in its list of creatures. Rooms ask for people by their place in that list, so people keep theirs. Pictures of creatures and people go to
`0x80e80000`, 128 KB for each kind, and the sound banks of the floor are exchanged too.

**The missable scene** (`port/sdk/scene.c`). Number 100 of the scene list is the Collector's line about not being used to pain. The game asks for three tries, no blow to him in the whole saved
game, and fewer than 20 items in the item list; the list is kept with the scores and never shrinks, so not even a new game brings the line back. Talking to him does not matter. With the setting
the list does not count, and three whole tries without a blow are enough; the try of the last blow is kept in an unused place of his record in the saved game.

**Cut items** (`port/sdk/cut.c`). Five of the eight items are complete in the Saturn's program, but every chance to find them is 0, and this version has no numbers for them. They stand behind the last item of their
kinds (0x40e, 0xa19, 0xc18, 0xc19, 0xd18), so nothing else moves, also not in saved games. `item_info` answers for them with tables of our own; the functions that would look them up in a table by number
(`bone_strike`, `torturer_strike` and so on) are asked first. Which items are known is one bit each: theirs are the ones behind the last of the 242, and `items_known_count` leaves them out, because the
gallery and some conversations count to 242. Three more (0x40f, 0x71c, 0xa1a) have nothing but a name and a
description on either disc; what they do was written for this project after those words.

**The dungeon in the town** (`port/sdk/below.c`). This version made three lessons out of it, and after the fourth ending a hundred floors. On the Saturn it is one small dungeon in `TRAIN.BIN`, whose twelve
rooms are those of the lessons, so the second lesson's file (`TRN01`) is loaded and gets the Saturn's numbers: how many rooms and creatures, what lies in the rooms. `stage_start` is told that the fourth ending
has been seen, because its hundred floors are made the way the Saturn makes these; with that mark `game_program` would also show the screen between floors every time, so `progress_choose` puts it away while the
player is down there (bit 0x100 of `unused_36` remembers it).

**Conversations of the Saturn.** They are lists of the same words as here (`include/script.h` of the decompilation), so the game can go through them itself. `talk_convert` reads one from the player's disc and
changes what is different: the order of the bytes, addresses in the saved game (the same distance from its beginning), the pictures that go with a text, and functions, which `below.c` has again. The text is
where the Saturn's `ALLMSG.MSB` has been read to; its English is found like any other, by its number (letters `s` to `v` in `dialogue.txt` are files of the patched Saturn disc). The guide in the dungeon, the
Coffin Man and the Archangel in the town have the Saturn's whole lists. Everybody else keeps this version's list, because the characters ask each other's notes about what has been said; `below_run_script` makes a
copy of it the first time that it is run, with the Saturn's own lines put in (`more`), this version's own left out (`left_out`) and a few texts exchanged (`other_text`).

**Sense Spheres.** Both versions take an item away with one; here it goes to the chest that the Collector looks after, on the Saturn it lies in the town in the next life. The Saturn's ten places are the
chest's last ten, marked with 0x100 in the item's flags.

## Wording

Menus use the terms of other games: labels of one or two words in Title Case, descriptions of at most two short sentences that begin with what the option does.

## From the remake

`port/sdk/depth.c`: the depth in cubits (its word is made of small letters in the bag's picture, copied into empty tiles of the gauge's and the card's) and the map over the running game (`map_draw` after each `scene_end`).
Lines of the remake that are only true with such a setting are in `unsure[]` in `port/text/dialogue.c`: without it only the true part of the recording is heard, and the text is the other one. In `english.txt` a `?` before the number marks
a line that is only used if neither the fans' disc nor the remake's has one; with the Japanese disc and the remake alone nothing stays Japanese but the films' written lines.

## Save slots

The game knows one saved game (`SAVE`), one suspended game (`CONT`) and the system data (`SYS`), three files on the memory card, and finds them by name. `port/sdk/card.c` gives it those of the slot in `card_slot`: slot 0 is the card's own, the others are files in `saves` (`port/host/slots.c`, both of a slot's files one behind the other). `SYS` is always the card's. `port/sdk/slots.c` draws the lists, in place of the game's question before it loads, and gives a new game the first empty slot. The date lies in 12 bytes of a card file's heading that nothing else uses.

## The game's own settings

The settings of the title program and the brightness of `BRIGHT.BIN` are the ones of `sephirah.ini`; `port/sdk/options.c` writes them into the game's places before they are used, and takes over what is changed there. The game itself always plays at its loudest: volumes and mono are made where all sound is mixed (`port/host/audio.c`).

The sound chip has 8 voices more than the console's 24 (`SPU_VOICES`; registers from 0x400). Only the pieces use them (`OURS` in `port/sdk/sound.c`), and only when their own 17 are taken: the console then cuts off a note that still sounds, which was heard as a crackle in the menu chime in town, where the wind keeps 11 voices.

**The fans' patch by itself** (`port/text/delta.c`, `image.c`). An `.xdelta` file is VCDIFF: for each 8 MB of the patched disc, what to copy from the Japanese disc and what is new. `delta.c` works out only the windows that are read and keeps the last three, so `image.c` can read "the patched disc" without one existing; `image_base` is the Japanese disc it is read through (the game's disc, if that is unpatched). The patch was made for SLPM-86328; through SLPM-86341 forty bytes differ (the disc's name in three places and one sector's check bytes), which nothing reads. `dialogue.c` checks the sums of the eight files it takes, as with a disc. Messages about saving are ours in every translation (`!` in english.txt).

**Limits** (`port/sdk/limits.c`). Where the game runs out of room (creatures, effects, voices, pieces of sound) is counted and written to `sephirah.log` when the program ends; in test runs also when it happens, once a floor. Nothing is changed there. A voice that is given its next note while it still sounds does not stop dead: `cut_tail` in `port/spu/spu.c` lets its last sample die away, so that there is no click.

**Bug fixes** (`port/sdk/fixes.c`; F1, Gameplay). Four slips of the original that show in play are mended there, each by a function that stands before the game's own or in its place; the file's comments say what was wrong. The light's table (`light_table_build`) is written again whenever the switch changes. Known slips that never show are left as they are, and listed at the top of the file.

The controller's motors are run by `port/sdk/rumble.c`, not by the game: the PS1 has one use for them (a hit), the PS2 version has four, and those are followed here (hit, pushed back, harm without a flinch, death), with its strengths and times.

Brightness is a factor of the game's light, 0.23 to 2.23 with 1.23 as the middle. With the PlayStation's light it multiplies, as on the console. On the Saturn the same number, with the same range, goes into its sum (`corner + 32 * light - 32`), so that one end is black and the other is fog. Here the finished color is multiplied instead, less so the brighter it is; a tenth of what is added goes into the sum, for the shadows (`scene_fragment` in `port/render/shaders.h`).

## Throwing without the bag

`port/sdk/quick.c` keeps one place of the bag as the slot: where the bag's list was left (`bag_screen_close`), and the list opens there (`bag_script_start`). `controls_items` and `controls_throw` (`port/host/controls.c`) say what the player wants; a throw is what `item_let_go` does, without its drawing on the bag's screen, and then the player waits 8 frames as after a strike. `port/host/slot.c` draws the frame over the finished picture, like the subtitles of films.

## The Saturn's films in three languages

The Japanese disc is the main one (`saturn_open`), the English patch lies beside it (`saturn_fan_open`): the patch file, read through that disc, or an image with it applied. Only the texts and films of the second are used. `film_play_either` takes the fans' film, or the Japanese one with the lines of `port/text/film_words.c` over it, or the Japanese one alone. Those lines are the PlayStation's, for most films are the same; the picture has 16 dots more at each side, and `saturn_films` has what differs. If the patch is there, its film runs beside the Japanese one (`saturn_film_behind`), and what is behind the Japanese letters comes from it where it has no letters of its own. The patch 1.0.0 has some texts in other places than 1.0.1 (`saturn_place` in `port/text/dialogue.c`). Test option `--saturn-patch FILE`.
