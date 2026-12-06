---
id: 0120
title: Pig vanishes when the water pump is hit
status: open
created: 2026-12-06
---

# 0120 — Pig vanishes when the water pump is hit

User report on the Ally, 2026-12-06 (the pig is gone; the user: the pig vanishes when the water pump is
hit), `~/.config/tomba2/bug-reports/20261206-111431-what-happened-to-the-pig/` on the Ally (state.bin, repro.pad,
build be5dae86+psxport-123454a3).

In A00 a pig rides the water pump's barrel. After Tomba hits the pump the barrel tips and the pig is gone. The GPU
device render of the reported frame (`psx.png`) lacks the pig too, so the guest never drew it: the defect is in guest
state or a native owner of it, not in the record renderer. Whether retail throws the pig somewhere visible (the pool
on the right already holds one) is the first thing to establish from the decomp.
