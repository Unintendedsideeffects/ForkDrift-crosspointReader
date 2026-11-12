#include "features/sd_web_plugins/Registration.h"

#include <FeatureFlags.h>

#if ENABLE_SD_WEB_PLUGINS
#include <ArduinoJson.h>
#include <BuildInfo.h>
#include <HTTPClient.h>
#include <HalStorage.h>
#include <Logging.h>
#include <SdWebPluginPolicy.h>
#include <WebServer.h>
#include <WiFiClientSecure.h>
#include <esp_task_wdt.h>

#include <memory>
#include <string>
#include <vector>

#include "SpiBusMutex.h"
#include "core/features/FeatureCatalog.h"
#include "network/html/SdWebPluginsPageHtml.generated.h"
#include "network/http/HttpDownloader.h"
#include "network/server/WebUtils.h"
#endif

#include "core/registries/WebRouteRegistry.h"

namespace features::sd_web_plugins {
namespace {

#if ENABLE_SD_WEB_PLUGINS

// Bounds. Every one of these caps something an SD-resident plugin controls, on
// a device where a single unbounded allocation is the difference between a slow
// page and a reboot.
constexpr size_t kMaxPlugins = 12;
constexpr size_t kMaxRelayRequestBytes = 32u * 1024u;
constexpr size_t kMaxRelayResponseBytes = 64u * 1024u;
constexpr size_t kMaxFsWriteBytes = 256u * 1024u;
constexpr size_t kAssetChunkBytes = 1024;

using sdwebplugin::PluginEntry;

void sendJsonError(WebServer* server, const int code, const char* message) {
  JsonDocument doc;
  doc["error"] = message;
  String out;
  serializeJson(doc, out);
  server->send(code, "application/json", out);
}

// Reads a small SD file whole (caller must hold SpiBusMutex). Anything larger
// than the cap is treated as absent rather than truncated, so a malformed
// manifest cannot half-parse into a permissive result.
bool readSmallSdFileUnlocked(const std::string& path, std::string& out, const size_t maxBytes) {
  HalFile file;
  if (!Storage.openFileForRead("SDWP", path.c_str(), file)) {
    return false;
  }
  const size_t size = file.size();
  if (size == 0 || size > maxBytes) {
    file.close();
    return false;
  }
  out.resize(size);
  const int read = file.read(out.data(), size);
  file.close();
  if (read < 0 || static_cast<size_t>(read) != size) {
    out.clear();
    return false;
  }
  return true;
}

// A plugin directory is one that contains plugin.js. manifest.json is optional
// and only ever *narrows* what the plugin gets: without it there is no host
// allowlist, so the plugin has no network access at all.
void applyManifestUnlocked(const std::string& pluginName, PluginEntry& entry) {
  std::string manifest;
  if (!readSmallSdFileUnlocked(std::string(sdwebplugin::kPluginRoot) + "/" + pluginName + "/manifest.json", manifest,
                               sdwebplugin::kMaxManifestBytes)) {
    return;
  }

  if (!sdwebplugin::applyManifestJson(manifest, entry)) {
    LOG_WRN("SDWP", "Plugin %s has an unparseable manifest.json; ignoring it", pluginName.c_str());
  }
}

std::vector<PluginEntry> scanPlugins() {
  std::vector<PluginEntry> plugins;
  SpiBusMutex::Guard guard;

  auto root = Storage.open(sdwebplugin::kPluginRoot);
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    return plugins;
  }
  root.rewindDirectory();

  char nameBuf[128];
  for (auto entry = root.openNextFile(); entry; entry = root.openNextFile()) {
    if (!entry.isDirectory()) {
      entry.close();
      continue;
    }
    entry.getName(nameBuf, sizeof(nameBuf));
    entry.close();

    const std::string name(nameBuf);
    if (!sdwebplugin::isValidPluginName(name)) {
      LOG_WRN("SDWP", "Skipping plugin directory with unusable name: %s", nameBuf);
      continue;
    }
    if (!Storage.exists((std::string(sdwebplugin::kPluginRoot) + "/" + name + "/plugin.js").c_str())) {
      continue;
    }

    PluginEntry plugin;
    plugin.name = name;
    plugin.title = name;
    plugin.mount = "settings";
    applyManifestUnlocked(name, plugin);
    plugins.push_back(std::move(plugin));

    if (plugins.size() >= kMaxPlugins) {
      LOG_WRN("SDWP", "Plugin limit (%zu) reached; remaining directories ignored", kMaxPlugins);
      break;
    }
  }
  root.close();
  return plugins;
}

// Looks a plugin up by name. Callers need the entry -- not just a yes/no --
// because the host allowlist travels with it.
bool findPlugin(const std::string& name, PluginEntry& out) {
  for (auto& plugin : scanPlugins()) {
    if (plugin.name == name) {
      out = std::move(plugin);
      return true;
    }
  }
  return false;
}

// Bounded sink for a relayed response body. Refuses to grow past the cap rather
// than letting a remote server decide how much of the heap to consume.
class BoundedSink final : public Stream {
 public:
  explicit BoundedSink(const size_t limit) : limit_(limit) {}

  size_t write(const uint8_t byte) override { return write(&byte, 1); }

  size_t write(const uint8_t* buffer, const size_t size) override {
    if (overflowed_ || data_.size() + size > limit_) {
      overflowed_ = true;
      return 0;
    }
    data_.append(reinterpret_cast<const char*>(buffer), size);
    return size;
  }

  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }

  bool overflowed() const { return overflowed_; }
  std::string& data() { return data_; }

 private:
  size_t limit_;
  std::string data_;
  bool overflowed_ = false;
};

std::unique_ptr<WiFiClient> makeClient(const std::string& url) {
  if (url.rfind("https://", 0) == 0) {
    auto* secure = new (std::nothrow) WiFiClientSecure();
    if (secure == nullptr) {
      return nullptr;
    }
    // Peer verification is off here because it is off everywhere in this
    // firmware -- there is no CA bundle on the device. The manifest allowlist,
    // not TLS, is what constrains where a plugin can reach.
    secure->setInsecure();
    return std::unique_ptr<WiFiClient>(secure);
  }
  return std::unique_ptr<WiFiClient>(new (std::nothrow) WiFiClient());
}

// GET /api/webplugins -> [{ name, title, mount, hosts }]
void handleList(WebServer* server) {
  JsonDocument doc;
  const JsonArray arr = doc.to<JsonArray>();
  for (const auto& plugin : scanPlugins()) {
    const JsonObject obj = arr.add<JsonObject>();
    obj["name"] = plugin.name;
    obj["title"] = plugin.title;
    obj["mount"] = plugin.mount;
    // Surfaced so the settings UI can show the user exactly what each plugin is
    // permitted to talk to, without them having to open manifest.json.
    const JsonArray hosts = obj["hosts"].to<JsonArray>();
    for (const auto& host : plugin.hosts) {
      hosts.add(host);
    }
  }

  String out;
  serializeJson(doc, out);
  server->send(200, "application/json", out);
}

// GET /webplugin?name=<plugin>&file=<relative path>
void handleAsset(WebServer* server) {
  const std::string name = server->arg("name").c_str();
  const std::string file = server->arg("file").c_str();

  const std::string path = sdwebplugin::resolvePluginFilePath(name, file);
  if (path.empty()) {
    sendJsonError(server, 400, "Bad plugin name or file path");
    return;
  }

  HalFile handle;
  size_t fileSize = 0;
  bool opened = false;
  {
    SpiBusMutex::Guard guard;
    if (Storage.openFileForRead("SDWP", path.c_str(), handle)) {
      fileSize = handle.size();
      opened = true;
    }
  }
  if (!opened) {
    sendJsonError(server, 404, "Not found");
    return;
  }

  server->setContentLength(fileSize);
  server->send(200, sdwebplugin::contentTypeForPath(file), "");

  char buffer[kAssetChunkBytes];
  while (true) {
    int read = 0;
    {
      SpiBusMutex::Guard guard;
      if (handle.available() > 0) {
        read = handle.read(buffer, sizeof(buffer));
      }
    }
    if (read <= 0) {
      break;
    }
    server->sendContent(buffer, static_cast<size_t>(read));
    esp_task_wdt_reset();
    yield();
  }
  {
    SpiBusMutex::Guard guard;
    handle.close();
  }
  server->sendContent("");
}

// POST /api/webplugin/relay {plugin, method, url, headers:{}, body}
//   -> {status, body, headers:[[name,value],...]}
//
// The device makes the request so a plugin page can reach a LAN service the
// browser would refuse to (CORS), and so requests originate from the device's
// network position. Both are exactly why it must be allowlisted.
void handleRelay(WebServer* server) {
  const String raw = server->arg("plain");
  if (raw.length() == 0 || raw.length() > kMaxRelayRequestBytes) {
    sendJsonError(server, 400, "Missing or oversized request body");
    return;
  }

  JsonDocument request;
  if (deserializeJson(request, raw.c_str()) != DeserializationError::Ok) {
    sendJsonError(server, 400, "Malformed JSON");
    return;
  }

  const std::string pluginName = request["plugin"].is<const char*>() ? request["plugin"].as<const char*>() : "";
  const std::string url = request["url"].is<const char*>() ? request["url"].as<const char*>() : "";
  std::string method = request["method"].is<const char*>() ? request["method"].as<const char*>() : "GET";
  // Not const: HTTPClient::sendRequest takes a mutable buffer.
  std::string body = request["body"].is<const char*>() ? request["body"].as<const char*>() : "";

  PluginEntry plugin;
  if (!findPlugin(pluginName, plugin)) {
    sendJsonError(server, 404, "Unknown plugin");
    return;
  }
  if (!sdwebplugin::isHostAllowed(plugin.hosts, url)) {
    LOG_WRN("SDWP", "Plugin %s tried to relay to a host outside its manifest", pluginName.c_str());
    sendJsonError(server, 403, "Host not listed in this plugin's manifest");
    return;
  }
  if (method != "GET" && method != "POST" && method != "PUT" && method != "DELETE") {
    sendJsonError(server, 400, "Unsupported method");
    return;
  }

  auto client = makeClient(url);
  if (!client) {
    sendJsonError(server, 503, "Out of memory");
    return;
  }

  HTTPClient http;
  if (!http.begin(*client, url.c_str())) {
    sendJsonError(server, 502, "Could not open connection");
    return;
  }
  http.addHeader("User-Agent", "CrossPoint-ESP32-" CROSSPOINT_VERSION);
  for (JsonPair header : request["headers"].as<JsonObject>()) {
    if (header.value().is<const char*>()) {
      http.addHeader(header.key().c_str(), header.value().as<const char*>());
    }
  }

  // Collected so a plugin can carry a session across relayed calls. Only these
  // are echoed back -- the response is not passed through wholesale.
  const char* collected[] = {"Set-Cookie", "Content-Type", "Location"};
  http.collectHeaders(collected, sizeof(collected) / sizeof(collected[0]));

  const int status = http.sendRequest(method.c_str(), reinterpret_cast<uint8_t*>(body.data()), body.size());
  if (status <= 0) {
    LOG_ERR("SDWP", "Relay to %s failed: %d", url.c_str(), status);
    http.end();
    sendJsonError(server, 502, "Upstream request failed");
    return;
  }

  BoundedSink sink(kMaxRelayResponseBytes);
  http.writeToStream(&sink);
  if (sink.overflowed()) {
    http.end();
    sendJsonError(server, 502, "Upstream response too large");
    return;
  }

  JsonDocument response;
  response["status"] = status;
  response["body"] = sink.data();
  const JsonArray headers = response["headers"].to<JsonArray>();
  for (int i = 0; i < http.headers(); ++i) {
    const JsonArray pair = headers.add<JsonArray>();
    pair.add(http.headerName(i).c_str());
    pair.add(http.header(i).c_str());
  }
  http.end();

  String out;
  serializeJson(response, out);
  server->send(200, "application/json", out);
}

// POST /api/webplugin/fetch {plugin, url, dest} -> {bytes}
// Streams a URL straight to SD so large assets never sit in the heap.
void handleFetch(WebServer* server) {
  const String raw = server->arg("plain");
  if (raw.length() == 0 || raw.length() > kMaxRelayRequestBytes) {
    sendJsonError(server, 400, "Missing or oversized request body");
    return;
  }

  JsonDocument request;
  if (deserializeJson(request, raw.c_str()) != DeserializationError::Ok) {
    sendJsonError(server, 400, "Malformed JSON");
    return;
  }

  const std::string pluginName = request["plugin"].is<const char*>() ? request["plugin"].as<const char*>() : "";
  const std::string url = request["url"].is<const char*>() ? request["url"].as<const char*>() : "";
  const std::string dest = request["dest"].is<const char*>() ? request["dest"].as<const char*>() : "";

  PluginEntry plugin;
  if (!findPlugin(pluginName, plugin)) {
    sendJsonError(server, 404, "Unknown plugin");
    return;
  }
  if (!sdwebplugin::isHostAllowed(plugin.hosts, url)) {
    sendJsonError(server, 403, "Host not listed in this plugin's manifest");
    return;
  }

  // The destination is confined to the plugin's own directory for the same
  // reason the asset route is: a plugin must not be able to overwrite firmware
  // state, another plugin's files, or the user's books. Writes are also refused
  // when the target is code or the manifest.
  if (!sdwebplugin::isWritablePluginPath(dest)) {
    sendJsonError(server, 403, "Plugin code and manifest cannot be written over the network");
    return;
  }
  const std::string destPath = sdwebplugin::resolvePluginFilePath(pluginName, dest);
  if (destPath.empty()) {
    sendJsonError(server, 400, "Bad destination path");
    return;
  }

  const size_t lastSlash = destPath.find_last_of('/');
  if (lastSlash != std::string::npos) {
    bool dirOk = false;
    {
      SpiBusMutex::Guard guard;
      dirOk = Storage.ensureDirectoryExists(destPath.substr(0, lastSlash).c_str());
    }
    if (!dirOk) {
      sendJsonError(server, 500, "Could not create directory");
      return;
    }
  }

  const auto result = HttpDownloader::downloadToFile(url, destPath);
  if (result != HttpDownloader::OK) {
    LOG_ERR("SDWP", "Plugin %s fetch failed: %d", pluginName.c_str(), static_cast<int>(result));
    sendJsonError(server, 502, "Download failed");
    return;
  }

  size_t bytes = 0;
  {
    SpiBusMutex::Guard guard;
    HalFile written;
    if (Storage.openFileForRead("SDWP", destPath.c_str(), written)) {
      bytes = written.size();
      written.close();
    }
  }

  JsonDocument response;
  response["bytes"] = bytes;
  String out;
  serializeJson(response, out);
  server->send(200, "application/json", out);
}

// POST /api/webplugin/fs?plugin=<name>&path=<relative> with a raw body.
void handleFsWrite(WebServer* server) {
  const std::string pluginName = server->arg("plugin").c_str();
  const std::string relative = server->arg("path").c_str();

  PluginEntry plugin;
  if (!findPlugin(pluginName, plugin)) {
    sendJsonError(server, 404, "Unknown plugin");
    return;
  }

  if (!sdwebplugin::isWritablePluginPath(relative)) {
    sendJsonError(server, 403, "Plugin code and manifest cannot be written over the network");
    return;
  }

  const std::string path = sdwebplugin::resolvePluginFilePath(pluginName, relative);
  if (path.empty()) {
    sendJsonError(server, 400, "Bad path");
    return;
  }

  const String body = server->arg("plain");
  if (body.length() > kMaxFsWriteBytes) {
    sendJsonError(server, 413, "Body too large");
    return;
  }

  const char* writeError = nullptr;
  size_t written = 0;
  {
    SpiBusMutex::Guard guard;
    const size_t lastSlash = path.find_last_of('/');
    if (lastSlash != std::string::npos && !Storage.ensureDirectoryExists(path.substr(0, lastSlash).c_str())) {
      writeError = "Could not create directory";
    } else {
      HalFile file;
      if (!Storage.openFileForWrite("SDWP", path.c_str(), file)) {
        writeError = "Could not open file for writing";
      } else {
        written = file.write(body.c_str(), body.length());
        file.close();
        if (written != static_cast<size_t>(body.length())) {
          writeError = "Short write - SD card may be full";
        }
      }
    }
  }
  if (writeError != nullptr) {
    sendJsonError(server, 500, writeError);
    return;
  }

  JsonDocument response;
  response["bytes"] = written;
  String out;
  serializeJson(response, out);
  server->send(200, "application/json", out);
}

bool shouldRegisterSdWebPluginRoutes() { return core::FeatureCatalog::isEnabled("sd_web_plugins"); }

void handleSdWebPluginsPage(WebServer* server) {
  sendPrecompressedHtml(server, SdWebPluginsPageHtml, SdWebPluginsPageHtmlCompressedSize);
  LOG_DBG("WEB", "Served SD web plugin host page");
}

const core::WebRouteSpec kSdWebPluginRoutes[] = {
    {"/plugins/sd", HTTP_GET, handleSdWebPluginsPage, nullptr},
    {"/api/webplugins", HTTP_GET, handleList, nullptr},
    {"/webplugin", HTTP_GET, handleAsset, nullptr},
    {"/api/webplugin/relay", HTTP_POST, handleRelay, nullptr},
    {"/api/webplugin/fetch", HTTP_POST, handleFetch, nullptr},
    {"/api/webplugin/fs", HTTP_POST, handleFsWrite, nullptr},
};

#endif  // ENABLE_SD_WEB_PLUGINS

}  // namespace

void registerFeature() {
#if ENABLE_SD_WEB_PLUGINS
  core::WebRouteEntry webRouteEntry{};
  webRouteEntry.routeId = "sd_web_plugins";
  webRouteEntry.shouldRegister = shouldRegisterSdWebPluginRoutes;
  webRouteEntry.routes = kSdWebPluginRoutes;
  webRouteEntry.routeCount = sizeof(kSdWebPluginRoutes) / sizeof(kSdWebPluginRoutes[0]);
  core::WebRouteRegistry::add(webRouteEntry);
#endif
}

}  // namespace features::sd_web_plugins
