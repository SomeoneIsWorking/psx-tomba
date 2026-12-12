#include "ui/arabic_patch.h"

namespace tomba::arabic_patch {
namespace {
bool gActive = false;
} // namespace

bool active() {
  return gActive;
}

void set(bool arabic) {
  gActive = arabic;
}

} // namespace tomba::arabic_patch
