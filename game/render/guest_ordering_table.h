// game/render/guest_ordering_table.h — the guest's ordering table and packet pool, as its render code uses them.
//
// Every guest render leaf takes a packet from the bump pool whose cursor lives at 0x800BF544, and links
// it into a bucket of the OT whose base the frame driver publishes at 0x800ED8C8. The link is libgpu's
// AddPrim, inlined: the packet's tag takes the bucket's old head with its word count in the top byte,
// and the bucket's head becomes the packet. Depths reach a bucket through one log-scale compression.
#pragma once

#include "emit_memory.h"

#include <algorithm>
#include <cstdint>
#include <span>

namespace tomba::render {

class OrderingTable {
public:
  // Guest word holding the active OT base.
  static constexpr std::uint32_t kBasePointer = 0x800ED8C8u;
  // Guest code addresses kBasePointer as this page - 10040, with the page held in a register.
  static constexpr std::uint32_t kBasePointerPage = 0x800F0000u;
  static constexpr std::uint32_t kBucketCount = 0x800u;
  static constexpr std::int32_t kNearestBucket = 4;
  static constexpr std::int32_t kFarthestBucket = 0x7FF;
  static constexpr std::int32_t kNoBucket = -1;

  // The OT the frame driver published.
  static OrderingTable active(const psx::present::EmitMemory &memory);
  // An OT whose base a caller handed over in a register.
  OrderingTable(const psx::present::EmitMemory &memory, std::uint32_t base);

  std::uint32_t base() const {
    return mBase;
  }
  std::uint32_t slot(std::uint32_t bucket) const {
    return mBase + bucket * 4u;
  }
  // Where the walk of this table starts, as HostPackets names the table. A drawer may be handed the published OT some
  // buckets in (cmdListDispatch's cmd+0x3F), whose own last slot is past the walk's start.
  std::uint32_t root() const;
  // `bucket`'s slot for a host packet: never past root(), where nothing is walked.
  std::uint32_t hostSlot(std::uint32_t bucket) const {
    return std::min(slot(bucket), root());
  }
  std::uint32_t head(std::uint32_t bucket) const;
  void setHead(std::uint32_t bucket, std::uint32_t packet) const;

  struct LinkArgs {
    std::uint32_t packet;
    std::uint32_t words;
    std::uint32_t bucket;
  };
  // AddPrim: returns the tag word written to the packet.
  std::uint32_t link(const LinkArgs &args) const;
  struct ChainToHeadArgs {
    std::uint32_t lastPacket;
    std::uint32_t bucket;
  };
  // Points a packet chain's last tag at the bucket's head, keeping that tag's word count.
  void chainToHead(const ChainToHeadArgs &args) const;

  // The log-scale depth compression: bits above 10 of depth - bandBias pick a band that both shifts and offsets
  // the depth.
  static constexpr std::int32_t compressDepth(std::int32_t depth, std::int32_t bandBias = 0) {
    const std::int32_t band = (depth - bandBias) >> 10;
    return (depth >> (band & 31)) + band * 0x200;
  }
  // compressDepth, kNoBucket outside [kNearestBucket, kFarthestBucket].
  static constexpr std::int32_t bucketOf(std::int32_t depth, std::int32_t bandBias = 0) {
    const std::int32_t bucket = compressDepth(depth, bandBias);
    return inDepthRange(bucket) ? bucket : kNoBucket;
  }
  // A blended record's depth: the farthest or nearest of its SZ FIFO values, quartered.
  static constexpr std::int32_t extremeDepth(bool farthest, std::span<const std::int32_t> depths) {
    return (farthest ? std::ranges::max(depths) : std::ranges::min(depths)) >> 2;
  }
  // [kNearestBucket, kFarthestBucket], the gate most leaves apply.
  static constexpr bool inDepthRange(std::int32_t bucket) {
    return static_cast<std::uint32_t>(bucket) - static_cast<std::uint32_t>(kNearestBucket) <
           static_cast<std::uint32_t>(kFarthestBucket - kNearestBucket + 1);
  }
  // (kNearestBucket, kFarthestBucket): the A00 field GT3/GT4 leaves drop both end buckets too.
  static constexpr bool inDepthRangeExclusive(std::int32_t bucket) {
    return bucket > kNearestBucket && bucket < kFarthestBucket;
  }

private:
  psx::present::EmitMemory mMemory;
  std::uint32_t mBase;
};

static_assert(OrderingTable::kBasePointerPage - 10040u == OrderingTable::kBasePointer);

// A03's GT3 0x80110094 and the leaves of 0x8010F1A0 and 0x8010F968 pick the band from depth - 0xE9.
inline constexpr std::int32_t kA03BandBias = 0xE9;

class PacketPool {
public:
  // Guest word holding the pool's next free byte.
  static constexpr std::uint32_t kCursor = 0x800BF544u;
  // Guest code addresses kCursor as this page - 2748, with the page held in a register.
  static constexpr std::uint32_t kCursorPage = 0x800C0000u;
  // The two parity pools, kStride bytes each from kBase.
  static constexpr std::uint32_t kBase = 0x800BFE68u;
  static constexpr std::uint32_t kStride = 0x14000u;
  // One past both pools; the port's pass draws into either (FrameDriver).
  static constexpr std::uint32_t kEnd = kBase + 2u * kStride;
  // Guest word holding the cursor the previous pass ended at.
  static constexpr std::uint32_t kLastCursor = 0x800BF4F4u;

  explicit PacketPool(const psx::present::EmitMemory &memory);

  std::uint32_t cursor() const;
  void setCursor(std::uint32_t address) const;
  // Between two draws: once the pass holds kHandOver bytes, its packets go to the host's store at their place in the
  // published OT (HostPackets::takeOver) and the pool starts over. A long view at 16:9 fills both pools (issue 0188).
  static void makeRoom(Core &core);
  static constexpr std::uint32_t kHandOver = 0x18000u;
  // `packet`; aborts first when `bytes` written from it would pass kEnd.
  std::uint32_t reserve(std::uint32_t packet, std::uint32_t bytes) const;
  // The packet at the cursor, reserved for `bytes`.
  std::uint32_t reserve(std::uint32_t bytes) const;
  // Reserves `bytes` at the cursor, bumps the cursor past them and returns the packet it pointed at.
  std::uint32_t allocate(std::uint32_t bytes) const;
  // The room A04's snow FUN_8013AD90 leaves before the pool end for the draws after it.
  static constexpr std::uint32_t kReserve = 0x8000u;
  // True while the cursor sits more than kReserve bytes before kEnd. The guest's test is against the end of
  // its parity's pool; every pass here fills both pools from kBase (issue 0192).
  bool hasRoom() const;
  // True while `bytes` written from `packet` end kReserve bytes or more before kEnd.
  bool fits(std::uint32_t packet, std::uint32_t bytes) const;

private:
  psx::present::EmitMemory mMemory;
};

static_assert(PacketPool::kCursorPage - 2748u == PacketPool::kCursor);

} // namespace tomba::render
