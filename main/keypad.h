#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

enum { BOARD_KEY_GPIO = 18 };

typedef enum {
  KEY_LETTER,
  KEY_BACK,
  KEY_CLEAR,
  KEY_SYSTEM,
  KEY_UP,
  KEY_DOWN,
  KEY_LEFT,
  KEY_RIGHT,
  KEY_ENTER,
  KEY_DIGIT,
  KEY_OTHER,
  KEY_SLEEP,
  KEY_USB_TRANSFER,  // Internal event from the USB command task.
} key_kind_t;

typedef struct {
  key_kind_t kind;
  char letter;
} key_event_t;

// Adapter must enqueue debounced presses only, once per physical press.
esp_err_t keypad_start(QueueHandle_t events);
// Pause only between complete scans; resume discards queued key presses.
esp_err_t keypad_pause(void);
void keypad_resume(void);
