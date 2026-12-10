---
id: 0079
title: Downward and diagonal-down attacks (G010, optional mod)
status: done
created: 2026-12-08
---

# 0079 — Downward and diagonal-down attacks (G010, optional mod)

Goal G010 (`docs/project-goals.md`), the user, 2026-12-06: another mod goal: attacking down and
diagonally down.

## What retail does

Read from MAIN.EXE (`decomp_pipeline.py --image-name tomba2`, every body present):

- **The aim.** `FUN_80055E28` (called by the attack modes 5 `FUN_8005C8A0`, 6 `FUN_8005D16C` and 9 `FUN_8005CDF8`
  before they start a swing) packs the held D-pad into Tomba's `G+0x14A`: bit 0 the side he faces, bit 1 set with
  no left or right held, bit 2 (4) up held, bit 3 (8) down held.
- **The weapon.** `FUN_80053670` spawns the weapon object through `FUN_800534B0` (`FUN_8007AB20`, the list at
  `0x800F2738`): Tomba's position, his heading `+0x56`, the kind `+2` = `G+0x176` + 1, its tick from
  `0x800A4480[kind - 1]`, and `+0x46` = `G+0x14A`, the aim.
- **The swing's angle.** The blackjack family (kinds 1-3, tick `FUN_8006AE28`) starts both its ground swing
  (`FUN_8006A384`) and its air swing (`FUN_8006A900`) in `FUN_80069BEC`. That function turns `(+0x46 >> 1) & 3`
  into a pitch `+0x6A`: 2 (up and a side) gives `0xE40`, diagonal up; 3 (up alone) gives `0xC00` (`0xC10` for
  kind 1), straight up; and 0 or 1 give 0, level. It then clears every bit above the side (`+0x46 &= 7`), so down
  (bit 3) never reaches the swing. The flight steps y by `sin(pitch)` and x/z by `cos(pitch)` along the heading
  (`+0x48`/`+0x4C`); a left-facing swing mirrors the pitch (`0x800 - pitch`). It then comes back to Tomba (step 6),
  and on the way the weapon pass (`Arena_weaponPass`, `Weapon_hitActor`) and the hook latch test it as for any swing.
- **Tomba's pose.** `FUN_8005490C` picks the swing pose from `0x800A44D0` (ground) or `0x800A44D8` (air) at
  `(G+0x14A & 6) + G+0xBE`: forward, diagonal-up and up poses. Down (bit 3) is not in the index, so a down swing
  shows the forward pose.
- `0x1F80027C` (0 level, 1 diagonal up, 2 up), which `FUN_80069BEC` also writes, is what the hook latch (mode
  0x19, `FUN_80060C60`) reads to pick its hang. It is not the swing pose.

## The change

One owner, `WeaponSwing` (`game/player/weapon_swing.cpp`), under `ModSettings::downAttacks` (`PSXPORT_TOMBA2_DOWN_ATTACKS`, saved, default off, off in
a comparison run, an Extras row):

1. **Blackjack family.** A native `FUN_80069BEC` runs the original body, then, with the setting on and down held
   without up (`+0x46` bit 3, read before the body clears it), sets the pitch `+0x6A` and the model's `+0x58` to
   `0x400` (straight down, no side held) or `0x1C0` (diagonal down, a side held). The body's helpers
   (`FUN_80069634`, `FUN_80069AE4`, `FUN_80031558`) do not read the pitch, and the hook latch's `0x1F80027C` stays
   0, level. The flight, the hit pass
   and the return are retail's, so what a down swing hits it hits through the game's own tests.
2. **Pose.** The forward pose is the closest of the game's own to a swing below him (no new art). Diagonal down and
   straight down keep it, so `FUN_8005490C` is untouched.
3. **Ground.** On the ground a swing aimed down meets the floor in its first steps (`FUN_80069948`, the flight's
   collision step) and is lost before it reaches anything, so the down rule is for the air only (`G+0x145`, Tomba's
   air state, nonzero). On the ground down with the attack swings level, as retail does.
4. **The other weapons.** The selection `G+0x176` (= `G+0x6C`, the equipped item id that `FUN_8004B4B0` and a
   weapon pickup in `FUN_8004A3D4` write with `0x800BF88C`) picks the kind in `FUN_80053670`: 0-2 the blackjack
   family, 3-5 the boomerang family (kinds 4-6), 6-8 kinds 7-9, 9 kind 11.
   - The boomerang family (tick `FUN_8006BB6C`) starts each throw in `FUN_8006B124`, from its flight
     (`FUN_8006B494`) and its held release (`FUN_8006B9DC`). It reads the aim as `FUN_80069BEC` does: `0xE40`
     diagonal up, `0xC20` up, else level, then `+0x46 &= 7`. Its `+0x58` is the spin, so only the pitch is set:
     `0x3E0` down, `0x1C0` diagonal down.
   - Kind 11 (tick `FUN_80069300`) starts in `FUN_8006923C`, its only caller that tick: `0xE80` diagonal up,
     `0xC00` up. Down `0x400`, diagonal down `0x180`.
   - Kinds 7-9 (tick `FUN_8006C478`) take no aim: their start `FUN_8006BDF0` keeps only the side bit of `+0x46` and
     sets the pitch to `0x400` itself, and the strike (`FUN_8006C0C4`, ground impact `FUN_8006BE88`) reads neither.
     Nothing to change.

   Each down pitch is that start's own up pitch mirrored below level; the air-only rule of step 3 holds for all
   three. `WeaponSwing` owns the three starts with one rule.

## Proof

Hidden runs (`ires=0`, `fps60=1`, sink 3840x2160): in the air above an enemy, down plus attack sends the blackjack
straight down and hits the enemy; down-forward hits one below and ahead; a switch below is struck through the game's own hit test. Off, presents
from the same state are byte-identical to main over two runs per build.

## State (2026-12-08)

Step 1 (the blackjack family) built, with the Extras row "Down attacks" (the Extras pages now hold eight rows). Shown
on Fedora (hidden, unpaced, `ires=0`, fps60, sink 3840x2160) from the A0A arena state, with a jump and the attack
held with down: the weapon object starts at pitch `0x400` and drops about 0x1F0 below Tomba's hand along the game's
own flight, then comes back. Down with a side held starts it at `0x1C0`, below and ahead. With the setting off the
same input swings level (`scratch/boss/dn_sheet.jpg`: on top, off below; `dn_on.out`, `dn_off.out`). Off, the
down-held swing run on main b26d878e's build and on this one gives the same trace and the same presents, two runs
each (`scratch/boss/sw_base_*`, `sw_off_*`), and presents 20-195 from the arena state are byte-identical
(`scratch/boss/id_dn/`).

A down hit on a field enemy: `warp 0/0` (area 0, where input works), Tomba set near the walker `0x800FD220` so
it wakes, a jump, and at the jump's top Tomba set above it. The down swing knocks it on the fourth frame and the
down-forward swing on the sixth; off, the same input swings level over it (`scratch/boss/hit_sheet.jpg`: rows down,
down-forward, off; `e2_on.out`, `e2d_on.out`, `e2_off.out`). That walker could not be the Evil Pig: it burrows
(`EvilPig_dodgeTest`) as soon as Tomba jumps above it within reach.

Step 3: on the ground down with the attack swings level and knocks the walker as an unmodded swing does (`g3_on.out`);
in the air the down swing still starts at `0x400` and knocks it (`a3_on.out`). Off, the ground and air down-held
swings give the same trace and presents over two runs (`g3_off_*`, `a3_off_*`), and the override differential
(`PSXPORT_OVERRIDE_DIFF=0x80069BEC`) finds the native start equal to the original's on each (`g3_diff/`, `a3_diff/`:
1 match, 0 mismatch).

Step 4: with the boomerang equipped (`G+0x6C` and `0x800BF88C` set to 3, as `FUN_8004B4B0` equips it), the same
jump over the walker sends it down at `0x3E0` and knocks the walker on the fourth frame; off, it flies level over it.
With kind 11 (9) the down shot starts at `0x400` and knocks the walker out on the fifth frame. Down-forward starts
the boomerang at `0x1C0` and kind 11 at `0x180`, below and ahead (`scratch/boss/weapons_sheet.jpg`: rows boomerang
down, down-forward, off, then kind 11 the same; `bm_*.out`, `k11*.out`). Off, two runs per weapon give the same
trace, and the override differential over all three starts finds each equal to its original (`bj_diff/`,
`bm_diff/`, `k11_diff/`: 1 match, 0 mismatch each). The presents of two off runs differ only in the spinning gem
pickup, the same way for both weapons, which is the probe's `pshot` landing on a different present, not the swing.

The switch: the Laughing Crying Forest's three stakes (A06 `FUN_801223DC`, object kind `0x1A`; struck, one sinks and
sets its bit in `0x800BF9CB`, and the three open a door). `warp 6/13` sets Tomba down beside the third stake
(`0x800F0E80`); that arrival is saved as a state (`scratch/boss/stake13/`, and `stake13_k11.state` with kind 11 equipped
by `FUN_8004B4B0`'s two writes), and every run below starts from it with no position written. A06's weapon pass
(`FUN_8011065C`) hands a stake to `Weapon_hitActor` with the mask `0x81`, which only the hammer family (kinds 7-9,
mask test `0x7E`/`0x7A`) passes: the blackjack (`0xDE`) and the boomerang (`0xBE`/`0xBC`) refuse on bit 7, and
kind 11 strikes only a target with `0x800`. So the game takes a stake only from the hammer, whose strike already
comes down (`FUN_8006BDF0` sets its pitch to `0x400`). A jump beside the stake and a down attack at its top: the
blackjack and kind 11 come straight down onto the stake's top and strike it, and the game answers with its own
refusal, the spark and the bounce back that a level swing at it from the ground gets; off, the same jump swings
level over it. The hammer from the ground sinks it (`scratch/boss/stake_sheet.jpg`: rows blackjack down, kind 11
down, kind 11 off, hammer; `st_probe.out`, `stk_on.out`, `stk_off.out`, `stw6.out`).
