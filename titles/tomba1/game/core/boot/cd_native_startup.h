#pragma once

#include <cstdint>

class Core;

namespace tomba1 {

// CdReadyCallback() is linked at 0x80064920. Its single RAM write targets this slot, and
// StSetStream(0x80066C14) installs StCdInterrupt (0x80066CA8) through that exact setter.
inline constexpr std::uint32_t kCdReadyCallbackPointer = 0x80095FF0u;
// What CD_cw and the CD interrupt write down, read back by CdStatus (0x8006477C), CdMode, CdLastCom and CdLastPos.
inline constexpr std::uint32_t kCdDriveStatus = 0x80095FFCu;
inline constexpr std::uint32_t kCdLastPosition = 0x80096008u;
inline constexpr std::uint32_t kCdLastMode = 0x8009600Cu;
inline constexpr std::uint32_t kCdLastCommand = 0x8009600Du;

void initializeSynchronousCd(Core &core, unsigned int resultAddress);
void cdControlOverride(Core *core);
void cdControlFOverride(Core *core);
void cdSyncOverride(Core *core);
void cdReadyOverride(Core *core);

} // namespace tomba1
