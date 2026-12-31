#pragma once

#include "debug/debug_menu.h"
#include "game_runtime.h"
#include "guest_widescreen_projection.h"
#include "stock_libcd.h"
#include "stock_libgpu.h"
#include "stock_libgte.h"
#include "stock_pad_buffers.h"
#include "stock_vsync.h"

namespace tomba {

// libgpu's DrawSync and GPU timeout pair in MAIN.EXE.
inline constexpr psx::hle::StockLibgpu::Entries kStockLibgpu{.drawSync = 0x80080F6Cu,
                                                             .timeoutArm = 0x800834A0u,
                                                             .timeoutCheck = 0x800834D4u,
                                                             .timeoutDeadlineWord = 0x800A5ADCu,
                                                             .timeoutFlagWord = 0x800A5AE0u};

// Process-lifetime owner of Tomba! 2's framework-facing behavior.
// The player's aspect, held at 4:3 while the publisher cards show: they are host pictures with no projection. The view
// stops where a room ends (render::RoomSides).
class AspectPolicy final : public psx::present::GuestWidescreenProjection {
public:
  psx::present::PresentationAspect presentationAspect(const Core &core) const override;
  psx::present::PictureBeyondBuffer pictureBeyondBuffer(Core &core) const override;
};

class Runtime final : public psx::game::GameRuntime {
public:
  Runtime();

  void startProgram(Core &core) override;
  void registerOverrides(Game &game) override;
  std::unique_ptr<psx::game::TitleSessionState> createSession(Game &game) override;
  std::unique_ptr<psx::game::FrameDriver> createFrameDriver(Game &game) override;
  void deliverPad(Core &core, const psx::input::PadDelivery &delivery) override;
  std::uint32_t padPorts() const override;
  psx::input::KeyLayout keyLayout() const override;
  psx::input::TouchLayout touchLayout() const override;
  std::uint32_t touchButtonsShown(Core &core) const override;
  psx::input::EscapeStep escapeStep(Core &core) const override;
  bool skippable(Core &core) const override;
  // The pad decoder FUN_800524B4 takes ID 0x73 (type 7) and reads the left stick at buffer +6 and +7.
  bool analogPad() const override {
    return true;
  }
  std::optional<psx::gpu::PacketPoolExtent> packetPool(Core &core) const override;
  bool interpolates() const override;
  bool autosaves() const override {
    return true;
  }
  // Quick saves in the field and its pages; one loads from the title too.
  bool quickSaves() const override {
    return true;
  }
  bool quickSaveReady(Core &core) const override;
  bool quickLoadReady(Core &core) const override;
  bool sealedFrameIsCut(Core &core) const override;
  psx::present::ReplayFrame *replayFrame(Core &core) override;
  psx::present::VisibleLines visibleLines() const override;
  const psx::present::GuestWidescreenProjection *guestWidescreenProjection() const override;
  const psx::present::CropUiLayers *cropUiLayers(Core &core) const override;
  // The text fonts (ui/text_fonts.h), named by the text drawers' glyph packets.
  bool takesDiscMods() const override {
    return true;
  }
  std::span<const psx::present::OutlineFont> outlineFonts(Core &core) const override;
  const psx::present::OutlineGlyphs *outlineGlyphs(Core &core) const override;
  const psx::mods::ModelSlots *modelSlots(Core &core) const override;
  const psx::game::TitleDebugMenu &debugMenu() const override {
    return debugMenu_;
  }
  psx::game::TitleAudio *audio(Core &core) const override;
  psx::state::NativeStatePort *nativeState(Core &core) const override;
  const psx::game::HostIdentity *hostIdentity() const override;
  std::span<const psx::game::TitleIntSetting> titleIntSettings() const override;
  bool offersPresets() const override {
    return true;
  }
  bool offersTitleSettingValue(Core &core, const psx::game::TitleIntSetting &setting, long value) const override;
  const psx::ui::MenuSkin *menuSkin() const override;
  std::optional<psx::present::ArtScene> panelArt(psx::cd::Disc &disc) const override;
  void reportRun(Core &core) const override;

private:
  // FUN_80050B08's init prefix without its scheduler loop.
  void bootInit(Core &core);
  void bindLoadedResident(Core &core);

  DebugMenu debugMenu_;
  psx::hle::StockVSync vsync_;
  psx::cd::StockLibcd libcd_;
  psx::hle::StockLibgpu libgpu_;
  psx::hle::StockLibgte libgte_;
  psx::input::StockPadBuffers pad_;
  AspectPolicy aspectPolicy_;
};

} // namespace tomba
