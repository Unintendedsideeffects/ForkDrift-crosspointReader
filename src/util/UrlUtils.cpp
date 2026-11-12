#include "UrlUtils.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace UrlUtils {
namespace {
bool isHexDigit(const char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f'); }

struct Origin {
  std::string scheme;
  std::string host;
  int port = 0;
};

bool parseOrigin(const std::string& url, Origin& out) {
  const size_t schemeEnd = url.find("://");
  if (schemeEnd == std::string::npos || schemeEnd == 0) {
    return false;
  }

  std::string scheme = url.substr(0, schemeEnd);
  if (!std::isalpha(static_cast<unsigned char>(scheme[0]))) {
    return false;
  }
  for (char& c : scheme) {
    if (!std::isalnum(static_cast<unsigned char>(c)) && c != '+' && c != '-' && c != '.') {
      return false;
    }
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }

  int defaultPort = 0;
  if (scheme == "http") {
    defaultPort = 80;
  } else if (scheme == "https") {
    defaultPort = 443;
  }

  const size_t authorityStart = schemeEnd + 3;
  const size_t authorityEnd = url.find_first_of("/?#", authorityStart);
  const std::string authority =
      url.substr(authorityStart, authorityEnd == std::string::npos ? std::string::npos : authorityEnd - authorityStart);
  if (authority.empty()) {
    return false;
  }

  std::string hostPort = authority;
  const size_t userinfoEnd = authority.rfind('@');
  if (userinfoEnd != std::string::npos) {
    hostPort = authority.substr(userinfoEnd + 1);
  }
  if (hostPort.empty()) {
    return false;
  }

  std::string host;
  std::string portStr;
  bool hasPort = false;

  if (hostPort.front() == '[') {
    const size_t closeBracket = hostPort.find(']');
    if (closeBracket == std::string::npos) {
      return false;
    }
    host = hostPort.substr(0, closeBracket + 1);
    if (closeBracket + 1 < hostPort.size()) {
      if (hostPort[closeBracket + 1] != ':') {
        return false;
      }
      portStr = hostPort.substr(closeBracket + 2);
      hasPort = true;
    }
  } else {
    const size_t colon = hostPort.find(':');
    if (colon != std::string::npos) {
      host = hostPort.substr(0, colon);
      portStr = hostPort.substr(colon + 1);
      hasPort = true;
    } else {
      host = hostPort;
    }
  }

  if (host.empty() || host.find(' ') != std::string::npos) {
    return false;
  }

  for (char& c : host) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }

  int port = defaultPort;
  if (hasPort) {
    if (portStr.empty()) {
      return false;
    }
    unsigned long parsedPort = 0;
    for (char c : portStr) {
      if (c < '0' || c > '9') {
        return false;
      }
      parsedPort = parsedPort * 10 + (c - '0');
      if (parsedPort > 65535) {
        return false;
      }
    }
    if (parsedPort == 0) {
      return false;
    }
    port = static_cast<int>(parsedPort);
  }

  out.scheme = std::move(scheme);
  out.host = std::move(host);
  out.port = port;
  return true;
}

bool shouldEncode(const unsigned char c) {
  if (c <= 0x20 || c >= 0x7f) return true;
  switch (c) {
    case '"':
    case '<':
    case '>':
    case '\\':
    case '^':
    case '`':
    case '{':
    case '|':
    case '}':
      return true;
    default:
      return false;
  }
}
}  // namespace

bool isHttpsUrl(const std::string& url) { return url.size() >= 8 && url.compare(0, 8, "https://") == 0; }

bool isPrivateLanHttpUrl(const std::string& url) {
  static constexpr char kPrefix[] = "http://";
  static constexpr size_t kPrefixLen = sizeof(kPrefix) - 1;
  if (url.compare(0, kPrefixLen, kPrefix) != 0) {
    return false;
  }
  const size_t hostEnd = url.find_first_of(":/", kPrefixLen);
  const std::string host =
      url.substr(kPrefixLen, hostEnd == std::string::npos ? std::string::npos : hostEnd - kPrefixLen);
  // Numeric IPv4 only — a hostname here could resolve to a public address.
  if (!std::all_of(host.begin(), host.end(), [](char c) { return (c >= '0' && c <= '9') || c == '.'; })) {
    return false;
  }
  if (host.rfind("10.", 0) == 0 || host.rfind("192.168.", 0) == 0 || host.rfind("127.", 0) == 0) {
    return true;
  }
  if (host.rfind("172.", 0) == 0) {
    const int secondOctet = std::atoi(host.c_str() + 4);
    return secondOctet >= 16 && secondOctet <= 31;
  }
  return false;
}

std::string ensureProtocol(const std::string& url) {
  if (url.find("://") == std::string::npos) {
    return "http://" + url;
  }
  return url;
}

std::string extractHost(const std::string& url) {
  const size_t protocolEnd = url.find("://");
  if (protocolEnd == std::string::npos) {
    // No protocol, find first slash
    const size_t firstSlash = url.find('/');
    return firstSlash == std::string::npos ? url : url.substr(0, firstSlash);
  }
  // Find the first slash after the protocol
  const size_t hostStart = protocolEnd + 3;
  const size_t pathStart = url.find('/', hostStart);
  return pathStart == std::string::npos ? url : url.substr(0, pathStart);
}

std::string encodeUnsafeUrlChars(const std::string& url) {
  std::string out;
  out.reserve(url.size());
  for (size_t i = 0; i < url.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(url[i]);
    if (c == '%' && i + 2 < url.size() && isHexDigit(url[i + 1]) && isHexDigit(url[i + 2])) {
      out += url[i];
      out += url[i + 1];
      out += url[i + 2];
      i += 2;
    } else if (c == '%' || shouldEncode(c)) {
      char encoded[4];
      snprintf(encoded, sizeof(encoded), "%%%02X", c);
      out += encoded;
    } else {
      out += static_cast<char>(c);
    }
  }
  return out;
}

std::string buildUrl(const std::string& serverUrl, const std::string& path) {
  // If path is already an absolute URL (has protocol), use it directly
  if (path.find("://") != std::string::npos) {
    return encodeUnsafeUrlChars(path);
  }
  const std::string urlWithProtocol = ensureProtocol(serverUrl);
  if (path.empty()) {
    return encodeUnsafeUrlChars(urlWithProtocol);
  }
  if (path[0] == '/') {
    // Absolute path - use just the host
    return encodeUnsafeUrlChars(extractHost(urlWithProtocol) + path);
  }
  // Relative path - strip query string from base before appending
  std::string base = urlWithProtocol;
  const size_t queryPos = base.find('?');
  if (queryPos != std::string::npos) {
    base.resize(queryPos);
  }
  if (base.back() == '/') {
    return encodeUnsafeUrlChars(base + path);
  }
  return encodeUnsafeUrlChars(base + "/" + path);
}

bool sameOrigin(const std::string& a, const std::string& b) {
  if (a.empty() && b.empty()) {
    return true;
  }
  if (a.empty() || b.empty()) {
    return false;
  }

  Origin originA;
  Origin originB;
  if (!parseOrigin(a, originA) || !parseOrigin(b, originB)) {
    return false;
  }

  return originA.scheme == originB.scheme && originA.host == originB.host && originA.port == originB.port;
}

}  // namespace UrlUtils
