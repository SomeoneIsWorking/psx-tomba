# 0112 — Fade flicker

User, 2026-11-12, Fedora (feedback report `20261112-082718-fade-flicker`, Tomba!): "fade flicker"

## Reproduction

The report folders (`~/.config/tomba2/bug-reports/20261112-082718-fade-flicker` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: not reproduced on HEAD (2026-12-05).

## Check on HEAD (2026-12-05)

The report is the opening's shore after the narration (pad frame 282). From boot, New Game and Start through the
narration, 405 presents unpaced at 16:9 with fps60: the fade from black rises monotonically (0 to 139 mean luminance
over 68 presents, each logic step held for two presents), with no dark or bright single present; the following
500 presents through the fisherman's scene and Tomba's fall have no fade dip either (`scratch/fan/p112/`). The fade
steps at the logic rate rather than blending per present; if that is the flicker meant, the user should say so.
