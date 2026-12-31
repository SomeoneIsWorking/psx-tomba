---
id: "0197"
title: Arabic text in Tomba! 2
status: in-progress
created: 2026-12-31
---

# 0197: Arabic text in Tomba! 2

A player asks for the game in Arabic (GitHub issue 3, 2026-12-31). The same player opened pull request 1 on 2026-12-12, by its title a way to run
a fan translation. GitHub closed it on 2026-12-16, in the same second as the force push that rewrote this repository's history; it was not turned
down.

- Decided by the user on 2026-12-31: preferably a mod made by its authors, so the port does not carry the translation's licence. It waits for mod
  support (psxport plan 0329). The 8 commits are not reworked onto a branch until the author has answered.
- Answered on the pull request on 2026-12-31 with the points below, asking for abodora's terms, whether a mod suits them, and whether they
  can test with the patched disc.
- Answered on issue 3 on 2026-12-31: closed by itself, not reviewed yet, the answer comes on the pull request. Nothing was promised.
- The author's answer, 2026-12-31: abodora welcomes any use of the translation (as iOS4all reports it; no written licence), and yes to
  a mod. Whether they can test was not answered directly. They go on with their own version of the port meanwhile. So this waits only
  for mod support (psxport 0329).
- Permission, in abodora's own words on the pull request on 2026-12-31: the translation may be used for the port as long as
  proper credit is given. So the terms are settled: a mod with it names abodora, in its own credits and in the README.
- iOS4all, 2026-12-31: will test the mod with the patched disc on a Steam Deck once mod support is ready.

- Decided by the user on 2026-12-31: mod support is the next big piece and this is its first real mod. It works with any player's disc and
  brings its voices; its authors make it with the port's `--make-mod` from the original and their changed disc. The port recognises
  no patched disc. Step 1 of psxport 0329 has what it needs: the disc's own right-to-left letters (`letters.json`, `"font": "disc"`),
  the port's texts by name, natives left out where the guest function is changed, sign sizes before projection.

## The pull request, read on 2026-12-31

Read only: not built, not run, and the Arabic disc is not here. GitHub's page shows one commit of 11 lines, because the
rewrite left the branch no history in common with `main`. The whole change is the comparison `db0fd39b1...450d67ed2`:
8 commits, 23 files, +888 -18.

It recognises a disc the player has patched with the translation (the SHA-256 of its `MAIN.EXE`), draws that disc's
right-to-left text, and lets a picture pack give smoother letters. It holds no translated game files, opens no
connection and starts no program. Other discs keep today's paths, by the `arabic_patch::active()` checks.

To settle before it could go in:

- 8 of its files no longer apply: `identity.cpp`, `runtime.cpp`, `crop_layers.*`, `hud_gauge_emitter.cpp`,
  `text_label.cpp`, `guest_ui_draws.cpp`, `text_fonts.h`.
- `scaleSign` writes the sign's packet corners again after projection. A plain store drops a vertex's exact place
  (psxport `docs/presentation.md`), so an enlarged sign loses its sub-pixel place and depth. Scale before projection.
- 14 of its 15 port strings name menu rows that have left the game's menu; only "Drop out Charles" is still drawn there.
  The item tab's own help (`items_tab.cpp`) has no Arabic and would come out in the wrong letters.
- The translation also changes the overlays SOP, DEMO, CRD, A03, A05 and A08, where the port has 35 overrides keyed by
  overlay name and address. The pull request turns off one (the narration). Whether the others fit the changed code
  needs the patched disc.
- `gActive` is one flag for the process; it belongs to the session.
- The smooth letters need psxport changes that are not in the pull request.
- Quick saves between the Arabic and the original disc are not handled in it.
