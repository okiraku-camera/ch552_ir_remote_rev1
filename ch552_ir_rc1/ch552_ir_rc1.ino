/*
 * CH552 IR remote controller
 *
 * Copyright (c) 2026 Takeshi Higasa
 * SPDX-License-Identifier: MIT
 *
 * Pin assignment is based on ch552_remocon_1.kicad_sch:
 *   IR_OUT  P1.7  (CH552 pin 5, Q1 base)
 *   SW10    P3.2  (CH552 pin 1)
 *   SW11    P1.5  (CH552 pin 3)
 *   SW12    P1.6  (CH552 pin 4)
 *   SW13    P1.1  (CH552 pin 9)  absence
 *   SW14    P3.1  (CH552 pin 7)
 * 
 * Nov. 22. 2026, T.higasa  
 */

#include <Arduino.h>

#ifndef CH552
#error "This sketch must be built with the CH55xduino core."
#endif

#ifndef F_CPU
#error "F_CPU must be provided by the CH55xduino board configuration."
#endif
// P1_x/P3_x are CH552 bit-addressable SFR names and are used for direct
// register access. The *_PIN values are CH55xduino Arduino pin numbers and
// must be used with pinMode(), digitalRead(), and digitalWrite().
#define IR_OUT P1_7
#define VSRC P3_3
#define SW_STATE P1_4
#define LED_INDICATOR P3_0
#define UNCONNECTED_IO P3_4

#define IR_OUT_PIN 17
#define VSRC_PIN 33
#define SW_STATE_PIN 14
#define LED_INDICATOR_PIN 30
#define UNCONNECTED_IO_PIN 34

#define KEY_SW10 32
#define KEY_SW11 15
#define KEY_SW12 16
#define KEY_SW13 11
#define KEY_SW14 31

#define KEY_COUNT 5
#define KEY_DEBOUNCE_SAMPLES 5
#define KEY_DEBOUNCE_INTERVAL_MS 5
#define KEY_RELEASE_DELAY_MS 20
#define KEY_RELEASE_POLL_INTERVAL_MS 5
#define KEY_RELEASE_MAX_POLLS 100

// Select "Default CDC" in the CH55xduino USB settings.
// The CH55xduino core exposes the USB CDC interface as USBSerial_*().

// delayMicroseconds() and micros() in CH55xduino use F_CPU internally, so
// protocol timing remains constant when the board clock is changed.
// The original AVR implementation uses NEC timing and a 38 kHz carrier.
#define IR_UNIT_US 560

// The delay values compensate for the GPIO switching overhead at each CPU
// clock. The LOW interval is extended slightly to target approximately 38 kHz.
#if F_CPU == 24000000L
#define IR_CARRIER_HIGH_US 6
#define IR_CARRIER_LOW_US 20
#elif F_CPU == 16000000L
#define IR_CARRIER_HIGH_US 4
#define IR_CARRIER_LOW_US 22
#elif F_CPU == 12000000L
#define IR_CARRIER_HIGH_US 5
#define IR_CARRIER_LOW_US 21
#else
#error "Set F_CPU to 24000000L, 16000000L or 12000000L for IR carrier timing."
#endif

static const uint8_t key_pins[KEY_COUNT] = {
  KEY_SW10, KEY_SW11, KEY_SW12, KEY_SW13, KEY_SW14
};

// Commands: weak, medium, strong, no IR command, stop.
static const uint8_t command_data[KEY_COUNT] = {
  0xc1, 0xa1, 0x81, 0x00, 0x0d
};

static const uint8_t switch_numbers[KEY_COUNT] = {
  10, 11, 12, 13, 14
};

static bool usb_enabled = false;

static void enter_deep_sleep() {
  // Wake when any switch is on and SW_STATE becomes LOW.
  SAFE_MOD = 0x55;
  SAFE_MOD = 0xaa;
  WAKE_CTRL = bWAK_P1_4_LO;
  PCON |= PD;
}

static void carrier_mark(uint16_t duration_us) {
  const uint32_t end_us = micros() + duration_us;

  while ((int32_t)(end_us - micros()) > 0) {
    IR_OUT = 1;
    delayMicroseconds(IR_CARRIER_HIGH_US);
    IR_OUT = 0;
    delayMicroseconds(IR_CARRIER_LOW_US);
  }
  IR_OUT = 0;
}

static void carrier_space(uint16_t duration_us) {
  IR_OUT = 0;
  delayMicroseconds(duration_us);
}

static void send_bit(bool value) {
  carrier_mark(IR_UNIT_US);
  carrier_space(value ? IR_UNIT_US * 3 : IR_UNIT_US);
}

static void send_byte(uint8_t value) {
  for (uint8_t bit = 0; bit < 8; ++bit) {
    send_bit((value & (uint8_t)(1U << bit)) != 0);
  }
}

static void send_command(uint8_t command) {
  carrier_mark(IR_UNIT_US * 16);
  carrier_space(IR_UNIT_US * 8);

  send_byte(0x3a);       // Customer code.
  send_byte(command);    // Command.
  send_byte((uint8_t)~command);

  // Stop with a short mark and leave the LED driver inactive.
  carrier_mark(IR_UNIT_US);
  IR_OUT = 0;
}

static int8_t read_key() {
  for (uint8_t i = 0; i < KEY_COUNT; ++i) {
    if (digitalRead(key_pins[i]) != LOW) {
      continue;
    }

    // Require several consecutive low samples before accepting a press.
    uint8_t stable_samples = 1;
    while (stable_samples < KEY_DEBOUNCE_SAMPLES) {
      delay(KEY_DEBOUNCE_INTERVAL_MS);
      if (digitalRead(key_pins[i]) == LOW) {
        ++stable_samples;
      } else {
        stable_samples = 0;
        break;
      }
    }

    if (stable_samples != KEY_DEBOUNCE_SAMPLES) {
      continue;
    }

    return (int8_t)i;
  }
  return -1;
}

static void service_usb_cdc() {
  static bool announced = false;

  if (!usb_enabled) {
    return;
  }

  if (!USBSerial()) {
    announced = false;
    return;
  }

  if (!announced) {
    USBSerial_println("CH552 IR remote ready (CDC debug)");
    announced = true;
  } else {
    //USBSerial_print(".");
  }
}

static void report_usb_command(uint8_t key, uint8_t command) {
  if (usb_enabled && USBSerial()) {
    USBSerial_print("SW");
    USBSerial_print(switch_numbers[key]);
    if (key == 3) {
      USBSerial_println(" -> no IR command");
    } else {
      USBSerial_print(" -> 0x");
      USBSerial_println(command, HEX);
    }
  }
}

static void wait_for_wake_release() {
  delay(KEY_RELEASE_DELAY_MS);
  for (uint8_t poll = 0; poll < KEY_RELEASE_MAX_POLLS; ++poll) {
    if (SW_STATE != 0) {
      return;
    }
    delay(KEY_RELEASE_POLL_INTERVAL_MS);
  }
}

void setup() {
  // ADC and analog comparator are not used.
  ADC_CFG &= ~(bADC_EN | bCMP_EN);

  // VSRC is externally pulled LOW in battery mode and HIGH in USB mode.
  pinMode(VSRC_PIN, INPUT);
  usb_enabled = VSRC == 1;
 
  pinMode(SW_STATE_PIN, INPUT_PULLUP);
  pinMode(LED_INDICATOR_PIN, OUTPUT);
  LED_INDICATOR = 0;
  pinMode(UNCONNECTED_IO_PIN, OUTPUT);
  UNCONNECTED_IO = 0;

  pinMode(IR_OUT_PIN, OUTPUT);
  IR_OUT = 0;

  for (uint8_t i = 0; i < KEY_COUNT; ++i) {
    pinMode(key_pins[i], INPUT_PULLUP);
  }

  /**
   * Enter battery mode if USB is not enabled.
   * Power consumption will be reduced to 4uA by turning off the internal LDO.
   */
  if (!usb_enabled) {
    SAFE_MOD = 0x55;
    SAFE_MOD = 0xaa;
    GLOBAL_CFG |= bLDO3V3_OFF;
  }
}

void loop() {
  service_usb_cdc();

  const int8_t key = read_key();
  if (key >= 0) {
    LED_INDICATOR = 1; 
    const uint8_t command = command_data[key];
    report_usb_command((uint8_t)key, command);
    if (key != 3) {
      send_command(command);
      wait_for_wake_release();
    }
  }
  LED_INDICATOR = 0; 
  delay(5);
  if (!usb_enabled) {
    enter_deep_sleep();
  }
}
