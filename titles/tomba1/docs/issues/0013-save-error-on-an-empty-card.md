# 0013: the Save page says "Save Error!" and a save never lists on the Load page

Status: resolved (2026-12-10). Owner: psxport's card (`runtime/psx/platform/memcard.cpp`), psxport issues 0226 and
0215.

## Reported
User, 2026-12-10, on the Ally (build 43a6bfb5, psxport 54f75f8d), report `20261210-090352-save-error`: the Save page
shows "Save Error!" over three "New block." slots, on a formatted empty card.

## Reproduction
The report's state cannot be loaded (issue 0014). Its pad recording replayed from boot on a copy of its card reaches
the same page at pad frame 34844 (`scratch/t1fix/replay.sh`; before: `before_save_34844.png` in the main checkout's
`psx-tomba/scratch/t1fix/`).

## Cause
The save (DSPSUB2 `0x800E7B98`, three tries) calls `open(name, blocks << 16 | 0x200)`; a create that succeeds is
closed and tried again, and only a create that fails (the file exists) goes on to `open(name, 2)` and `write`
0xC00 bytes from `0x800E1188`. psxport's create opened an existing file, so the game never wrote (psxport 0226).
With that fixed the write lands, but the page counts a file's blocks as `(size + 0x1FFF) >> 13` from its DIRENTRY
(`0x800E795C`), and psxport recorded 63 frames (8064 bytes) a block: 0 blocks, never listed (psxport 0215).

## Fix and proof
psxport refuses a create of an existing file and lays files out as the BIOS does (0x2000 bytes a block, data from
the block's first frame), converting old images when the card opens. Card log on the report's replay: create, create
refused, `open mode=2`, `write len=3072 -> IOEND`. Two replays give identical pictures (`after_save_*`). From the
title, LOAD lists "01 Lv.1 ... 0:08 AP 19500 Ol' Pond" and loads into the field there (`load_*`).
