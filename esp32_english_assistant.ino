/*
 * ESP32 English Assistant
 * -----------------------
 * A tiny, self-growing English response engine for the ESP32.
 * 
 * Features:
 *   - Keyword-based responses stored in RAM
 *   - Persistent storage in ESP32 flash (Preferences)
 *   - Runtime learning: TEACH key IS response
 *   - Context follow-up: "it" / "that" refers to last topic
 *   - Case-insensitive fuzzy matching
 *   - English only
 *
 * Commands (Serial Monitor, 115200 baud):
 *   TEACH key IS response   - Add or update a reply
 *   FORGET key              - Delete a reply
 *   LIST                    - Show all known keys
 *   HELP                    - Show command list
 *   anything else           - Try to match and reply
 *
 * Wiring: None required. Uses built-in Serial (USB).
 */

#include <Arduino.h>
#include <Preferences.h>
#include <vector>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <cctype>

#define KEY_LEN 64
#define RESP_LEN 512

struct Entry {
  char key[KEY_LEN];
  char resp[RESP_LEN];
  int count = 0;
  bool active = true;
};

Preferences prefs;
std::vector<Entry> table;
// Key -> slot in table, and slots freed by FORGET, so lookups avoid scanning
std::unordered_map<std::string, size_t> keyIndex;
std::vector<size_t> freeSlots;
// Meaningful key word -> slots whose key contains it, so queries check few entries
std::unordered_map<std::string, std::vector<size_t>> wordIndex;
char contextTopic[128] = "";
int turnCount = 0;

static void toLower(char* s) {
  for (; *s; ++s) *s = (char)tolower((unsigned char)*s);
}

// True if w occurs in s as a whole word (not inside a longer word)
static bool hasWord(const char* s, const char* w) {
  size_t wl = strlen(w);
  for (const char* p = s; (p = strstr(p, w)) != nullptr; ++p) {
    bool startOk = p == s || !isalnum((unsigned char)p[-1]);
    bool endOk = !isalnum((unsigned char)p[wl]);
    if (startOk && endOk) return true;
  }
  return false;
}

static bool isStopword(const char* w) {
  static const char* const stop[] = {
    "a", "an", "the", "is", "are", "was", "of", "to", "in", "on", "at", "and",
    "or", "be", "do", "does", "what", "who", "how", "why", "where", "when",
    "my", "your", "you", "i", "me", "it", "that", "this", "with", "for"};
  for (const char* s : stop) {
    if (strcmp(w, s) == 0) return true;
  }
  return false;
}

// Split s into words made of letters and digits
static void splitWords(const char* s, std::vector<std::string>& out) {
  std::string word;
  for (const char* p = s;; ++p) {
    if (isalnum((unsigned char)*p)) {
      word += *p;
      continue;
    }
    if (!word.empty()) out.push_back(word);
    word.clear();
    if (!*p) break;
  }
}

// Add an entry's meaningful key words to the word index
static void indexKey(size_t idx) {
  std::vector<std::string> words;
  splitWords(table[idx].key, words);
  for (auto& w : words) {
    if (!isStopword(w.c_str())) wordIndex[w].push_back(idx);
  }
}

// Save one entry instead of rewriting the whole table
static void saveEntry(const Entry* e) {
  size_t i = e - table.data();
  prefs.begin("english", false);
  char k[16];
  // Forgotten entries are saved with an empty key so they stay inactive on reload
  sprintf(k, "k%zu", i); prefs.putString(k, e->active ? e->key : "");
  sprintf(k, "r%zu", i); prefs.putString(k, e->resp);
  sprintf(k, "c%zu", i); prefs.putUInt(k, e->count);
  prefs.putUInt("count", table.size());
  prefs.end();
}

static void loadTable() {
  prefs.begin("english", true);
  unsigned n = prefs.getUInt("count", 0);
  table.clear();
  keyIndex.clear();
  freeSlots.clear();
  wordIndex.clear();
  for (unsigned i = 0; i < n; ++i) {
    Entry e = Entry();
    char k[16];
    sprintf(k, "k%u", i);
    strncpy(e.key, prefs.getString(k, "").c_str(), KEY_LEN - 1);
    sprintf(k, "r%u", i);
    strncpy(e.resp, prefs.getString(k, "").c_str(), RESP_LEN - 1);
    sprintf(k, "c%u", i);
    e.count = prefs.getUInt(k, 0);
    e.active = strlen(e.key) > 0;
    table.push_back(e);
    if (e.active) {
      keyIndex[e.key] = table.size() - 1;
      indexKey(table.size() - 1);
    } else {
      freeSlots.push_back(table.size() - 1);
    }
  }
  prefs.end();
}

static Entry* findEntry(const char* key) {
  char k[KEY_LEN];
  strncpy(k, key, KEY_LEN - 1);
  k[KEY_LEN - 1] = 0;
  toLower(k);
  auto it = keyIndex.find(k);
  return it == keyIndex.end() ? nullptr : &table[it->second];
}

static void teach(const char* key, const char* resp) {
  char k[KEY_LEN];
  strncpy(k, key, KEY_LEN - 1);
  k[KEY_LEN - 1] = 0;
  toLower(k);

  Entry* e = findEntry(k);
  if (e) {
    strncpy(e->resp, resp, RESP_LEN - 1);
    e->count++;
  } else {
    // Reuse a forgotten slot before growing the table
    Entry* slot;
    if (!freeSlots.empty()) {
      slot = &table[freeSlots.back()];
      freeSlots.pop_back();
    } else {
      table.emplace_back();
      slot = &table.back();
    }
    *slot = Entry();
    strncpy(slot->key, k, KEY_LEN - 1);
    strncpy(slot->resp, resp, RESP_LEN - 1);
    slot->count = 1;
    keyIndex[std::string(slot->key)] = slot - table.data();
    indexKey(slot - table.data());
  }
  saveEntry(findEntry(k));
}

static void forget(const char* key) {
  char k[KEY_LEN];
  strncpy(k, key, KEY_LEN - 1);
  toLower(k);
  Entry* e = findEntry(k);
  if (e) {
    e->active = false;
    keyIndex.erase(std::string(e->key));
    freeSlots.push_back(e - table.data());
    saveEntry(e);
  }
}

static std::string respond(const char* input) {
  char in[512];
  strncpy(in, input, 511);
  in[511] = 0;
  toLower(in);
  size_t len = strlen(in);  // drop trailing punctuation, e.g. "how are you?"
  while (len > 0 && !isalnum((unsigned char)in[len - 1])) in[--len] = 0;
  turnCount++;

  // Context follow-up: "it" / "that" refers to last topic
  if (strcmp(in, "it") == 0 || strcmp(in, "that") == 0) {
    if (strlen(contextTopic) > 0) {
      std::string r = "Regarding ";
      r += contextTopic;
      r += ". ";
      Entry* e = findEntry(contextTopic);
      if (e) {
        r += e->resp;
        e->count++;
        saveEntry(e);
        return r;
      }
      return r + "No further data.";
    }
    return "Reference unknown. State the subject.";
  }

  // Candidates: an exact key match, plus entries sharing a word with the input
  std::vector<size_t> cand;
  auto exact = keyIndex.find(in);
  if (exact != keyIndex.end()) cand.push_back(exact->second);
  std::vector<std::string> inWords;
  splitWords(in, inWords);
  for (auto& w : inWords) {
    if (isStopword(w.c_str())) continue;
    auto hit = wordIndex.find(w);
    if (hit != wordIndex.end()) cand.insert(cand.end(), hit->second.begin(), hit->second.end());
  }
  std::sort(cand.begin(), cand.end());
  cand.erase(std::unique(cand.begin(), cand.end()), cand.end());

  // Score candidates: exact key match wins, then whole-word keyword matches
  int bestScore = 0;
  Entry* best = nullptr;
  for (size_t idx : cand) {
    Entry& e = table[idx];
    if (!e.active) continue;
    int score = strcmp(in, e.key) == 0 ? 100 : 0;
    std::vector<std::string> keyWords;
    splitWords(e.key, keyWords);
    for (auto& w : keyWords) {
      if (!isStopword(w.c_str()) && hasWord(in, w.c_str())) score++;
    }
    if (score > 0) score += e.count / 10;
    if (score > bestScore) {
      bestScore = score;
      best = &e;
    }
  }

  if (best && bestScore > 0) {
    strncpy(contextTopic, best->key, 127);
    best->count++;
    saveEntry(best);
    std::string r = best->resp;
    size_t pos;
    while ((pos = r.find("{topic}")) != std::string::npos)
      r.replace(pos, 7, best->key);
    while ((pos = r.find("{turn}")) != std::string::npos)
      r.replace(pos, 6, std::to_string(turnCount));
    return r;
  }

  return "Unable to compute reply. Instruction required: TEACH keyword IS response";
}

void setup() {
  Serial.begin(115200);
  loadTable();

  // Seed with basic English only
  if (table.size() == 0) {
    teach("hello", "Greetings. This unit is ready to assist.");
    teach("who are you", "I am Robby. I am a small English assistant running on an ESP32.");
    teach("help", "Commands: TEACH key IS response | FORGET key | LIST | HELP");
    teach("status", "All systems operational.");
  }

  Serial.println("Robby online. Awaiting input.");
}

void loop() {
  if (!Serial.available()) return;

  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;

  if (line.startsWith("TEACH ")) {
    int isPos = line.indexOf(" IS ");
    if (isPos > 0) {
      String key = line.substring(6, isPos);
      String resp = line.substring(isPos + 4);
      teach(key.c_str(), resp.c_str());
      Serial.println("Instruction stored.");
    } else {
      Serial.println("Syntax error. Use: TEACH key IS response");
    }
  }
  else if (line.startsWith("FORGET ")) {
    String key = line.substring(7);
    forget(key.c_str());
    Serial.println("Instruction erased.");
  }
  else if (line == "LIST") {
    for (auto& e : table) {
      if (e.active) Serial.printf("%s (%dx)\n", e.key, e.count);
    }
  }
  else if (line == "HELP") {
    Serial.println("TEACH key IS response  - add or update a reply");
    Serial.println("FORGET key               - delete a reply");
    Serial.println("LIST                     - show all known keys");
    Serial.println("HELP                     - show this");
  }
  else {
    Serial.println(respond(line.c_str()).c_str());
  }
}
