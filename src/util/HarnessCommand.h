#pragma once

#include <cstdint>
#include <string_view>

namespace harness {

// Upper bound on simulated one-frame button holds (10 seconds). All firmware
// long-press thresholds lie in 350..3000 ms; 10,000 ms leaves >3x headroom for
// long-press tests while rejecting absurd or overflowing durations with BTN_ERR.
constexpr uint32_t kMaxHeldDurationMs = 10000;

enum class ButtonCommandStatus { Ok, MissingButton, InvalidHeldDuration };

struct ButtonCommand {
  ButtonCommandStatus status = ButtonCommandStatus::MissingButton;
  std::string_view buttonName;
  uint32_t heldDurationMs = 0;

  bool ok() const { return status == ButtonCommandStatus::Ok; }
};

inline ButtonCommand parseButtonCommand(const std::string_view payload) {
  const size_t separator = payload.find(':');
  const std::string_view buttonName = payload.substr(0, separator);
  if (buttonName.empty()) {
    return {};
  }

  if (separator == std::string_view::npos) {
    return {ButtonCommandStatus::Ok, buttonName, 0};
  }

  const std::string_view duration = payload.substr(separator + 1);
  if (duration.empty() || duration.find(':') != std::string_view::npos) {
    return {ButtonCommandStatus::InvalidHeldDuration, buttonName, 0};
  }

  uint32_t heldDurationMs = 0;
  for (const char digit : duration) {
    if (digit < '0' || digit > '9') {
      return {ButtonCommandStatus::InvalidHeldDuration, buttonName, 0};
    }

    const uint32_t value = static_cast<uint32_t>(digit - '0');
    if (heldDurationMs > (kMaxHeldDurationMs - value) / 10U) {
      return {ButtonCommandStatus::InvalidHeldDuration, buttonName, 0};
    }
    heldDurationMs = heldDurationMs * 10U + value;
  }

  return {ButtonCommandStatus::Ok, buttonName, heldDurationMs};
}

inline bool equalsIgnoreAsciiCase(const std::string_view left, const std::string_view right) {
  if (left.size() != right.size()) {
    return false;
  }

  for (size_t i = 0; i < left.size(); ++i) {
    const char leftChar = left[i] >= 'a' && left[i] <= 'z' ? static_cast<char>(left[i] - 'a' + 'A') : left[i];
    const char rightChar = right[i] >= 'a' && right[i] <= 'z' ? static_cast<char>(right[i] - 'a' + 'A') : right[i];
    if (leftChar != rightChar) {
      return false;
    }
  }
  return true;
}

}  // namespace harness
