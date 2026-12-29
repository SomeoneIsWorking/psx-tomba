#pragma once

#include "game_runtime.h"
#include "stock_libcd.h"
#include "stock_libgte.h"
#include "stock_pad_buffers.h"
#include "stock_vsync.h"
#include "tomba1/game/core/debug/debug_menu.h"
#include "tomba1/game/render/painted_room.h"

#include <cstdint>
#include <memory>
#include <span>

namespace tomba1 {

class Runtime final : public psx::game::GameRuntime {
public:
  Runtime();

  void startProgram(Core &core) override;
  void registerOverrides(Game &game) override;
  std::unique_ptr<psx::game::TitleSessionState> createSession(Game &game) override;
  std::unique_ptr<psx::game::FrameDriver> createFrameDriver(Game &game) override;
  void deliverPad(Core &core, const psx::input::PadDelivery &delivery) override;
  psx::input::PadPacket padAnswer(Core &core, const psx::input::PadPacket &packet) override;
  // The pad decoder FUN_80028D70 takes ID 0x73 (type 7) and reads the left stick at buffer +6 and +7 on port 1;
  // PadMode answers as a digital pad while the player steers with the d-pad.
  bool analogPad() const override {
    return true;
  }
  psx::input::KeyLayout keyLayout() const override;
  psx::input::TouchLayout touchLayout() const override;
  std::span<const psx::game::TitleIntSetting> titleIntSettings() const override;
  bool offersPresets() const override {
    return true;
  }
  const psx::ui::MenuSkin *menuSkin() const override;
  void stockCdReadLanded(Core &core, const psx::cd::StockReadLanding &landing) override;
  const psx::present::GuestWidescreenProjection *guestWidescreenProjection() const override;
  std::optional<psx::present::ArtScene> panelArt(psx::cd::Disc &disc) const override;
  const psx::game::HostIdentity *hostIdentity() const override;
  psx::present::VisibleLines visibleLines() const override;
  // Area arrivals autosave through Game::cardAutosave (AreaAutosave).
  bool autosaves() const override {
    return true;
  }
  // Quick saves in the field and its pages; one loads from the title too.
  bool quickSaves() const override {
    return true;
  }
  bool quickSaveReady(Core &core) const override;
  psx::input::EscapeStep escapeStep(Core &core) const override;
  bool skippable(Core &core) const override;
  bool quickLoadReady(Core &core) const override;
  psx::state::NativeStatePort *nativeState(Core &core) const override;
  const psx::game::TitleDebugMenu &debugMenu() const override {
    return debugMenu_;
  }

private:
  DebugMenu debugMenu_;
  psx::hle::StockVSync vsync_;
  psx::cd::StockLibcd libcd_;
  psx::hle::StockLibgte libgte_;
  psx::input::StockPadBuffers pad_;
  PaintedRoomProjection widescreenPolicy_;
};

} // namespace tomba1
