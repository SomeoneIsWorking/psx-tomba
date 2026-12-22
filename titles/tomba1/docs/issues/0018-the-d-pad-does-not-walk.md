# 0018: Tomba walks with the stick only; the d-pad and the keyboard do nothing

Status: fixed (2026-12-22). Owner: `tomba1::PadMode` (`titles/tomba1/game/core/input/pad_mode.h`).

## Reported
`20261218-214517` (build 00603392): Tomba cannot be walked with the keyboard. The report's pad recording holds left and
right presses with the sticks centred.

## Cause
Since 68560858 the port answers as an analog pad (ID 0x73). `func_80101574` runs `playerDecodePadInput` `0x800288C4`
on that kind (7 at `0x8009C978`), and it builds the direction bits from the left stick alone: it masks the held buttons
with 0xFF0F first, so the d-pad's bits are dropped. Retail does the same with a DualShock in analog mode.

## Fix
`PadMode` answers as a digital pad while a d-pad direction is held and the left stick rests, and as an analog pad once
the stick moves, so the guest's own digital decoder reads the d-pad and the keyboard.

## Shown
From boot, warped to area 1/0, the keyboard's Right then Left held 40 ticks each. The old build leaves his x at 931; the
new one takes it from 932 to 942 and back to 930.
