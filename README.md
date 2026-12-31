# Tomba! Revamped Collection

Play *Tomba!* and *Tomba! 2: The Evil Swine Return* on your PC, from your own PlayStation discs. One program holds
both games and asks which one to play.

[![Watch the trailer](docs/media/trailer.jpg)](https://youtu.be/x-gCv1AwQ_s)
*[Watch the trailer](https://youtu.be/x-gCv1AwQ_s) (38 seconds), or its [upright version](https://youtube.com/shorts/3urJzx71yWg) for phones.*

![Widescreen comparison: the original 4:3 picture beside the 16:9 picture](docs/media/widescreen-comparison.png)
*Tomba! 2 at the original 4:3 and at 16:9: the wider view shows the catapult and the tower the original leaves out.*

## What the port adds

- **Widescreen.** The view is wider and shows more of the level. Nothing is stretched. Both games.
- **60 fps in Tomba! 2.** The original runs at 30; the frames in between are drawn from the game's own movement.
  Tomba! already runs at 60.
- **Sharper picture.** 3D is drawn at up to 8 times the original resolution.
- **No waiting for the disc.** The game's own loading waits are cut short.
- **No waiting at doors in Tomba! 2.** The original holds a door shut until an event's banner and jingle are over. Here the
  door opens at once, and the banner shows on the other side.
- **Autosave and Continue.** The game saves as you change areas, in a slot of its own, and the title menu starts with
  Continue. Both games.
- **Quick save and quick load** at any moment of play, apart from the game's own saves. Both games.
- **Controls made for each game**, on keyboard and mouse, controller and touch screen, and every key can be changed.
- **You see farther in Tomba! 2.** Draw distance is twice the original's; the menu also has the original's and four times it.
- **Options for Tomba! 2, off until you turn them on:** better water and fire, boss fights where you hit the boss,
  downward attacks, and falling into a pit without a game over.
- **Three ready-made looks for Tomba! 2.** Vanilla, Modern and Reimagined set the picture options in one step.
- **Updates itself.** The menu says when a newer version is out, and installs it when you ask. On Windows and Linux.
- **Steady 3D.** Textures stay straight and edges still; one switch in the menu brings the console's look back.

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

Play with keyboard and mouse, a controller or a touch screen. Esc pauses, and Options there opens the port's own
menu, with the picture settings, the options above and, under Controls, every key and button, which you can change. F11
switches full screen.

| Action | Keyboard and mouse | Controller (Xbox names) |
|---|---|---|
| Move | W A S D or arrow keys | Left stick, d-pad |
| Jump, throw | Space | A |
| Use weapon | Left mouse button or J (Tomba!: F too) | B or right trigger |
| Talk, read | E (Tomba! 2: F too) | Tomba! 2: B, Tomba!: X |
| Dash | Left Shift or right mouse button | X or left trigger |
| Change weapon (Tomba! 2) | Mouse wheel, or Q and R | LB, RB |
| Look up or down (Tomba!) | Hold Left Ctrl or Q, with up or down | Hold LB or RB, with up or down |
| Items | Tab or I | Y |
| Map, events, status (Tomba!) | M | View |
| Suit choices, on the Items page (Tomba! 2) | C | View |
| Pause | Esc, P | Menu |
| Speed up the whole game | Hold the key left of 1 | Not set |
| Quick save, quick load | F5, F9 | Not set |
| Choose, go back in menus | Enter or Space, Backspace | A, B |

In Tomba! 2, holding Dash during a scene speeds it up. Tomba! 2's old "Jump button" setting is gone: give Jump the button
you want instead.

On a touch screen the buttons appear with the first touch: a stick on the left; Jump, the weapon and Dash on the right, with
Talk beside them in Tomba! and the next weapon in Tomba! 2 once you carry two. Dash stays on until you tap it again. You can
move and resize them under Controls.

A quick save keeps the very moment you are in. It loads in play and on the title screen, and the menu's Saves page also goes
back to the one before it.

## Screenshots

![Interpolation comparison at half speed: the original 30 fps beside the interpolated 60 fps](docs/media/interpolation-comparison.webp)
*Tomba! 2 at half speed: the original on the left, 60 fps on the right.*

| | |
|---|---|
| ![Tomba launched over the seaside village](docs/media/seaside-village.png) | ![Tomba beside his hut in the village](docs/media/village-start.png) |
| ![Tomba in the rain-soaked Water Temple](docs/media/water-temple.png) | ![A boss on the snow garden's ice peak](docs/media/snow-garden.png) |

## Known problems

In v0.5.0, the current release:

- Nobody has confirmed a full playthrough of this version yet, so something later in the game may still break.
- In Tomba! 2, a faint seam can show where the shore water meets the open sea.
- The touch controls have been tried only on a PC, not on a real touch screen.
- Tomba! 2 needs a lot of processor power.
- Tomba! runs at 60 fps, which does not divide evenly into a 144 or 165 Hz screen. If movement looks uneven, turn on
  G-Sync or FreeSync, or set the screen to 120 Hz.
- On a Mac, only Tomba! 2 has been played, briefly, on an Apple silicon model. Tomba! is untried there.

Something wrong? Press B in the game, or choose Report a problem in the menu. Write what is wrong and press Save. Then open the folder it
shows and attach `bug-report.zip` to a [new issue](https://github.com/SomeoneIsWorking/psx-tomba/issues/new). After a crash, the port
packs such a report by itself at the next start, in the same `bug-reports` folder. Nothing is sent on its own. The zip holds
pictures of the game, the buttons pressed since the start and the memory card, and no copy of the game.

## Thanks

To Tangylink and Zenksren on Quiver and to the players who report problems through RecompLauncher, for their reports.

## For developers

The port is C++ on [psxport](https://github.com/SomeoneIsWorking/psxport). [docs/development.md](docs/development.md)
says how to build it, how it works and where everything is.

## Credits

The settings menu's lettering is [Itim](https://github.com/google/fonts/tree/main/ofl/itim) by Cadson Demak and
[Boogaloo](https://github.com/google/fonts/tree/main/ofl/boogaloo) by John Vargas Beltrán, both under the SIL Open Font
License 1.1 (`assets/menu/*-OFL.txt`). Tomba!'s menu is lettered in
[Patrick Hand](https://github.com/google/fonts/tree/main/ofl/patrickhand) by Patrick Wagesreiter and
[Caveat Brush](https://github.com/google/fonts/tree/main/ofl/caveatbrush), copyright Google Inc., both under the same licence
(`titles/tomba1/assets/menu/*-OFL.txt`).

Button pictures by Kenney (www.kenney.nl). Button Icons and Controls by Zacksly (CC BY 3.0, https://zacksly.itch.io), made into a font.

## Legal

The code's licence is in [LICENSE](LICENSE).

This is a fan project, not affiliated with or endorsed by the owners of the games, who hold all rights to them.

Built with AI assistance (Claude and other LLMs).
