---
id: 0147
title: The 3D chains end badly
status: resolved
created: 2026-12-22
---

# 0147 — The 3D chains end badly

Reported in the running game (Fedora, build 00603392); reports in `~/.config/tomba2/bug-reports/`: `20261218-154838`. Each folder holds the state.

The lowest link of a 3D chain is still a piece of the flat art (a pale crescent) below the round links.
Owner: the chains of plan 0071.

Cause: `chain_model.cpp:ChainModel::draw` left the 0x32-long end piece to the guest's flat submit. That piece is the
bottom curve of the lowest link, which closes the chain.

Fix (2026-12-22): the end piece is drawn as one more side-on link, hanging along the chain. From the report's state
both marked chain ends finish in a round link, with no flat crescent.
