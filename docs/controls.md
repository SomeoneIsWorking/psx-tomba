# Tomba! 2's controls

What the player does, and why each action sits where it does on keyboard and mouse, controller and touch screen. The table is
`game/input/controls.cpp`; every key and button can be changed in the port's menu (Options, Controls). Tomba! 1 has a page of its own,
`titles/tomba1/docs/controls.md`. Sources: the published button list
([psxdatacenter, SCUS-94454](https://psxdatacenter.com/games/U/T/SCUS-94454.html)) and the game's own code (`g_PadPressed` and its button
masks `0x1F800170` to `0x1F800176`; tomba2-decomp `docs/notes/pause-and-options-menus.md`, `field-subscreen.md`, `dialog-box.md`).

## From moment to moment

Tomba runs and jumps along paths seen from the side, and steps between paths with up and down. He jumps on an enemy to hold it and
throws it with a second jump. In between he talks to people, reads signs, and opens the Items pages to use what he found.

- **All the time:** run, jump. The jump is higher while its button is held, and throws what he holds.
- **Often:** dash, held while he runs and jumps, so it needs a finger of its own; the weapon, tapped, or held to repeat the swing.
- **At every person, sign and door:** talk, which is the weapon's button: near something to talk to the game talks, else it swings.
- **Now and then:** change weapon, the Items pages, pause.
- **The camera** cannot be turned. The mouse has nothing to aim at, so only its buttons and wheel are used.

| action | button | held or tapped | with what |
|---|---|---|---|
| Jump, throw, the mine cart's brake | Cross | held for height | running, Dash |
| Talk, read, use | Circle | tapped | nothing |
| Use Weapon | Circle | tapped or held | running, jumping, a direction |
| Dash | Square | held | running, Jump |
| Speed up a scene | Square | held | nothing |
| Previous, Next Weapon | L1, R1 | tapped | running |
| Items and Events | Triangle | tapped | nothing |
| Suit choices, on the Items page (the port's) | Select | tapped | nothing |
| Pause | Start | tapped | nothing |

Menus choose with Cross and go back with Circle. A dialog's page turns with Circle in the original; the port turns it with Cross too, so
that the key that goes on is the same everywhere.

## Keyboard and mouse

| action | keys | why there |
|---|---|---|
| Move | W A S D, arrows | |
| Jump, throw | Space | the thumb is free of everything else |
| Talk, Read, Use | E, F | beside D; E is what prompts show |
| Use Weapon | left button, J | the other hand has nothing else to hold |
| Dash, Speed Up Scenes | Left Shift, right button | held with the little finger, with Space and a direction |
| Next, Previous Weapon | wheel down, wheel up; R, Q | on a list page the same turn the page |
| Items and Events | Tab, I | |
| Suit Choices (Items) | C | the Items page names the key |
| Confirm | Enter | Space does too |
| Back | Backspace | E and the left button do too |
| Pause | Esc, P | Esc also closes the pause menu, and goes back one step on its pages |
| Skip a movie or a card | Esc, Enter, Space | A, B or Start on a controller too; the corner names Enter while one begins |
| Speed up the whole game | the key left of 1 | Tab, its place in other games, is Items here |
| Quick save, quick load | F5, F9 | as in PC games |

K, L, J and I are where versions before had the four face buttons, so a player used to them, or one who plays with the arrow keys and no
mouse, still has every action.

## Controller

The left stick or the d-pad moves. A jumps, B talks and uses the weapon, X dashes, Y opens the Items pages: the original's places. **The right
trigger also uses the weapon and the left one also dashes**, so the thumb can stay on A. The bumpers change the weapon. View opens
the suit choices, Menu pauses. The triggers turned a list's pages in the original; the bumpers do that now, on list pages only. (Their sort of the Items
list, which was theirs there, is the SORT cell under it.)

## Touch screen

A stick stands where the left thumb lands. Under the right thumb there are three buttons: Jump, large, the weapon beside it and Dash above.
A fourth, the next weapon, shows once he carries two.
The weapon also talks, reads and opens doors, since both are Circle in the original. Pause and Items are small, in the top right corner. They
stand beside the 4:3 picture on a phone, and no control stands in the top left corner, where the health display is.
A gauge anywhere else stays at its 4:3 place while they show, so nothing covers it.

- **Dash** stays on after a tap and goes off with the next, because one thumb cannot hold it and jump. A longer press lets go with the finger.
- A scene speeds up only when Dash was off at some point in it, so a dash left on does not rush the story.
- Every button can be moved, taken off and resized.
- The suit choices have no button: the port's menu holds them too (Gameplay, Abilities). A button for Talk alone can be added
  under Move Touch Buttons.

## The old "Jump button" setting

The original had two button layouts, and the port offered them as "Jump button: Cross or Circle". The second also moved the weapon, the
dash and the Items pages, which the setting did not say. It is gone: Jump, like every action, takes the button the player gives it, and the
game always runs its first layout (`GameOptions`), whatever a save says.

## The second player

Co-op Charles is played with a second controller, with the same buttons. There is no second player on the keyboard.
