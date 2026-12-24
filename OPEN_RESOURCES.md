# Open Resources

## Base project

The firmware these modules extend is **TI-84 AI by Ivan Grebe**. It provides the calculator
link handling, camera setup, Wi-Fi configuration page and the original AI request flow. Its
code is not part of this repository.

What I added or changed in my copy of that firmware:

- Multi-photo capture: up to 20 photos sent in one request.
- A switch of the AI backend from OpenAI to DeepSeek, with conversation history kept on the device.
- Calculator text tokens, so math symbols and lowercase letters display correctly.
- Password-protected wireless updates with rollback, and a page that reports whether an update
  really succeeded.
- Optional lecture notes in the prompt.
- A serial test mode, restart diagnostics and a watchdog reboot fix.

Only the modules that are entirely my own files are published here.

## Libraries and tools the full firmware builds on

| Resource | Licence | Used for |
|---|---|---|
| [Arduino core for ESP32](https://github.com/espressif/arduino-esp32) | LGPL-2.1 | Board support, Wi-Fi, update server (ESP-IDF OTA functions) |
| [ArTICL](https://github.com/KermMartian/ArTICL) | BSD-3-Clause | TI link protocol |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) 6 | MIT | JSON |
| [PlatformIO](https://github.com/platformio/platformio-core) | Apache-2.0 | Build and flash |
| [TI-Toolkit token tables](https://github.com/TI-Toolkit/tokens) | No licence file found | Reference for the token numbers in `ti_text.h` |
| [Mermaid](https://github.com/mermaid-js/mermaid) | MIT | Drawing the diagram images in `docs/images` |

These projects keep their own licences. No licence has been chosen for this repository, so
default copyright applies.

## Reading behind the memory plan

Used for the design in the README. None of their code is in this repository.

- [DeepSeek context caching](https://api-docs.deepseek.com/guides/kv_cache): why stable text goes first.
- [Effective context engineering for AI agents](https://www.anthropic.com/engineering/effective-context-engineering-for-ai-agents): summarising and note files.
- [Recursively Summarizing Enables Long-Term Dialogue Memory](https://arxiv.org/abs/2308.15022): rolling summaries.
- [SQLite FTS5](https://sqlite.org/fts5.html) (SQLite is public domain): searching old chats and notes.
