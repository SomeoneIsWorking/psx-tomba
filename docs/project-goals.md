# Project goals

This repository hosts two isolated Tomba ports. They share `psxport`, not a game engine. Factual
coverage belongs in `project-state.md`, migration order in `migration.md`, atomic work in `issues/`,
and placement in `codemap.md`.

## G001 — Playable Tomba! 2 native/dynarec PC port

**Outcome.** Tomba! 2 runs from user-supplied game content as one PC product: readable native C++
owners implement deliberately ported behavior and `psxport` Lightrec dynamically executes every
remaining guest instruction.

**Why it matters.** Full gameplay does not need to be manually rewritten before the authenticated executable/overlay evidence
can leave the product. A runtime dynarec provides complete guest coverage while native ownership grows
at verified subsystem boundaries.

**Success conditions.** A fresh `./run.sh` launch reaches ordinary representative gameplay without a
guest-source emission step; resident and colliding-overlay overrides plus scoped original calls work
through image-aware runtime dispatch; Lightrec executes nonzero blocks and invalidates them correctly;
the gameplay product contains no guest instructions at bodies or interpreter-first gameplay selector;
bounded fallback is reason-counted and below its declared conformance threshold; input, audio, saves,
movies, menus, transitions, timing, and relevant device behavior are
verified against independent evidence on each released host.

**Constraints and non-goals.** Restricted assets remain user supplied. Boot, logos, menus, or isolated
leaf calls do not establish gameplay conformance. The retired guest-source path is not preserved as a second
product, fallback, or permanent oracle. Runtime interpretation is permitted only as `psxport`'s bounded
automatic fallback for translation failure or unavailability, unsafe fetch, or rare unsupported blocks.
Forced interpreter mode is diagnostic-only; fallback-covered execution proves neither gameplay
conformance nor performance.

**Contributing state items.** S001, S002, S003, S007, S014, S015, S016, S017, S018.

## G002 — Tomba! 2 native wide and interpolated presentation

**Outcome.** Tomba! 2 renders from game-owned scene state through its native renderer, supports true
widescreen, and presents correctly interpolated frames between simulation ticks.

**Why it matters.** Native scene ownership is the common prerequisite for a wider view, real depth,
and stable interpolation without reconstructing meaning from GTE, ordering-table, or GP0 output.

**Success conditions.** Every visible layer has an attributed game-state producer; widescreen shows
additional correctly projected content with correct culling and anchored 2D layout; interpolation
uses stable previous/current camera, object, and effect state through the same render path as real
frames; representative real-game runs and controlled independent-oracle legs establish the picture
and cadence through the Lightrec product.

**Constraints and non-goals.** Render code does not write guest memory. Guest packets and GTE output
are diagnostic evidence, never picture inputs. Missing producers remain explicit rather than gaining
a family-wide fallback or renderer special case.

**Contributing state items.** S004, S005, S006.

## G003 — Playable, engine-isolated Tomba! 1 native/dynarec port

**Outcome.** Tomba! runs from user-supplied `SCUS_942.36` content through its own title engine and the
shared `psxport` Lightrec executor.

**Why it matters.** Co-location is organizational convenience only. The title retains its grounded
startup and CD behavior while gaining complete runtime guest coverage without a second guest-source product.

**Success conditions.** The Lightrec product reproduces the recorded 35-field CRT0 boundary, crosses
the current CD/movie frontier, reaches the title screen, accepts input, and passes representative
interactive gameplay; its six engine-neutral native overrides and scoped original calls use complete
image identity; no offline-emitted guest source or interpreter-first gameplay mode exists; bounded
fallback is reason-counted below its declared threshold; no Tomba! 2 guest
address, game source, renderer assumption, or compatibility adapter crosses the title boundary.

**Constraints and non-goals.** Tomba! 1 code lives under `titles/tomba1/`. Its guest-source path is
already removed; measured binary behavior remains as evidence. Tomba! 2 must complete
its migration first. Forced interpreter mode is diagnostic-only, and fallback-covered execution is
not gameplay-conformance or performance evidence.

**Contributing state items.** S008, S009, S010, S012, S018.

## G004 — Tomba! 1 true widescreen without unrelated enhancement modes

**Outcome.** Tomba! 1 supports true widescreen through its own projection, visibility, edge-coverage,
and 2D-layout owners.

**Why it matters.** A wider view is the selected presentation enhancement for this title; unrelated
renderer and cadence systems would add false compatibility paths.

**Success conditions.** The running Lightrec product preserves faithful 4:3 presentation and displays
additional correctly projected world content at wide aspect ratios; visual culling and authored UI
anchors are handled explicitly; the title exposes no interpolation, temporal-history,
title-native-renderer, native-producer, native-depth, 60fps, or native-rendering option.

**Constraints and non-goals.** Widescreen is not host stretching, cropping, or reconstruction from
post-projection data. The shared `psxport` renderer remains the platform presentation owner.

**Contributing state items.** S011, S013.

## G005 — Loading removal

Remove storage latency and loading-only waits from every load the game performs, without changing
unrelated scripted timing or faking completion. Loading runs asynchronously and the product goes
straight to the next real presentation.

Success requires each measured load operation to deliver the same payload and terminal state as
retail while omitting its loading-only presentation. Logo screens accept Start/Cross through the
title's recovered cancellation route (or a purpose-built skip establishing the same lifecycle,
resource, and state invariants). Authored transition cutscenes are presentation, not loading, and
remain. Tomba! 2's area transition is an authored cutscene, not a loading screen: it stays, with a five-second minimum and the same Start/Cross cancellation route.

Faster simulation, bypassed lifecycle callbacks, written phase/timer/scene words, and presentation
tricks that hide a wait are not implementations of this goal. Loading removal is suppressed under
oracle comparison.

Contributing state: S023, S024.

## G006 — Better water

User, 2026-11-13: "[quote removed]". It is
its own setting, separate from the sea-and-sky mod (plan 0061), and replaces every water surface the game
draws. Both go through one water owner: sea and sky decides where water is (the game's own water extended
to cover the backdrop), better water decides how it is drawn, so with both on the sea is the better water.

Draw Tomba! 2's water (rivers, lakes, waterfalls, splashes) with more detail than the original:
finer surface geometry, smooth animation and clean transparency at high internal resolution.

**Success conditions.** The water is a title-owned native render driven by the RE'd state of the
game's own water: surface, flow phase and the objects in it. It moves exactly where the original
water moves. It draws in the original's ordering-table slots, interpolates at 60 fps and fills the
widescreen margins.

**Constraints and non-goals.** No change to collision, swimming or any guest state. No new art
assets. It is a saved setting, off in the faithful mode and under oracle comparison.

## G007 — Better fire

Draw Tomba! 2's fire (torches, burning objects, fire attacks and their particles) with more detail
than the original: smoother flame shapes and gradients, and more particles.

**Success conditions.** The fire is a title-owned native render driven by the RE'd state of each fire
effect: emitter, lifetime and phase. It appears, moves and goes out exactly when the original fire
does. It draws in the original's ordering-table slots, interpolates at 60 fps and fills the
widescreen margins.

**Constraints and non-goals.** No change to damage, hit timing or any guest state. No new art
assets. It is a saved setting, off in the faithful mode and under oracle comparison.
## G008 — Autosave and Continue

Tomba! 2 saves only at its save points. Add an autosave on every area transition: the game's own save routine
writes the current state to an autosave slot of its own, so a manual save is never overwritten, and a small
autosave icon shows while the write runs. When a save exists, the title menu's first option is "Continue",
selected by default, and it loads the newest save, autosave or manual, through the game's own load path; without
a save the menu is unchanged. The rare prompts that ask whether to save are removed and autosave to the same slot instead, since an
autosave there keeps everything the prompt offered; save points stay for manual saves. Tomba! 1 gets the same
once its saving is read.

Success requires every area transition and every save prompt found by RE writing an autosave the retail load accepts, the icon on
screen for each, and "Continue" restoring the newest save's state as the retail load would.



## G009 — Boss fights you fight

User, 2026-12-06: "My another "ultimate" Tomba 2 goal is reworking boss fights where you actually gotta fight the
bosses instead of just grabbing them and throwing them in the bag. We can still keep the throwing but I wanna do it
like, you fight it for a bit (reduce its HP) then it gets stunned then you grab and throw it and instead of having to
aim, it's a guaranteed shot".

Each Tomba! 2 boss gets hit points that Tomba's attacks (blackjack, weapons, jump attacks) wear down. At zero it is
stunned; only then can Tomba grab it, and the throw that follows goes into the bag without aiming. The boss's own
attacks, arena, intro and clear card stay the game's.

**Success conditions.** Every boss is fought this way, with the stun and the guaranteed throw, through the game's own
boss state machines (RE'd in tomba2-decomp), and the fight ends through the game's own clear path. It is a saved
setting; off plays the original fights unchanged.

**Constraints and non-goals.** No new art assets; the HP is shown through the game's own HUD vocabulary. No change to
non-boss enemies.

## G010 — Downward and diagonal attacks

User, 2026-12-06: "[quote removed]".

Tomba can swing his weapon straight down and diagonally down (down-forward), in the air and wherever the game lets
him attack, aimed with the stick or D-pad. The swing hits what is below him through the game's own attack and hit
path, with the game's own swing animation reused at those angles.

**Success conditions.** Downward and diagonal-down swings hit enemies, objects and switches below Tomba exactly as a
forward swing hits what is in front, through the game's own hit tests, for every weapon (RE'd in tomba2-decomp). It
is a saved setting; off leaves attacks as the original.

**Constraints and non-goals.** No new art assets. No change to weapon damage, reach or what a hit does.
