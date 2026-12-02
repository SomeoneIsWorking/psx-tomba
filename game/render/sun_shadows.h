// game/render/sun_shadows.h — the seaside field's draw aimed at its sun, which its shadows are cast from (plan 0069,
// ModSettings::sunShadows).
//
// The camera's look-at (FUN_8006D02C) builds the view the draw reads from the eye and target words: the aim keeps the
// target and moves the eye out along the sun, then runs the look-at, so the field draws itself as the sun sees it.
// OpenSea names the scene in the real draw's record with the camera that draw goes through.
#pragma once

#include "shadow_scene.h"

namespace tomba::render {

class SunShadows final : public psx::present::ShadowAim {
public:
  [[nodiscard]] std::optional<psx::present::ShadowLight> aim(Core &core,
                                                             psx::present::GuestRedraw &redraw) const override;
};

} // namespace tomba::render
