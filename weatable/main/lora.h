#ifndef LORA_H
#define LORA_H

#include <stdint.h>
#include <stddef.h>
#include "esp_err.h"

esp_err_t lora_init(void);

esp_err_t lora_send(
    const uint8_t *data,
    size_t length
);

esp_err_t lora_start_receive(void);

int lora_receive(
    uint8_t *buffer,
    size_t max_length
);

#endif