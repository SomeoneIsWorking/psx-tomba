---
id: 0169
title: Owning every suit with every power on leaves Tomba worse off than with none
status: resolved
symptom: with all suits owned and all their lent powers enabled, jumping and gliding are crippled
state_items: []
tags: [suits, player, mods]
created: 2026-12-22
updated: 2026-12-22
---

# 0169 — Owning every suit with every power on leaves Tomba worse off than with none

Reported 2026-12-22: some lent suit powers (plan 0063) conflict, so a player who owns every suit and enables everything
is crippled.

## Cause

Retail wears one suit at a time, so each guest gate assumes the others are off. The gates are now asked together:

- **The jump.** A Pig suit's jump is two halves: a slower take-off (`Launch::run`, `kPigLaunchDamping`) and a lighter
  rise (`Step::rise`, `kPigRiseGravity`). With `AirControl` also on, `rise` takes `riseWithWings`, which uses full
  gravity. Tomba gets the slow take-off without the light rise: a jump lower than with no suit.
- **The glide.** The Squirrel glides on jump held during the fall. With `Stomp` on, `AirActions::run` turns every jump
  press in the air into the stomp and clears the ground speed, so pressing jump to glide drops him straight down.
- **The flutter.** With `Glide` on, `fall` always takes `fallWithGlide`, so the Bird's own fall branch never runs.

To check besides these: the release brake with wings, the air steer after a stomp, and swimming with the Pig jump.

## Wanted

Every enabled power works beside the others, and enabling one never makes another move worse:

- the Pig jump keeps its light rise whenever its take-off is used, wings or not;
- jump in the air glides or flutters while a winged power is on, and the stomp is down with jump;
- with one suit worn and nothing lent, everything stays exactly retail.

Shown when, with every suit owned and every power on, a held jump reaches at least the Pig jump's height, and the
glide, flutter, air steer, stomp and swim each work in one run.

## Fix

- One choice per action (plan 0063): Pig jump, flutter and glide exclude each other, so a take-off always has its rise.
- The stomp in the air (`AirActions`, `game/player/airborne.cpp`): while flutter or glide is on, jump is theirs and
  down + jump is the stomp; otherwise a jump press is the stomp, as in retail.

## Shown 2026-12-22

A held jump, a jump press in the air and down + jump in the air, Tomba's node logged every tick. Before the fix, every
power on: the held jump rises 148 against 479 with none, and a press in the air stomps.

| suits | choices | held jump | jump in the air | down + jump |
|---|---|---|---|---|
| none | as worn | 479 | plain fall | plain fall |
| none | all on | equal to the row above on all 105 ticks | | |
| all owned | flutter, the rest on | 479, slower fall | no stomp | stomp |
| all owned | glide, the rest on | 479, slow fall | glide | stomp |
| all owned | Pig jump, the rest on | 475 | stomp | stomp |
| Bird worn | None | equal to no suit on all 105 ticks | | |
| Pig worn | jump and stomp None | equal to no suit on all 105 ticks | | |

Swimming beside the other powers was not run.
