# Tomba Engine — Tomba! and Tomba! 2

This repository contains two isolated PlayStation-to-PC ports:

- **Tomba! 2: The Evil Swine Return** (`SCUS_944.54`) is the active title.
- **Tomba!** (`SCUS_942.36`) follows after Tomba! 2 completes its execution migration.

## Screenshots

Tomba! 2 running in this port at 16:9, captured from the product.

![Interpolation comparison at half speed: the original 30 fps beside the interpolated 60 fps](docs/media/interpolation-comparison.webp)

The attract demo's village at half speed: the original (left) changes every other frame; the interpolated side
(right) changes every frame, halfway between.

![Widescreen comparison: the original 4:3 picture beside the 16:9 picture](docs/media/widescreen-comparison.png)

The same frame at 4:3 and 16:9: the widened view draws the catapult and the tower the original leaves out.

| | |
|---|---|
| ![Tomba launched over the seaside village](docs/media/seaside-village.png) | ![Tomba beside his hut in the village](docs/media/village-start.png) |
| ![Tomba in the rain-soaked Water Temple](docs/media/water-temple.png) | ![A boss on the snow garden's ice peak](docs/media/snow-garden.png) |

The intended product is a native/interpreter hybrid. Readable C++ subsystems and native overrides own
deliberately ported behavior; every remaining guest instruction runs on the shared `psxport` per-`Core`
interpreter (`GuestExecutor`), read straight from the user's authenticated game image. The gameplay
binary contains no offline-emitted guest source, and there is no recompiler, fallback tier or engine
selector.

The repository is at the break-first migration gate described in
[`docs/migration.md`](docs/migration.md). Both offline guest-source products and their emission tooling are
already removed and must not be recreated. Tomba! 2 must prove resident and colliding-overlay native
override/original-call dispatch on the interpreter, regain its recorded free-roam frontier, and pass
representative interactive gameplay. Tomba! 1 follows with its recorded 35-field CRT0 and
CD/movie/title frontier.

> You must supply disc images you legally own. No game executable, disc image, or copyrighted game
> asset is included or distributed.

## Product boundaries

The two titles share only the generic PSX framework:

- root `game/` is the Tomba! 2 engine;
- `titles/tomba1/game/` is the separate Tomba! 1 engine;
- `external/psxport/` owns guest execution, PSX hardware/services, runtime image generations,
  native-override dispatch, scoped original calls, invalidation, and independent test infrastructure;
- title code owns executable identity, native game behavior, rendering policy, and enhancements.

Tomba! 2 retains its native scene renderer, true-widescreen target, and interpolated presentation.
Tomba! 1 intentionally targets widescreen only; it must not acquire Tomba! 2's native renderer,
producer, depth, temporal-history, interpolation, or 60fps configuration surfaces.

## Migration checkpoints

For Tomba! 2, the first shipping discriminator uses one resident override and a numeric address reused
by two overlays. Existing binary evidence identifies `0x801113B4` in both A03 and A0B with different
entry shapes. The runtime must select by complete image generation plus address, execute the matching
native owner normally, and execute the correct original guest body on the interpreter for a scoped
original call. A wrong-image negative must prove that neither an override nor a dispatch decision leaks
across the overlay change.

The next checkpoint regains the previously observed title-to-free-roam path with the title-owned frame
transaction and fatal guest-VSync boundary at `0x80085900`. Boot, a logo, or an isolated leaf does not
qualify the migration. Completion requires a bounded representative gameplay scenario covering input,
guest state, timing/interrupts, relevant devices, native reachability, and host performance against
independent evidence. The generated path is already absent, so none of these checks can fall back to it.

Tomba! 1 then reproduces its 35/35 CRT0 boundary on the interpreter and continues across its current
movie/CD frontier. Important preserved facts include public/internal `CdSync` at `0x800648C8` and
`0x80065470`, the fatal guest-VSync call with return address `0x800654A4`, DMA callback registration at
`0x80067E84` for callback `0x80066D80`, and prior progress beyond LBA 58739. Title-screen input and
representative gameplay remain unverified.

## Building

There are no unit tests or gates. Build with `CC=clang CXX=clang++ uv run --frozen python
external/psxport/tools/port/consumer_build.py --build build/agent --target tomba2_port`.
Representative gameplay and image-qualified override verification remain open.

## Intended fresh-install contract

Once the migration gate lands, `./run.sh` remains the slim locked launcher. With documented native
dependencies, `uv`, a supported C/C++ compiler, and a user-supplied disc, zero arguments select the
native/interpreter product, started through psxport's product host: one process and one window, with an
in-window picker over Tomba! 1 and Tomba! 2 (`tomba2_port` with an executable argument runs that title
directly). There is no separate Tomba! 1 binary or launcher. The launcher never emits guest source or
invokes product tests.

The launcher takes no disc. Each title's disc comes from its own key (`PSXPORT_TOMBA1_DISC`,
`PSXPORT_TOMBA2_DISC`) in the environment or `.env`, then `PSXPORT_DISC`, then a repository-root CHD.
The product host extracts each catalogued executable from its disc and validates its identity before
publishing it under `scratch/bin/<slug>/`; a title whose disc is absent gets no picker panel.

## Documentation map

- [`docs/project-goals.md`](docs/project-goals.md): durable product outcomes
- [`docs/project-state.md`](docs/project-state.md): complete capability state and current focus
- [`docs/migration.md`](docs/migration.md): execution migration order and deletion gates
- [`external/tomba2-decomp/docs/re-frontier.md`](external/tomba2-decomp/docs/re-frontier.md): Tomba! 2's ordered
  ground-truth chain, in its decomp repository with the symbol map and RE notes
- [`docs/codemap.md`](docs/codemap.md): subsystem ownership and placement
- [`docs/features.md`](docs/features.md): where each title joins psxport's feature hops
- [`docs/guest-addresses.md`](docs/guest-addresses.md): Tomba! 2 guest function to native owner
- [`docs/draw-emitters.md`](docs/draw-emitters.md): Tomba! 2's native model emitters and their callers
- [`external/tomba1-decomp`](external/tomba1-decomp): Tomba! 1's decomp repository, our fork of the fully matched [Tombi-Decomp](https://github.com/afsenovilla/Tombi-Decomp) (MIT); our names, RE chain and prior art under its `config/scus94236/psx-tomba/` and `docs/psx-tomba/`

Open defects live in [`docs/issues/`](docs/issues/). New analysis starts from the executable, the
overlays, and independent runtime observation.

Built with AI assistance (Claude and other LLMs).

## Credits

The settings menu's lettering is [Itim](https://github.com/google/fonts/tree/main/ofl/itim) by Cadson Demak and
[Boogaloo](https://github.com/google/fonts/tree/main/ofl/boogaloo) by John Vargas Beltrán, both under the SIL Open Font
License 1.1 (`assets/menu/*-OFL.txt`). Its frame, feather and arrows are drawn by `tools/art/menu_frame.py`.
