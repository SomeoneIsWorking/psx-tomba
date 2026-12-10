---
id: 0136
title: The seesaw beam looks detached from its stand
status: wontfix
created: 2026-12-10
---

# 0136 — The seesaw beam looks detached from its stand

User, 2026-12-10, Ally, with a photo of A00's seesaw catapults: the seesaws look misaligned, then the seesaw beam looks
detached from its base.

## Finding

Retail look, not a port divergence. The catapult assembly (`FUN_8012EB54`, nodes `0x800FB858` and `0x800FB960` in
A00) draws its beam beside the stand's post tip and band, with a strip of grass showing between them. The guest GPU's
own render (`renderpath device`, its VRAM) and the port's record picture of the same paused frames match at 4:3, with
steady vertices on and off, at rest (frame 901) and through a tilt (frame 868 and eight frames on). The presented
in-betweens at 16:9 hold the same arrangement. The beam's pivot transform (`NodeXform::propagateParts`, A00
0x8012E8A8) and the egg's tilt follower match the guest's asm.

Evidence (main checkout): `scratch/t2play/seesaw-device-vs-record.png` (device left, record right, through the tilt)
and `scratch/t2play/seesaw-pivot-device-vs-record.png`.
