#include "packet_pool.h"

#include "core.h"

#include <cstdlib>
#include <lucent/log.h>

namespace tomba1 {
namespace {

// 0x80016F5C (table): the flip unlinks the table's empty entries to shorten the DMA walk. Host packets are drawn at the
// entry they were linked at, so every entry stays.
constexpr std::uint32_t kCompactTable = 0x80016F5Cu;

void keepTable(Core *) {}

} // namespace

bool PacketPool::install(const InstallOverride &install) {
  return install(kCompactTable, "PacketPool::keepTable", keepTable);
}

std::uint32_t PacketPool::passBytes(Core &core) {
  return ((core.mem_r32(kCursor) & 0x00FFFFFFu) - kBase) % kPassBytes;
}

void PacketPool::makeRoom(Core &core, std::uint32_t room) {
  const std::uint32_t pass = ((core.mem_r32(kCursor) & 0x00FFFFFFu) - kBase) / kPassBytes;
  const std::uint32_t begin = 0x80000000u | (kBase + pass * kPassBytes);
  core.hostPackets.makeRoom(
      core,
      {.root = core.mem_r32(kOrderingTable) + kWalkStart, .begin = begin, .end = begin + kPassBytes, .cursor = kCursor},
      room);
}

std::uint32_t PacketPool::reserve(Core &core, std::uint32_t bytes) {
  makeRoom(core, kDrawerRoom);
  const std::uint32_t cursor = core.mem_r32(kCursor);
  const std::uint32_t offset = (cursor & 0x00FFFFFFu) - kBase;
  if (offset >= kPasses * kPassBytes || offset % kPassBytes + bytes > kPassBytes) {
    lucent::error("tomba1-packet-pool",
                  "a {}-byte packet at cursor 0x{:08X} is outside the pool's passes ({} of {} bytes from 0x{:08X})",
                  bytes,
                  cursor,
                  kPasses,
                  kPassBytes,
                  kBase);
    std::abort();
  }
  return cursor;
}

} // namespace tomba1
