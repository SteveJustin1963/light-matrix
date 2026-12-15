// Preferences shim: stores the sketch's key/value pairs in a SQLite database
// (table kv), so learned entries survive restarts like flash does on the ESP32.
//
// Reads come from an in-memory copy loaded once. Writes are batched per
// end() call and committed in one transaction.
#pragma once
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Arduino.h"

#ifndef SIM_DB_PATH
#define SIM_DB_PATH "assistant.db"
#endif

// The SQLite C API, declared here so the build needs no sqlite3.h.
// The library is linked by build.sh.
extern "C" {
struct sqlite3;
struct sqlite3_stmt;
int sqlite3_open(const char* filename, sqlite3** db);
int sqlite3_exec(sqlite3* db, const char* sql, void* cb, void* arg, char** errmsg);
int sqlite3_prepare_v2(sqlite3* db, const char* sql, int nbyte, sqlite3_stmt** stmt, const char** tail);
int sqlite3_bind_text(sqlite3_stmt* stmt, int index, const char* text, int nbyte, void (*destructor)(void*));
int sqlite3_step(sqlite3_stmt* stmt);
const unsigned char* sqlite3_column_text(sqlite3_stmt* stmt, int col);
int sqlite3_finalize(sqlite3_stmt* stmt);
int sqlite3_reset(sqlite3_stmt* stmt);
}

#define SQLITE_ROW 100
#define SQLITE_DONE 101
#define SQLITE_TRANSIENT ((void (*)(void*))-1)

class Preferences {
public:
  bool begin(const char*, bool readOnly = false) {
    readOnly_ = readOnly;
    if (!open_) open();
    return true;
  }
  void end() {
    if (!readOnly_ && !pending_.empty()) flush();
  }
  void putUInt(const char* k, unsigned v) { put(k, std::to_string(v)); }
  unsigned getUInt(const char* k, unsigned def) const {
    auto it = map_.find(k);
    return it == map_.end() ? def : (unsigned)std::stoul(it->second);
  }
  void putString(const char* k, const String& v) { put(k, v.c_str()); }
  String getString(const char* k, const char* def) const {
    auto it = map_.find(k);
    return it == map_.end() ? String(def) : String(it->second);
  }

private:
  void put(const char* k, const std::string& v) {
    auto it = map_.find(k);
    if (it != map_.end() && it->second == v) return;  // unchanged, nothing to write
    map_[k] = v;
    pending_.emplace_back(k, v);
  }

  void open() {
    const char* path = std::getenv("ASSISTANT_DB");
    if (!path) path = SIM_DB_PATH;
    sqlite3_open(path, &db_);
    sqlite3_exec(db_,
                 "PRAGMA journal_mode=WAL;"
                 "PRAGMA synchronous=NORMAL;"
                 "CREATE TABLE IF NOT EXISTS kv ("
                 "  name TEXT PRIMARY KEY, value TEXT NOT NULL);",
                 nullptr, nullptr, nullptr);

    sqlite3_stmt* st = nullptr;
    sqlite3_prepare_v2(db_, "SELECT name, value FROM kv", -1, &st, nullptr);
    while (sqlite3_step(st) == SQLITE_ROW) {
      map_[text(st, 0)] = text(st, 1);
    }
    sqlite3_finalize(st);
    open_ = true;
  }

  void flush() {
    sqlite3_stmt* st = nullptr;
    sqlite3_prepare_v2(db_,
                       "INSERT INTO kv (name, value) VALUES (?, ?) "
                       "ON CONFLICT(name) DO UPDATE SET value = excluded.value",
                       -1, &st, nullptr);
    sqlite3_exec(db_, "BEGIN", nullptr, nullptr, nullptr);
    for (auto& kv : pending_) {
      sqlite3_bind_text(st, 1, kv.first.c_str(), -1, SQLITE_TRANSIENT);
      sqlite3_bind_text(st, 2, kv.second.c_str(), -1, SQLITE_TRANSIENT);
      sqlite3_step(st);
      sqlite3_reset(st);
    }
    sqlite3_exec(db_, "COMMIT", nullptr, nullptr, nullptr);
    sqlite3_finalize(st);
    pending_.clear();
  }

  static std::string text(sqlite3_stmt* st, int col) {
    const unsigned char* t = sqlite3_column_text(st, col);
    return t ? reinterpret_cast<const char*>(t) : "";
  }

  sqlite3* db_ = nullptr;
  std::map<std::string, std::string> map_;
  std::vector<std::pair<std::string, std::string>> pending_;
  bool open_ = false;
  bool readOnly_ = false;
};
