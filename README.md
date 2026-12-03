# Pala Note 2.0 — source package RC43

## English: build and upload

Install VS Code with PlatformIO IDE. Open this entire folder. The supported target
is the Waveshare ESP32-S3-ePaper-1.54 **8 MB flash / 8 MB OPI PSRAM** board.
Dependencies are downloaded on the first build. Select environment `pala_note_2`.

From a terminal in this folder, if PlatformIO is on your PATH:

```sh
pio run -e pala_note_2
pio run -e pala_note_2 -t upload
pio device monitor -b 115200
```

Close the monitor and browser serial connections before uploading. A charge-only
USB cable will not work. Follow the board's download-mode instructions if needed.
No Arduino IDE configuration is provided or tested; use PlatformIO for this package.

## Controls and setup

- Hold top/REC to record; release to save. Start speaking when recording is shown.
- During recording, bottom/PWR adds a Moment marker.
- Hold bottom/PWR to ask a question; release to process and speak the answer.
- Double-click top for daily briefing; bottom for weekly briefing.
- Short-click top for tasks; bottom for appointments.
- Hold both buttons for three seconds to enter/leave the local webviewer.
- In the webviewer mode, individual buttons adjust volume.
- Wake from deep sleep using bottom/PWR.

Save Wi-Fi networks and your own OpenAI API key through the webviewer. OpenAI usage
requires a separately configured API account and may incur charges. This package
contains no personal Wi-Fi credentials or API key. Keep `secrets.h` defaults empty.
The viewer is intended for trusted private networks; do not expose it to the internet.

## Source map / where to edit

| File or directory | Purpose |
|---|---|
| `platformio.ini` | Board, dependency versions, build flags and version |
| `pala_note/pala_note.ino` | Main state machine, buttons and background processing |
| `pala_note/config.h` | Pins, timing and limits; keep version aligned with platformio.ini |
| `pala_note/src/app/record.cpp` | Microphone capture, WAV storage and markers |
| `pala_note/src/app/network.cpp` | Cloud requests and local webviewer |
| `pala_note/src/app/notes.cpp` | Durable catalog and retry metadata |
| `pala_note/src/app/brain.cpp` | Structured memories and search |
| `pala_note/src/app/tasks.cpp` | Task completion state |
| `pala_note/src/app/ui.cpp` | Device screens and status text |
| `pala_note/src/app/settings.cpp`, `sleep.cpp` | Settings and power management |
| `pala_note/src/app/*i18n.h` | Localization tables |
| `pala_note/src/audio`, `esp_codec_dev`, other driver directories | Hardware support |
| `certs/pala_ca_bundle.pem` | TLS trust certificates; do not replace TLS with insecure mode |
| `partitions_pala_8MB.csv` | Flash layout; changing this can invalidate saved settings |

## Storage, retries and limits

WAV audio, transcripts, structured memories and Moment timestamps are stored on SD.
`brain.search.v3` and `brain.vectors.v2` are rebuildable derived indexes.
`tasks.state` stores task completion; `.queue` metadata tracks processing status.
Do not edit or remove these files while the device is processing them.

Offline recordings remain local. Pending work runs while the device is awake, not
during deep sleep. Transient failures back off for 2, 4, 8, 16 and then 30 minutes.
Permanent failures are blocked rather than retried indefinitely. The webviewer
provides queue details. Optional indexing is not required for basic memory readiness.

This firmware is designed for voice notes, not unlimited meeting recording.
Transcription uploads are limited to 25 MB (approximately 13 minutes of 16 kHz
mono PCM); organization accepts up to 32,000 transcript bytes. Recordings are not
automatically split in V2. Use WAV downloads to preserve original audio.

## Before relying on a modified build

Test recording, playback, a spoken answer, tasks and appointments, offline capture
followed by reconnecting, deletion of the final memory, sleep and lower-button wake.
Do not treat successful compilation as proof of correct hardware behavior.

Third-party notices are in `THIRD_PARTY.md`. This package does not grant a new
open-source license to Paul Lagier's project code; applicable purchase terms remain
unchanged. Third-party code retains its own notices and licenses.
