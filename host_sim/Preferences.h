// Preferences shim: a key/value store kept in a plain text file next to this
// folder, so learned entries survive restarts like flash does on the ESP32.
//
// The file is an append-only journal (key<TAB>value per line). Only values that
// actually changed are appended, and the journal is rewritten when it grows
// much larger than the live data, so a save costs about the size of the change.
#pragma once
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include "Arduino.h"

#ifndef SIM_STORE_PATH
#define SIM_STORE_PATH "assistant_store.txt"
#endif

class Preferences {
public:
  bool begin(const char*, bool readOnly = false) {
    readOnly_ = readOnly;
    if (!loaded_) {
      load();
      loaded_ = true;
    }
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
    pending_.push_back(std::string(k) + "\t" + v + "\n");
  }

  void load() {
    map_.clear();
    std::ifstream in(SIM_STORE_PATH);
    std::string line;
    lines_ = 0;
    while (std::getline(in, line)) {
      ++lines_;
      size_t tab = line.find('\t');
      if (tab != std::string::npos) map_[line.substr(0, tab)] = line.substr(tab + 1);
    }
  }

  void flush() {
    if (lines_ + pending_.size() > 4 * map_.size() + 1000) {
      // Journal has grown too large: rewrite it from the live data
      std::ofstream out(SIM_STORE_PATH, std::ios::trunc);
      for (auto& kv : map_) out << kv.first << '\t' << kv.second << '\n';
      lines_ = map_.size();
    } else {
      std::ofstream out(SIM_STORE_PATH, std::ios::app);
      for (auto& line : pending_) out << line;
      lines_ += pending_.size();
    }
    pending_.clear();
  }

  std::map<std::string, std::string> map_;
  std::vector<std::string> pending_;
  size_t lines_ = 0;
  bool loaded_ = false;
  bool readOnly_ = false;
};
