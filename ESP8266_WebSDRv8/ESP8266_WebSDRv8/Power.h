#pragma once
// PM notification handling adapted from kaboom748 ESP8266_WebSDRv7WIFISPEED
// ESP8266_WebSDR_V4.ino, Esp8266PmNull and PowerSaveControl.
// Include after Radio.h. Only the Wi-Fi STA event callbacks update the AP ID.
#include <Arduino.h>
#include <coredecls.h>
#include <ESP8266WiFi.h>
extern "C" {
#include <user_interface.h>
}

namespace P8 {
// The Wi-Fi SDK dispatches station events cooperatively during send waits.
// Never apply a retry or a previous success to a different association.
static uint32_t linkEpoch;
static uint8_t ap[6];

namespace Esp8266PmNull {
// The SDK callback reports a TX status byte. It is not independently proven
// here to mean reception/ACK by the AP. Keep AP confirmation separate.
struct Snapshot {
  uint32_t submitted;
  uint32_t completed;
  uint8_t txStatus;
  bool pending;
  bool requestedPowerSave;
  bool apPowerSaveConfirmed;
};
static volatile uint32_t submitted = 0, completed = 0;
static volatile uint8_t txStatus;
static volatile bool pending = false, requestedPowerSave = false;
static uint8_t frame[24];

static void IRAM_ATTR txDone(uint8_t status) {
  txStatus = status;
  pending = false;
  ++completed;
}

// Foreground-only; use in the isolated bench, which owns the freedom callback.
// Returns the SDK submission result, or -1001 (role), -1002 (busy),
// -1003 (addresses), -1004 (callback registration).
static int queueWithBssid(bool powerSave, const uint8_t bssid[6]) {
  if (wifi_get_opmode() != STATION_MODE ||
      wifi_station_get_connect_status() != STATION_GOT_IP) return -1001;
  if (pending) return -1002;
  uint8_t own[6];
  if (!bssid || !wifi_get_macaddr(STATION_IF, own)) return -1003;
  bool any = false;
  for (uint8_t i = 0; i < 6; ++i) any |= bssid[i] != 0;
  if (!any || (bssid[0] & 1)) return -1003;
  for (uint8_t i = 0; i < sizeof(frame); ++i) frame[i] = 0;
  frame[0] = 0x48;                       // Data / Null Function (no data).
  frame[1] = 0x01 | (powerSave ? 0x10 : 0); // ToDS, Power Management bit.
  for (uint8_t i = 0; i < 6; ++i) {
    frame[4 + i] = bssid[i];             // RA / BSSID.
    frame[10 + i] = own[i];              // TA / station MAC.
    frame[16 + i] = bssid[i];            // DA, no MSDU payload.
  }
  if (wifi_register_send_pkt_freedom_cb(txDone) != 0) return -1004;
  requestedPowerSave = powerSave;
  txStatus = 255;
  pending = true;
  const int rc = wifi_send_pkt_freedom(frame, sizeof(frame), true);
  if (rc != 0) pending = false;
  else ++submitted;
  return rc;
}

static Snapshot snapshot() {
  return { submitted, completed, txStatus, pending, requestedPowerSave, false };
}
}  // namespace Esp8266PmNull
// Foreground/CONT only. This component owns the freedom-frame callback through
// Esp8266PmNull; include/use this in the single owning translation unit, and
// do not queue freedom frames from another component or callback concurrently.
// No WebSocket, UART, Wi-Fi reconnection, allocation or RF register operations.
namespace PowerSaveControl {
constexpr uint32_t AttemptTimeoutUs = 150000u;
constexpr uint8_t MaxAttempts = 3;
constexpr uint32_t RetryBackoffUs = 10000u;

struct Stats {
  uint32_t calls, attempts, retries, txErrors, queueErrors, timeouts, failures;
  int lastQueueRc;
  uint8_t lastTxStatus;
  uint32_t lastWaitUs, lastAttempts;
  uint32_t backoffCount, backoffTotalUs;
};
namespace detail {
// Zero-initialized BSS; nothing here can precede BANK0 in initialized .data.
static Stats state;
static bool active;
static uint32_t seenCompleted;

static bool associated() {
  return wifi_get_opmode() == STATION_MODE &&
         wifi_station_get_connect_status() == STATION_GOT_IP;
}
static void accountCompletion(const Esp8266PmNull::Snapshot &value) {
  if (value.completed == seenCompleted) return;
  seenCompleted = value.completed;
  // The SDK defines zero as send success and every nonzero status as failure.
  // Account late completions too, without counting the same callback twice.
  if (value.txStatus != 0) ++state.txErrors;
}
static Esp8266PmNull::Snapshot waitForCompletion(uint32_t previousCompleted) {
  const uint32_t start = micros();
  auto value = Esp8266PmNull::snapshot();
  while ((value.pending || value.completed == previousCompleted) &&
         uint32_t(micros() - start) < AttemptTimeoutUs) {
    yield();
    value = Esp8266PmNull::snapshot();
  }
  accountCompletion(value);
  return value;
}
}  // namespace detail

static inline const Stats &stats() { return detail::state; }

// Returns true only after a completed status-zero TX and an associated STA.
// A status failure may mean a missed ACK although the AP received the NULL;
// repeating the same PM value is safe and does not repeat captured payloads.
//
// Retries are permitted only after callback completion, or after a queue error
// with pending=false. A timeout NEVER clears pending or reuses the 24-byte
// frame. A later call first waits up to 150ms for that outstanding callback.
// There are at most 3 actual queue attempts per call (up to 450ms of TX waits),
// plus at most 20ms backoff between completed nonzero TX-status attempts and
// at most 150ms to recover an outstanding previous call: 620ms of programmed
// waits in total. lastWaitUs covers the full call; scheduling can extend wall
// time. lastAttempts counts actual queue calls, including rejections.
static bool send(bool powerSave, const uint8_t bssid[6], const uint32_t epoch) {
  auto &state = detail::state;
  if (detail::active) {
    // Re-entry is a programming error; never steal the outer call's frame.
    ++state.failures;
    return false;
  }
  ++state.calls;
  state.lastQueueRc = 0;
  state.lastTxStatus = 255;
  state.lastWaitUs = 0;
  state.lastAttempts = 0;
  const uint32_t started = micros();
  detail::active = true;
  const auto finish = [&](bool ok) {
    state.lastWaitUs = uint32_t(micros() - started);
    if (!ok) ++state.failures;
    detail::active = false;
    return ok;
  };
  if (!can_yield()) {
    state.lastQueueRc = -1005;  // Local invalid execution context.
    return finish(false);
  }
  auto outstanding = Esp8266PmNull::snapshot();
  detail::accountCompletion(outstanding);
  if (outstanding.pending) {
    const uint32_t previous = outstanding.completed;
    outstanding = detail::waitForCompletion(previous);
    state.lastTxStatus = outstanding.txStatus;
    if (outstanding.pending || outstanding.completed == previous) {
      ++state.timeouts;
      state.lastQueueRc = -1002;  // Existing frame still owned by the SDK.
      return finish(false);
    }
  }

  for (uint8_t attempt = 0; attempt < MaxAttempts; ++attempt) {
    if (epoch != linkEpoch || !detail::associated()) {
      state.lastQueueRc = -1001;
      return finish(false);
    }
    const auto before = Esp8266PmNull::snapshot();
    if (before.pending) {
      // No concurrent producer is allowed. Fail closed if ownership changed.
      state.lastQueueRc = -1002;
      return finish(false);
    }
    if (attempt) ++state.retries;
    ++state.attempts;
    ++state.lastAttempts;
    state.lastTxStatus = 255;
    const int queued = Esp8266PmNull::queueWithBssid(powerSave, bssid);
    state.lastQueueRc = queued;
    if (queued != 0) {
      ++state.queueErrors;
      const auto after = Esp8266PmNull::snapshot();
      detail::accountCompletion(after);
      if (after.pending || attempt + 1u == MaxAttempts) return finish(false);
      yield();
      continue;
    }
    const auto after = detail::waitForCompletion(before.completed);
    state.lastTxStatus = after.txStatus;
    if (after.pending || after.completed == before.completed) {
      ++state.timeouts;
      return finish(false);  // Preserve SDK ownership, no timeout retry.
    }
    if (epoch != linkEpoch || !detail::associated()) return finish(false);
    if (after.txStatus == 0) return finish(true);
    if (attempt + 1u == MaxAttempts) return finish(false);
    // Completion released the SDK's ownership and pending is already false.
    // Back off only here; never retry a timeout, add attempts, delay success,
    // or reuse a still-pending frame. The loop rechecks ownership afterwards.
    const uint32_t backoffStarted = micros();
    ++state.backoffCount;
    delay(RetryBackoffUs / 1000u);
    state.backoffTotalUs += uint32_t(micros() - backoffStarted);
  }
  return finish(false);
}
}  // namespace PowerSaveControl

enum class Phase : uint8_t { Idle, Entering, Away, Leaving, Recover };
static Phase phase;
static uint32_t nextRetryMs;
static const char *why;
static bool known;

static inline const char *error() {
  return R8::fault() ? "radio_fault" : (why ? why : "busy");
}

static inline void disconnected() {
  ++linkEpoch;
  known = false;
  phase = Phase::Idle;
  why = "disconnected";
  // An outstanding frame stays SDK-owned until its own callback completes.
}

static inline void connected(const uint8_t bssid[6]) {
  ++linkEpoch;
  phase = Phase::Idle;
  known = false;
  if (!bssid || (bssid[0] & 1u)) return;
  memcpy(ap, bssid, sizeof(ap));
  for (uint8_t b : ap) if (b) known = true;
  why = known ? nullptr : "missing_ap";
}

static inline bool associated() {
  return known && PowerSaveControl::detail::associated();
}

static inline bool ready() {
  return phase == Phase::Idle && associated() && !R8::fault()
         && !Esp8266PmNull::snapshot().pending;
}

// Call only after R8::end() verified restoration. A failed PM1 can also
// require PM0, even if the application never borrowed the radio.
static inline bool resume() {
  if (R8::fault() || !associated() ||
      (phase != Phase::Away && phase != Phase::Recover)) return false;
  const uint32_t epoch = linkEpoch;
  phase = Phase::Leaving;
  const bool sent = PowerSaveControl::send(false, ap, epoch);
  if (epoch != linkEpoch) return false;
  if (sent && associated()) {
    phase = Phase::Idle;
    why = nullptr;
    return true;
  }
  phase = Phase::Recover;
  nextRetryMs = millis() + 500u;
  why = "recovering";
  return false;
}

static inline bool sleepForCapture() {
  if (!ready()) {
    why = phase == Phase::Recover ? "recovering" :
          !known ? "missing_ap" : "busy";
    return false;
  }
  const uint32_t epoch = linkEpoch;
  phase = Phase::Entering;
  const bool sent = PowerSaveControl::send(true, ap, epoch);
  if (epoch != linkEpoch) return false;
  phase = Phase::Away;
  if (sent && associated()) {
    why = nullptr;
    return true;
  }
  if (resume()) why = "busy";
  return false;
}

static inline void poll() {
  if (phase == Phase::Recover && int32_t(millis() - nextRetryMs) >= 0
      && associated() && !R8::fault()) resume();
}
} // namespace P8
