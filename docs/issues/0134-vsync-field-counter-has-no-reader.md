---
id: 0134
title: The libetc field counter 0x800ABDE0 advances once per logic frame, and nothing reads it
status: resolved
created: 2026-12-09
---

# 0134 — The libetc field counter 0x800ABDE0 advances once per logic frame, and nothing reads it

Raised by the movieclock lane (8d6215ed): `FrameDriver::runPass` stores `Timing::vblank` (+1 per logic frame) into
`g_VSyncFieldCount` 0x800ABDE0 through `LibapiIntr::mirrorHostVblank`, and `Engine::frameUpdate` then runs the VBlank
handler `LibapiIntr_runVblankCallbacks` 0x80086288 once per field (+1 each). Gameplay therefore sees it advance by 1
per logic frame instead of 2, and a movie's fields are not added to it. On hardware it advances once per field.

## Readers

Static references on MAIN.EXE (`decomp_pipeline.py --refs 0x800ABDE0`) and a raw scan of MAIN.EXE and every
`BIN/*.BIN` overlay for any `lw/sw/addiu` with the counter's low half, for the literal address, and for `jal VSync`
(`scratch/vsynccount/scan_counter.py`, output `tomba2_scan.txt`):

| site | what |
|---|---|
| `StockVSync` 0x80085900 (3 reads) | libetc `VSync`: `VSync(n<0)` returns the counter; `VSync(n>=0)` waits on it |
| `VSync_waitFieldCount` 0x80085A78 (2 reads) | VSync's wait loop with the `VSync: timeout` message; called only from VSync |
| `LibapiIntr_initVblankCallbacks` 0x80086230 | zeroes it |
| `LibapiIntr_runVblankCallbacks` 0x80086288 | +1 per VBlank |

No overlay touches the counter or calls VSync at all; no data word holds its address. So every reader goes through
`VSync(-1)`, and its 28 call sites in MAIN.EXE are library timeouts only:

- libgpu: `StockLibgpu` 0x800834A0 arms a 240-field deadline, 0x800834D4 checks it; `LoadImage2` 0x800836B8,
  `StoreImage` 0x800837A4, `MoveImage` 0x80083890 arm it inline (no static callers).
- libcd: `CdSync` 0x8008A6EC, `CdReady` 0x8008A96C, `CD_cw` 0x8008AC34, `CdDataSync` 0x8008B4B8 (command timeouts);
  `CdRead` 0x8008C960, `CdRead_sectorCallback` 0x8008C294, `CdRead_retry` 0x8008C5D8, `CdReadBreak` 0x8008C7C0,
  `CdReadSync` 0x8008CAFC (120-field stop wait, 1200-field read timeout, 60-field sector retry).

The game's own frame pass 0x80050B08 calls only `VSync(3)` and `VSync(1)`. No timer, animation step, random seed or
cadence decision reads the counter.

## Verdict: no reader sees the port's value

The port replaces `VSync` with `StockVSync` bound without a query counter (`game/core/entry/runtime.cpp`), so a guest
`VSync(-1)` aborts by name (`VSync negative query ... has no measured libetc field counter`). The movieclock runs
(`scratch/movieclock/{boot4,boot5,skip2}/run.log`) boot through the opening movies into play without it, so
none of the timeout sites runs as guest code (their entry points are native: `StockLibgpu`, `StockLibcd`,
`PlatformHle` completions, `EngineCd`). `VSync_waitFieldCount` is reachable only from the replaced VSync. The
counter's value is unobservable by the game in gameplay and in movies, so the per-frame store is left as it is and
nothing changed. Should a library timeout ever run as guest code, the abort names it, and the fix then is binding
`queryCounter = 0x800ABDE0` with the counter advanced per delivered field.

Names went into `tomba2-decomp` `config/symbols/main.txt`. Evidence: `scratch/vsynccount/` (scan script and outputs,
the decompiled `80085900.c` and `80085A78.c`).
