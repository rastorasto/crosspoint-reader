#include "BookFontStore.h"

#include <Logging.h>

#include <algorithm>
#include <cstring>

#include "CrossPointSettings.h"

namespace {
void copyFamily(char (&dst)[32], const char* src) {
  strncpy(dst, src ? src : "", sizeof(dst) - 1);
  dst[sizeof(dst) - 1] = '\0';
}
}  // namespace

bool BookFontStore::Font::operator==(const Font& other) const {
  return size == other.size && strcmp(family, other.family) == 0;
}

void BookFontStore::toJson(JsonDocument& doc) const {
  JsonArray arr = doc["books"].to<JsonArray>();
  for (const auto& entry : entries) {
    JsonObject obj = arr.add<JsonObject>();
    obj["path"] = entry.path;
    obj["family"] = entry.font.family;
    obj["size"] = entry.font.size;
  }
}

bool BookFontStore::fromJson(JsonVariantConst doc) {
  entries.clear();
  JsonArrayConst arr = doc["books"].as<JsonArrayConst>();
  entries.reserve(std::min(arr.size(), MAX_ENTRIES));
  for (JsonObjectConst obj : arr) {
    if (entries.size() >= MAX_ENTRIES) break;
    const char* path = obj["path"] | "";
    const int size = obj["size"] | 0;
    if (path[0] == '\0' || size <= 0 || size > UINT8_MAX) continue;
    Entry entry;
    entry.path = path;
    copyFamily(entry.font.family, obj["family"] | "");
    entry.font.size = static_cast<uint8_t>(size);
    entries.push_back(std::move(entry));
  }
  LOG_DBG("BFS", "Per-book fonts loaded (%d entries)", static_cast<int>(entries.size()));
  return true;
}

BookFontStore::Font BookFontStore::currentSettingsFont() {
  Font font;
  copyFamily(font.family, SETTINGS.sdFontFamilyName);
  font.size = SETTINGS.fontPointSize;
  return font;
}

void BookFontStore::applyToSettings(const Font& font) {
  copyFamily(SETTINGS.sdFontFamilyName, font.family);
  SETTINGS.fontPointSize = font.size;
}

void BookFontStore::beginBook(const std::string& bookPath) {
  endBook();  // a missed endBook() must not turn a book's font into the default
  defaultFont = currentSettingsFont();
  sessionBook = bookPath;
  sessionActive = true;

  const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& e) { return e.path == bookPath; });
  if (it != entries.end()) {
    LOG_DBG("BFS", "Book font: %s %u pt", it->font.family[0] ? it->font.family : "built-in", it->font.size);
    applyToSettings(it->font);
  }
}

void BookFontStore::rememberForCurrentBook() {
  if (!sessionActive) return;
  const Font current = currentSettingsFont();
  auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& e) { return e.path == sessionBook; });

  if (current == defaultFont) {
    if (it == entries.end()) return;
    entries.erase(it);
  } else if (it != entries.end()) {
    if (it->font == current) return;
    it->font = current;
    std::rotate(entries.begin(), it, it + 1);
  } else {
    if (entries.size() >= MAX_ENTRIES) entries.pop_back();  // drop the oldest before inserting
    entries.insert(entries.begin(), Entry{sessionBook, current});
  }
  saveToFile();
}

void BookFontStore::endBook() {
  if (!sessionActive) return;
  sessionActive = false;
  sessionBook.clear();
  applyToSettings(defaultFont);
}

bool BookFontStore::persistedFont(Font& out) const {
  if (!sessionActive) return false;
  out = defaultFont;
  return true;
}
