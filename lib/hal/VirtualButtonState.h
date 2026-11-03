#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>

// One frame's worth of injected (virtual) button activations.
//
// Semantics deliberately MIRROR the SDK's physical InputManager: edges are
// latched for the whole frame and every getter is a pure read, so an activity
// may poll the same button as many times as it likes and see the same answer.
// The frame ends only when drain() is called.
//
// This is not a style choice. An earlier version consumed the bit on read, and
// virtual input silently diverged from physical input wherever a caller reads a
// button twice — EpubReaderActivity checks Confirm for the long-press action and
// then checks it again to open the reader menu, so the first read stole the
// event and an injected Confirm did nothing at all. Keep the getters const.
template <uint8_t ButtonCount>
class VirtualButtonState {
 public:
  static constexpr uint8_t MASK_CAPACITY = std::numeric_limits<uint8_t>::digits;
  static_assert(ButtonCount <= MASK_CAPACITY, "Virtual button mask cannot represent every HalGPIO button");

  // A claimed hold duration is simulated within one frame: inject() exposes
  // active, pressed, and released together. It does not keep a button held
  // across successive loop() iterations, so repeat/acceleration behavior that
  // requires a sustained physical hold cannot be reproduced.
  bool inject(const uint8_t buttonIndex, const unsigned long heldTimeMs) {
    if (buttonIndex >= ButtonCount) {
      return false;
    }

    const uint8_t bit = static_cast<uint8_t>(1u << buttonIndex);
    // Only a timed press reads as held: a plain CMD:BTN:<NAME> (heldTimeMs == 0)
    // keeps the pre-harness contract, where isPressed() reflects physical buttons only.
    if (heldTimeMs > 0) {
      activeMask |= bit;
    }
    pressedMask |= bit;
    releasedMask |= bit;
    heldTime = std::max(heldTime, heldTimeMs);
    return true;
  }

  bool isPressed(const uint8_t buttonIndex) const { return contains(activeMask, buttonIndex); }

  bool wasPressed(const uint8_t buttonIndex) const { return contains(pressedMask, buttonIndex); }

  bool wasReleased(const uint8_t buttonIndex) const { return contains(releasedMask, buttonIndex); }

  bool hasPressed() const { return pressedMask != 0; }

  bool hasReleased() const { return releasedMask != 0; }

  unsigned long getHeldTime(const unsigned long physicalHeldTime) const {
    // Never let an injected activation shorten a real button hold occurring in the same frame.
    return activeMask == 0 ? physicalHeldTime : std::max(physicalHeldTime, heldTime);
  }

  // Ends the frame. The ONLY thing that clears an injected activation, so the
  // main loop must call it every iteration or a press leaks into the next frame.
  void drain() {
    activeMask = 0;
    pressedMask = 0;
    releasedMask = 0;
    heldTime = 0;
  }

 private:
  static bool contains(const uint8_t mask, const uint8_t buttonIndex) {
    return buttonIndex < ButtonCount && (mask & static_cast<uint8_t>(1u << buttonIndex)) != 0;
  }

  uint8_t activeMask = 0;
  uint8_t pressedMask = 0;
  uint8_t releasedMask = 0;
  unsigned long heldTime = 0;
};
