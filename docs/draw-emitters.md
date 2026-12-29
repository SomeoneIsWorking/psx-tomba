# Tomba! 2 draw emitters

The native GT3/GT4 model emitters and where guest code reaches them. In-betweens replay the draw
(`DrawReplay`, `docs/plans/replay-interpolation.md`). Owners are in `docs/codemap.md`.

| Guest address | Image | Owner | Reached from |
|---|---|---|---|
| 0x8007FDB0 / 0x8008007C | MAIN | `UnlitModelEmitter` gt3 / gt4 | 0x800803DC via 0x8003F698 |
| 0x801316A8 / 0x80131BB0 | A01 | `LitModelEmitter` gt3 / gt4 | scenery walker 0x80132358; 0x80132DC0 via 0x8003F698 |
| 0x80130838 / 0x80130D9C, 0x8012F8D8 / 0x8013000C | A01 | `SwayModelEmitter` sway / scroll, cue pair | scenery walker 0x80132358 |
| 0x801311FC | A01 | `LavaFloor` (44 GT4 cells at the farthest bucket, culled over the draw window) | scenery walker 0x80132358 while 0x800BF871 < 0xF |
| 0x80132690 / 0x801329C4 | A01 | `UnlitModelEmitter` gt3 / gt4 (`kA01Cue`) | 0x80132DC0 via 0x8003F698 |
| 0x8013544C / 0x8013590C | A05 | `LitModelEmitter` gt3 / gt4 | 0x801362CC via 0x8003F698 |
| 0x8013F418 / 0x8013F6E4 | A04 | `FogModelEmitter` gt3 / gt4 (`kA04`) | not traced |
| 0x8013AC90 / 0x8013AF0C | A05 | `FogModelEmitter` gt3 / gt4 (`kA05`: fog bias 0x40, no hide bits) | scenery walker, branch 0x8013623C |
| 0x8013C0D8 / 0x8013C5B4 | A06 | `LitModelEmitter` gt3 / gt4 (`kA06Flags`) | scenery walker 0x8013CD34; 0x8013D568 via 0x8003F698 |
| 0x8013BA44 / 0x8013BD40 | A06 | `UnlitModelEmitter` gt3 / gt4 (`kA06`) | scenery walker 0x8013CD34 |
| 0x8013CF00 / 0x8013D1E4 | A06 | `UnlitModelEmitter` gt3 / gt4 (`kA06Scroll`) | 0x8013D568 via 0x8003F698 |
| 0x8012CDF4 / 0x8012D2B4 | A07 | `LitModelEmitter` gt3 / gt4 | scenery walker 0x8012DA14; drawer 0x8012E1A0 |
| 0x801311D0 / 0x801313A0 | A07 | `OverlayGt3Gt4` gt3 / gt4 (A00's body) | drawer 0x8012E1A0 |
| 0x80112DEC / 0x80112FBC | A0L | `OverlayGt3Gt4` gt3 / gt4 (A00's body) | 0x8010B1B8 (A00's 0x80146478) |
| 0x801246A4 / 0x8012496C, 0x8012C7E0 / 0x8012CAA8 | A02, A07 | `OverlayGroundGt3Gt4` gt3 / gt4 (`kFarthest`) | scenery walkers 0x80124CB8, 0x8012DA14 |
| 0x8010AA4C / 0x8010AD40 | A0L | `OverlayGroundGt3Gt4` gt3 / gt4 (`kA0L`) | scenery walker 0x8010B0B8 |
| 0x80129BAC / 0x8012A06C | A08 | `LitModelEmitter` gt3 / gt4 | scenery walker 0x8012A7CC |
| 0x80140FBC / 0x801411D8 | A08 | `OverlayGt3Gt4` gt3 / gt4 (A00's body plus a UV scroll) | scenery walker 0x8012A7CC |
| 0x801465EC / 0x801467BC | A00 | `OverlayGt3Gt4` gt3 / gt4 | 0x80146478 via 0x8003F698 |
| 0x8013FB88 / 0x8013FE58 | A00 | `OverlayGroundGt3Gt4` gt3 / gt4 | `SceneryWalk` |
| 0x801099B4 / 0x80109C80 | SOP | `UnlitModelEmitter` gt3 / gt4 | `SceneryWalk` |
| 0x80112A24 / 0x80112CF0 | A0B | `UnlitModelEmitter` gt3 / gt4 (SOP's body) | not traced |
| 0x80113788 / 0x80113A54 | A0C | `UnlitModelEmitter` gt3 / gt4 (SOP's body) | not traced |
| 0x801103F4 / 0x80110698 and the same body in A0B-A0F, A0H-A0J | A0A-A0J | `UnlitModelEmitter` gt3 / gt4 (`kFlagged`) | not traced |
| 0x80124DB8 / 0x80125100 | A02 | `UnlitModelEmitter` gt3 / gt4 (`kA02`: the resident body, flagged depth from the SZ registers, a three-word U scroll) | drawer 0x8012555C via 0x8003F708 |
| 0x8010F97C / 0x8010FD74 | A0A | `UnlitModelEmitter` gt3 / gt4 (`kA0a`: depth from the SZ registers, byte UV scroll on flag bits 4 and 8) | not traced |
| 0x80112DE4 / 0x801131B0 | A0D | `UnlitModelEmitter` gt3 / gt4 (`kA0d`: kA0a's body with a flag-4 screen wave of rsin(phase + x*4) >> 10) | drawer 0x80113628 |
| 0x80110094 | A03 | `UnlitModelEmitter` gt3 (`kA03`: SOP's projection, always averaged, its band picked from depth - 0xE9 (`kA03BandBias`), two-sided on flag bit 0); its GT4 is `SubdividedGround` | drawer 0x801109D4 |
| 0x80114A5C / 0x80114E70 | A0F | `UnlitModelEmitter` gt3 / gt4 (`kA0f`: kA0a with the first matching scroll only, each with its own bucket) | not traced |
| 0x80113AEC / 0x80113DE0 | A0E | `UnlitModelEmitter` gt3 / gt4 (`kA0eArena`: SOP's body plus the west-record hide by model x while 0x1F80009C is set) | arena walker 0x80114320 |
| 0x801163E0 / 0x80116708 | A0K | `UnlitModelEmitter` gt3 / gt4 (`kA0kCue`: the flagged copy, each colour cued by the bucket * 2) | drawer 0x80116B14 while 0x800BF871 >= 4 |
| 0x80114F1C / 0x8011562C | A0K | `UnlitModelEmitter` gt3 / gt4 (`kA0kDistance`: A0G's near clamp on every record's farthest SZ, each colour cued by its vertex's distance from 0x1F800160) | drawer 0x80115F1C |
| 0x8010BC40 / 0x8010BF28 (A0G), 0x8010B3DC / 0x8010B6C4 (A0I), 0x8010AF58 / 0x8010B240 (A0H), 0x8010A3AC / 0x8010A69C (A0J) | A0G-A0J | `UnlitModelEmitter` gt3 / gt4 (`kSopNear`, `kSopNearWide`, `kSopNearLifted`) | not traced |
| 0x801175FC / 0x801178A0 | A04 | `UnlitModelEmitter` gt3 / gt4 (`kA04ThawedGt3`, `kA04ThawedGt4`: hides by flag bit 3 while byte 0x1F800207 is 15..17, else by bit 5 while 0x1F80009C is set; the GT3 has no screen cull) | drawer 0x801185F0 while bit 4 of 0x800BFE56 is set, else A04's fogged pair |
| 0x8013484C / 0x80134B74 | A05 | `UnlitModelEmitter` gt3 / gt4 (`kA05Plain`: near clamp, a record sorted by its nearest corner is never drawn, flag bit 2 = 10 buckets nearer) | scenery walker while 0x800E7EAA >= 12 or bit 0x20 of its record's +0x5E6 is set |

The scenery walkers of every area and SOP are `SceneryWalk` (`game/render/scenery_walk.h`, plan 0175).

SOP's effect 0x8010BF54 runs through the new game's narration (1156 calls)
and draws only through `PackedMesh` (0x80027768), which has no screen cull. A01's drawer 0x80132DC0 has no screen test:
every branch calls a native emitter. Never called, so never
owned: A04 0x8013D0F8/0x8013D568 (MODE_TABLE sends area 4 to 0x8013DAFC), A07 0x8012DBB4/0x8012DE60 and A0G
0x8010C3A4/0x8010C664 under its wrapper 0x8010C9B4, which nothing in the decomp references and no area 7 or 16 entry
calls (`PSXPORT_OVERRIDE_DIFF` sampled 0 calls).

Each per-object drawer (A01 0x80132DC0, A05 0x801362CC, A06 0x8013D568, A08 0x8012A9DC, A0K 0x80116B14, 0x80115F1C) calls one GT3/GT4
pair per branch, so one sub-part never carries two lists of a kind (issue 0030).
