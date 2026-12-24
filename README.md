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

| Game | Version | Disc | CRC32 |
|---|---|---|---|
| Tomba! | USA | `SCUS_942.36` | `B00ECB0D` |
| Tomba! 2: The Evil Swine Return | USA | `SCUS_944.54` | `1FB8C151` |

Other regions and revisions are refused. The image can be a `.chd` or a `.bin`/`.cue`. The CRC32 is that of the disc's
raw data track, the `.bin` file; a `.chd` file has a different one.

## Play

1. Download the file for your system from the [latest release](https://github.com/SomeoneIsWorking/psx-tomba/releases/latest):

   | System | File |
   |---|---|
   | Windows 10 or 11, 64-bit | `-windows-x86_64.zip`: unpack it and open the `.exe` |
   | Linux, 64-bit, Steam Deck included | `.AppImage`: make it executable and open it |
   | macOS 13.3 or later | `-macos-arm64.zip` for Apple silicon, `-macos-x86_64.zip` for Intel: unpack it and open the app; macOS asks you to allow it the first time |

2. The first screen asks for your disc image. Choose it once; the program remembers it.

   It needs a graphics card with Vulkan support.

Play with keyboard and mouse, a controller or a touch screen. Esc opens the port's own menu, with the picture settings, the
options above and, under Controls, every key and button, which you can change. F11 switches full screen.

| Action | Keyboard and mouse | Controller (Xbox names) |
|---|---|---|
| Move | W A S D or arrow keys | Left stick, d-pad |
| Jump, throw | Space or K | A |
| Use weapon | Left mouse button or L (Tomba!: F too) | B or right trigger |
| Talk, read | E (Tomba! 2: F too, Tomba!: J too) | Tomba! 2: B, Tomba!: X |
| Dash | Left Shift or right mouse button (Tomba! 2: J too) | X or left trigger |
| Change weapon (Tomba! 2) | Mouse wheel, or Q and R | LB, RB |
| Look up or down (Tomba!) | Hold Left Ctrl or Q, with up or down | Hold LB or RB, with up or down |
| Items | Tab or I | Y |
| Map, events, status (Tomba!) | M | View |
| Suit choices, on the Items page (Tomba! 2) | C | View |
| Pause | P | Menu |
| Choose, go back in menus | Enter or Space, Backspace | A, B |

In Tomba! 2, holding Dash during a scene speeds it up. The buttons on a touch screen appear with the first touch, and can be moved and
resized under Controls. Tomba! 2's old "Jump button" setting is gone: give Jump the button you want instead.

## Screenshots

![Interpolation comparison at half speed: the original 30 fps beside the interpolated 60 fps](docs/media/interpolation-comparison.webp)
*Tomba! 2 at half speed: the original on the left, 60 fps on the right.*

| | |
|---|---|
| ![Tomba launched over the seaside village](docs/media/seaside-village.png) | ![Tomba beside his hut in the village](docs/media/village-start.png) |
| ![Tomba in the rain-soaked Water Temple](docs/media/water-temple.png) | ![A boss on the snow garden's ice peak](docs/media/snow-garden.png) |

## Known problems

In v0.3.4, the current release:

- Nobody has confirmed a full playthrough of this version yet, so something later in the game may still break.
- In Tomba! 2, a faint seam can show where the shore water meets the open sea.
- In Tomba! 2's mine cart ride, a dark wedge can show for a moment at the edge of the picture.
- Tomba! 2 needs a lot of processor power.
- Tomba! runs at 60 fps, which does not divide evenly into a 144 or 165 Hz screen. If movement looks uneven, turn on
  G-Sync or FreeSync, or set the screen to 120 Hz.
- On a Mac, only Tomba! 2 has been played, briefly, on an Apple silicon model. Tomba! is untried there.

Press B in the game to save a report of what went wrong, or [open an
issue](https://github.com/SomeoneIsWorking/psx-tomba/issues).

## Thanks

To Tangylink and Zenksren on Quiver and to the players who report problems through RecompLauncher, for their reports.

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
