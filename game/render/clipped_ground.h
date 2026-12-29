// game/render/clipped_ground.h — scenery polygons beside the eye, cut in view space, as host packets.
#pragma once

#include "clipped_water.h"
#include "emit_memory.h"
#include "list_job.h"

#include <array>
#include <cstdint>
#include <optional>

class Core;

namespace tomba::render {

// The part in view of a ground or model record whose projection has a GTE error: a corner beside or behind the eye, for
// which the guest drops the whole record and leaves a hole. Only where the picture is wider than the guest's; 4:3 keeps
// retail's picture (issue 0193, as 0174 for A03). A list whose dropped records would cover Tomba stays dropped: the
// camera is passing through that model, as on the way into the room 8/13.
class ClippedGround {
public:
  // A dropped record placed in view space. Its emitter finishes it as it finishes a record it draws.
  struct Piece {
    ClippedWater::Placed placed;
    std::uint32_t flags = 0;             // the record's flag byte
    std::int32_t bias = 0;               // added to its depth
    std::optional<std::uint32_t> bucket; // in place of its own

    // DPCS: `corner`'s colour toward the GTE's far colour by IR0 = `intensity`.
    static void toFar(Core &core, ClipPoint &corner, std::int32_t intensity);
    // SZ of `corner`: zero behind the eye.
    [[nodiscard]] static std::int32_t depth(const ClipPoint &corner);
    // Every texel coordinate moved, each wrapping in its byte.
    void scroll(std::uint32_t u, std::uint32_t v);
    // `corner` moved on screen by whole native pixels; one behind the eye stays.
    void shift(ClipPoint &corner, std::int32_t x, std::int32_t y) const;
  };

  static void
  drawErrored(const psx::present::EmitMemory &memory, const ListCall &call, std::uint32_t record, bool quad) {
    draw(memory, call, record, quad, [](Piece & /*unused*/) {
      return true;
    });
  }

  // For the emitters models and the ground share: the record one just dropped, when a GTE error dropped it.
  // `finish(piece)` returns false for a record it hides.
  template <typename Finish>
  static void drawDropped(
      const psx::present::EmitMemory &memory, const ListCall &call, std::uint32_t record, bool quad, Finish finish) {
    if (dropped(memory)) {
      draw(memory, call, record, quad, finish);
    }
  }
  // While FarGround draws cells again past the table: the walk before it cut their dropped records.
  void pause(bool paused) {
    paused_ = paused;
  }

private:
  template <typename Finish>
  static void
  draw(const psx::present::EmitMemory &memory, const ListCall &call, std::uint32_t record, bool quad, Finish finish) {
    if (!widened(memory.core())) {
      return;
    }
    Piece piece = pieceOf(memory, record, quad);
    if (finish(piece) && !of(memory).coversPlayer(memory, call, record, quad)) {
      link(memory, call, record, piece);
    }
  }
  static ClippedGround &of(const psx::present::EmitMemory &memory);
  // Whether a dropped record of the list in `call` lies between the eye and Tomba. Judged once per pass over a list.
  bool coversPlayer(const psx::present::EmitMemory &memory, const ListCall &call, std::uint32_t record, bool quad);
  static bool widened(Core &core);
  static bool dropped(const psx::present::EmitMemory &memory);
  static Piece pieceOf(const psx::present::EmitMemory &memory, std::uint32_t record, bool quad);
  static void
  link(const psx::present::EmitMemory &memory, const ListCall &call, std::uint32_t record, const Piece &piece);

  // The pass over a list `covers_` was judged for: its records come in rising order, under one translation.
  struct Pass {
    std::uint32_t list = 0;
    std::array<std::uint32_t, 3> translation{};
    bool operator==(const Pass &) const = default;
  };

  bool paused_ = false;
  bool covers_ = false;
  Pass pass_;
  std::uint32_t lastRecord_ = 0;
};

} // namespace tomba::render
