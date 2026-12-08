// game/render/player_model.h — Tomba drawn from a visual pack's meshes in place of his guest parts (psxport plan 0204).
//
// PlayerModelSlots names his 17 parts (G's render commands, tomba2-decomp docs/notes/tomba-model.md) as `tomba/partNN`,
// each by the content hash of its geometry block, so a suit or area that draws other blocks draws them as the guest.
// PlayerModel is the emitters' host-list seam: Render::cmdListDispatch arms a part whose block a pack mesh stands for;
// the area's own native list emitter (overlay, unlit, lit) asks replace() at its entry, which runs the mesh's records one
// by one through that emitter's body over host memory, so its depth mode, cue, clamps, scroll and culls stay the
// emitter's; the part's GT4 list draws nothing. Guest RAM, the guest pool and OT are left as they were. When G's draw
// ends, the packets go into the OT as host packets, later records first in a bucket, as the guest links them.
#pragma once

#include "emit_memory.h"
#include "gte_state.h"
#include "list_job.h"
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
  // At a list emitter's entry over `memory`: the guest's end of the list when the armed part's mesh stands in for it,
  // its GT3 list drawn through `body(hosted, call)` record by record; none otherwise.
  template <typename Body>
  std::optional<std::uint32_t>
  replace(const psx::present::EmitMemory &memory, const ListCall &call, bool quad, Body body) {
    const Part *part = armedFor(memory, call, quad);
    if (part == nullptr) {
      return std::nullopt;
    }
    if (!quad) {
      const psx::present::EmitMemory hosted = begin(memory.core(), *part, call);
      for (std::uint32_t record = 0; record != part->records.size() / kRecordBytes; ++record) {
        body(hosted, recordCall(record, call));
      }
      collect(memory.core(), *part, call);
    }
    return call.list + (call.count * (quad ? kGt4RecordBytes : kRecordBytes));
  }
  // G's draw ended: its replaced parts' packets into the OT.
  void flush(Core &core);

private:
  static constexpr std::uint32_t kRecordBytes = 0x24;    // GT3
  static constexpr std::uint32_t kGt4RecordBytes = 0x2C; // GT4
  static constexpr std::uint32_t kPacketBytes = 0x28;    // POLY_GT3 with its tag
  static constexpr std::uint32_t kPacketWords = 9;
  // A part's mesh as GT3 records, and the texel fraction of each corner.
  struct Part {
    PlayerModelSlots::Block block;
    const psx::mods::ModelMesh *mesh = nullptr;
    std::uint64_t generation = 0;
    std::vector<std::byte> records;
    std::vector<std::array<float, 6>> fractions;
  };
  // A replaced record's packet waiting for flush.
  struct Packet {
    std::uint32_t order = 0; // link order across the model
    std::uint32_t ot = 0;
    std::uint32_t bucket = 0;
    std::uint32_t site = 0;
    std::array<std::uint32_t, kPacketWords> words{};
    std::array<psx::gte::WordPlace, kPacketWords> places{};
  };
  [[nodiscard]] const Part *armedFor(const psx::present::EmitMemory &memory, const ListCall &call, bool quad) const;
  static void build(const psx::present::EmitMemory &memory, Part &part);
  psx::present::EmitMemory begin(Core &core, const Part &part, const ListCall &call);
  [[nodiscard]] ListCall recordCall(std::uint32_t record, const ListCall &call);
  void collect(Core &core, const Part &part, const ListCall &call);

  std::vector<Part> parts_; // by render command index
  const Part *armed_ = nullptr;
  psx::present::HostMemory host_;
  GteRawState gte_{};
  std::vector<Packet> packets_;
  std::uint32_t linked_ = 0;
};

} // namespace tomba::render
