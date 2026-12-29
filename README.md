> **Beyond Wi-Fi — Experimental LTE Spectrum Reception:** ESPBoOm8266 extends the ESP8266's native radio capabilities beyond the standard 2.4 GHz Wi-Fi band, enabling raw I/Q acquisition and spectrum visualization at selected LTE cellular frequencies without additional RF hardware. Reception has been experimentally verified at 1877.5, 1955, 2147.5 and 2650 MHz using a HackRF Pro reference source. For actual LTE cell detection and broadcast information decoding, see the companion project [ESP8266-LTE](https://github.com/kaboom748/ESP8266-LTE).

# ESPBoOm8266

**Raw I/Q capture and WebSDR for the ESP8266EX** · [V8.5 guide](ESP8266_WebSDRv8/README.md) · [Browser viewer](ESP8266_WebSDRv8/WebSDR-V8.5.html) · [D1 mini firmware](ESP8266_WebSDRv8/ESP8266_WebSDRv8/build/esp8266.esp8266.d1_mini/ESP8266_WebSDRv8.ino.bin) · [Arduino source](ESP8266_WebSDRv8/ESP8266_WebSDRv8/ESP8266_WebSDRv8.ino)

ESPBoOm8266 uses the ESP8266’s own 2.4 GHz radio to capture short bursts of complex I/Q samples. Open a single HTML file in desktop Chrome to explore the spectrum, inspect the waterfall and export raw samples. Connect over **USB** for setup and offline work or **Wi-Fi** for faster updates.

The default **90 MHz panorama** spans **2,392–2,482 MHz**. The ESP8266 visits three overlapping windows in sequence. Each 40 MHz window is a separate snapshot, so a short transmission can fall between captures.

<img width="1888" height="903" alt="ESPBoOm8266 WebSDR V8.5 browser interface" src="https://github.com/user-attachments/assets/3f176800-7c3b-4f48-bb88-2fce60c06dd8" />

[Quick start](#quick-start) · [Version guide](#version-guide) · [Reading the spectrum](#reading-the-spectrum) · [Bench results](#bench-results) · [Original images](#original-images) · [Historical guide](#historical-guide)

## Quick start

1. **Try the viewer.** Open [WebSDR-V8.5.html](ESP8266_WebSDRv8/WebSDR-V8.5.html) on GitHub and select **Download raw file**. Open the downloaded file in desktop Chrome. Choose **Local demo** to explore simulated signals without a board.
2. **Prepare the receiver.** If V8.5 is already installed, skip this step. Otherwise exit the demo and follow the [firmware installation guide](ESP8266_WebSDRv8/README.md#install-the-firmware). The supplied D1 mini image targets an ESP8266EX with 4 MB flash and a 26 MHz crystal. For a custom build, use [these settings](ESP8266_WebSDRv8/README.md#build-from-source) with a **160 MHz CPU**.
3. **Start over USB.** Use a data cable, close any serial monitor and click **Open USB**. The running firmware uses **1,500,000 baud, 8N1**. Choose **Single** to examine one window or **Panorama** for all three.
4. **Switch to Wi-Fi if desired.** With USB connected, open **Network**, choose a 2.4 GHz access point on channel 1–11, and enter the credentials. Select DHCP or a static address, then **Save and connect**. Once the receiver has an IP address, click **Open stream** and close the panel to resume acquisition.

The V8.5 viewer runs on your computer. It connects directly to one receiver over Web Serial or a TCP WebSocket on port 81. No relay or local server is required. Use a trusted network because the WebSocket is unencrypted. The optional browser installer downloads its flashing module on first use.

<details>
<summary>V8.5 screenshot and connection controls</summary>

<img width="842" height="740" alt="Additional screenshot from the WebSDR V8.5 guide" src="https://github.com/user-attachments/assets/86e7171f-0add-4fb7-8e84-bf622718a5d8" />

- **Close stream** closes the WebSocket and leaves the board connected to the access point.
- **Disconnect** takes the board offline and keeps the saved network.
- **Forget network** removes the Wi-Fi profile and preserves the pairing key and board calibration.
- **Factory reset** clears the profile and calibration, replaces the pairing key and restarts the receiver.

See [Wi-Fi setup and pairing](ESP8266_WebSDRv8/README.md#set-up-wi-fi) for reconnecting without USB.

</details>

## Version guide

Use the viewer and firmware from the same directory. Folder names reflect the project’s development history. The original `v1beta` directory, for example, includes firmware revisions through V4.

| Directory | What changed | How to use it |
|---|---|---|
| [V8 · WebSDR V8.5](ESP8266_WebSDRv8/) | USB and Wi-Fi in one viewer, extended tuning, two I/Q sources and per-board frequency correction | Start with the [V8.5 guide](ESP8266_WebSDRv8/README.md). |
| [V7 · WiFiSpeed](ESP8266_WebSDRv7WIFISPEED/) | Three-window panorama over Wi-Fi with the web interface hosted on the ESP | Choose one sketch variant. See the [Wi-Fi guide](ESP8266_WebSDRv7WIFISPEED/README.md) and [demo video](ESP8266_WebSDRv7WIFISPEED/example.mp4). |
| [V6 · NoCopy](ESP8266_v6-160mhz-NOCOPY/) | Direct reading of BANK0 at 160 MHz without an intermediate sample copy | Use the [V6 Web Serial viewer](ESP8266_v6-160mhz-NOCOPY/ESP8266_WebSDRv6.html). |
| [V5 · ASM](ESP8266v5-160mhz-ASM/) | 160 MHz operation and an Xtensa assembly copy routine | Use the [V5 Web Serial viewer](ESP8266v5-160mhz-ASM/ESP8266_WebSDRv5.html). |
| [V3 beta](ESP8266_WebSDR-v3beta/) | Spectral zoom with the `ZCAP` command | Use the [V3 Web Serial viewer](ESP8266_WebSDR-v3beta/ESP8266_WebSDRv3.html). |
| [V1 beta · original package](ESP8266_WebSDR-v1beta/) | Early serial captures, experiments and V4 reference firmware at 80 MHz | See the [original instructions](ESP8266_WebSDR-v1beta/README.md) and [validation archive](ESP8266_WebSDR-v1beta/validation/). |

## Reading the spectrum

**BANK0** is useful for locating activity across a wide span. Switch to the **Estimator** to inspect a narrow region with finer FFT spacing. The following figures use 2,048 complex samples and a 2,048-point FFT.

| V8.5 source | Nominal rate during capture | Burst duration | FFT bin spacing | I/Q components |
|---|---:|---:|---:|---|
| BANK0 | 40 MS/s | 51.2 µs | 19,531.25 Hz | 10-bit or 8-bit |
| Estimator | 1.6 MS/s | 1.28 ms | 781.25 Hz | 8-bit |

In the default BANK0 panorama, the three centers are **2,412**, **2,437** and **2,462 MHz**. Adjacent windows overlap by 15 MHz. The viewer aligns their spectra and combines power in the overlaps. The three windows cannot be treated as one simultaneous, phase-coherent I/Q recording.

- **Frequency.** Tune in 1 kHz steps. Auto selects the 5/6 mixer ratio below 2,300 MHz and 1/1 at or above it. The PLL can reject individual settings. Its readback checks the programmed divider. Verify reception with a known signal before relying on a frequency.
- **Signal level.** Read the spectrum in dBFS. The optional BANK0 compensation adjusts the displayed response across a window. It can also raise the noise floor. Absolute antenna power in dBm requires separate calibration.
- **Peak stability.** Under **Diagnostics and measurement limits**, check how often the strongest bin falls within one bin of the latest peak over the last 12 captures. Retune slightly and compare the same absolute frequency to check for artifacts.
- **Timing.** LIVE favors the newest complete frame. Watch the sampled-time estimate, longest frame interval, CRC errors and skipped frames when looking for short bursts.

Chrome normally calculates the FFT and draws the waterfall. **Compact** and **ESP · SPEC** can move spectrum processing to the board. Use **Full I/Q** for raw exports or WFM audio. See the [viewer controls](ESP8266_WebSDRv8/README.md#acquisition-and-tuning) and [frequency calibration procedure](ESP8266_WebSDRv8/README.md#frequency-calibration).

## Bench results

Two ESP8266EX boards were checked against a HackRF Pro in a closed RF enclosure. The tests used a relative frequency reference. Across **21 center frequencies**, 137 of 182 tone observations met the screening criteria and 45 were inconclusive. The results apply to the tested points and conditions.

| Center frequency | Observed on the two boards |
|---|---|
| 1,800 MHz | Both boards rejected the requested PLL setting at 5/6. |
| 1,955 MHz | The Estimator passed all eight checks. BANK0 passed four with the stronger reference. |
| 2,400 MHz | All eight checks passed. The largest interpolated error was 103 Hz relative to the HackRF. |
| 2,900 MHz | No tone observation met the screening criteria. |

During a 120-second simultaneous Wi-Fi test, the receivers delivered **22.74 and 22.65 panoramas/s** in three-window, 10-bit mode. No CRC errors or spontaneous disconnects were observed. The longest interval between valid frames was 386 ms.

These measurements used the source-built **DOUT** configuration with TCP MSS 1,460. The published D1 mini **DIO** binary uses TCP MSS 536. See the [build comparison](ESP8266_WebSDRv8/README.md#build-profiles) and [test results](ESP8266_WebSDRv8/README.md#bench-results) before comparing throughput.

## Original images

<img width="1919" height="1050" alt="microwave" src="https://github.com/user-attachments/assets/4504c803-7d14-442c-af53-157d98534210" />

<img width="1913" height="987" alt="1" src="https://github.com/user-attachments/assets/48c12fb6-30a6-462f-bd5a-3e39370ca46a" />

<img width="1916" height="987" alt="2" src="https://github.com/user-attachments/assets/3e62cac4-3f41-4fba-962f-4d14dc15d48a" />

<details>
<summary>ESP8266 I/Q capture reference · 4,800 × 7,700 pixels</summary>

<img width="4800" height="7700" alt="ESP8266_IQ_CAPTURE_REFERENCE" src="https://github.com/user-attachments/assets/14cbf9f5-21d1-4aaf-8c18-bab8f3683f3d" />

[Open the full-resolution reference](https://github.com/user-attachments/assets/14cbf9f5-21d1-4aaf-8c18-bab8f3683f3d)

</details>

## Project credits

**Original project credit: [ESPARGOS / ESP-WebSDR](https://github.com/ESPARGOS/esp-web-sdr).**

The purpose of ESPBoOm8266 is simply to port this beautiful project to the
**ESP8266**, keeping the ESPARGOS browser interface and adapting it to this chip.
Credit for the original project, web interface, and the foundation on which this
port is built belongs to **ESPARGOS and its contributors**.

Credit for figuring out how to make raw I/Q capture work on the **ESP8266 in
this project** belongs to **kaboom748**, the creator of this port. The rest of
the project builds on ESPARGOS's work, with the adaptations needed to connect
the ESP8266 firmware to the browser. This is an independent port.

See the [repository license](LICENSE) and [original third-party notices](ESP8266_WebSDR-v1beta/THIRD_PARTY_NOTICES.txt). The V8.5 [radio driver](ESP8266_WebSDRv8/ESP8266_WebSDRv8/Radio.h) credits SP8ESA and includes the MIT notice. The [WebSocket implementation](ESP8266_WebSDRv8/ESP8266_WebSDRv8/Socket.h) credits Links2004/arduinoWebSockets under LGPL-2.1-or-later.

## Historical guide

The original guide below documents the **V4 firmware in [ESP8266_WebSDR-v1beta](ESP8266_WebSDR-v1beta/)**. All file paths in its instructions are relative to that folder. Its 80 MHz CPU setting, 1,000,000 baud serial default, legacy commands and validation results apply to that version. For V8.5, use [the current guide](ESP8266_WebSDRv8/README.md).

<details>
<summary>ESPBoOm8266 — ESP8266 WebSDR · Original V4 instructions, protocol and validation</summary>

**Original project announcement**

> Raw IQ Capture with ESP8266 SDR [NOW FAST AND COVERING 90mhz wide !!!]

### What it does

ESPBoOm8266 captures short bursts of raw I/Q samples from an ESP8266 and displays
their spectrum and waterfall in a web browser. It consists of two runtime files:

- **One Arduino sketch:** `ESP8266_WebSDR/ESP8266_WebSDR.ino`.
- **One self-contained HTML page:** `ESP8266_WebSDR.html`.

The HTML runs on your computer and connects directly to the board through
**USB serial using WebSerial**. The ESP8266 supplies the samples; the browser
decodes them, calculates the FFT, and draws the display. The page includes its
scripts, styles, and fonts. It does not need a remote server during use.

The firmware runs from normal flash using the Arduino ESP8266 core. No RFTest
firmware, RFTest library, or custom linker script is required. The HTML is opened
on your computer; it is not uploaded to the ESP8266 or served over its Wi-Fi.

![ESPBoOm8266 browser interface](ESP8266_WebSDR-v1beta/validation/interface_ESPBoOm8266.png)

### Current capabilities

| Feature | This release |
| --- | --- |
| Firmware | v4, with a default serial rate of **1,000,000 baud, 8N1** |
| Center frequency | **2412–2462 MHz**, in **1 MHz steps** |
| Gain | Manual index **0–29**; these indices are not dB values |
| Internal sample rate | **40 million complex samples/s, nominal**, fixed |
| Capture size | **2–2048 complex samples** per firmware capture |
| Browser FFT sizes | **512, 1024, or 2048** |
| Sample representation | Two signed **10-bit** components per sample |
| Display | Spectrum, waterfall snapshots, averaging, and max hold |
| Transport validation | CRC32 checking and resynchronization |

Captures are **bursts separated by gaps**, not a continuous 40 MS/s stream over
USB. A full 2048-sample burst contains **51.2 microseconds** of RF signal. Its
transfer takes much longer. The serial rate and the internal sample rate are
different quantities.

The supported tuning range belongs to this release. Reception at 433 MHz,
5 GHz, or experimental frequencies obtained by changing crystal/PLL settings
is not an implemented or validated feature.

### What you need

- An ESP8266 development board with a USB-to-serial bridge. The reference
  configuration is **NodeMCU 1.0 / ESP-12E with 4 MB flash**.
- A USB **data** cable and the appropriate USB-to-serial driver for your board.
- Arduino IDE with **esp8266 by ESP8266 Community, version 3.1.2**.
- Desktop **Chrome or Edge** with WebSerial available.

The tested build uses **CPU 80 MHz** and **NONOSDK22x_190703**, the default SDK
of the specified core. Other core versions, SDKs, CPU speeds, and memory layouts
have not been qualified for this capture method. No extra Arduino library is
needed: `ESP8266WiFi` is included with the core.

### Compile and flash with Arduino IDE

1. Open Arduino IDE preferences and add the following Boards Manager URL:

   ```text
   https://arduino.esp8266.com/stable/package_esp8266com_index.json
   ```

2. Open **Boards Manager**, search for **esp8266**, and install **esp8266 by
   ESP8266 Community**, selecting version **3.1.2**. See the
   [official core installation instructions](https://arduino-esp8266.readthedocs.io/en/3.1.2/installing.html).

3. Open `ESP8266_WebSDR/ESP8266_WebSDR.ino`. Keep the sketch inside its
   `ESP8266_WebSDR` folder so that the folder and sketch names match.

4. Select the following build settings:

   | Arduino setting | Reference value |
   | --- | --- |
   | Board | **NodeMCU 1.0 (ESP-12E Module)** |
   | CPU Frequency | **80 MHz** |
   | Flash Size | **4MB (FS:1MB OTA:~1019KB)** |
   | SDK | Default for core 3.1.2: **NONOSDK22x_190703** |
   | Port | The serial port belonging to your ESP8266 |

   Keep the remaining board options at their defaults. Do not select 160 MHz:
   the capture timing and clock checks require 80 MHz. The reference Arduino
   CLI board identifier is `esp8266:esp8266:nodemcuv2:xtal=80,eesz=4M1M`.
   Here, `xtal=80` is the core's CPU-speed menu identifier; it is not an
   instruction to install or declare an 80 MHz physical crystal.

5. Connect the board, close any application using its serial port, then click
   **Verify** and **Upload**. Wait for the upload to finish. If automatic
   bootloader entry fails on a board with FLASH and RESET buttons, hold
   **FLASH**, press and release **RESET**, then release **FLASH** and retry.
   Reset the board after uploading if it does not restart automatically.

6. Close the Arduino Serial Monitor before connecting the browser.

The IDE's **Upload Speed** controls flashing only. It does not change the
firmware's runtime serial rate of **1,000,000 baud**. These are separate
settings; see the [core's board options](https://arduino-esp8266.readthedocs.io/en/3.1.2/ideoptions.html).
The HTML does not flash the board. Use the sketch and the procedure above for
this ESP8266 port.

### Connect and use the browser interface

1. Connect the board by USB to the computer running the browser. If a VM owns
   the USB device through passthrough or redirection, release it to the host
   first. The browser must be able to open the board's local serial port.
2. Open **`ESP8266_WebSDR.html`** in desktop Chrome or Edge. If browser policy
   prevents WebSerial from a local file, serve the same file from **localhost**
   or **HTTPS**. See the [WebSerial documentation](https://developer.chrome.com/docs/capabilities/serial).
3. Click **Connect ESP8266** and select the board's USB-to-serial port. Use
   **Choose WebSerial Device…** when you need to select a different board.
4. Wait for the firmware identification and the first captures. The delivered
   HTML and firmware both start their normal connection at **1,000,000 baud**.
5. Choose a **Center frequency**, a **Manual gain index**, and an **FFT bins**
   setting. After typing a frequency, press **Tab** or click outside the field
   to apply it. Start with a low gain index and increase it as needed; high
   gain can clip strong nearby signals.
6. Use **Pause** to suspend acquisition, **Clear** to reset displayed traces,
   and **Disconnect** to release the serial port when finished.

Only one application or browser tab can own the port at a time. Close serial
monitors, flashing tools, and collection scripts before connecting. This port
uses **WebSerial**, not the original project's Android/WebUSB workflow.

The **Floor**, **Range**, **Trace averaging**, **Max hold**, and **Auto scale**
controls adjust how the spectrum is presented. They do not change the physical
sample rate or turn the burst captures into a continuous recording.

### Understand the display

| FFT size | Nominal duration per FFT window | FFT-bin spacing |
| ---: | ---: | ---: |
| 512 | 12.8 microseconds | 78.125 kHz |
| 1024 | 25.6 microseconds | 39.0625 kHz |
| 2048 | 51.2 microseconds | 19.53125 kHz |

The browser normally captures 2048 samples. With a 512- or 1024-point FFT, it
averages the power spectra of four or two windows within that capture. Selecting
a smaller FFT therefore does not normally reduce the serial payload.

Bin spacing is `40 MHz / FFT size`. It is not a measurement of the analog
receiver's resolution or flat bandwidth. Zooming the plot does not create more
frequency resolution, and the capture buffer does not contain 4096 contiguous
samples.

- **Waterfall · snapshots** shows successive captures with time gaps.
- **frames/s** is the display update rate.
- **kS/s delivered** is the average sample delivery rate over the connection.
- **ms / capture + transfer** includes acquisition and transfer time.
- **dBFS10** is a relative digital amplitude scale, normalized by 512. It is
  not calibrated in dBm, volts, or antenna power.

Each hardware word contains two signed 10-bit components:

```text
A = sign10(word & 0x3FF)
B = sign10((word >> 10) & 0x3FF)
complex sample used by the browser = A - jB
```

This is the convention used for the frequency-axis direction in this project.
The numeric range is -512 to +511 per stored component; it does not establish
10 effective bits of analog resolution.

### Serial throughput and troubleshooting

**1 Mbaud is the configured default, not a guarantee of lossless operation on
every USB bridge or host.** Byte losses were observed during high-rate tests,
including a prolonged serial-only test through the VM's native USB connection.
The browser rejects truncated or CRC-invalid captures before drawing them.

At startup, the firmware configures **`PACE 3000`**, adding 3000 microseconds
between output blocks at rates above 115200 baud. Binary blocks contain up to
64 bytes. A 2048-sample capture packs into **5120 bytes**: approximately
51.2 ms of UART wire time at 1 Mbaud, plus about 240 ms of configured pacing,
before other overhead. Use the application's reported rate for actual throughput.

| Symptom | What to check |
| --- | --- |
| No serial port appears | Use a data cable, check the USB-to-serial driver, and confirm the OS sees the board. |
| Port appears but cannot be opened | Close other programs/tabs and release the device from any VM. On Linux, check serial-device permissions. |
| WebSerial is unavailable | Use desktop Chrome/Edge with the API enabled; try localhost or HTTPS if local-file access is blocked. |
| Upload cannot connect | Check board and port selection; try the FLASH/RESET bootloader sequence above. |
| CRC errors or truncated captures | Check the cable and direct USB connection; use **Switch to 115200 baud** when offered. |
| Lower-baud switch fails | Reopening some bridges resets the ESP8266, restoring 1 Mbaud. The page detects and rejects a mismatched rate. |
| Capture initialization fails | Restore the exact core, CPU, and board settings; source changes may have moved the capture buffer. |
| Strong signals look clipped | Reduce the manual gain index. |

At 115200 baud, the extra pacing is disabled, but 5120 payload bytes alone take
about 444.4 ms. That rate is also not a universal guarantee against transport
errors. A hardware reset restores **1,000,000 baud** and **`PACE 3000`**.

### Developer notes

The capture mechanism reserves **8192 bytes at `0x3FFE8000`**, followed by
**64 guard bytes at `0x3FFEA000`**. The `iqStorage` symbol must remain at
**`0x3FFE8000`, size `0x2040`**, and the `saved` array must remain outside that
region. Check the ELF/linker map after changing the source or build settings.
An added initialized global or library can change this placement.

PHY, PBUS, and PLL calls use private SDK interfaces. Capture calls are
serialized in `setup()`/`loop()`; they are not supported in an ISR, callback,
or concurrent context. Startup and capture checks verify memory placement,
clock, radio profile, and guards. Serial transmission happens after the
critical capture section.

The browser handles the command protocol automatically. For a separate client,
close the browser connection first and send commands terminated by LF:

| Command | Purpose |
| --- | --- |
| `INFO` | Protocol identity: `ESP8266SDR 6 burst 2048`. |
| `CAPS` | Supported commands/features; `TUNEEXT` advertises fine tuning. |
| `RANGE?` | Current firmware: `RANGE 2412 2462 1`. |
| `LIMITS?` | Gain, sample rate, component width, and filter limits. |
| `TRANSPORT?` | Current UART baud rate. |
| `GAIN?` / `GAIN MANUAL 0` | Read or set the manual gain index. |
| `FREQ 2412` | Tune the receiver and invalidate the previous capture. |
| `STAT?` | Capture, guard, profile, and transport diagnostics as JSON. |
| `PACE 3000` | Set output pacing; accepted range is 0–10000 microseconds. |
| `BAUD 115200` | Acknowledge at the old baud rate, then switch; the client must switch too. |
| `CAP20 2048 1` | New capture: `DATA N CRC32 captureUs` header, then `ceil(20*N/8)` binary bytes. |
| `RAW?` | Read the same saved capture: `BIN N CRC32` header, then `4*N` binary bytes. |

`CAP20` packs the low 20 bits of each sample, least-significant bit first; two
samples occupy five bytes. `RAW?` returns little-endian 32-bit hardware words.
CRC32 IEEE covers the transmitted payload bytes. There is **no extra newline
or marker after the binary payload**. Read exactly the announced length.
`captureUs` measures the capture engine's wait to completion, rounded to
microseconds, rather than transfer time. Rejected commands or invalid captures
return an error instead of a binary block.

### Validation and included files

The detailed [validation report](ESP8266_WebSDR-v1beta/VALIDATION.md) distinguishes firmware versions
and test conditions. RF measurements were made on v2, with further command,
frequency/gain, and browser checks on v3. The v4 checks covered the build,
flashing, startup at 1 Mbaud, command communication, and frontend regression
checks. They are not a new RF qualification or proof of lossless long transfers
at 1 Mbaud. A complete comparison of both boards was not finished.

| File | Purpose |
| --- | --- |
| [ESP8266_WebSDR/ESP8266_WebSDR.ino](ESP8266_WebSDR-v1beta/ESP8266_WebSDR/ESP8266_WebSDR.ino) | Arduino firmware source. |
| [ESP8266_WebSDR.html](ESP8266_WebSDR-v1beta/ESP8266_WebSDR.html) | Standalone browser application. |
| [VALIDATION.md](ESP8266_WebSDR-v1beta/VALIDATION.md) | Detailed test results and limitations; currently in French. |
| [validation/firmware_v4_1M.bin](ESP8266_WebSDR-v1beta/validation/firmware_v4_1M.bin) | Reference compiled v4 firmware for the documented configuration. |
| [THIRD_PARTY_NOTICES.txt](ESP8266_WebSDR-v1beta/THIRD_PARTY_NOTICES.txt) | Upstream attribution and bundled license notices. |
| [SHA256SUMS.txt](ESP8266_WebSDR-v1beta/SHA256SUMS.txt) | Checksums for the packaged files. |

### Upstream and licenses

The web interface is derived from
[ESPARGOS/esp-web-sdr](https://github.com/ESPARGOS/esp-web-sdr), using upstream
commit `6995ed78915a034be54be68abf986d608d7624c4` as the reference for this port.
Its layout, styles, and embedded Carlito fonts are retained, with ESP8266
controls/transport and the **ESPBoOm8266** header logo. Original attribution
links remain in the page footer.

ESPARGOS licenses ESP-WebSDR under **GNU GPL version 3 or later**. Bundled
third-party assets retain their own notices, including the font's SIL Open
Font License. See [THIRD_PARTY_NOTICES.txt](ESP8266_WebSDR-v1beta/THIRD_PARTY_NOTICES.txt) for the
included license text and attribution.

</details>
