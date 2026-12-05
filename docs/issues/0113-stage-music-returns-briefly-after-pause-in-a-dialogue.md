# 0113 — Stage music returns briefly after pause in a dialogue

User, 2026-11-12, Fedora (feedback report `20261112-082754-music-reverts-to-freeplay-briefly`, Tomba!): "Music reverts to freeplay briefly — When opening and closing pause menu during a dialog, it briefly plays stage music This could be vanilla behavior I'm not sure but it's still a bug and I rather have it fixed"

## Reproduction

The report folders (`~/.config/tomba2/bug-reports/20261112-082754-music-reverts-to-freeplay-briefly` and the others named) hold the screenshot the user marked (`screen.png`),
the machine state at the report (`state.bin`, loaded with `PSXPORT_LOAD_STATE`) and the input up to it.

Status: fixed (2026-11-12, 8655a324; the tone's restart 2026-11-25, issue 0073). Owners: `game/audio/music_coord.cpp` (`MusicCoord::tick`), `game/audio/song_switch.cpp`.

## Cause and fix

Opening the pause menu plays sting song 0, which parks the dialog tone (FUN_80074BF8 moves it to 0x800BE22A).
`MusicCoord::tick` held the area's XA music back only while the current song was a dialog tone, so during the sting
the looping area music started. `MusicCoord::dialogToneActive` also counts the parked tone (8655a324, the same day
as this report), so the area music stays held for the whole pause. Issue 0073 then made the parked tone resume where
it stopped instead of restarting. Its proof (2026-11-25) is a pause in a dialog with song 6's read pointer held under
both stings. The 2026-12-05 pass did not rerun a pause in a dialog with audio.
