# TI-84 AI Add-ons

![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![ESP32-S3](https://img.shields.io/badge/ESP32--S3-XIAO%20Sense-E7352C?logo=espressif&logoColor=white)
![TI-84 Plus](https://img.shields.io/badge/TI--84-Plus-333333)

> What happens if you give an old graphing calculator a camera, Wi-Fi and a tiny second brain?
> I wanted to find out.

**This is a side experiment, built for fun and for learning.** IT IS NOT AN EXAM TOOL, and
please DON'T use it as one. It is a beta, so expect rough edges.

The fun part was the squeeze: a 16-character screen, a slow link port and very little memory.
This repository holds **only the modules I wrote** for it. They extend TI-84 AI firmware by
**Ivan Grebe**, which is not included here, so you can't flash a complete calculator from this
repository. The tests run on your computer, no board needed.

## Mind map

<p align="center"><img src="docs/images/mind-map.png" alt="Mind map of the add-ons: photos, screen text, updates, notes and tests" width="760"></p>

## The big picture

<p align="center"><img src="docs/images/big-picture.png" alt="Calculator, ESP32-S3 board, computer and model API" width="820"></p>

## Many photos, one request

Twenty JPEGs turned into one JSON string would not fit comfortably in memory. So the body is
never built. It is produced piece by piece while it uploads.

<p align="center"><img src="docs/images/photo-memory.png" alt="How a photo is stored and streamed" width="420"></p>

<p align="center"><img src="docs/images/photo-upload.png" alt="Sequence of a streamed upload" width="620"></p>

## Real math on a 16-column screen

The calculator draws its own symbols when it receives its own **tokens**, not ASCII.

<p align="center"><img src="docs/images/screen-text.png" alt="Text to calculator tokens" width="860"></p>

One token is not always one column (`sqrt(` is one token but two columns), so wrapping counts
both.

## Updates that can undo themselves

Once the board is inside the case, its USB port is out of reach. A bad wireless update must
not be permanent.

<p align="center"><img src="docs/images/rollback.png" alt="Firmware trial and rollback" width="440"></p>

"Reachable" means the update page can be opened or the calculator has connected.

## Files

| File | What it does |
|---|---|
| `src/photo_batch.h` | Bounded list of JPEG photos |
| `src/batch_body.h` | Streams the request body with embedded base64 |
| `src/ti_text.h` | Text to calculator tokens, plus line wrapping |
| `src/rollback.h` | Confirms new firmware or lets the bootloader revert |
| `tools/build_notes.py` | Turns your notes into a header file |
| `include/ota_secret.example.h` | Template for passwords; the real file is ignored by git |
| `tests/host/` | Tests that run on a normal computer |

## Run the tests

Needs a C++17 compiler.

```bash
git clone https://github.com/KIMI-EHU25/ti84-ai-addons.git
```

```bash
cd ti84-ai-addons && bash tests/host/run.sh
```

## What's next

*A plan, not built yet.*

Today the board talks to the model API by itself and keeps the chat history in its own small
memory. The next idea is to put a server of my own in the middle: the board connects to the
network and sends the message to the server, and the server does the AI part.

<p align="center"><img src="docs/images/server-plan.png" alt="Planned design: calculator, board, server, model, chat history and notes library" width="820"></p>

**1. The server remembers, not the board.** The board can't hold a long conversation. The server
stores it and sends the model the recent messages plus a short summary of older ones.

**2. Load your own knowledge first.** Before chatting, you add material about a topic. The server
picks the parts that match your question and gives them to the model as context, so answers can
be more precise and closer to your field. The model can still be wrong, so check what matters.

Nice side effects: the API key no longer lives on the board, and changing the model, the prompt
or the notes needs no new firmware.

Steps, one at a time:

- [ ] A server that relays one question and returns the answer
- [ ] A login token for each board, over HTTPS
- [ ] Chat history on the server, with a delete button
- [ ] A web page to add notes, and search over them

## Credits and open resources

See [OPEN_RESOURCES.md](OPEN_RESOURCES.md).

## Just an experiment

Tinker with it, learn from it, break it. Keep it away from exams and any graded work where
outside help isn't allowed.

## Author

**Kimi Hu** · [@KIMI-EHU25](https://github.com/KIMI-EHU25)
