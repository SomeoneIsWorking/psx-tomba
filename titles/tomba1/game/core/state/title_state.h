// title_state.h — Tomba! 1's save-state section: the task slots' host half. The area overlays' natives are bound again
// to the restored images.
#pragma once

#include "guest_task_slots.h"
#include "machine_state.h"

namespace tomba1 {

class AreaAutosave;
class TitleContinue;

class TitleState final : public psx::state::NativeStatePort {
public:
  TitleState(GuestTaskSlots &tasks, AreaAutosave &autosave, TitleContinue &titleContinue)
      : tasks_(tasks), autosave_(autosave), titleContinue_(titleContinue) {}

  // A state saved now resumes: the field runs, its dialogs and pause menu included.
  static bool inField(Core &core);

  // Renaming the section is a format change.
  [[nodiscard]] const char *sectionName() const override {
    return "tomba1.tasks";
  }
  [[nodiscard]] std::uint32_t version() const override {
    return 1;
  }
  bool save(psx::platform::BlobWriter &out, std::string &error) const override;
  bool load(psx::platform::BlobReader &in, std::string &error) override;
  // Adopts the staged slots and binds the area overlay's natives.
  void restored(Core &core) override;

private:
  GuestTaskSlots &tasks_;
  AreaAutosave &autosave_;
  TitleContinue &titleContinue_;
  GuestTaskSlots::Slots stagedSlots_{};
  bool stagedTransit_ = false;
};

} // namespace tomba1
