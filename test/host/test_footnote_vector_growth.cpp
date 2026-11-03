#include <cstddef>
#include <utility>

#include "Epub/FootnoteEntry.h"
#include "Epub/FootnoteVectorGrowth.h"
#include "doctest/doctest.h"

namespace {
constexpr size_t kCriticalFloor = 32 * 1024;

constexpr size_t thresholdFor(const size_t requestBytes) { return requestBytes + kCriticalFloor; }
}  // namespace

TEST_CASE("footnote kBytesPerSlot is the live vector element") {
  CHECK(footnotegrowth::kBytesPerSlot == sizeof(std::pair<int, FootnoteEntry>));
}

TEST_CASE("footnote nextCapacity follows geometric growth with a floor") {
  CHECK(footnotegrowth::nextCapacity(0, 1) == footnotegrowth::kMinCapacity);
  CHECK(footnotegrowth::nextCapacity(1, 2) == 2);
  CHECK(footnotegrowth::nextCapacity(16, 17) == 32);
  CHECK(footnotegrowth::nextCapacity(32, 33) == 64);
  CHECK(footnotegrowth::nextCapacity(32, 500) == 500);
  CHECK(footnotegrowth::nextCapacity(64, 10) == 64);
}

TEST_CASE("footnote growthBytes is zero when the existing capacity suffices") {
  CHECK(footnotegrowth::growthBytes(64, 10) == 0);
  CHECK(footnotegrowth::growthBytes(64, 64) == 0);
  CHECK(footnotegrowth::growthBytes(64, 65) > 0);
}

TEST_CASE("footnote requestBytes charges one slot when no growth is due") {
  const size_t request = footnotegrowth::requestBytes(/*capacity=*/64, /*required=*/10);
  CHECK(request == footnotegrowth::kBytesPerSlot);
  CHECK(request < 1024);
}

TEST_CASE("footnote requestBytes charges the real growth when a reallocation is due") {
  CHECK(footnotegrowth::requestBytes(/*capacity=*/0, /*required=*/1) == 1 * footnotegrowth::kBytesPerSlot);
  CHECK(footnotegrowth::requestBytes(/*capacity=*/32, /*required=*/33) == 64 * footnotegrowth::kBytesPerSlot);
}

TEST_CASE("the measured device snapshot must no longer refuse a footnote") {
  constexpr size_t kMeasuredFreeHeap = 38156;
  constexpr size_t kOldFlatRequest = 8 * 1024;

  CHECK(thresholdFor(kOldFlatRequest) > kMeasuredFreeHeap);

  CHECK(thresholdFor(footnotegrowth::requestBytes(64, 40)) < kMeasuredFreeHeap);

  CHECK(thresholdFor(footnotegrowth::requestBytes(0, 1)) < kMeasuredFreeHeap);

  CHECK(thresholdFor(footnotegrowth::requestBytes(16, 17)) < kMeasuredFreeHeap);

  CHECK(thresholdFor(footnotegrowth::requestBytes(32, 33)) > kMeasuredFreeHeap);
}

TEST_CASE("a pathological footnote growth is still refused rather than waved through") {
  const size_t huge = footnotegrowth::requestBytes(4096, 8192);
  CHECK(huge > 64 * 1024);
  CHECK(thresholdFor(huge) > 38156);
}
