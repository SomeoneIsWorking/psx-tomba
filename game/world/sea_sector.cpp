#include "world/sea_sector.h"

#include "core.h"
#include "entry/mod_settings.h"
#include "world/area_entries.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>

namespace tomba {
namespace {

constexpr std::uint32_t kSeasideArea = 0;
// The area's sector table, as the area load leaves it; Collision_areaInit copies it to 0x1F8001C8.
constexpr std::uint32_t kAreaTable = 0x800ECF74u;
// RAM nothing reads or writes while A00 is resident (tomba2-decomp a00-sea-and-water.md).
constexpr std::uint32_t kFreeBase = 0x8014E944u;
constexpr std::uint32_t kFreeEnd = 0x80157000u;
constexpr std::uint32_t kBeach = 1;
constexpr std::uint32_t kCellUnits = 64;
constexpr std::uint16_t kWaterLine = 0xC101;
constexpr std::int16_t kSeaLevel = -128;
// Swaps a leaf's along and across: the path crosses the cell in Z.
constexpr std::uint16_t kAlongZ = 0x4;
constexpr std::uint32_t kRecordBytes = 0x14;
constexpr std::uint32_t kNeighbours = 0xA;
constexpr std::uint32_t kTangentsAt = 0x12;

// A straight water run; ends are cell edges and, as Collision_areaInit compares them unsigned, never negative.
struct Run {
  std::uint16_t x0;
  std::uint16_t x1;
  std::uint16_t z0;
  std::uint16_t z1;
  std::uint8_t low;  // the sector joined at (x0, z0)
  std::uint8_t high; // at (x1, z1)
};

std::uint32_t align4(std::uint32_t n) {
  return (n + 3u) & ~3u;
}

std::uint32_t span(std::uint16_t a, std::uint16_t b) {
  return (std::max(a, b) - std::min(a, b)) / kCellUnits + 1u;
}

std::uint32_t runBytes(const Run &run) {
  const std::uint32_t columns = span(run.x0, run.x1);
  return kRecordBytes + (columns + 1u) * 4u + columns * span(run.z0, run.z1) * 8u + 8u + 3u;
}

std::uint32_t record(Core &core, std::uint32_t table, std::uint32_t sector) {
  return table + core.mem_r16(table + sector * 2u) * 2u;
}

// Past the last byte any sector's arrays reach: tangents are each record's last array, sized by its lines' highest
// index.
std::uint32_t tableEnd(Core &core, std::uint32_t table) {
  std::uint32_t end = table;
  for (std::uint32_t s = 1; s <= core.mem_r16(table); ++s) {
    const std::uint32_t rec = record(core, table, s);
    const std::uint32_t lines = rec + core.mem_r16(rec + 0x10) * 2u;
    const std::uint32_t tangents = rec + core.mem_r16(rec + kTangentsAt) * 2u;
    std::uint32_t tangentCount = 0;
    for (std::uint32_t line = lines; line < tangents; line += 8) {
      tangentCount = std::max<std::uint32_t>(tangentCount, core.mem_r16(line + 6) + 1u);
    }
    end = std::max(end, tangents + tangentCount * 3u);
  }
  return end;
}

// The run as an axis-aligned sector of flat leaves, one per cell, each on the same water line.
void writeRun(Core &core, std::uint32_t rec, const Run &run) {
  const std::uint32_t columns = span(run.x0, run.x1);
  const std::uint32_t rows = span(run.z0, run.z1);
  const bool alongZ = rows > 1;
  const std::uint32_t columnTable = rec + kRecordBytes;
  const std::uint32_t cells = columnTable + (columns + 1u) * 4u;
  const std::uint32_t lines = cells + columns * rows * 8u;
  const std::uint32_t tangents = lines + 8u;
  const auto halfwords = [rec](std::uint32_t at) {
    return static_cast<std::uint16_t>((at - rec) / 2u);
  };
  core.mem_w16(rec + 0x0, run.x0);
  core.mem_w16(rec + 0x2, run.x1);
  core.mem_w16(rec + 0x4, run.z0);
  core.mem_w16(rec + 0x6, run.z1);
  core.mem_w16(rec + 0x8, 0);
  core.mem_w16(rec + kNeighbours,
               static_cast<std::uint16_t>(static_cast<unsigned>(run.low) | (static_cast<unsigned>(run.high) << 8u)));
  core.mem_w16(rec + 0xC, halfwords(cells));
  core.mem_w16(rec + 0xE, halfwords(lines));
  core.mem_w16(rec + 0x10, halfwords(lines));
  core.mem_w16(rec + kTangentsAt, halfwords(tangents));
  for (std::uint32_t c = 0; c <= columns; ++c) {
    core.mem_w16(columnTable + c * 4u, c < columns ? 0 : 0xFFFF);
    core.mem_w16(columnTable + c * 4u + 2u, static_cast<std::uint16_t>(c * rows));
  }
  for (std::uint32_t i = 0; i < columns * rows; ++i) {
    core.mem_w16(cells + i * 8u, alongZ ? kAlongZ : 0);
    core.mem_w16(cells + i * 8u + 2u, 0);
    core.mem_w16(cells + i * 8u + 4u, 1);
    core.mem_w16(cells + i * 8u + 6u, 0);
  }
  core.mem_w16(lines, kWaterLine);
  core.mem_w16(lines + 2u, static_cast<std::uint16_t>(kSeaLevel));
  core.mem_w16(lines + 4u, 0);
  core.mem_w16(lines + 6u, 0);
  const auto toward = [](std::uint16_t from, std::uint16_t to) {
    return static_cast<std::uint8_t>(from == to ? 0 : to > from ? kCellUnits : -static_cast<int>(kCellUnits));
  };
  core.mem_w8(tangents, toward(run.x0, run.x1));
  core.mem_w8(tangents + 1u, 0);
  core.mem_w8(tangents + 2u, toward(run.z0, run.z1));
}

} // namespace

void SeaSector::extend(Core &core) {
  if (!ModSettings::seaSwim() || AreaEntries::current(core) != kSeasideArea) {
    return;
  }
  const std::uint32_t table = core.mem_r32(kAreaTable);
  if (table == kFreeBase) {
    return;
  }
  const std::uint32_t count = core.mem_r16(table);
  const std::uint32_t out = count + 1u;
  const std::uint32_t along = count + 2u;
  const std::uint32_t beach = record(core, table, kBeach);
  const std::uint16_t cliffX = core.mem_r16(beach);
  const std::uint16_t shoreZ = core.mem_r16(beach + 0x4);
  // Out from the beach's cliff end to x 0, then along x 0 toward z 0, past the shore's water records; each run's low
  // end joins the next one's high end, as the area's own chains do, so the pad direction carries on round the corner.
  const std::array<Run, 2> runs{{
      {.x0 = 0,
       .x1 = static_cast<std::uint16_t>(cliffX - 1u),
       .z0 = shoreZ,
       .z1 = shoreZ,
       .low = static_cast<std::uint8_t>(along),
       .high = kBeach},
      {.x0 = 0,
       .x1 = 0,
       .z0 = 0,
       .z1 = static_cast<std::uint16_t>(shoreZ - 1u),
       .low = 0,
       .high = static_cast<std::uint8_t>(out)},
  }};

  // Records start after the header; it grows by two entries, so they move only when its padding has no room.
  std::uint32_t first = record(core, table, 1) - table;
  for (std::uint32_t s = 2; s <= count; ++s) {
    first = std::min(first, record(core, table, s) - table);
  }
  const std::uint32_t shift = align4(std::max(first, (along + 1u) * 2u)) - first;
  const std::uint32_t end = tableEnd(core, table);
  std::array<std::uint32_t, 2> at{};
  at[0] = align4(kFreeBase + shift + (end - table));
  at[1] = align4(at[0] + runBytes(runs[0]));
  if (at[1] + runBytes(runs[1]) > kFreeEnd) {
    throw std::runtime_error("SeaSector: A00's sector table outgrew the free RAM");
  }
  for (std::uint32_t b = first; b < end - table; b += 2) {
    core.mem_w16(kFreeBase + shift + b, core.mem_r16(table + b));
  }
  core.mem_w16(kFreeBase, static_cast<std::uint16_t>(along));
  for (std::uint32_t s = 1; s <= count; ++s) {
    core.mem_w16(kFreeBase + s * 2u, static_cast<std::uint16_t>(core.mem_r16(table + s * 2u) + shift / 2u));
  }
  for (std::size_t i = 0; i < runs.size(); ++i) {
    core.mem_w16(kFreeBase + (out + i) * 2u, static_cast<std::uint16_t>((at[i] - kFreeBase) / 2u));
    writeRun(core, at[i], runs[i]);
  }
  const std::uint32_t copied = record(core, kFreeBase, kBeach);
  core.mem_w16(copied + kNeighbours, static_cast<std::uint16_t>((core.mem_r16(copied + kNeighbours) & 0xFF00u) | out));
  core.mem_w32(kAreaTable, kFreeBase);
}

} // namespace tomba
