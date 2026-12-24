---
id: 0179
title: Sorting the Items list with many items ends the game
status: resolved
created: 2026-12-24
---

# 0179: Sorting the Items list with many items ends the game

Found 2026-12-24 with every item held: L1 or R1 on Tomba! 2's Items page, or its SORT cell, stopped the game with "cycle budget exhausted at
0x8009A614".

Cause: the sort (0x80036BAC) copies and compares the names of every pair of held items. Past some number of items that takes more than a frame, and
`ItemsTab` calls the page's step with one frame's cycles.

Fixed: `sortByName` (`game/ui/items_tab.cpp`) gives each item its place natively. With every item held the page's wheel and paging were then used without
a stop; the sorted order itself was not compared with the original's.
