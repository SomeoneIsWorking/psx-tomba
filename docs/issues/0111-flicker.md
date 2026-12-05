# 0111 — Flicker

User, 2026-11-12, Fedora (feedback report `20261112-082705-flicker`, Tomba!): flickering

## Reproduction

The report folders (`~/.config/tomba2/bug-reports/20261112-082705-flicker` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: fixed by issue 0041 (checked 2026-12-05). Owner: `game/core/frame/frame_driver.cpp` (`FrameDriver::stepFrame`).

## Cause and fix

The report is pad frame 45, the opening movie in the selector. Committing the record each turn while a movie
presented put a black frame between movie frames; while `Fmv::presenting()` the frame driver now rotates the fence
with `commitUnpresented`, so the movie's frames are the only presents (issue 0041, which cites this report).
