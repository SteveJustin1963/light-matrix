// Minimal Arduino/ESP32 shim so esp32_english_assistant.ino runs on a PC.
// Serial reads from stdin and writes to stdout.
#pragma once
#include <cctype>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <string>
#include <vector>

class String {
public:
  String() {}
  String(const char* s) : s_(s ? s : "") {}
  String(const std::string& s) : s_(s) {}

  size_t length() const { return s_.size(); }
  const char* c_str() const { return s_.c_str(); }
  bool startsWith(const char* p) const { return s_.rfind(p, 0) == 0; }
  int indexOf(const char* needle) const {
    size_t p = s_.find(needle);
    return p == std::string::npos ? -1 : (int)p;
  }
  String substring(size_t from) const { return String(s_.substr(from)); }
  String substring(size_t from, size_t to) const { return String(s_.substr(from, to - from)); }
  void trim() {
    size_t a = s_.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) { s_.clear(); return; }
    size_t b = s_.find_last_not_of(" \t\r\n");
    s_ = s_.substr(a, b - a + 1);
  }
  bool operator==(const char* o) const { return s_ == o; }
  bool operator==(const String& o) const { return s_ == o.s_; }

private:
  std::string s_;
};

// Serial: one pending line at a time, fed by the host main loop from stdin.
class SerialClass {
public:
  void begin(unsigned long) {}
  bool available() const { return !pending_.empty(); }
  String readStringUntil(char term) {
    size_t p = pending_.find(term);
    std::string out = p == std::string::npos ? pending_ : pending_.substr(0, p);
    pending_.clear();
    return String(out);
  }
  void println(const char* s = "") { std::printf("%s\n", s); }
  void printf(const char* fmt, ...) __attribute__((format(printf, 2, 3)));
  void feed(const std::string& line) { pending_ = line + "\n"; }

private:
  std::string pending_;
};

inline void SerialClass::printf(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  std::vprintf(fmt, ap);
  va_end(ap);
}

extern SerialClass Serial;
void setup();
void loop();
