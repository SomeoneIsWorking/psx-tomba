#pragma once

#include <cstdint>
#include <string>
#include <vector>

class Core;

namespace tomba {

// The debug menu's `flag get <index>` and `flag set <index> <value>` commands over the event-flag table the
// community debug menu's EVENT FLAGS page edits: 256 bytes, the scene flags (scene_flags::kFlagTable). A negative
// index reaches back into the control block the way a script's signed flag argument does, down to its base (the area
// events' progress bytes, 0x800BF91C is -152). A set is armed between frames and applied at the next frame boundary; a
// get answers at once.
class DevFlags {
public:
  inline static constexpr uint32_t kFlagCount = 256;
  inline static constexpr int32_t kFirstFlag = -324; // scene_flags::kBlockBase

  // The flag now, answered at once.
  static std::string get(Core &core, int32_t index);
  // Arms a write for the next frame boundary; the returned text answers the client.
  std::string armSet(int32_t index, uint32_t value);
  // Arms an event's banner (its index in the event list) as begun or cleared; the event itself stays as it is.
  std::string armBanner(std::uint8_t event, bool cleared);
  void applyArmed(Core &core, uint32_t frame);

private:
  struct Banner {
    std::uint8_t event = 0;
    bool cleared = false;
  };
  std::vector<Banner> banners_;
  bool armed_ = false;
  int32_t index_ = 0;
  uint32_t value_ = 0;
};

} // namespace tomba
