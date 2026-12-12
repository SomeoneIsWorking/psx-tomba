#include "entry/identity.h"

namespace tomba::title {
namespace {

constexpr const char *kDiscEnvVar = "PSXPORT_TOMBA2_DISC";

// Every image value comes from config/images.json through the CMake definitions.
constexpr psx::host::TitleIdentity kBootStub{
    .displayName = TOMBA2_TITLE_LABEL,
    .serial = TOMBA2_BOOT_NAME,
    .slug = "tomba2",
    .fileSize = TOMBA2_BOOT_SIZE,
    .sha256 = TOMBA2_BOOT_SHA256,
    .entry = TOMBA2_BOOT_ENTRY,
    .globalPointer = TOMBA2_BOOT_GP,
    .textAddress = TOMBA2_BOOT_TEXT_ADDRESS,
    .textSize = TOMBA2_BOOT_TEXT_SIZE,
    .stackAddress = TOMBA2_BOOT_STACK_ADDRESS,
    .stackOffset = TOMBA2_BOOT_STACK_OFFSET,
    .discEnvVar = kDiscEnvVar,
    .discExecutablePath = TOMBA2_BOOT_NAME,
};

constexpr psx::host::TitleIdentity kMainExecutable{
    .displayName = TOMBA2_TITLE_LABEL,
    .serial = TOMBA2_MAIN_NAME,
    .slug = "tomba2",
    .fileSize = TOMBA2_MAIN_SIZE,
    .sha256 = TOMBA2_MAIN_SHA256,
    .entry = TOMBA2_MAIN_ENTRY,
    .globalPointer = TOMBA2_MAIN_GP,
    .textAddress = TOMBA2_MAIN_TEXT_ADDRESS,
    .textSize = TOMBA2_MAIN_TEXT_SIZE,
    .stackAddress = TOMBA2_MAIN_STACK_ADDRESS,
    .stackOffset = TOMBA2_MAIN_STACK_OFFSET,
    .discEnvVar = kDiscEnvVar,
    .discExecutablePath = TOMBA2_MAIN_NAME,
};

// The fan Arabic translation of Tomba! 2 patches MAIN.EXE in place: same size and header, new text and text code.
constexpr psx::host::TitleIdentity kArabicMainExecutable = [] {
  psx::host::TitleIdentity identity = kMainExecutable;
  identity.sha256 = "1b42c344f88f26cb79a82825f28e22d25916de7591c97ef901635a7740b461c8";
  return identity;
}();

} // namespace

const psx::host::TitleIdentity &bootStubIdentity() {
  return kBootStub;
}

const psx::host::TitleIdentity &mainExecutableIdentity() {
  return kMainExecutable;
}

const psx::host::TitleIdentity &arabicMainExecutableIdentity() {
  return kArabicMainExecutable;
}

} // namespace tomba::title
