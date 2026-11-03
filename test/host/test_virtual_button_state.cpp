#include <cstdint>

#include "doctest/doctest.h"
#include "lib/hal/VirtualButtonState.h"

namespace {

// Mirrors HalGPIO's seven physical buttons.
constexpr uint8_t kBack = 0;
constexpr uint8_t kConfirm = 1;
constexpr uint8_t kUp = 4;
constexpr uint8_t kButtonCount = 7;

using State = VirtualButtonState<kButtonCount>;

}  // namespace

// The defect these guard: the virtual mask used to be consumed on read, so an
// injected press behaved unlike a physical one. The SDK's InputManager latches
// edges for the whole frame and its getters are pure reads, which activities
// rely on -- EpubReaderActivity reads Confirm for the long-press action and then
// reads it again to open the reader menu. Consume-on-read meant the first read
// stole the event and an injected Confirm did nothing at all.
TEST_CASE("virtual activation survives repeated polling within a frame") {
  State state;
  REQUIRE(state.inject(kConfirm, 0));

  // The exact EpubReaderActivity sequence: long-press check, then menu check.
  CHECK(state.wasReleased(kConfirm));
  CHECK(state.wasReleased(kConfirm));
  CHECK(state.wasReleased(kConfirm));
}

TEST_CASE("press and release do not consume each other") {
  State state;
  REQUIRE(state.inject(kBack, 0));

  // These used to share a single bit, so whichever ran first ate the other.
  CHECK(state.wasPressed(kBack));
  CHECK(state.wasReleased(kBack));
  // A plain press is a tap: like before the timed harness, it never reads as held.
  CHECK_FALSE(state.isPressed(kBack));
}

TEST_CASE("only a timed press reads as held") {
  State state;
  REQUIRE(state.inject(kConfirm, 700));
  CHECK(state.isPressed(kConfirm));
  CHECK(state.wasPressed(kConfirm));
  CHECK(state.wasReleased(kConfirm));
  CHECK(state.getHeldTime(0) == 700);

  state.drain();
  REQUIRE(state.inject(kConfirm, 0));
  CHECK_FALSE(state.isPressed(kConfirm));
  CHECK(state.getHeldTime(0) == 0);
}

TEST_CASE("drain is the only thing that ends a virtual activation") {
  State state;
  REQUIRE(state.inject(kUp, 0));
  CHECK(state.wasPressed(kUp));

  state.drain();

  CHECK_FALSE(state.wasPressed(kUp));
  CHECK_FALSE(state.wasReleased(kUp));
  CHECK_FALSE(state.isPressed(kUp));
  CHECK_FALSE(state.hasPressed());
  CHECK_FALSE(state.hasReleased());
}

TEST_CASE("injection is isolated to the button it names") {
  State state;
  REQUIRE(state.inject(kConfirm, 0));

  CHECK_FALSE(state.wasPressed(kBack));
  CHECK_FALSE(state.wasReleased(kUp));
  CHECK(state.hasPressed());
}

TEST_CASE("out-of-range injection is rejected, not silently aliased") {
  State state;

  CHECK_FALSE(state.inject(kButtonCount, 0));
  CHECK_FALSE(state.inject(200, 0));
  CHECK_FALSE(state.hasPressed());
  CHECK_FALSE(state.hasReleased());

  // An out-of-range query must not shift past the mask width either.
  CHECK_FALSE(state.isPressed(kButtonCount));
  CHECK_FALSE(state.wasPressed(200));
}

TEST_CASE("held time reports the injected duration") {
  State state;
  REQUIRE(state.inject(kConfirm, 700));

  // Long-press thresholds (EpubReaderActivity uses 600ms) must be reachable by
  // an injected activation, or remote input can never trigger a long press.
  CHECK(state.getHeldTime(0) == 700);
}

TEST_CASE("held time never shortens a concurrent physical hold") {
  State state;
  REQUIRE(state.inject(kConfirm, 100));

  CHECK(state.getHeldTime(900) == 900);
}

TEST_CASE("held time passes through untouched when nothing is injected") {
  State state;

  CHECK(state.getHeldTime(1234) == 1234);
}

TEST_CASE("the longest injected hold in a frame wins") {
  State state;
  REQUIRE(state.inject(kConfirm, 100));
  REQUIRE(state.inject(kBack, 800));

  CHECK(state.getHeldTime(0) == 800);
}
