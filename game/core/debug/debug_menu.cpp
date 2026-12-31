#include "debug/debug_menu.h"

#include "ai/boss_fight.h"
#include "core.h"
#include "debug/dev_gate.h"
#include "debug/dev_warp.h"
#include "debug/diagnostics.h"
#include "engine/engine.h"
#include "entry/session.h"
#include "frame/frame_cut.h"
#include "frame/frame_driver.h"
#include "game.h"
#include "items/item_text.h"
#include "scene/scene_flags.h"
#include "sched/task_slot_layout.h"
#include "world/area_entries.h"

#include <lucent/log.h>

#include <array>
#include <cctype>
#include <charconv>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tomba {
namespace {

using psx::game::DebugCall;
using psx::game::DebugNames;
using psx::game::DebugParam;

constexpr std::array<std::string_view, 2> kFlagOps{"get", "set"};
constexpr std::int64_t kWorldLimit = 32767;

DevControl &devControl(Core &core) {
  return core.game->frameDriverAs<FrameDriver>().devControl();
}

std::string fieldRefusal(Core &core) {
  return DevWarp::phase(core) == DevWarp::Phase::Unavailable ? "a warp is legal only while the field is running"
                                                             : std::string();
}

std::string gameStageRefusal(Core &core) {
  return DevGate::inGameStage(core) ? std::string() : "enter the GAME field before changing inventory";
}

// The items by the Items tab's names, indexed by item id.
DebugNames itemNames() {
  return {.count =
              [](Core &) {
                return static_cast<int>(ItemText::kCount);
              },
          .name =
              [](Core &core, int item) {
                return ItemText::name(core, static_cast<std::uint32_t>(item));
              }};
}

// An area by the map screen's region and the place of its entry 0; areas of one region differ by their place.
std::string areaName(Core &core, std::uint32_t area) {
  return lucent::format("{}: {}", AreaEntries::regionName(core, area), AreaEntries::placeName(core, area, 0));
}

// MAIN's areas by the map screen's names, each with its entry records; empty before the GAME stage maps MAIN.
std::vector<psx::game::WarpPlace> warpAreas(Core &core) {
  std::vector<psx::game::WarpPlace> areas;
  if (!DevGate::inGameStage(core)) {
    return areas;
  }
  for (std::uint32_t area = 0; area < AreaEntries::kAreaCount; ++area) {
    const std::uint32_t entries = AreaEntries::count(core, area);
    if (entries == 0u) {
      continue;
    }
    psx::game::WarpPlace place{.name = areaName(core, area)};
    for (std::uint32_t entry = 0; entry < entries; ++entry) {
      const std::uint16_t flags = AreaEntries::flags(core, area, entry);
      const std::string name = AreaEntries::placeName(core, area, entry);
      place.places.push_back({
          .name = (flags & AreaEntries::kRoomEntry) != 0
                      ? lucent::format("{} (room {})", name, flags >> AreaEntries::kRoomShift)
                      : name,
          .arrive =
              [area, entry](Core &target) {
                return devControl(target).warp().arm(target, {.area = area, .entry = entry});
              },
      });
    }
    areas.push_back(std::move(place));
  }
  return areas;
}

// Three whitespace-separated world coordinates.
std::optional<std::array<std::int16_t, 3>> worldPosition(std::string_view text) {
  std::array<std::int16_t, 3> position{};
  const char *cursor = text.data();
  const char *const end = text.data() + text.size();
  for (std::int16_t &coordinate : position) {
    while (cursor != end && std::isspace(static_cast<unsigned char>(*cursor)) != 0) {
      ++cursor;
    }
    const auto [next, error] = std::from_chars(cursor, end, coordinate);
    if (error != std::errc()) {
      return std::nullopt;
    }
    cursor = next;
  }
  return position;
}

} // namespace

DebugMenu::DebugMenu() {
  // A screen is the scheduler's stage and, while the field runs, its area. A field screen is reached by warping there,
  // a stage before GAME by starting the title; the GAME stage outside the field (the opening) has no route.
  screen(
      [](Core &core) {
        const bool field = DevWarp::phase(core) == DevWarp::Phase::Running;
        return (std::uint64_t{core.mem_r32(sched::kTaskTableBase + sched::kTaskEntry)} << 32) |
               (std::uint64_t{field} << 16) | (field ? std::uint64_t{core.mem_r8(FrameCut::kAreaByte)} : 0u);
      },
      [](Core &core, std::uint64_t key) {
        const auto area = static_cast<std::uint32_t>(key & 0xFFu);
        if ((key & 0x10000u) != 0) {
          return area < AreaEntries::kAreaCount ? lucent::format("warp {}/0", area) : std::string();
        }
        const bool gameStage = static_cast<std::uint32_t>(key >> 32) == sched::kStageGameEntry;
        return !gameStage && core.game->title != nullptr ? lucent::format("pick {}", core.game->title->slug)
                                                         : std::string();
      });
  warp({
      .levels = {"area", "entry"},
      .places = &warpAreas,
      .refusal = fieldRefusal,
  });
  verb({
      .name = "newgame",
      .summary = "Take New Game on the title menu; the narration and the scripted opening play",
      .run =
          [](const DebugCall &call) {
            eng(&call.core).demo.startNewGame();
            call.reply = "ok: new game";
          },
      .refusal =
          [](Core &core) {
            const bool title = core.mem_r32(sched::taskSlotBase(0) + sched::kTaskEntry) == sched::kStageDemoEntry;
            return title && eng(&core).demo.menuWaits() ? std::string() : "the title menu is not waiting for a choice";
          },
      .inMenu = false,
  });
  verb({
      .name = "door",
      .summary = "Warp through the door transition's fade-out and fade-in",
      .params = {DebugParam::integer("area", 0, AreaEntries::kAreaCount - 1), DebugParam::integer("entry", 0, 0xFF)},
      .run =
          [](const DebugCall &call) {
            call.reply = devControl(call.core).warp().armThrough(
                call.core, {.area = call.values.u32(0), .entry = call.values.u32(1)}, DevWarp::kDoorTransition);
          },
      .refusal = fieldRefusal,
  });
  verb({
      .name = "leave",
      .summary = "Warp through scene-transition type 0-9 (FieldTransition::step's variants)",
      .params = {DebugParam::integer("area", 0, AreaEntries::kAreaCount - 1),
                 DebugParam::integer("entry", 0, 0xFF),
                 DebugParam::integer("type", 0, DevWarp::kLastTransition)},
      .run =
          [](const DebugCall &call) {
            call.reply =
                devControl(call.core).warp().armThrough(call.core,
                                                        {.area = call.values.u32(0), .entry = call.values.u32(1)},
                                                        static_cast<std::uint8_t>(call.values.u32(2)));
          },
      .refusal = fieldRefusal,
      .inMenu = false,
  });
  verb({
      .name = "boss",
      .summary = "Warp into an Evil Pig fight, its intro seen (0 Flame, 1 Ice, 2 Ghost, 3 Earth, 4 Water, 5 Last)",
      .params = {DebugParam::integer("fight", 0, BossFight::kFightCount - 1)},
      .run =
          [](const DebugCall &call) {
            const std::uint32_t fight = call.values.u32(0);
            const std::uint32_t seen =
                call.core.mem_r8(scene_flags::flagAddr(static_cast<std::int32_t>(BossFight::kIntroSeenFlag))) |
                (1u << fight);
            DevControl &dev = devControl(call.core);
            dev.flags().armSet(BossFight::kIntroSeenFlag, seen);
            call.reply = dev.warp().arm(call.core, {.area = BossFight::kFirstArenaArea + fight, .entry = 0});
          },
      .refusal = fieldRefusal,
      .inMenu = false,
  });
  verb({
      .name = "ending",
      .summary = "Request the ending from the running field, as the game's own pending transition 8",
      .run =
          [](const DebugCall &call) {
            call.reply = devControl(call.core).warp().armEnding();
          },
      .refusal = fieldRefusal,
      .inMenu = false,
  });
  verb({
      .name = "gameover",
      .summary = "Request the game over from the running field, the field run's own step after Tomba's death",
      .run =
          [](const DebugCall &call) {
            call.reply = devControl(call.core).warp().armGameOver();
          },
      .refusal = fieldRefusal,
      .inMenu = false,
  });
  verb({
      .name = "spot",
      .summary = "Warp to an entry with Tomba spawned at a grid sector and x y z (the saved-position spawn)",
      .params = {DebugParam::integer("area", 0, AreaEntries::kAreaCount - 1),
                 DebugParam::integer("entry", 0, 0xFF),
                 DebugParam::integer("sector", 0, 0x7F),
                 DebugParam::text("x y z")},
      .run =
          [](const DebugCall &call) {
            const std::optional<std::array<std::int16_t, 3>> position = worldPosition(call.values.word(3));
            if (!position) {
              call.reply = "usage: spot <area> <entry> <sector> <x> <y> <z>";
              return;
            }
            call.reply = devControl(call.core).warp().armAt(call.core,
                                                            {.area = call.values.u32(0), .entry = call.values.u32(1)},
                                                            {.sector = static_cast<std::uint8_t>(call.values.u32(2)),
                                                             .x = (*position)[0],
                                                             .y = (*position)[1],
                                                             .z = (*position)[2]});
          },
      .refusal = fieldRefusal,
      .inMenu = false,
  });
  verb({
      .name = "room",
      .summary = "Swap through the door with this key, into its room or back out, as a script's request",
      .params = {DebugParam::integer("key", 0, 0xFF)},
      .run =
          [](const DebugCall &call) {
            call.reply = devControl(call.core).warp().armRoom(call.core, static_cast<std::uint8_t>(call.values.u32(0)));
          },
      .refusal = fieldRefusal,
      .inMenu = false,
  });
  section("Player");
  readout("Position", [](Core &core) {
    return lucent::format("({}, {}, {})  stage {}",
                          core.mem_r16s(0x1F8000D2u),
                          core.mem_r16s(0x1F8000D6u),
                          core.mem_r16s(0x1F8000DAu),
                          sched::stageName(core.mem_r32(sched::kTaskTableBase + sched::kTaskEntry)));
  });

  section("Items and Event Flags");
  verb({
      .name = "items-all",
      .summary = "Grant all items",
      .run =
          [](const DebugCall &call) {
            call.reply = devControl(call.core).items().armAll();
          },
      .refusal = gameStageRefusal,
  });
  verb({
      .name = "item",
      .summary = "Give the item",
      .params = {DebugParam::named("item", itemNames()),
                 DebugParam::integer("amount", 1, DevItems::kMaxAmount).orAbsent()},
      .run =
          [](const DebugCall &call) {
            call.reply = devControl(call.core).items().armOne(call.values.u32(0), call.values.u32(1, 1));
          },
      .refusal = gameStageRefusal,
  });
  verb({
      .name = "subscreen",
      .summary = "Open the field subscreen's Items tab with the cursor on an item",
      .params = {DebugParam::named("item", itemNames())},
      .run =
          [](const DebugCall &call) {
            call.reply = devControl(call.core).subscreen().arm(call.values.u32(0));
          },
      .refusal = fieldRefusal,
      .inMenu = false,
  });
  verb({
      .name = "flag",
      .summary = "Read or write an event flag",
      .params = {DebugParam::word("op", DebugNames::of(kFlagOps)),
                 DebugParam::integer("index", DevFlags::kFirstFlag, DevFlags::kFlagCount - 1),
                 DebugParam::integer("value", 0, 0xFF).orAbsent()},
      .run =
          [](const DebugCall &call) {
            if (call.values.word(0) == kFlagOps[0]) {
              call.reply = DevFlags::get(call.core, static_cast<int32_t>(call.values.value(1)));
            } else if (!call.values.has(2)) {
              call.reply = "usage: flag set <index> <value>";
            } else {
              call.reply =
                  devControl(call.core).flags().armSet(static_cast<int32_t>(call.values.value(1)), call.values.u32(2));
            }
          },
  });

  verb({
      .name = "banner",
      .summary = "Show the banner of an event by its index, as begun (0) or cleared (1); the event itself is unchanged",
      .params = {DebugParam::integer("event", 0, 255), DebugParam::integer("cleared", 0, 1)},
      .run =
          [](const DebugCall &call) {
            call.reply = devControl(call.core).flags().armBanner(static_cast<std::uint8_t>(call.values.u32(0)),
                                                                 call.values.u32(1) != 0);
          },
      .refusal = fieldRefusal,
  });

  soundTest();

  section("Camera");
  verb({
      .name = "tp",
      .summary = "Pin the camera at x y z; no arguments returns it to the player",
      .params = {DebugParam::integer("x", -kWorldLimit, kWorldLimit).orAbsent(),
                 DebugParam::integer("y", -kWorldLimit, kWorldLimit).orAbsent(),
                 DebugParam::integer("z", -kWorldLimit, kWorldLimit).orAbsent()},
      .run =
          [](const DebugCall &call) {
            if (call.values.has(2)) {
              const int x = static_cast<int>(call.values.value(0));
              const int y = static_cast<int>(call.values.value(1));
              const int z = static_cast<int>(call.values.value(2));
              eng(&call.core).camTeleport({.x = x, .y = y, .z = z});
              call.reply = lucent::format("tp camera -> ({},{},{})", x, y, z);
            } else {
              eng(&call.core).camTeleportOff();
              call.reply = "tp off (camera follows player)";
            }
          },
      .inMenu = false,
  });
  verb({
      .name = "camplace",
      .summary = "Re-place the camera at Tomba next frame, as an area event ends (a declared cut)",
      .run =
          [](const DebugCall &call) {
            call.reply = devControl(call.core).cameraPlace().arm();
          },
      .refusal = fieldRefusal,
      .inMenu = false,
  });
  verb({
      .name = "debris",
      .summary = "Throw a pickup's debris burst from Tomba next frame (effect-table slots that shrink)",
      .run =
          [](const DebugCall &call) {
            call.reply = devControl(call.core).debris().arm();
          },
      .refusal = fieldRefusal,
      .inMenu = false,
  });
  verb({
      .name = "ap",
      .summary = "Raise an AP count over Tomba next frame (the score popup)",
      .params = {DebugParam::integer("amount", 1, DevApPopup::kMaxAmount)},
      .run =
          [](const DebugCall &call) {
            call.reply = devControl(call.core).apPopup().arm(call.values.u32(0));
          },
      .refusal = fieldRefusal,
      .inMenu = false,
  });

  section("Diagnostics");
  const auto logged = [](void (*action)(Core &), std::string_view name) {
    return [action, name](const DebugCall &call) {
      action(call.core);
      call.reply = lucent::format("ok: {}, see the log", name);
    };
  };
  verb({.name = "ents",
        .summary = "List the entity lists to the log",
        .run = logged(&diagnostics::listEntities, "ents"),
        .inMenu = false});
  verb({.name = "stage",
        .summary = "The stage words to the log",
        .run = logged(&diagnostics::stage, "stage"),
        .inMenu = false});
  verb({.name = "seq",
        .summary = "The libsnd sequencer state to the log",
        .run = logged(&diagnostics::sequencer, "seq"),
        .inMenu = false});
  verb({
      .name = "node",
      .summary = "One entity node to the log",
      .params = {DebugParam::hex("address", 0x80000000, 0x801FFFFF)},
      .run =
          [](const DebugCall &call) {
            diagnostics::describeNode(call.core, call.values.u32(0));
            call.reply = "ok: node, see the log";
          },
      .inMenu = false,
  });
  verb({
      .name = "geomblk",
      .summary = "A model's geometry block address to the log",
      .params = {DebugParam::integer("group", 0, 0xFFFF), DebugParam::integer("sub", 0, 0xFFFF)},
      .run =
          [](const DebugCall &call) {
            diagnostics::geomBlock(call.core, call.values.u32(0), call.values.u32(1));
            call.reply = "ok: geomblk, see the log";
          },
      .inMenu = false,
  });
  verb({
      .name = "invtest",
      .summary = "Fire inventory vectors through the inventory overrides",
      .params = {DebugParam::integer("type", 0, 0xFF).orAbsent(), DebugParam::integer("amount", 0, 0xFF).orAbsent()},
      .run =
          [](const DebugCall &call) {
            const auto optional = [&call](std::size_t i) {
              return call.values.has(i) ? std::optional<uint32_t>(call.values.u32(i)) : std::nullopt;
            };
            diagnostics::inventoryTest(call.core, optional(0), optional(1));
            call.reply = "ok: invtest, see the log";
          },
      .inMenu = false,
  });
  verb({
      .name = "bgm",
      .summary = "Start a song through the game's own BGM path",
      .params = {DebugParam::integer("song", 0, 0xFF)},
      .run =
          [](const DebugCall &call) {
            diagnostics::guestBgm(call.core, call.values.u32(0));
            call.reply = "ok: bgm, see the log";
          },
      .inMenu = false,
  });
  verb({.name = "bgmstop",
        .summary = "Stop the game's own BGM",
        .run = logged(&diagnostics::guestBgmStop, "bgmstop"),
        .inMenu = false});
  verb({
      .name = "seqsolo",
      .summary = "Play one libsnd sequence alone",
      .params = {DebugParam::integer("sequence", 0, diagnostics::kSequenceHandles - 1)},
      .run =
          [](const DebugCall &call) {
            diagnostics::sequenceSolo(call.core, call.values.u32(0));
            call.reply = "ok: seqsolo, see the log";
          },
      .inMenu = false,
  });
}

std::optional<psx::game::DecompImage>
DebugMenu::decompImage(Core & /*core*/, std::string_view imageName, bool resident) const {
  if (resident) {
    return psx::game::DecompImage{"tomba2", "scratch/bin/tomba2/MAIN.EXE"};
  }
  // The catalog names an overlay by its disc file stem (A00..A0L, SOP, OPN, CRD, START, DEMO, GAME).
  std::string manifest = "tomba2_";
  for (const char c : imageName) {
    manifest.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return psx::game::DecompImage{manifest, "scratch/bin/overlays/" + std::string(imageName) + ".BIN"};
}

} // namespace tomba
