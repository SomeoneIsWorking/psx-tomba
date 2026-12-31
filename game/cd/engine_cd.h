// engine_cd.h — Tomba! 2's CD overrides and the XA voice/BGM clip state they keep per session.
#pragma once

#include <lucent/log.h>

#include <array>
#include <cstdint>

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba {

// The engine's own CD glue (FUN_8001Cxxx/FUN_8001Dxxx) and the libcd read primitive it builds on, as
// resident overrides. No CD interrupt is raised.
class EngineCd {
public:
  // The mark the game gives a playing clip in 0x800BE0E4 (the table at 0x80010058, by flags bits 1-2). The dialog
  // box waits for Voice to clear before a timed page, the mixer picks the volume by it.
  enum class Kind : std::uint8_t {
    Voice = 0x02,
    AreaMusic = 0x04,
    SceneMusic = 0x08,
  };
  // An XA clip as FUN_8001D2A8 names it: channel and LBA span; a looping clip is area music.
  struct Clip {
    std::uint8_t channel = 0;
    std::uint32_t start = 0;
    std::uint32_t end = 0;
    bool loop = false;
    Kind kind = Kind::Voice;
  };
  // A looping area-music clip held back during a dialog tone and replayed after it.
  struct DeferredMusic {
    bool pending = false;
    std::uint8_t channel = 0;
    std::uint32_t start = 0;
    std::uint32_t end = 0;
  };

  explicit EngineCd(Core &core) : core_(core) {}

  // Declares the CD overrides in the resident catalog.
  static void declareOverrides(native::NativeOverrideCatalog &natives);

  // FUN_8001CF00(on): CD-to-SPU mixing; Beetle's SPU mixes XA only with it on.
  void toSpuMix(bool on);
  // FUN_800898A0's success path: the four CD event callbacks installed, no controller handshake.
  void hleInit();
  // The CD fade and XA lifecycle on change (`PSXPORT_DEBUG=cd_override`).
  void audioTrace(const char *tag);

  DeferredMusic &deferredMusic() {
    return deferredMusic_;
  }
  const DeferredMusic &deferredMusic() const {
    return deferredMusic_;
  }

  // Streams `clip` and holds voice task slot 2 for it; the clip already streaming is not restarted. While the scene
  // script holds clips back (0x1F800233), it waits silent until `stepVoiceTask` sees it released, so a line starts
  // with its text.
  void playClip(const Clip &clip);
  // Stops the stream or the waiting clip and releases slot 2.
  void stopClip();
  // FUN_8001CFC8, the voice task, for one turn of slot 2: starts a waiting clip, ends one the game asked to end
  // (FUN_8001CF78: a page turned, a scene over, the pause menu) or that has run out. False when no clip has the slot.
  bool stepVoiceTask();
  // A clip is streaming or waiting to be let go.
  bool holdsVoiceSlot() const {
    return holdsVoiceSlot_;
  }
  // After a state is loaded the marks follow the clip that is streaming here.
  void adoptRestored();

private:
  void begin(const Clip &clip);
  [[nodiscard]] bool heldBack() const;
  [[nodiscard]] bool endAsked() const;

  Core &core_;
  DeferredMusic deferredMusic_;
  Clip clip_;
  bool holdsVoiceSlot_ = false;
  bool waiting_ = false; // clip_ is held back by the scene script
  // tgt cur mas 19a 137 song act loop gate
  std::array<int, 9> traced_{1 << 30};
  lucent::Channel traceChannel_{"cd_override"};
};

} // namespace tomba
