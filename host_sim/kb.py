#!/usr/bin/env python3
"""Knowledge base for the ESP32 English assistant, stored in SQLite.

The database (assistant.db) is the source of truth. The sketch harness
(assistant_sim) reads and writes assistant_store.txt, so:
  kb.py import   pull assistant_store.txt and lessons.txt into the database
  kb.py export   write the database back to assistant_store.txt

Other commands:
  kb.py list                 show every active entry
  kb.py search WORD          find entries whose key or reply contains WORD
  kb.py teach KEY IS REPLY   add or update an entry
  kb.py forget KEY           deactivate an entry
  kb.py stats                count entries
"""
import os
import re
import sqlite3
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DB_PATH = os.path.join(HERE, "assistant.db")
STORE_PATH = os.path.join(HERE, "assistant_store.txt")
LESSONS_PATH = os.path.join(HERE, "lessons.txt")

SCHEMA = """
CREATE TABLE IF NOT EXISTS entries (
    key        TEXT PRIMARY KEY COLLATE NOCASE,
    resp       TEXT NOT NULL,
    count      INTEGER NOT NULL DEFAULT 0,
    active     INTEGER NOT NULL DEFAULT 1,
    updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);
CREATE INDEX IF NOT EXISTS idx_entries_active ON entries(active);
"""


def connect():
    db = sqlite3.connect(DB_PATH)
    db.executescript(SCHEMA)
    return db


def upsert(db, key, resp, count=None):
    key = key.strip().lower()
    db.execute(
        """INSERT INTO entries (key, resp, count, active, updated_at)
           VALUES (?, ?, COALESCE(?, 0), 1, CURRENT_TIMESTAMP)
           ON CONFLICT(key) DO UPDATE SET
               resp = excluded.resp,
               count = COALESCE(?, entries.count),
               active = 1,
               updated_at = CURRENT_TIMESTAMP""",
        (key, resp, count, count),
    )


def read_store():
    """Parse assistant_store.txt (key<TAB>value lines written by the Preferences shim)."""
    if not os.path.exists(STORE_PATH):
        return []
    values = {}
    with open(STORE_PATH, encoding="utf-8") as f:
        for line in f:
            if "\t" in line:
                name, value = line.rstrip("\n").split("\t", 1)
                values[name] = value
    total = int(values.get("count", 0))
    rows = []
    for i in range(total):
        key = values.get(f"k{i}", "")
        if key:  # forgotten slots are saved with an empty key
            rows.append((key, values.get(f"r{i}", ""), int(values.get(f"c{i}", 0))))
    return rows


def read_lessons():
    rows = []
    if not os.path.exists(LESSONS_PATH):
        return rows
    with open(LESSONS_PATH, encoding="utf-8") as f:
        for line in f:
            m = re.match(r"TEACH (.+?) IS (.+)$", line.strip())
            if m:
                rows.append((m.group(1), m.group(2), None))
    return rows


def cmd_import(db):
    store = read_store()
    lessons = read_lessons()
    for key, resp, count in store:
        upsert(db, key, resp, count)
    for key, resp, count in lessons:
        upsert(db, key, resp, count)
    db.commit()
    print(f"Imported {len(store)} from store, {len(lessons)} from lessons.")


def cmd_export(db):
    rows = db.execute(
        "SELECT key, resp, count FROM entries WHERE active = 1 ORDER BY rowid"
    ).fetchall()
    with open(STORE_PATH, "w", encoding="utf-8") as f:
        for i, (key, resp, count) in enumerate(rows):
            f.write(f"c{i}\t{count}\n")
        for i, (key, resp, count) in enumerate(rows):
            f.write(f"k{i}\t{key}\n")
            f.write(f"r{i}\t{resp}\n")
        f.write(f"count\t{len(rows)}\n")
    print(f"Exported {len(rows)} entries to assistant_store.txt")


def cmd_list(db):
    for key, count in db.execute(
        "SELECT key, count FROM entries WHERE active = 1 ORDER BY key"
    ):
        print(f"{key} ({count}x)")


def cmd_search(db, word):
    like = f"%{word.lower()}%"
    for key, resp in db.execute(
        "SELECT key, resp FROM entries WHERE active = 1 AND (key LIKE ? OR resp LIKE ?) ORDER BY key",
        (like, like),
    ):
        print(f"{key}: {resp}")


def cmd_teach(db, text):
    if " IS " not in text:
        sys.exit("Use: kb.py teach KEY IS REPLY")
    key, resp = text.split(" IS ", 1)
    upsert(db, key, resp)
    db.commit()
    print("Stored.")


def cmd_forget(db, key):
    cur = db.execute("UPDATE entries SET active = 0 WHERE key = ?", (key.strip().lower(),))
    db.commit()
    print("Erased." if cur.rowcount else "No such entry.")


def cmd_stats(db):
    total, active = db.execute(
        "SELECT COUNT(*), SUM(active) FROM entries"
    ).fetchone()
    print(f"{active or 0} active entries ({total} rows including forgotten)")


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return
    db = connect()
    cmd, args = argv[1], argv[2:]
    if cmd == "import":
        cmd_import(db)
    elif cmd == "export":
        cmd_export(db)
    elif cmd == "list":
        cmd_list(db)
    elif cmd == "search" and args:
        cmd_search(db, " ".join(args))
    elif cmd == "teach" and args:
        cmd_teach(db, " ".join(args))
    elif cmd == "forget" and args:
        cmd_forget(db, " ".join(args))
    elif cmd == "stats":
        cmd_stats(db)
    else:
        print(__doc__)
    db.close()


if __name__ == "__main__":
    main(sys.argv)
