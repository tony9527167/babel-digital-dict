#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

esp_err_t usb_transfer_start(QueueHandle_t events);
// Handle KEY_USB_TRANSFER in the application task. Successful uploads reboot.
void usb_transfer_run(void);
