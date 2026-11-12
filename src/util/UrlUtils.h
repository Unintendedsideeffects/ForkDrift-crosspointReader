#pragma once
#include <string>

namespace UrlUtils {

/**
 * Returns true if the URL starts with "https://"
 */
bool isHttpsUrl(const std::string& url);

/**
 * Returns true for plain-http URLs whose host is a numeric private/loopback
 * IPv4 address (10/8, 172.16/12, 192.168/16, 127/8). Hostnames are rejected
 * so DNS can't be used to smuggle a public origin past the check.
 */
bool isPrivateLanHttpUrl(const std::string& url);

/**
 * Prepend http:// if no protocol specified (server will redirect to https if needed)
 */
std::string ensureProtocol(const std::string& url);

/**
 * Extract host with protocol from URL (e.g., "http://example.com" from "http://example.com/path")
 */
std::string extractHost(const std::string& url);

/**
 * Percent-encode raw characters that esp_http_client rejects in a URL while preserving valid %HH sequences.
 */
std::string encodeUnsafeUrlChars(const std::string& url);

/**
 * True when both URLs have the same scheme, host and effective port. Host
 * comparison ignores case; a missing port means 80 for http and 443 for https.
 * Two empty strings are the same origin; an unparseable URL matches nothing.
 */
bool sameOrigin(const std::string& a, const std::string& b);

/**
 * Build full URL from server URL and path.
 * If path starts with /, it's an absolute path from the host root.
 * Otherwise, it's relative to the server URL.
 */
std::string buildUrl(const std::string& serverUrl, const std::string& path);

}  // namespace UrlUtils
