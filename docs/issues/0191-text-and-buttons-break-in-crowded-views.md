---
id: 0191
title: In crowded views the text turns blocky with PlayStation buttons
status: resolved
symptom: looking at the village, a prompt box shows the console's low-resolution letters and the Circle button on an Xbox pad; the letter l reads as L
state_items: []
tags: [render, ui, text]
created: 2026-12-29
updated: 2026-12-29
---

# 0191 — In crowded views the text turns blocky with PlayStation buttons

Seen in the fishermen's village (A00) between the hut and the pond, with the handheld player's settings.

Cause: the packet pool fills in such a view and hands its packets to the host (`PacketPool::makeRoom`), then hands out the same addresses again.
`CropLayers` names the text drawers' packets by address, so the text already drawn lost its font and was drawn from the bitmap, and a wall or ground
packet built later at that address took the text's name.

Fix: `HostPackets::takeOver` records each packet it takes under a name of its own, and `CropLayers::tookOver` moves the names along.

The letter: Fredoka's l has a foot, so "look" read "Look". The l cells draw the face's plain bar.

Seen after the fix, 2026-12-29 (Ally, hidden, 1080p sink, in-betweens on): walking the same way past the same signs, both prompts keep their sharp
letters and the pad's own button in every picture; before, the first prompt changed to the bitmap halfway.
