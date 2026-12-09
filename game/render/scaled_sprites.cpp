// game/render/scaled_sprites.cpp — ScaledSprites, extent [0x80027A4C, 0x80027CB4). See scaled_sprites.h.
#include "scaled_sprites.h"

#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/mod_settings.h"
#include "entry/session.h"
#include "fx_sprite_publish.h"
#include "gte_registers.h"
#include "guest_ordering_table.h"

namespace tomba::render {
namespace {

constexpr std::uint32_t kPacketWords = 9u;
constexpr std::uint32_t kClut = 0xEu;
constexpr std::uint32_t kTexturePage = 0x16u;
constexpr std::uint8_t kTexturedQuad = 0x2C;

constexpr std::uint32_t kFlipU = 0x2000u;
constexpr std::uint32_t kFlipV = 0x1000u;
constexpr std::uint32_t kClutStep = 0xF00u;

constexpr auto kColour = ScaledSprites::kColour;
constexpr auto kScreen = ScaledSprites::kScreen;
constexpr auto kUv = ScaledSprites::kUv;
constexpr auto kSemi = ScaledSprites::kSemi;
constexpr auto kPageBits = ScaledSprites::kPageBits;
constexpr auto kEnd = ScaledSprites::kEnd;
constexpr auto kEndOfList = ScaledSprites::kEndOfList;

// A corner byte's texel edge pair: `near` one cell in, `far` the cell's last texel; flipped swaps them.
struct Edges {
  std::uint8_t near;
  std::uint8_t far;
};
constexpr std::uint32_t kFlippedFarU = 6u;
constexpr std::uint32_t kFlippedFarV = 7u;
Edges edgesOf(std::uint32_t corner, bool flipped, std::uint32_t flippedFar) {
  const std::uint32_t base = corner & 0xF8u;
  const std::uint32_t cells = (corner & 7u) * 8u;
  const auto first = static_cast<std::uint8_t>(base + 1u);
  return flipped ? Edges{static_cast<std::uint8_t>(base + cells + flippedFar), first}
                 : Edges{first, static_cast<std::uint8_t>(base + cells + 7u)};
}

} // namespace

std::uint32_t ScaledSprites::flags(const psx::present::EmitMemory &memory, std::uint32_t record) {
  return memory.mem_r32(record + 4u) >> 16;
}

ScaledSprites::Texels
ScaledSprites::texels(const psx::present::EmitMemory &memory, std::uint32_t record, std::uint32_t textureClut) {
  const std::uint32_t texel = memory.mem_r32(record + 4u);
  const std::uint32_t flags = texel >> 16;
  const Edges u = edgesOf(texel, (flags & kFlipU) != 0u, kFlippedFarU);
  const Edges v = edgesOf(texel >> 8, (flags & kFlipV) != 0u, kFlippedFarV);
  return {.u = {u.near, u.far, u.near, u.far},
          .v = {v.near, v.near, v.far, v.far},
          .page = static_cast<std::uint16_t>((textureClut >> 16) | ((flags & kPageBits) << 4)),
          .clut = static_cast<std::uint16_t>(textureClut + ((flags & kClutStep) >> 2))};
}

std::array<psx::gte::ProjectedVertex, 4> ScaledSprites::corners(const psx::present::EmitMemory &memory,
                                                                std::uint32_t record) {
  const FxSpritePublish publish{memory};
  const psx::gte::ProjectedVertex anchor = memory.loadVertex(fxpublish::kScreenXY);
  const std::uint32_t offsets = memory.mem_r32(record);
  const auto left = static_cast<std::int8_t>(offsets);
  const auto right = static_cast<std::int8_t>(offsets >> 8);
  const auto top = static_cast<std::int8_t>(offsets >> 16);
  const auto bottom = static_cast<std::int8_t>(offsets >> 24);
  const auto scaleX = static_cast<std::int32_t>(memory.mem_r32(fxpublish::kScaleX));
  const auto scaleY = static_cast<std::int32_t>(memory.mem_r32(fxpublish::kScaleY));
  const std::array<std::int8_t, 4> xs{left, right, left, right};
  const std::array<std::int8_t, 4> ys{top, top, bottom, bottom};
  std::array<psx::gte::ProjectedVertex, 4> placed{};
  for (std::uint32_t corner = 0; corner < 4u; ++corner) {
    placed.at(corner) = publish.scaledCorner(
        {.anchor = anchor, .x = xs.at(corner), .y = ys.at(corner), .scaleX = scaleX, .scaleY = scaleY});
  }
  return placed;
}

std::uint32_t ScaledSprites::stamp(const psx::present::EmitMemory &memory, const Stamp &stamp) {
  Core &core = memory.core();
  core.mem_w32(core.r[29] - 4u, core.r[17]);
  core.mem_w32(core.r[29] - 8u, core.r[16]);
  const PacketPool pool(memory);
  psx::cpu::Gte &gte = memory.core().gte();
  gte.writeData(psx::gte::kIr0, memory.mem_r32(fxpublish::kDepthCue));
  const auto bucket = memory.mem_r32(fxpublish::kOtKey);
  const std::uint32_t first = pool.cursor();
  std::uint32_t packet = first;
  std::uint32_t record = stamp.records;
  std::uint32_t flags = 0;
  do {
    pool.reserve(packet, kPacketBytes);
    flags = ScaledSprites::flags(memory, record);
    const Texels texels = ScaledSprites::texels(memory, record, stamp.textureClut);
    for (std::uint32_t corner = 0; corner < 4u; ++corner) {
      memory.mem_w8(packet + kUv[corner], texels.u[corner]);
      memory.mem_w8(packet + kUv[corner] + 1u, texels.v[corner]);
    }
    const std::uint32_t grey = flags & 0xFFu;
    const std::uint32_t command = kTexturedQuad | ((flags & kSemi) << 1);
    memory.mem_w32(packet + kColour, (command << 24) | (grey << 16) | (grey << 8) | grey);
    gte.writeData(psx::gte::kRgbc, memory.mem_r32(packet + kColour));
    gte.execute(psx::gte::kDpcs);
    memory.mem_w32(packet + kColour, gte.readData(psx::gte::kRgb2));
    memory.mem_w16(packet + kTexturePage, texels.page);
    memory.mem_w16(packet + kClut, texels.clut);
    const std::array<psx::gte::ProjectedVertex, 4> placed = corners(memory, record);
    for (std::uint32_t corner = 0; corner < 4u; ++corner) {
      memory.storeVertex(packet + kScreen[corner], placed.at(corner));
    }
    OrderingTable(memory, stamp.ot).link({.packet = packet, .words = kPacketWords, .bucket = bucket});
    packet += kPacketBytes;
    record += kRecordBytes;
  } while ((flags & kEnd) == 0u);
  pool.setCursor(packet);
  if (ModSettings::betterFire()) {
    sessionOf(&core).betterFire.dressSprites(memory, stamp, first);
  }
  return (flags & kEndOfList) != 0u ? 0u : record;
}

std::uint32_t ScaledSprites::recordCount(const psx::present::EmitMemory &memory, std::uint32_t records) {
  std::uint32_t count = 1;
  while ((flags(memory, records + (count - 1u) * kRecordBytes) & kEnd) == 0u) {
    ++count;
  }
  return count;
}

void ScaledSprites::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declare(kWriter, "ScaledSprites::stamp", [](Core *core) {
    core->r[2] = stamp(
        *core, {.records = core->r[4], .textureClut = core->r[5], .ot = core->mem_r32(OrderingTable::kBasePointer)});
  });
}

} // namespace tomba::render
