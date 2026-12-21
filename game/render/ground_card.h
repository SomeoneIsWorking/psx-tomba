// game/render/ground_card.h — GroundCard: a ground GT4 record's cutout art placed in the world, for the solid-object
// models drawn in its place (FenceSlab, LadderModel; plan 0071).
#pragma once

#include "emit_memory.h"
#include "math/vec3.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

class Core;

namespace tomba::render {

class OrderingTable;
class PacketPool;

// A ground GT4 record (tomba2-decomp docs/notes/a00-sea-and-water.md, Ground list slots) and the art its UVs cover.
class GroundCard {
public:
  struct Art {
    std::uint16_t clut = 0;
    std::uint16_t page = 0;
    std::uint8_t u0 = 0; // the art's texel box, inclusive of u1 and v1 as the record's corners name them
    std::uint8_t v0 = 0;
    std::uint8_t u1 = 0;
    std::uint8_t v1 = 0;
    bool operator==(const Art &) const = default;
  };

  GroundCard(const psx::present::EmitMemory &memory, std::uint32_t record);
  [[nodiscard]] static Art artOf(const psx::present::EmitMemory &memory, std::uint32_t record);
  [[nodiscard]] const Art &art() const {
    return art_;
  }
  [[nodiscard]] const math::Vec3 &corner(std::size_t i) const {
    return corners_[i];
  }
  // The world point at texel offset (s, t) from the art's (u0, v0) corner, as the quad's triangles map texels: the
  // corners' UVs need not fill the art's box (the rope ladder's top piece narrows).
  [[nodiscard]] math::Vec3 at(double s, double t) const;
  // World units per texel across the art.
  [[nodiscard]] double texel() const;
  // The card's unit normal, turned toward `viewer`.
  [[nodiscard]] math::Vec3 normalToward(const math::Vec3 &viewer) const;

private:
  // One triangle's affine map from texel offsets to the world.
  struct TexelMap {
    math::Vec3 origin{}; // at texel offset (0, 0)
    math::Vec3 perS{};
    math::Vec3 perT{};
  };
  using Texel = std::array<double, 2>;
  [[nodiscard]] TexelMap mapOf(const std::array<std::size_t, 3> &triangle) const;

  Art art_;
  std::array<math::Vec3, 4> corners_{};
  std::array<Texel, 4> texels_{};  // each corner's offset from (u0, v0)
  std::array<TexelMap, 2> maps_{}; // corners 0 1 2, then 1 2 3
};

// The art's texels, 4-bit through its CLUT: whether each is opaque, rows of `width` by `height`. Re-read from VRAM on
// every call and compared, so a model rebuilds only when the art changes.
class CardTexels {
public:
  // Whether the art's texels or CLUT changed since the last read.
  bool read(Core &core, const GroundCard::Art &art);
  [[nodiscard]] bool opaque(int s, int t) const;
  [[nodiscard]] int width() const {
    return width_;
  }
  [[nodiscard]] int height() const {
    return height_;
  }

private:
  std::vector<std::uint16_t> words_;
  int width_ = 0;
  int height_ = 0;
  int rowWords_ = 0;
  int firstU_ = 0;
};

// The ground draw's eye in world space, from the camera the entity loop loaded.
[[nodiscard]] math::Vec3 groundEye(const psx::present::EmitMemory &memory);

// Four world points through the camera the entity loop loaded; nullopt when one lies behind the screen.
struct ProjectedQuad {
  std::array<psx::gte::ProjectedVertex, 4> vertices{};
  bool valid = false;
};
[[nodiscard]] ProjectedQuad projectGround(psx::cpu::Gte &gte, const std::array<math::Vec3, 4> &points);

// A gouraud textured quad (GP0 0x3C) linked into `bucket` at `pool`; returns the pool past it.
struct CardQuad {
  std::array<psx::gte::ProjectedVertex, 4> vertices{};
  std::array<std::uint32_t, 4> uv{}; // u | v << 8
  std::array<std::uint32_t, 4> rgb{};
  std::uint32_t clut = 0; // the packet's CLUT half, high 16 bits
  std::uint32_t page = 0; // the packet's texpage half, high 16 bits
};
std::uint32_t linkCardQuad(const psx::present::EmitMemory &memory,
                           const OrderingTable &table,
                           const PacketPool &packets,
                           std::uint32_t pool,
                           std::uint32_t bucket,
                           const CardQuad &quad);

} // namespace tomba::render
