// game/render/gem_model.h — GemModel: a gem record drawn as a faceted solid in place of its sprite (plan 0071).
#pragma once

#include <array>
#include <cstdint>
#include <optional>

class Core;

namespace tomba::render {

// RecordList_draw's gem kinds (tomba2-decomp docs/notes/gem-records.md) as a 20-facet cut turning about world vertical,
// each facet a shade of the gem's own CLUT, lit from a light fixed to the view as the sprite art is.
class GemModel {
public:
  using Vec = std::array<double, 3>;
  static constexpr std::uint8_t kFirstKind = 4;
  static constexpr std::uint8_t kLastKind = 10;

  // Whether a record of `kind` is a gem this draws.
  [[nodiscard]] static bool draws(std::uint8_t kind) {
    return kind >= kFirstKind && kind <= kLastKind;
  }
  // Whether `node`'s sprite is a gem: a spawned one (an item actor) carries its kind at +3 and the CLUT
  // BillboardKind_apply set for it.
  [[nodiscard]] static bool isGem(Core &core, std::uint32_t node);
  // The gem on `node`, in place of Render_billboardCompose1's or Render_billboardCompose2's sprite.
  void draw(Core &core, std::uint32_t node);

private:
  struct Face {
    std::array<std::uint8_t, 3> v;
  };
  // A 20-facet cut with a vertex up: two rings of five between the poles.
  struct Cut {
    std::array<Vec, 12> vertices{};
    std::array<Face, 20> faces{};
  };
  static Cut makeCut();

  // The clock's turn; a replay runs ahead of its tick's real draw, so it turns from the last real draw's clock.
  [[nodiscard]] double turnTicks(Core &core);

  Cut cut_ = makeCut();
  std::optional<std::uint16_t> clock_;
};

} // namespace tomba::render
