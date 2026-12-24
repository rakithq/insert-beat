# Insert Beat

**A card battle in a 90s arcade at night, where the music is part of the fight.**

Insert Beat is a small free game with open code. It shows
[Rakit UI](https://github.com/rakithq/rakit-ui) (screens in HTML and CSS) and
[Rakit Audio](https://github.com/rakithq/rakit-audio) (sound events and
interactive music) together in a real game.

![The title screen: a pink neon sign with the name of the game, and the buttons Play, Settings and Quit](docs/images/title-screen.png)

> **Status: in work.** The game has a title screen. The first fight is next. See
> [the game design](docs/specs/game-design.md) for the plan.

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

| Input | Choose | Press |
| --- | --- | --- |
| Mouse | Move | Left button |
| Keyboard | Up and down arrow, or Tab | Enter or Space |
| Gamepad | D-pad up and down | A (the lower button) |

`insert-beat --screenshot title.png` saves a picture of the title screen with no
window. `insert-beat --frames 60` stops after 60 frames.

## The code

| Folder | What it has |
| --- | --- |
| [src/rules](src/rules) | The rules of the fight. They use only the C++ standard library. `scripts/check-rules-includes.sh` checks this. |
| [src/game](src/game) | The screens and the sounds, with no window and no audio device |
| [src/app](src/app) | The program: window, input, GPU and audio device |
| [assets](assets) | HTML, CSS, fonts and sounds |
| [tests](tests) | The tests, which use the real screens and sounds |

`cmake --workflow --preset rules` builds and tests only the rules. It needs no
SDL3 and downloads nothing.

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
