// game/render/far_ground.cpp — FarGround. See far_ground.h.
#include "far_ground.h"

#include "core.h"
#include "emit_memory.h"
#include "entry/mod_settings.h"
#include "gte_registers.h"
#include "model_packet.h"

#include <algorithm>
#include <cstddef>
#include <lucent/log.h>

namespace tomba::render {
namespace {

// AVSZ3's weight puts a triangle at SZ 16400 under the table's end; past this every depth an emitter picks is over it.
constexpr std::int32_t kSortedMargin = 0x40;
constexpr std::uint32_t kTableBytes = OrderingTable::kBucketCount * 4u;
constexpr std::uint32_t kAddress = 0xFFFFFFu; // the pool cursor is kseg0 or physical

// The view depth of a model point under the GTE's camera, as RTPS computes SZ before it saturates.
class ViewDepth {
public:
  explicit ViewDepth(psx::cpu::Gte &gte)
      : x_(static_cast<std::int16_t>(gte.readControl(3))), y_(static_cast<std::int16_t>(gte.readControl(3) >> 16)),
        z_(static_cast<std::int16_t>(gte.readControl(4))), offset_(static_cast<std::int32_t>(gte.readControl(7))) {}

  [[nodiscard]] std::int32_t of(std::int32_t x, std::int32_t y, std::int32_t z) const {
    const std::int64_t turned = (std::int64_t{x_} * x) + (std::int64_t{y_} * y) + (std::int64_t{z_} * z);
    return static_cast<std::int32_t>((turned >> 12) + offset_);
  }

private:
  std::int32_t x_;
  std::int32_t y_;
  std::int32_t z_;
  std::int32_t offset_;
};

} // namespace

bool FarGround::wanted() {
  return ModSettings::drawDistance().percent() > ModSettings::kFarPercent;
}

FarGround::Depths FarGround::depthsOf(Core &core, const Cell &cell, bool far) {
  const ViewDepth view(core.gte());
  Depths depths;
  bool deep = false;
  bool within = false;
  const auto scan = [&](std::uint32_t at, std::uint32_t count, const ModelShape &shape) {
    for (std::uint32_t n = 0; n < count; ++n, at += shape.recordBytes) {
      for (std::size_t corner = 0; corner < static_cast<std::size_t>(shape.cornerCount); ++corner) {
        const ModelCorner &from = shape.corners[corner];
        const std::int32_t depth =
            view.of(core.mem_r16s(at + from.x), core.mem_r16s(at + from.y), core.mem_r16s(at + from.z));
        depths.sorted = depths.sorted || depth < kTableReach + kSortedMargin;
        deep = deep || depth >= kTableReach;
        within = within || depth < kWholeReach;
        if (depths.sorted && (!far || (deep && within))) {
          return true;
        }
      }
    }
    return false;
  };
  if (!scan(cell.records, cell.gt3, kModelGt3)) {
    scan(cell.records + (cell.gt3 * kModelGt3.recordBytes), cell.gt4, kModelGt4);
  }
  depths.past = far && deep && within;
  return depths;
}

void FarGround::take(Core &core, std::uint32_t from, std::uint32_t to) {
  const psx::present::EmitMemory memory(core);
  while (from < to) {
    const std::uint32_t count = core.mem_r32(from) >> 24;
    const std::size_t first = words_.size();
    words_.resize(first + count);
    places_.resize(first + count);
    const std::span words = std::span(words_).subspan(first);
    const std::span places = std::span(places_).subspan(first);
    memory.readWords(from + 4u, words);
    const std::uint32_t site = memory.placeWords(from + 4u, words, words, places);
    double depth = 0.0;
    std::uint32_t corners = 0;
    for (const psx::gte::WordPlace &place : places) {
      if (place) {
        depth += place->z;
        ++corners;
      }
    }
    packets_.push_back({.depth = corners != 0u ? depth / corners : 0.0,
                        .firstWord = static_cast<std::uint32_t>(first),
                        .wordCount = count,
                        .site = site});
    from += (count + 1u) * 4u;
  }
}

void FarGround::draw(Core &core,
                     std::uint32_t ot,
                     std::span<const Cell> cells,
                     const std::function<void(const Cell &, std::uint32_t)> &emit) {
  packets_.clear();
  words_.clear();
  places_.clear();
  PacketPool::makeRoom(core);
  const PacketPool pool(core);
  const std::uint32_t start = pool.cursor();
  // The emitters link each record; the links go to a table of their own at the end of the pool, which
  // nothing walks.
  const std::uint32_t unwalked = PacketPool::kEnd - kTableBytes;
  drawing_ = true;
  for (const Cell &cell : cells) {
    const std::uint32_t most = (cell.gt3 * kModelGt3.packetBytes) + (cell.gt4 * kModelGt4.packetBytes);
    if ((start & kAddress) + most > (unwalked & kAddress)) {
      ++left_;
      continue;
    }
    emit(cell, unwalked);
    take(core, start, pool.cursor());
    pool.setCursor(start);
  }
  drawing_ = false;
  std::ranges::stable_sort(packets_, std::ranges::greater{}, &Packet::depth);
  // The deepest are the ones left out when the host's store is full.
  std::size_t first = 0;
  std::size_t words = words_.size();
  while (first < packets_.size() && !core.hostPackets.fits(packets_.size() - first, words)) {
    words -= packets_[first].wordCount;
    ++first;
  }
  left_ += first;
  const OrderingTable table(core, ot);
  for (std::size_t n = first; n < packets_.size(); ++n) {
    const Packet &packet = packets_[n];
    core.hostPackets.insertAfter(
        core,
        table.slot(OrderingTable::kFarthestBucket),
        table.slot(static_cast<std::uint32_t>(kBucket)),
        {std::span<const std::uint32_t>(words_).subspan(packet.firstWord, packet.wordCount),
         std::span<const psx::gte::WordPlace>(places_).subspan(packet.firstWord, packet.wordCount)},
        packet.site);
  }
  drawn_ += packets_.size() - first;
  lucent::debug("farground", "{} cells, {} records past the table drawn", cells.size(), packets_.size() - first);
}

void FarGround::report() const {
  lucent::info("ground",
               "run-end: {} ground record(s) past the ordering table's depth drawn, {} cell(s) or record(s) left out "
               "for want of room",
               drawn_,
               left_);
}

} // namespace tomba::render
