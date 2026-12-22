---
id: 0168
title: Saving and loading without the memory card
status: in-progress
created: 2026-12-22
---

# 0168 — Saving and loading without the memory card

Tomba! 2's and Tomba! 1's part of psxport plan 0245 (its rules decide each row): a player saves, continues and loads
without reading "memory card" or answering a question about one. The card file and its format stay as they are; the
save points and the pause menu still save by hand; the autosave keeps its own slot (G008).

## Tomba! 2: every card screen

Drawn by the browser in CRD (`CardBrowser_step` 0x8018FBCC, states in tomba2-decomp `memory-card-saves.md`). Reached
from the title's Load data (mode 0), the pause menu's Load data (mode 0) and a save point (mode 0x81). Text ids index
the table at 0x800A2854.

| state | text | now | to be |
|---|---|---|---|
| 0, 2, 3, 15 | 0x30 Checking MEMORY CARD... | state 0 without its 11-frame hold | not shown |
| 1 | 0x2E/0x2F slot 1, slot 2; 0x36 Select slot | asked every time | not shown: the port's card is taken |
| 1 | 0x31 not found | no card in either port | not reachable once the port's card is taken; kept as a failure |
| 14 | 0x32 not formatted (load) | card without a format | "No saved games" |
| 4, 5, 16 | 0x33 OK to format?, 0x4A Formatting, 0x34 Format completed, 0x4B format failed | asked | done without asking; only a failure is shown |
| 14 | 0x3E No data for Tomba!2 (load), 0x37 Not enough space (save) | | "No saved games"; "No room for another save" |
| 6 | 0x38 Select file to save | 15 blocks in slot order, free ones marked NEW | a new save first, then the saves newest first, autosaves marked and not writable |
| 7 | 0x39 OK to save? (free), 0x3A Overwrite file? | both asked | a new save is written at once; overwriting still asks |
| 8, 9 | 0x3B Saving game..., 0x3D Save OK (30 frames, a button ends it) | | as they are |
| 8 | 0x3C Save Error! | | as it is |
| 10 | 0x3F Select file to be loaded | slot order | newest first, with area and date, autosaves marked |
| 11 | 0x40 OK to load this file? | asked | kept from the pause menu, where it drops the running game; not asked on the title |
| 12, 13 | 0x47 Loading game..., 0x49 Load Completed (30 frames) | | the 30-frame hold goes |
| 12 | 0x35 File Corrupted! Use another MEMORY CARD!, 0x48 Load Error! | | "This save is damaged" |

The game-over "Save?" is already the autosave. Ids 0x51 to 0x55 and 0x58, 0x59 have not been traced to a screen.

## Tomba! 1: every card screen

Drawn by DSPSUB2 (`memCardScreenStep` 0x800E8EB8, `memCardFileListStep` 0x800E7ECC, `memCardFormatStep` 0x800E8C84,
messages `memCardDrawMessage` 0x800EAD70 from the table at 0x800F5630). Reached from the title's LOAD GAME and the
pause menu's Save and Load.

| message | text | to be |
|---|---|---|
| 1 | Now checking... | not shown |
| slot select (0x800EA448), 17 | slot 1, slot 2; Choose a Memory Card slot. | not shown: the port's card is taken |
| 2, 3 | There is no Memory Card present. / New Memory Card inserted. | kept as a failure, in words about the saves |
| 12, 9, 10, 6 | This Memory Card is not formatted. Do you want to format the Memory Card? / Formatting the Memory Card. / Now formatted. / Failed to format the Memory Card. | done without asking; only a failure is shown |
| 4 | There are not enough free blocks to save. | "No room for another save" |
| 11, 13, 15 | Choose a block. / Choose a block. [Overwriting] / New block. | the list: a new save first, then newest first, autosaves marked and not writable |
| 7 | Do you want to overwrite? | kept |
| 5, 8 | Saving your game. / Loading your game. | as they are |
| 14 | No block found for Tomba! | "No saved games" |
| 16 | Is this block okay? | asked for a load from the pause menu only; a new save is written at once |
| 0, 19 | Load Error! / Save Error! | as they are |

## Order

1. Both: the slot choice, the checks and the format question answered for the player.
2. Both: the needless confirmations and holds.
3. Both: the words that remain.
4. Both: the lists, newest first, with where and when, autosaves marked.
5. Quit to the desktop from the title and pause menus, and other console wording ("PRESS START"), with plan 0237.

## Built: 1 to 4 (2026-12-22)

`CardPages` (`game/scene/card_pages.h`) and Tomba! 1's `SavePages` (`titles/tomba1/game/core/save/save_pages.h`). The
date shows in Tomba! 2's list only; Tomba! 1's rows have no room for it. Tomba! 2's browser kept the save details it had
read before an autosave, so opening a page now reads the card again. The autosave is left out of a save list rather
than shown and refused. Tomba! 1's "Do you want to overwrite?" stays.

Shown, on copies of a card: Tomba! 2's title load goes from the list straight into the game; the pause menu's load list
opens newest first with the date. The save page, reached by switching the open load page to save, starts with a new
save; an existing one asks "Replace this save?" and back returns to the list; the new save is written with no question,
the other files unchanged. Tomba! 1's load and save lists the same. Not run: a save point's own way into the page, a
card without a format, a full card, a damaged save.

Left: 5.
