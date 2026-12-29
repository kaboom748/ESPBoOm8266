# ESPBoOm8266 · WebSDR V8.5

Open [WebSDR-V8.html](WebSDR-V8.html) in desktop Chrome. The [V8.5 firmware](ESP8266_WebSDRv8/ESP8266_WebSDRv8.ino) adds optional per-board PLL calibration, active and saved network reporting and capture ownership checks. USB runs at 1,500,000 baud. The viewer works offline. The optional firmware installer loads a verified module on demand. Earlier V8.3 boards can stream with this viewer using manual PLL correction.

By default, the receiver tunes the radio, captures I/Q and sends the samples with CRC32 checksums. Chrome computes the FFTs, combines overlapping spectra and draws the waterfall. **Compact** zoom and **ESP · SPEC** optionally compute a spectrum on the board.

## Quick start

1. Open the HTML file directly in Chrome. Choose **Local demo** to explore simulated signals without a board, or close the serial monitor, click **Open USB** and select your board. USB acquisition works without a router.
2. For Wi-Fi, open **Network** with USB connected. Use **Scan for networks** or enter the SSID manually. Supply the password or select **Open network without a password**. Leaving the password blank keeps the saved password for the same SSID.
3. Use a 2.4 GHz access point on channels 1–11. Leave **Automatic IP address (DHCP)** checked or enter an IPv4 address, gateway, subnet mask and DNS server. Choose whether to **Connect automatically at startup**. Click **Save and connect**. To store changes for later, use **Save to board**. The viewer checks the saved settings. A successful association tests the password.
4. Once the receiver has an IP address, click **Open stream**, then close the panel to resume acquisition. Grant local network access in Chrome if prompted. Use the **USB / Wi-Fi** selector to choose the sample transport. USB can remain open for administration.
5. Use **Pause** to inspect a capture and **Resume** to continue. The network panel pauses acquisition while it is open.

The application and browser use **1,500,000 baud, 8N1**. This is fixed. The USB delay controls the pause between blocks, independently of the baud rate.

## Acquisition and tuning

| I/Q source | Nominal rate within a burst | Full I/Q format | Bytes per 2,048 pairs |
|---|---:|---|---:|
| BANK0 | 40 MS/s | Signed 10-bit A and B, packed as CAP20, A − jB | 5,120 |
| BANK0 · 8-bit | 40 MS/s | Upper eight bits of each signed 10-bit component, A − jB | 4,096 |
| Estimator | 1.6 MS/s | Sums reduced to signed 8-bit values, I + jQ | 4,096 |

These rates describe sampling inside a burst. The USB or Wi-Fi link carries separate blocks with gaps between them. This release runs the CPU at 160 MHz and does not enable experimental 80 MS/s capture.

- **Panorama** combines three successive captures. The default BANK0 centers are 2,412, 2,437 and 2,462 MHz. Each nominal 40 MHz window overlaps its neighbor by 15 MHz, giving a 2,392–2,482 MHz display. Estimator defaults to 2,436, 2,437 and 2,438 MHz. These snapshots have gaps and do not form one phase-coherent recording.
- **Center** shifts the group together. For example, enter **2010** and press Enter with the default BANK0 spacing. The three centers become 1,985, 2,010 and 2,035 MHz. At zero ppm, Auto requests 2,382, 2,412 and 2,442 MHz from the PLL at 5/6. Use − and + to step the group, or edit each center independently. Keep centers in ascending order with adjacent windows overlapping. **Default** restores the source’s centers and ratios.
- **Single** uses the selected **Active window**. **Zero IF** centers the local oscillator on the tuned frequency. **Offset LO** moves it by one eighth of the nominal window, 5 MHz for BANK0 or 200 kHz for Estimator, to separate the signal from DC. The tuning note shows the actual request. **Tune to 2442 MHz** is a shortcut.
- **Auto** selects 5/6 below 2,300 MHz and 1/1 at or above it. You can override each window’s ratio. The tuning step is 1 kHz. The firmware accepts PLL requests from 2,050 to 3,200 MHz. Individual boards can reject settings within that interval. A failed window cancels the panorama. Adjust the setting and resume if paused. Verify reception against a known signal.
- **Presets** provides 104 searchable references. Choose the panorama center to move all three windows together, an individual window, or the active Single window. Band midpoints are tuning aids. Identifying a network or decoding its traffic is outside the scope of the viewer.
- **FFT size** and **Samples** support 256, 512, 1,024 and 2,048. **Match FFT** uses one block per window. The FFT length determines bin spacing. A 2,048-pair BANK0 burst spans 51.2 µs at 40 MS/s. The same sample count spans 1.28 ms with the Estimator.
- **Detector** combines FFT blocks within each capture. **Mean** averages linear power and tapers overlapping windows. **Maximum** keeps the strongest result at each frequency, including overlaps. **Max + 50%** adds half-block steps inside the capture in Chrome. Try 2,048 samples with FFT 256 for short bursts. The maximum generally raises the displayed noise floor. All three settings use just one FFT per window when samples equal FFT size.
- **Format and capture timing** selects 10-bit or 8-bit BANK0 I/Q. The smaller format trades two low bits for 20% less data. Estimator always uses its own 8-bit format. **Fixed** requests an offset of 0–999 µs within each millisecond of the board clock. **Random** varies it across windows to reduce repeated alignment with periodic signals. **Off** adds no phase wait. Each board has an independent clock. This is a software trigger target without a measured ADC timestamp.
- **Auto** next to RF gain uses full I/Q in Chrome. It checks the largest component across all windows, drops gain promptly near clipping and raises gain only after several quiet captures. The averaged trace and peak hold restart after a gain change. Historical waterfall rows keep their captured gain. Use manual gain for comparative measurements.
- **ESP · SPEC** requests a full spectrum from a single BANK0 snapshot with DC removal and the Mean or Maximum detector. Turn off Fill DC bins, WFM audio and automatic gain. The transmitted spectrum has 0.625 dB steps. The 8-bit I/Q selector affects raw transfers only. Unsupported combinations use Chrome with a message. Select Chrome for I/Q exports. All modes use snapshots separated by gaps.
- **RF gain** ranges from 0 to 29. **Capture limit** sets a ceiling of 1–60 captures per second. **MAX** lets the receiver start again as soon as the radio and output link are ready. The default LIVE mode needs one start command for the entire run. The ESP sends successive snapshots. Chrome processes the newest complete one if it falls behind.

## Spectrum and waterfall

- Scroll or use **+** and **−** to zoom. Drag to pan. Double-click or choose **Full** to restore the full view. With a plot focused, use + and − to zoom, Left and Right to pan, Home for the full view and Escape to unpin the marker. Drag the divider to resize the plots or use Up and Down with the divider focused. Double-click the divider or press Home to restore the default split.
- Click to pin a marker in Panorama. In Single, **Click action** chooses **Tune** or **Marker**. Shift-click performs the other action. Drag past a plot edge to retune in Single. **Unpin** releases the marker.
- **Averaging** smooths the trace across captures using linear power. **Peak hold** retains maxima. The waterfall shows individual captures. **Clear** resets the traces and waterfall. In **Manual** contrast, use **Floor** and **Range** for display scaling. Levels are relative to digital full scale (dBFS), without absolute dBm calibration.
- **Remove DC** subtracts the component means. **Fill DC bins** estimates the three central bins from neighboring power values for display. **AP band** marks a nominal 20 MHz guide around the connected access point’s channel.
- **Zoom data** defaults to **Full I/Q**. For **Compact**, select Chrome, Single, BANK0, 10-bit, Mean, FFT ≥ 512, manual gain, phase off and DC removal on. Disable DC fill and audio, then zoom in. The ESP sends the visible bins with a small margin at 0.625 dB per step. The page falls back to full I/Q when the board lacks this feature or declines the preview. Zoom does not increase spectral resolution.
- **PNG** saves the visible plots. **Spectrum CSV** exports available spectrum bins. **I/Q CSV** exports decoded pairs with tuning metadata. **Raw I/Q** saves the packed payload in window order. The two I/Q exports require a full I/Q capture.

## Frequency calibration

Open **Diagnostics and measurement limits**. With a calibrated board, **Use board calibration** applies the stored trim by default. The displayed **Applied** value is the one used. A previously saved manual correction takes precedence when it is nonzero. To compare with no correction, uncheck the box and enter zero under **Manual PLL correction**. The two corrections are alternatives. The browser remembers the choice by receiver. Frequency correction is independent of BANK0 amplitude compensation.

Chrome requests the target center multiplied by 1 for direct conversion or 6/5 for divided operation, multiplied by (1 + ppm / 1,000,000), rounded to integer kHz. Direct protocol users must apply the same calculation once. DATA2 reports the PLL divider readback. Its agreement with the request checks programming. The actual oscillator error requires a reference. Compact and SPEC packets have no divider readback field.

For a new board, measure a stable known tone on both sides of center with manual correction set to zero. Reject clipped, ambiguous or weak observations. Estimate ppm as 1,000,000 times the difference between the indicated and reference frequencies divided by the nominal center, all in the same units. Use several independent tones, then recheck with different offsets. The common amplitude switch cannot correct frequency errors. Individual trim values from other units should not be reused.

To store a verified trim on the board, stop acquisition and use the USB protocol at 1,500,000 baud. Send `TRIM 15` for +1.5 ppm, `TRIM -15` for −1.5 ppm, or `TRIM CLEAR` to remove it. Accepted range is ±150.0 ppm in tenths. Read back `calPpm10` in `NET?` and reopen the viewer connection. A null or missing value means no valid board trim. Every unit starts with its own data. No calibration or network credentials are embedded in the distributed binary.

**Interpretation.** Check individual test points and failures in [VALIDATION.md](VALIDATION.md). Unsupported PLL settings can vary by board. If the PLL rejects a setting, change the center or ratio and resume. A validated transfer alone says nothing about reception at the chosen frequency. Check a moving reference, the source-off floor and a second tuning before assigning a signal. The viewer reports relative dBFS. For time-critical events, monitor the sampled time indicator and the longest frame interval.

## ESP8266 compensation

Select **Display → ESP8266 compensation** to adjust the relative levels in BANK0. The option starts off. While paused, switch it on and off to compare the exact same samples, spectrum, peak hold and waterfall. The cursor reports the change at a bin. Auto contrast uses the original measurements so switching views keeps the color scale stable. With local storage, Chrome remembers the switch for each receiver. All receivers use the same curve.

The correction is a function of distance from the local oscillator of **each** 40 MHz window. Chrome applies it in linear power before interpolating and combining the windows. This works with 8-bit or 10-bit BANK0, the Chrome FFT, ESP · SPEC and Compact. Estimator uses a different signal path, so the switch is disabled there and restored on return to BANK0.

| Absolute offset in MHz | 0 to 8.35 | 9.65 | 10.35 | 11.65 to 12.35 | 15.50 to 20 |
|---|---:|---:|---:|---:|---:|
| Added level in dB | 0 | 4.3 | 9 | 12 | 0 |

Between these points the gain changes linearly in dB. The outer taper avoids applying a large boost where the reference nearly disappeared in noise. Noise also rises in the boosted region. Near an edge, retune the signal closer to the center and compare both views. The feature cannot recover lost signals, correct crystal error or calibrate absolute power. Use **Manual PLL correction · ppm** separately with a trusted frequency reference.

On-screen levels and spectrum exports follow the switch. Corrected PNG and CSV filenames include `ESP8266-compensated`. The extended spectrum CSV also includes the uncorrected trace and the effective change in dB. Frequency coordinates, receiver gain, raw I/Q, I/Q CSV, audio and sampling rate are unchanged.

The curve is an estimate based on two ESP8266EX boards near 2.412 GHz at gain 9 and a 1/1 ratio. Use at other gains, frequencies or ratios is experimental. See [the measured response and limitations](VALIDATION.md).

## WFM audio

Start a live capture and choose **Enable audio** under **WFM audio**. Chrome plays slowed mono fragments from individual I/Q bursts with gaps between them. Audio requires full I/Q and is unavailable in the demo.

Set the center and width in MHz, click **Center in view**, or drag the blue band or its edges. Alt + wheel changes width. Hold Shift to pan through the band. Keep the listening band inside one capture window and at least two FFT bins wide. Adjust **Volume** and **Squelch** to control playback and the estimated signal-to-noise threshold. Keep the tab visible for playback.

## Networking and recovery

- Before removing USB, use **Show** or **Copy key** and note the board’s address. From another PC on the same network, enter both under **Network** and select **Open stream**. Each board has its own pairing key. The page keeps it in memory only. DHCP addresses can change.
- A bare IP address or hostname uses `ws://host:81/ws`. You can also enter a trusted `ws://` or `wss://` URL without embedded credentials, a query or a fragment. The ESP accepts one WebSocket client and uses unencrypted WebSocket. Secure WebSocket requires a separate TLS endpoint. Enter only trusted destinations, protect the key and avoid Internet port forwarding.
- While capture is active, Chrome retries interrupted Wi-Fi streams with increasing delays and checks the receiver ID before continuing. If the board’s address or key changes, reopen **Network** and pair again. **Close stream** closes the browser connection. **Disconnect** takes the board offline while keeping its saved network. It stays offline until a connection request or the next automatic startup.
- **Refresh** reads device status. **Health** and **Last reset**, when available, open read-only HTTP diagnostics on port 80. The latter reports the previous reset reason. To restart, use **Restart ESP** over USB.
- **Forget network** erases the Wi-Fi settings and keeps the pairing key and PLL trim. **Factory reset** also clears PLL calibration, replaces the pairing key and restarts the board. These commands, setup and key retrieval require USB. The board stores settings and the key in unencrypted flash. It never returns the router password.
- If USB drops packets, increase **USB delay (µs)** from 1,500 to 3,000 and click **Apply**. This temporary setting accepts 0–5,000 µs between transmission blocks and resets on reboot. The default uses 64-byte blocks. Check that the USB bridge supports the fixed serial speed.
- During Wi-Fi capture, the receiver returns to the access point’s channel and checks the radio state before transferring data. Joining a network can briefly interrupt USB acquisition. If the router is unavailable, use **Disconnect** over USB to work offline.

## Diagnostics and compatibility

**Sampled time per window** estimates the fraction of elapsed time covered by valid snapshots, using the received frame rate and the nominal burst duration. The spectrum CSV keeps its four original columns by default. Enable the extended CSV option in Diagnostics to append the latest unsmoothed capture, detector, gain and sequence.

**LIVE diagnostics** count skipped captures, malformed headers, CRC errors and long intervals between valid frames. A long interval exceeds both 250 ms and the requested interval plus 150 ms. The longest interval is measured within a run, excluding intentional stops. Chrome rejects corrupt or out-of-order frames. A generation tag lets it find the next valid header after a short USB transfer. LIVE never requests an application-level replay.

Wi-Fi uses a direct TCP WebSocket between this file and the board. No UDP, local server, extension or relay is required. TCP delivers bytes in order and can stall when a packet is lost. During LIVE the firmware asks lwIP to retransmit the oldest unacknowledged segment after 65, 175 and 365 ms without ACK progress. The probe counter counts accepted requests. The ESP skips these probes during TCP fast recovery and timeout recovery. If bytes are queued locally with none in flight, the board gives lwIP up to eight chances to send them. The implementation uses the ESP8266 core 3.1.2 lwIP private API. Check compatibility before changing the core.

Peak TCP wait is the longest observed period with pending output and no ACK progress on the board since boot. It can include processing on the ESP. Compare it with the interval between valid frames in Chrome. The latter includes acquisition, Wi-Fi, browser scheduling and decoding. Neither counter alone identifies the cause of a delay.

**Accessory GPIO** is under Network → Maintenance with USB open. GPIO 4, 5, 12, 13 and 14 start in high impedance. Read pins reports the selected drive states. A high or low output can remain active when closing USB. Use High-Z to release it before disconnecting. Only use compatible 3.3 V accessory inputs.

**Diagnostics and measurement limits** shows timing, CRC, clipping estimates, transport recovery and the latest rejected request. Duplicate or stale frames are discarded. Set **Board PLL correction · ppm** using a known reference. A positive correction raises the requested PLL frequency. The default is 0 ppm. The range is ±150 ppm in 0.1 ppm steps.

When local storage is available, Chrome keeps preferences and up to eight recent tuning settings per board ID. Click a setting to recall it. The plot split is saved separately. Moving the HTML file or changing browser profiles may affect permissions and saved preferences.

| Feature | Requirement |
|---|---|
| Standard V8 captures | The page retains the V8 `RX` protocol and whole-payload CRC. Older V8 firmware can connect over compatible Wi-Fi. USB requires the fixed 1,500,000 baud application speed. |
| Per-window CRC, timing and PLL readback | V8.1 with `RX2` support advertised by the board. Otherwise the page uses `RX`. |
| Compact zoom | V8.1 with `ZCAP` support. |
| Extended counters and read-only HTTP status | V8.1 firmware. |
| Audio, tuning gestures, display controls and reconnection | Browser features. Audio uses full I/Q from a live receiver. |
| LIVE streaming | V8.3 firmware with `live` enabled. On older Wi-Fi firmware, Chrome requests one capture at a time. |

V8.5 retains `CAP20`, `SCAN`, `RAW?`, `STAT?`, `PERF?` and `SWEEP?`. Legacy tuning commands use the 2,412–2,462 MHz range. WebSocket clients must still authenticate. The standalone V8.4 page is the intended client.

| V8.5 command | Purpose |
|---|---|
| `BOARD?` and `NET?` | Identify the firmware, baud rate and supported features. |
| `RX3 B 2048 5 2412000 1 2437000 1 2462000 1 8 RANDOM` | Three successive windows. Use one or three PLL kHz and ratio pairs, then bits and phase. DATA2 contains overall and per-window CRCs. |
| `SPEC 2048 5 2437000 1 256 MAX OFF` | A single ZDATA1 spectrum. The detector can be MEAN or MAX. This is a WebSDR snapshot command with its own framing. |
| `CAPPHASE?`, `CAPPHASE FIXED 325`, `CAPPHASE OFF`, `CAPPHASE RANDOM` | Read or change the transport default. Explicit RX3 and SPEC phase values take priority. |
| `STAT?` | Read the last window's requested phase and planned wait. lastPllKHz and lastRatio report the last window readback for the most recent successful frame. lastGain is the requested gain. freq and gain retain their legacy meanings. |
| `SWEEP?` | The total duration of the most recent three-window sweep is reported as sweepDurationUs. |
| `TRIM -12` or `TRIM CLEAR` | USB only. Store −1.2 ppm on this board or remove the calibration. |
| `GPIO?`, `GPIO 4 Z` | USB only. Read settings or set an allowed pin to Z, 0 or 1. |
| `LIVE 42 0 RX3 B 2048 5 2412000 1 2437000 1 2462000 1 10 OFF` | Start a tagged stream. Use a nonzero tag and an interval in microseconds from 0 (MAX) to 1,000,000, followed by RX3, SPEC or ZCAP. Each header starts on a new line with `@42 `. |
| `TICK 42` and `STOP 42` | Renew a 3.2 s lease or stop the stream. The page renews about every 680 ms. Status travels in the same stream roughly every five seconds. Wait for `@42 END` before changing plans. |
| `REPLAY 42` | Legacy single-request USB capture only. Resend a cached DATA2 or ZDATA1 payload once. |

## Building and flashing

To install the supplied binary in Chrome, close both receiver links and exit the demo. Click **Firmware**, select `bin/ESP8266_WebSDRv8.ino.bin`, check the detected ESP8266EX and flash size, then confirm installation. Chrome downloads the integrity-pinned Espressif esptool-js 0.8.3 module from esm.sh on the first board check. The file stays local. The installer writes at address zero without a backup or a full-chip erase. Only install a trusted image. The manual upload path below remains available.

Open [ESP8266_WebSDRv8/ESP8266_WebSDRv8.ino](ESP8266_WebSDRv8/ESP8266_WebSDRv8.ino) in Arduino IDE with all six headers in the same folder. Use ESP8266 Arduino core 3.1.2, Generic ESP8266 Module, a 26 MHz crystal, 160 MHz CPU, DOUT, 4 MB flash with a 1 MB filesystem, NodeMCU reset, lwIP v2 Higher Bandwidth with features (MSS 1,460) and the default MMU settings. No external libraries are required.

```text
arduino-cli compile --fqbn esp8266:esp8266:generic:xtal=160,FlashMode=dout,eesz=4M1M,ResetMethod=nodemcu,ip=hb2f --build-path build ESP8266_WebSDRv8
```

Check the linker map after each build. Both `iqStorage` and `_data_start` must start at `0x3FFE8000`, and `_bss_start` must be at or above `0x3FFEA040`. The driver checks this layout at runtime. The radio registers are specific to this hardware and SDK.

Close the browser’s USB connection before uploading. Use the standard ESP8266 ROM startup sequence and flash at 1,500,000 baud once the loader starts. Reopen USB in Chrome after the board restarts. The V8.5 application always runs its UART at 1,500,000 baud, 8N1.

This release builds on V6 NOCOPY, V7 Wi-Fi V4 and the CartoRF experiments. The repository’s GPL applies, with the WebSocket adaptations under [LGPL 2.1 or later](COPYING.LESSER) and the MIT notice in [Radio.h](ESP8266_WebSDRv8/Radio.h). See [VALIDATION.md](VALIDATION.md) for the test scope and limitations.
