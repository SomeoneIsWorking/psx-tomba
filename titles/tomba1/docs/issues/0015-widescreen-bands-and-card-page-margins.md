# 0015: every screen had black bands above and below, and the card pages showed pink margins at 16:9

Status: resolved (2026-12-10). Owners: `tomba1::Runtime::displayHeight` (`titles/tomba1/game/core/entry/runtime.h`),
`cardPageShown` (`titles/tomba1/game/render/card_pages.h`) through `PaintedRoomProjection`, psxport 0229.

## Reported
User, 2026-12-10: a Tomba 1 save error (filed on the Ally) and widescreen problems; the report's screen
(`20261210-090352-save-error/screen.png`) shows the Save page with pink margins and black bands top and bottom.

## Survey (16:9, ires=0, fps60, sink 3840x2160, unpaced)
Boot to the title, LOAD of a save into the field, pause, warps 1/0, 2/1, 3/0, 4/0, 2/0 (`scratch/t1fix/survey.sh`), and
the report's pad from boot to the field Save page (`scratch/t1fix/replay.sh`).

| screen | before | after |
|---|---|---|
| every screen | the guest's 224 lines centred in the 240-line window: black rows 0..74 and 2084..2159 | fills rows 3..2155 |
| SCEA card (640x480i) | centred, banded | fits 448 rows, centred, pillarboxed black |
| logo, intro movie, title, title LOAD page | 4:3 pillarboxed black, banded | 4:3 pillarboxed black |
| field Save page (DSPSUB2 from the field) | 4:3 picture in pink (255,206,197) clear-colour margins | pillarboxed black |
| field areas 0, 1, 3, 4 | fill the canvas, HUD at the edges | unchanged, no bands |
| pause menu, "Exit Game?", "Load Game?" | centred at their 4:3 place | unchanged, no bands |
| event dialog (area 3) | at its 4:3 place | unchanged, no bands |
| painted room 2/1, 2/0 | 2/1 pillarboxed, 2/0 map's left edge black (S005) | unchanged, no bands |
| loading card | tiles over the canvas | unchanged, no bands |

## Cause
- Bands: Tomba! 1 displays 224 lines (`MeshChunk::kGuestRows`) but declared no display height, so the presenter fit
  the 240-line window. Tomba! 2 already declares 224. With 224 declared, psxport counted it as rows, which cut the
  480i SCEA card to its top half (psxport 0229).
- Card pages: the page's 320-column background is drawn by fill-spanning buffer columns, so the canvas margins took its
  clear colour. DSPSUB2 (LBA 103092, 0xF000 bytes, `kCardPagesOverlay`) lands in the code slot `0x800E7388` over the
  area's overlays, from the title (game task mode 2) and from the field (mode 1), and leaving the page reloads the
  area, so its residency is the page's.

## Fix
`Runtime::displayHeight` returns 224. `cardPageShown` tests DSPSUB2's residency and `PaintedRoomProjection` gives the
presenter no picture beyond the buffer then, so the page pillarboxes black.

## Shown
Main checkout `psx-tomba/scratch/t1fix/`: `ws_before_sheet.png` and `ws_after_sheet.png` (survey; two after runs agree
except the SCEA fade level at frame 30, which varies run to run, and one pixel in area 4),
`savepage_before_after.png` (field Save page; two after runs identical).
