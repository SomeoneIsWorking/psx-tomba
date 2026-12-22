# Tomba! Revamped Collection

Play *Tomba!* and *Tomba! 2: The Evil Swine Return* on your PC, from your own PlayStation discs. One program holds
both games and asks which one to play.

![Widescreen comparison: the original 4:3 picture beside the 16:9 picture](docs/media/widescreen-comparison.png)
*Tomba! 2 at the original 4:3 and at 16:9: the wider view shows the catapult and the tower the original leaves out.*

## What the port adds

- **Widescreen.** The view is wider and shows more of the level. Nothing is stretched. Both games.
- **60 fps in Tomba! 2.** The original runs at 30; the frames in between are drawn from the game's own movement.
  Tomba! already runs at 60.
- **Sharper picture.** 3D is drawn at up to 8 times the original resolution.
- **No waiting for the disc.** The game's own loading waits are cut short.
- **Autosave and Continue in Tomba! 2.** The game saves as you change areas, in a slot of its own, and the title menu
  starts with Continue.
- **Options for Tomba! 2, off until you turn them on:** better water and fire, boss fights where you hit the boss,
  downward attacks, and falling into a pit without a game over.

## What you need

A disc image of each game you want to play; one is enough to start. No game files come with the download.

| Game | Version | Disc |
|---|---|---|
| Tomba! | USA | `SCUS_942.36` |
| Tomba! 2: The Evil Swine Return | USA | `SCUS_944.54` |

Other regions and revisions are refused. The current release reads `.chd` images only. The next one also reads
`.bin`/`.cue`.

## Play

1. Download the file for your system from the [latest release](https://github.com/SomeoneIsWorking/psx-tomba/releases/latest):

   | System | File |
   |---|---|
   | Windows 10 or 11, 64-bit | `-windows-x86_64.zip`: unpack it and open the `.exe` |
   | Linux, 64-bit, Steam Deck included | `.AppImage`: make it executable and open it |
   | macOS 13.3 or later | `-macos-x86_64.zip`: unpack it and open the app; macOS asks you to allow it the first time |

   The files of this release still carry the older name, Classic Collection.

2. The first screen asks for your disc image. Choose it once; the program remembers it.

   It needs a graphics card with Vulkan support.

Play with a controller or the keyboard. Esc opens the port's own menu, with the picture settings and the options
above; F11 switches full screen.

| PlayStation button | Key |
|---|---|
| D-pad | Arrow keys or W A S D |
| Cross, Circle, Square, Triangle | K, L, J, I |
| L1, R1, L2, R2 | Q, E, 1, 3 |
| Start, Select | Enter, Right Shift or Tab |

## Screenshots

![Interpolation comparison at half speed: the original 30 fps beside the interpolated 60 fps](docs/media/interpolation-comparison.webp)
*Tomba! 2 at half speed: the original on the left, 60 fps on the right.*

| | |
|---|---|
| ![Tomba launched over the seaside village](docs/media/seaside-village.png) | ![Tomba beside his hut in the village](docs/media/village-start.png) |
| ![Tomba in the rain-soaked Water Temple](docs/media/water-temple.png) | ![A boss on the snow garden's ice peak](docs/media/snow-garden.png) |

## Known problems

In v0.2.1, the current release:

- Nobody has confirmed a full playthrough of this version yet, so something later in the game may still break.
- In Tomba!, the D-pad and the keyboard do not walk him; use a controller's left stick. Fixed for the next release.
- In Tomba! 2, the better fire can draw its flames over enemies.
- In Tomba! 2, a faint seam can show where the shore water meets the open sea.
- Tomba! 2 needs a lot of processor power.
- The macOS version has not been tried on a real Mac by us.

Press B in the game to save a report of what went wrong, or [open an
issue](https://github.com/SomeoneIsWorking/psx-tomba/issues).

## For developers

The port is C++ on [psxport](https://github.com/SomeoneIsWorking/psxport). [docs/development.md](docs/development.md)
says how to build it, how it works and where everything is.

## Credits

The settings menu's lettering is [Itim](https://github.com/google/fonts/tree/main/ofl/itim) by Cadson Demak and
[Boogaloo](https://github.com/google/fonts/tree/main/ofl/boogaloo) by John Vargas Beltrán, both under the SIL Open Font
License 1.1 (`assets/menu/*-OFL.txt`).

## Legal

The code's licence is in [LICENSE](LICENSE).

This is a fan project, not affiliated with or endorsed by the owners of the games, who hold all rights to them.

Built with AI assistance (Claude and other LLMs).
