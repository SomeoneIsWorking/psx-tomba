// game/render/scenery_walk.cpp — SceneryWalk. See scenery_walk.h.
#include "scenery_walk.h"

#include "clipped_ground.h"
#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/session.h"
#include "far_ground.h"
#include "frame/frame_cut.h"
#include "ground_footprint.h"
#include "gte_registers.h"
#include "guest_abi.h"
#include "guest_call.h"
#include "guest_ordering_table.h"
#include "model_packet.h"
#include "overlay_ground_gt3gt4.h"
#include "sway_model_emitter.h"
#include "texture_window.h"
#include "world/tomba_sector.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace tomba::render {
namespace {

constexpr std::uint32_t kSceneCamera = 0x1F8000F8u; // GTE RT11..TRZ, control registers 0-7
constexpr std::uint32_t kStage = FrameCut::kAreaByte + 1u;
constexpr std::uint32_t kLampLit = FrameCut::kAreaByte + 3u; // the area draws its point-lit pair while set
constexpr std::uint32_t kAreaEvents = 0x800BFE56u;

// The emitters of one cell's records (a0 = records, a1 = OT base, a2 = count; the end of the list in v0). The lit and
// scrolled pairs read the counts word's whole halves, the others a byte of each.
struct Pair {
  std::uint32_t gt3;
  std::uint32_t gt4;
  std::uint32_t countMask = 0xFFu;
  // The view depth the pair draws ground to with the draw distance past Far (FarGround).
  std::int32_t reach = FarGround::kWholeReach;
  // The records hold the colours drawn, so ClippedGround can draw the ones a GTE error drops.
  bool plain = false;
};

using Cell = FarGround::Cell;

struct Walk {
  std::string_view image;
  std::uint32_t entry;
  Pair pair{};
  // What the area does before its cells, after the camera loaded; returns the pair. None: `pair`.
  Pair (*begin)(Core *c) = nullptr;
  // What it does after them.
  void (*end)(Core *c) = nullptr;
  bool drawsEmpty = false; // A04 runs `begin` and `end` over an empty list; the others return at once
};

void loadCamera(Core *c, std::uint32_t at) {
  for (std::uint32_t reg = 0; reg < 8u; ++reg) {
    c->gte().writeControl(reg, c->mem_r32(at + (reg * 4u)));
  }
}

void farColour(Core *c, std::uint32_t red, std::uint32_t green, std::uint32_t blue) {
  c->gte().writeControl(psx::gte::kFarRed, red);
  c->gte().writeControl(psx::gte::kFarGreen, green);
  c->gte().writeControl(psx::gte::kFarBlue, blue);
}

// The records an area hides from its second visit on, by its visit count.
void hideFrom(Core *c, std::uint32_t visits) {
  c->mem_w32(kHideWord, visits < 2u ? 0u : 1u);
}

std::int32_t step(Core *c, std::uint32_t at, std::int32_t by) {
  c->mem_w16(at, static_cast<std::uint16_t>(c->mem_r16(at) + by));
  return c->mem_r16s(at);
}

// A tile of a 3 by 3 flipbook of 0x40 texels: the column, and at its end the row.
void stepTile(Core *c, std::uint32_t column, std::uint32_t row) {
  if (step(c, column, 0x40) < 0xC0) {
    return;
  }
  step(c, column, -0xC0);
  if (step(c, row, 0x40) >= 0xC0) {
    step(c, row, -0xC0);
  }
}

Pair beginA01(Core *c) {
  hideFrom(c, c->mem_r8(0x800BF916u));
  const std::int32_t sway = rngOf(c).next() >> 12;
  step(c, SwayModelEmitter::kSwayPhase, 0x20 + sway);
  const auto seed = static_cast<std::uint32_t>(rngOf(c).next());
  c->mem_w32(0x1F800080u, (seed << 16) | static_cast<std::uint32_t>(rngOf(c).next()));
  if (c->mem_r8(kLampLit) != 0u) {
    farColour(c, 0u, 0u, 0u);
    return {.gt3 = 0x801316A8u, .gt4 = 0x80131BB0u, .countMask = 0xFFFFu};
  }
  constexpr std::uint32_t kLavaColumn = 0x801388ECu;
  constexpr std::uint32_t kLavaRow = 0x801388EEu;
  constexpr std::uint32_t kLavaWait = 0x801388F0u;
  if (step(c, kLavaWait, -1) <= 0) {
    if (step(c, kLavaColumn, 0x40) >= 0x100) {
      c->mem_w16(kLavaColumn, 0u);
      c->mem_w16(kLavaRow, static_cast<std::uint16_t>((c->mem_r16(kLavaRow) + 0x40u) & 0x7Fu));
    }
    c->mem_w16(kLavaWait, 3u);
  }
  if ((c->mem_r16(kAreaEvents) & 2u) != 0u) {
    return {.gt3 = 0x80130838u, .gt4 = 0x80130D9Cu, .countMask = 0xFFFFu};
  }
  farColour(c, 0x500u, 0u, 0u);
  return {.gt3 = 0x8012F8D8u, .gt4 = 0x8013000Cu, .countMask = 0xFFFFu};
}

void endA01(Core *c) {
  if (c->mem_r8(kLampLit) == 0u && (c->mem_r16(kAreaEvents) & 2u) == 0u && c->mem_r8(kStage) < 0xFu) {
    psx::cpu::callGuestNow(*c, "SceneryWalk::A01", 0x801311FCu); // LavaFloor
  }
}

Pair beginA03(Core *c) {
  c->mem_w32(0x8011C0E4u, 0u);
  c->mem_w32(0x8011C0E0u, 0u);
  farColour(c, 0u, 0u, 0u);
  // The GT4s fade to black by SZ 11600 and the GT3s never fade: past the table there would be bright pieces on black.
  return {.gt3 = 0x80110094u, .gt4 = 0x80110290u, .reach = FarGround::kTableReach};
}

constexpr std::uint32_t kA04Thawed = 0x10u;

Pair beginA04(Core *c) {
  hideFrom(c, c->mem_r8(0x800BF917u));
  if ((c->mem_r16(kAreaEvents) & kA04Thawed) != 0u) {
    return {.gt3 = 0x801175FCu, .gt4 = 0x801178A0u, .reach = FarGround::kTableReach}; // the guest's own bodies
  }
  farColour(c, 0x800u, 0x800u, 0x800u);
  return {.gt3 = 0x8013F418u, .gt4 = 0x8013F6E4u, .plain = true};
}

void endA04(Core *c) {
  if (c->mem_r8(0x800BF816u) != 0u) {
    return;
  }
  const auto call = [c](std::uint32_t entry) {
    psx::cpu::callGuestNow(*c, "SceneryWalk::A04", entry);
  };
  if (c->mem_r8(kTombaSector) >= 0x2Cu) {
    call(0x80118448u);
    return;
  }
  const bool thawed = (c->mem_r16(kAreaEvents) & kA04Thawed) != 0u;
  if (!thawed) {
    call(0x80117F68u);
  }
  if (c->mem_r16s(0x1F800164u) >= (thawed ? 0x27D9 : 0x2857) && c->mem_r16s(0x1F800162u) >= -0x1C83) {
    call(0x801181E8u);
  }
}

// A05 fogs its records in the first sectors until its event.
bool a05Fogged(Core *c) {
  return c->mem_r8(kLampLit) == 0u && (c->mem_r16(kAreaEvents) & 0x20u) == 0u && c->mem_r8(kTombaSector) < 0xCu;
}

// The guest's own bodies, which drop what the table does.
constexpr Pair kA05Plain{.gt3 = 0x8013484Cu, .gt4 = 0x80134B74u, .reach = FarGround::kTableReach};

Pair beginA05(Core *c) {
  if (c->mem_r8(kLampLit) != 0u) {
    farColour(c, 0u, 0u, 0u);
    return {.gt3 = 0x8013544Cu, .gt4 = 0x8013590Cu, .countMask = 0xFFFFu};
  }
  farColour(c, 0x800u, 0x800u, 0x800u);
  return a05Fogged(c) ? Pair{.gt3 = 0x8013AC90u, .gt4 = 0x8013AF0Cu, .plain = true} : kA05Plain;
}

void endA05(Core *c) {
  if (a05Fogged(c)) {
    psx::cpu::callGuestNow(*c, "SceneryWalk::A05", 0x801351DCu);
  }
}

// The point-lit pair with no far colour while the lamp is lit, else the area's plain one.
template <Pair Lit, Pair Plain> Pair litOrPlain(Core *c) {
  if (c->mem_r8(kLampLit) == 0u) {
    return Plain;
  }
  farColour(c, 0u, 0u, 0u);
  return Lit;
}

Pair beginA06(Core *c) {
  hideFrom(c, c->mem_r8(0x800BF918u));
  return litOrPlain<Pair{0x8013C0D8u, 0x8013C5B4u, 0xFFFFu},
                    Pair{.gt3 = 0x8013BA44u, .gt4 = 0x8013BD40u, .plain = true}>(c);
}

void endA08(Core *c) {
  constexpr std::uint32_t kColumn = 0x80145A6Cu;
  constexpr std::uint32_t kRow = 0x80145A6Du;
  const auto stepByte = [c](std::uint32_t at) {
    const std::uint32_t next = (c->mem_r8(at) + 0x40u) & 0xFFu;
    c->mem_w8(at, static_cast<std::uint8_t>(next < 0xC0u ? next : 0u));
    return next < 0xC0u;
  };
  if (!stepByte(kColumn)) {
    stepByte(kRow);
  }
  c->mem_w16(0x80145A6Eu, static_cast<std::uint16_t>(c->mem_r8(kColumn) | (c->mem_r8(kRow) << 8u)));
}

// A0A's water scroll and its six-frame flipbook, a frame every three draws.
void endA0A(Core *c) {
  constexpr std::uint32_t kScroll = 0x8011BF18u;
  constexpr std::uint32_t kWait = 0x8011BF1Cu;
  constexpr std::uint32_t kFrame = 0x8011BF1Eu;
  constexpr std::uint32_t kFrames = 0x8011BF20u; // {u8 u, v} each
  c->mem_w16(kScroll, static_cast<std::uint16_t>((c->mem_r16(kScroll) - 1u) & 0x3Fu));
  if (step(c, kWait, -1) < 0) {
    if (step(c, kFrame, 1) >= 6) {
      c->mem_w16(kFrame, 0u);
    }
    c->mem_w16(kWait, 3u);
  }
  const std::uint32_t frame = kFrames + (static_cast<std::uint32_t>(c->mem_r16s(kFrame)) * 2u);
  c->mem_w16(0x8011BF14u, static_cast<std::uint16_t>(c->mem_r8(frame) + c->mem_r16(kScroll)));
  c->mem_w16(0x8011BF1Au, c->mem_r8(frame));
  c->mem_w16(0x8011BF16u, c->mem_r8(frame + 1u));
}

void endA0D(Core *c) {
  constexpr std::uint32_t kWavePhase = 0x8011CC68u;
  const auto turn = static_cast<std::uint32_t>(rngOf(c).next() >> 8);
  c->mem_w32(kWavePhase, c->mem_r32(kWavePhase) + 0x1Fu + turn);
}

Pair beginA0E(Core *c) {
  hideFrom(c, c->mem_r32(0x800BF850u));
  return {.gt3 = 0x80113AECu, .gt4 = 0x80113DE0u};
}

void endA0E(Core *c) {
  psx::cpu::callGuestNow(*c, "SceneryWalk::A0E", 0x80114178u); // GradientBackdrop
}

// A0F draws its two scrolled buckets through a texture window each: the window linked after the cells is drawn before
// them, the whole-page one linked before the cells after them.
struct ScrolledTile {
  std::uint32_t column;
  std::uint32_t row;
  std::uint32_t bucket;
};
constexpr std::array kA0FTiles{ScrolledTile{0x80120928u, 0x8012092Au, 0x7FBu},
                               ScrolledTile{0x80120932u, 0x80120934u, 0x7FDu}};

Pair beginA0F(Core *c) {
  const OrderingTable ot = OrderingTable::active(*c);
  for (const ScrolledTile &tile : kA0FTiles) {
    const std::uint32_t packet = PacketPool(*c).allocate(kTextureWindowBytes);
    linkTextureWindow(*c, ot, packet, textureWindow(0u, 0u, 0, 0), tile.bucket);
  }
  return {.gt3 = 0x80114A5Cu, .gt4 = 0x80114E70u};
}

void endA0F(Core *c) {
  const OrderingTable ot = OrderingTable::active(*c);
  for (const ScrolledTile &tile : kA0FTiles) {
    const std::uint32_t packet = PacketPool(*c).allocate(kTextureWindowBytes);
    const std::uint32_t window = textureWindow(c->mem_r16(tile.column), c->mem_r16(tile.row), 0x40, 0x40);
    linkTextureWindow(*c, ot, packet, window, tile.bucket);
  }
  const auto scroll = [c](std::uint32_t at, std::uint32_t by) {
    c->mem_w16(at, static_cast<std::uint16_t>((c->mem_r16(at) - by) & 0x3Fu));
  };
  stepTile(c, kA0FTiles[0].column, kA0FTiles[0].row);
  scroll(0x8012092Eu, 2u);
  scroll(0x80120930u, 0u);
  if ((c->mem_r16(0x1F80017Cu) & 1u) != 0u) {
    stepTile(c, kA0FTiles[1].column, kA0FTiles[1].row);
    scroll(0x80120938u, 1u);
    scroll(0x8012093Au, 0u);
  }
}

// A0K's records are cued by their distance along Tomba's heading, under the camera raised by the arena's own offset.
Pair beginA0K(Core *c) {
  constexpr std::uint32_t kHeading = 0x800E7ED6u;
  constexpr std::uint32_t kAlong = 0x1F8000C0u;
  farColour(c, 0u, 0u, 0u);
  const std::int32_t heading = c->mem_r16s(kHeading);
  c->mem_w16(kAlong, static_cast<std::uint16_t>(-trigOf(c).rcos(heading)));
  c->mem_w16(kAlong + 2u, static_cast<std::uint16_t>(-trigOf(c).rsin(heading)));
  const std::uint32_t raise = static_cast<std::uint32_t>(c->mem_r16s(0x1F800240u));
  constexpr std::uint32_t kTranslationY = 6u;
  c->gte().writeControl(kTranslationY, c->mem_r32(kSceneCamera + (kTranslationY * 4u)) - raise);
  return {.gt3 = 0x80114F1Cu, .gt4 = 0x8011562Cu};
}

constexpr std::array kWalks{
    Walk{.image = "SOP", .entry = 0x80109FE0u, .pair = {.gt3 = 0x801099B4u, .gt4 = 0x80109C80u, .plain = true}},
    Walk{.image = "A00", .entry = OverlayGroundGt3Gt4::kEntityLoop, .pair = {0x8013FB88u, 0x8013FE58u}},
    Walk{.image = "A01", .entry = 0x80132358u, .begin = beginA01, .end = endA01},
    Walk{.image = "A02", .entry = 0x80124CB8u, .pair = {0x801246A4u, 0x8012496Cu}},
    Walk{.image = "A03", .entry = 0x801109D4u, .begin = beginA03},
    Walk{.image = "A04", .entry = 0x801185F0u, .begin = beginA04, .end = endA04, .drawsEmpty = true},
    Walk{.image = "A05", .entry = 0x8013606Cu, .begin = beginA05, .end = endA05},
    Walk{.image = "A06", .entry = 0x8013CD34u, .begin = beginA06},
    Walk{.image = "A07",
         .entry = 0x8012DA14u,
         .begin = litOrPlain<Pair{0x8012CDF4u, 0x8012D2B4u, 0xFFFFu}, Pair{0x8012C7E0u, 0x8012CAA8u}>},
    Walk{.image = "A08",
         .entry = 0x8012A7CCu,
         .begin = litOrPlain<Pair{0x80129BACu, 0x8012A06Cu, 0xFFFFu}, Pair{0x80140FBCu, 0x801411D8u}>,
         .end = endA08},
    Walk{.image = "A0A", .entry = 0x8011024Cu, .pair = {0x8010F97Cu, 0x8010FD74u}, .end = endA0A},
    Walk{.image = "A0B", .entry = 0x80113050u, .pair = {.gt3 = 0x80112A24u, .gt4 = 0x80112CF0u, .plain = true}},
    Walk{.image = "A0C", .entry = 0x80113DB4u, .pair = {.gt3 = 0x80113788u, .gt4 = 0x80113A54u, .plain = true}},
    Walk{.image = "A0D", .entry = 0x80113628u, .pair = {0x80112DE4u, 0x801131B0u}, .end = endA0D},
    Walk{.image = "A0E", .entry = 0x80114320u, .begin = beginA0E, .end = endA0E},
    Walk{.image = "A0F", .entry = 0x80115364u, .begin = beginA0F, .end = endA0F},
    Walk{.image = "A0G", .entry = 0x8010C2A4u, .pair = {.gt3 = 0x8010BC40u, .gt4 = 0x8010BF28u, .plain = true}},
    Walk{.image = "A0H", .entry = 0x8010B5BCu, .pair = {.gt3 = 0x8010AF58u, .gt4 = 0x8010B240u, .plain = true}},
    Walk{.image = "A0I", .entry = 0x8010BA40u, .pair = {.gt3 = 0x8010B3DCu, .gt4 = 0x8010B6C4u, .plain = true}},
    Walk{.image = "A0J", .entry = 0x8010AA20u, .pair = {.gt3 = 0x8010A3ACu, .gt4 = 0x8010A69Cu, .plain = true}},
    Walk{.image = "A0K", .entry = 0x80115F1Cu, .begin = beginA0K},
    Walk{.image = "A0L", .entry = 0x8010B0B8u, .pair = {0x8010AA4Cu, 0x8010AD40u}},
};

void drawRecords(Core *c, const Pair &pair, const Cell &cell, std::uint32_t ot) {
  psx::cpu::callGuestNow(*c, "SceneryWalk", pair.gt3, cell.records, ot, cell.gt3, 0u);
  psx::cpu::callGuestNow(*c, "SceneryWalk", pair.gt4, c->r[2], ot, cell.gt4, 0u);
}

// A00's own pair, called in place: its vertices are this walker's draws, and a cell outside the retail frame shows both
// sides of its faces.
void drawVillageRecords(Core *c, const Cell &cell, std::uint32_t ot) {
  using Village = OverlayGroundGt3Gt4;
  const auto facing = cell.framed ? Village::Facing::Words : Village::Facing::Both;
  c->r[4] = cell.records;
  c->r[5] = ot;
  c->r[6] = cell.gt3;
  Village::leaf(c, false, Village::kA00.gt3, facing);
  c->r[4] = c->r[2];
  c->r[5] = ot;
  c->r[6] = cell.gt4;
  Village::leaf(c, true, Village::kA00.gt4, facing);
}

template <std::size_t I> void draw(Core *c) {
  constexpr const Walk &walk = kWalks.at(I);
  const psx::cpu::PreservedReturnAddress returns(*c);
  const std::uint32_t list = c->r[4];
  const std::uint32_t count = c->mem_r8(list + GroundFootprint::kListCount);
  if (count == 0u && !walk.drawsEmpty) {
    return;
  }
  loadCamera(c, kSceneCamera);
  Pair pair = walk.pair;
  if constexpr (walk.begin != nullptr) {
    pair = walk.begin(c);
  }
  const std::uint32_t ot = OrderingTable::active(*c).base();
  const std::uint32_t map = c->mem_r32(list + GroundFootprint::kListMap);
  const std::span<const GroundFootprint::Listed> held = eng(c).groundFootprint.listed(c, list);
  const auto cells = held.empty() ? count : static_cast<std::uint32_t>(held.size());
  const auto emit = [c, &pair](const Cell &cell, std::uint32_t table) {
    if constexpr (walk.entry == OverlayGroundGt3Gt4::kEntityLoop) {
      drawVillageRecords(c, cell, table);
    } else {
      drawRecords(c, pair, cell, table);
    }
  };
  const bool far = FarGround::wanted() && pair.reach > FarGround::kTableReach;
  FarGround &farGround = sessionOf(c).farGround;
  std::vector<Cell> past;
  for (std::uint32_t n = 0; n < cells; ++n) {
    const std::uint32_t slot = held.empty() ? c->mem_r16(list + GroundFootprint::kListSlots + (n * 2u)) : held[n].slot;
    const std::uint32_t at = map + (slot * 4u);
    const std::uint32_t counts = c->mem_r32(at);
    const Cell cell{.records = at + 4u,
                    .gt3 = counts & 0xFFFFu & pair.countMask,
                    .gt4 = (counts >> 16) & pair.countMask,
                    .framed = held.empty() || held[n].framed};
    const FarGround::Depths depths = FarGround::depthsOf(*c, cell, far);
    if (depths.sorted) {
      ClippedGround &clipped = sessionOf(c).clippedGround;
      clipped.walk(pair.plain);
      emit(cell, ot);
      clipped.walk(false);
    }
    if (depths.past) {
      past.push_back(cell);
    }
  }
  if (!past.empty()) {
    farGround.draw(*c, ot, past, emit);
  }
  if constexpr (walk.end != nullptr) {
    walk.end(c);
  }
}

template <std::size_t... I>
void declareWalks(native::NativeOverrideCatalog &natives, std::index_sequence<I...> /*unused*/) {
  (natives.declareOverlay(kWalks[I].image, kWalks[I].entry, "SceneryWalk::draw", &draw<I>), ...);
}

} // namespace

void SceneryWalk::registerOverrides(native::NativeOverrideCatalog &natives) {
  declareWalks(natives, std::make_index_sequence<kWalks.size()>{});
}

} // namespace tomba::render
