#pragma once

struct HomeBackgroundServerBlockInput {
  bool recentsLoading = false;
  bool firstRenderDone = false;
  bool carouselWarmupPending = false;
  bool coverDecodePending = false;
};

struct HomeBackgroundServerPolicy {
  static bool blocks(const HomeBackgroundServerBlockInput& in) {
    if (in.recentsLoading || !in.firstRenderDone) {
      return true;
    }
    if (in.carouselWarmupPending || in.coverDecodePending) {
      return true;
    }
    return false;
  }
};
