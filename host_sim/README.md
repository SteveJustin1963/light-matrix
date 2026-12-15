# ESP32 English Assistant: PC harness

Runs `../esp32_english_assistant.ino` on Linux, unchanged, in a terminal.
Learned entries are stored in a SQLite database, `assistant.db`, in this folder.

## Files

| File | Purpose |
|---|---|
| `build.sh` | Builds `assistant_sim` (needs the SQLite runtime library, `libsqlite3.so.0`) |
| `assistant_sim` | The assistant, reading commands from stdin |
| `assistant.db` | The knowledge base (table `kv`, plus the `entries` view) |
| `kb.py` | Manage the knowledge base from the command line |
| `lessons.txt` | English and topic lessons as `TEACH key IS reply` lines |
| `Arduino.h`, `Preferences.h`, `main.cpp` | Shims that let the sketch run on Linux |

## Quick start

```
./build.sh
./assistant_sim                 # type at the > prompt, Ctrl-D quits
```

## Commands (in the assistant)

```
TEACH key IS reply      add or update an entry
FORGET key              delete an entry
LIST                    show all active keys
HELP                    show the command list
anything else           match it against the entries and reply
```

## Managing the database

```
python3 kb.py stats                     counts of active and forgotten entries
python3 kb.py list                      every active entry
python3 kb.py search WORD               entries whose key or reply contains WORD
python3 kb.py teach KEY IS REPLY        add or update an entry
python3 kb.py forget KEY                delete an entry
python3 kb.py import [FILE]             teach every TEACH line in FILE (default lessons.txt)
```

`teach`, `forget` and `import` run through `assistant_sim`, so they follow the same rules as the sketch.

To test on a copy of the database, set `ASSISTANT_DB`:

```
ASSISTANT_DB=/path/to/copy.db ./assistant_sim
```

## How matching works

- An exact match on the whole input wins.
- Otherwise, the entry with the most key words that appear as whole words in the input wins. Common words such as "is", "the" and "what" are ignored.
- An entry that matched at least one word gets a small bonus of one point per 10 uses, so frequently used entries win ties.
- Only entries that share a word with the input are checked, so queries stay fast as the database grows.

## Limits

- No fixed size limit. The database grows as needed.
- Forgotten slots are reused before the table grows.
- Lookups are by whole word, so a reply to "bananas" needs the key "banana" or a key that contains the word "bananas".
- The sketch's own `Preferences` calls map to the `kv` table. The sketch stores each entry as three rows (`k`, `r`, `c` plus an index), which is why `kb.py` shows them through the `entries` view.

## Requirements

- Linux with g++ (C++17) and the SQLite runtime library (`libsqlite3.so.0`). No development headers are needed.
