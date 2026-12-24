// game/render/far_ground.h — the ground an area lists past the ordering table's depth, above the default draw distance.
#pragma once

#include "guest_ordering_table.h"

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

class Core;

namespace tomba::render {

// The table sorts depths under 4096 (SZ 16384); every record emitter drops what lies deeper. A cell wholly deeper is
// left out before its records are projected. With the draw distance above its default the deeper records are drawn
// too, by the same emitters: each record goes into a list of the host's, and the list, sorted by depth, is drawn in the
// farthest sorted bucket before what the guest linked there, the deepest first.
class FarGround {
public:
  // SZ of the first depth the table drops.
  static constexpr std::int32_t kTableReach = 0x4000;
  // SZ the GTE saturates at; a corner there fails its projection.
  static constexpr std::int32_t kWholeReach = 0xFFFF;

  // A ground cell: its records' address, their counts, GT3 records first, then GT4 records, and whether the retail
  // camera frames it (GroundFootprint::Listed).
  struct Cell {
    std::uint32_t records;
    std::uint32_t gt3;
    std::uint32_t gt4;
    bool framed;
  };
  // Which passes a cell takes part in.
  struct Depths {
    bool sorted = false; // a corner lies where the table sorts
    bool past = false;   // a corner lies past it, and one within kWholeReach
  };
  // Under the camera the GTE holds. `past` is looked for only when `far`.
  [[nodiscard]] static Depths depthsOf(Core &core, const Cell &cell, bool far);

  // Whether the draw distance asks for the ground past the table.
  [[nodiscard]] static bool wanted();

  // True while the emitters run for the records past the table: they then take only those, and draw nothing of their
  // own beside them.
  [[nodiscard]] bool drawing() const {
    return drawing_;
  }
  // The bucket a ground emitter links a record of `depth` into: the table's, or while drawing() the farthest sorted
  // one for a record past the table and none for the rest.
  [[nodiscard]] std::int32_t bucketOf(std::int32_t depth, std::int32_t bandBias = 0) const {
    if (!drawing_) {
      return OrderingTable::bucketOf(depth, bandBias);
    }
    return depth >= kTableReach / 4 ? kBucket : OrderingTable::kNoBucket;
  }

  // Draws `cells` into the table at `ot`: `emit(cell, table)` runs the area's emitters over one cell's records,
  // linking into the table it is handed. A cell the packet pool has no room for is left out and counted.
  void draw(Core &core,
            std::uint32_t ot,
            std::span<const Cell> cells,
            const std::function<void(const Cell &, std::uint32_t)> &emit);

  // One run-end line, the counts zero or not.
  void report() const;

private:
  static constexpr std::int32_t kBucket = 0x7FE;

  struct Packet {
    double depth;
    std::uint32_t firstWord;
    std::uint32_t wordCount;
    std::uint32_t site;
  };
  // Takes the packets the pool holds in [from, to) into packets_.
  void take(Core &core, std::uint32_t from, std::uint32_t to);

  bool drawing_ = false;
  std::vector<Packet> packets_;
  std::vector<std::uint32_t> words_;
  std::vector<psx::gte::WordPlace> places_;
  std::uint64_t drawn_ = 0;
  std::uint64_t left_ = 0; // cells or packets with no room
};

} // namespace tomba::render
