#include <ArduinoJson.h>

#include <limits>
#include <string>

#include "doctest/doctest.h"
#include "network/server/FontListJsonWriter.h"

TEST_CASE("font catalog writer preserves escaped strings across output chunks") {
  WebServer server;
  server.send(200, "application/json", "");
  network::FontListJsonWriter writer(server);
  const std::string name = std::string(400, 'x') + "\"\\\b\f\n\r\t\x01" + "é";
  writer.append("{\"name\":");
  writer.appendJsonString(name.c_str());
  writer.append(",\"empty\":");
  writer.appendJsonString("");
  writer.append(",\"size\":");
  writer.appendUnsigned(std::numeric_limits<unsigned long>::max());
  writer.append("}");
  writer.flush();
  const std::string json = server.response().body.toStdString();
  writer.flush();
  CHECK(server.response().body.toStdString() == json);

  JsonDocument doc;
  REQUIRE(deserializeJson(doc, json) == DeserializationError::Ok);
  CHECK(doc["name"].as<std::string>() == name);
  CHECK(doc["empty"].as<std::string>().empty());
  CHECK(doc["size"].as<unsigned long>() == std::numeric_limits<unsigned long>::max());
}
