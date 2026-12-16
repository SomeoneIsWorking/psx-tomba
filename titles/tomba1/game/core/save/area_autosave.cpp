#include "area_autosave.h"

#include "core.h"
#include "dev_warp.h"
#include "game.h"
#include "save_file.h"

#include <lucent/log.h>

#include <optional>
#include <string>
#include <vector>

namespace tomba1 {

void AreaAutosave::afterTasks(Core &core) {
  const std::uint32_t record = core.mem_r32(DevWarp::kTaskRecordPointer);
  if (record == 0u) {
    return;
  }
  if (core.mem_r16(record + DevWarp::kMachineOffset) == DevWarp::kTransitionMachine) {
    transiting_ = true;
  } else if (transiting_ && DevWarp::fieldRunning(core)) {
    transiting_ = false;
    write(core);
  }
}

void AreaAutosave::write(Core &core) {
  const std::uint16_t area = core.mem_r16(DevWarp::kCurrentArea);
  const std::optional<int> number = core.game->cardAutosave.slot(SaveFile::kFiles, SaveFile::name);
  if (!number) {
    lucent::warn("autosave", "the card holds every Tomba! file; area {} not autosaved", area);
    return;
  }
  const std::optional<std::vector<std::uint8_t>> file = SaveFile::build(core, *number);
  if (!file) {
    return;
  }
  Memcard &card = core.game->memcard;
  const std::string name = SaveFile::name(*number);
  int block = card.dirFind(name.c_str());
  if (block < 0) {
    block = card.dirCreate(name.c_str(), Memcard::kBlockBytes);
  }
  if (block < 0 || !card.writeFile(block, 0, *file)) {
    lucent::warn("autosave", "area {} not autosaved: the card took no {}", area, name);
    return;
  }
  card.stampWritten(block);
  core.game->cardAutosave.kept(name.c_str(), SaveFile::kBytes);
}

} // namespace tomba1
