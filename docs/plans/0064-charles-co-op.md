---
id: 0064
title: Charles co-op (optional mod)
status: in-progress
created: 2026-11-12
---

# 0064 — Charles co-op (optional mod)

User, 2026-11-12: a Tomba! 2 mod where a second player plays Charles alongside Tomba.

Rules from the user (the model is Tails's co-op in Sonic 2: a sidekick who cannot fail):
- Local only: pad 2 drops in and out. No online play.
- Charles cannot leave the screen; the screen edge holds him.
- Charles has no HP and cannot lose any. A hit gives him only the physical reaction (knockback, hurt
  animation).
- A fall (pit or water) puts Charles back beside Tomba, with no penalty.

## Steps

1. **RE Charles.** Find Charles's actor (class, record layout, spawn and despawn), what drives him now
   (script, follow AI or cutscene only) and in which areas and events he exists. Find the player actor's
   input read and the per-frame update both share, so a second pad can drive Charles through the same
   movement and action code Tomba uses, not a host-written position.
2. **Design from the RE.** Write here: which of Charles's moves exist in the game's own code; the camera
   stays Tomba's, and Charles is clamped to the visible edge (the widescreen draw window when wide); where
   the game's hit path applies knockback, so Charles takes the reaction with the damage step skipped; the
   fall trigger that returns him beside Tomba, through the game's own reposition; and drop-in/drop-out on
   the second pad's Start.
3. **Mod.** Pad 2 input reaches Charles's controller through one owner; story scripts that move Charles keep
   priority over pad 2. Guest progression state (flags, inventory, events) is never written by the mod.
4. **Setting.** A saved setting in the config owner, default off, off under oracle comparison. Off is the
   retail path unchanged.

## Design (step 2, 2026-12-08)

From the RE in tomba2-decomp `docs/notes/charles.md`.

- **Tomba's code cannot drive Charles.** Tomba is the block G (0x800E7E80) outside the object lists, his frame tick
  and mode tables address G and its globals directly, and input reaches him only through the pad globals. The two
  skeletons differ (21 blocks/17 parts against 18 blocks/15 parts). Charles therefore runs as the game runs him:
  his own pool node, model and animations, stepped by the actor routines of his A02 handler `FUN_8011C52C`. The mod
  takes the place of his script, and the pad steers him where the script would.
- **The node.** It is spawned from pool 3 into list 0 (the main object walk), as the area's own actors are. Its init
  is `FUN_8011C52C` state 0 without the script: `recordArrayInit` (15 records), type 9, flags 0x40, the collision
  box, `FUN_800416A8(node,-1,0)` (the resident human sequence table 0x80017FE8 and the scene slot 4 poses, both
  resident in every area), `Actor_animSet(0x58)` (here the stand, 2). Each frame it runs state 1: the render flag, `Cull::enqueueQueueA`,
  the step, `animTick`, `NodeXform::buildWithOffset`, and it clears +0x29/+0x2B.
- **Model and template.** No area other than A02 keeps them resident and main RAM has no proven free span, so
  psxport maps a title data window at Expansion Region 1 (`Core::mapTitleData`, guest 0x9F000000), data only:
  never code, never saved. The title fills it from the disc when the setting is on: the model is DAT entry 11
  (located by `TOMBA2.IDX`), the 120-byte record template is A02's at 0x801290E0. The window's base is also the
  node's handler key; no guest code jumps there. A saved state with Charles restores his node, and the window is
  refilled from the disc. Fable was consulted on the choice (the expansion window over a guest-RAM carve-out or a
  host-drawn Charles), as it keeps his own model, animations and the game's actor routines.
- **Moves.** Walk on the d-pad along the camera's axes at Tomba's walk cap (speed row 0), facing by
  `ratan2` as script op 36 sets it, kept on the path by `Collision::snapObjectToTerrain` and on the floor by
  `Collision_floorAt` (0x800489E4). Cross jumps with his freed jump's launch (-0x2800) and gravity (0x380) from
  `FUN_8011C2A0`. Sequences: 0 walk and 2 stand, as the script mover `FUN_8007101C` and its arrival `FUN_800707E0`
  play them; 0x14 jump (his freed jump). 0x58, his A02 init, is his captive pose.
- **Pad 2.** `g_PadBuf2` (0x800BF51A), which `Engine_initSubsystems` registers and nothing reads; the title reports
  two pad ports only while the setting is on. Start on pad 2 drops in and out.
- **Still to design.** The screen-edge hold (the camera stays Tomba's), the knockback without damage through the
  pair pass (byte 0 is 9, which the pair pass skips as a mover), the fall return beside Tomba, and script priority
  where a retail scene spawns his own node.
- **Setting.** `PSXPORT_TOMBA2_CHARLES_COOP`, saved, default off. Off maps no window, spawns no node and reports one
  pad port, so the retail path is unchanged.

## Proof

With two pads, reached through `warp`: pad 2 drops in as Charles, moves and acts with the game's own
animations and drops out. He stops at the screen edge when Tomba walks away, is knocked back by an enemy
with no HP change anywhere, and a pit or water fall puts him beside Tomba. A scripted scene still moves
Charles as retail.
With the setting off, pad 2 does nothing, as retail.
