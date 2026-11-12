#pragma once

#include <cstddef>
#include <string>
#include <vector>

// Access policy for SD-resident web plugins.
//
// Everything a hostile plugin.js could try to reach lives behind these checks:
// which directories count as plugins, which files inside one may be served or
// written, and which hosts the device will proxy to on the plugin's behalf.
// The unit is deliberately free of HAL and network dependencies so the rules
// can be tested on the host, where it is cheap to enumerate the nasty inputs.
namespace sdwebplugin {

// Root under which every plugin directory lives. Kept separate from the Lua
// plugin root (/plugins) so the two extension systems cannot shadow each other.
inline constexpr const char* kPluginRoot = "/.crosspoint/webplugins";

inline constexpr size_t kMaxNameLength = 32;
inline constexpr size_t kMaxRelativePathLength = 96;
inline constexpr size_t kMaxManifestBytes = 2048;

struct PluginEntry {
  std::string name;
  std::string title;
  std::string mount = "settings";  // "settings" or "files"
  std::vector<std::string> hosts;
};

// A plugin name is a single path segment used verbatim as a directory name.
// Restricting it to [A-Za-z0-9_-] means it can never introduce a separator, a
// parent reference, or a leading dot that would hide the directory.
bool isValidPluginName(const std::string& name);

// A relative path is what a plugin may ask the device to serve or write inside
// its own directory. Rejects absolute paths, backslashes, empty segments, and
// any "." or ".." segment, so the result cannot escape the plugin directory.
// Note that rejecting the ".." *segment* is what provides confinement --
// checking for the substring would wrongly reject a file named "a..b".
bool isSafeRelativePath(const std::string& path);

// Whether a relative path inside a plugin directory is a permissible target for
// write routes (POST /api/webplugin/fs and fetch). Writes are a narrower set
// than reads: a plugin's code and manifest are installed from the SD card only,
// so manifest.json, JavaScript, and markup that a browser would execute are
// refused. Comparisons are case-insensitive and dot-terminated segments are
// refused because FAT ignores case and strips trailing dots.
bool isWritablePluginPath(const std::string& relativePath);

// Absolute SD path for a file inside a plugin directory. Returns an empty
// string unless both components pass their checks, so callers cannot forget to
// validate before building the path.
std::string resolvePluginFilePath(const std::string& pluginName, const std::string& relativePath);

// Parses an optional manifest.json payload into `entry`. Anything empty,
// oversized (> kMaxManifestBytes), or not a valid JSON object is rejected and
// leaves `entry` untouched, so a malformed manifest cannot half-parse into a
// permissive allowlist.
bool applyManifestJson(const std::string& manifestJson, PluginEntry& entry);

// Host (with port, if present) from an http/https URL, lowercased. Returns an
// empty string for anything that is not a well-formed absolute http(s) URL --
// including scheme-relative "//host/path", which would otherwise inherit
// whatever scheme the caller assumed.
std::string hostFromUrl(const std::string& url);

// True when the URL's host matches one of the hosts the plugin declared in its
// manifest. Matching is exact on host[:port]; a manifest entry without a port
// also matches the default port for the URL's scheme, so "example.com" covers
// "https://example.com" and "https://example.com:443" but not
// "https://evil.example.com" or "https://example.com:8443".
//
// An empty allowlist denies everything. A plugin that declares no hosts gets no
// network, which is the safe reading of an omitted manifest field.
bool isHostAllowed(const std::vector<std::string>& allowedHosts, const std::string& url);

// Content type to serve a plugin asset with, chosen from its extension. Only
// the types a browser-side plugin legitimately needs are mapped; anything else
// is served as application/octet-stream so an unexpected upload cannot be
// coaxed into executing as script or markup in the web UI's origin.
const char* contentTypeForPath(const std::string& path);

}  // namespace sdwebplugin
