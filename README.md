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

<p align="center"><img src="docs/images/mind-map.png" alt="Mind map: what is built today and what is planned for the server" width="860"></p>

<p align="center">Solid boxes are built. Dashed boxes are planned.</p>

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

### Did it actually work?

The stock upload form answers "Update Success" as soon as the file has arrived. That does not
tell you whether the new firmware starts, or stays. `src/update_page.h` replaces the form with
a page (Chinese and English) that shows each step and turns green only when the board has come
back with the new version on the other partition and the trial has passed. If something goes
wrong, a red screen says what happened and what to do.

It checks the file before sending it, so picking `bootloader.bin` by mistake is stopped. The
upload itself is still the stock `HTTPUpdateServer`, and its plain form stays at
`/update-basic` in case the page misbehaves.

**Try it without a board** (only needs Python 3):

```bash
python3 tests/mock_board.py
```

Then open `http://127.0.0.1:8181/`, pick a firmware file (download `/sample.bin` from the same
address), and switch outcomes with `/mock?scenario=rollback_boot` and the other names listed
when the script starts.

So far the page has been tested only against this mock board, **not on real hardware**.

<details>
<summary>What your firmware has to provide</summary>

The page is only the front end. The board serves it and answers two JSON requests:

```cpp
// A marker the page searches for inside firmware.bin to read its version.
static const char kBuildStamp[] = "TI84FW-BUILD[" __DATE__ " " __TIME__ "]";

// Register this before updateServer.setup(): the first handler wins for GET /update.
server.on("/update", HTTP_GET, []() {
    if (!server.authenticate(OTA_USER, OTA_PASS)) {
        return server.requestAuthentication(BASIC_AUTH, nullptr,
                                            FPSTR(UpdatePage::LOGIN_FAILED_HTML));
    }
    server.send_P(200, "text/html", UpdatePage::HTML);
});
// Lets the page test the login before it sends the whole file.
server.on("/update/check", HTTP_GET, []() {
    if (!server.authenticate(OTA_USER, OTA_PASS)) return server.requestAuthentication();
    sendStatus();
});
server.on("/status", HTTP_GET, []() { sendStatus(); });
updateServer.setup(&server, "/update", OTA_USER, OTA_PASS);
basicUpdateServer.setup(&server, "/update-basic", OTA_USER, OTA_PASS);
```

`sendStatus()` is yours to write. It returns:

| Field | Meaning |
|---|---|
| `build` | The date and time inside `kBuildStamp` |
| `partition` | Label of the running partition |
| `boot_id` | Random number, new after every restart |
| `uptime_ms` | `millis()` |
| `trial` | `Rollback::isOnTrial()` |
| `confirm_ms` | `Rollback::kConfirmAfterMs` |
| `rolled_back` | An earlier update was rolled back |
| `auto_connect` | The hotspot comes back by itself after a restart |
| `max_size` | Size of the partition the update goes into |

</details>

## Files

| File | What it does |
|---|---|
| `src/photo_batch.h` | Bounded list of JPEG photos |
| `src/batch_body.h` | Streams the request body with embedded base64 |
| `src/ti_text.h` | Text to calculator tokens, plus line wrapping |
| `src/rollback.h` | Confirms new firmware or lets the bootloader revert |
| `src/update_page.h` | Wireless update page that reports real success or failure |
| `tools/build_notes.py` | Turns your notes into a header file |
| `include/ota_secret.example.h` | Template for passwords; the real file is ignored by git |
| `tests/host/` | Tests that run on a normal computer |
| `tests/mock_board.py` | A pretend board for trying the update page |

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
memory. The next idea is to put a server of my own in the middle: the board sends the message to
the server, and the server does the AI part.

<p align="center"><img src="docs/images/server-plan.png" alt="Planned design: calculator, board, server, model, chat log, memory file and notes" width="820"></p>

### How it will remember

| Layer | What it is | Why |
|---|---|---|
| Full chat log | Every message, kept in a small SQLite database | Nothing is lost, and everything else can be rebuilt from it |
| `memory.md` | A short summary you can read and edit: about you, the topic and its notation, what was decided, open questions | Carries the long story in little space |
| Recent turns | The latest messages, word for word | Details stay exact |

When a question points back to something old, the server searches the log (SQLite full-text
search) and adds only the matching parts.

<p align="center"><img src="docs/images/memory-flow.png" alt="How one question is answered and when the memory file is updated" width="460"></p>

- **Start simple.** The model accepts very long input and repeated text is cheap, so the first
  version just sends the whole history.
- **Summarise only when it gets long.** A first guess is around 30,000 tokens, keeping the last
  10 turns. To be tuned by measuring.
- **Summarise after the answer is sent**, so nobody waits for it.
- **Watch for drift.** A summary of a summary slowly loses details, so `memory.md` gets rebuilt
  from the full log now and then.
- **Stable parts go first.** DeepSeek automatically caches a request's repeated beginning.
- **Photos** stay out of the history; the answer text is what gets remembered.

### Your own knowledge

Add material about a topic on a web page before chatting. Short notes go to the model in full.
Long ones are searched, and only the parts that match your question are sent. That can make
answers more precise, but the model can still be wrong, so check what matters.

Nice side effects: the API key no longer lives on the board, and changing the model, the prompt
or the notes needs no new firmware.

### Steps

- [ ] A server that relays one question and returns the answer
- [ ] A login token for each board, over HTTPS
- [ ] Chat log with a delete button
- [ ] `memory.md` and summarising
- [ ] A web page to add notes, and search over them

## Credits and open resources

See [OPEN_RESOURCES.md](OPEN_RESOURCES.md).

## Just an experiment

Tinker with it, learn from it, break it. Keep it away from exams and any graded work where
outside help isn't allowed.

## Author

**Kimi Hu** · [@KIMI-EHU25](https://github.com/KIMI-EHU25)
