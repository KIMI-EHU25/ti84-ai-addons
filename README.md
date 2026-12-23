# TI-84 AI Add-ons

![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![ESP32-S3](https://img.shields.io/badge/ESP32--S3-XIAO%20Sense-E7352C?logo=espressif&logoColor=white)
![TI-84 Plus](https://img.shields.io/badge/TI--84-Plus-333333)

> A graphing calculator has a 16-character-wide screen, a slow link port and no idea what a
> photo is. These modules help a small ESP32 board inside it handle **many photos**, **real
> math symbols** and **safe wireless updates**.

This repository holds **only the modules I wrote**. They extend TI-84 AI firmware by
**Ivan Grebe**, which is not included here, so this repository does not build a complete
firmware image on its own. The host tests run as they are.

## Mind map

```mermaid
mindmap
  root((TI-84 AI<br/>Add-ons))
    Photos
      Up to 20 per request
      Kept in PSRAM
      Streamed base64
    Screen text
      Calculator tokens
      Greek and math symbols
      16 column wrapping
    Updates
      Over the air
      Trial period
      Automatic rollback
    Notes
      Text files in
      C header out
      Size limits
    Tests
      Run on a computer
      No board needed
```

## The big picture

```mermaid
flowchart LR
    CALC["TI-84 Plus"] <-->|"link port"| ESP["ESP32-S3 board<br/>and camera"]
    ESP <-->|"Wi-Fi, HTTPS"| API["Language model API"]
    PC["Computer"] -->|"firmware.bin over Wi-Fi"| ESP
    NOTES["notes/*.txt, *.md"] -->|"build_notes.py"| ESP
```

## Many photos, one request

Twenty JPEGs turned into one JSON string would not fit comfortably in memory. So the body is
never built. It is produced piece by piece while it uploads.

```mermaid
flowchart TD
    A["Camera frame"] --> B{"Room in PSRAM,<br/>with 1 MB to spare?"}
    B -- no --> C["Report the failure,<br/>keep earlier photos"]
    B -- yes --> D["PhotoBatch keeps<br/>a copy of the JPEG"]
    D --> E["BatchBody computes<br/>the exact body size"]
    E --> F["read(): JSON head"]
    F --> G["for each photo: prefix,<br/>base64 on the fly, suffix"]
    G --> H["JSON tail"]
```

```mermaid
sequenceDiagram
    autonumber
    participant U as HTTP upload
    participant B as BatchBody
    participant P as PhotoBatch
    U->>B: totalSize()
    B->>P: size of each photo
    loop until read() returns 0
        U->>B: read(buffer, max)
        B->>P: data(i)
        B-->>U: next bytes
    end
    Note over U,B: a retry calls rewind() and reads again
```

## Real math on a 16-column screen

The calculator draws its own symbols when it receives its own **tokens**, not ASCII.

```mermaid
flowchart LR
    T["Answer text<br/>ASCII or UTF-8"] --> K["tiTokenize"]
    K --> S["sqrt, pi, Greek letters,<br/>inequalities, squares"]
    K --> L["upper and lower case<br/>letters"]
    S --> W["tiWrap"]
    L --> W
    W --> R["Lines of exactly 16 tokens,<br/>at most 16 columns"]
```

One token is not always one column (`sqrt(` is one token but two columns), so wrapping counts
both.

## Updates that can undo themselves

Once the board is inside the case, its USB port is out of reach. A bad wireless update must
not be permanent.

```mermaid
stateDiagram-v2
    [*] --> OnTrial: new firmware boots
    OnTrial --> Confirmed: 30 s running and reachable
    OnTrial --> Previous: restart before confirming
    Confirmed --> [*]
    Previous --> [*]: old firmware is back
```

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

## Credits and open resources

See [OPEN_RESOURCES.md](OPEN_RESOURCES.md).

## Use it responsibly

This is a hardware and embedded-programming project. Do not use a modified calculator in an
exam or any graded work where outside help is not allowed.

## Author

**Kimi Hu** · [@KIMI-EHU25](https://github.com/KIMI-EHU25)
