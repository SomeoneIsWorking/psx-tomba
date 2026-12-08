// game/ai/boss_fight.h — plan 0076: an Evil Pig worn down by hits, stunned, then grabbed and thrown into the bag
// without aiming, under ModSettings::bossFights (tomba2-decomp docs/notes/evil-pig-battles.md).
#pragma once

#include <cstdint>
#include <optional>

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba {

// Each arena overlay carries its own copy of one battle source; an arena is that copy's entry addresses.
struct BossArena {
  const char *image;
  std::uint8_t area;
  std::uint32_t pigTick;      // EvilPig_tick (a0 the pig)
  std::uint32_t tombaContact; // EvilPig_tombaContact (a0 Tomba, a1 the pig)
};

// The round's hit points and stun of the arena's pig. Every change goes through the pig's own states: a hit is the pig
// entering its knocked state, the stun holds it in its idle mode, the throw takes the bag's own catch.
class BossFight {
public:
  // The fights in arena order, 0 Flame to 5 Last: area 10 + n, its intro seen once bit n of event flag 102 is set.
  static constexpr std::uint32_t kFightCount = 6;
  static constexpr std::uint32_t kFirstArenaArea = 10;
  static constexpr std::uint32_t kIntroSeenFlag = 102;

  // The arenas the mod is wired for, by area; nullopt elsewhere.
  static std::optional<BossArena> arena(std::uint8_t area);
  // The fight's hit points left and per round, for the HUD; nullopt when no fight runs under the setting.
  struct Gauge {
    int left;
    int round;
  };
  std::optional<Gauge> gauge(Core &core) const;

  // Before EvilPig_tick runs on `pig`: a knock costs a hit point, at none the pig is held idle, and its throw lands.
  void beforeTick(Core &core, std::uint32_t pig);
  bool stunned() const {
    return stunned_;
  }

  static void registerOverrides(native::NativeOverrideCatalog &natives);

private:
  void startRound();

  std::uint32_t pig_ = 0;
  std::uint8_t area_ = 0;
  std::int16_t throwsLeft_ = 0;
  int hitPoints_ = 0;
  bool stunned_ = false;
  bool idleStarting_ = false; // the stunned pig entered its idle; its clock is set on the idle's next step
  bool idled_ = false;        // its idle ran since it last dug
};

} // namespace tomba
