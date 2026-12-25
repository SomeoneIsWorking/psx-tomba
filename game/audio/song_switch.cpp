#include "audio/song_switch.h"

#include "audio/music_coord.h"
#include "audio/sequencer_record.h"
#include "core.h"
#include "core/overrides/native_override_catalog.h"
#include "entry/session.h"
#include "guest_abi.h"
#include "guest_call.h"

#include <algorithm>
#include <array>

namespace tomba {

namespace {

constexpr std::uint32_t kSongs = 14;
constexpr std::uint32_t kSongTable = 0x800BE368u; // per song: s16 sequence, s16 slot count at +4 (u8 voices)
constexpr std::uint32_t kSlotCount = 0x800BED78u; // s32, the current song's slots
constexpr std::uint32_t kSlots = 0x800BE238u;     // 12 bytes each
constexpr std::uint32_t kSlotStride = 12u;
constexpr std::uint32_t kVolumeSfx = 0x800FB164u;
constexpr std::uint32_t kVolumeMusic = 0x800FB165u;
constexpr std::uint32_t kArea = 0x800BF870u;
constexpr std::uint8_t kAreaUsingSfxVolume = 0x15;
constexpr std::uint16_t kNone = 0xFFFFu;
constexpr std::int32_t kVoices = 24;
constexpr std::array<std::uint32_t, 2> kMenuStings{0u, 1u}; // the pause menu opening and closing
// libsnd.
constexpr std::uint32_t kReserveVoices = 0x800963A0u;
constexpr std::uint32_t kSeqSetVol = 0x80091F50u;
constexpr std::uint32_t kSeqPlay = 0x80090560u;
constexpr std::uint32_t kSeqStop = 0x80091AF0u;
constexpr std::uint32_t kSndPause = 0x80091050u;  // keys the sequence off, play mode 0
constexpr std::uint32_t kSndReplay = 0x80091910u; // play mode 1
constexpr std::uint32_t kPlaying = 0x1u;          // record flags: the tick reads the sequence (set by 0x80091810)

bool isTone(std::uint32_t song) {
  return song - 4u < 4u || song == 10u || song == 13u;
}

std::int16_t sequenceOf(Core &c, std::uint32_t song) {
  return static_cast<std::int16_t>(c.mem_r16(kSongTable + (song * 8u)));
}

std::int32_t slotsOf(Core &c, std::uint32_t song) {
  return c.mem_r16s(kSongTable + (song * 8u) + 4u);
}

void setVolume(Core &c, std::uint32_t song) {
  const bool music = song < 4u || (song >= 11u && song < 13u);
  const std::uint32_t level = c.mem_r8((music && c.mem_r8(kArea) != kAreaUsingSfxVolume) ? kVolumeMusic : kVolumeSfx);
  const auto volume = static_cast<std::int16_t>((level * 0x7Fu) / 9u);
  psx::cpu::callGuestNow(c, "SongSwitch::setVolume", kSeqSetVol, sequenceOf(c, song), volume, volume);
}

// Slots [from, to): held for a song, or free again.
void holdSlots(Core &c, std::int32_t from, std::int32_t to) {
  for (std::int32_t i = from; i < to; ++i) {
    c.mem_w32(kSlots + (static_cast<std::uint32_t>(i) * kSlotStride), 0xFFFFFFFFu);
  }
}

void freeSlots(Core &c, std::int32_t from, std::int32_t to) {
  for (std::int32_t i = from; i < to; ++i) {
    const std::uint32_t slot = kSlots + (static_cast<std::uint32_t>(i) * kSlotStride);
    c.mem_w8(slot, 0);
    c.mem_w8(slot + 1u, c.mem_r8(slot + 1u) & 0xC0u);
  }
}

audio::record::ChannelRecord recordOf(Core &c, std::int16_t sequence) {
  return {&c, c.mem_r32(audio::record::seqPtrSlot(static_cast<std::uint16_t>(sequence))) + audio::record::chStride(0)};
}

void pause(Core &c, std::int16_t sequence) {
  psx::cpu::callGuestNow(c, "SongSwitch::pause", kSndPause, sequence, 0);
  recordOf(c, sequence).clearFlagBits(kPlaying);
}

void replay(Core &c, std::int16_t sequence) {
  audio::record::ChannelRecord record = recordOf(c, sequence);
  record.setFlags(record.flags() | kPlaying);
  psx::cpu::callGuestNow(c, "SongSwitch::replay", kSndReplay, sequence, 0);
}

constexpr GuestFrameSpill kPlaySpills[] = {{31, 0x1C}, {18, 0x18}, {17, 0x14}, {16, 0x10}};
constexpr GuestFrameSpill kStopSpills[] = {{31, 0x10}};

void ovPlay(Core *c) {
  if (sessionOf(c).drawReplay.frame().replaying()) {
    return; // the song is the frame's; a replayed page step only draws
  }
  eng(c).songSwitch.play(c->r[4]);
}

void ovStop(Core *c) {
  eng(c).songSwitch.stop();
}

} // namespace

void SongSwitch::play(std::uint32_t request) {
  Core &c = *core;
  GuestFrame<0x20, 4> frame(&c, kPlaySpills);
  const std::uint32_t song = request & 0x7Fu;
  if (song >= kSongs) {
    return;
  }
  const std::uint32_t current = c.mem_r16(kCurrentSong);
  endSting();
  if (isTone(current) && std::ranges::find(kMenuStings, song) != kMenuStings.end()) {
    playOver(song);
    return;
  }
  bool parking = false;
  switch (song) {
  case 0:
  case 1:
  case 11:
  case 12:
    if (current - 2u < 2u) {
      return;
    }
    [[fallthrough]];
  case 2:
  case 3:
    if (isTone(current)) {
      c.mem_w8(kResumeSong, static_cast<std::uint8_t>(current | 0x80u));
      parking = true;
    }
    break;
  default:
    if (current - 1u < 3u) {
      c.mem_w8(kResumeSong, static_cast<std::uint8_t>(request));
      return;
    }
    break;
  }

  const bool resuming = (request & 0x80u) != 0 && paused_ == song;
  if (paused_ && !resuming && (*paused_ == song || (c.mem_r8(kResumeSong) & 0x7Fu) != *paused_)) {
    psx::cpu::callGuestNow(c, __func__, kSeqStop, sequenceOf(c, *paused_)); // abandoned
    paused_.reset();
  }
  release(parking);
  if (parking) {
    paused_ = static_cast<std::uint16_t>(current);
  }

  c.mem_w16(kCurrentSong, static_cast<std::uint16_t>(song));
  const std::uint32_t entry = kSongTable + (song * 8u);
  psx::cpu::callGuestNow(c, __func__, kReserveVoices, c.mem_r8(entry + 4u));
  const std::int16_t sequence = sequenceOf(c, song);
  setVolume(c, song);
  if (resuming) {
    replay(c, sequence);
    paused_.reset();
  } else {
    psx::cpu::callGuestNow(c, __func__, kSeqPlay, sequence, 1, (request & 0x80u) == 0 ? 1 : 0);
  }
  const std::int32_t slots = slotsOf(c, song);
  c.mem_w32(kSlotCount, static_cast<std::uint32_t>(slots));
  holdSlots(c, 0, slots);
}

bool SongSwitch::stingOver() const {
  const std::uint16_t current = core->mem_r16(kCurrentSong);
  if (current >= kSongs) {
    return false;
  }
  const auto slots = static_cast<std::int32_t>(core->mem_r32(kSlotCount));
  return slots > slotsOf(*core, current);
}

void SongSwitch::playOver(std::uint32_t sting) {
  Core &c = *core;
  const std::int32_t own = slotsOf(c, c.mem_r16(kCurrentSong));
  const std::int32_t slots = std::min(kVoices, own + slotsOf(c, sting));
  psx::cpu::callGuestNow(c, __func__, kReserveVoices, slots);
  setVolume(c, sting);
  psx::cpu::callGuestNow(c, __func__, kSeqPlay, sequenceOf(c, sting), 1, 1);
  c.mem_w32(kSlotCount, static_cast<std::uint32_t>(slots));
  holdSlots(c, own, slots);
}

void SongSwitch::endSting() {
  if (!stingOver()) {
    return;
  }
  Core &c = *core;
  for (const std::uint32_t sting : kMenuStings) {
    psx::cpu::callGuestNow(c, __func__, kSeqStop, sequenceOf(c, sting));
  }
  const std::int32_t own = slotsOf(c, c.mem_r16(kCurrentSong));
  freeSlots(c, own, static_cast<std::int32_t>(c.mem_r32(kSlotCount)));
  c.mem_w32(kSlotCount, static_cast<std::uint32_t>(own));
  psx::cpu::callGuestNow(c, __func__, kReserveVoices, own);
}

void SongSwitch::tick() {
  if (!stingOver()) {
    return;
  }
  Core &c = *core;
  for (const std::uint32_t sting : kMenuStings) {
    if ((recordOf(c, sequenceOf(c, sting)).flags() & kPlaying) != 0u) {
      return;
    }
  }
  endSting();
}

void SongSwitch::stop() {
  GuestFrame<0x18, 1> frame(core, kStopSpills);
  endSting();
  release(false);
}

void SongSwitch::release(bool keepPaused) {
  Core &c = *core;
  const std::uint16_t current = c.mem_r16(kCurrentSong);
  if (current == kNone) {
    return;
  }
  if (keepPaused) {
    pause(c, sequenceOf(c, current));
  } else {
    psx::cpu::callGuestNow(c, __func__, kSeqStop, sequenceOf(c, current));
  }
  freeSlots(c, 0, static_cast<std::int32_t>(c.mem_r32(kSlotCount)));
  c.mem_w32(kSlotCount, 0);
  c.mem_w16(kCurrentSong, kNone);
  psx::cpu::callGuestNow(c, __func__, kReserveVoices, 0);
}

void SongSwitch::registerOverrides(native::NativeOverrideCatalog &natives) {
  natives.declare(0x80074BF8u, "SongSwitch::play", ovPlay);
  natives.declare(0x80074E48u, "SongSwitch::stop", ovStop);
}

} // namespace tomba
