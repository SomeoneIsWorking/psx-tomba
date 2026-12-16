// game/render/scaled_sprites.h — FUN_80027A4C, the scaled-sprite writer the FX sprite emitters stamp through.
// a0 = a list of 8-byte sprite records, a1 = texture page (high half) and CLUT (low half).
#pragma once

#include "emit_memory.h"
#include "projected_vertex.h"

#include <array>
#include <cstdint>

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba::render {

class ScaledSprites {
public:
  static constexpr std::uint32_t kWriter = 0x80027A4Cu;
  static constexpr std::uint32_t kRecordBytes = 8u;
  static constexpr std::uint32_t kPacketBytes = 0x28u;

  struct Stamp {
    std::uint32_t records;
    std::uint32_t textureClut; // a1
    std::uint32_t ot;
    std::uint32_t owner = 0; // the node drawing it, when its emitter names one
  };
  // Word 1's high half: bit 0 semi-transparent, bits 1-2 the page's blend, 0x8000 the frame's last record.
  static constexpr std::uint32_t kSemi = 0x1u;
  static constexpr std::uint32_t kPageBits = 0x6u;
  static constexpr std::uint32_t kAdditive = 0x2u; // kPageBits as B+F
  static constexpr std::uint32_t kEnd = 0xC000u;
  static constexpr std::uint32_t kEndOfFrame = 0x8000u;
  static constexpr std::uint32_t kEndOfList = 0x4000u;
  // Packet byte offsets after the tag: the colour and command, and each corner's vertex and texel words.
  static constexpr std::uint32_t kColour = 4u;
  static constexpr std::array<std::uint32_t, 4> kScreen{8u, 0x10u, 0x18u, 0x20u};
  static constexpr std::array<std::uint32_t, 4> kUv{0xCu, 0x14u, 0x1Cu, 0x24u};
  // What a record samples: each corner's texel, its texture page and CLUT words.
  struct Texels {
    std::array<std::uint8_t, 4> u;
    std::array<std::uint8_t, 4> v;
    std::uint16_t page;
    std::uint16_t clut;
  };
  [[nodiscard]] static std::uint32_t flags(const psx::present::EmitMemory &memory, std::uint32_t record);
  [[nodiscard]] static Texels
  texels(const psx::present::EmitMemory &memory, std::uint32_t record, std::uint32_t textureClut);
  // The record's corners around the published anchor at the published scales.
  [[nodiscard]] static std::array<psx::gte::ProjectedVertex, 4> corners(const psx::present::EmitMemory &memory,
                                                                        std::uint32_t record);
  // The writer over `memory`; over the guest it spills s0 and s1 below sp as the guest body does.
  static std::uint32_t stamp(const psx::present::EmitMemory &memory, const Stamp &stamp);
  // The records `stamp` draws from `records`, through the one carrying an end bit.
  static std::uint32_t recordCount(const psx::present::EmitMemory &memory, std::uint32_t records);

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba::render
