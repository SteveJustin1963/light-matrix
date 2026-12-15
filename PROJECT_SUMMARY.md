# Project Summary: Tiny AI on Low-End Hardware

This document summarizes the project: the hardware ideas explored, the software
engines built, the English assistant in its current form, and how to run it on a
Linux PC.

## 1. The Core Problem

The goal was artificial intelligence or language capability on very small, simple
hardware (originally a Z80, then an ESP32).

### Hard Limits Discovered
- **Z80**: No hardware multiply, kilobytes of RAM, single-digit MHz clock. Cannot run a real LLM or even a small neural network.
- **LLMs require matmul**: Transformers are stacks of matrix multiplications. No statistical shortcut (logs, shifts, lookup tables, or gates) replaces matmul for general language.
- **Insects vs silicon**: Biological brains are analog, massively parallel, compute-in-memory. Silicon gates are digital, serial, and separate memory from compute. The efficiency gap is architectural, not just gate count.

## 2. Hardware Ideas Explored

### A. Optical Matrix Multiplier
- **Concept**: LEDs → LCD mask → photodiodes. Light intensity = input `x`, LCD transmittance = weight `W`, photodiode sum = output `y = W·x`.
- **Reality**: A standard ST7920 LCD is binary (on/off pixels), so continuous weights need time-multiplexing or bit planes.
- **Projector + Camera variant**: Scales to thousands of pixels per frame, but needs a PC or Pi to drive it. A Z80 cannot handle that I/O.
- **Verdict**: Good science demo, not a practical path to language on a Z80.

### B. Op-Amp Analog Matmul
- **Concept**: Resistor summing amplifier. `Vout = −Σ(Rf/Rj · Vin)`. Ohm's law multiplies; Kirchhoff's current law adds.
- **Reality**: Works for one layer. Stacking layers needs many op-amps, and setting weights means trimming resistors or using digital pots.
- **Verdict**: Buildable on a breadboard, fast analog compute, limited to tiny networks.

### C. Chua Chaos Circuit Reservoir
- **Concept**: A chaotic oscillator acts as a "reservoir tank." Drive it with input, sample its state, train only an output readout layer.
- **Reality**: Good for time-series prediction, waveform classification, keyword spotting. Poor for language (no discrete tokens, no long-term memory, no grammar).
- **Verdict**: Interesting analog computer, not a language model.

## 3. Software Engines Built

### A. Z80 Keyword Chatbot (ELIZA-style)
- Fixed table of keyword → response pairs in RAM.
- Exact first-word matching. Lost on power cycle. Fits in under 1 KB.

### B. ESP32 English Assistant (`esp32_english_assistant.ino`)
- Keyword-based replies with whole-word matching. Common words are ignored, and an exact key match wins.
- Runtime learning with `TEACH key IS response`, `FORGET key`, `LIST`, `HELP`.
- Context follow-up: `"it"` / `"that"` refers to the last topic.
- Template variables in replies: `{topic}`, `{turn}`.
- Storage is keyed (`k`, `r`, `c` per slot) and saves only the entry that changed.
- Forgotten slots are reused, and a word index keeps queries fast as the table grows.
- Replies use a short, robotic "Robby" voice.
- Written for the Arduino framework with `Preferences` as its store. The PC harness below is what has been run and tested.

### C. Tiny Self-Growing Character LLM (C++)
- Order-4 character-level n-gram model. Learns byte transitions from text fed via `TRAIN`.
- Generates text by weighted sampling. Persisted via `SAVE` / `LOAD`.
- Earlier prototype; not part of the current deliverable.

## 4. Current Deliverable

### The English assistant on a Linux PC (`host_sim/`)

The target machine is a Linux PC, so the sketch runs there unchanged, through two shims:

- `Arduino.h`: the Arduino `String`, `Serial` (stdin/stdout) and `printf` the sketch uses.
- `Preferences.h`: the sketch's `Preferences` calls, stored in SQLite (`assistant.db`, table `kv`).

Other files:
- `build.sh`: builds `assistant_sim` with g++ and the SQLite runtime library.
- `kb.py`: manages the knowledge base (`stats`, `list`, `search`, `teach`, `forget`, `import`, `migrate`).
- `lessons.txt`: English basics, numbers, colours, days, weather, food, animals, family, body, places, science, electronics, geography, history and grammar, as `TEACH` lines.
- `README.md`: usage, commands, matching rules and limits.

### Status
- The knowledge base holds 1,128 active entries: the four built-in replies, the 129 lessons, and 995 filler entries (`topic1` to `topic995`) that were added for a capacity test. The filler entries can be removed with `kb.py forget`.
- Tested: teach, query, forget and restart; slot reuse; the `kb.py` commands; the cross-check against the old text store (1,128 entries, matching).
- Speed: teaching 20,000 entries takes about 1.7 s. 100 queries against 20,000 entries take about 0.26 s.
- Not done: the sketch has not been built for an actual ESP32 board. The in-RAM table and key index would need a flash file system and more memory there, but the target is now the PC.

### Example Session
```
> hello
Greetings. This unit is ready to assist.
> TEACH bread IS Bread is made from flour, water, yeast, and salt.
Instruction stored.
> bread
Bread is made from flour, water, yeast, and salt.
> it
Regarding bread. Bread is made from flour, water, yeast, and salt.
> FORGET bread
Instruction erased.
> bread
Unable to compute reply. Instruction required: TEACH keyword IS response
```

## 5. Limits
- **Real LLM on Z80/ESP32**: Not possible. It needs megabytes of RAM and hardware multiply.
- **Optical language computer**: No mechanism for discrete tokens, syntax, or large vocabularies.
- **Keyword matching**: replies depend on matching words, so an off-topic question can get a loosely related answer. Syntax and meaning are not modelled.

## 6. Next Steps (Optional)
- Add a web interface on the PC that calls the same engine.
- Add a sentence-level matcher (for example, scoring phrases rather than single words).
- Port the character-level n-gram model to the PC for generative text.

---
*Session date: 2026-12-15*
*Working directory: /home/sj/light matrix/*
