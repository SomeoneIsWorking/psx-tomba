// game/render/open_parts.h — model parts retail left open (plan 0072). A part whose faces all lie on its convex hull
// is closed: each missing hull face is covered by the part's faces behind it, projected onto it. No part draws back
// faces; an open part with no closing rule yet stays as retail drew it.
#pragma once

#include "core.h"
#include "emit_memory.h"
#include "gte_state.h"
#include "guest_ordering_table.h"
#include "model_packet.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace tomba::render {

class OpenParts {
public:
  // `count` records of `shape` from `list`; a model part is one run of triangles then one of quads.
  struct Run {
    const ModelShape *shape;
    std::uint32_t list;
    std::uint32_t count;
  };

  using Point = std::array<std::int16_t, 3>;
  using Vector = std::array<std::int64_t, 3>;
  // `record` with its corners moved onto a missing hull face, wound to face out of the hull.
  struct Cap {
    const ModelShape *shape;
    std::uint32_t record;
    std::array<Point, 4> corners;
    bool swapped; // corners 1 and 2 trade places, and their u, v with them
  };
  enum class Kind : std::uint8_t { Closed, Convex, Open };
  struct Part {
    Kind kind;
    std::span<const Cap> caps;
  };
  // The part made of `runs`. Its caps stay valid until the part's geometry changes.
  [[nodiscard]] Part classify(const psx::present::EmitMemory &memory, std::span<const Run> runs);

  static constexpr std::uint32_t kMaxRecordBytes = 0x2Cu;
  // A cap's record: the source record's bytes with the cap's corners.
  static void capRecord(const psx::present::EmitMemory &memory, const Cap &cap, std::span<std::byte> out);

  // A part's first run, kept until its second run decides about the part: the run and whether the backface test
  // dropped one of its records.
  struct Held {
    Run run;
    bool dropped;
  };
  // Starts holding `run`, dropping whatever was held.
  void hold(const Run &run) {
    held_ = {.run = run, .dropped = false};
    holding_ = true;
  }
  void holdDropped() {
    held_.dropped = true;
  }
  // The held run when `list` continues it, else none; release() ends the hold.
  [[nodiscard]] const Held *heldBefore(std::uint32_t list) const {
    if (!holding_ || held_.run.list + (held_.run.count * held_.run.shape->recordBytes) != list) {
      return nullptr;
    }
    return &held_;
  }
  void release() {
    holding_ = false;
  }

  // A guest range the rerun writes besides its packet.
  struct Scratch {
    std::uint32_t address;
    std::uint32_t bytes;
  };
  // A record's rerun: its packet of `words` body words at `pool`, linked first in its bucket of the OT at `ot` as
  // `site`'s draw. `record`, when given, stands in for the guest's bytes at `recordAt`.
  struct Hosted {
    std::uint32_t ot;
    std::uint32_t pool;
    std::uint32_t words;
    std::uint32_t site;
    std::span<const Scratch> scratch;
    std::uint32_t recordAt = 0;
    std::span<const std::byte> record = {};
  };
  static constexpr std::uint32_t kMaxWords = 12;

  // Runs `rerun(hosted)` over host memory, the GTE kept as it was; the bucket it returns gets the packet. Guest RAM
  // and the guest's OT stay as the guest left them.
  template <typename Rerun>
  static void draw(const psx::present::EmitMemory &memory, const Hosted &record, Rerun rerun) {
    Core &core = memory.core();
    psx::present::HostMemory host;
    host.zero(record.pool, (record.words + 1u) * 4u);
    for (const Scratch &range : record.scratch) {
      host.zero(range.address, range.bytes);
    }
    if (!record.record.empty()) {
      host.provide(record.recordAt, record.record);
    }
    const psx::present::EmitMemory hosted(core, host);
    const GteRawState gte = core.gte().saveRaw();
    const std::optional<std::uint32_t> bucket = rerun(hosted);
    core.gte().restoreRaw(gte);
    if (!bucket) {
      return;
    }
    link(memory, record, hosted, *bucket);
  }

private:
  static void link(const psx::present::EmitMemory &memory,
                   const Hosted &record,
                   const psx::present::EmitMemory &hosted,
                   std::uint32_t bucket);

  struct Face {
    const ModelShape *shape;
    std::uint32_t record;
    std::array<Point, 4> corners;
  };
  struct Plane {
    Vector normal;       // outward
    std::int64_t offset; // normal . p for p on the plane, more outside
  };
  struct Entry {
    std::uint64_t geometry;
    Kind kind;
    std::vector<Cap> caps;
  };
  void readFaces(const psx::present::EmitMemory &memory, std::span<const Run> runs);
  [[nodiscard]] bool hasOpenEdge();
  // Adds the plane through `on` with `normal` when every corner lies on one side of it, facing away from them.
  bool addSupporting(Vector normal, const Point &on);
  // An open part's kind: convex when each face lies on a plane every corner is behind. Leaves the hull planes the
  // faces lie on and those through each open edge in planes_, and each face's plane in facePlane_.
  [[nodiscard]] Kind hullKind();
  void closeHull(std::vector<Cap> &caps) const;

  std::vector<Face> faces_;
  std::vector<std::array<std::uint64_t, 2>> edges_;
  std::vector<Point> points_;
  std::vector<Plane> planes_;
  std::vector<std::size_t> facePlane_;
  std::unordered_map<std::uint64_t, Entry> parts_;
  Held held_{};
  bool holding_ = false;
};

} // namespace tomba::render
