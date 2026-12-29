// game/render/pulley_model.cpp — PulleyModel, see pulley_model.h.
#include "pulley_model.h"

#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "depth_test.h"
#include "emit_memory.h"
#include "entry/mod_settings.h"
#include "execution_exit.h"
#include "horizontal_visibility_cull.h"
#include "model_packet.h"
#include "native_dispatch.h"
#include "round_bar.h"
#include "trig.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

namespace tomba::render {

namespace {

using math::Vec3;

constexpr std::uint32_t kRecords = 0x10u;    // a model's records, after its counts (GT3 | GT4 << 16)
constexpr std::uint32_t kNode = 0x1F80028Cu; // the object being drawn
constexpr std::uint32_t kParts = 8u;         // its part count
constexpr std::uint8_t kPartsWithoutCable = 2u;

// How the drawer cues a model (kDraw): toward black by the object's distance from the light while the lamp is lit, else
// not at all in one state, else toward a deep red by each corner's depth.
constexpr std::uint32_t kLampLit = 0x800BF873u; // u8
constexpr std::uint32_t kPlain = 0x800BF816u;   // u8
constexpr std::uint32_t kPlace = 0x2Eu;         // the object's s16 x, y, z, four bytes apart
constexpr std::uint32_t kLightAt = 0x1F800160u; // s16 x, y, z
constexpr Vec3 kFarRed{80.0, 0.0, 0.0};

// What each model starts with: its counts, its first record's CLUT and first corner.
struct Mark {
  std::uint32_t counts;
  std::uint16_t clut;
  std::array<std::int16_t, 3> corner;
};
constexpr Mark kStrap{.counts = 4u | (8u << 16u), .clut = 0x3873u, .corner = {19, 16, 0}};
constexpr Mark kWheel{.counts = 4u << 16u, .clut = 0x3DFFu, .corner = {-107, -89, -42}};
constexpr Mark kCable{.counts = 2u << 16u, .clut = 0x3873u, .corner = {-8, 0, 0}};

bool is(const psx::present::EmitMemory &memory, std::uint32_t model, const Mark &mark) {
  const ModelCorner &first = ((mark.counts & 0xFFFFu) != 0u ? kModelGt3 : kModelGt4).corners[0];
  const std::uint32_t record = model + kRecords;
  return memory.mem_r32(model) == mark.counts && memory.mem_r16(record + first.uv + 2u) == mark.clut &&
         memory.mem_r16s(record + first.x) == mark.corner[0] && memory.mem_r16s(record + first.y) == mark.corner[1] &&
         memory.mem_r16s(record + first.z) == mark.corner[2];
}

constexpr std::uint16_t uv(int u, int v) {
  return static_cast<std::uint16_t>(u + (v * 0x100));
}

// The cable's art is a round bar's shading across u, plain along v.
constexpr BarArt kCableArt{
    .page = 0x000Au, .clut = 0x3873u, .uv = {uv(128, 250), uv(134, 250), uv(128, 254), uv(134, 254)}};
constexpr double kCableRadius = 8.0;
constexpr double kCableLength = 777.0;
// The pair without one hangs higher in the cave than the others: its cable runs on into the dark over it.
constexpr double kAddedCableLength = 3.0 * kCableLength;

// The strap: a band 38 wide bent over the wheel, its arms outside the cheeks.
constexpr BarArt kStrapArt{
    .page = 0x0009u, .clut = 0x3873u, .uv = {uv(192, 232), uv(198, 232), uv(192, 254), uv(198, 254)}};
constexpr double kStrapHalf = 19.0;
constexpr double kStrapThick = 7.0;
constexpr double kArm = 52.0;
constexpr std::array<std::array<double, 2>, 5> kStrapPath{
    {{178.0, -kArm}, {44.0, -kArm}, {0.0, 0.0}, {44.0, kArm}, {178.0, kArm}}}; // y, z along the band's outside

// A cheek: the art's outline in its texels, clockwise as seen, on its 46 by 39 texel box.
constexpr double kArtWidth = 46.0;
constexpr double kArtHeight = 39.0;
constexpr std::array<std::array<double, 2>, 26> kOutline{
    {{20, 2.3}, {28, 2.3}, {33, 4.5},  {38, 7.5},  {42, 12},     {45, 17},   {46, 22},   {46, 27},   {45, 31},
     {43, 35},  {40, 38},  {36, 38.5}, {32, 37.5}, {28.5, 35.3}, {24, 34.8}, {19, 35.3}, {15, 37.5}, {11, 38.5},
     {7, 38},   {4, 35},   {2, 31},    {1, 27},    {1.3, 21},    {2.5, 16},  {6, 10.5},  {13, 4.7}}};
constexpr std::array<double, 2> kArtX{-107.0, 90.0};
constexpr std::array<double, 2> kArtY{-89.0, 75.0};
constexpr double kCheek = 42.0; // its distance from the wheel's middle
constexpr double kCheekHalf = 5.0;
constexpr double kSideLight = 0.7; // a cheek's cut edge against its face

// The guest records' own shading, top to bottom.
using Shade = std::array<double, 2>;
constexpr Shade kCheekOutside{0.93, 0.4};
constexpr Shade kCheekInside{0.53, 0.13};
constexpr Shade kCableShade{0.66, 0.0}; // from the pulley up into the dark
constexpr Shade kStrapArm{0.53, 1.06};  // from its foot to the bend
constexpr Shade kStrapTop{1.06, 0.66};  // from the bend to its middle
constexpr Shade kStrapInside{0.2, 0.2};
constexpr Shade kStrapEdge{0.4, 0.4};

constexpr Vec3 kHub{-4.0, -7.0, 0.0};
constexpr double kDrumRadius = 46.0;
constexpr int kDrumSides = 16;
constexpr double kAxleRadius = 12.0;
constexpr double kAxleHalf = 62.0;

Vec3 inCheek(const std::array<double, 2> &texel, double z) {
  return {kArtX[0] + (kArtX[1] - kArtX[0]) * texel[0] / kArtWidth,
          kArtY[0] + (kArtY[1] - kArtY[0]) * texel[1] / kArtHeight,
          z};
}

// A flat face with outward normal `out`, when the eye is on its side; `shade` at its first two corners and its last.
void faceOut(const RoundBars &bars,
             const Vec3 &eye,
             const BarArt &art,
             const std::array<Vec3, 4> &at,
             const Vec3 &out,
             const Shade &shade) {
  const Vec3 middle = math::scale(math::add(math::add(at[0], at[1]), math::add(at[2], at[3])), 0.25);
  if (math::dot(out, math::subtract(eye, middle)) > 0.0) {
    bars.face(art, at, {shade[0], shade[0], shade[1], shade[1]});
  }
}

void drawWheel(const RoundBars &bars, const psx::present::EmitMemory &memory, std::uint32_t model, const Vec3 &eye) {
  const std::uint32_t record = model + kRecords;
  BarArt art{.page = memory.mem_r16(record + kModelGt4.corners[1].uv + 2u), .clut = kWheel.clut};
  for (std::size_t i = 0; i < art.uv.size(); ++i) {
    art.uv.at(i) = memory.mem_r16(record + kModelGt4.corners.at(i).uv);
  }
  for (const double side : {-kCheek, kCheek}) {
    for (const double turn : {-1.0, 1.0}) {
      const double z = side + turn * kCheekHalf;
      faceOut(bars,
              eye,
              art,
              {inCheek({0.0, 0.0}, z),
               inCheek({kArtWidth, 0.0}, z),
               inCheek({0.0, kArtHeight}, z),
               inCheek({kArtWidth, kArtHeight}, z)},
              {0.0, 0.0, turn},
              turn * side > 0.0 ? kCheekOutside : kCheekInside);
    }
    for (std::size_t i = 0; i < kOutline.size(); ++i) {
      const std::array<double, 2> &from = kOutline.at(i);
      const std::array<double, 2> &to = kOutline.at((i + 1) % kOutline.size());
      const Vec3 a = inCheek(from, side - kCheekHalf);
      const Vec3 b = inCheek(to, side - kCheekHalf);
      // Clockwise with y down: the outside is on the left of the run.
      const Vec3 out = math::normalised({b[1] - a[1], a[0] - b[0], 0.0});
      BarArt edge = art;
      edge.uv = {art.texel(from[0] / kArtWidth, from[1] / kArtHeight),
                 art.texel(to[0] / kArtWidth, to[1] / kArtHeight),
                 art.texel(from[0] / kArtWidth, from[1] / kArtHeight),
                 art.texel(to[0] / kArtWidth, to[1] / kArtHeight)};
      const double down = (from[1] + to[1]) / (2.0 * kArtHeight);
      const double shade = kSideLight * (kCheekOutside[0] + ((kCheekOutside[1] - kCheekOutside[0]) * down));
      faceOut(bars,
              eye,
              edge,
              {a, b, inCheek(from, side + kCheekHalf), inCheek(to, side + kCheekHalf)},
              out,
              {shade, shade});
    }
  }
}

void drawDrum(RoundBars &bars) {
  const BarArt iron{.metal = kIron};
  bars.sides = kDrumSides;
  const double inside = kCheek - kCheekHalf;
  bars.tube(iron, {}, math::add(kHub, {0.0, 0.0, -inside}), {0.0, 0.0, 1.0}, 2.0 * inside, kDrumRadius);
  bars.sides = RoundSides::kDefault;
  for (const double side : {-1.0, 1.0}) {
    const Vec3 base = math::add(kHub, {0.0, 0.0, side * (kCheek + kCheekHalf)});
    bars.tube(iron, {}, base, {0.0, 0.0, side}, kAxleHalf - kCheek - kCheekHalf, kAxleRadius, true);
  }
}

void drawStrap(const RoundBars &bars, const Vec3 &eye) {
  // Each path point's inside, one thickness in along the joint's bisector.
  std::array<Vec3, kStrapPath.size()> outside{};
  std::array<Vec3, kStrapPath.size()> inside{};
  const auto normal = [&](std::size_t run) { // away from the wheel
    const double y = kStrapPath.at(run + 1)[0] - kStrapPath.at(run)[0];
    const double z = kStrapPath.at(run + 1)[1] - kStrapPath.at(run)[1];
    const double length = std::hypot(y, z);
    return Vec3{0.0, -z / length, y / length};
  };
  for (std::size_t i = 0; i < kStrapPath.size(); ++i) {
    const Vec3 before = normal(i == 0 ? 0 : i - 1);
    const Vec3 after = normal(std::min(i, kStrapPath.size() - 2));
    const Vec3 mitre = math::normalised(math::add(before, after));
    outside.at(i) = {0.0, kStrapPath.at(i)[0], kStrapPath.at(i)[1]};
    inside.at(i) = math::subtract(outside.at(i), math::scale(mitre, kStrapThick / math::dot(mitre, before)));
  }
  const auto across = [](const Vec3 &p, double x) {
    return Vec3{x, p[1], p[2]};
  };
  constexpr double kHalf = kStrapHalf;
  const auto outsideShade = [](std::size_t run) {
    const bool second = run >= kStrapPath.size() / 2;
    const Shade &shade = run == 0 || run + 2 == kStrapPath.size() ? kStrapArm : kStrapTop;
    return second ? Shade{shade[1], shade[0]} : shade;
  };
  for (std::size_t run = 0; run + 1 < kStrapPath.size(); ++run) {
    const Vec3 &a = outside.at(run);
    const Vec3 &b = outside.at(run + 1);
    const Vec3 &c = inside.at(run);
    const Vec3 &d = inside.at(run + 1);
    const Vec3 out = normal(run);
    faceOut(bars,
            eye,
            kStrapArt,
            {across(a, -kHalf), across(a, kHalf), across(b, -kHalf), across(b, kHalf)},
            out,
            outsideShade(run));
    faceOut(bars,
            eye,
            kStrapArt,
            {across(c, -kHalf), across(c, kHalf), across(d, -kHalf), across(d, kHalf)},
            math::scale(out, -1.0),
            kStrapInside);
    for (const double side : {-1.0, 1.0}) {
      const double x = side * kHalf;
      faceOut(
          bars, eye, kStrapArt, {across(a, x), across(c, x), across(b, x), across(d, x)}, {side, 0.0, 0.0}, kStrapEdge);
    }
  }
  for (const std::size_t end : {std::size_t{0}, kStrapPath.size() - 1}) {
    const Vec3 &a = outside.at(end);
    const Vec3 &c = inside.at(end);
    faceOut(bars,
            eye,
            kStrapArt,
            {across(a, -kHalf), across(a, kHalf), across(c, -kHalf), across(c, kHalf)},
            {0.0, 1.0, 0.0},
            kStrapEdge);
  }
}

std::optional<RoundBars::Cue> cueOf(Core &core) {
  if (core.mem_r8(kLampLit) != 0u) {
    const std::uint32_t at = core.mem_r32(kNode) + kPlace;
    const auto away = [&](std::uint32_t axis) {
      return core.mem_r16s(at + (axis * 4u)) - core.mem_r16s(kLightAt + (axis * 2u));
    };
    return RoundBars::Cue{.share = std::min(Trig::vecLen(away(0), away(1), away(2)) * 2 / 4096.0, 1.0)};
  }
  if (core.mem_r8(kPlain) != 0u) {
    return std::nullopt;
  }
  return RoundBars::Cue{.far = kFarRed};
}

} // namespace

bool PulleyModel::draw(Core &core, std::uint32_t model, std::uint32_t ot) {
  const psx::present::EmitMemory memory(core);
  const bool strap = is(memory, model, kStrap);
  const bool wheel = !strap && is(memory, model, kWheel);
  const bool cable = !strap && !wheel && is(memory, model, kCable);
  if (!strap && !wheel && !cable) {
    return false;
  }
  const std::uint32_t sp = core.r[29];
  const Vec3 eye = GteFrame::read(core.gte()).eye();
  RoundBars bars(memory,
                 {.templateAt = 0, .cornersAt = sp - 0x20u, .sp = sp - 0x20u, .ot = ot},
                 horizontal_cull::forDrawWindow(&core),
                 eye,
                 kSite);
  bars.cue = cueOf(core);
  constexpr Vec3 kUp{0.0, -1.0, 0.0};
  if (wheel) {
    drawDrum(bars);
    drawWheel(bars, memory, model, eye);
  } else if (cable) {
    bars.tube(kCableArt, {.light = kCableShade}, {0.0, 0.0, 0.0}, kUp, kCableLength, kCableRadius);
  } else {
    drawStrap(bars, eye);
    const std::uint32_t node = core.mem_r32(kNode);
    if (core.mem_r8(node + kParts) == kPartsWithoutCable) {
      bars.tube(kCableArt,
                {.repeat = kCableLength, .light = kCableShade},
                {0.0, 0.0, 0.0},
                kUp,
                kAddedCableLength,
                kCableRadius);
    }
  }
  return bars.flush();
}

void PulleyModel::markDepth(Core &core) {
  core.depthTest.mark(kSite, psx::present::DepthOrder::Polygon);
}

void PulleyModel::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declareOverlay("A01", kDraw, "PulleyModel::draw", [](Core *core) {
    if (ModSettings::solidObjects() && draw(*core, core->r[4], core->r[5])) {
      return;
    }
    psx::cpu::callOriginalToReturn(*core, kDraw, psx::cpu::ExecutionBudget::currentTurn(*core), "PulleyModel::draw");
  });
}

} // namespace tomba::render
