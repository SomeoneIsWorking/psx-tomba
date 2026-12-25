// The card browser's check page, CRD 0x8018DC2C: "Checking MEMORY CARD..." until both ports' checks settle; and its
// port check and card operation step, which every browser step runs first.
#pragma once

class Core;

namespace tomba::native {
class NativeOverrideCatalog;
} // namespace tomba::native

namespace tomba::scene {

class CardCheck {
public:
  // CRD 0x8018DC2C(browser): retail holds the page 11 frames before it waits on the ports; this waits only on them.
  static void step(Core *core);
  // CRD 0x8018A1E8(browser): polls one port's card (_card_info, then TestEvent on its events) and returns the last
  // settled result, browser+0x41. A replay of the page returns that result as the frame left it: the poll is the
  // frame's own and its BIOS calls cannot be put back.
  static void checkPort(Core *core);
  // CRD 0x8018F660(browser): steps the browser's card operation (op +0x3F: open, read, write, directory scan) and sets
  // its result +0x3E when it ends. A replay of the page runs no step of it: the operation is the frame's, its BIOS
  // file calls cannot be put back, and the browser step cleared +0x3E (busy) before calling it.
  static void runOp(Core *core);

  // MAIN 0x8007BF20(mode, in game): the pages' load machine as GAME's own pages call it. A replay only draws
  // (replayCardPage).
  static void loadMachine(Core *core);

  static void registerOverrides(native::NativeOverrideCatalog &natives);
};

} // namespace tomba::scene
