#include <stdbool.h>

#include "esp_timer.h"

#include "app.h"
#include "dictionary.h"
#include "display.h"
#include "keypad.h"
#include "power.h"

static const int64_t POWER_REFRESH_INTERVAL_US = 60LL * 1000000;  // 1 minute

enum {
  // User could input up to 31 characters (plus null terminator).
  QUERY_CAPACITY = 32,
  // Buffer up to 16 pending key events; the producer must handle a full queue.
  KEY_QUEUE_CAPACITY = 16,
};

typedef enum { APP_MODE_IDLE, APP_MODE_LOOKUP, APP_MODE_DETAIL } app_mode_t;

typedef struct {
  app_mode_t mode;
  char query[QUERY_CAPACITY];
  size_t length;
  size_t selected;
} app_state_t;

static bool append_letter(app_state_t* state, char letter) {
  // Normalize letter events before validating or storing the query.
  if (letter >= 'A' && letter <= 'Z') {
    letter += 'a' - 'A';
  }

  if (letter < 'a' || letter > 'z' || state->length == sizeof(state->query) - 1) {
    return false;
  }

  state->query[state->length++] = letter;
  state->query[state->length] = '\0';
  state->mode = APP_MODE_LOOKUP;
  state->selected = 0;
  return true;
}

// Return true only when the event changes visible state.
static bool handle_key(app_state_t* state, const key_event_t* event) {
  if (event->kind == KEY_SYSTEM) {
    if (state->mode == APP_MODE_IDLE) {
      return false;
    }

    *state = (app_state_t){.mode = APP_MODE_IDLE};
    return true;
  }

  if (state->mode == APP_MODE_DETAIL) {
    if (event->kind == KEY_BACK) {
      state->mode = APP_MODE_LOOKUP;
      return true;
    }
    return false;
  }

  if (event->kind == KEY_ENTER && state->mode == APP_MODE_LOOKUP) {
    const dictionary_entry_t* matches[DICTIONARY_DEMO_COUNT];
    const size_t count = dictionary_lookup(state->query, matches, DICTIONARY_DEMO_COUNT);
    if (state->selected >= count) {
      return false;
    }
    state->mode = APP_MODE_DETAIL;
    return true;
  }

  if (event->kind == KEY_LETTER) {
    return append_letter(state, event->letter);
  }

  if (state->mode == APP_MODE_IDLE) {
    return false;
  }

  if (event->kind == KEY_BACK && state->length > 0) {
    state->query[--state->length] = '\0';
    state->selected = 0;
    return true;
  }

  if (event->kind == KEY_CLEAR && state->length > 0) {
    state->length = 0;
    state->query[0] = '\0';
    state->selected = 0;
    return true;
  }

  if (event->kind == KEY_UP && state->selected > 0) {
    --state->selected;
    return true;
  }

  if (event->kind == KEY_DOWN) {
    const dictionary_entry_t* matches[DICTIONARY_DEMO_COUNT];
    const size_t count = dictionary_lookup(state->query, matches, DICTIONARY_DEMO_COUNT);
    if (state->selected + 1 < count) {
      ++state->selected;
      return true;
    }
  }

  return false;
}

static TickType_t wait_until(int64_t deadline) {
  const int64_t remaining_us = deadline - esp_timer_get_time();
  if (remaining_us <= 0) {
    return 0;
  }

  const TickType_t ticks = pdMS_TO_TICKS((remaining_us + 999) / 1000);
  return ticks > 0 ? ticks : 1;
}

static void render(const app_state_t* state, const power_status_t* power) {
  if (state->mode == APP_MODE_IDLE) {
    display_idle(power);
    return;
  }

  const dictionary_entry_t* matches[DICTIONARY_DEMO_COUNT];
  const size_t count = dictionary_lookup(state->query, matches, DICTIONARY_DEMO_COUNT);
  if (state->mode == APP_MODE_DETAIL && state->selected < count) {
    display_detail(matches[state->selected]);
    return;
  }
  display_lookup(state->query, matches, count, state->selected);
}

void app_run(void) {
  ESP_ERROR_CHECK(display_init());

  power_status_t power = power_read();
  display_idle(&power);

  int64_t next_power_refresh = esp_timer_get_time() + POWER_REFRESH_INTERVAL_US;

  QueueHandle_t events = xQueueCreate(KEY_QUEUE_CAPACITY, sizeof(key_event_t));
  ESP_ERROR_CHECK(events == NULL ? ESP_ERR_NO_MEM : ESP_OK);
  ESP_ERROR_CHECK(keypad_start(events));

  app_state_t state = {.mode = APP_MODE_IDLE};
  for (;;) {
    key_event_t event;
    bool needs_render = false;
    if (xQueueReceive(events, &event, wait_until(next_power_refresh)) == pdTRUE) {
      needs_render = handle_key(&state, &event);
    }

    const int64_t now = esp_timer_get_time();
    if (now >= next_power_refresh) {
      power = power_read();
      next_power_refresh = now + POWER_REFRESH_INTERVAL_US;
      needs_render = needs_render || state.mode == APP_MODE_IDLE;
    }

    if (needs_render) {
      render(&state, &power);
    }
  }
}
