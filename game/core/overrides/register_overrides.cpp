// game/core/overrides/register_overrides.cpp — Tomba! 2's subsystem-owned native declarations for Runtime.
// Repeating an identical declaration is idempotent; conflicting owners are refused rather than overwritten.
#include "overrides/register_overrides.h"
#include "actor_bump.h"           // class ActorBump — bump response (0x8010EA80)
#include "actor_object_contact.h" // class ActorObjectContact — hit / proximity contact (0x8010E258)
#include "actor_targeting.h"      // class ActorTargeting — acquire a target (0x8001FAE0)
#include "ai/boss_fight.h"        // class BossFight — Evil Pig battles under the boss-fight mod (plan 0076)
#include "assembly_companion.h"   // class AssemblyCompanion — assembly companion idle tick (0x80138A64)
#include "core.h"
#include "engine/engine.h"
#include "entry/session.h"
#include "game.h"
#include "mtx.h"             // class Mtx — libgte matrix leaves (MR_init identity, 0x80051794)
#include "object/sand_pit.h" // class SandPit — the sorting room's sand pit and its one-trip mod (A02 0x80118590)
#include "overrides/native_override_catalog.h"
#include "placed_prop_sm.h"         // class PlacedPropSm — placed scene-prop behaviour (0x80040558)
#include "player/action_modes.h"    // class ActionModes — Tomba action modes 3, 6, 0x10 and their glide gates
#include "player/airborne.h"        // class Airborne — the airborne step, the ledge drop and their suit gates
#include "player/charles.h"         // class Charles — Charles on controller 2 (plan 0064)
#include "player/climb_step.h"      // class ClimbStep — the climb step and the winged boost off a moving climbable
#include "player/cold_field.h"      // class ColdField — area 5's cold field tick and ice crust, their cold gates
#include "player/freeze_touch.h"    // class FreezeTouch — area 4's contact loop and the ice monster's freeze gate
#include "player/hazard_fall.h"     // class HazardFall — the death floor substate and the pit void-out mod (0x800678E8)
#include "player/pig_speech.h"      // class PigSpeech — A07: whether the pigs understand Tomba
#include "player/pipe_area_tick.h"  // class PipeAreaTick — area 1's floor tick and the fluttering Bird's column sink
#include "player/run_speed.h"       // class RunSpeed — the x speed step and its winged and snow-grip gates
#include "player/slope_slide.h"     // class SlopeSlide — mode 0x33 where no area overlay owns it
#include "player/snow_field_tick.h" // class SnowFieldTick — area 4's floor tick and its winged-suit gate
#include "player/updraft_contact.h" // class UpdraftContact — A01 steam vents and A0B updraft lifts, the Squirrel reach
#include "player/water_entry.h"     // class WaterEntry — water landing and the area 0 floor tick, the swim gates
#include "player/weapon_swing.h"    // class WeaponSwing — the aimed weapons' swing starts and the down-attack mod
#include "rope_swing.h"             // class RopeSwing — hanging rope swing + segment bend (0x801281B8)
#include "sway_schedule.h"          // class SwaySchedule — rocking-rate schedule + sway tick (0x8012D27C)
#include "tilt_follower.h"          // class TiltFollower — half-tilt follower leaf (0x80125FE0)
                                    //   + its per-visible-frame rig pose (0x801389C8)
#include "actor_melee_engage.h"     // class ActorMeleeEngage — A00-overlay melee-engage/reposition/arm leaf
#include "actor_sm_reward.h"        // class ActorReward — reward/tally window actor SM family
#include "actor_tomba.h"            // class ActorTomba — Tomba's postInteractWalk sub-handler leaves
#include "actor_zoned_attacker.h"   // class ActorZonedAttacker — 0x8014xxxx zoned-attacker sub-behavior cluster
#include "assembly_rider.h"         // class AssemblyRider — pump arm-end rider per-frame tick (0x80118B10)
#include "backdrop_plane.h"
#include "backdrop_sprites.h"
#include "bridge_rope.h" // class BridgeRope — A00 rope-bridge ropes, flat or round (0x80134064)
#include "chain_model.h"
#include "collision_resolve.h" // class CollisionResolve — actor-vs-object cylinder resolve (0x80023D48)
#include "cube_text_ledger.h"  // class CubeTextLedger — cube-text popup ledger (deactivate/spawn)
#include "cutscene_camera.h" // class CutsceneCamera — resetFollowAccum/pushMode/restoreMode/snapToMasterOffsetY200/orbitTick
#include "demo.h"            // class Demo — DEMO main-menu title cursor sub-machine (registerOverrides)
#include "fx_sprite_anchored.h"
#include "fx_sprite_swarm.h"
#include "gradient_backdrop.h"
#include "graphics_bind.h"         // class GraphicsBind — object render-bind subsystem (recordArrayInit)
#include "ground_footprint.h"      // class GroundFootprint — every area's ground grid gather, opened to the draw window
#include "gte_transform3.h"        // class GteTransform3 — GTE 3-vertex rotate+pack (0x80084250)
#include "hle/libapi_intr.h"       // class LibapiIntr — kernel interrupt-mask primitives (0x80085C9C)
#include "hud_gauge_emitter.h"     // class HudGaugeEmitter — self-contained HUD gauge emitter (0x8004FD30/0x8004FB4C)
#include "letterbox_bars.h"        // class LetterboxBars — cutscene letterbox (0x80026864)
#include "libgpu_draw_env.h"       // class LibgpuDrawEnv — libgpu SetDrawEnv (0x80081FB0)
#include "lit_model_emitter.h"     // class LitModelEmitter — A01/A05/A07/A08 point-lit GT3/GT4 emitters
#include "math/trig.h"             // class Trig — rsin/ratan2/angleCmp override wiring
#include "melee_proximity.h"       // class MeleeProximity — melee-proximity/approach-anchor leaf
#include "narration_scroller.h"    // class NarrationScroller — SOP narration crawl (0x8010C79C)
#include "node_xform.h"            // class NodeXform — per-object child-transform-propagate family
#include "obj_model_view.h"        // class ObjModelView — shared effect-mesh model-view compose leaf (0x800318A0)
#include "open_sea.h"              // class OpenSea — the seaside sea and sky in the grid emitter's place
#include "overlay_ground_gt3gt4.h" // class OverlayGroundGt3Gt4 — A00-overlay GROUND/SCENE GT3/GT4 cluster
#include "overlay_gt3gt4.h"        // class OverlayGt3Gt4 — A00 and A08 model GT3/GT4 packet emitters
#include "area_depth.h"            // class AreaDepth — the mine's per-pixel depth sites
#include "pulley_model.h"          // class PulleyModel — the mine's hanging pulleys as solids (A01 0x80132DC0)
#include "quad_rtpt_submit.h"      // class QuadRtptSubmit — 0x8003xxxx rope/flame quad rotate+RTPT submit
#include "rain_streaks.h"          // class RainStreaks — A08 rain streaks (0x80116904)
#include "render/area_map.h"
#include "render/drop_shadow.h"
#include "render/dust_field.h"
#include "render/fog_model_emitter.h"
#include "render/lava_floor.h"
#include "render/line_strip.h"
#include "render/packed_mesh.h"
#include "render/scaled_sprites.h"
#include "render/scenery_walk.h"
#include "render/subdivided_ground.h"
#include "scene/card_check.h"
#include "scene/card_page_pattern.h"
#include "scene/card_pages.h"
#include "scene/cutscene_fast_forward.h"
#include "scene/scene_events.h" // class SceneEvents — scene-event ARM (FUN_80040B48 sole owner)
#include "screen_fade.h"        // class ScreenFade — full-screen fade leaf (0x8007E9C8)
#include "sop_intro_events.h"   // RegisterSopIntroEventOverrides — SOP intro-cutscene sub-tick/sub-motion/timer cluster
#include "substate_edge_native.h" // class SubstateEdgeLeaves — authored child-oscillator loop (0x801316CC)
#include "sway_model_emitter.h"   // class SwayModelEmitter — A01 sway, scroll and cue emitters
#include "tile_grid_layer.h" // class TileGridLayer — A00-overlay field scroll-wrap + tile-grid sprite emitter (0x8011534C/0x80115598)
#include "title_menu.h"
#include "ui/ui_sprite.h"        // class UiSprite — 2D sprite emitters (0x8007E1B8/0x8007E6DC)
#include "unlit_model_emitter.h" // class UnlitModelEmitter — resident and SOP/A0B/A0C GT3/GT4 emitters
#include "widescreen_margin_quad.h" // class WidescreenMarginQuad — A00-overlay widescreen-margin OT.GT4 emitter (0x8013CDD4)
#include "world/pipe_junction.h" // class PipeJunction — the mine's crossing pipe, both sides open (0x80047B5C)

// Free-function beh_* wide-RE clusters (verified+wired).
namespace tomba {

void RegisterBehToySpawnFamilyOverrides(
    native::NativeOverrideCatalog
        &natives); // game/ai/beh_toy_spawn_family.cpp (0x80127420/801274BC/80127720/8012763C/80127510)
void RegisterEngineAnimLeafOverrides(
    native::NativeOverrideCatalog &natives); // game/core/engine.cpp (0x8004190C animTick / 0x80054D14 walkStart)
void RegisterBehActorTombaProximityCombatOverride(
    native::NativeOverrideCatalog &natives); // game/ai/beh_actor_tomba_proximity_combat.cpp (0x800527C8)

void interact_scan_install(
    native::NativeOverrideCatalog &natives); // game/player/interact_scan.cpp — guest FUN_80024794
void dialog_backdrop_install(
    native::NativeOverrideCatalog &natives); // game/ui/dialog_backdrop.cpp — guest FUN_8007FCC8 (box backdrop)
void compose_tint_gate_install(
    native::NativeOverrideCatalog &natives); // game/render/compose_tint_gate.cpp — guest FUN_8003EF9C
void subpart_walk_install(native::NativeOverrideCatalog &natives); // game/render/subpart_walk.cpp — guest FUN_8003F174
void shared_transform_walk_install(
    native::NativeOverrideCatalog &natives); // game/render/subpart_walk_shared.cpp — guest FUN_8003F07C
void startup_overrides_install(native::NativeOverrideCatalog &natives); // game/scene/startup.cpp
void id_routed_leaves_install(native::NativeOverrideCatalog &natives);  // game/ai/beh_id_routed_dispatch.cpp

void register_engine_overrides(Game &game, native::NativeOverrideCatalog &natives) {
  interact_scan_install(natives);         // interaction scanner: promotes an in-range object to ACTIVATED
  dialog_backdrop_install(natives);       // message-box backdrop rect — LIVE on the dialog path
  UiSprite::registerOverrides(natives);   // 2D sprite emitters and their entry points
  compose_tint_gate_install(natives);     // per-type render gate (render frontier)
  subpart_walk_install(natives);          // sub-part walker (render frontier — last of the per-type list)
  shared_transform_walk_install(natives); // its rigid-node sibling
  Core *c = &game.core;
  // Yield-capable guest work resumes from stored CPU context, not a suspended native C++ stack.
  mathOf(c).registerOverrides(natives);         // GTE matMul/applyMatlv/applyMatrixLV/rotmat/rotX/Y/Z (0x80084110 etc.)
  eng(c).animation.registerOverrides(natives);  // loadFrame/advanceLinkChain/attach/applyFrame (0x80076904 etc.)
  eng(c).areaSlots.registerOverrides(natives);  // primeCountdown/updateCell (0x80074A38/0x8007496C)
  eng(c).musicCoord.registerOverrides(natives); // setGain2 (0x80075D24)
  ActorReward::registerOverrides(natives);      // reward/tally window actor SM family
  tomba::ai::ActorZonedAttacker::registerOverrides(natives); // 0x8014xxxx zoned-attacker sub-behavior cluster
  eng(c).spawn.registerTypedChildOverrides(natives);         // A00-overlay typed-child spawners
  eng(c).releaseTriggerMotion.registerOverrides(natives);    // release-trigger sub-motion cluster
  OverlayGt3Gt4::registerOverrides(natives);                 // A00 and A08 plain GT3/GT4 packet emitters
  OverlayGroundGt3Gt4::registerOverrides(natives);           // A00-overlay GROUND/SCENE GT3/GT4 (0x8013FB88/8013FE58)
  OverlayGroundGt3Gt4::markDepth(game.core);
  Render::markBillboardDepth(game.core);
  render::OpenSea::markDepth(game.core);
  render::ChainModel::markDepth(game.core);
  render::BridgeRope::markDepth(game.core);
  render::PulleyModel::markDepth(game.core);
  render::AreaDepth::mark(game.core);
  TileGridLayer::registerOverrides(
      natives); // A00-overlay field scroll-wrap + tile-grid sprite emitter (0x8011534C/0x80115598)
  render::BackdropPlane::registerOverrides(natives);    // A0E boss arena waterfall plane (0x80110CA4)
  render::GradientBackdrop::registerOverrides(natives); // A0E boss arena sky bands (0x80114178)
  render::BackdropSprites::registerOverrides(natives);  // A0E boss arena background sprites (0x80111E14)
  render::GroundFootprint::registerOverrides(natives);  // every area's ground grid gather, opened to the draw window
  render::SceneryWalk::registerOverrides(natives);      // every area's ground cells, and SOP's (0x801401B8, 0x80109FE0)
  WidescreenMarginQuad::registerOverrides(natives); // A00-overlay widescreen-margin OT.GT4 quad emitter (0x8013CDD4)
  ObjModelView::registerOverrides(natives);         // shared effect-mesh model-view compose into GTE CR0-7 (0x800318A0)
  render::PackedMesh::registerOverrides(natives);   // packed-mesh writer (0x80027768)
  render::DropShadow::registerOverrides(natives);   // actor drop shadow (0x8002AB5C)
  HudGaugeEmitter::registerOverrides(natives);      // self-contained HUD gauge emitter (0x8004FD30/0x8004FB4C)
  render::PulleyModel::registerOverrides(natives);  // A01 hanging pulleys, flat or solid (0x80132DC0)
  render::BridgeRope::registerOverrides(natives);   // A00 rope-bridge ropes (0x80134064)
  QuadRtptSubmit::registerOverrides(natives);       // rope/flame quad rotate+RTPT submit (0x8003B054/8003B320)
  tomba::render::LitModelEmitter::registerOverrides(natives);   // A01/A05/A07/A08 point-lit GT3/GT4 emitters
  tomba::render::UnlitModelEmitter::registerOverrides(natives); // resident and SOP/A0B/A0C GT3/GT4 emitters
  tomba::render::SwayModelEmitter::registerOverrides(natives);  // A01 sway, scroll and cue GT3/GT4 emitters
  NarrationScroller::registerOverrides(natives);                // SOP narration crawl (0x8010C79C)
  RainStreaks::registerOverrides(natives);                      // A08 rain streaks (0x80116904)
  tomba::render::DustField::registerOverrides(natives);         // A0B dust field (0x801110BC), A04 snow
  tomba::render::LavaFloor::registerOverrides(natives);         // A01 lava floor (0x801311FC)
  tomba::render::SubdividedGround::registerOverrides(natives);  // A03 ground GT4 (0x80110290)
  tomba::render::FogModelEmitter::registerOverrides(natives);   // A04 and A05 fogged GT3/GT4 emitters
  tomba::render::LetterboxBars::registerOverrides(natives);     // cutscene letterbox bars (0x80026864)
  CutsceneFastForward::registerOverrides(natives);              // held Square: a cutscene runs faster (0x8007D594)
  ScreenFade::registerOverrides(natives);                       // full-screen fade (0x8007E9C8)
  NodeXform::registerOverrides(natives);                        // child-transform-propagate family
                                         // (0x800517BC/80051300/80051464/80051C8C/80051B34/80051614/80051D90/80051D20)
  GraphicsBind::registerOverrides(natives); // recordArrayInit (0x800519E0)
  eng(c).cull.registerOverrides(
      natives); // cullWrapper family (0x8007778C/800777FC/80077ACC/800779D0/80077A4C/800778E4)
  eng(c).collision.registerOverrides(
      natives); // field-collision leaf cluster (0x80045810/80048034/80048134/80048360/80049760)
  eng(c).bgSceneTransitionSm.registerOverrides(natives); // BG scene-transition opcode leaves (0x80042758/80042884)
  eng(c).audioDispatch.registerOverrides(natives);       // field-audio BGM start/override leaves (0x80075024/80075070)
  eng(c).sfx.registerOverrides(natives);                 // SFX trigger wrapper (0x80074810)
  eng(c).songSwitch.registerOverrides(natives);          // song switcher (0x80074BF8, 0x80074E48)
  SceneEvents::registerOverrides(natives); // scene-event ARM FUN_80040B48 (sole owner; deduped from cube_text_ledger)
  CubeTextLedger::registerOverrides(natives); // cube-text popup ledger deactivate/spawn (0x80040C00/80040AA4)
  tomba::player::ActorTomba::registerOverrides(
      natives);                                 // postInteractWalk sub-handlers (0x80020364/800205CC/800235A0/80022C78)
  ActorMeleeEngage::registerOverrides(natives); // A00-overlay melee-engage/reposition/arm leaf (0x80112188)
  MeleeProximity::registerOverrides(natives);   // melee-proximity/approach-anchor leaf (0x8001F9DC)
  tomba::camera::CutsceneCamera::registerOverrides(
      natives); // reset/push/restore/snap/orbit camera-mode leaves (0x8006E8F8/8006E1C0/8006E1E4/8006EA00/8006EF38)
  RegisterBehToySpawnFamilyOverrides(
      natives);                             // toy/child spawner leaves (0x80127420/801274BC/80127720/8012763C/80127510)
  RegisterEngineAnimLeafOverrides(natives); // Engine::animTick/walkStart fallthrough native-ize (0x8004190C/80054D14)
  Trig::registerOverrides(natives); // Trig::rsin/ratan2/angleCmp fallthrough native-ize (0x80083E80/80085690/80077768)
  Mtx::registerOverrides(natives);  // MR_init identity-matrix leaf (0x80051794)
  startup_overrides_install(natives);          // Engine::allocRecordForSelector (0x8008913C)
  id_routed_leaves_install(natives);           // id-routed state-1 common tail (0x80122BF4)
  PlacedPropSm::registerOverrides(natives);    // placed scene-prop behaviour handler (0x80040558)
  ActorTargeting::registerOverrides(natives);  // acquire a target: reach, band, arc (0x8001FAE0)
  BossFight::registerOverrides(natives);       // Evil Pig tick and Tomba contact per arena (plan 0076)
  PipeJunction::registerOverrides(natives);    // A01's crossing pipe, both sides open (0x80047B5C)
  SandPit::registerOverrides(natives);         // the sorting room's sand pit; one-trip mod (A02 0x80118590)
  HazardFall::registerOverrides(natives);      // death floor substate; pit void-out mod (0x800678E8)
  Airborne::registerOverrides(natives);        // airborne step and ledge drop; suit gates (0x800574E0, 0x80056C00)
  ActionModes::registerOverrides(natives);     // action modes 3, 6, 0x10; glide gates
  SlopeSlide::registerOverrides(natives);      // mode 0x33 where no area overlay owns it
  WaterEntry::registerOverrides(natives);      // water landing, A00 floor tick; swim gates
  player::Charles::registerOverrides(natives); // Tomba_biteStart, taken for Charles's block in his contact pass
  WeaponSwing::registerOverrides(
      natives);                         // swing starts; down-attack mod (0x80069BEC, 0x8006B124, 0x8006923C, plan 0079)
  RunSpeed::registerOverrides(natives); // x speed step; winged steer and snow grip gates (0x80055FBC)
  ColdField::registerOverrides(natives);      // A05 cold field tick and ice crust; cold gates (0x8010A854, 0x8012E454)
  ClimbStep::registerOverrides(natives);      // climb step; winged boost (0x80062A30)
  FreezeTouch::registerOverrides(natives);    // A04 contact loop; freeze gate (0x8010F1CC)
  SnowFieldTick::registerOverrides(natives);  // A04 floor tick; winged-suit gate (0x8010B024)
  PigSpeech::registerOverrides(natives);      // A07 (0x80130CF8, D44, D80, DD8)
  UpdraftContact::registerOverrides(natives); // A01 vents (0x8010D90C), A0B updraft (0x8010A93C)
  PipeAreaTick::registerOverrides(natives);   // A01 floor tick; flutter sink (0x8010C7BC)
  ActorBump::registerOverrides(natives);      // actor bump: interact / push apart / recoil (0x8010EA80)
  ActorObjectContact::registerOverrides(natives); // actor-vs-object hit / proximity contact (0x8010E258)
  RopeSwing::registerOverrides(natives);          // hanging rope: spring swing + per-segment bend (0x801281B8)
  TiltFollower::registerOverrides(natives);       // pitch at half the owner sub-part's tilt (0x80125FE0)
  SwaySchedule::registerOverrides(natives);       // rocking-rate schedule, then the per-type sway (0x8012D27C)
  AssemblyCompanion::registerOverrides(
      natives); // companion rig pose (0x801389C8, A00-scoped); idle tick (0x80138A64) stays resident (issue 0015)
  AssemblyRider::registerOverrides(
      natives); // per-frame tick of the rider on a seaside pump's arm-end (0x80118B10, area 0)
  SubstateEdgeLeaves::registerOverrides(natives); // authored A00 child-oscillator loop (0x801316CC)
  CollisionResolve::registerOverrides(natives);   // actor-vs-object cylinder collision resolve (0x80023D48)
  tomba::LibapiIntr::registerOverrides(
      natives); // libapi SetIntrMask (0x80085C9C) — I_MASK swap through libapi's hw-pointer table
  LibgpuDrawEnv::registerOverrides(
      natives); // libgpu SetDrawEnv (0x80081FB0): DRAWENV -> DR_ENV packet compiler, 2x/frame
  GteTransform3::registerOverrides(natives);             // GTE 3-vertex rotate+pack (0x80084250)
  Render::registerOverrides(natives);                    // field and room draw orchestrators (0x8003F9A8/0x8003FA44)
  render::ScaledSprites::registerOverrides(natives);     // scaled sprite-record writer (0x80027A4C)
  render::LineStrip::registerOverrides(natives);         // A08 node line strip (0x80117E84)
  render::AreaMap::registerOverrides(natives);           // A02/A07 area map and player marker
  FxSpriteSwarm::registerOverrides(natives);             // per-particle sprite emitter (0x800281EC)
  FxSpriteAnchored::registerOverrides(natives);          // anchored sprite emitters (0x80027CB4 and its variants)
  RegisterBehActorTombaProximityCombatOverride(natives); // enemy-vs-Tomba proximity-combat FSM (0x800527C8)
  eng(c).sequencer.registerOverrides(natives);           // libsnd SsSeqCalled cluster (0x80090BD0 etc.)
  eng(c).script.registerOverrides(
      natives); // cutscene-script opcodes 05/06/34/36/31 (0x80042090/800420AC/80042E10/80043108/80041468)
  RegisterSopIntroEventOverrides(
      natives); // SOP intro-cutscene sub-tick/sub-motion/timer cluster
                // (0x8010AF60/8010B078/8010B11C/8010B2D4/8010B44C/8010BEAC/8010B588); see issue 0015
  Demo::registerOverrides(natives); // title menu sub-machine (0x8010696C)
  TitleMenu::registerOverrides(natives);
  scene::CardCheck::registerOverrides(natives);
  scene::CardPagePattern::registerOverrides(natives);
  scene::CardPages::registerOverrides(natives);
}

} // namespace tomba
