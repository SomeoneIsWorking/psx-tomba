// The double-buffered GPU packet pool the frame's submitters append to through the cursor 0x1F800164.
#pragma once

#include "mesh_draw.h"

#include <cstdint>

class Core;

namespace tomba1 {

class PacketPool {
public:
  // 0x8001936C: cursor = (0x800B3188 + buffer * 0xC000) & 0xFFFFFF, buffer the halfword at 0x1F8001F4.
  static constexpr std::uint32_t kBase = 0x000B3188u;
  static constexpr std::uint32_t kPassBytes = 0xC000u;
  static constexpr std::uint32_t kPasses = 2u;
  static constexpr std::uint32_t kCursor = 0x1F800164u;

  // The frame's ordering table, and its last entry, where the flip 0x80016940 starts the walk.
  static constexpr std::uint32_t kOrderingTable = 0x1F8001E0u;
  static constexpr std::uint32_t kWalkStart = 0xC9Cu;

  // What a drawer keeps free for the guest's own submitters, which never test the pass's end; and for an owner that
  // reads back the packets of the drawer it calls, so that no `reserve` inside it moves them.
  static constexpr std::uint32_t kDrawerRoom = 0x3000u;
  static constexpr std::uint32_t kReadBackRoom = 0x5000u;

  static bool install(const InstallOverride &install);
  // Between two drawers: once fewer than `room` bytes of the pass are free its packets go to the host's store and the
  // pass starts over. Every packet before the cursor is linked.
  static void makeRoom(Core &core, std::uint32_t room);
  // The packet at the cursor after making room, for a caller whose earlier packets are all linked; aborts when the
  // cursor is in no pass.
  static std::uint32_t reserve(Core &core, std::uint32_t bytes);
  // How far the cursor is into the pass it is in.
  static std::uint32_t passBytes(Core &core);
};

} // namespace tomba1
