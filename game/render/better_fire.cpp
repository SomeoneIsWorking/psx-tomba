// game/render/better_fire.cpp — BetterFire. See better_fire.h.
#include "better_fire.h"

#include "core.h"
#include "entry/session.h"
#include "frame/image_residency.h"
#include "fx_sprite_publish.h"
#include "gp0_primitive_decode.h"
#include "gpu_device.h"
#include "guest_ordering_table.h"
#include "host_entry_words.h"
#include "packed_mesh.h"
#include "replay_frame.h"
#include "vram_pixel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>
#include <vector>

namespace tomba::render {
namespace {

using psx::present::FlameShade;

// tomba2-decomp docs/notes/fire.md: the flames, by their update routine and its overlay.
enum class Burn : std::uint8_t {
  Rolls,  // the update re-rolls the height every tick (A01's kinds 0x201-0x203)
  Wobble, // it moves the scales smoothly (A06's sine)
  Held,   // the flame a flying pig carries, one size
  Breath, // a puff of a flying pig's breath: five ticks, each larger
};
struct FlameKind {
  std::uint32_t update;
  const char *overlay;
  Burn burn;
};
constexpr std::array kFlameKinds{FlameKind{.update = 0x8012E1B4u, .overlay = "A01", .burn = Burn::Rolls},
                                 FlameKind{.update = 0x80133D74u, .overlay = "A01", .burn = Burn::Held},
                                 FlameKind{.update = 0x80133958u, .overlay = "A01", .burn = Burn::Breath},
                                 FlameKind{.update = 0x8013FBD0u, .overlay = "A06", .burn = Burn::Wobble}};
constexpr std::uint32_t kFlameDraw = 0x800286CCu;

// Effect node fields.
constexpr std::uint32_t kState = 0x04;    // u8: 1 burning, 2 dying (the height shrinks to 0x60), 3 freed
constexpr std::uint32_t kTag = 0x03;      // u8, its kind's row | 0x80
constexpr std::uint32_t kSubKind = 0x07;  // u8, set by the spawner
constexpr std::uint32_t kUpdate = 0x1C;   // u32 the node's update routine
constexpr std::uint32_t kPuffLeft = 0x06; // u8 of a breath puff, the ticks it has left after this one
constexpr float kPuffHold = 1.7f;         // a puff's life over the ticks it has left
constexpr std::uint8_t kBurning = 1;

// Flame_tick's height before its roll of up to 0x2F a tick, by sub-kind.
std::int32_t rolledBase(std::uint8_t subKind) {
  return subKind == 0u || subKind == 3u ? 0x100 : subKind == 1u ? 0x180 : 0x200;
}

// The flames whose cells fill their quad burn as plumes: the crawling slime's low fire (kind 0x203), the pillar over
// the lava (sub-kind 2) and the flying pigs'. The rest burn as tongues.
constexpr std::uint8_t kSlimeTag = 0x83;
constexpr std::uint8_t kPillar = 2;

// Ticks one interval spans at most (ReplayClock's bound): two fields for each in-between and its own frame.
constexpr std::uint16_t kLongestStep = 2u * (psx::present::ReplayFrame::kMaxInBetweens + 1);
// Ticks a lit flame takes to burn up to its full strength.
constexpr double kLightTicks = 6.0;

// Where the fire stands in its cell's quad: its foot this share of the way from the anchor down to the quad's bottom
// (a sprite's: up from the quad's bottom), its tip at the quad's top, and its half width this share of the quad's.
constexpr float kFootDrop = 0.4f;
constexpr float kSpriteFootRise = 0.2f;
constexpr float kBodyWidth = 1.0f;
// One spark for each this many native pixels of the fire's width.
constexpr float kPixelsPerSpark = 5.0f;
// A fire burns against walls: its depth lies its whole half width and 200 view units nearer than its anchor, so the wall
// never hides it.
constexpr BetterFire::Reach kAgainstWall{.widths = 1.0f, .nearer = 200.0f};
// The slime crawls in the open and passes close behind railings. Its body is not as deep as its fire is wide: at 0.4 of
// the half width the body cuts the fire, from 0.8 on the fire burns over the railing (A01's walkway).
constexpr BetterFire::Reach kCrawling{.widths = 0.6f, .nearer = 0.0f};
// The colour its ramp's darkest, middle and brightest CLUT entries are taken at, by luminance.
constexpr std::array<float, 3> kRampAt{0.15f, 0.5f, 0.8f};
// Each ramp colour's distance from its grey, scaled: a palette's bright entries are near white, which added over a
// lit wall reads beige.
constexpr float kSaturation = 1.7f;
// The guest's shade at which the CLUT's colours are added whole.
constexpr float kFullShade = 80.0f;

constexpr std::size_t kGt4Words = 12;
constexpr std::size_t kSpriteWords = (ScaledSprites::kPacketBytes / 4u) - 1u;
// The fire's bound: GP0 2Ah, a flat semi-transparent quad, whose colour the fire never reads.
constexpr std::size_t kBoundWords = 5;
constexpr std::uint32_t kBoundCommand = 0x2A808080u;

std::uint32_t mix(std::uint32_t a, std::uint32_t b) {
  a ^= b + 0x9E3779B9u + (a << 6) + (a >> 2);
  a ^= a >> 16;
  a *= 0x7FEB352Du;
  a ^= a >> 15;
  a *= 0x846CA68Bu;
  a ^= a >> 16;
  return a;
}

const FlameKind *flameKind(const psx::present::EmitMemory &memory, std::uint32_t node, std::uint32_t records) {
  const std::uint32_t update = memory.mem_r32(node + kUpdate);
  const auto *kind = std::ranges::find(kFlameKinds, update, &FlameKind::update);
  if (kind == kFlameKinds.end() || !imageHolds(memory.core(), update, kind->overlay) ||
      PackedRecord::count(memory, records) != 1u) {
    return nullptr;
  }
  return kind;
}

// The fire's colours from the cell's CLUT (`page` names its depth): its drawn entries sorted by luminance, so blue fire
// stays blue, each at the guest's `shade`.
std::array<std::uint32_t, 3>
ramp(const psx::present::EmitMemory &memory, std::uint16_t page, std::uint16_t clut, std::uint32_t shade) {
  const std::size_t entries = psx::gpu::decodeTexPage(page).depth == psx::gpu::TexDepth::Indexed8 ? 256u : 16u;
  std::array<std::uint16_t, 256> palette{};
  const psx::gpu::VramPoint at = psx::gpu::decodeClut(clut);
  memory.core().gpuDevice().vram().read({at.x, at.y, static_cast<int>(entries), 1}, std::span(palette).first(entries));
  struct Entry {
    float luminance;
    std::array<float, 3> rgb;
  };
  std::vector<Entry> drawn;
  for (std::size_t i = 0; i < entries; ++i) {
    if ((palette.at(i) & 0x7FFFu) == 0u) {
      continue;
    }
    const psx::gpu::VramPixel pixel = psx::gpu::decodeVramPixel(palette.at(i));
    const std::array<float, 3> rgb{
        static_cast<float>(pixel.red), static_cast<float>(pixel.green), static_cast<float>(pixel.blue)};
    drawn.push_back({.luminance = (0.3f * rgb[0]) + (0.59f * rgb[1]) + (0.11f * rgb[2]), .rgb = rgb});
  }
  std::array<std::uint32_t, 3> out{};
  if (drawn.empty()) {
    return out;
  }
  std::ranges::sort(drawn, {}, &Entry::luminance);
  const float gain = 8.0f * static_cast<float>(shade) / kFullShade;
  for (std::size_t stop = 0; stop < out.size(); ++stop) {
    const auto index = static_cast<std::size_t>(std::lround(kRampAt.at(stop) * static_cast<float>(drawn.size() - 1u)));
    const Entry &entry = drawn.at(index);
    for (std::size_t c = 0; c < 3u; ++c) {
      const float rich = entry.luminance + ((entry.rgb.at(c) - entry.luminance) * kSaturation);
      out.at(stop) |= static_cast<std::uint32_t>(std::clamp(std::lround(rich * gain), 0L, 255L)) << (8u * c);
    }
  }
  return out;
}

std::uint32_t sparksFor(float halfWidth) {
  return std::min(static_cast<std::uint32_t>(std::max(2.0f * halfWidth / kPixelsPerSpark, 0.0f)),
                  FlameShade::kMostSparks);
}

// The game's fire drawn as sprite flipbooks (scaled-sprite records after a page | CLUT word; tomba2-decomp
// docs/notes/fire.md): each list's first record, the image holding it (none: MAIN, always resident), and whether its
// owner starts it again when it ends (a flame) or it plays once (a burst).
struct SpriteFlame {
  std::uint32_t records;
  const char *image;
  bool loops;
};
constexpr std::array kSpriteFlames{
    SpriteFlame{.records = 0x8011BF30u, .image = "A0A", .loops = true},    // kind 0xB01: the Flame Pig's fireball
    SpriteFlame{.records = 0x8011BFB4u, .image = "A0A", .loops = false},   // its fire wall's flames (mover 0x49)
    SpriteFlame{.records = 0x8011C22Cu, .image = "A0A", .loops = false},   // kind 0xB09: a flame burst
    SpriteFlame{.records = 0x8011C090u, .image = "A0A", .loops = true},    // the rolling burning boulder
    SpriteFlame{.records = 0x8011C114u, .image = "A0A", .loops = true},    // kind 0xB07: a burning boulder rising
    SpriteFlame{.records = 0x8009E378u, .image = nullptr, .loops = false}, // kind 0x25: Tomba burning, facing right
    SpriteFlame{.records = 0x8009E730u, .image = nullptr, .loops = false}, // and facing left
};
// A list holds at most this many records.
constexpr std::uint32_t kMostSpriteRecords = 64;

struct SpriteFrame {
  std::uint32_t first;
  std::uint32_t count;
};
struct SpriteBook {
  std::uint32_t list;
  std::size_t frames;
  std::size_t index; // the frame drawn
  SpriteFrame frame;
  bool loops;
};

// Additive (B+F) and semi-transparent: a flame's cell, not the solid parts some frames carry.
bool additive(const psx::present::EmitMemory &memory, std::uint32_t record) {
  const std::uint32_t flags = ScaledSprites::flags(memory, record);
  return (flags & ScaledSprites::kSemi) != 0u && (flags & ScaledSprites::kPageBits) == ScaledSprites::kAdditive;
}

// The fire flipbook `records` is a frame of, with its frame count and the frame's place among them.
std::optional<SpriteBook> spriteBook(const psx::present::EmitMemory &memory, std::uint32_t records) {
  for (const SpriteFlame &flame : kSpriteFlames) {
    if (records < flame.records || records >= flame.records + (kMostSpriteRecords * ScaledSprites::kRecordBytes) ||
        (flame.image != nullptr && !imageHolds(memory.core(), flame.records, flame.image))) {
      continue;
    }
    std::optional<SpriteBook> book;
    std::size_t frames = 0;
    std::uint32_t record = flame.records;
    std::uint32_t flags = 0;
    for (std::uint32_t taken = 0; taken < kMostSpriteRecords && (flags & ScaledSprites::kEndOfList) == 0u;) {
      SpriteFrame frame{.first = record, .count = 0};
      do {
        flags = ScaledSprites::flags(memory, record);
        record += ScaledSprites::kRecordBytes;
        ++frame.count;
        ++taken;
      } while ((flags & ScaledSprites::kEnd) == 0u && taken < kMostSpriteRecords);
      if (frame.first == records) {
        book = SpriteBook{.list = flame.records, .frames = 0, .index = frames, .frame = frame, .loops = flame.loops};
      }
      ++frames;
    }
    if (book) {
      book->frames = frames;
      return book;
    }
  }
  return std::nullopt;
}

// The noise's time: it wraps before a float loses the fraction of a tick.
float shadeTime(const PlayClock::Moment &moment) {
  return static_cast<float>(std::fmod(moment.ticks, 65536.0));
}

// A quad's extent, in drawing coordinates.
struct Extent {
  float left = std::numeric_limits<float>::max();
  float top = std::numeric_limits<float>::max();
  float right = std::numeric_limits<float>::lowest();
  float bottom = std::numeric_limits<float>::lowest();
  void add(const GtePlace &place) {
    left = std::min(left, place.x);
    top = std::min(top, place.y);
    right = std::max(right, place.x);
    bottom = std::max(bottom, place.y);
  }
};

} // namespace

const BetterFire::Notes *BetterFire::earlierNotes(std::uint16_t tick) const {
  if (!notingTick_) {
    return nullptr;
  }
  if (tick == *notingTick_) {
    return &previous_;
  }
  return static_cast<std::uint16_t>(tick - *notingTick_) <= kLongestStep ? &noting_ : nullptr;
}

std::optional<BetterFire::Flame> BetterFire::flame(const psx::present::EmitMemory &memory,
                                                   std::uint32_t node,
                                                   std::uint32_t records,
                                                   std::uint32_t scales) {
  const FlameKind *kind = memory.hosted() ? nullptr : flameKind(memory, node, records);
  if (kind == nullptr) {
    return std::nullopt;
  }
  Core &core = memory.core();
  const std::optional<float> t = sessionOf(&core).drawReplay.frame().replaying();
  const std::uint16_t tick = memory.mem_r16(kFrameTick);
  if (!t && notingTick_ != tick) {
    const bool follows = notingTick_ && static_cast<std::uint16_t>(tick - *notingTick_) <= kLongestStep;
    previous_.swap(noting_);
    if (!follows) {
      previous_.clear();
    }
    noting_.clear();
    notingTick_ = tick;
  }
  const PlayClock::Moment moment = clock_.now(core);
  const std::uint8_t state = memory.mem_r8(node + kState);
  const std::uint8_t subKind = memory.mem_r8(node + kSubKind);
  const std::int32_t base = rolledBase(subKind);
  const bool rolls = kind->burn == Burn::Rolls;
  const bool slime = rolls && memory.mem_r8(node + kTag) == kSlimeTag;
  const bool plume = rolls ? subKind == kPillar || slime : kind->burn != Burn::Wobble;
  // A re-rolled height is the base's: the fire flickers by its own noise, smoothly.
  const auto height = static_cast<std::int32_t>(scales >> 16);
  Note now{.update = kind->update,
           .xScale = static_cast<std::int32_t>(scales & 0xFFFFu),
           .yScale = rolls ? std::min(height, base) : height,
           .lit = moment.held ? moment.ticks - kLightTicks : moment.ticks};
  Flame flame{.node = node,
              .records = records,
              .xScale = now.xScale,
              .yScale = now.yScale,
              .shape = plume ? FlameShade::kPlume : FlameShade::kFlame,
              .life = 1.0f,
              .crawls = slime};
  const Notes *notes = earlierNotes(tick);
  const auto found = notes != nullptr ? notes->find(node) : Notes::const_iterator{};
  if (notes != nullptr && found != notes->end() && found->second.update == now.update) {
    const Note &earlier = found->second;
    now.lit = earlier.lit;
    if (t) {
      const auto blend = [&t](std::int32_t from, std::int32_t to) {
        return static_cast<std::int32_t>(std::lround(static_cast<float>(from) + (static_cast<float>(to - from) * *t)));
      };
      flame.xScale = blend(earlier.xScale, now.xScale);
      flame.yScale = blend(earlier.yScale, now.yScale);
    }
  }
  // It burns up from the tick it was first drawn, and a dying A01 flame fades as it shrinks.
  flame.life = static_cast<float>(std::clamp((moment.ticks - now.lit) / kLightTicks, 0.0, 1.0));
  if (kind->burn == Burn::Breath) {
    // A puff is born burning and only starts to fade in its last tick.
    flame.life = std::min(static_cast<float>(memory.mem_r8(node + kPuffLeft)) + kPuffHold - t.value_or(1.0f), 1.0f);
  }
  if (rolls && state != kBurning) {
    flame.life =
        std::min(flame.life, std::clamp(static_cast<float>(flame.yScale) / static_cast<float>(base), 0.0f, 1.0f));
  }
  if (!t) {
    noting_[node] = now;
  }
  return flame;
}

void BetterFire::dress(const psx::present::EmitMemory &memory,
                       const Flame &flame,
                       std::uint32_t packet,
                       std::uint32_t ot) {
  Core &core = memory.core();
  const std::uint32_t root = OrderingTable(memory, ot).root();
  Extent quad;
  for (const std::uint32_t corner : PackedRecord::kPacketScreen) {
    quad.add(memory.loadVertex(packet + corner).place());
  }
  const GtePlace anchor = memory.loadVertex(fxpublish::kScreenXY).place();
  const std::uint32_t shade = memory.mem_r32(packet + PackedRecord::kPacketColour[0]) & 0xFFu;
  const auto clut = static_cast<std::uint16_t>(memory.mem_r32(packet + PackedRecord::kPacketUv[0]) >> 16);
  const auto page = static_cast<std::uint16_t>(memory.mem_r32(packet + PackedRecord::kPacketUv[1]) >> 16);
  // Its foot, so the glow below it ends at the cell's foot.
  const float foot = std::min(anchor.y + (kFootDrop * (quad.bottom - anchor.y)),
                              (quad.bottom + (FlameShade::kBelow * quad.top)) / (1.0f + FlameShade::kBelow));
  const float halfWidth = (quad.right - quad.left) * 0.5f * kBodyWidth;
  const FlameShade fire{.base = {(quad.left + quad.right) * 0.5f, foot},
                        .up = {0.0f, quad.top - foot},
                        .halfWidth = halfWidth,
                        .time = shadeTime(clock_.now(core)),
                        .seed = mix(flame.node, memory.mem_r32(flame.node + kUpdate)),
                        .life = flame.life,
                        .ramp = ramp(memory, page, clut, shade),
                        .shape = flame.shape,
                        .sparks = sparksFor(halfWidth)};
  core.hostPackets.replace(core, root, packet, std::array<std::uint32_t, kGt4Words>{});
  draw(memory, fire, anchor, root, packet, kFlameDraw, flame.crawls ? kCrawling : kAgainstWall);
}

void BetterFire::draw(const psx::present::EmitMemory &memory,
                      psx::present::FlameShade shade,
                      const GtePlace &anchor,
                      std::uint32_t root,
                      std::uint32_t packet,
                      std::uint32_t site,
                      const Reach &reach) {
  Core &core = memory.core();
  // The bound is tested nearer than the fire's anchor by the reach's share of its half width, in view units.
  GtePlace place = anchor;
  const float depth = anchor.z + anchor.nearer;
  const float halfWidth = anchor.focal > 0.0f ? shade.halfWidth * FlameShade::kAcross * depth / anchor.focal : 0.0f;
  psx::cpu::placeNearer(place, depth, anchor.nearer + reach.nearer + (reach.widths * halfWidth));
  place.placed = 1u;
  psx::gpu::PacketBuffer<kBoundWords> bound;
  bound.store(0, kBoundCommand);
  const std::array<std::array<float, 2>, 4> corners = shade.corners();
  for (std::size_t corner = 0; corner < corners.size(); ++corner) {
    place.x = corners.at(corner)[0];
    place.y = corners.at(corner)[1];
    bound.storeVertex(1u + corner, psx::gte::ProjectedVertex::nearest(place));
  }
  const auto words = psx::gpu::HostEntryWords::flameShade(shade);
  core.hostPackets.insertAfter(core, root, packet, {words, {}}, site);
  core.hostPackets.insertAfter(core, root, packet, bound.view(), site);
}

void BetterFire::dressSprites(const psx::present::EmitMemory &memory,
                              const ScaledSprites::Stamp &stamp,
                              std::uint32_t packet) {
  if (memory.hosted()) {
    return;
  }
  const std::optional<SpriteBook> book = spriteBook(memory, stamp.records);
  if (!book) {
    return;
  }
  Core &core = memory.core();
  const std::uint32_t root = OrderingTable(memory, stamp.ot).root();
  Extent cells;
  std::optional<std::uint32_t> first;
  std::uint32_t last = 0;
  for (std::uint32_t k = 0; k < book->frame.count; ++k) {
    const std::uint32_t record = book->frame.first + (k * ScaledSprites::kRecordBytes);
    if (!additive(memory, record)) {
      continue;
    }
    const std::uint32_t drawn = packet + (k * ScaledSprites::kPacketBytes);
    for (const std::uint32_t corner : ScaledSprites::kScreen) {
      cells.add(memory.loadVertex(drawn + corner).place());
    }
    core.hostPackets.replace(core, root, drawn, std::array<std::uint32_t, kSpriteWords>{});
    first = first.value_or(k);
    last = drawn;
  }
  if (!first) {
    return;
  }
  const std::uint32_t firstDrawn = packet + (*first * ScaledSprites::kPacketBytes);
  const ScaledSprites::Texels texels =
      ScaledSprites::texels(memory, book->frame.first + (*first * ScaledSprites::kRecordBytes), stamp.textureClut);
  const std::uint32_t shade = memory.mem_r32(firstDrawn + ScaledSprites::kColour) & 0xFFu;
  const GtePlace anchor = memory.loadVertex(firstDrawn + ScaledSprites::kScreen[0]).place();
  const float width = cells.right - cells.left;
  const float height = cells.bottom - cells.top;
  const PlayClock::Moment moment = clock_.now(core);
  FlameShade fire{.time = shadeTime(moment),
                  .seed = mix(book->list, stamp.owner),
                  .ramp = ramp(memory, texels.page, texels.clut, shade)};
  if (book->loops) {
    const float foot = cells.bottom - (kSpriteFootRise * height);
    fire.base = {(cells.left + cells.right) * 0.5f, foot};
    fire.up = {0.0f, cells.top - foot};
    fire.halfWidth = width * 0.5f * kBodyWidth;
  } else {
    // A burst's ball spans the cells, aging a frame a tick.
    const float up = height / (FlameShade::kAbove + FlameShade::kBelow);
    fire.base = {(cells.left + cells.right) * 0.5f,
                 ((cells.top + cells.bottom) * 0.5f) + (FlameShade::kBurstCentre * up)};
    fire.up = {0.0f, -up};
    fire.halfWidth = width * 0.5f / FlameShade::kAcross;
    fire.shape = FlameShade::kBurst;
    fire.life = (static_cast<float>(book->index) + moment.share) / static_cast<float>(book->frames + 1u);
  }
  fire.sparks = sparksFor(fire.halfWidth);
  draw(memory, fire, anchor, root, last, ScaledSprites::kWriter, kAgainstWall);
}

} // namespace tomba::render
