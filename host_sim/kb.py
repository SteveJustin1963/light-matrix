#!/usr/bin/env python3
"""Knowledge base for the ESP32 English assistant, stored in SQLite.

assistant.db is the only store. The simulator (assistant_sim) reads and writes
its kv table. The entries view shows the same data as one row per entry.

  kb.py migrate            one-time: copy assistant_store.txt into assistant.db
  kb.py import [FILE]      teach every TEACH line in FILE (default lessons.txt)
  kb.py teach KEY IS REPLY add or update an entry
  kb.py forget KEY         delete an entry
  kb.py list               show every active entry
  kb.py search WORD        find entries whose key or reply contains WORD
  kb.py stats              count active and forgotten entries

teach, forget and import run through assistant_sim, so they follow the same
rules as the sketch. Build it first with build.sh.
"""
import os
import sqlite3
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DB_PATH = os.environ.get("ASSISTANT_DB", os.path.join(HERE, "assistant.db"))
STORE_PATH = os.path.join(HERE, "assistant_store.txt")  # old journal, used by migrate only
LESSONS_PATH = os.path.join(HERE, "lessons.txt")
SIM_PATH = os.path.join(HERE, "assistant_sim")

KV_SQL = """
CREATE TABLE IF NOT EXISTS kv (
    name  TEXT PRIMARY KEY,
    value TEXT NOT NULL
);
"""

VIEW_SQL = """
DROP VIEW IF EXISTS entries;
CREATE VIEW entries AS
SELECT CAST(substr(k.name, 2) AS INTEGER) AS slot,
       k.value                            AS key,
       r.value                            AS resp,
       CAST(COALESCE(c.value, 0) AS INTEGER) AS count
FROM kv k
JOIN kv r ON r.name = 'r' || substr(k.name, 2)
LEFT JOIN kv c ON c.name = 'c' || substr(k.name, 2)
WHERE k.name GLOB 'k[0-9]*' AND k.value <> '';
"""


def connect():
    db = sqlite3.connect(DB_PATH)
    db.executescript(KV_SQL)
    # An old-format entries table has to be migrated before the view can exist
    kind = db.execute("SELECT type FROM sqlite_master WHERE name = 'entries'").fetchone()
    if kind is None or kind[0] == "view":
        db.executescript(VIEW_SQL)
    return db


def read_journal(path):
    """Parse key<TAB>value lines; the last value for each name wins."""
    values = {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            if "\t" in line:
                name, value = line.rstrip("\n").split("\t", 1)
                values[name] = value
    return values


def cmd_migrate(db):
    if not os.path.exists(STORE_PATH):
        sys.exit("assistant_store.txt not found; nothing to migrate.")
    values = read_journal(STORE_PATH)
    with db:
        db.execute("DELETE FROM kv")
        db.executemany("INSERT INTO kv (name, value) VALUES (?, ?)", values.items())
    db.executescript("DROP TABLE IF EXISTS entries;" + VIEW_SQL)
    active = db.execute("SELECT COUNT(*) FROM entries").fetchone()[0]
    print(f"Migrated {len(values)} values; {active} active entries.")
    print("Remove assistant_store.txt once you have checked the result.")


def run_sim(lines):
    """Feed lines to the simulator, which writes to assistant.db."""
    if not os.path.exists(SIM_PATH):
        sys.exit("assistant_sim not built. Run build.sh first.")
    text = "\n".join(lines) + "\n"
    result = subprocess.run(
        [SIM_PATH], input=text, capture_output=True, text=True, cwd=HERE
    )
    return result.stdout


def cmd_import(path):
    with open(path, encoding="utf-8") as f:
        lines = [line.strip() for line in f if line.startswith("TEACH ")]
    run_sim(lines)
    print(f"Taught {len(lines)} lines from {os.path.basename(path)}.")


def cmd_teach(text):
    if " IS " not in text:
        sys.exit("Use: kb.py teach KEY IS REPLY")
    run_sim([f"TEACH {text}"])
    print("Stored.")


def cmd_forget(key):
    run_sim([f"FORGET {key}"])
    print("Erased.")


def cmd_list(db):
    for key, count in db.execute(
        "SELECT key, count FROM entries ORDER BY key"
    ):
        print(f"{key} ({count}x)")


def cmd_search(db, word):
    like = f"%{word.lower()}%"
    for key, resp in db.execute(
        "SELECT key, resp FROM entries WHERE key LIKE ? OR resp LIKE ? ORDER BY key",
        (like, like),
    ):
        print(f"{key}: {resp}")


def cmd_stats(db):
    active = db.execute("SELECT COUNT(*) FROM entries").fetchone()[0]
    slots = db.execute(
        "SELECT COUNT(*) FROM kv WHERE name GLOB 'k[0-9]*'"
    ).fetchone()[0]
    print(f"{active} active entries ({slots - active} forgotten slots)")


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return
    cmd, args = argv[1], argv[2:]
    if cmd == "teach" and args:
        cmd_teach(" ".join(args))
        return
    if cmd == "forget" and args:
        cmd_forget(" ".join(args))
        return
    if cmd == "import":
        cmd_import(args[0] if args else LESSONS_PATH)
        return
    db = connect()
    if cmd == "migrate":
        cmd_migrate(db)
    elif cmd == "list":
        cmd_list(db)
    elif cmd == "search" and args:
        cmd_search(db, " ".join(args))
    elif cmd == "stats":
        cmd_stats(db)
    else:
        print(__doc__)
    db.close()


if __name__ == "__main__":
    main(sys.argv)
