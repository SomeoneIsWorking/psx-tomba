---
id: 0198
title: The next part of a dialogue is heard before its text appears
status: resolved
created: 2026-12-31
---

# 0198: The next part of a dialogue is heard before its text appears

Reported by iOS4all on pull request 1 (2026-12-31): when someone finishes speaking, a sound of the second part is heard before that part's
text starts. No place, version or system was given, and it is not clear whether it was the port or their own older copy of it, or whether the
sound is the dialogue tone or something else.

## Cause

Read from the game's code (2026-12-31); the reporter's own scene was not named, so it is not reproduced as such.

The voice task FUN_8001CFC8 keeps the state of the playing clip in 0x800BE0E4, and the port's clip player (`EngineCd`), which replaces that
task, kept none of it:

- A scene script may name a clip early and hold it silent (0x1F800233 = 1, script command FUN_80043A40), then let it go with the text. The
  port started the clip as soon as it was named, so the line was heard before its text.
- 2 / 4 / 8 mark a voice, the area music, a scene's music. A timed dialogue page (FUN_8007D594 states 5 and 6) stays until the voice mark
  clears and 15 frames more. Without the mark every timed page turned after 60 frames, whatever the voice was doing.
- 0x10 (FUN_8001CF78) ends the clip when a page is turned by the button, a scene starts or ends, or the pause menu opens. It was ignored, so
  the old line spoke on under the next page.
- The mixer plays a voice at full volume in a scene by the same mark.

## Fix

`EngineCd` holds a clip back while the script does, writes the marks, and ends the clip when asked (`stepVoiceTask`, slot 2's turn in the
scheduler). Area music ended by the game is no longer brought back by the port between the lines of a scene; the game asks for it again when
the scene is over.

## Check

On the Ally (2026-12-31), the marks read as it ran. The opening from New Game: the narration and eight spoken lines each mark themselves and
run out by themselves, and the area music stays off between them. In area 1: a clip named under the hold stays silent and marked 0x82 until
the hold ends, then plays; the area music comes back after it, plays on under the pause menu, ends when a scene starts and returns after it.
In an earlier run, asking a playing clip to end stopped it at once. The reporter's own dialogue was not named, so it was not run.
