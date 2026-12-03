// customize_slot_guard.cpp - split-screen customization crash guard (Title Update 1).
//
// sub_834E05D0 handles a customization menu message (weapons/appearance). At 0x834E26A0 it
// looks the selected item id up in a per-player std::map (sub_82F36B08 is operator[], which
// inserts a null value for a missing key) and then reads the value without a null check:
// `lwz r6,8(r9)`. Customizing Player 1 right after Player 2 in split-screen gave an item id that
// Player 1's map does not hold, so r9 was null and the game crashed (read of guest 0x8).
// The guard skips to the handler's own "nothing to apply" exit (0x834E4118, returns 1) instead,
// and logs the item id so the cause can be followed up.
#include <atomic>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/runtime.h>

#include "ao2dc_pch.h"

REXCVAR_DEFINE_BOOL(ao2dc_guard_customize_slot, true, "Game",
                    "Skip a customization selection whose item is missing from the player's list "
                    "instead of crashing (split-screen, Title Update 1)");

namespace {
std::atomic<int> g_hits{0};
}

bool Ao2dcGuardCustomizeSlot(PPCRegister& r9, PPCRegister& r3, PPCRegister& r1) {
  if (r9.u32 != 0 || !REXCVAR_GET(ao2dc_guard_customize_slot))
    return false;
  const int n = ++g_hits;
  if (n <= 10 || (n & (n - 1)) == 0) {
    const uint8_t* base = rex::Runtime::instance()->memory()->TranslateVirtual(0);
    const uint32_t key = rex::memory::load_and_swap<uint32_t>(base + r1.u32 + 80);
    REXLOG_WARN("Customization item {:#010x} missing from the player's list (map entry {:#010x}); "
                "selection skipped instead of crashing (occurrence {})",
                key, r3.u32, n);
  }
  return true;
}
