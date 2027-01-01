---
id: 0201
title: Tomba! 2 still runs too slowly
status: investigating
created: 2027-01-01
---

# 0201: Tomba! 2 still runs too slowly

The user on 2027-01-01, after v0.5.0 went out: the performance of Tomba! 2 still needs work. No device or place was named.

The user again on 2027-01-01, no device named: the mine has trouble that agents have not managed to pin down. It shows mostly while moving, and only
in some spots. What is seen is the picture rate falling; whether the game also runs slower is not known. Agreed with the user: the pad recording of
the report of 2026-12-31 is replayed with every picture's time logged, and a bot runs along every path of the mine and logs where the rate falls.

How it is worked: the user's play logs and in-game reports (PC, Ally, phone; v0.5.0 and older) say where pictures came late. Then one slow spot
at a time: a small test program shows it, that is made faster, then the next. The weakest device the user plays on comes first, and both the
average cost and single late pictures count. Tomba! 1 and Spyro on the same machine show what Tomba! 2 alone pays for.

## Found and made faster (2027-01-01)

The user's reports from the Ally (2026-12-02) and the PC show presents alternating between short and long; the PC's came from the read-back
(psxport 0348). On the Ally the graphics chip is the limit, not the processor. At 1080p with the user's settings, record draw a present:

| place | before | after |
|---|---|---|
| trolley entrance (1/3), lava | 8.5 ms | 3.2 ms |
| town, start | 7.4 ms | 5.7 ms |
| town, further right | 7.3 ms | 5.3 ms |
| mine, lava | 5.3 ms | 4.1 ms |

- Lava: its noise comes from a texture (psxport plan 0346).
- Clouds: each cloud's shape is worked out once, not in every pixel of sky (psxport `SkyPuffLobes`).
- Tried and dropped: drawing the depth-tested polygons in layers took the town from 1447 to 821 draws, but no time off.

## The mine: closed (2027-01-01)

The user's drops were on the PC, and the only evidence of them is the report of 2026-12-31 (b408908e+psxport-57877f14). Its clip shows presents 8 and 25 ms
apart in turn: the read-back of psxport 0348, fixed in d8a3dbc0 after the report. Hidden, paced runs of today's build show no drops on the PC
or on the Ally. The user closed it on that; it has not been measured in a shown window. A new report reopens it.

- Ally (charging, `balanced`, 1920x1080), nine of the dearest spots, walked right and left: 2,464 pictures, one gap over 20 ms (25.6 ms, sector 19).
- One fault was found in the code and fixed, psxport 0349: a shown window skipped the picture between two game frames too readily
  (`RenderState::dropsInBetween`). It hits a slower device than the Ally: there the old rule would have skipped 1 of 1,232. With a processor half
  as fast as the PC's and a chip that needs 8 to 10 ms a picture it would skip 52 to 91% in sector 19 (the slope, x 11900 z 13200) and 20 to 65%
  in sector 16 (x 14144), and hardly any in sectors 8 and 17.

The PC itself keeps up everywhere in the mine with today's build. The pad recording of the report: 9,865 pictures, 5 gaps over 20 ms besides 3 that were
the script's own screenshots. The bot was in sectors 1 to 25 of 26: 24,444 pictures
more than 3 s after a load, 3 gaps besides the fades of the warps. The report itself was made before the read-back fix (psxport 0348).

Traps of the measurement, each of which made a first run say the opposite:
- A binary built on the Ally and run here finds no pinned SDL and takes the system's, which draws through snapshots. `SDL_GPU device up` must say "read
  in-pass"; otherwise give `LD_LIBRARY_PATH` the pinned library.
- Without the pinned SDL's timestamps `gputime` waits for every submit and builds on the game's thread, so the run is not paced as the player's.
- `Film` starts on a blank card, and a pad recording is refused with another card: set `PSXPORT_CARD` to a copy of the report's.

## Left

- A bug report holds no performance figures, only the times on its clip of the last second. The log has them: `[playcheck] second to logic N:` for
  each second with late or missing pictures, and the area and Tomba's place once a second (`[tomba-frame] frame N: … area= tomba=`).
- Not measured: the phone, and Tomba! 1 and Spyro beside it.
- In paced runs on the Ally single presents still came late: some in the mine, one or two in the town and in 0/0. Their cause is not known.
- The sky is still the town's dearest draw.

Known before: 0105 (cost of the port), 0200 (the mine: chains and the picture memory read-back, fixed in v0.5.0).
