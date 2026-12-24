// game/render/overlay_gt3gt4.h — PC-native bodies for the overlay model GT3/GT4 packet emitters:
// the A00 cluster (FUN_80146478/801465EC/801467BC) and A08's plain pair (FUN_80140FBC/801411D8). See
// overlay_gt3gt4.cpp for the RE trace and wiring rationale.
//
// A08's pair is A00's body plus a texture scroll: a record whose flag byte has bit 2 set gets the s16 at
// 0x80145A6E added to its packet's UV halfwords. Writes the guest's own GTE, OT and GP0 packet state
// 1:1 with the guest MIPS.
#pragma once

#include "emit_memory.h"
#include "far_ground.h"
#include "list_job.h"
#include "open_parts.h"

#include <cstdint>
#include <optional>

struct Core;
class Game;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace psx::present {
class ScreenCull;
}

namespace tomba {

class OverlayGt3Gt4 {
public:
  // No texture scroll (A00).
  static constexpr std::uint32_t kNoScroll = 0u;
  // A08's scroll offset, s16.
  static constexpr std::uint32_t kA08Scroll = 0x80145A6Eu;

  // FUN_80146478(block=a0, ot_base=a1) -> first byte past the block's records, in v0.
  // The FIELD SUBMITTER's block dispatcher and the busiest single substrate-dispatch target in the
  // game (127,275 typed runtime address dispatch hits over 6000 frames of the seesaw-weight replay, 4x the runner-up).
  static void submitBlock(Core *c);

  // A leaf's texture scroll word, and the guest entries a part's caps are attributed to.
  struct Leaf {
    std::uint32_t uvScroll;
    std::uint32_t site;
    std::uint32_t gt3Site;
  };
  // (rec=a0, ot_base=a1, count=a2) -> the address past the list, in v0. A part is a GT3 run then the GT4 run after
  // it; the GT4 leaf closes the part when it is open (OpenParts, plan 0072).
  static std::uint32_t emitGt3(const psx::present::EmitMemory &memory,
                               const tomba::render::ListCall &call,
                               const Leaf &leaf,
                               const psx::present::ScreenCull &visible);
  static std::uint32_t emitGt4(const psx::present::EmitMemory &memory,
                               const tomba::render::ListCall &call,
                               const Leaf &leaf,
                               const psx::present::ScreenCull &visible);

  // All addresses go into the ONE process-global registry via tomba::native::declareOverlayOverride, which
  // also lands the shared thunk in that overlay's image-qualified runtime dispatcher table, so direct
  // guest calls are intercepted alongside typed runtime address dispatch ones. The A00 leaves are reached
  // by direct call from this cluster's own dispatcher and from a tail-shared copy of the same call sequence
  // folded into FUN_80147FC4; A08's from the scenery walker FUN_8012A7CC.
  static void registerOverrides(native::NativeOverrideCatalog &natives);

private:
  // A record's packet at `pool`: the bucket it links into, none when a gate drops it; `facedAway` when only the
  // backface test did.
  struct Emitted {
    std::optional<std::uint32_t> bucket;
    bool facedAway = false;
  };
  struct RecordCall {
    std::uint32_t rec;
    std::uint32_t pool;
    std::uint32_t uvScroll;
  };
  static Emitted
  gt3Record(const psx::present::EmitMemory &memory, const RecordCall &record, const psx::present::ScreenCull &visible);
  // The GT3 gates after RTPT over `triangle`: the guest's GTE, or a host triangle (HostRecord).
  template <typename Triangle>
  static Emitted gt3Gates(const Triangle &triangle,
                          std::uint32_t flagbyte,
                          const psx::present::ScreenCull &visible,
                          const tomba::render::FarGround &farGround);
  static Emitted gt4Record(const psx::present::EmitMemory &memory, const RecordCall &record);
  // A GT4 run and the GT3 run held before it; classified once.
  struct Part {
    const tomba::render::ListCall &call;
    const tomba::render::OpenParts::Held *held;
    mutable std::optional<tomba::render::OpenParts::Part> shape;
  };
  static const tomba::render::OpenParts::Part &partShape(const psx::present::EmitMemory &memory, const Part &part);
  // Once a face of the part faced away: a convex part's caps.
  static void closePart(const psx::present::EmitMemory &memory,
                        const Part &part,
                        const Leaf &leaf,
                        const psx::present::ScreenCull &visible,
                        std::uint32_t pool);
};

} // namespace tomba
