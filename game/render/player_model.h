// game/render/player_model.h — Tomba drawn from a visual pack's meshes in place of his guest parts (psxport plan 0204).
//
// PlayerModelSlots names his 17 parts (G's render commands, tomba2-decomp docs/notes/tomba-model.md) as `tomba/partNN`,
// each by the content hash of its geometry block, so a suit or area that draws other blocks draws them as the guest.
// PlayerModel is the emitters' host seam: Render::cmdListDispatch arms a part whose block a pack mesh stands for; the
// area's own native list emitter (overlay, unlit, lit) asks draw() at its entry, which projects the mesh's points once
// and walks each triangle through that emitter's record steps as a HostRecord, so its depth mode, cue, clamps, scroll
// and culls stay the emitter's; the part's GT4 list draws nothing. Guest RAM, the guest pool and OT are left as they
// were. When G's draw ends, the packets go into the OT as host packets, later records first in a bucket, as the guest
// links them.
#pragma once

#include "core.h"
#include "emit_memory.h"
#include "gte_state.h"
#include "host_record.h"
#include "list_job.h"
#include "model_packet.h"
#include "model_slots.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace tomba::render {

class PlayerModelSlots final : public psx::mods::ModelSlots {
public:
  // A part's geometry block: its GT3 and GT4 lists and their content hash.
  struct Block {
    std::uint32_t address = 0;
    std::uint32_t gt3Count = 0;
    std::uint32_t gt4Count = 0;
    std::uint64_t source = 0;
    [[nodiscard]] std::uint32_t gt3() const {
      return address + kHeaderBytes;
    }
    [[nodiscard]] std::uint32_t gt4() const;
    [[nodiscard]] std::uint32_t bytes() const;
  };
  static constexpr std::uint32_t kHeaderBytes = 16;
  // Render command `cmd`'s block, none when it has no geometry.
  [[nodiscard]] static std::optional<Block> block(const psx::present::EmitMemory &memory, std::uint32_t cmd);
  // `part`'s slot name.
  [[nodiscard]] static std::string slotName(std::uint32_t part);

  std::vector<Slot> slots(Core &core) const override;
  std::optional<psx::mods::ModelMesh> exportSlot(Core &core, std::string_view slot, std::string &extras) const override;
};

class PlayerModel {
public:
  // Render::cmdListDispatch is about to draw render command `part` of `node`.
  void arm(Core &core, std::uint32_t node, std::uint32_t part);
  void disarm() {
    armed_ = nullptr;
  }
  // At a list emitter's entry: the guest's end of the list when the armed part's mesh stands in for it, each of its
  // triangles walked through `walk(record)` as a HostRecord (its GT4 list draws nothing); none otherwise.
  template <typename Walk>
  std::optional<std::uint32_t>
  draw(const psx::present::EmitMemory &memory, const ListCall &call, bool quad, Walk walk) {
    const Part *part = armedFor(call, quad);
    if (part == nullptr) {
      return std::nullopt;
    }
    if (!quad) {
      Core &core = memory.core();
      project(core, *part);
      const std::uint32_t site = core.active_native_address;
      for (const Triangle &triangle : part->triangles) {
        walk(record(memory, *part, triangle, site));
      }
      core.gte().restoreRaw(gte_);
    }
    return call.list + (call.count * (quad ? kModelGt4.recordBytes : kModelGt3.recordBytes));
  }
  // G's draw ended: its replaced parts' packets into the OT.
  void flush(Core &core);

private:
  // A mesh triangle: its corners' mesh points, texels and colours, and its source record's words.
  struct Triangle {
    HostRecord::Source source;
    std::array<std::uint16_t, 3> points;
    std::array<std::uint32_t, 3> colours;
    std::array<std::uint16_t, 3> uvs;
    std::array<float, 6> fractions;
  };
  // A part's mesh: its distinct points, projected once a draw, and its triangles over them.
  struct Part {
    PlayerModelSlots::Block block;
    const psx::mods::ModelMesh *mesh = nullptr;
    std::uint64_t generation = 0;
    std::vector<std::array<std::int16_t, 3>> points;
    std::vector<Triangle> triangles;
  };
  [[nodiscard]] const Part *armedFor(const ListCall &call, bool quad) const;
  static void build(const psx::present::EmitMemory &memory, Part &part);
  // Saves the GTE and projects the part's points under its matrices.
  void project(Core &core, const Part &part);
  HostRecord
  record(const psx::present::EmitMemory &memory, const Part &part, const Triangle &triangle, std::uint32_t site);

  std::vector<Part> parts_; // by render command index
  const Part *armed_ = nullptr;
  std::vector<psx::cpu::Gte::Corner> projected_;
  GteRawState gte_{};
  std::vector<HostPacket> packets_; // in link order
};

} // namespace tomba::render
