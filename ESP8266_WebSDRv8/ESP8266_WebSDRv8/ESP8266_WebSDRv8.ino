// SPDX-License-Identifier: GPL-3.0-or-later
// ESPBoOm8266 WebSDR V8.5 | ESP8266 Arduino 3.1.2, 4M/1M, CPU 160 MHz, lwIP hb2f.
// All non-zero .data MUST follow the capture bank declared by Radio.h.
#include <Arduino.h>
#include <ESP8266WiFi.h>
extern "C" {
#include <user_interface.h>
}
#include "Radio.h"
#include "Power.h"
#include "Socket.h"
#include "Settings.h"
#include "Zoom.h"
#include "Controller.h"

void setup() { V8::start(); }
void loop() { V8::poll(); }
