---
id: 0190
title: a crowded place left out objects when the guest's render queues were full
status: resolved
symptom: objects missing or popping in at some places with the longer draw distance or 16:9
state_items: []
tags: [render, culling]
created: 2026-12-26
updated: 2026-12-26
---

# 0190 — a crowded place left out objects when the guest's render queues were full

The three queues of the object culls hold 24, 40 and 28 objects and refuse the rest. The area scan counted up to 8 refused in a frame at 0/2 and
4 at 0/4 (Waterfall of the Heavens), 2 at 6/5.

## Fix
`Cull` keeps the refused objects on the host and the three list walkers draw them after the queue's own (`Cull::pastQueue`).

Seen 2026-12-26: 0/2, 0/4 and 6/5 draw with refused objects kept and nothing out of place. All 22 areas were visited without a fault but 6/7 (0070).
