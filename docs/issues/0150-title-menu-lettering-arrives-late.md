---
id: 0150
title: Title menu rows show the pixel lettering before the sharp one
status: resolved
created: 2026-12-22
---

# 0150 — Title menu rows show the pixel lettering before the sharp one

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261220-205943`. Each folder holds the state.

On the title menu the Options row still shows the game's bitmap lettering for about a second after the others are
sharp. The replacement has to be ready before the row is first shown.

## Cause
The outlines are drawn on a worker thread, first asked for by the frame loop, which starts after the logo screens. A
skipped opening movie then left half a second before the title, and the last row was not ready.

## Fix
`Runtime::createSession` asks for them when the game starts.

## Shown 2026-12-22
From boot, the opening movie skipped at once, 150 title frames filmed: before, frame 0 has the bitmap "Options"; now
every row is sharp from frame 0 and no later frame differs. The title reached by Quit game is sharp from its first frame.
