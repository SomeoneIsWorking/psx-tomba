// game/render/lava_floor.cpp — A01 FUN_801311FC. See lava_floor.h.
#include "lava_floor.h"

#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "gte_registers.h"
#include "guest_abi.h"
#include "guest_ordering_table.h"
#include "horizontal_visibility_cull.h"
#include "texture_window.h"

#include <array>
#include <cstdint>

namespace tomba::render {
namespace {

constexpr std::uint32_t kEntry = LavaFloor::kEntry;
constexpr GuestFrameSpill kSpills[] = {{31, 0x4C},
                                       {30, 0x48},
                                       {23, 0x44},
                                       {22, 0x40},
                                       {21, 0x3C},
                                       {20, 0x38},
                                       {19, 0x34},
                                       {18, 0x30},
                                       {17, 0x2C},
                                       {16, 0x28}};
constexpr std::uint32_t kFrameBytes = 0x50u;
constexpr std::uint32_t kWindowLocal = 0x10u; // RECT {s16 x, y, w, h} for the texture window
constexpr std::uint32_t kUvLocal = 0x18u;     // uv0|clut, uv1|tpage, uv2

constexpr std::uint32_t kRow = 0x80138ABCu;    // u16, the texture's v, one step a call over 64 rows
constexpr std::uint32_t kColumn = 0x801388ECu; // s16 u and s16 v of the texture window
constexpr std::uint32_t kHomes = LavaFloor::kHomes;
constexpr std::uint32_t kAngles = LavaFloor::kAngles;
constexpr std::uint32_t kVertices = 0x80139094u; // per vertex {s16 x, y, z, pad}
constexpr std::uint32_t kCells = LavaFloor::kCells;
constexpr std::uint32_t kVertexCount = LavaFloor::kVertexCount;
constexpr std::uint32_t kCellCount = LavaFloor::kCellCount;
constexpr std::uint32_t kCellBytes = LavaFloor::kCellBytes;
constexpr std::int32_t kFloorY = LavaFloor::kFloorY;
constexpr std::int32_t kSwayStep = LavaFloor::kSwayStep;

constexpr std::uint32_t kClut = static_cast<std::uint32_t>(LavaFloor::kClutWord) << 16u;
constexpr std::uint32_t kTpage = 0x000C0000u;
constexpr std::uint32_t kTileExtent = 0x3Fu;
constexpr std::uint32_t kWindowSize = 0x40u;
constexpr std::uint32_t kCellWords = 0xCu;
constexpr std::uint32_t kQuadBytes = 0x34u;
constexpr std::uint32_t kShaded = 0x00808080u;
constexpr std::uint32_t kGt4 = 0x3C000000u;

// GT4 packet words: colour n at kColour[n], SXY n at kScreen[n], uv n at kUv[n].
constexpr std::array<std::uint32_t, 4> kColour{0x4u, 0x10u, 0x1Cu, 0x28u};
constexpr std::array<std::uint32_t, 4> kScreen{0x8u, 0x14u, 0x20u, 0x2Cu};
constexpr std::array<std::uint32_t, 4> kUv{0xCu, 0x18u, 0x24u, 0x30u};

void writeWindowLocal(Core *c, std::uint32_t sp, std::array<std::uint16_t, 4> rect) {
  for (std::uint32_t i = 0; i < rect.size(); ++i) {
    c->mem_w16(sp + kWindowLocal + i * 2u, rect[i]);
  }
}

// Each vertex at its home plus its angle's sway; even vertices turn back, odd ones forward, by a random amount.
void swayVertices(Core *c) {
  const Trig &trig = trigOf(c);
  Rng &rng = rngOf(c);
  for (std::uint32_t vertex = 0; vertex < kVertexCount; ++vertex) {
    const std::uint32_t angleAt = kAngles + vertex * 2u;
    const std::uint32_t home = kHomes + vertex * 4u;
    const std::uint32_t out = kVertices + vertex * 8u;
    const std::int32_t angle = c->mem_r16s(angleAt);
    const std::int32_t dx = trig.rcos(angle) >> 4;
    const std::int32_t dz = trig.rsin(angle) >> 4;
    const std::int32_t dy = trig.rcos(angle >> 2) >> 6;
    c->mem_w16(out + 0u, static_cast<std::uint16_t>(c->mem_r16(home + 0u) + dx));
    c->mem_w16(out + 2u, static_cast<std::uint16_t>(dy + kFloorY));
    c->mem_w16(out + 4u, static_cast<std::uint16_t>(c->mem_r16(home + 2u) + dz));
    const std::int32_t turn = rng.next() >> 10;
    const std::int32_t next = (vertex & 1u) != 0 ? angle + kSwayStep + turn : angle - kSwayStep - turn;
    c->mem_w16(angleAt, static_cast<std::uint16_t>(next));
  }
}

void loadVertex(psx::cpu::Gte &gte, Core *c, std::uint32_t index, std::uint32_t slot) {
  const std::uint32_t vertex = kVertices + index * 8u;
  gte.writeData(slot * 2u, c->mem_r32(vertex));
  gte.writeData(slot * 2u + 1u, c->mem_r32(vertex + 4u));
}

} // namespace

void LavaFloor::draw(Core *c) {
  GuestFrame<kFrameBytes, 10> frame(c, kSpills);
  const std::uint32_t sp = c->r[psx::cpu::kSp];
  const psx::present::EmitMemory memory(*c);
  const OrderingTable ot = OrderingTable::active(memory);
  const PacketPool pool(memory);

  const std::uint32_t row = (c->mem_r16(kRow) + 1u) & kTileExtent;
  c->mem_w16(kRow, static_cast<std::uint16_t>(row));
  const auto column = static_cast<std::uint32_t>(c->mem_r16s(kColumn));
  writeWindowLocal(c, sp, {0u, 0u, 0u, 0u});

  std::uint32_t packet = pool.reserve(kTextureWindowBytes);
  linkTextureWindow(memory, ot, packet, textureWindow(0u, 0u, 0, 0), OrderingTable::kFarthestBucket);
  const std::array<std::uint32_t, 4> uvs{(row << 8) | column | kClut,
                                         (row << 8) | (column + kTileExtent) | kTpage,
                                         ((row + kTileExtent) << 8) | column,
                                         ((row + kTileExtent) << 8) | (column + kTileExtent)};
  for (std::uint32_t i = 0; i < 3u; ++i) {
    c->mem_w32(sp + kUvLocal + i * 4u, uvs[i]);
  }
  packet += kTextureWindowBytes;
  pool.setCursor(packet);

  // The walk draws this packet, the last of the group, after the cells: the host floor follows it.
  const bool better = ModSettings::betterLava() && !memory.hosted();
  if (better) {
    sessionOf(c).betterLava.draw(memory, ot, packet - kTextureWindowBytes, BetterLava::angles(memory));
  }
  swayVertices(c);

  const psx::present::ScreenCull visible = horizontal_cull::forDrawWindow(c);
  psx::cpu::Gte &gte = c->gte();
  for (std::uint32_t cell = 0; cell < kCellCount; ++cell) {
    const std::uint32_t record = kCells + cell * kCellBytes;
    pool.reserve(packet, kQuadBytes);
    loadVertex(gte, c, c->mem_r8(record + 0u), 0u);
    loadVertex(gte, c, c->mem_r8(record + 1u), 1u);
    loadVertex(gte, c, c->mem_r8(record + 2u), 2u);
    c->mem_w32(packet + kUv[0], uvs[0]);
    gte.execute(psx::gte::kRtpt);
    c->mem_w32(packet + kUv[1], uvs[1]);
    for (std::uint32_t corner = 0; corner < 3u; ++corner) {
      memory.storeVertex(packet + kScreen[corner], gte.projected(corner));
    }
    loadVertex(gte, c, c->mem_r8(record + 3u), 0u);
    c->mem_w32(packet + kUv[2], uvs[2]);
    gte.execute(psx::gte::kRtps);
    c->mem_w32(packet + kUv[3], uvs[3]);
    memory.storeVertex(packet + kScreen[3], gte.projected(2));

    std::array<std::uint32_t, 4> xs{};
    std::array<std::uint32_t, 4> ys{};
    for (std::uint32_t corner = 0; corner < 4u; ++corner) {
      xs[corner] = c->mem_r16(packet + kScreen[corner]);
      ys[corner] = c->mem_r16(packet + kScreen[corner] + 2u);
    }
    if (!visible.keeps(xs.data(), ys.data(), 4, psx::present::CornerDomain::Packed16)) {
      continue;
    }
    const std::uint32_t shade = c->mem_r8(record + 4u);
    c->mem_w32(packet + kColour[3], (shade & 1u) != 0 ? kShaded : 0u);
    c->mem_w32(packet + kColour[2], (shade & 2u) != 0 ? kShaded : 0u);
    c->mem_w32(packet + kColour[1], (shade & 4u) != 0 ? kShaded : 0u);
    c->mem_w32(packet + kColour[0], kGt4 | ((shade & 8u) != 0 ? kShaded : 0u));
    ot.link({.packet = packet, .words = kCellWords, .bucket = OrderingTable::kFarthestBucket});
    if (better) {
      c->hostPackets.replace(*c, ot.root(), packet, std::array<std::uint32_t, kCellWords>{});
    }
    packet += kQuadBytes;
  }

  const std::uint16_t windowX = c->mem_r16(kColumn);
  const std::uint16_t windowY = c->mem_r16(kColumn + 2u);
  writeWindowLocal(c, sp, {windowX, windowY, kWindowSize, kWindowSize});
  pool.setCursor(packet);
  pool.reserve(packet, kTextureWindowBytes);
  linkTextureWindow(
      memory, ot, packet, textureWindow(windowX, windowY, kWindowSize, kWindowSize), OrderingTable::kFarthestBucket);
  pool.setCursor(packet + kTextureWindowBytes);
}

void LavaFloor::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declareOverlay("A01", kEntry, "LavaFloor::draw", &LavaFloor::draw, psx::cpu::NativeReturn::Void);
}

} // namespace tomba::render
