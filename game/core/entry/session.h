// game/core/entry/session.h — Tomba! 2's per-Core state and its accessors (eng, fade, rngOf, ...).
#pragma once

#include "ai/boss_fight.h"
#include "audio/audio.h"
#include "audio/music_list.h"
#include "audio/native_music.h"
#include "cd/engine_cd.h"
#include "core.h"
#include "core/debug/verification_counters.h"
#include "core/engine/engine.h"
#include "core/entry/settings.h"
#include "core/entry/title_state.h"
#include "core/frame/boot_cards.h"
#include "core/frame/draw_replay.h"
#include "core/overrides/native_override_catalog.h"
#include "core/sched/scheduler.h"
#include "game.h"
#include "game_runtime.h"
#include "items/inventory.h"
#include "math/gte_math.h"
#include "math/mtx.h"
#include "math/rng.h"
#include "math/trig.h"
#include "render.h"
#include "render/better_fire.h"
#include "render/better_lava.h"
#include "render/bridge_rope.h"
#include "render/crop_layers.h"
#include "render/clipped_ground.h"
#include "render/far_ground.h"
#include "render/fence_slab.h"
#include "render/ladder_model.h"
#include "render/player_model.h"
#include "render/replay_clock.h"
#include "render/screen_fade.h"
#include "render/shore_water.h"
#include "render/sky_clouds.h"
#include "render/subdivided_ground.h"
#include "render/water_surface.h"
#include "scene/cutscene_fast_forward.h"
#include "ui/items_tab.h"

#include <memory>

namespace tomba {

// Created with each Game (Runtime::createSession) and destroyed with it.
class Session final : public psx::game::TitleSessionState {
public:
  explicit Session(Core &core);

  const Settings settings = Settings::fromCVars();
  // The movies play unless PSXPORT_NO_FMV ends each at its own end.
  bool playsMovies() const {
    return !settings.skipMovies;
  }
  Engine engine;
  DrawReplay drawReplay{engine.graphicsBind.records}; // gameplay in-betweens, the field draw replayed
  render::CropLayers cropLayers;
  VerificationCounters verification;
  ScreenFade screenFade;
  Rng rng;
  Trig trig;
  Math math;
  Mtx mtx;
  Inventory inventory;
  ItemsTab itemsTab;
  CutsceneFastForward cutsceneFastForward;
  NativeMusic native_music; // mixed over the SPU by `audio`
  MusicList music_list;     // the Sound Test catalogue and the area BGM driver
  std::unique_ptr<Render> render;
  render::GroundClipTally groundClip;
  render::FarGround farGround;                      // the ground past the ordering table's depth, for SceneryWalk
  render::ClippedGround clippedGround;              // the ground polygons the console drops beside the eye
  render::ShoreWater shoreWater;                    // the shore water records the ground emitter draws, for OpenSea
  render::ReplayClock skyClock{render::kFrameTick}; // the frame tick OpenSea's clouds drift by
  render::SkyClouds skyClouds;                      // OpenSea's clouds, their forms built from the backdrop's sprites
  render::FenceSlab fenceSlab;       // the entity loop's fence records as slabs, under ModSettings::solidObjects
  render::LadderModel ladderModel;   // the entity loop's ladder records as rails and rungs, likewise
  render::BridgeRope bridgeRope;     // A00's bridge ropes round, each to its pulley, likewise
  render::WaterSurface waterSurface; // its water surface records, under ModSettings::betterWater
  render::BetterFire betterFire;     // its flames, under ModSettings::betterFire
  render::BetterLava betterLava;     // A01's lava floor, under ModSettings::betterLava
  render::PlayerModel playerModel;   // Tomba from a visual pack's meshes (psxport plan 0204)
  BossFight bossFight;               // an Evil Pig's hit points and stun, under ModSettings::bossFights
  EngineCd cd;
  sched::Scheduler scheduler; // after `cd`, which it holds slot 2 for
  BootCards bootCards;        // the publisher cards before the first game frame
  TitleState titleState{cd, scheduler, drawReplay, bootCards, bossFight};
  Audio audio;
  native::NativeOverrideCatalog nativeOverrides;
};

} // namespace tomba

namespace tomba {

inline tomba::Session &sessionOf(Core *c) {
  return static_cast<tomba::Session &>(*c->game->sessionState);
}

inline Engine &eng(Core *c) {
  return sessionOf(c).engine;
}
inline ScreenFade &fade(Core *c) {
  return sessionOf(c).screenFade;
}
inline Rng &rngOf(Core *c) {
  return sessionOf(c).rng;
}
inline Trig &trigOf(Core *c) {
  return sessionOf(c).trig;
}
inline Math &mathOf(Core *c) {
  return sessionOf(c).math;
}
inline Mtx &mtxOf(Core *c) {
  return sessionOf(c).mtx;
}
inline Inventory &inv(Core *c) {
  return sessionOf(c).inventory;
}
inline Render *rend(Core *c) {
  return sessionOf(c).render.get();
}

} // namespace tomba
