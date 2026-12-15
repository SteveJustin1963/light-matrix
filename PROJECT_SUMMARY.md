# Project Summary: Tiny AI on Low-End Hardware

This document summarizes everything explored in this session: hardware compute ideas, Z80 limitations, ESP32 software engines, and the final English assistant code.

## 1. The Core Problem

You wanted to build artificial intelligence / language capability on very small, simple hardware (originally a Z80, then an ESP32).

### Hard Limits Discovered
- **Z80**: No hardware multiply, kilobytes of RAM, single-digit MHz clock. Cannot run a real LLM or even a small neural network.
- **LLMs require matmul**: Transformers are stacks of matrix multiplications. There is no statistical shortcut (logs, shifts, lookup tables, or gates) that replaces matmul for general language.
- **Insects vs silicon**: Biological brains are analog, massively parallel, compute-in-memory, and evolved for 500 million years. Silicon gates are digital, serial, and separate memory from compute. Efficiency gaps are architectural, not just gate count.

## 2. Hardware Ideas Explored

### A. Optical Matrix Multiplier
- **Concept**: LEDs → LCD mask → photodiodes. Light intensity = input `x`, LCD transmittance = weight `W`, photodiode sum = output `y = W·x`.
- **Reality**: A standard ST7920 LCD is binary (on/off pixels), not analog. You cannot get continuous weights like `0.7` from one pixel without time-multiplexing or bit planes.
- **Projector + Camera variant**: Scales to thousands of pixels per frame, but still needs a PC/Pi to drive the projector and read the camera. A Z80 cannot handle that I/O.
- **Verdict**: Good science demo, not a practical path to language on a Z80.

### B. Op-Amp Analog Matmul
- **Concept**: Resistor summing amplifier. `Vout = −Σ(Rf/Rj · Vin)`. Ohm's law multiplies; Kirchhoff's current law adds for free.
- **Reality**: Works for one layer. Stacking layers needs many op-amps. Setting weights means trimming resistors or using digital pots.
- **Verdict**: Buildable on a breadboard, fast analog compute, but limited to tiny networks.

### C. Chua Chaos Circuit Reservoir
- **Concept**: A chaotic oscillator (2 capacitors, 1 inductor, nonlinear resistor) acts as a "reservoir tank." Drive it with input, sample its state, train only an output readout layer.
- **Reality**: Great for time-series prediction, waveform classification, keyword spotting. Terrible for language (no discrete tokens, no long-term memory, no grammar).
- **Verdict**: Interesting analog computer, not a language model.

## 3. Software Engines Built

### A. Z80 Keyword Chatbot (ELIZA-style)
- Fixed table of keyword → response pairs in RAM.
- Exact first-word matching.
- Lost on power cycle.
- Fits in under 1 KB.

### B. ESP32 Self-Modifying English Assistant (`esp32_english_assistant.ino`)
- Dynamic table in heap (hundreds of entries).
- Persistent storage in ESP32 flash via `Preferences`.
- Runtime learning: `TEACH key IS response`.
- Context follow-up: `"it"` / `"that"` refers to the last topic.
- Case-insensitive fuzzy matching (keyword containment scoring).
- Template variables: `{topic}`, `{turn}`.
- Commands: `TEACH`, `FORGET`, `LIST`, `HELP`.

### C. Tiny Self-Growing Character LLM (C++)
- Order-4 character-level n-gram model.
- Learns byte transitions from any text fed via `TRAIN`.
- Generates text via weighted sampling.
- Self-growing: its own output feeds back into training.
- Persisted to flash via `SAVE` / `LOAD`.

## 4. Robby the Robot Persona
A variant of the ESP32 assistant was written with a *Forbidden Planet* Robby personality:
- Formal, third-person speech.
- References to Altair IV, Dr. Morbius, the Krell.
- Prime directive flavor text ("I may not injure a human being...").
- 187 languages claim.

## 5. Final Deliverable: English-Only ESP32 Assistant

**File**: `esp32_english_assistant.ino`

This is the clean, production-ready version. It:
- Runs on any ESP32 (Arduino framework).
- Needs no external hardware (Serial only).
- Learns new English replies at runtime.
- Remembers them after reboot.
- Stays within a narrow, explainable rule-based model (no hallucinations, no matrix math).

### Example Session
```
> hello
Hello. How can I help you?
> TEACH bread IS Bread is made from flour, water, yeast, and salt.
Learned.
> bread
Bread is made from flour, water, yeast, and salt.
> it
Regarding bread. Bread is made from flour, water, yeast, and salt.
> FORGET bread
Forgotten.
```

## 6. What Was NOT Built (And Why)
- **Real LLM on Z80/ESP32**: Impossible. Needs megabytes of RAM and hardware multiply.
- **Optical language computer**: No mechanism for discrete tokens, syntax, or large vocabularies.
- **Self-modifying code on Z80**: Technically possible but dangerous and unnecessary; data tables in RAM are safer and sufficient.

## 7. Next Steps (Optional)
- Add a web server (`WiFi.h` + `WebServer.h`) to teach the assistant from a browser.
- Add a small OLED display for standalone operation.
- Add EEPROM wear-leveling if teaching thousands of entries.
- Port the character-level n-gram model to the ESP32 for generative text.

---
*Session date: 2026-12-15*  
*Working directory: /home/sj/light matrix/*
