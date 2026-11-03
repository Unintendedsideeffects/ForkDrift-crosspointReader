#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#include "doctest/doctest.h"
#include "util/HarnessCommand.h"

TEST_CASE("button harness command defaults to a zero-duration activation") {
  const auto parsed = harness::parseButtonCommand("BACK");

  CHECK(parsed.ok());
  CHECK(parsed.buttonName == "BACK");
  CHECK(parsed.heldDurationMs == 0);
}

TEST_CASE("button harness command parses an explicit held duration up to kMaxHeldDurationMs") {
  const auto parsed = harness::parseButtonCommand("PAGEFWD:1250");

  CHECK(parsed.ok());
  CHECK(parsed.buttonName == "PAGEFWD");
  CHECK(parsed.heldDurationMs == 1250);

  const auto zero = harness::parseButtonCommand("CONFIRM:0");
  CHECK(zero.ok());
  CHECK(zero.buttonName == "CONFIRM");
  CHECK(zero.heldDurationMs == 0);

  const std::string maxValid = "BACK:" + std::to_string(harness::kMaxHeldDurationMs);
  const auto atMax = harness::parseButtonCommand(maxValid);
  CHECK(atMax.ok());
  CHECK(atMax.buttonName == "BACK");
  CHECK(atMax.heldDurationMs == harness::kMaxHeldDurationMs);
}

TEST_CASE("button harness command rejects malformed, out-of-bounds, or overflowing durations") {
  CHECK(harness::parseButtonCommand("").status == harness::ButtonCommandStatus::MissingButton);
  CHECK(harness::parseButtonCommand(":1000").status == harness::ButtonCommandStatus::MissingButton);
  CHECK(harness::parseButtonCommand("BACK:").status == harness::ButtonCommandStatus::InvalidHeldDuration);
  CHECK(harness::parseButtonCommand("BACK:-1").status == harness::ButtonCommandStatus::InvalidHeldDuration);
  CHECK(harness::parseButtonCommand("BACK:1s").status == harness::ButtonCommandStatus::InvalidHeldDuration);
  CHECK(harness::parseButtonCommand("BACK:1:2").status == harness::ButtonCommandStatus::InvalidHeldDuration);

  const std::string aboveMax = "BACK:" + std::to_string(harness::kMaxHeldDurationMs + 1);
  CHECK(harness::parseButtonCommand(aboveMax).status == harness::ButtonCommandStatus::InvalidHeldDuration);

  const std::string overflow =
      "BACK:" + std::to_string(static_cast<uint64_t>(std::numeric_limits<uint32_t>::max()) + 1);
  CHECK(harness::parseButtonCommand(overflow).status == harness::ButtonCommandStatus::InvalidHeldDuration);
}

TEST_CASE("button harness ASCII case-insensitive comparison matches button names") {
  CHECK(harness::equalsIgnoreAsciiCase("CONFIRM", "CONFIRM"));
  CHECK(harness::equalsIgnoreAsciiCase("confirm", "CONFIRM"));
  CHECK(harness::equalsIgnoreAsciiCase("PageFwd", "PAGEFWD"));
  CHECK_FALSE(harness::equalsIgnoreAsciiCase("BACK", "CONFIRM"));
  CHECK_FALSE(harness::equalsIgnoreAsciiCase("BACK", "BACK2"));
}
