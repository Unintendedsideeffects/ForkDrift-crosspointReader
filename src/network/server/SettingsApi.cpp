#include "network/server/SettingsApi.h"

#include <ArduinoJson.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>

#include "CrossPointSettings.h"
#include "SdCardFontSystem.h"
#include "SettingsList.h"
#include "SpiBusMutex.h"
#include "core/features/FeatureModules.h"
#include "network/server/SettingsApply.h"

namespace {

bool isPasswordField(const SettingInfo& s) {
  if (s.obfuscated) {
    return true;
  }
  return s.key != nullptr && (strstr(s.key, "password") != nullptr || strstr(s.key, "Password") != nullptr);
}

// Serializes one setting as a JSON object into `output` (or a heap fallback in
// `large` when the serialized entry exceeds `outputSize`, e.g. `fontFamily`
// with many SD families). Returns the null-terminated buffer to send (starting
// with any prefix written before `offset`), or nullptr if the setting produces
// no JSON or an oversized allocation fails.
const char* serializeSettingJson(const SettingInfo& s, char* output, size_t outputSize, size_t offset,
                                 std::unique_ptr<char[]>& large) {
  JsonDocument doc;

  doc["key"] = s.key;
  doc["name"] = I18N.get(s.nameId);
  doc["category"] = I18N.get(s.category);

  switch (s.type) {
    case SettingType::TOGGLE: {
      doc["type"] = "toggle";
      doc["value"] = static_cast<int>(s.persistedValue());
      break;
    }
    case SettingType::ENUM: {
      doc["type"] = "enum";
      doc["value"] = static_cast<int>(s.persistedValue());
      JsonArray options = doc["options"].to<JsonArray>();
      JsonArray optionValues = doc["optionValues"].to<JsonArray>();
      if (s.dynamicValuesGetter) {
        for (const auto& opt : s.dynamicValuesGetter()) {
          options.add(opt.c_str());
        }
      } else {
        for (const auto& opt : s.enumValues) {
          options.add(I18N.get(opt));
        }
      }
      for (size_t i = 0; i < options.size(); ++i) {
        optionValues.add(i < s.enumPersistedValues.size() ? s.enumPersistedValues[i] : static_cast<uint8_t>(i));
      }
      break;
    }
    case SettingType::VALUE: {
      doc["type"] = "value";
      doc["value"] = static_cast<int>(s.persistedValue());
      doc["min"] = s.valueRange.min;
      doc["max"] = s.valueRange.max;
      doc["step"] = s.valueRange.step;
      break;
    }
    case SettingType::STRING: {
      doc["type"] = "string";
      if (isPasswordField(s)) {
        doc["value"] = "";
        doc["obfuscated"] = true;
        if (s.stringGetter) {
          doc["hasValue"] = !s.stringGetter().empty();
        } else if (s.stringPtr) {
          doc["hasValue"] = s.stringPtr[0] != '\0';
        } else {
          doc["hasValue"] = false;
        }
      } else if (s.stringGetter) {
        doc["value"] = s.stringGetter();
      } else if (s.stringMaxLen > 0) {
        doc["value"] = reinterpret_cast<const char*>(&SETTINGS) + s.stringOffset;
      }
      break;
    }
    default:
      return nullptr;
  }

  if (s.visibleWhen.key) {
    JsonObject vis = doc["visibleWhen"].to<JsonObject>();
    vis["key"] = s.visibleWhen.key;
    if (!s.visibleWhen.eqAnyOf.empty()) {
      JsonArray values = vis["eqAnyOf"].to<JsonArray>();
      for (const uint8_t value : s.visibleWhen.eqAnyOf) {
        values.add(value);
      }
    } else if (s.visibleWhen.notEqual) {
      vis["ne"] = static_cast<int>(s.visibleWhen.eq);
    } else {
      vis["eq"] = static_cast<int>(s.visibleWhen.eq);
    }
  }

  // Measure first: on a short buffer serializeJson truncates and returns what it
  // wrote, which cannot be told apart from an entry that exactly fit.
  const size_t avail = outputSize > offset ? outputSize - offset : 0;
  const size_t len = measureJson(doc);
  if (len < avail) {
    serializeJson(doc, output + offset, avail);
  } else {
    large.reset(new (std::nothrow) char[offset + len + 1]);
    if (!large) {
      LOG_ERR("WEB", "OOM: setting JSON for %s (%zu bytes)", s.key ? s.key : "(null)", len);
      return nullptr;
    }
    if (offset > 0) {
      large[0] = output[0];
    }
    serializeJson(doc, large.get() + offset, len + 1);
    return large.get();
  }
  return output;
}

// Per-setting stack buffer cap. Entries that fit use the stack buffer; larger
// entries (such as fontFamily with many SD families) fall back to a temporary
// heap allocation for that single setting.
constexpr size_t kSettingJsonCap = 768;

struct StreamState {
  network::SettingChunkSink sink;
  void* sinkCtx;
  bool first;
  uint16_t streamed;  // entries serialized and sent
  uint16_t dropped;   // keyed entries skipped because their JSON could not be serialized
};

// SettingSink for forEachSetting: serialize one setting and push it to the client
// as a chunk. Holds no heap state between calls — peak memory is one SettingInfo
// (from the generator) + one JsonDocument + the stack buffer below (or a single
// temporary heap buffer for an oversized setting).
void streamSettingToSink(void* vstate, SettingInfo&& s) {
  auto* state = static_cast<StreamState*>(vstate);
  if (!s.key) {
    return;  // ACTION / SECTION_HEADER entries carry no key and emit no JSON.
  }
  char buf[kSettingJsonCap + 1];  // +1 leaves room for a leading comma.
  size_t offset = 0;
  if (!state->first) {
    buf[0] = ',';
    offset = 1;
  }
  std::unique_ptr<char[]> large;
  const char* json = serializeSettingJson(s, buf, sizeof(buf), offset, large);
  if (!json) {
    // Oversized OOM: serializeSettingJson already logged the offending key. No
    // comma emitted and `first` unchanged, so the array stays well-formed.
    state->dropped++;
    return;
  }
  state->first = false;
  state->streamed++;
  state->sink(state->sinkCtx, json);
}

}  // namespace

namespace network {

void streamSettingsListJson(SettingChunkSink sink, void* ctx) {
  // All SD / font-registry access is confined to this guarded prelude. The font
  // family setting captures copies of the family names (see buildFontFamilySetting),
  // so once built it needs no further SD access. That lets the stream below run
  // lock-free — we never hold the SPI bus across a chunked network write.
  bool hasSleepImages = false;
  bool hasPokedexImages = false;
  SettingInfo fontFamily;
  {
    SpiBusMutex::Guard guard;
    sdFontSystem.refreshIfDirty();
    hasSleepImages = dirHasAnyImage("/sleep");
    hasPokedexImages = dirHasAnyImage("/sleep/pokedex");
    fontFamily = buildFontFamilySetting(&sdFontSystem.registry());
  }

  StreamState state{sink, ctx, true, 0, 0};
  sink(ctx, "[");
  forEachSetting(&streamSettingToSink, &state, hasSleepImages, hasPokedexImages, std::move(fontFamily));
  sink(ctx, "]");

  if (state.dropped > 0) {
    LOG_WRN("WEB", "Settings stream dropped %u oversized entries", static_cast<unsigned>(state.dropped));
  }
  LOG_DBG("WEB", "Settings stream complete: %u sent, %u dropped", static_cast<unsigned>(state.streamed),
          static_cast<unsigned>(state.dropped));
}

SettingsApplyResult applySettingsJson(const String& body) {
  JsonDocument doc;
  const DeserializationError err = deserializeJson(doc, body);
  if (err) {
    return {400, "text/plain", String("Invalid JSON: ") + err.c_str(), 0};
  }

  bool hasSleepImages = false;
  bool hasPokedexImages = false;
  SettingInfo fontFamily;
  {
    SpiBusMutex::Guard guard;
    sdFontSystem.refreshIfDirty();
    hasSleepImages = dirHasAnyImage("/sleep");
    hasPokedexImages = dirHasAnyImage("/sleep/pokedex");
    fontFamily = buildFontFamilySetting(&sdFontSystem.registry());
  }

  SettingsApplyTally tally;
  struct ApplyState {
    JsonDocument* doc;
    SettingsApplyTally* tally;
  } state{&doc, &tally};
  forEachSetting(
      [](void* ctx, SettingInfo&& info) {
        auto* applyState = static_cast<ApplyState*>(ctx);
        applySettingFromDoc(info, *applyState->doc, *applyState->tally);
      },
      &state, hasSleepImages, hasPokedexImages, std::move(fontFamily));

  core::FeatureModules::onWebSettingsApplied();
  if (tally.updatedKoreaderSettings) {
    core::FeatureModules::saveKoreaderSettings();
  }

  SETTINGS.enforceButtonLayoutConstraints();
  if (!SETTINGS.saveToFile()) {
    return {500, "text/plain", "Failed to persist settings", tally.appliedCount};
  }

  return {200, "text/plain", String("Applied ") + String(tally.appliedCount) + " setting(s)", tally.appliedCount};
}

}  // namespace network
