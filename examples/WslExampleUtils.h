// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <Arduino.h>

// ESP32 USB-CDC Serial blocks when no host terminal is open unless TX timeout is 0.
inline void beginUsbSerialNonBlocking(uint32_t baud = 115200) {
  Serial.begin(baud);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);
#endif
}
