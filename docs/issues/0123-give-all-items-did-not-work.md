---
id: 0123
title: Give all items debug option did not work; pick items from a list
status: resolved
created: 2026-12-06
---

# 0123 — Give all items debug option did not work; pick items from a list

User report on the Ally, 2026-12-06: the give-all-items debug option did not work; an
item list to pick from is wanted instead.

## Cause

The Debug tab's Grant All Items row runs `items-all`, `DevItems` arms it and `DevControl::applyArmed` applies it at
the frame boundary: the count bytes (`0x800BFAB4[id]`) were written. The Items tab still showed only the items owned
before, with blank rows under them. `ItemGrant::all` wrote the counts raw, skipping what the game's add
(`Inventory_addNative`, `0x8004D338`) does for a newly owned item: its place in its kind class (`0x800BFBB4[id]`, kind
0 or not, newest 0) and the class counters (`0x800BF8A2`, `0x800BF8A1`, which the raw grant overwrote with 0xFF).
Every granted item had place 0, so the tab placed them all in one cell.

## Fix

`ItemGrant::all` gives each item of the community menu's runs through `Inventory::give` (the game's give
`0x8004D4F4`), topping it up to 1 or 9. The `item` verb's id is now a list of the game's own item names
(`ItemText`, `g_ItemText` `0x800A2BE8`, ids 0..0xA7 up to `tbl_strp`), given through the game's give-and-flag
(`0x8004D4C4`); `subscreen` takes the same list.

Shown on the Ally from the town state (`.lanes/land/psx-tomba/scratch/land/states14/town.state`), hidden, driving
the overlay with keys: Grant All Items, then the Items tab lists the suits and the rest
(`scratch/items/ev/menuall-items-tab.png`; before the fix `scratch/items/ev/base.png`); Item set to
"165 - 100-Year Amulet" (`scratch/items/ev/menupick-item-row.png`), Give the item, and the tab shows it
(`scratch/items/ev/menupick-items-tab.png`).
