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

## Left

- Not measured: the phone, and Tomba! 1 and Spyro beside it.
- In paced runs on the Ally single presents still came late: some in the mine, one or two in the town and in 0/0. Their cause is not known.
- The sky is still the town's dearest draw.

Known before: 0105 (cost of the port), 0200 (the mine: chains and the picture memory read-back, fixed in v0.5.0).
