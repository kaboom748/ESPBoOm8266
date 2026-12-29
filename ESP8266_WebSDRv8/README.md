<img width="1888" height="903" alt="11111" src="https://github.com/user-attachments/assets/3f176800-7c3b-4f48-bb88-2fce60c06dd8" />
<img width="842" height="740" alt="22222" src="https://github.com/user-attachments/assets/86e7171f-0add-4fb7-8e84-bf622718a5d8" />

# ESPBoOm8266 · WebSDR V8.5

Use an **ESP8266EX as a receive-only spectrum viewer**. The board captures short bursts of complex I/Q samples. A standalone HTML file in desktop Chrome draws the spectrum and waterfall, combines three overlapping windows and exports the data.

**[Viewer](WebSDR-V8.5.html) · [D1 mini firmware](ESP8266_WebSDRv8/build/esp8266.esp8266.d1_mini/ESP8266_WebSDRv8.ino.bin) · [Arduino sketch](ESP8266_WebSDRv8/ESP8266_WebSDRv8.ino) · [Bench results](#bench-results) · [Build from source](#build-from-source)**

| Connection | Best for | How it works |
|---|---|---|
| USB | First setup, offline use and maintenance | Web Serial at **1,500,000 baud, 8N1** |
| Wi-Fi | Faster LIVE acquisition | One direct TCP WebSocket on port 81 |
| Local demo | Trying the interface without a board | Simulated I/Q generated in Chrome |

The ESP does not host the viewer. Open the downloaded HTML file on your computer. Normal operation needs no server, browser extension, relay or Internet connection. The optional browser installer downloads a flashing module on first use.

> [!IMPORTANT]
> The receiver takes snapshots. At 40 MS/s a 2,048-pair BANK0 capture lasts **51.2 µs**. There are gaps between captures, including in LIVE mode. The three panorama windows are acquired in sequence. Brief transmissions can be missed, and displayed power is relative **dBFS**.

## Quick start

1. Download [WebSDR-V8.5.html](WebSDR-V8.5.html) with GitHub’s **Download raw file** button. Open the saved file in desktop Chrome. Select **Local demo** to explore the viewer, then **Exit demo** before connecting hardware.
2. If the board is already running WebSDR V8.5, skip installation. Otherwise [install the firmware](#install-the-firmware) or [build it from source](#build-from-source).
3. Connect the board with a USB data cable. Close any serial monitor using that port. Click **Open USB** and select your ESP8266. The spectrum should start updating without a router.
4. Choose **Single** to examine one window or **Panorama** to combine three. Use **Pause** to inspect a capture and **Resume** to continue.
5. For Wi-Fi streaming, follow the [network setup](#set-up-wi-fi) below. USB can stay connected for administration.

## Install the firmware

The prebuilt image targets a **D1 mini with an ESP8266EX, a 26 MHz crystal and 4 MB flash**. Check your board before writing. See [build profiles](#build-profiles) if you use another module or want to reproduce the bench configuration.

1. Download [ESP8266_WebSDRv8.ino.bin](ESP8266_WebSDRv8/build/esp8266.esp8266.d1_mini/ESP8266_WebSDRv8.ino.bin). Only the `.bin` goes on the board. The `.elf` and `.map` files are build artifacts.
2. In the viewer, close USB and Wi-Fi streaming, exit the demo, then click **Firmware**. Select the downloaded `.bin`.
3. Click **Check board over USB**. Chrome loads Espressif esptool-js 0.8.3 from esm.sh and checks the module’s integrity. The firmware file stays on your computer.
4. Check the detected chip and flash size. Confirm installation only if they match. The installer writes at address `0x000000` without a backup or a full-chip erase. Settings can change.
5. Keep USB connected through verification. After the board restarts, close the installer and click **Open USB**.

The ESP8266 ROM loader synchronizes at 115,200 baud, then the installer switches to 1,500,000 baud. The running WebSDR application always uses **1,500,000 baud**. USB delay changes the time between blocks while the serial speed stays fixed.

## Set up Wi-Fi

1. With USB open, click **Network**. Opening this panel pauses capture.
2. Use **Scan for networks** or enter the SSID manually. Choose a 2.4 GHz access point on channel **1–11**. A saved or connected network can be absent from a scan. The viewer labels those entries separately.
3. Enter the password, or explicitly select **Open network without a password**. Leaving the password blank keeps an existing password only for the same saved SSID.
4. Choose **Automatic IP address (DHCP)** or enter a static IP, gateway, mask and DNS server. Enable **Connect automatically at startup** if desired.
5. Click **Save and connect**. **Save to board** alone stores settings for later. The viewer reads back the saved fields. Association with the access point checks the password.
6. After an IP address appears, click **Open stream** and close the panel. Use the **USB / Wi-Fi** selector to switch the acquisition link.

To reconnect without USB, first use **Show** or **Copy key** while connected by USB and record the receiver address. Enter both in **Network** on the same local network. The page keeps the pairing key in memory. A DHCP address may change.

| Action | Effect |
|---|---|
| **Close stream** | Closes the browser’s Wi-Fi stream. USB takes over if available. The board stays associated. |
| **Disconnect** | Disconnects the radio from the access point and keeps the saved profile. |
| **Connect** / **Reconnect** | Uses the saved profile. Save any edits first. |
| **Forget network** | Removes the network settings and password. Preserves the pairing key and PLL trim. |
| **Restart ESP** | Reboots the board. Reopen USB after startup. |
| **Factory reset** | Clears network settings and PLL trim, replaces the pairing key and restarts the board. |

Use a trusted local network. A bare address opens `ws://host:81/ws`. The board accepts one WebSocket client and transmits unencrypted data. Keep the pairing key private and avoid port forwarding. Configuration and key retrieval require USB.

## Acquisition and tuning

| I/Q source | Nominal rate within a burst | Full I/Q format | Bytes per 2,048 pairs |
|---|---:|---|---:|
| BANK0 | 40 MS/s | Signed 10-bit A and B, packed as CAP20, A − jB | 5,120 |
| BANK0 · 8-bit | 40 MS/s | Upper eight bits of each signed 10-bit component, A − jB | 4,096 |
| Estimator | 1.6 MS/s | Sums reduced to signed 8-bit values, I + jQ | 4,096 |

Chrome normally computes the FFT from full I/Q. **Compact** and **ESP · SPEC** can reduce transfer volume by computing a spectrum on the ESP. The CPU runs at 160 MHz. This version supports 40 MS/s BANK0 and 1.6 MS/s Estimator bursts.

- **Panorama** combines three successive captures. The default BANK0 centers are 2,412, 2,437 and 2,462 MHz. Each nominal 40 MHz window overlaps its neighbor by 15 MHz, giving a 2,392–2,482 MHz display. Estimator defaults to 2,436, 2,437 and 2,438 MHz. These snapshots have gaps and do not form one phase-coherent recording.
- **Center** shifts the group together. For example, enter **2010** and press Enter with the default BANK0 spacing. The three centers become 1,985, 2,010 and 2,035 MHz. At zero ppm, Auto requests 2,382, 2,412 and 2,442 MHz from the PLL at 5/6. Use − and + to step the group, or edit each center independently. Keep centers in ascending order with adjacent windows overlapping. **Default** restores the source’s centers and ratios.
- **Single** uses the selected **Active window**. **Zero IF** centers the local oscillator on the tuned frequency. **Offset LO** moves it by one eighth of the nominal window, 5 MHz for BANK0 or 200 kHz for Estimator, to separate the signal from DC. The tuning note shows the actual request. **Tune to 2442 MHz** is a shortcut.
- **Auto** selects 5/6 below 2,300 MHz and 1/1 at or above it. You can override each window’s ratio. The tuning step is 1 kHz. The firmware accepts PLL requests from 2,050 to 3,200 MHz. Individual boards can reject settings within that interval. A failed window cancels the panorama. Adjust the setting and resume if paused. Verify reception against a known signal.
- **Presets** provides 104 searchable references. Choose the panorama center to move all three windows together, an individual window, or the active Single window. Band midpoints are tuning aids. Identifying a network or decoding its traffic is outside the scope of the viewer.
- **FFT size** and **Samples** support 256, 512, 1,024 and 2,048. **Match FFT** uses one block per window. The FFT length determines bin spacing. A 2,048-pair BANK0 burst spans 51.2 µs at 40 MS/s. The same sample count spans 1.28 ms with the Estimator.

<details>
<summary>Detector, gain, precision, phase and capture rate</summary>

- **Detector** combines FFT blocks within each capture. **Mean** averages linear power and tapers overlapping windows. **Maximum** keeps the strongest result at each frequency, including overlaps. **Max + 50%** adds half-block steps inside the capture in Chrome. Try 2,048 samples with FFT 256 for short bursts. The maximum generally raises the displayed noise floor. All three settings use just one FFT per window when samples equal FFT size.
- **Format and capture timing** selects 10-bit or 8-bit BANK0 I/Q. The smaller format trades two low bits for 20% less data. Estimator always uses its own 8-bit format. **Fixed** requests an offset of 0–999 µs within each millisecond of the board clock. **Random** varies it across windows to reduce repeated alignment with periodic signals. **Off** adds no phase wait. Each board has an independent clock. This is a software trigger target without a measured ADC timestamp.
- **Auto** next to RF gain uses full I/Q in Chrome. It checks the largest component across all windows, drops gain promptly near clipping and raises gain only after several quiet captures. The averaged trace and peak hold restart after a gain change. Historical waterfall rows keep their captured gain. Use manual gain for comparative measurements.
- **ESP · SPEC** requests a full spectrum from a single BANK0 snapshot with DC removal and the Mean or Maximum detector. Turn off Fill DC bins, WFM audio and automatic gain. The transmitted spectrum has 0.625 dB steps. The 8-bit I/Q selector affects raw transfers only. Unsupported combinations use Chrome with a message. Select Chrome for I/Q exports. All modes use snapshots separated by gaps.
- **RF gain** ranges from 0 to 29. **Capture limit** sets a ceiling of 1–60 captures per second. **MAX** lets the receiver start again as soon as the radio and output link are ready. The default LIVE mode needs one start command for the entire run. The ESP sends successive snapshots. Chrome processes the newest complete one if it falls behind.

</details>

## Spectrum and waterfall

- Scroll or use **+** and **−** to zoom. Drag to pan. Double-click or choose **Full** to restore the full view. With a plot focused, use + and − to zoom, Left and Right to pan, Home for the full view and Escape to unpin the marker. Drag the divider to resize the plots or use Up and Down with the divider focused. Double-click the divider or press Home to restore the default split.
- Click to pin a marker in Panorama. In Single, **Click action** chooses **Tune** or **Marker**. Shift-click performs the other action. Drag past a plot edge to retune in Single. **Unpin** releases the marker.
- **Averaging** smooths the trace across captures using linear power. **Peak hold** retains maxima. The waterfall shows individual captures. **Clear** resets the traces and waterfall. In **Manual** contrast, use **Floor** and **Range** for display scaling. Levels are relative to digital full scale (dBFS), without absolute dBm calibration.
- **Remove DC** subtracts the component means. **Fill DC bins** estimates the three central bins from neighboring power values for display. **AP band** marks a nominal 20 MHz guide around the connected access point’s channel.
- **Zoom data** defaults to **Full I/Q**. For **Compact**, select Chrome, Single, BANK0, 10-bit, Mean, FFT ≥ 512, manual gain, phase off and DC removal on. Disable DC fill and audio, then zoom in. The ESP sends the visible bins with a small margin at 0.625 dB per step. The page falls back to full I/Q when the board lacks this feature or declines the preview. Zoom does not increase spectral resolution.
- **PNG** saves the visible plots. **Spectrum CSV** exports available spectrum bins. **I/Q CSV** exports decoded pairs with tuning metadata. **Raw I/Q** saves the packed payload in window order. The two I/Q exports require a full I/Q capture.

**Latest peak** is the strongest bin in the current capture. Under **Diagnostics and measurement limits**, check how often the strongest bin fell within one bin of that peak over the last 12 captures. A persistent spur can also repeat. Retune slightly and compare the same absolute frequency before identifying a signal.

### WFM audio

Start a live capture and choose **Enable audio** under **WFM audio**. Chrome plays slowed mono fragments from individual I/Q bursts with gaps between them. Audio requires full I/Q and is unavailable in the demo.

Set the center and width in MHz, click **Center in view**, or drag the blue band or its edges. Alt + wheel changes width. Hold Shift to pan through the band. Keep the listening band inside one capture window and at least two FFT bins wide. Adjust **Volume** and **Squelch** to control playback and the estimated signal-to-noise threshold. Keep the tab visible for playback.

## Frequency calibration

There are two independent corrections. **Use board calibration** changes PLL tuning in ppm. **ESP8266 compensation** changes displayed BANK0 levels in dB.

In **Diagnostics and measurement limits**, check **Applied** to see the active trim. A board with a valid stored trim uses it by default. A remembered manual override can take precedence. To run uncorrected, uncheck **Use board calibration** and set **Manual PLL correction** to zero. The viewer remembers the selection per board.

1. Start at zero correction and measure a stable reference on both sides of the center. Reject weak, ambiguous or clipped captures.
2. Estimate `ppm = 1,000,000 × (indicated frequency − reference frequency) / nominal center` using the same units throughout. A positive value raises the requested PLL frequency.
3. Enter the result under **Manual PLL correction**. Verify it with different tone offsets. Each board needs its own measurement.
4. Optionally store the verified value on the receiver over USB. Stop acquisition and close the viewer’s USB connection before opening a separate serial terminal at 1,500,000 baud. Send one command per line.

| USB command | Effect |
|---|---|
| `TRIM 15` | Store +1.5 ppm |
| `TRIM -15` | Store −1.5 ppm |
| `TRIM CLEAR` | Remove the stored trim |
| `NET?` | Inspect `calPpm10`. A null or missing value means no valid board trim is available. |

The permitted range is ±150.0 ppm in 0.1 ppm steps. Close the terminal, reconnect the viewer and check **Applied**. The calibration is stored separately from the Wi-Fi profile.

For custom clients, compute `PLL_kHz = round(target_kHz × multiplier × (1 + ppm / 1,000,000))` once. Use a multiplier of 1 for direct tuning or 6/5 for the 5/6 mixer setting. DATA2 reports the PLL divider readback. This checks the programmed divider. It cannot measure oscillator drift or confirm that an RF signal was received.

### BANK0 amplitude compensation

Select **Display → ESP8266 compensation** to adjust the relative levels in BANK0. The option starts off. While paused, switch it on and off to compare the exact same samples, spectrum, peak hold and waterfall. The cursor reports the change at a bin. Auto contrast uses the original measurements so switching views keeps the color scale stable. With local storage, Chrome remembers the switch for each receiver. All receivers use the same curve.

The correction is a function of distance from the local oscillator of **each** 40 MHz window. Chrome applies it in linear power before interpolating and combining the windows. This works with 8-bit or 10-bit BANK0, the Chrome FFT, ESP · SPEC and Compact. Estimator uses a different signal path, so the switch is disabled there and restored on return to BANK0.

| Absolute offset in MHz | 0 to 8.35 | 9.65 | 10.35 | 11.65 to 12.35 | 15.50 to 20 |
|---|---:|---:|---:|---:|---:|
| Added level in dB | 0 | 4.3 | 9 | 12 | 0 |

Between these points the gain changes linearly in dB. The outer taper avoids applying a large boost where the reference nearly disappeared in noise. Noise also rises in the boosted region. Near an edge, retune the signal closer to the center and compare both views. The feature cannot recover lost signals, correct crystal error or calibrate absolute power. Use **Manual PLL correction · ppm** separately with a trusted frequency reference.

On-screen levels and spectrum exports follow the switch. Corrected PNG and CSV filenames include `ESP8266-compensated`. The extended spectrum CSV also includes the uncorrected trace and the effective change in dB. Frequency coordinates, receiver gain, raw I/Q, I/Q CSV, audio and sampling rate are unchanged.

The shared curve was estimated on two ESP8266EX boards near 2.412 GHz at gain 9 and a 1/1 ratio. Use at other gains, frequencies or ratios is experimental.

## Bench results

The following observations come from **two ESP8266EX boards** running the source-built DOUT configuration described below. A HackRF Pro in a closed RF enclosure provided a relative frequency reference. Its clock was not independently calibrated. These figures describe the tested units and conditions.

| Center | Observation |
|---|---|
| 1,800 MHz | Both boards rejected the requested PLL setting at 5/6. |
| 1,955 MHz | The Estimator passed all eight tone checks. BANK0 passed the four checks at the higher reference level. The other four were inconclusive. |
| 2,010 MHz | Both boards received the reference at 5/6. |
| 2,400 MHz | All eight verification measurements passed. The largest interpolated error was 103 Hz relative to the HackRF. |
| 2,900 MHz | No tone measurement passed the screening criteria. |

Across **21 center frequencies**, 137 of 182 tone observations passed and 45 were inconclusive. Eight PLL refusals and one failed control CRC prevented additional comparisons. Extra checks concentrated on difficult settings. These counts do not establish continuous coverage between test points.

At 2,048 points, bin spacing is **19,531.25 Hz for BANK0** and **781.25 Hz for the Estimator**. Interpolation can locate an isolated tone more precisely than one bin. It does not improve separation of adjacent signals. In the final live Estimator check at 2,010 and 2,400 MHz, the strongest bin fell within one bin of the reference in 77 of 80 observations.

### Wi-Fi LIVE

Both receivers streamed 10-bit, three-window panoramas concurrently for 120 seconds.

| Receiver | Panoramas | Panoramas/s | Intervals over 250 ms | Longest interval |
|---|---:|---:|---:|---:|
| A | 2,729 | 22.74 | 14 | 356 ms |
| B | 2,719 | 22.65 | 9 | 386 ms |

No CRC errors or spontaneous disconnections occurred during this interval. Both streams recovered after a deliberate WebSocket closure. These short runs do not guarantee continuous acquisition or long-term stability.

## Troubleshooting

| Symptom | What to check |
|---|---|
| USB port unavailable | Close other serial applications. Use a data cable and a USB bridge that supports 1,500,000 baud. |
| Incomplete USB frames or CRC errors | Increase **Network → USB delay (µs)** from 1,500 to 3,000 and click **Apply**. The setting resets after reboot. |
| Wi-Fi connects but acquisition is unavailable | Verify that the AP uses channels 1–11. Close the Network panel to resume capture. |
| Error 201, 202, 203 or 204 | Check SSID and coverage for 201, credentials and security for 202, association limits for 203 and handshake timing for 204. A transient failure can clear on retry. |
| Wi-Fi stream interrupted | Chrome retries while capture is active. Check the receiver address, key and network status. **Health** and **Last reset** open read-only diagnostics on port 80. |
| A window rejects the requested frequency | Try **Single**, adjust the center or ratio, and resume. A failed window cancels the entire panorama. |
| Waterfall brightness changes | Select **Manual** contrast and set **Floor** and **Range**. Keep RF gain fixed to compare levels. |
| Uncertain or missing peaks | Inspect clipping, bin spacing, peak repeatability, sampled time and the longest frame interval. Check a known reference at a second tuning. |

<details>
<summary>LIVE timing, TCP recovery, GPIO and stored preferences</summary>

**Sampled time per window** estimates the fraction of elapsed time covered by valid snapshots, using the received frame rate and the nominal burst duration. The spectrum CSV keeps its four original columns by default. Enable the extended CSV option in Diagnostics to append the latest unsmoothed capture, detector, gain and sequence.

**LIVE diagnostics** count skipped captures, malformed headers, CRC errors and long intervals between valid frames. A long interval exceeds both 250 ms and the requested interval plus 150 ms. The longest interval is measured within a run, excluding intentional stops. Chrome rejects corrupt or out-of-order frames. A generation tag lets it find the next valid header after a short USB transfer. LIVE never requests an application-level replay.

Wi-Fi uses a direct TCP WebSocket between this file and the board. No UDP, local server, extension or relay is required. TCP delivers bytes in order and can stall when a packet is lost. During LIVE the firmware asks lwIP to retransmit the oldest unacknowledged segment after 65, 175 and 365 ms without ACK progress. The probe counter counts accepted requests. The ESP skips these probes during TCP fast recovery and timeout recovery. If bytes are queued locally with none in flight, the board gives lwIP up to eight chances to send them. The implementation uses the ESP8266 core 3.1.2 lwIP private API. Check compatibility before changing the core.

Peak TCP wait is the longest observed period with pending output and no ACK progress on the board since boot. It can include processing on the ESP. Compare it with the interval between valid frames in Chrome. The latter includes acquisition, Wi-Fi, browser scheduling and decoding. Neither counter alone identifies the cause of a delay.

**Accessory GPIO** is under Network → Maintenance with USB open. GPIO 4, 5, 12, 13 and 14 start in high impedance. Read pins reports the selected drive states. A high or low output can remain active when closing USB. Use High-Z to release it before disconnecting. Only use compatible 3.3 V accessory inputs.

When local storage is available, Chrome keeps preferences and up to eight recent tuning settings per board ID. Click a setting to recall it. The plot split is saved separately. Moving the HTML file or changing browser profiles may affect permissions and saved preferences.

</details>

## Protocol reference

The standalone V8.5 viewer uses capabilities advertised by the receiver. V8.3 firmware supports LIVE with manual PLL correction. Stored board trim and separate active and saved network reporting require V8.5. Legacy commands include `CAP20`, `SCAN`, `RAW?`, `STAT?`, `PERF?` and `SWEEP?`. Legacy tuning commands use 2,412–2,462 MHz.

<details>
<summary>Capture commands and status fields</summary>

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

</details>

## Build from source

Open [ESP8266_WebSDRv8.ino](ESP8266_WebSDRv8/ESP8266_WebSDRv8.ino) in Arduino IDE. Keep all six headers beside it in the inner `ESP8266_WebSDRv8` folder. Use ESP8266 Arduino core **3.1.2**, a **26 MHz** crystal, **160 MHz CPU**, **4 MB flash** and default MMU settings.

### Build profiles

| Setting | D1 mini binary in this folder | Source build used for the bench |
|---|---|---|
| Board profile | D1 mini | Generic ESP8266 Module |
| Flash mode | DIO | DOUT |
| Flash / filesystem | 4 MB / 2 MB | 4 MB / 1 MB |
| lwIP TCP MSS | 536 bytes | 1,460 bytes, Higher Bandwidth with features |
| Image size | 347,072 bytes | 347,088 bytes |

The two builds use the same V8.5 application sources. The published D1 mini binary passed the viewer’s offline image checks. The RF and throughput tests above used the DOUT build. To reproduce those settings, run the following from this README’s directory.

```sh
arduino-cli compile --fqbn esp8266:esp8266:generic:xtal=160,FlashMode=dout,eesz=4M1M,ResetMethod=nodemcu,ip=hb2f --build-path build ESP8266_WebSDRv8
```

Check the linker map after each build. Both `iqStorage` and `_data_start` must start at `0x3FFE8000`, and `_bss_start` must be at or above `0x3FFEA040`. The driver checks this layout at runtime. The radio registers are specific to this hardware and SDK.

Published D1 mini image SHA-256

```text
90d7ac6cf78b6e929e3cc85ff3bfef67881045492c5e3a7cdd25f2cd760c7209
```

## Credits and licenses

ESPBoOm8266 builds on earlier V6, V7 and CartoRF work and credits [ESPARGOS / ESP-WebSDR](https://github.com/ESPARGOS/esp-web-sdr). See the [repository license](../LICENSE). [Radio.h](ESP8266_WebSDRv8/Radio.h) includes the MIT notice for work adapted from SP8ESA. [Socket.h](ESP8266_WebSDRv8/Socket.h) includes attribution for the WebSocket code adapted from Links2004/arduinoWebSockets under LGPL-2.1-or-later.
