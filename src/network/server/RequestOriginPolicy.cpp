#include "network/server/RequestOriginPolicy.h"

#include <cctype>
#include <cstdint>
#include <cstring>
#include <string>

namespace network {

namespace {

bool isAllDigits(const std::string& s) {
  if (s.empty()) {
    return false;
  }
  for (char c : s) {
    if (c < '0' || c > '9') {
      return false;
    }
  }
  return true;
}

std::string stripPort(const std::string& host) {
  size_t colon = host.rfind(':');
  if (colon == std::string::npos) {
    return host;
  }
  std::string portPart = host.substr(colon + 1);
  if (isAllDigits(portPart)) {
    return host.substr(0, colon);
  }
  return host;
}

bool isIpv4Literal(const std::string& s) {
  if (s.empty()) {
    return false;
  }
  int dots = 0;
  size_t start = 0;
  for (size_t i = 0; i <= s.size(); ++i) {
    if (i == s.size() || s[i] == '.') {
      if (i == start) {
        return false;
      }
      if (i - start > 3) {
        return false;
      }
      int val = 0;
      for (size_t j = start; j < i; ++j) {
        if (s[j] < '0' || s[j] > '9') {
          return false;
        }
        val = val * 10 + (s[j] - '0');
      }
      if (val < 0 || val > 255) {
        return false;
      }
      if (i < s.size()) {
        dots++;
      }
      start = i + 1;
    }
  }
  return dots == 3;
}

bool isLocalhost(const std::string& s) {
  if (s.size() != 9) {
    return false;
  }
  std::string lower = s;
  for (char& c : lower) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return lower == "localhost";
}

bool endsWithLocal(const std::string& s) {
  if (s.size() < 6) {
    return false;
  }
  std::string suffix = s.substr(s.size() - 6);
  for (char& c : suffix) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return suffix == ".local";
}

void parseHostAndPort(const std::string& input, std::string& outHost, std::string& outPort) {
  size_t colon = input.rfind(':');
  if (colon != std::string::npos) {
    std::string port = input.substr(colon + 1);
    if (isAllDigits(port)) {
      outHost = input.substr(0, colon);
      uint32_t p = 0;
      for (char c : port) {
        p = p * 10 + (c - '0');
        if (p > 65535) {
          break;
        }
      }
      outPort = std::to_string(p);
    } else {
      outHost = input;
      outPort = "80";
    }
  } else {
    outHost = input;
    outPort = "80";
  }
  for (char& c : outHost) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
}

}  // namespace

OriginVerdict evaluateRequestOrigin(const std::string& host, const std::string& origin) {
  // 1. Host check (anti-rebinding)
  std::string hostWithoutPort = stripPort(host);
  if (!hostWithoutPort.empty() && !isIpv4Literal(hostWithoutPort) && !isLocalhost(hostWithoutPort) &&
      !endsWithLocal(hostWithoutPort)) {
    return OriginVerdict::ForeignHost;
  }

  // 2. Origin check
  if (origin.empty()) {
    return OriginVerdict::Allow;
  }
  if (origin == "null") {
    return OriginVerdict::CrossSite;
  }

  std::string originTarget;
  if (origin.size() >= 7 && strncasecmp(origin.c_str(), "http://", 7) == 0) {
    originTarget = origin.substr(7);
  } else if (origin.size() >= 8 && strncasecmp(origin.c_str(), "https://", 8) == 0) {
    originTarget = origin.substr(8);
  } else {
    return OriginVerdict::CrossSite;
  }

  size_t slash = originTarget.find('/');
  if (slash != std::string::npos) {
    originTarget = originTarget.substr(0, slash);
  }

  std::string origHost, origPort;
  parseHostAndPort(originTarget, origHost, origPort);

  std::string reqHost, reqPort;
  parseHostAndPort(host, reqHost, reqPort);

  if (origHost == reqHost && origPort == reqPort) {
    return OriginVerdict::Allow;
  }

  return OriginVerdict::CrossSite;
}

}  // namespace network
