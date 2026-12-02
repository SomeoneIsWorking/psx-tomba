#pragma once

#include "debug/auto_drive.h"
#include "debug/dev_control.h"
#include "frame/frame_diagnostics.h"
#include "game_runtime.h"

#include <cstdint>

class Game;

namespace tomba {

// FUN_80050B08's loop state and the libgpu entry it alone calls (docs/re/frame-loop.md).
inline constexpr uint32_t kBufferParityAddress = 0x1F800135u; // u8, 0 or 1
inline constexpr uint32_t kPresentStateAddress = 0x1F80019Cu; // u8, see PresentState
inline constexpr uint32_t kPutDispEnv = 0x8008179Cu;
inline constexpr uint32_t kPutDrawEnv = 0x800815D0u;
inline constexpr uint32_t kClearOTagR = 0x80081458u;
// The two display buffers: env pair and ordering table, kDisplayBufferStride apart.
inline constexpr uint32_t kDisplayBufferBase = 0x800E80A8u;
inline constexpr uint32_t kDisplayBufferStride = 0x2070u;
inline constexpr uint32_t kOtEntries = 0x800u;
// The id both display buffers' ordering tables are named under for the frame record.
inline constexpr uint16_t kOtTable = 0;
inline constexpr uint32_t kDispEnvOffset = 0x2000u;
inline constexpr uint32_t kDrawEnvOffset = 0x2014u;
inline constexpr uint32_t kOtHeadOffset = 0x1FFCu;

// What a loop pass does after its vblank gate, keyed by kPresentStateAddress.
enum class PresentState : uint8_t {
  Present = 0, // PutDispEnv, PutDrawEnv, DrawOTag, flip, ClearOTagR the new buffer
  Hold = 1,    // nothing
  Swap = 2,    // PutDispEnv, state = Hold, flip
  Clear = 3,   // ClearOTagR the current buffer
};

// One pass of Tomba! 2's retail main loop (FUN_80050B08) per logic frame; the framework repeats it.
class FrameDriver final : public psx::game::FrameDriver {
public:
  explicit FrameDriver(Game &game);

  // The loop prologue at 0x80050C50: first packet pool, current buffer, its OT cleared.
  static void enterLoop(Core &core);
  // The current buffer's OT head, where the present's DrawOTag walk begins.
  static uint32_t otHead(Core &core);

  void stepFrame(Core &core, uint32_t frame) override;

  // The publisher cards precede the game's own first frame.
  bool pastBootPrefix() const override;

  DevControl &devControl() {
    return devControl_;
  }

private:
  struct PassRole {
    bool commits; // presents the record the last drawing pass built
    bool draws;   // sends its OT to the GPU
    bool audible; // ticks the sequencer and the SPU: one pass a presented frame
  };
  // One pass of FUN_80050B08.
  void runPass(Core &core, uint32_t frame, PassRole role);

  Game *game_;
  AutoDrive autoDrive_;
  DevControl devControl_;
  FrameDiagnostics diagnostics_;
};

} // namespace tomba
