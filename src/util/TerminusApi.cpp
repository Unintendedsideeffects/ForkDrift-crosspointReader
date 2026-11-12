#include "util/TerminusApi.h"

#include <ArduinoJson.h>
#include <HttpOrigin.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <limits>

#include "util/UrlUtils.h"

namespace terminus_api {
namespace {

bool parseRefreshInterval(const JsonVariantConst value, uint32_t& out) {
  if (value.isNull()) {
    out = terminus_refresh::kDefaultIntervalS;
    return true;
  }

  if (value.is<uint32_t>()) {
    out = value.as<uint32_t>();
    return true;
  }

  if (!value.is<const char*>()) {
    return false;
  }

  const char* text = value.as<const char*>();
  if (!text || text[0] == '\0' || text[0] == '-') {
    return false;
  }

  errno = 0;
  char* end = nullptr;
  const unsigned long parsed = std::strtoul(text, &end, 10);
  if (errno == ERANGE || end == text || *end != '\0' || parsed > std::numeric_limits<uint32_t>::max()) {
    return false;
  }

  out = static_cast<uint32_t>(parsed);
  return true;
}

}  // namespace

bool isAllowedRemoteUrl(const std::string& url) {
  if (UrlUtils::isPrivateLanHttpUrl(url)) {
    return true;
  }
  if (!UrlUtils::isHttpsUrl(url)) {
    return false;
  }

  constexpr size_t kHttpsPrefixLength = 8;
  const size_t hostEnd = url.find_first_of("/:?#", kHttpsPrefixLength);
  const size_t hostLength = (hostEnd == std::string::npos ? url.size() : hostEnd) - kHttpsPrefixLength;
  if (hostLength == 0) {
    return false;
  }
  return std::none_of(url.begin(), url.end(), [](const unsigned char c) { return std::isspace(c) != 0; });
}

RedirectAction classifyRedirect(const std::string& currentUrl, const std::string& credentialUrl,
                                const std::string& nextUrl) {
  http_origin::Origin from;
  http_origin::Origin to;
  if (!http_origin::parse(nextUrl, to) || !isAllowedRemoteUrl(nextUrl)) {
    return RedirectAction::Refuse;
  }
  if (http_origin::parse(currentUrl, from) && http_origin::isDowngrade(from, to)) {
    return RedirectAction::Refuse;
  }
  return http_origin::extraHeadersFollowRedirect(credentialUrl, nextUrl) ? RedirectAction::FollowWithCredentials
                                                                         : RedirectAction::FollowWithoutCredentials;
}

std::string normalizeBaseUrl(std::string url) {
  while (!url.empty() && url.back() == '/') {
    url.pop_back();
  }
  if (url.empty() || url == kLegacyDefaultBaseUrl) {
    return kDefaultBaseUrl;
  }
  return url;
}

bool parseDisplayManifest(const std::string& json, DisplayManifest& out) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) {
    return false;
  }

  const char* imageUrl = doc["image_url"] | "";
  if (imageUrl[0] == '\0' || !isAllowedRemoteUrl(imageUrl)) {
    return false;
  }

  uint32_t requestedInterval = terminus_refresh::kDefaultIntervalS;
  if (!parseRefreshInterval(doc["refresh_rate"], requestedInterval)) {
    return false;
  }

  DisplayManifest parsed;
  parsed.imageUrl = imageUrl;
  parsed.refreshIntervalS = terminus_refresh::normalizeServerInterval(requestedInterval);
  out = std::move(parsed);
  return true;
}

std::string resolveSaveApiKey(const char* posted, const std::string& stored, const std::string& storedBaseUrl,
                              const std::string& newBaseUrl) {
  if (posted != nullptr && posted[0] != '\0') {
    return posted;
  }
  if (storedBaseUrl.empty() || UrlUtils::sameOrigin(storedBaseUrl, newBaseUrl)) {
    return stored;
  }
  return "";
}

}  // namespace terminus_api
