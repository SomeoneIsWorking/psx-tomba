#include "scene/area_autosave.h"

#include "card_browser.h"
#include "card_load_machine.h"
#include "core.h"
#include "core/debug/dev_warp.h"
#include "core/frame/frame_cut.h"
#include "entry/session.h"
#include "game.h"
#include "guest_call.h"

#include <lucent/log.h>

#include <cstdlib>
#include <string>
#include <utility>

namespace tomba::scene {

namespace {

using namespace card;

constexpr std::uint32_t kAreaStartPosition = 0x80078824u; // the entry record into the saved position and sector
constexpr std::uint32_t kPortCheck = 0x8018A1E8u;
constexpr std::uint32_t kRunOp = 0x8018F660u; // CardBrowser_runOp
constexpr std::uint8_t kSaveMode = 1;
constexpr std::uint8_t kSaveOp = 4; // then the write, close, re-read and verify
constexpr std::uint8_t kCardFound = 0;
constexpr std::uint16_t kFieldTransition = 5; // sm[0x4a]
// The card answers at once: the check settles on its second call and the save chain within its delays.
constexpr int kCheckCalls = 4;
constexpr int kOpCalls = 64;

} // namespace

std::optional<std::uint8_t> AreaAutosave::slot(Core &core) {
  Memcard &memcard = core.game->memcard;
  const std::optional<std::string> last = core.game->cardAutosave.fileName();
  for (std::uint8_t number = 0; last && number < kFiles; ++number) {
    const auto name = fileName(number);
    if (*last == name.data() && (memcard.dirFind(name.data()) < 0 || core.game->cardAutosave.owns(name.data()))) {
      return number;
    }
  }
  for (std::uint8_t number = kFiles; number-- > 0;) {
    if (memcard.dirFind(fileName(number).data()) < 0) {
      return number;
    }
  }
  return std::nullopt;
}

void AreaAutosave::loaded(Core &core) {
  due_ = core.mem_r16(core.mem_r32(kStatePtr) + 0x4Au) == kFieldTransition;
}

void AreaAutosave::arrived(Core &core) {
  if (std::exchange(due_, false)) {
    write(core);
  }
}

void AreaAutosave::write(Core &core) {
  Core *c = &core;
  if (c->mem_r8(DevWarp::kLoadMode) != DevWarp::kOrdinaryPlay) {
    return;
  }
  const std::optional<std::uint8_t> number = slot(core);
  if (!number) {
    lucent::warn(
        "autosave", "the card holds every Tomba! 2 file; area {} not autosaved", c->mem_r8(FrameCut::kAreaByte));
    return;
  }
  const auto name = fileName(*number);
  const bool exists = core.game->memcard.dirFind(name.data()) >= 0;
  psx::cpu::callGuestNow(*c, __func__, kAreaStartPosition);

  const std::uint32_t sm = c->mem_r32(kStatePtr);
  const std::uint16_t answer = c->mem_r16(sm + kPageAnswer);
  loadCardCode(core);
  c->mem_w16(sm + kPageAnswer, 0);
  psx::cpu::callGuestNow(*c, __func__, kCardMenuStep, kSaveMode); // CardBrowser_init(1)
  c->mem_w8(kBrowser + kCheckPort, 0);
  c->mem_w8(kBrowser + kCheckPhase, 0);
  for (int call = 0; call < kCheckCalls && c->mem_r8(kBrowser + kLastCheck) == kChecking; ++call) {
    psx::cpu::callGuestNow(*c, __func__, kPortCheck, kBrowser);
  }
  const std::uint8_t check = c->mem_r8(kBrowser + kLastCheck);
  if (check == kChecking) {
    lucent::error("autosave", "the card check raised no event");
    std::abort();
  }

  std::uint8_t result = 0;
  if (check == kCardFound) {
    c->mem_w16(kListCount, 1);
    c->mem_w8(kListNumber, *number);
    c->mem_w8(kListNumber + 1u, exists ? 1u : 0u);
    c->mem_w8(kListNumber + 2u, exists ? 1u : 0u); // 0 creates the file first
    c->mem_w8(kBrowser + kPort, 0);
    c->mem_w8(kBrowser + kListIndex, 0);
    c->mem_w8(kBrowser + kResult, 0);
    c->mem_w8(kBrowser + kOp, kSaveOp);
    for (int call = 0; call < kOpCalls && c->mem_r8(kBrowser + kResult) == 0u; ++call) {
      psx::cpu::callGuestNow(*c, __func__, kRunOp, kBrowser);
    }
    result = c->mem_r8(kBrowser + kResult);
    if (result == 0u) {
      lucent::error("autosave",
                    "the save of {} did not settle in {} op steps (op {})",
                    name.data(),
                    kOpCalls,
                    c->mem_r8(kBrowser + kOp));
      std::abort();
    }
  }
  c->mem_w16(sm + kPageAnswer, answer);
  restoreAreaSlot(core);

  if (result != 1u) {
    lucent::warn("autosave",
                 "area {} not autosaved: card check {}, save result {}",
                 c->mem_r8(FrameCut::kAreaByte),
                 check,
                 result);
    return;
  }
  core.game->cardAutosave.kept(name.data(), kFileBytes);
}

} // namespace tomba::scene
