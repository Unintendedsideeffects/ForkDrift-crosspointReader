#include "SdWebPluginPolicy.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cctype>

namespace sdwebplugin {
namespace {

bool isNameChar(const char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
}

// Path characters are name characters plus '.' and '/'. Notably absent: '\',
// which some filesystem layers treat as a separator, and every control or
// whitespace character, which have no business in a plugin asset name.
bool isPathChar(const char c) { return isNameChar(c) || c == '.' || c == '/'; }

std::string toLower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

bool endsWith(const std::string& value, const char* suffix) {
  const std::string s(suffix);
  return value.size() >= s.size() && value.compare(value.size() - s.size(), s.size(), s) == 0;
}

constexpr const char* kRefusedWriteExtensions[] = {
    ".js", ".mjs", ".svg", ".html", ".htm", ".xhtml",
};

// Splits "host:port" into its parts. Returns false when the port is present but
// not a plain number, so a manifest entry can never match by accident.
bool splitHostPort(const std::string& hostPort, std::string& host, std::string& port) {
  const size_t colon = hostPort.rfind(':');
  if (colon == std::string::npos) {
    host = hostPort;
    port.clear();
    return true;
  }

  host = hostPort.substr(0, colon);
  port = hostPort.substr(colon + 1);
  if (port.empty()) {
    return false;
  }
  return std::all_of(port.begin(), port.end(), [](const unsigned char c) { return std::isdigit(c) != 0; });
}

}  // namespace

bool isValidPluginName(const std::string& name) {
  if (name.empty() || name.size() > kMaxNameLength) {
    return false;
  }
  return std::all_of(name.begin(), name.end(), [](const char c) { return isNameChar(c); });
}

bool isSafeRelativePath(const std::string& path) {
  if (path.empty() || path.size() > kMaxRelativePathLength) {
    return false;
  }
  if (path.front() == '/' || path.back() == '/') {
    return false;
  }
  if (!std::all_of(path.begin(), path.end(), [](const char c) { return isPathChar(c); })) {
    return false;
  }

  // Walk segments so "." and ".." are rejected as whole components. A file
  // legitimately named "notes..txt" contains "..", so substring checks are both
  // too strict and, for "a/../../b", too loose about what they actually prove.
  size_t start = 0;
  while (start <= path.size()) {
    const size_t slash = path.find('/', start);
    const size_t end = slash == std::string::npos ? path.size() : slash;
    const std::string segment = path.substr(start, end - start);
    if (segment.empty() || segment == "." || segment == "..") {
      return false;
    }
    if (slash == std::string::npos) {
      break;
    }
    start = slash + 1;
  }

  return true;
}

bool isWritablePluginPath(const std::string& relativePath) {
  if (!isSafeRelativePath(relativePath)) {
    return false;
  }

  const std::string lower = toLower(relativePath);

  size_t start = 0;
  std::string lastSegment;
  while (start <= lower.size()) {
    const size_t slash = lower.find('/', start);
    const size_t end = slash == std::string::npos ? lower.size() : slash;
    const std::string segment = lower.substr(start, end - start);
    if (segment.empty() || segment.back() == '.') {
      return false;
    }
    lastSegment = segment;
    if (slash == std::string::npos) {
      break;
    }
    start = slash + 1;
  }

  if (lastSegment == "manifest.json") {
    return false;
  }

  for (const char* ext : kRefusedWriteExtensions) {
    if (endsWith(lower, ext)) {
      return false;
    }
  }

  return true;
}

std::string resolvePluginFilePath(const std::string& pluginName, const std::string& relativePath) {
  if (!isValidPluginName(pluginName) || !isSafeRelativePath(relativePath)) {
    return {};
  }
  return std::string(kPluginRoot) + "/" + pluginName + "/" + relativePath;
}

bool applyManifestJson(const std::string& manifestJson, PluginEntry& entry) {
  if (manifestJson.empty() || manifestJson.size() > kMaxManifestBytes) {
    return false;
  }

  JsonDocument doc;
  if (deserializeJson(doc, manifestJson) != DeserializationError::Ok || !doc.is<JsonObjectConst>()) {
    return false;
  }

  if (doc["title"].is<const char*>()) {
    entry.title = doc["title"].as<const char*>();
  }
  if (doc["mount"].is<const char*>()) {
    const std::string mount = doc["mount"].as<const char*>();
    if (mount == "settings" || mount == "files") {
      entry.mount = mount;
    }
  }
  if (doc["hosts"].is<JsonArrayConst>()) {
    entry.hosts.clear();
    for (JsonVariantConst host : doc["hosts"].as<JsonArrayConst>()) {
      if (host.is<const char*>()) {
        entry.hosts.emplace_back(host.as<const char*>());
      }
    }
  }
  return true;
}

std::string hostFromUrl(const std::string& url) {
  const std::string lowered = toLower(url);

  size_t authorityStart = 0;
  if (lowered.rfind("http://", 0) == 0) {
    authorityStart = 7;
  } else if (lowered.rfind("https://", 0) == 0) {
    authorityStart = 8;
  } else {
    // Anything else -- including "//host/path", "javascript:", or a bare path --
    // has no scheme we are willing to infer.
    return {};
  }

  const size_t authorityEnd = lowered.find_first_of("/?#", authorityStart);
  std::string authority = lowered.substr(
      authorityStart, authorityEnd == std::string::npos ? std::string::npos : authorityEnd - authorityStart);

  // Userinfo is the classic way to make a URL *look* like it points at an
  // allowed host: https://allowed.example@evil.example/ resolves to evil.
  // The host is whatever follows the last '@'.
  const size_t at = authority.rfind('@');
  if (at != std::string::npos) {
    authority = authority.substr(at + 1);
  }

  // IPv6 literals are refused rather than parsed. The device talks to LAN and
  // internet hosts by name or IPv4; accepting bracketed literals here would add
  // a parsing path whose only users would be trying to confuse it.
  if (authority.empty() || authority.find('[') != std::string::npos || authority.find(']') != std::string::npos) {
    return {};
  }

  std::string host;
  std::string port;
  if (!splitHostPort(authority, host, port) || host.empty()) {
    return {};
  }

  return port.empty() ? host : host + ":" + port;
}

bool isHostAllowed(const std::vector<std::string>& allowedHosts, const std::string& url) {
  if (allowedHosts.empty()) {
    return false;
  }

  const std::string target = hostFromUrl(url);
  if (target.empty()) {
    return false;
  }

  const std::string lowered = toLower(url);
  const char* defaultPort = lowered.rfind("https://", 0) == 0 ? "443" : "80";

  std::string targetHost;
  std::string targetPort;
  if (!splitHostPort(target, targetHost, targetPort)) {
    return false;
  }
  if (targetPort.empty()) {
    targetPort = defaultPort;
  }

  for (const auto& allowed : allowedHosts) {
    std::string allowedHost;
    std::string allowedPort;
    if (!splitHostPort(toLower(allowed), allowedHost, allowedPort) || allowedHost.empty()) {
      continue;
    }
    // A manifest entry without a port means "this host on its default port",
    // not "this host on any port" -- an open port wildcard would let a plugin
    // reach an unrelated service on a machine the user only meant to expose
    // one of.
    if (allowedPort.empty()) {
      allowedPort = defaultPort;
    }
    if (allowedHost == targetHost && allowedPort == targetPort) {
      return true;
    }
  }

  return false;
}

const char* contentTypeForPath(const std::string& path) {
  const std::string lowered = toLower(path);
  if (endsWith(lowered, ".js")) return "application/javascript";
  if (endsWith(lowered, ".css")) return "text/css";
  if (endsWith(lowered, ".json")) return "application/json";
  if (endsWith(lowered, ".svg")) return "image/svg+xml";
  if (endsWith(lowered, ".png")) return "image/png";
  if (endsWith(lowered, ".jpg") || endsWith(lowered, ".jpeg")) return "image/jpeg";
  if (endsWith(lowered, ".gif")) return "image/gif";
  if (endsWith(lowered, ".bmp")) return "image/bmp";
  if (endsWith(lowered, ".txt")) return "text/plain; charset=utf-8";
  // Deliberately not text/html: a plugin asset is loaded into the web UI's
  // origin, and an HTML asset would be a same-origin script injection point.
  return "application/octet-stream";
}

}  // namespace sdwebplugin
