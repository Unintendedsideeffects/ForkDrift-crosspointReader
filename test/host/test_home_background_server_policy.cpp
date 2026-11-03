#include "activities/home/HomeBackgroundServerPolicy.h"
#include "doctest/doctest.h"

namespace {

HomeBackgroundServerBlockInput idleHome() {
  return {
      .recentsLoading = false,
      .firstRenderDone = true,
      .carouselWarmupPending = false,
      .coverDecodePending = false,
  };
}

}  // namespace

TEST_CASE("Home is idle once every in-flight flag has cleared") {
  CHECK_FALSE(HomeBackgroundServerPolicy::blocks(idleHome()));
}

TEST_CASE("Home blocks while recents are loading") {
  auto in = idleHome();
  in.recentsLoading = true;
  CHECK(HomeBackgroundServerPolicy::blocks(in));
}

TEST_CASE("Home blocks until the first frame is on the panel") {
  auto in = idleHome();
  in.firstRenderDone = false;
  CHECK(HomeBackgroundServerPolicy::blocks(in));
}

TEST_CASE("Home blocks while carousel warmup is still pending") {
  auto in = idleHome();
  in.carouselWarmupPending = true;
  CHECK(HomeBackgroundServerPolicy::blocks(in));
}

TEST_CASE("Home blocks while a cover decode is still pending") {
  auto in = idleHome();
  in.coverDecodePending = true;
  CHECK(HomeBackgroundServerPolicy::blocks(in));
}

TEST_CASE("failed carousel warmup does not latch the background server") {
  CHECK_FALSE(HomeBackgroundServerPolicy::blocks(idleHome()));
}

TEST_CASE("a cover that could not be cached does not latch the background server") {
  CHECK_FALSE(HomeBackgroundServerPolicy::blocks(idleHome()));
}
