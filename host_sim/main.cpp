// Host terminal runner for esp32_english_assistant.ino.
// Build with host_sim/build.sh, then type at the prompt as you would in the
// ESP32 Serial Monitor (115200 baud). Ctrl-D or EOF quits.
#include <iostream>
#include <unistd.h>
#include "Arduino.h"
#include "../esp32_english_assistant.ino"

SerialClass Serial;

int main() {
  bool interactive = isatty(0);
  Serial.begin(115200);
  setup();

  std::string line;
  while (true) {
    if (interactive) std::printf("> ");
    std::fflush(stdout);
    if (!std::getline(std::cin, line)) break;
    Serial.feed(line);
    loop();
    std::fflush(stdout);
  }
  if (interactive) std::printf("\n");
  return 0;
}
