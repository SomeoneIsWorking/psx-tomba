// game/render/chain_model.h — ChainModel: A01's chains (FUN_80128B08) as round links under ModSettings::solidObjects
// (plan 0071).
#pragma once

#include "list_job.h"

struct Core;

namespace tomba::render {

class ChainModel {
public:
  // FUN_80128B08 draws a chain as one GT4 per kPitch of its length, each a picture of a face-on link between the halves
  // of two side-on ones, through FUN_80133F38.
  static constexpr int kPitch = 0x50;
  // The last piece's length, which closes the lowest link.
  static constexpr int kEnd = 0x32;

  // One of those pieces (`call` as FUN_80133F38 takes it) as a side-on link at its top and a face-on link at its
  // middle, as host packets after their OT slots; the end piece as the side-on link alone. False, nothing drawn, for a
  // piece of another length or when the host packets are full. True for a piece out of view too: the guest takes a
  // drop as leave to skip the next piece, and it drops one seen edge-on, whose links still show.
  static bool draw(Core &core, const ListCall &call);
  // The links' own draw site, host-only (no guest function starts at an odd address): each tests and writes depth.
  static constexpr std::uint32_t kSite = 0x80133F39u;
  static void markDepth(Core &core);
};

} // namespace tomba::render
