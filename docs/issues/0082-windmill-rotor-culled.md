# 0082 — The windmill rotor is culled at the left margin

Status: open (reported 2026-11-29, Ally). Owner: not yet traced.

## Reported
"Windmill roter culled" — marked x 1–7 %, y 44–71 %. Report `~/.config/tomba2/bug-reports/20261129-103738-windmill-roter-culled`
(copied from the Ally; pad frame 17530).

## Findings (2026-12-01)
The report's state at 16:9 (HEAD with 0080's cone fix) shows no rotor in the marked strip (the sea beside the left
tower's wall). Keeping every object the cone rejects, and separately turning off the per-primitive screen-edge test
(`ScreenCull::keepsX`), changes nothing in that frame, so nothing culls a rotor there. Panning from the state does
not bring one into view, and the pad recording (Ally build) desyncs at a save prompt here.

## Next
A reproduction: where the windmill is and a frame where its rotor shows, so its owner can be found.
