#include "world/sea_sector.h"

#include "core.h"
#include "entry/mod_settings.h"
#include "guest_call.h"
#include "sched/task_slot_layout.h"
#include "world/area_entries.h"
#include "world/ground_surface.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <vector>

namespace tomba {
namespace {

constexpr std::uint32_t kSeasideArea = 0;
// The area's sector table, as the area load leaves it; Collision_areaInit copies it to 0x1F8001C8.
constexpr std::uint32_t kAreaTable = 0x800ECF74u;
// RAM nothing reads or writes while A00 is resident (tomba2-decomp a00-sea-and-water.md).
constexpr std::uint32_t kFreeBase = 0x8014E944u;
constexpr std::uint32_t kFreeEnd = 0x80157000u;
// The area's own table pointer, kept in the free RAM's last word while the extension stands, so a state carries it.
constexpr std::uint32_t kOwnTableAt = kFreeEnd - 4u;
// Collision_areaInit (0x80048D3C) points the scratchpad's table slot at kAreaTable; the area's setup has run when they
// agree.
constexpr std::uint32_t kLoadedTable = 0x1F8001C8u;
constexpr std::uint32_t kAreaInit = 0x80048D3Cu;
// The area whose code and tables stand in RAM: the area load (0x800452C0) writes it, and the game's reset (0x8007982C)
// and the GAME stage's start (0x80108720) set 0xFF. A transition names the next area in kCurrentArea before that load.
constexpr std::uint32_t kLoadedArea = 0x1F8001FFu;
// The GAME stage's state once its start has run. A card load on the title (CRD 0x8018B1A4) copies the title's area
// into kLoadedArea with nothing loaded, and only that start clears it.
constexpr std::uint16_t kStageRunning = 2;
// Tomba's node (the master G block) and its sector byte.
constexpr std::uint32_t kTombaNode = 0x800E7E80u;
constexpr std::uint32_t kSectorOf = 0x2Au;
constexpr std::uint32_t kBeach = 1;
constexpr std::uint32_t kCellUnits = 64;
constexpr std::uint16_t kWaterLine = 0xC101;
constexpr std::int32_t kSeaLevel = -128;
constexpr std::uint16_t kFloorBit = 0x1;
// Type 0, surface 3: Tomba_surfaceMode (0x800532A0) slides Tomba down it (SlopeSlide) once its pitch reaches
// kSlidePitch.
constexpr std::uint16_t kSlideFloor = 0x3001;
constexpr double kSlidePitch = 0xF0;
constexpr double kAngleUnitsPerTurn = 4096.0;
// A wall line (0x800462E4) stands on its cell's low (0x20) or high (0x40) edge and blocks a walk whose direction
// against the run picks its bit (0x80045CAC, 0x800468AC): 4 toward the run's high end, 8 toward its low end.
constexpr std::uint16_t kWallDirections = 0xC;
constexpr std::uint16_t kWallEdges = 0x60;
constexpr std::uint16_t kLowEdgeWall = 0x20;
constexpr std::uint16_t kHighEdgeWall = 0x40;
constexpr std::uint16_t kWalkingHigh = 0x4;
constexpr std::uint16_t kWalkingLow = 0x8;
// Swaps a leaf's along and across: the path crosses the cell in Z.
constexpr std::uint16_t kAlongZ = 0x4;
constexpr std::uint32_t kRecordBytes = 0x14;
constexpr std::uint32_t kNeighbours = 0xA;
constexpr std::uint32_t kTangentsAt = 0x12;
// Collision_sectorFind (0x800490E4) takes the first run whose box, widened by 128, holds the probe, else sector 1. An
// actor placed before its position is set probes (0, 0) and must still fall back to sector 1, so no run reaches it.
constexpr std::uint32_t kFindMargin = 128;
constexpr std::uint16_t kClearOfOrigin = (kFindMargin / kCellUnits + 1u) * kCellUnits;

// A collision line: attribute, y at the cell's entry edge, rise across it.
struct Line {
  std::uint16_t attribute;
  std::int16_t y;
  std::int16_t dy;
};

// A straight water run; ends are cell edges and, as Collision_areaInit compares them unsigned, never negative.
struct Run {
  std::uint16_t x0;
  std::uint16_t x1;
  std::uint16_t z0;
  std::uint16_t z1;
  std::uint8_t low;  // the sector joined at (x0, z0)
  std::uint8_t high; // at (x1, z1)
  // A wall in the cell at (x1, z1), after its floor.
  std::optional<Line> highWall;
};

std::uint32_t align4(std::uint32_t n) {
  return (n + 3u) & ~3u;
}

std::uint32_t span(std::uint16_t a, std::uint16_t b) {
  return (std::max(a, b) - std::min(a, b)) / kCellUnits + 1u;
}

// Each cell's lines along the run from its low end, bottom first.
using CellLines = std::vector<std::vector<Line>>;

std::uint32_t lineCount(const CellLines &cells) {
  std::uint32_t n = 0;
  for (const std::vector<Line> &cell : cells) {
    n += static_cast<std::uint32_t>(cell.size());
  }
  return n;
}

std::uint32_t runBytes(const Run &run, const CellLines &cells) {
  const auto count = static_cast<std::uint32_t>(cells.size());
  return kRecordBytes + (span(run.x0, run.x1) + 1u) * 4u + (count * (8u + 3u)) + (lineCount(cells) * 8u);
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

// The beach's first cell: its floor kind (its bottom floor line's attribute) and its wall line (the fence), if any.
struct BeachEnd {
  std::uint16_t floor = 0;
  std::optional<std::uint32_t> wall;
};

BeachEnd beachEnd(Core &core, std::uint32_t beach) {
  const std::uint32_t cells = beach + core.mem_r16(beach + 0xC) * 2u;
  const std::uint32_t lines = beach + core.mem_r16(beach + 0x10) * 2u;
  const std::uint32_t cell = cells + core.mem_r16(beach + kRecordBytes + 2u) * 8u;
  BeachEnd end;
  bool floored = false;
  for (std::uint32_t n = 0; n < core.mem_r16(cell + 4u); ++n) {
    const std::uint32_t line = lines + (core.mem_r16(cell + 2u) + n) * 8u;
    const std::uint16_t attribute = core.mem_r16(line);
    if ((attribute & kFloorBit) != 0) {
      if (!floored) {
        end.floor = attribute;
        floored = true;
      }
    } else if ((attribute & kWallDirections) != 0 && !end.wall) {
      end.wall = line;
    }
  }
  if (!floored) {
    throw std::runtime_error("SeaSector: the beach's first cell has no floor line");
  }
  return end;
}

// The run's cells: the drawn ground where it stands above the sea, as a floor of the beach's kind from the cell's
// entry edge to its exit (retail's slide floor where it is too steep to stand on), and water elsewhere. Where the
// ground rises out of the sea, its first cell carries a wall from the sea up to the ground on the sea's side, facing a
// swimmer, as the fence does a walker.
CellLines planCells(const Run &run, const GroundSurface &ground, std::uint16_t floor) {
  const bool alongZ = span(run.z0, run.z1) > 1;
  const std::uint32_t count = span(run.x0, run.x1) * span(run.z0, run.z1);
  const auto height = [&](std::uint32_t along) {
    const std::int32_t x = alongZ ? run.x0 : std::min(run.x0, run.x1) + static_cast<std::int32_t>(along);
    const std::int32_t z = alongZ ? std::min(run.z0, run.z1) + static_cast<std::int32_t>(along) : run.z0;
    const std::optional<std::int32_t> top = ground.top(x, z);
    return (top && *top < kSeaLevel) ? top : std::nullopt;
  };
  CellLines cells(count);
  std::vector<bool> land(count);
  for (std::uint32_t i = 0; i < count; ++i) {
    const std::optional<std::int32_t> entry = height(i * kCellUnits);
    const std::optional<std::int32_t> exit = height((i + 1u) * kCellUnits);
    land[i] = entry || exit;
    const std::int32_t y = entry.value_or(kSeaLevel);
    const std::int32_t dy = land[i] ? exit.value_or(kSeaLevel) - y : 0;
    // Pitch as Tomba_floorTangent derives it from the cell's tangent.
    const double pitch = std::atan2(std::abs(dy), kCellUnits) * kAngleUnitsPerTurn / (2.0 * std::numbers::pi);
    const std::uint16_t ground = pitch >= kSlidePitch ? kSlideFloor : floor;
    cells[i].push_back({.attribute = land[i] ? ground : kWaterLine,
                        .y = static_cast<std::int16_t>(y),
                        .dy = static_cast<std::int16_t>(dy)});
  }
  for (std::uint32_t i = 0; i < count; ++i) {
    if (!land[i]) {
      continue;
    }
    const Line &floorLine = cells[i].front();
    const std::int32_t top = std::min<std::int32_t>(floorLine.y, floorLine.y + floorLine.dy);
    const auto shore = [&](std::uint16_t attribute) {
      cells[i].push_back({.attribute = attribute,
                          .y = static_cast<std::int16_t>(kSeaLevel),
                          .dy = static_cast<std::int16_t>(top - kSeaLevel)});
    };
    if (i > 0 && !land[i - 1u]) {
      shore(kLowEdgeWall | kWalkingHigh);
    }
    if (i + 1u < count && !land[i + 1u]) {
      shore(kHighEdgeWall | kWalkingLow);
    }
  }
  if (run.highWall) {
    cells.back().push_back(*run.highWall);
  }
  return cells;
}

// The run as an axis-aligned sector of leaves, one per cell, on the planned lines; each cell's tangent follows its
// floor.
void writeRun(Core &core, std::uint32_t rec, const Run &run, const CellLines &plan) {
  const std::uint32_t columns = span(run.x0, run.x1);
  const std::uint32_t rows = span(run.z0, run.z1);
  const bool alongZ = rows > 1;
  const auto count = static_cast<std::uint32_t>(plan.size());
  const std::uint32_t columnTable = rec + kRecordBytes;
  const std::uint32_t cells = columnTable + (columns + 1u) * 4u;
  const std::uint32_t lines = cells + count * 8u;
  const std::uint32_t tangents = lines + lineCount(plan) * 8u;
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
  const std::int32_t step = (alongZ ? run.z1 >= run.z0 : run.x1 >= run.x0) ? 1 : -1;
  std::uint32_t next = 0;
  for (std::uint32_t i = 0; i < count; ++i) {
    core.mem_w16(cells + i * 8u, alongZ ? kAlongZ : 0);
    core.mem_w16(cells + i * 8u + 2u, static_cast<std::uint16_t>(next));
    core.mem_w16(cells + i * 8u + 4u, static_cast<std::uint16_t>(plan[i].size()));
    core.mem_w16(cells + i * 8u + 6u, 0);
    for (const Line &l : plan[i]) {
      const std::uint32_t line = lines + next * 8u;
      core.mem_w16(line, l.attribute);
      core.mem_w16(line + 2u, static_cast<std::uint16_t>(l.y));
      core.mem_w16(line + 4u, static_cast<std::uint16_t>(l.dy));
      core.mem_w16(line + 6u, static_cast<std::uint16_t>(i));
      ++next;
    }
    // The floor's direction at length 64 along the run.
    const std::int32_t dy = plan[i].front().dy;
    const double unit = kCellUnits;
    const double length = std::hypot(unit, static_cast<double>(dy));
    const auto run64 = static_cast<std::int8_t>(step * std::lround(unit * unit / length));
    const auto rise64 = static_cast<std::int8_t>(std::lround(unit * dy / length));
    const std::uint32_t tangent = tangents + i * 3u;
    core.mem_w8(tangent, static_cast<std::uint8_t>(alongZ ? 0 : run64));
    core.mem_w8(tangent + 1u, static_cast<std::uint8_t>(rise64));
    core.mem_w8(tangent + 2u, static_cast<std::uint8_t>(alongZ ? run64 : 0));
  }
}

bool seasideStands(Core &core) {
  const std::uint32_t stage = sched::taskSlotBase(0);
  return core.mem_r32(stage + sched::kTaskEntry) == sched::kStageGameEntry &&
         core.mem_r16(stage + sched::kStateMachine) == kStageRunning && AreaEntries::current(core) == kSeasideArea &&
         core.mem_r8(kLoadedArea) == kSeasideArea;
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
  const GroundSurface ground(core);
  const BeachEnd beachCell = beachEnd(core, beach);
  // The fence's wall blocks a walk out of the beach; mirrored onto the run's last cell, a walk in from the ledge.
  std::optional<Line> fence;
  if (beachCell.wall) {
    const std::uint32_t wall = *beachCell.wall;
    const std::uint32_t attribute = core.mem_r16(wall);
    const std::uint32_t edges = (attribute & kWallEdges) != 0u ? kWallEdges : 0u;
    fence = Line{.attribute = static_cast<std::uint16_t>(attribute ^ kWallDirections ^ edges),
                 .y = static_cast<std::int16_t>(core.mem_r16(wall + 2u)),
                 .dy = static_cast<std::int16_t>(core.mem_r16(wall + 4u))};
  }
  // Out from the beach's cliff end to x 0, then along x 0 toward z 0, past the shore's water records; each run's low
  // end joins the next one's high end, as the area's own chains do, so the pad direction carries on round the corner.
  const std::array<Run, 2> runs{{
      {.x0 = 0,
       .x1 = static_cast<std::uint16_t>(cliffX - 1u),
       .z0 = shoreZ,
       .z1 = shoreZ,
       .low = static_cast<std::uint8_t>(along),
       .high = kBeach,
       .highWall = fence},
      {.x0 = 0,
       .x1 = 0,
       .z0 = kClearOfOrigin,
       .z1 = static_cast<std::uint16_t>(shoreZ - 1u),
       .low = 0,
       .high = static_cast<std::uint8_t>(out),
       .highWall = std::nullopt},
  }};

  // Records start after the header; it grows by two entries, so they move only when its padding has no room.
  std::uint32_t first = record(core, table, 1) - table;
  for (std::uint32_t s = 2; s <= count; ++s) {
    first = std::min(first, record(core, table, s) - table);
  }
  const std::uint32_t shift = align4(std::max(first, (along + 1u) * 2u)) - first;
  const std::uint32_t end = tableEnd(core, table);
  const std::array<CellLines, 2> plans{planCells(runs[0], ground, beachCell.floor),
                                       planCells(runs[1], ground, beachCell.floor)};
  std::array<std::uint32_t, 2> at{};
  at[0] = align4(kFreeBase + shift + (end - table));
  at[1] = align4(at[0] + runBytes(runs[0], plans[0]));
  if (at[1] + runBytes(runs[1], plans[1]) > kOwnTableAt) {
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
    writeRun(core, at[i], runs[i], plans[i]);
  }
  const std::uint32_t copied = record(core, kFreeBase, kBeach);
  core.mem_w16(copied + kNeighbours, static_cast<std::uint16_t>((core.mem_r16(copied + kNeighbours) & 0xFF00u) | out));
  core.mem_w32(kOwnTableAt, table);
  core.mem_w32(kAreaTable, kFreeBase);
}

void SeaSector::sync(Core &core) {
  if (!seasideStands(core)) {
    return;
  }
  const std::uint32_t table = core.mem_r32(kAreaTable);
  // Between the load and the area's setup the table is not yet the one the collision reads.
  if (core.mem_r32(kLoadedTable) != table) {
    return;
  }
  const bool extended = table == kFreeBase;
  if (ModSettings::seaSwim() == extended) {
    return;
  }
  if (extended) {
    const std::uint32_t own = core.mem_r32(kOwnTableAt);
    // A state saved with the extension before the area's table was kept has no pointer to go back to.
    if (own == 0) {
      return;
    }
    // A sector past the area's own count is a sea run; the game would re-place him by its sector search, so he keeps
    // the sea until he is on the beach again.
    if (core.mem_r8(kTombaNode + kSectorOf) > core.mem_r16(own)) {
      return;
    }
    core.mem_w32(kAreaTable, own);
  } else {
    extend(core);
  }
  psx::cpu::callGuestNowResult(core, "sea-sector", kAreaInit);
}

} // namespace tomba
