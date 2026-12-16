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
- **Moves.** Walk on the d-pad along the camera's axes at his own script speed, facing by `ratan2` as script op 36
  sets it, kept on the path by `Collision::snapObjectToTerrain` and on the floor by `Collision_floorAt` (0x800489E4).
  His A01 script (0x80135C48, handler `FUN_8011A27C`) walks him with op 36 at speed byte 0x10 (16 units a frame) on
  sequence 8 and stands him on 2 when he arrives; Tomba's speed table is not his. Cross jumps as Tomba does, on 0x14:
  Tomba's launch, gravity and early-release brake (`Airborne`, issue 0138). He stands with his origin 0x80 (+0x84) above
  the floor, as Tomba stands G+0x84 above it. 0x58, his A02 init, is his captive pose.
- **Pad 2.** `g_PadBuf2` (0x800BF51A), which `Engine_initSubsystems` registers and nothing reads; the title reports
  two pad ports only while the setting is on. Start on pad 2 drops in and out. A restored state that holds his node
  counts as joined.
- **Screen edge.** The camera stays Tomba's. After the camera driver `FUN_8006EC44` has built the frame's view
  (`Engine::cameraFrame`, which the GAME image's area machines reach through their own `jal`), he is projected
  through the scene camera (0x1F8000F8, its translation at +0x14) and the GTE's H, OFX and OFY and moved along the
  camera's right axis until his hitbox (+0x80, 0xAA) is inside the draw window (`wide_window::drawWindow`, the wide
  canvas when wide). A step longer than his hitbox, or an origin still outside the window on either axis or in front
  of the eye, puts him beside Tomba (issue 0140). At an edge, and whenever an object's push-out puts his node back,
  his run meets a wall: G2+0x5F takes the side he is held from along his run with bit 2, as
  `ActorTomba_settleStep`'s wall probe writes it, so Tomba's run brakes into it and starts away from it at once. G2's
  step clears its wall answer as `FUN_8002288C` clears G's at the head of Tomba's frame (issue 0141).
- **Camera pull-back.** The eye's distance is the negated s16 0x1F8000EE: `FUN_8006E464` places the eye target at that
  radius round the scene centre and eases the eye half way each frame, and A02, A07 and A0K's camera modes read it too.
  The areas' camera events write it as absolute values (A00 0x8010D1FC: -0x514, -0x3E8, -0x7CE, -0x6A4) and the
  scenes copy it into their own cameras outside the driver. While Charles runs, the driver sees it grown by a pull
  that keeps his origin within 0.8 of the view's half extents at his depth, at most a third of the area's distance,
  eased an eighth of the way (at most 24 units) a frame; after the driver the area's value is back unless the area
  wrote one of its own. The view moves only through the eye and target words the 60 fps view track blends.
- **Collisions.** `FUN_8011C52C` writes byte 0 = 9, and the pair pass (`FUN_80112C0C`) skips a mover with bit 3 set,
  so he runs as 1 with kind (+2) 0: the area's solid objects push him out (cylinders, ramps, bridges) and stand him on
  top (+0x29), and the kind-3 hurt switch never applies. No path writes his vitality; he has none. Enemies' contact
  walks test against G only, so no enemy knocks him back.
- **Falls.** A water or death floor under him (`Collision_floorAt`'s attribute 0x1F8001A6, `0x8000` with type 0x100,
  0x200 or 0x700) or a fall with no floor that reaches Tomba's fall cap (0x3E00) puts him beside Tomba. So does an area
  or entry change (0x800BF870/871) and a spawn: both hitboxes apart along the camera's right axis on the side Tomba
  faces away from, else the other side, else behind or ahead of Tomba where the camera looks along the path; then the
  terrain snap. While a load has no scene camera the placement waits for his next step.
- **Where he runs.** `Charles::frame` runs at the head of `ObjectList::walkAll`, the walk that steps his node. The
  field run calls it natively; the GAME image's own area machines (`0x80107230`, `0x8010766C`, `0x80107790`, run by
  areas 2, 3, 7 and 20 through the next-machine table `0x80108F60`) call the guest walks `FUN_8007A904` and
  `FUN_8007B04C`, which are bound to `ObjectList::walkAll` and `TransitionState3::walkOnce`. Those areas have no
  sector runs (Tomba's sector `G+0x2A` is 0, `*0x1F8001C8` is not a table): there he moves in X/Z on Tomba's floor
  height, with no terrain snap, floor query or falls. Walls there are the area overlay's own: Tomba's walk modes in
  those overlays (`FUN_8010D6B4` in A02) push his position out of the overlay's wall faces through
  `FUN_801258A4` (A02), `FUN_8012EE08` (A07, skipped while he stands on an object) or `FUN_8011778C` (A0K), with the
  probe (0, G+0x62, 0) at 0x1F8000C0. Charles runs through the same call after each step, with Tomba's probe height;
  A03 has no such call (Tomba rides there).
- **Arrival.** On an area or entry change he comes in where Tomba came in: the entry's record (`AreaEntries`, as
  `FUN_800783DC` reads it) or the saved position and sector a card load or save point spawned Tomba at. The spot
  is Tomba's until he has walked off it by both hitboxes (the contact push would otherwise put Charles beside him
  wherever that is), so the spawn waits for that.
- **Story scenes.** A01 `FUN_8011A27C`, A02 `FUN_8011C52C` (spawned by `FUN_8011C94C` as class 3 type 9, kind 1, from
  the scene owner `FUN_80119E68`), A05 `FUN_80113D24` and A06 `FUN_80127C28` are his scene nodes. While the area's own
  Charles is in any object list, the mod's node is removed; it comes back beside Tomba when the scene's node is gone.
  A05's stands in the room behind the door with key 7: the room swap spawns that room's list (`FUN_80111B48`, list
  `0x8013BEB4`), whose Charles record (kind 0x13) is taken while event byte 0x800BF91C is 0xFF and 0x800BF91D is not.
- **Setting.** `PSXPORT_TOMBA2_CHARLES_COOP`, saved, default off. Off maps no window, spawns no node and reports one
  pad port, so the retail path is unchanged.

## Design: Charles plays as Tomba does (2026-12-16)

Fable was consulted on running Tomba's tick for a second G through a swap against a native Charles move set over the
game's routines. Chosen: neither. Tomba's movement code is `a0`-relative: `ActorTomba_frameTick` 0x8005950C hands G
in `a0` to the mode table `FUN_80058918`, and its modes (walk, run, jump and the airborne family 0x800574E0,
0x80057C08, 0x80056C00, 0x80055F48, climb `FUN_80062A30`, `Tomba_waterLanding` 0x800665F4, the floor step 0x800541F4,
`Tomba_surfaceMode` 0x800532A0) address the actor they are given. What is hardwired to G is the world's view of
Tomba: the interaction and pickup walks, the bite start `Tomba_biteStart` 0x8001FDB4, the weapon hits
`Weapon_hitActor` 0x8001DC9C, the camera (G+0x2C is its master position), the suit word, the reward spawners and the
enemies' contact walks. A swap would make all of those act on Charles as Tomba, item pickups and events included,
which the mod may not write; a native move set would be a second copy of thousands of lines of mode code.

- **A second block, G2.** A 0x184-byte Tomba-shaped block is Charles's logic body, run by the game's own mode table:
  each step of his node puts controller 2 in the pad words (`g_PadCurrent` 0x800ECF54, `g_PadPressed` 0x800E7E68,
  in `Pad_sample`'s form), calls the turn bias `FUN_80055C9C(G2, facing)` and `FUN_80058918(G2)` (not the whole
  frame tick: its case 1 also commits area exits through 0x80053FDC and builds Tomba's draw), puts Tomba's pad back
  and copies G2's position and facing to the node. The node keeps his model, records and everything drawn; G2 is
  never drawn.
- **Where G2 lives.** In the title data window after his model and template: no node pool holds 0x184 bytes, and the
  window is never saved, so a restored state re-seeds G2 from his node (his node's position no longer being G2's
  is the sign). G2's part records (+0xC0, 17 pointers) point at stand-in records in the window, so the pose writes
  of Tomba's animation step (`FUN_80076904`, `FUN_80054790`) land there and never on Tomba's.
- **His look.** G2 keeps Tomba's sequence ids and timing (the modes wait on `Animation_stepFramed` 0x80076D68). The
  ids index the resident human table 0x80017FE8, which both characters play from their own poses (stand 2, walk 8,
  jump 0x14, attack 0x10, skid 0x6E), so each step selects G2's id (+0x46) on his node (`Actor_animSelect`) as it is.
  Tomba's poses are never shown.
- **What G2 may do.** Modes run only while they act on G2 alone: the area overlays' and the scenes' modes (0x18,
  0x1A, 0x1D, 0x29.., the event starts that write 0x800BF80E and the cutscene cue `0x1F800137`) and the hazard
  group (G+4 = 2, `FUN_80067CA4`, which reaches `Tomba_damage`) are never entered: G2 stands instead, and his falls
  keep the return beside Tomba. Globals the modes write besides G2 (0x1F800166, 0x1F800190 and the other scratchpad
  words found in step 0) are kept as Tomba left them.
- **Steps**, each working and committed:
  0. The write set, measured 2026-12-16 in a hidden run: scratchpad temporaries (0x1F800088..8C, C0..C5, 16C..1A9,
     1BC..1C5, 1E0..1ED, 212), the sound queue 0x800BE2B0, effect nodes and the node pool's free head and count
     (0x800E8098, 0x800E7E7C: his dust spawns, so these are never put back), the grounded flag 0x800BF81E, and with
     Square the weapon list 0x800F2738 and Tomba's weapon pool 0x80100690. Kept as Tomba left them: 0x1F80016C,
     0x1F80019C, 0x1F800210, 0x800BF81C.
  1. Ground and air through `FUN_80058918(G2)`: built 2026-12-16 (`CharlesBody`, `game/player/charles_body.h`). Stand,
     walk, run, skid, jump and land with his own poses. Pad 2 reaches G2 as the d-pad and Cross only (Square reaches
     Tomba's weapon select). The floor test `Tomba_groundCheck` 0x8005444C returns early on a set +0x29, so G2's +0x29
     is his node's each step. Water and death floors (Tomba's drowning lives in the frame tick, not the modes) and any
     mode leaving the walk family return him beside Tomba. Areas 2, 3, 7 and 20 keep the walk. Setting off: town and
     area 2 presents 60/120/180/240 identical across two runs and to the base build.
  2. A thrown projectile of his own: built 2026-12-16. Square throws the game's kind-11 shot (the bananas the user
     asked about have no object in Tomba 2; this is the game's own thrown weapon): `FUN_800534B0(G2, 0, 0, 11)` spawns
     it on the weapon list 0x800F2738 from G2, and Tomba's aim packer `FUN_80055E28` runs on G2 with pad 2 in place, so
     it flies the side he faces, and up or diagonally up with the d-pad as Tomba's does. Its first two ticks
     (`FUN_8006923C`, `FUN_8006B020` through `FUN_80051614`) read Tomba's hand record G+0xC0 part 7 (0x800E7F40); they
     run at the throw with that pointer on Charles's hand record, which his node's records share the layout of. The
     area's weapon pass then tests it as any shot (A00's `func_80113700` over queue A, `jtbl_801093C8` by target kind)
     and the game answers a hit as for Tomba's (a drum in A00 took it). One kind-11 shot at a time (0x1F800251).
     Tomba's inventory, selection (G+0x176) and weapon pool are not touched.
     The passes test every queue-A node, Charles too: retail's Charles is +0 = 9 (bit 3 sends a hit to
     `Weapon_hitShielded`), ours is 1, so a weapon knocked his node into state 2 and froze him. He now shrugs a knock
     off (state 2 goes back to running), and his own shot starts just past the sum of both hit radii (+0x80) on its
     side, else the pass spends it on him. Setting off: town and area 2 presents identical to the base build (one
     town run whose hidden window went idle captured other presents and is not counted).
  3. Grab, carry and throw an enemy (Tomba's bite): built 2026-12-16. In Tomba 2 the bite is the grab: an enemy
     touched from above with the apex latch set (+0x144 = 1) goes to `Tomba_biteStart` 0x8001FDB4 through the
     resident contact `ActorTomba_type7Interact` 0x800235A0, and modes 3 and 0x10 (hold, carry, the throw that turns
     the enemy into a weapon-list shot, `FUN_800537B8`) are `a0`-relative. Each step runs that contact on G2 over the
     movers (queue A) of the kind the area's own Tomba walk sends to it, A00 kind 7 and A04 kind 0x27, with G2's
     vitality zeroed so the damage branch never runs. `Tomba_biteStart` writes G: a native override takes the call
     made from Charles's pass and runs both of its branches (grab, and the bounce off an enemy he lands on) on G2; any
     other call goes to the guest. The native `type7Interact` had dropped `a0` and run the contact on G; it now takes
     its actor as the guest does. Charles shows his attack swing (0x10) for the throw poses, else his stand, walk or
     jump. A seed (he is placed beside Tomba) drops a held enemy through `FUN_80053D90`. Other areas' enemies answer
     Tomba through their overlays' own handlers, which also start events, so Charles touches no enemy there.
  4. Climb: two different things. Tomba's modes 10 and 11 are the junction turns (`Tomba_junctionTurn` 0x800559F4,
     tomba2-decomp `collision-sectors.md`): up or down on a junction cell walks him onto the linked sector. They run
     on G2 with the junction word 0x1F80018E and its headings 0x1F800194/6 his own, so he never acts on what Tomba
     faces (Tomba's interaction walks set the same word for doors and signs). Built 2026-12-16: in the town, up on
     sector 1's cells 22-23 takes him into the back (mode 10, z 3968 to 4160) as it takes Tomba. The climbs on vines,
     poles and ropes (`Tomba_climbStep` 0x80062A30, G+0x158) start inside each area overlay's collider walk, the same
     walk that opens doors, collects items and starts events for G, so they stay Tomba's; Charles jumps instead
     (`ActorTargeting::tryAcquireTarget` is the door, talk and sign targeting, not the climbable acquisition).
  5. Swim: built 2026-12-16. A water floor under him runs the area's own swim start on G2
     (`WaterEntry::startSwim`, the dispatch `Tomba_waterLanding` uses: A00, A06, A08, A0E), and mode 0x1D, the
     overlay's swim, runs on G2 in those areas only, with the surface it bobs at (0x1F80019E) his own. He swims when
     the area would let Tomba swim (A06 needs its flag; Tomba's suit is not asked, since the mod gives him no
     inventory); elsewhere, or out of view, he is back beside Tomba as before.

  Setting off after steps 3-5: town and area 2 presents 60/120/180/240 identical across two runs and to the base build.
  Held at the screen edge, he could not turn back from it: fixed 2026-12-16 (issue 0141).

## Next (user, 2026-12-16, after playing it on the Ally)

- **Charles plays as Tomba does.** The user would like him to have Tomba's moves (climb, grab, bite, swim,
  weapons), not only the walk and jump he has now. He keeps his own model and animations; he does not take
  Tomba's poses. The design above found that Tomba's code addresses G directly, so this needs its own design:
  running Tomba's movement and actions for a second G, with Charles's own animations shown for each move. Where
  Tomba's whole set is out of reach, Charles still gets similar actions of his own.
- **Weapons.** The user asked whether he could throw things, bananas for example.
- **Camera.** When the two move apart, the camera pulls back a little, never far, so Charles is always in view.
  Built 2026-12-16 (Camera pull-back above).
- **Bug: he does not come back into view.** Once Charles is outside the camera, nothing brings him back. He must
  always be inside the view; the screen-edge hold above does not cover every case. Fixed 2026-12-16 (issue 0140).

## Proof

With two pads, reached through `warp`: pad 2 drops in as Charles, moves and acts with the game's own
animations and drops out. He stops at the screen edge when Tomba walks away, is knocked back by an enemy
with no HP change anywhere, and a pit or water fall puts him beside Tomba. A scripted scene still moves
Charles as retail.
With the setting off, pad 2 does nothing, as retail.

Shown 2026-12-08 on the final build (`ires=0`, `fps60=1`, sink 3840x2160, unpaced): in the town he joins beside
Tomba, walks on 8, and the screen edge holds him on both sides; a state saved with him loads with him in it;
over the town's water (entry 8) he walks off the ledge, lands on the water floor and is back beside Tomba; through
`door 1 0` he arrives with Tomba in area 1 and is pushed out by the burning log there; he spawns in areas 5 and 6.
With the setting off, presents 60/120/180/240 from the town state match origin/main over two runs of each.
Then, with the GAME image's area machines bound: through `warp 2/0` he arrives at area 2's entry and walks on pad
2, and through `door 1 0` he appears on area 1's entry ledge once Tomba has walked off it. The story-scene yield is
shown in A05 by the debug options alone (`warp 5/0`, `flag set -152 255`, `flag set -151 0`, `room 7`): the room
swap spawns A05's own Charles, the mod's node is gone for as long as that node exists (the scene's walk,
`TransitionState3::walkOnce`, removes it too) and returns beside Tomba after. With the setting off, presents
60/120/180/240 from the town state and from area 2 entry 0 match origin/main over two runs of each.
Pull-back shown 2026-12-16 in the town state (hidden, unpaced): with Tomba walking right and Charles held at the left
edge, his view depth grows from 1639 to 2050 (the area's distance is 1750, the most it may grow 583) in steps of 8 to
10 units a frame, and when he walks back to Tomba it returns to 1791 and on toward the area's own.
Walls in area 2 shown the same way: walked into the wall beside the door, he stops and slides along it as Tomba does.
Grab, junction turn and swim shown 2026-12-16 (hidden, unpaced, ires 0, fps60, sink 3840x2160). Grab: with A00's
flyer (kind 7) placed under his jump by a debug write, G2 took mode 3 with it as target and it went to its held state;
Cross threw it (mode 3 substates 4 to 7, the enemy became the weapon-list shot 0x80100690 and its node went), he showed
his swing and went back to standing; Tomba's hold stayed 0. Junction: up on the town's cells 22-23 took him into the
back (mode 10, sector 2). Swim: at `warp 0/8` (the waterfall cave pool) with Tomba given the swim bit by a debug write,
both walked off the ledge and G2 swam in mode 0x1D, bobbing with Tomba at the surface.
Still open: every scene node of his is in a room's list (A01 room 2, A02 room 7, A05 room 7, A06 room 8; tomba2-decomp
`charles.md`). The A05 room swap requested through `room 7` shows the swap's black screen while his node exists
(issue 0128); A01's room 2 is its entry 4, where a warp spawns the scene's actors (with `flag set 70 20`) but leaves
Tomba held where the trolley ride hands him over, so its scene never starts. No shared path sends an enemy's contact
to anyone but Tomba, so an enemy hit has none to him.
