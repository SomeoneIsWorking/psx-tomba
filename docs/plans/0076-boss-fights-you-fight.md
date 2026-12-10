---
id: 0076
title: Boss fights you fight (G009, optional mod)
status: done
created: 2026-12-06
---

# 0076 — Boss fights you fight (G009, optional mod)

Goal G009 (`docs/project-goals.md`) holds the user's words: fight the Evil Pig for a while to wear its hit points
down, then it is stunned, Tomba grabs it and the throw goes into the bag without aiming.

The user, 2026-12-08, on the draft's stun at zero HP: three stun points at 66%, 33% and 0% HP,
as phases. And: the final boss needs five throws, so five phases.

The RE is tomba2-decomp `docs/notes/evil-pig-battles.md`: all six arenas (A0A-A0F, areas 10-15) carry their own
copy of one battle source, so one owner serves every boss through a per-arena table of that copy's entry addresses.

## What retail does

- The pig is grabbed only by landing on it from a jump (`EvilPig_tombaContact`, `G+0x144 == 1` → `Tomba_biteStart`),
  and it dives under ground whenever Tomba jumps near it (`EvilPig_dodgeTest`). Weapons and Tomba's charge only knock
  it away (state 2, mode 0/4/5/6/10); nothing damages it.
- `+0x6E` counts the throws still needed (3; the Last Evil Pig more). The bag (`PigBag_catch`) lowers it on a catch
  and captures the pig at zero, which ends through `EvilPig_captured` and the arena's clear step (scene transition 8).
- The throw lands only when the pig leaves Tomba's hands at the bag's height with the bag's opening toward it
  (`EvilPig_bagContact`); the heading turns toward the bag on its own while the pig is held.

## The mod

One owner, `BossFight` (`game/ai/boss_fight.h`), per arena: the entry addresses of that overlay's copy, its intro
bit, and the mod's own state, the pig's hit points and whether it is stunned. It is driven only through the pig's
own states and the game's own transitions; it writes state bytes and counters, never a position.

- **Hit points and phases.** The fight has one bar of `PSXPORT_TOMBA2_BOSS_HIT_POINTS` (config owner, default 6,
  at most the gauge's 8 segments), split into one phase per throw the pig itself needs (`+0x6E` as its state 0 sets
  it: 3 in A0A, `0x8010F430`; 5 in A0F, `0x801125F0`), so N throws give stuns at (N-1)/N, ..., 1/N and 0 of the bar.
  The mark for the throw that leaves `t - 1` is `hit points × (t - 1) / N`, rounded down; N is the most throws the
  pig has had left since its state 0 (a fight joined from a save state counts from there). A hit is the pig
  entering its knocked state (state 2, a mode other than held or thrown) at step 0, whatever knocked it: a weapon
  (`Weapon_hitActor`), Tomba's charge, or his jump attack below. `BossFight` sees it in its override of
  `EvilPig_tick` before the original runs, and lowers the hit points by one; at or below the phase's mark the pig is
  stunned.
- **Jump attack.** While the pig has hit points, landing on it is an attack, not a grab: `BossFight`'s native port
  of `EvilPig_tombaContact` takes the knock branch the charge takes (`+0` = 3, state 2 mode 0, `+0x2B` the contact
  angle) where retail calls `Tomba_biteStart`. Every other branch is retail's.
- **Stun.** At the phase's mark the pig is stunned and never attacks until its throw lands. Each attack or decide it starts (any
  state-1 mode other than its burrow 1, at step 0) is sent to mode 4, its own idle; only the decide that follows an
  idle is sent to the burrow, as below. On the idle's first
  step its countdown `+0x40` is set to 150 logic frames (5 s; retail draws 0x28 plus a random 0-0x30), long enough
  to reach the pig from any spot. When it runs out the idle enters the decide mode, which is sent to the burrow. The burrow comes up at the spot of the arena's table (`0x8011BA78`, `FUN_8010C1A4`) nearest Tomba. So the
  stunned pig idles, digs and resurfaces beside him, and a spot off his path never strands it. Mode 4 never dodges
  and leaves the pig touchable (`+0` = 1), so the landing grabs it through retail's `Tomba_biteStart`. Hits during
  the stun change nothing.
- **Guaranteed throw.** When a stunned pig is thrown (state 2 mode 3 step 1, `+0` = 4), `BossFight` takes the branch
  `EvilPig_bagContact` takes on a catch: bag `+0x29` = 1, pig `+0` = 10, step 2, phase 3. The bag's own catch then
  pulls the pig in (`PigBag_pull`, 0x30 a frame on each axis), lowers `+0x6E` and either spits it out or captures it.
- **Next phase.** When the bag lowers `+0x6E` the next phase's mark applies and the stun ends while the hit points
  are above it; nothing refills. A hit that crosses more than one mark (few hit points, many throws: 1 hit point
  over 3 throws puts every mark at 0) owes a stun for each: the pig comes back from the bag still stunned, so every
  throw keeps its own grab, without another hit. A throw that misses leaves `+0x6E` and the stun as they were. At
  zero throws the capture, the robe and the clear step are retail's.
- **HP display.** A second vitality gauge at the picture's right, in the game's own HUD art. Segments show the
  fight's hit points and the digit shows those left. `BossGauge::draw` (`game/ui/boss_gauge.cpp`) makes the same
  sprite calls as the gauge's drawer `80025934`. It uses the same layout, with the boss's count and 256 columns
  right, so it is centred on column 288 and mirrors the player's at 32. `GuestUiDraws`' vitality override draws it
  right after the player's gauge, while a fight runs under the setting. It gets the same edge anchoring and
  `VitalityGauge::finish`. The player's gauge path is unchanged.
- **Setting.** `PSXPORT_TOMBA2_BOSS_FIGHTS` (Off/On, saved, default off, off in a comparison run) and the hit
  points row, in `ModSettings`. Off, every override calls the original and nothing is drawn: the fights are retail.

The mod state lives on the host and is reset whenever the pig is in state 0 (its init) or the area changes; a save
state restored mid-fight restarts the bar at full hit points.

## Reaching a fight

`boss <n>` (debug menu, `game/core/debug/`): n 0-5 is area 10 + n. Armed between frames like `warp`: it sets the
arena's intro bit (`0x800BFA1A` bit n, scene flag 102, the arena's own "met" bit, under which the pig and the bag
skip their entrance) and warps to the arena's entry 0, so the fight is running when the area has loaded.

## Steps, one boss at a time

1. **Evil Flame Pig (A0A, area 10).** `BossFight` with A0A's row, the settings, `boss`, the jump attack, the stun,
   the guaranteed throw and the HP gauge.
2. **Evil Ice Pig (A0B, area 11).** A0B's row; read its attacks (the whirlwind, mode 6) against the stun.
3. **Evil Ghost Pig (A0C, area 12).** A0C's row; its capture clears eight part effects, check the stun leaves them.
4. **Evil Earth Pig (A0D, area 13).** A0D's bag body differs from A0A's (`PigBag_tick` has no match): read it.
5. **Evil Water Pig (A0E, area 14).** A0E's pig has a shield (`+0xBF`, `Weapon_hitShielded`); decide what a hit on
   the shield is, from its RE.
6. **Last Evil Pig (A0F, area 15).** Its own tick and more throws (`+0x6E` tests 3 and 2): read it, then its row.

## Proof, per boss

Hidden runs (`ires=0`, `fps60=1`, sink 3840x2160) through `boss <n>`, with present crops of each stage: a hit
lowers the gauge; at each phase's mark the pig stops in its idle; the landing grabs it; a throw made on the ground,
below the bag's height where retail's flight passes under it, still goes into the bag; the next phase needs hits down
to its mark; the last throw captures it and the clear card and
next area follow through the game's own path. With the setting off, presents are byte-identical to main over two
runs.

## State (2026-12-08)

Step 1 (A0A) landed. Shown on Fedora (hidden, unpaced, `ires=0`, fps60, sink 3840x2160, from an A0A arena state,
`boss_hit_points` 6 and 1): a blackjack hit takes the right gauge from 6 to 5; at zero the pig idles near Tomba, a
jump onto it grabs it, a throw made on the ground lands in the bag (`[boss] throw lands in the bag`) and the round
restarts with full points and throws left 3 to 2; with throws left set to 1, that throw captures it and "Capture
Evil Flame Pig!" and the arena's exit follow (`scratch/boss/stun/`, `scratch/boss/last/capture_sheet.jpg`). Off,
presents 20-195 from the arena state are byte-identical to main 092dc5df, each build run twice (`scratch/boss/id5/`).

Phases (2026-12-08, same settings, A0A): with 6 points the marks are 4, 2 and 0; two hits stun the pig at 4, the
grab and throw take it into the bag, the next phase starts at 4 left with its mark at 2 and two more hits stun it
again (`scratch/boss/ph6/`); with 2 points and throws left set to 1 the last mark is 0, two hits stun it and
that throw captures it, "Capture Evil Flame Pig!" following (`scratch/boss/ph_last/capture_sheet.jpg`); with 1 point every mark is 0, so one hit stuns it and it comes back from the bag still
stunned, grabbed and thrown again with no hit between (`scratch/boss/ph1/`). Off, presents 20-195 byte-identical to
main a13b0907, each build run twice (`scratch/boss/id6/`).

Step 2 (A0B) landed 2026-12-08: A0B's row, nothing else; its copy of the battle is A0A's. Shown the same way from an
A0B arena state with 1 point and throws left set to 1: one hit stuns the Ice Pig, a landing grabs it (the run moves
Tomba over the idling pig at the top of his own jump, as its spots sit on ledges the run cannot walk to), the throw
lands in the bag and captures it, then "Capture Evil Ice Pig!", "Clear!" and "Evil Ice Pig Robe acquired!"
(`scratch/boss/b11p/sheet.jpg`). Its whirlwind (mode 6) never starts while stunned: the stun sends each attack to the
idle. Off, presents 20-195 from the A0B state byte-identical to main 039b7483, each build run twice
(`scratch/boss/id11b/`).

Step 3 (A0C) landed 2026-12-08: A0C's row. Shown as A0B: one hit stuns the Ghost Pig, the landing grabs it, the throw
lands and captures it; "Capture Evil Ghost Pig!", "Clear!" and "Evil Ghost Pig Robe acquired!" follow through the
bag's own last-throw step, which clears the arena's part effects as retail does (`scratch/boss/b12p/sheet.jpg`). Off,
presents 20-195 from the A0C state byte-identical to main 2cf1abea, each build run twice (`scratch/boss/id12/`).
Step 4 (A0D) landed 2026-12-08: A0D's row. Its bag has its own tick (`PigBag_tick`: it slides along a line,
x 0x2980 plus a sine, z 0x1FA0, instead of orbiting) but takes the catch `+0x29` in its mode 1 (`801157D0`) and
runs a catch (`801158FC`) that is A0A's, so the landed throw needs nothing more. Tomba falling into the water
restarts the fight (the pig's state 0, throws left 3) as retail does, and the bar restarts with it. Shown as A0B: one
hit stuns the Earth Pig, a landing grabs it, the throw lands and captures it; "Capture Evil Earth Pig!", "Clear!" and
"Evil Earth Pig Robe acquired!" follow (`scratch/boss/b13l/sheet.jpg`). Off, presents 20-195 from the A0D state
byte-identical to main d548a570, each build run twice (`scratch/boss/id13/`).
Step 5 (A0E) landed 2026-12-08: A0E's row. The Water Pig's shield `+0xBF` rises only inside its own attack (set
and cleared in the attack's mode function `8010F1EC`), so a hit on the shield is retail's: `Weapon_hitShielded`
(`8001E860`) spends the weapon and knocks the pig only for the weapons it lets through (bit 0x400 of its fourth
argument: state 2 mode 2), and a point is lost only on that knock; a landing on the shield hurts Tomba (the contact
keeps retail's shield branch). The stun sends every attack to the idle, so the shield is never up while the pig is stunned. Shown as A0B:
one hit stuns it, a landing grabs it, the throw lands and captures it; "Capture Evil Water Pig!", "Clear!" and
"Evil Water Pig Robe acquired!" follow (`scratch/boss/b14l/sheet.jpg`). Off, presents 20-195 from the A0E state
byte-identical to the A0D build, each build run twice (`scratch/boss/id14/`).
Step 6 (A0F) landed 2026-12-08: A0F's row. Its tick is its own body (`801123F0`) but keeps the battle's modes: 0
decide, 1 burrow (`8010EDF8`), 4 the idle inline with its `+0x40` clock (`80112788`), state 2 the shared
`EvilPig_caught` (`8010FE34`); its bag tick is its own too, and takes the catch `+0x29` in its mode 1 (`8011923C`)
into the shared `PigBag_catch` (`801192C8`). So the row is all it needs. Its state 0 sets 5 throws
(`0x801125F0`), and the fight reads them: with 5 points the marks are 4, 3, 2, 1 and 0, and one hit stuns it at 4
(`scratch/boss/b15q/`). Shown as A0B with throws left set to 1: one hit stuns it, a landing grabs it, the throw
lands and captures it; "Capture the Last Evil Pig!", "Clear!" and its closing scene follow
(`scratch/boss/b15l/sheet.jpg`). Its platforms sit over a void: Tomba falling in restarts the fight as retail does,
the bar with it. Off, presents 20-195 from the A0F state byte-identical to main 963e7d9c, each build run twice
(`scratch/boss/id15/`).
