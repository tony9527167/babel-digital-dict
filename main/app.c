#include <stdbool.h>

#include "esp_log.h"
#include "esp_timer.h"

#include "app.h"
#include "dictionary.h"
#include "display.h"
#include "keypad.h"
#include "power.h"
#include "usb_transfer.h"

static const int64_t POWER_REFRESH_INTERVAL_US = 600LL * 1000000;  // 10 minute
static const int64_t INPUT_TIMEOUT_US = 2LL * 60 * 1000000;        // 2 minutes

static const int64_t CURSOR_BLINK_INTERVAL_US = 500000;  // 500 ms per phase

enum {
  // User could input up to 31 characters (plus null terminator).
  QUERY_CAPACITY = 32,
  // Buffer up to 16 pending key events; the producer must handle a full queue.
  KEY_QUEUE_CAPACITY = 16,
};

typedef enum { APP_MODE_IDLE, APP_MODE_LOOKUP, APP_MODE_DETAIL, APP_MODE_POPUP } app_mode_t;

typedef struct {
  app_mode_t mode;
  char query[QUERY_CAPACITY];
  size_t length;
  size_t dictionary;
  size_t selected;
  size_t lookup_first;
  bool cursor_visible;
  int64_t next_cursor_blink;
  size_t selected_sense;

  struct {
    int scroll;
    int max_scroll;
    int page_height;
  } popup;

  int detail_scroll;
  int detail_max_scroll;
  int detail_page_height;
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
  state->lookup_first = 0;
  return true;
}

static size_t lookup_matches(const app_state_t* state, const dictionary_entry_t** matches) {
  if (state->length < DICTIONARY_MIN_QUERY_LENGTH) {
    return 0;
  }

  return dictionary_lookup(state->dictionary, state->query, matches, DICTIONARY_MATCH_CAPACITY);
}

static bool handle_detail_key(app_state_t* state, const key_event_t* event) {
  if (event->kind == KEY_BACK) {
    state->mode = APP_MODE_LOOKUP;
    return true;
  }

  const dictionary_entry_t* matches[DICTIONARY_MATCH_CAPACITY];
  const size_t count = lookup_matches(state, matches);
  if (state->selected >= count) {
    return false;
  }

  const dictionary_entry_t* entry = matches[state->selected];
  if (event->kind == KEY_DIGIT && event->letter == '0') {
    dictionary_sense_t sense;
    if (!dictionary_get_sense_at(entry, state->selected_sense, &sense)) {
      return false;
    }

    state->popup.scroll = 0;
    state->popup.max_scroll = display_sense_popup_max_scroll(&sense);
    state->popup.page_height = display_sense_popup_page_height();
    state->mode = APP_MODE_POPUP;
    return true;
  }

  if (event->kind == KEY_UP || event->kind == KEY_DOWN) {
    if (event->kind == KEY_UP && state->selected_sense == 0) {
      return false;
    }

    const size_t next = event->kind == KEY_DOWN ? state->selected_sense + 1 : state->selected_sense - 1;
    dictionary_sense_t sense;
    if (!dictionary_get_sense_at(entry, next, &sense)) {
      return false;
    }

    state->selected_sense = next;
    state->detail_scroll = display_detail_selection_scroll(entry, next, state->detail_scroll);
    return true;
  }

  int step;
  switch (event->kind) {
    case KEY_LEFT:
      step = -state->detail_page_height;
      break;
    case KEY_RIGHT:
      step = state->detail_page_height;
      break;
    default:
      return false;
  }

  int scroll = state->detail_scroll + step;
  if (scroll < 0) {
    scroll = 0;
  }
  if (scroll > state->detail_max_scroll) {
    scroll = state->detail_max_scroll;
  }
  if (scroll == state->detail_scroll) {
    return false;
  }

  state->detail_scroll = scroll;
  return true;
}

static bool handle_popup_key(app_state_t* state, const key_event_t* event) {
  if (event->kind != KEY_LEFT && event->kind != KEY_RIGHT) {
    state->mode = APP_MODE_DETAIL;
    return true;
  }

  const int step = event->kind == KEY_RIGHT ? state->popup.page_height : -state->popup.page_height;
  int scroll = state->popup.scroll + step;
  if (scroll < 0) {
    scroll = 0;
  }
  if (scroll > state->popup.max_scroll) {
    scroll = state->popup.max_scroll;
  }
  if (scroll == state->popup.scroll) {
    return false;
  }

  state->popup.scroll = scroll;
  return true;
}

static bool handle_lookup_navigation(app_state_t* state, const key_event_t* event) {
  if (event->kind == KEY_UP && state->selected > 0) {
    --state->selected;
    return true;
  }

  if (event->kind == KEY_LEFT || event->kind == KEY_RIGHT) {
    const dictionary_entry_t* matches[DICTIONARY_MATCH_CAPACITY];
    const size_t count = lookup_matches(state, matches);
    const size_t selected = display_lookup_page_selection(matches, count, state->lookup_first, event->kind == KEY_RIGHT);
    if (selected == state->selected) {
      return false;
    }

    state->selected = selected;
    state->lookup_first = selected;
    return true;
  }

  if (event->kind == KEY_DOWN) {
    const dictionary_entry_t* matches[DICTIONARY_MATCH_CAPACITY];
    const size_t count = lookup_matches(state, matches);
    if (state->selected + 1 < count) {
      ++state->selected;
      return true;
    }
  }

  return false;
}

// Return true only when the event changes visible state.
static bool handle_key(app_state_t* state, const key_event_t* event) {
  if (state->mode == APP_MODE_POPUP) {
    return handle_popup_key(state, event);
  }

  if (event->kind == KEY_SYSTEM) {
    if (state->mode == APP_MODE_IDLE) {
      return false;
    }

    *state = (app_state_t){.mode = APP_MODE_IDLE};
    return true;
  }

  if (state->mode == APP_MODE_DETAIL) {
    return handle_detail_key(state, event);
  }

  if (event->kind == KEY_ENTER && state->mode == APP_MODE_LOOKUP) {
    const dictionary_entry_t* matches[DICTIONARY_MATCH_CAPACITY];
    const size_t count = lookup_matches(state, matches);
    if (state->selected >= count) {
      return false;
    }

    state->selected_sense = 0;
    state->detail_scroll = 0;
    state->detail_max_scroll = display_detail_max_scroll(matches[state->selected]);
    state->detail_page_height = display_detail_page_height(matches[state->selected]);
    state->mode = APP_MODE_DETAIL;
    return true;
  }

  if (event->kind == KEY_LETTER) {
    return append_letter(state, event->letter);
  }

  if (state->mode == APP_MODE_IDLE) {
    return false;
  }

  if (event->kind == KEY_DIGIT && event->letter >= '1' && event->letter <= '3') {
    const size_t index = event->letter - '1';
    if (index >= dictionary_get_count() || index == state->dictionary) {
      return false;
    }
    state->dictionary = index;
    state->selected = 0;
    state->lookup_first = 0;
    return true;
  }

  if (event->kind == KEY_BACK && state->length > 0) {
    state->query[--state->length] = '\0';
    state->selected = 0;
    state->lookup_first = 0;
    return true;
  }

  if (event->kind == KEY_CLEAR && state->length > 0) {
    state->length = 0;
    state->query[0] = '\0';
    state->selected = 0;
    state->lookup_first = 0;
    return true;
  }

  return handle_lookup_navigation(state, event);
}

static TickType_t wait_until(int64_t deadline) {
  const int64_t remaining_us = deadline - esp_timer_get_time();
  if (remaining_us <= 0) {
    return 0;
  }

  const TickType_t ticks = pdMS_TO_TICKS((remaining_us + 999) / 1000);
  return ticks > 0 ? ticks : 1;
}

static void render(app_state_t* state, const power_status_t* power) {
  if (state->mode == APP_MODE_IDLE) {
    display_idle(power);
    return;
  }

  const dictionary_entry_t* matches[DICTIONARY_MATCH_CAPACITY];
  const size_t count = lookup_matches(state, matches);
  if (state->mode == APP_MODE_POPUP && state->selected < count) {
    dictionary_sense_t sense;
    if (dictionary_get_sense_at(matches[state->selected], state->selected_sense, &sense)) {
      display_sense_popup(matches[state->selected], &sense, state->popup.scroll);
    }
    return;
  }

  if (state->mode == APP_MODE_DETAIL && state->selected < count) {
    display_detail(matches[state->selected], state->detail_scroll, state->selected_sense);
    return;
  }

  size_t counts[DICTIONARY_CAPACITY] = {0};
  for (size_t i = 0; i < dictionary_get_count(); ++i) {
    const dictionary_entry_t* previews[DICTIONARY_MATCH_CAPACITY];
    counts[i] = i == state->dictionary ? count : dictionary_lookup(i, state->query, previews, DICTIONARY_MATCH_CAPACITY);
  }
  display_lookup(state->query, matches, count, state->selected, &state->lookup_first, state->cursor_visible, state->dictionary, counts);
}

static bool enter_standby(void) {
  if (power_usb_connected()) {
    ESP_LOGI("app", "Standby blocked while USB is connected");
    return false;
  }

  esp_err_t result = keypad_pause();
  if (result != ESP_OK) {
    ESP_LOGW("app", "Cannot pause keypad: %s", esp_err_to_name(result));
    return false;
  }

  display_sleep();
  result = power_sleep(BOARD_KEY_GPIO);
  keypad_resume();
  if (result != ESP_OK) {
    ESP_LOGW("app", "Standby ended: %s", esp_err_to_name(result));
  }
  return true;
}

void app_run(void) {
  ESP_ERROR_CHECK(display_init());

  power_status_t power = power_read();
  display_idle(&power);

  int64_t next_power_refresh = esp_timer_get_time() + POWER_REFRESH_INTERVAL_US;

  QueueHandle_t events = xQueueCreate(KEY_QUEUE_CAPACITY, sizeof(key_event_t));
  ESP_ERROR_CHECK(events == NULL ? ESP_ERR_NO_MEM : ESP_OK);
  ESP_ERROR_CHECK(keypad_start(events));
  ESP_ERROR_CHECK(power_init());
  ESP_ERROR_CHECK(usb_transfer_start(events));

  app_state_t state = {.mode = APP_MODE_IDLE};
  int64_t input_deadline = esp_timer_get_time() + INPUT_TIMEOUT_US;
  for (;;) {
    key_event_t event;
    bool needs_render = false;
    int64_t next_deadline = next_power_refresh;
    if (input_deadline < next_deadline) {
      next_deadline = input_deadline;
    }
    if (state.mode == APP_MODE_LOOKUP && state.next_cursor_blink < next_deadline) {
      next_deadline = state.next_cursor_blink;
    }

    if (xQueueReceive(events, &event, wait_until(next_deadline)) == pdTRUE) {
      if (event.kind == KEY_USB_TRANSFER) {
        usb_transfer_run();
        needs_render = true;
      } else if (event.kind == KEY_SLEEP) {
        needs_render = enter_standby();
      } else {
        needs_render = handle_key(&state, &event);
      }

      input_deadline = esp_timer_get_time() + INPUT_TIMEOUT_US;
    }

    int64_t now = esp_timer_get_time();
    if (now >= input_deadline) {
      needs_render = enter_standby() || needs_render;
      now = esp_timer_get_time();
      input_deadline = now + INPUT_TIMEOUT_US;
    }

    if (now >= next_power_refresh) {
      power = power_read();
      next_power_refresh = now + POWER_REFRESH_INTERVAL_US;
      needs_render = needs_render || state.mode == APP_MODE_IDLE;
    }

    if (needs_render && state.mode == APP_MODE_LOOKUP) {
      state.cursor_visible = true;
      state.next_cursor_blink = now + CURSOR_BLINK_INTERVAL_US;
    }

    if (needs_render) {
      render(&state, &power);
    } else if (state.mode == APP_MODE_LOOKUP && now >= state.next_cursor_blink) {
      state.cursor_visible = !state.cursor_visible;
      state.next_cursor_blink = now + CURSOR_BLINK_INTERVAL_US;
      display_lookup_cursor(state.query, state.cursor_visible);
    }
  }
}
