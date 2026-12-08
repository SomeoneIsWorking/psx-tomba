// game/render/host_record.cpp — HostRecord. See host_record.h.
#include "host_record.h"

#include "core.h"
#include "guest_ordering_table.h"
#include "screen_cull.h"

#include <algorithm>
#include <cstddef>
#include <iterator>

namespace tomba::render {

HostRecord::HostRecord(const psx::present::EmitMemory &memory,
                       const Source &source,
                       const std::array<Corner, 3> &corners,
                       std::uint32_t site,
                       std::vector<HostPacket> &out)
    : mMemory(memory), mSource(source), mCorners(corners), mSite(site), mOut(out) {}

bool HostRecord::hiddenByX(const ModelXHide &rule) const {
  return ModelPacket::hiddenByX(mMemory, rule, mSource.quad ? kModelGt4 : kModelGt3, mSource.record);
}

bool HostRecord::failed() const {
  return psx::cpu::Gte::failed(mCorners[0].flags | mCorners[1].flags | mCorners[2].lastFlags);
}

bool HostRecord::facesAway() const {
  return psx::cpu::Gte::normalClip(mCorners[0].vertex.word(), mCorners[1].vertex.word(), mCorners[2].vertex.word()) <=
         0;
}

std::array<psx::gte::ProjectedVertex, 3> HostRecord::screen() const {
  return {mCorners[0].vertex, mCorners[1].vertex, mCorners[2].vertex};
}

std::array<std::int32_t, 3> HostRecord::depths() const {
  return {mCorners[0].depth, mCorners[1].depth, mCorners[2].depth};
}

std::uint16_t HostRecord::averageDepth() const {
  return mMemory.core().gte().averageDepth3({mCorners[0].depth, mCorners[1].depth, mCorners[2].depth});
}

bool HostRecord::projectGt3(std::uint32_t /*colourMask*/,
                            const psx::present::ScreenCull &visible,
                            bool twoSided) const {
  if (failed() || (!twoSided && facesAway())) {
    return false;
  }
  std::array<std::uint32_t, 3> xs{};
  std::array<std::uint32_t, 3> ys{};
  for (std::size_t corner = 0; corner != 3; ++corner) {
    xs[corner] = mCorners[corner].vertex.word() & 0xFFFFu;
    ys[corner] = mCorners[corner].vertex.word() >> 16;
  }
  return visible.keepsX(xs.data(), 3, psx::present::CornerDomain::Packed16) &&
         visible.keepsY(ys.data(), 3, psx::present::CornerDomain::Packed16);
}

void HostRecord::depth(ModelDepth mode, std::uint32_t /*staged*/) const {
  if (mode == ModelDepth::Average) {
    mBucket = averageDepth();
    return;
  }
  const std::array<std::int32_t, 3> corners = depths();
  mBucket = OrderingTable::extremeDepth(mode != ModelDepth::Nearest, corners);
}

void HostRecord::biasBucket(std::int32_t bias) const {
  mBucket = ModelPacket::biased(mBucket, bias);
}

void HostRecord::clampNear(const NearClamp &clamp) const {
  mBucket = ModelPacket::nearClamped(mBucket, clamp);
}

std::int32_t HostRecord::bucket(std::int32_t bandBias) const {
  mBucket = OrderingTable::bucketOf(mBucket, bandBias);
  return mBucket;
}

void HostRecord::scrollUv(std::uint32_t u, std::uint32_t v) const {
  for (Corner &corner : mCorners) {
    const auto su = static_cast<std::uint8_t>((corner.uv & 0xFFu) + u);
    const auto sv = static_cast<std::uint8_t>((corner.uv >> 8) + v);
    corner.uv = static_cast<std::uint16_t>(su | (sv << 8));
  }
}

void HostRecord::addUvHalfword(std::uint32_t offset, std::int16_t delta) const {
  const auto *at = std::find(ModelPacket::kUv.begin(), ModelPacket::kUv.begin() + 3, offset);
  std::uint16_t &uv = mCorners[static_cast<std::size_t>(std::distance(ModelPacket::kUv.begin(), at))].uv;
  uv = static_cast<std::uint16_t>(static_cast<std::int16_t>(uv) + delta);
}

void HostRecord::shade(const ModelPacket::ShadeArgs &args) const {
  std::uint32_t &colour = mCorners[static_cast<std::size_t>(args.corner)].colour;
  colour = mMemory.core().gte().depthCued(colour, args.intensity) & 0x00FFFFFFu;
}

void HostRecord::cueByDepth(int corner, std::uint32_t /*staged*/) const {
  shade({.corner = corner, .intensity = mCorners[static_cast<std::size_t>(corner)].depth >> 2});
}

void HostRecord::cueByBucket(int corner) const {
  shade({.corner = corner, .intensity = mBucket << 1});
}

void HostRecord::cueByFocusDistance(int corner) const {
  shade({.corner = corner, .intensity = ModelPacket::focusIntensity(mMemory, modelPoint(corner))});
}

void HostRecord::link(std::uint32_t orderingTable) const {
  HostPacket packet{.ot = orderingTable, .bucket = static_cast<std::uint32_t>(mBucket), .site = mSite};
  packet.words = {(mSource.code << 24) | mCorners[0].colour,
                  mCorners[0].vertex.word(),
                  mCorners[0].uv | (static_cast<std::uint32_t>(mSource.clut) << 16),
                  mCorners[1].colour,
                  mCorners[1].vertex.word(),
                  mCorners[1].uv | (static_cast<std::uint32_t>(mSource.page) << 16),
                  mCorners[2].colour,
                  mCorners[2].vertex.word(),
                  mCorners[2].uv};
  for (std::size_t corner = 0; corner != 3; ++corner) {
    GtePlace place = mCorners[corner].vertex.place();
    place.u = mCorners[corner].u;
    place.v = mCorners[corner].v;
    packet.places[(corner * 3u) + 1u] = place;
  }
  mOut.push_back(packet);
}

} // namespace tomba::render
