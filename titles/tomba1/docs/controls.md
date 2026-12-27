# Tomba! 1's controls

What the player does, and why each action sits where it does on keyboard and mouse, controller and touch screen. The table is
`game/core/input/controls.cpp`; every key and button can be changed in the port's menu (Options, Controls). Sources: the published button list
([psxdatacenter, SCUS-94236](https://psxdatacenter.com/games/U/T/SCUS-94236.html)) and the decomp (`BUTTON_MASK_A` to `BUTTON_MASK_D`
and the player steps that test them).

## From moment to moment

Tomba runs and jumps along paths seen from the side, climbs walls, swings, and swims. He jumps on an enemy to bite it and throws it with a second
jump. In towns seen from above he walks in all directions.

- **All the time:** run, jump.
- **Often:** the weapon, tapped; the dash, once he has it, held while he runs and as he jumps.
- **At every person and sign:** talk, which is the dash's button: a press talks or reads, holding it dashes, and in water each press is a
  swimming stroke.
- **Now and then:** look up or down (L1 or R1 held, with up or down), the item screen, pause.
- **The camera** cannot be turned. The mouse has nothing to aim at, so only its buttons are used.

| action | button | held or tapped | with what |
|---|---|---|---|
| Jump, throw | Cross | tapped or held | running, Dash |
| Use Weapon | Circle | tapped | running, jumping |
| Talk, read, swimming stroke | Square | tapped | nothing |
| Dash | Square | held | running, Jump |
| Look | L1 or R1 | held | up or down |
| Items | Triangle | tapped | nothing |
| Map, Events, Status (a list of the four pages) | Select | tapped | nothing |
| Pause | Start | tapped | nothing |

Menus choose with Cross and go back with Circle.

## Keyboard and mouse

| action | keys | why there |
|---|---|---|
| Move | W A S D, arrows | |
| Jump, throw | Space | the thumb is free of everything else |
| Use Weapon | left button, F, J | the other hand has nothing else to hold |
| Talk, Read, Swim Stroke | E | beside D |
| Dash | Left Shift, right button | held with the little finger, with Space and a direction |
| Look | Left Ctrl, Q | held, with W or S |
| Items | Tab, I | |
| Map, Events, Status | M | the map is what a player looks for in it |
| Confirm, Back | Enter, Backspace | Space and the weapon's keys do the same |
| Pause | Esc, P | Esc also closes the pause menu, and goes back one step on its pages |
| Skip a movie or a card | Esc, Enter, Space | A, B or Start on a controller too; the corner names Enter while one begins |
| Speed up the whole game | the key left of 1 | Tab, its place in other games, is Items here |
| Quick save, quick load | F5, F9 | as in PC games |

K, L, J and I are where versions before had the four face buttons. The keys are Tomba! 2's wherever the action is the same.

## Controller

The left stick or the d-pad moves. A jumps, B uses the weapon, X talks and dashes, Y opens the item screen and View the list of pages: the original's places. **The right
trigger also uses the weapon and the left one also dashes**, so the thumb can stay on A. Either bumper is Look. Menu pauses.

## Touch screen

A stick stands where the left thumb lands. Under the right thumb there are four buttons: Jump, large, the weapon beside it, Dash above and
Talk between them. In the top right corner Pause and the list of pages are small. The list holds Item, Event, Status and Map, so Items has no
button of its own. Look is rare and only shows more of the picture. Both can be added under Move Touch Buttons. The buttons at the top stand beside the 4:3 picture on
a phone. Health and weapon keep the top left corner, where no control stands; the other gauges stay at their 4:3 place while the buttons
show, so nothing covers them.

- **Dash** stays on after a tap and goes off with the next, because one thumb cannot hold it and jump.
- **Talk and Dash have a button each**, though both are Square: a dash stays on, a talk or a swimming stroke is a tap that ends. So a Talk pressed while Dash is on would be no new press, and `PadMode` lets go of Square for
  one frame then, on the keyboard too.

## The game's own button page

The original's Options had a page that turned through six button layouts. Options now opens the port's menu, whose Controls page sets each
action by itself, and the game always runs its first layout: under another one, "Jump" in the port's menu would do something else.
