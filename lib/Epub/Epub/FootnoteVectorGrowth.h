#pragma once

#include <cstddef>
#include <utility>

#include "FootnoteEntry.h"

// Growth arithmetic for ChapterHtmlSlimParser's pendingFootnotes vector
// (std::vector<std::pair<int, FootnoteEntry>>).
//
// A flat 8KB request plus HeapGuard's reserve rejected even the first link
// under pressure. Charge for the actual next vector allocation instead. The
// parser caps the vector at 512 entries, keeping this arithmetic bounded.
// sizeof follows FootnoteEntry if its serialized fields change.
namespace footnotegrowth {

constexpr size_t kBytesPerSlot = sizeof(std::pair<int, FootnoteEntry>);

constexpr size_t kMinCapacity = 1;

constexpr size_t nextCapacity(const size_t currentCapacity, const size_t requiredSlots) {
  if (currentCapacity >= requiredSlots) {
    return currentCapacity;
  }
  size_t grown = currentCapacity * 2;
  if (grown < requiredSlots) {
    grown = requiredSlots;
  }
  if (grown < kMinCapacity) {
    grown = kMinCapacity;
  }
  return grown;
}

constexpr size_t growthBytes(const size_t currentCapacity, const size_t requiredSlots) {
  const size_t grown = nextCapacity(currentCapacity, requiredSlots);
  return grown == currentCapacity ? 0 : grown * kBytesPerSlot;
}

constexpr size_t requestBytes(const size_t currentCapacity, const size_t requiredSlots) {
  const size_t growth = growthBytes(currentCapacity, requiredSlots);
  return growth > 0 ? growth : kBytesPerSlot;
}

}  // namespace footnotegrowth
