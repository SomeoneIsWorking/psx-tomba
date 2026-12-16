// save_file.h — Tomba! 1's card save file: the image DSPSUB2's save builds, and its load back into GAME.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

class Core;

namespace tomba1 {

// One block, `BASCUS-94236TOMBA-NN` (DSPSUB2 0x800E7468 and its "TOMBA-%02d"), 0xC00 bytes written: the title frame
// with its icon, GAME's 0x988 bytes at +0x200 and the XOR of +0x200..+0xBFE at +0xBFF (Tombi-Decomp SAVE_FORMAT.md).
class SaveFile {
public:
  static constexpr int kFiles = 15; // the list's 15 slots, 00..14
  static constexpr std::uint32_t kBytes = 0xC00u;

  static std::string name(int number);
  // The bytes DSPSUB2's func_800E954C builds for file `number` from GAME as it is now, its writes before the copy made
  // on the copy only; empty when the disc's DSPSUB2 cannot be read.
  static std::optional<std::vector<std::uint8_t>> build(Core &core, int number);
  // What memCardFileListStep's load does with a file that reads back (DSPSUB2 0x800E7ECC sub-states 9 and 10):
  // initGameConfig, GAME from the file, the current button configuration and full vitality; false with GAME untouched
  // when the checksum does not match.
  static bool load(Core &core, std::span<const std::uint8_t> file);
  // The file written last (Memcard::writtenAt), else the one played longest; none when the card holds none.
  static std::optional<int> newest(Core &core);
  // The bytes of card file `number`; empty when it is not on the card.
  static std::optional<std::vector<std::uint8_t>> read(Core &core, int number);
};

} // namespace tomba1
