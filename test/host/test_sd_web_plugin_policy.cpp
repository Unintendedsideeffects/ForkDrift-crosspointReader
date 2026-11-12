#include <cstring>

#include "SdWebPluginPolicy.h"
#include "doctest/doctest.h"

using namespace sdwebplugin;

TEST_CASE("SdWebPluginPolicy: isValidPluginName accepts plain names") {
  CHECK(isValidPluginName("terminus"));
  CHECK(isValidPluginName("pokemon-party"));
  CHECK(isValidPluginName("my_plugin_2"));
}

TEST_CASE("SdWebPluginPolicy: isValidPluginName rejects separators and traversal") {
  CHECK_FALSE(isValidPluginName(""));
  CHECK_FALSE(isValidPluginName("."));
  CHECK_FALSE(isValidPluginName(".."));
  CHECK_FALSE(isValidPluginName("a/b"));
  CHECK_FALSE(isValidPluginName("../etc"));
  CHECK_FALSE(isValidPluginName("a\\b"));
  CHECK_FALSE(isValidPluginName(".hidden"));
  CHECK_FALSE(isValidPluginName("has space"));
  CHECK_FALSE(isValidPluginName(std::string(kMaxNameLength + 1, 'a')));
}

TEST_CASE("SdWebPluginPolicy: isSafeRelativePath accepts ordinary assets") {
  CHECK(isSafeRelativePath("plugin.js"));
  CHECK(isSafeRelativePath("assets/sprites.png"));
  CHECK(isSafeRelativePath("data/cache/party.bin"));
  // A dot run inside a segment is fine -- only a whole ".." segment escapes.
  CHECK(isSafeRelativePath("notes..txt"));
}

TEST_CASE("SdWebPluginPolicy: isSafeRelativePath rejects escapes") {
  CHECK_FALSE(isSafeRelativePath(""));
  CHECK_FALSE(isSafeRelativePath("/etc/passwd"));
  CHECK_FALSE(isSafeRelativePath(".."));
  CHECK_FALSE(isSafeRelativePath("../secrets"));
  CHECK_FALSE(isSafeRelativePath("a/../../b"));
  CHECK_FALSE(isSafeRelativePath("a/./b"));
  CHECK_FALSE(isSafeRelativePath("a//b"));
  CHECK_FALSE(isSafeRelativePath("a/"));
  CHECK_FALSE(isSafeRelativePath("a\\..\\b"));
  CHECK_FALSE(isSafeRelativePath(std::string(kMaxRelativePathLength + 1, 'a')));
}

TEST_CASE("SdWebPluginPolicy: resolvePluginFilePath builds confined path under /.crosspoint/webplugins or nothing") {
  CHECK(resolvePluginFilePath("terminus", "plugin.js") == "/.crosspoint/webplugins/terminus/plugin.js");
  CHECK(resolvePluginFilePath("terminus", "../../boot.bin").empty());
  CHECK(resolvePluginFilePath("..", "plugin.js").empty());
}

TEST_CASE("SdWebPluginPolicy: applyManifestJson parses title, mount, and host allowlist") {
  PluginEntry entry;
  entry.name = "my-plugin";
  entry.title = "my-plugin";
  entry.mount = "settings";

  const char* json = R"({
    "title": "My Plugin",
    "mount": "files",
    "hosts": ["192.168.86.25:2300", "example.com", 42, null]
  })";
  CHECK(applyManifestJson(json, entry));
  CHECK(entry.title == "My Plugin");
  CHECK(entry.mount == "files");
  REQUIRE(entry.hosts.size() == 2);
  CHECK(entry.hosts[0] == "192.168.86.25:2300");
  CHECK(entry.hosts[1] == "example.com");
}

TEST_CASE("SdWebPluginPolicy: applyManifestJson keeps safe defaults on partial, invalid, or oversized manifest") {
  PluginEntry entry;
  entry.name = "solo";
  entry.title = "solo";
  entry.mount = "settings";

  // Unknown mount is ignored; missing hosts leaves allowlist empty.
  CHECK(applyManifestJson(R"({"mount": "somewhere-else"})", entry));
  CHECK(entry.title == "solo");
  CHECK(entry.mount == "settings");
  CHECK(entry.hosts.empty());

  // Malformed JSON, non-object JSON, empty input, and oversized input fail and
  // do not grant any hosts.
  CHECK_FALSE(applyManifestJson("", entry));
  CHECK_FALSE(applyManifestJson("{not-json", entry));
  CHECK_FALSE(applyManifestJson(R"(["example.com"])", entry));
  const std::string oversized = std::string("{\"title\":\"") + std::string(kMaxManifestBytes, 'x') + "\"}";
  CHECK_FALSE(applyManifestJson(oversized, entry));
  CHECK(entry.hosts.empty());
}

TEST_CASE("SdWebPluginPolicy: hostFromUrl parses scheme and authority") {
  CHECK(hostFromUrl("http://example.com/path") == "example.com");
  CHECK(hostFromUrl("https://example.com:8443/a?b#c") == "example.com:8443");
  CHECK(hostFromUrl("HTTPS://Example.COM/") == "example.com");
  CHECK(hostFromUrl("http://192.168.86.25:2300") == "192.168.86.25:2300");
}

TEST_CASE("SdWebPluginPolicy: hostFromUrl rejects what it cannot vouch for") {
  CHECK(hostFromUrl("").empty());
  CHECK(hostFromUrl("//example.com/path").empty());
  CHECK(hostFromUrl("ftp://example.com/").empty());
  CHECK(hostFromUrl("javascript:alert(1)").empty());
  CHECK(hostFromUrl("http://[::1]/").empty());
  CHECK(hostFromUrl("http://example.com:notaport/").empty());
}

TEST_CASE("SdWebPluginPolicy: hostFromUrl does not let userinfo masquerade as host") {
  CHECK(hostFromUrl("https://allowed.example@evil.example/") == "evil.example");
  CHECK(hostFromUrl("https://a@b@evil.example/") == "evil.example");
}

TEST_CASE("SdWebPluginPolicy: isHostAllowed denies empty allowlist") {
  CHECK_FALSE(isHostAllowed({}, "https://example.com/"));
}

TEST_CASE("SdWebPluginPolicy: isHostAllowed matches exact host") {
  const std::vector<std::string> allowed{"example.com", "192.168.86.25:2300"};
  CHECK(isHostAllowed(allowed, "https://example.com/x"));
  CHECK(isHostAllowed(allowed, "http://192.168.86.25:2300/api"));
  CHECK_FALSE(isHostAllowed(allowed, "https://evil.example.com/"));
  CHECK_FALSE(isHostAllowed(allowed, "https://notexample.com/"));
}

TEST_CASE("SdWebPluginPolicy: isHostAllowed does not imply subdomains") {
  const std::vector<std::string> allowed{"example.com"};
  CHECK_FALSE(isHostAllowed(allowed, "https://sub.example.com/"));
  CHECK_FALSE(isHostAllowed(allowed, "https://example.com.evil.test/"));
}

TEST_CASE("SdWebPluginPolicy: isHostAllowed treats portless entry as default port only") {
  const std::vector<std::string> allowed{"example.com"};
  CHECK(isHostAllowed(allowed, "https://example.com/"));
  CHECK(isHostAllowed(allowed, "https://example.com:443/"));
  CHECK(isHostAllowed(allowed, "http://example.com:80/"));
  // Same host, different service -- the user exposed one port, not the machine.
  CHECK_FALSE(isHostAllowed(allowed, "https://example.com:8443/"));
}

TEST_CASE("SdWebPluginPolicy: isHostAllowed blocks userinfo spoofing") {
  const std::vector<std::string> allowed{"example.com"};
  CHECK_FALSE(isHostAllowed(allowed, "https://example.com@evil.test/"));
}

TEST_CASE("SdWebPluginPolicy: contentTypeForPath maps plugin assets and refuses html") {
  CHECK(std::strcmp(contentTypeForPath("plugin.js"), "application/javascript") == 0);
  CHECK(std::strcmp(contentTypeForPath("a/b/style.CSS"), "text/css") == 0);
  CHECK(std::strcmp(contentTypeForPath("manifest.json"), "application/json") == 0);
  CHECK(std::strcmp(contentTypeForPath("sprite.png"), "image/png") == 0);
  // An HTML asset would run as script in the web UI's origin.
  CHECK(std::strcmp(contentTypeForPath("evil.html"), "application/octet-stream") == 0);
  CHECK(std::strcmp(contentTypeForPath("payload.bin"), "application/octet-stream") == 0);
}

TEST_CASE("SdWebPluginPolicy: isWritablePluginPath accepts data files") {
  CHECK(isWritablePluginPath("cache.bin"));
  CHECK(isWritablePluginPath("data/sprites.bin"));
  CHECK(isWritablePluginPath("notes.txt"));
  CHECK(isWritablePluginPath("img/cover.png"));
  CHECK(isWritablePluginPath("state.json"));
  CHECK(isWritablePluginPath("data/manifest.json.bak"));
}

TEST_CASE("SdWebPluginPolicy: isWritablePluginPath refuses code and the manifest") {
  // JavaScript and module files
  CHECK_FALSE(isWritablePluginPath("plugin.js"));
  CHECK_FALSE(isWritablePluginPath("PLUGIN.JS"));
  CHECK_FALSE(isWritablePluginPath("Plugin.Js"));
  CHECK_FALSE(isWritablePluginPath("lib/helper.js"));
  CHECK_FALSE(isWritablePluginPath("a.mjs"));

  // Manifest files (root or nested)
  CHECK_FALSE(isWritablePluginPath("manifest.json"));
  CHECK_FALSE(isWritablePluginPath("MANIFEST.JSON"));
  CHECK_FALSE(isWritablePluginPath("sub/manifest.json"));

  // Markup and vector graphics that run script
  CHECK_FALSE(isWritablePluginPath("icon.svg"));
  CHECK_FALSE(isWritablePluginPath("page.html"));
  CHECK_FALSE(isWritablePluginPath("page.htm"));
  CHECK_FALSE(isWritablePluginPath("x.xhtml"));

  // Dot-terminated segments (FAT strips trailing dots)
  CHECK_FALSE(isWritablePluginPath("plugin.js."));
  CHECK_FALSE(isWritablePluginPath("plugin.js.."));
  CHECK_FALSE(isWritablePluginPath("data./x.bin"));

  // Everything isSafeRelativePath already refuses
  CHECK_FALSE(isWritablePluginPath(""));
  CHECK_FALSE(isWritablePluginPath("../x.bin"));
  CHECK_FALSE(isWritablePluginPath("/x.bin"));
  CHECK_FALSE(isWritablePluginPath("a//b.bin"));
}
