#pragma once
#include <ArduinoJson.h>
#include <PersistableStore.h>

#include <cstdint>
#include <string>
#include <vector>

// Per-book reading font (family + size), keyed by book path. The font in
// Settings -> Reader stays the default for books without an entry.
//
// While a book is open, SETTINGS holds the book's font in memory, but
// CrossPointSettings::toJson() persists the default (persistedFont()), so a
// save made mid-book never turns the book's font into the default.
// Session state is touched only from the main loop; settings saves from the
// web server never happen while a book is open.
class BookFontStore : public PersistableStore<BookFontStore> {
 public:
  static constexpr size_t MAX_ENTRIES = 32;

  struct Font {
    char family[32] = "";  // SD font family name; "" = built-in font
    uint8_t size = 0;      // reader point size
    bool operator==(const Font& other) const;
  };

 private:
  struct Entry {
    std::string path;
    Font font;
  };
  std::vector<Entry> entries;  // most recently changed first, at most MAX_ENTRIES

  // Reading session (not persisted).
  bool sessionActive = false;
  std::string sessionBook;
  Font defaultFont;

  BookFontStore() = default;
  ~BookFontStore() = default;
  friend class PersistableStore<BookFontStore>;

  static Font currentSettingsFont();
  static void applyToSettings(const Font& font);

 public:
  static const char* getFilePath() { return "/.crosspoint/book_fonts.json"; }
  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);

  // Book opened: remember the default font and put this book's font, if any,
  // into SETTINGS (memory only). Call before SD fonts are loaded.
  void beginBook(const std::string& bookPath);

  // Font changed inside the open book: store it as this book's font, or drop
  // the entry when it matches the default again. No-op outside a book.
  void rememberForCurrentBook();

  // Book closed: put the default font back into SETTINGS. SD fonts are not
  // reloaded here; the next book open loads what SETTINGS selects.
  void endBook();

  // Font CrossPointSettings writes to disk: the default while a book is open.
  // Returns false when no book is open (write SETTINGS as is).
  bool persistedFont(Font& out) const;
};

#define BOOK_FONTS BookFontStore::getInstance()
