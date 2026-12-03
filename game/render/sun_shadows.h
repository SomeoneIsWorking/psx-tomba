// game/render/sun_shadows.h — the seaside field's sun, which its shadows are cast from (plans 0069, 0073,
// ModSettings::sunShadows).
//
// The sun's camera looks along the sun at what the field camera looks at, from three camera distances back along it.
// Its scene holds the area's ground map, and the field draw places each render record it dispatches
// (ShadowCasters::place). OpenSea names the scene in the real draw's record with the camera that draw goes through.
#pragma once

#include "render/shadow_casters.h"
#include "shadow_scene.h"

namespace tomba::render {

class SunShadows final : public psx::present::ShadowAim {
public:
  [[nodiscard]] std::optional<psx::present::ShadowScene> scene(Core &core) override;
  [[nodiscard]] std::optional<psx::present::ShadowLight> aim(Core & /*core*/,
                                                             psx::present::GuestRedraw & /*redraw*/) const override {
    return std::nullopt;
  }
  [[nodiscard]] ShadowCasters &casters() {
    return casters_;
  }

private:
  ShadowCasters casters_;
};

} // namespace tomba::render
