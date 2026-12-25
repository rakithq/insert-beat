# Insert Beat

**A card battle in a 90s arcade at night, where the music is part of the fight.**

Insert Beat is a small free game with open code. It shows
[Rakit UI](https://github.com/rakithq/rakit-ui) (screens in HTML and CSS) and
[Rakit Audio](https://github.com/rakithq/rakit-audio) (sound events and
interactive music) together in a real game.

![The title screen: a pink neon sign with the name of the game, and the buttons Play, Settings and Quit](docs/images/title-screen.png)

> **Status: in work.** You can play a whole game: all three machines with music, and a
> new card and the prize counter after the first two. After a lost fight you can continue,
> and at the end you get a score. Your cards are stronger on the beat, and a short test
> fits the beat to your speakers or headphones. See
> [the game design](docs/specs/game-design.md) for the plan.

![The first fight: a claw machine with angry eyes, the health of both sides, the ring that shows the beat, four lamps and a hand of cards with their bonus for the beat](docs/images/fight.png)

The dance machine lights two of its four arrows, and only those two beats count. The
oldest machine sleeps until you take half of its health.

![The fight against the dance machine: two of four arrows on its body are lit, and the marks that run to the ring are arrows too](docs/images/dance-machine.png)

![The fight against the oldest machine: it is awake, with angry eyes, a large mouth with teeth and red light](docs/images/oldest-machine.png)

After a won fight, you get some health back and tokens, and you take one of three new
cards. At the prize counter you pay with the tokens: for a card, for health, or to take a
weak card out of your pack.

![Choose a new card: three large cards, one of them chosen, and the buttons Your cards and Skip](docs/images/choose-card.png)

![The prize counter: three cards, health and "Take a card out" with their prices. Some are dark and tell the reason, for example "2 tokens short"](docs/images/prize-counter.png)

![Your cards: all cards of the pack in a grid that scrolls](docs/images/your-cards.png)

After a lost fight, the screen "Continue?" counts down on the beat of the music, but it
waits for you at 0. Each new try of the same fight is easier, and it costs 500 points.

![Continue?: a large neon 9 in a frame, the button Back to the title on the left and the button Continue on the right](docs/images/continue.png)

![The end screen: a table with each part of the score, the total, the sign New best score and the credits](docs/images/end-screen.png)

## Build and play

You need CMake 3.28, Ninja, a C++23 compiler (Visual Studio 2022 17.14, GCC 14 or
Clang 19), SDL 3.4 and a graphics driver for Vulkan. CMake downloads the two
Rakit libraries.

**Windows:** download `SDL3-devel-3.4.x-VC.zip` from the
[SDL releases](https://github.com/libsdl-org/SDL/releases) and unpack it. Then,
in a "x64 Native Tools Command Prompt", with your folder in the first line:

```bat
set SDL3_DIR=C:\SDL3-3.4.20\cmake
cmake --workflow --preset release
build\release\game\insert-beat.exe
```

**Linux:** install SDL 3.4 from your distribution, or
[build it](https://wiki.libsdl.org/SDL3/README-linux). Then:

```sh
cmake --workflow --preset release
build/release/game/insert-beat
```

| Input | Move | Press | Put a card down, or go back |
| --- | --- | --- | --- |
| Mouse | Move, and the wheel scrolls your cards | Left button | |
| Keyboard | Arrows, or Tab | Enter or Space | Escape |
| Gamepad | D-pad | A (the lower button) | B (the right button) |

The first press on a card chooses it, and the second press plays it, takes it or buys it.
"End turn" needs one press.

These options are for tests and pictures:

| Option | What it does |
| --- | --- |
| `--fight` | Starts with the first fight, not with the title screen, and shows no story |
| `--enemy dance_machine` | Each fight is against this enemy, and nothing comes after it: `claw_machine`, `dance_machine` or `oldest_machine` |
| `--screen prize_counter` | Starts at this screen of a whole game. Between the first two fights, with 38 health and 17 tokens: `choose_card`, `prize_counter` or `your_cards`. After a lost fight against the dance machine: `continue`. Before the first fight: `story`. After the last one: `end`. It does not go with `--fight` or `--enemy` |
| `--cards laser,remix,remix` | Starts each game with exactly these cards, and you draw them in this order. `--cards all` gives you one of each card, mixed |
| `--seed 7` | Gives the first game this seed. With the same choices, you get the same cards and prizes |
| `--screenshot fight.png` | Saves a picture of the first screen, with no window |
| `--frames 60` | Stops after 60 frames |

The names for `--cards` are the names in
[the list of the 20 cards](docs/specs/game-design.md#the-20-cards) in small letters,
with `_` for each space: `quick_jab`, `button_mash`, `hold_the_note` and so on. With
a wrong name of a card, an enemy or a screen, the game does not start and shows all names.

### Play on the beat

- Marks run to the ring from both sides. They reach it exactly on the beat that
  you hear.
- Take as much time as you want to choose a card. Only the press that plays the
  card counts. It is on the beat when it is at most 0.1 seconds early or late, and
  the card then gets the bonus in its yellow box. The settings have two easier
  levels: wide (0.16 seconds), and always on the beat.
- Each card on the beat in a row lights a lamp, and each lamp adds instruments to
  the music. The fourth card is an **overdrive**: its bonus counts twice. A miss
  turns all lamps off.

The game uses the time of the press from SDL3, not the time of the frame, and it
includes the delay of the audio device. With no audio device there is no beat, but
you can still play and win.

### The sound delay test

![The sound delay test: a large round button with the text Press, 16 lamps of which 8 are on, and the button Skip](docs/images/sound-delay-test.png)

Wireless headphones and TVs play the sound later than the computer knows. So the
game asks you at the first start to press a button on 16 slow clicks. Listen, and do
not look at the screen. The game then adds the middle one of your 16 times to the
delay of the audio device, as in the
[guide of Rakit Audio](https://github.com/rakithq/rakit-audio/blob/v0.4.0/docs/c-api.md#the-delay-of-the-output).
It can find up to 0.6 seconds more than the computer knows. When your presses are
too different, it changes nothing.

You can skip the test. To do it again, for example with other headphones, open the
settings.

### Saved files

The game saves the delay and the beat level in `settings.txt`, and your best score in
`best_score.txt`:

- Windows: `%APPDATA%\Rakit\Insert Beat\`
- Linux: `~/.local/share/Rakit/Insert Beat/`

When the settings are damaged or gone, the game starts as at the first time. With
`--screenshot` or `--frames`, the game does not read or write these files. With `--cards`,
`--enemy` or `--screen`, it does not save a new best score.

## The code

| Folder | What it has |
| --- | --- |
| [src/rules](src/rules) | The rules of the fights and of the way between them. They use only the C++ standard library. `scripts/check-rules-includes.sh` checks this. |
| [src/game](src/game) | The screens, the music and the beat, with no window and no audio device |
| [src/app](src/app) | The program: window, input, GPU, audio device and the saved files |
| [assets](assets) | HTML, CSS, fonts, music and sounds, and all texts of the game in [text/en.txt](assets/text/en.txt) |
| [tests](tests) | The tests, which use the real screens and sounds |

`cmake --workflow --preset rules` builds and tests only the rules. It needs no
SDL3 and downloads nothing.

The tests also play thousands of fights and whole games, with players who hit the beat
never, or with 40%, 70% or 95% of their cards. To see the tables, run
`build/release/tests/insert_beat_rules_tests tables`.

The code follows the
[coding conventions](https://github.com/rakithq/rakit-template/blob/develop/docs/coding-conventions.md)
of the Rakit libraries, but it is a program, so it uses the full standard
library, and a part that cannot start writes the cause to the log and returns
`false` or an empty pointer.

## Licence

- The code has the [zlib licence](LICENSE).
- Our own look and music are [CC0](assets/CC0-1.0.txt).
- The fonts have the SIL Open Font License, and the recorded sounds are CC0.
  [assets/LICENSE.md](assets/LICENSE.md) lists each file with its author.
