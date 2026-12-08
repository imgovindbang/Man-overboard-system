
// #include <stdio.h>
// #include <stdint.h>
// #include <stdbool.h>
// #include <string.h>

// #include "driver/i2c_master.h"

// #include "freertos/FreeRTOS.h"
// #include "freertos/task.h"

// #include "esp_log.h"
// #include "esp_err.h"

// #include "ssd1306.h"
// #include "lora.h"

// #define I2C_SDA 21
// #define I2C_SCL 22

// static const char *TAG = "MOB_BRIDGE";

// static i2c_master_bus_handle_t I2C_handle;
// static ssd1306_handle_t Oled_handle;

// static bool emergency_active = false;


// // Initialize I2C
// static esp_err_t i2c_init(void)
// {
//     i2c_master_bus_config_t config = {
//         .i2c_port = I2C_NUM_0,
//         .sda_io_num = I2C_SDA,
//         .scl_io_num = I2C_SCL,
//         .clk_source = I2C_CLK_SRC_DEFAULT,
//         .glitch_ignore_cnt = 7,
//         .flags.enable_internal_pullup = true
//     };

//     return i2c_new_master_bus(
//         &config,
//         &I2C_handle
//     );
// }


// // Initialize SSD1306 OLED
// static esp_err_t oled_init(void)
// {
//     ssd1306_config_t oled_config =
//         I2C_SSD1306_128x64_CONFIG_DEFAULT;

//     esp_err_t err = ssd1306_init(
//         I2C_handle,
//         &oled_config,
//         &Oled_handle
//     );

//     if (err != ESP_OK)
//         return err;

//     ssd1306_clear_display(
//         Oled_handle, false
//     );

//     ssd1306_set_contrast(
//         Oled_handle, 0xFF
//     );

//     return ESP_OK;
// }


// // Normal OLED screen
// static void display_normal(void)
// {
//     ssd1306_clear_display(
//         Oled_handle, false
//     );

//     ssd1306_display_text(
//         Oled_handle, 0,
//         "MOB SYSTEM", false
//     );

//     ssd1306_display_text(
//         Oled_handle, 2,
//         "Bridge Receiver", false
//     );

//     ssd1306_display_text(
//         Oled_handle, 4,
//         "Waiting...", false
//     );
// }


// // Emergency OLED screen
// static void display_emergency(void)
// {
//     ssd1306_clear_display(
//         Oled_handle, false
//     );

//     ssd1306_display_text(
//         Oled_handle, 0,
//         "!! EMERGENCY !!", true
//     );

//     ssd1306_display_text(
//         Oled_handle, 2,
//         "MAN OVERBOARD", false
//     );

//     ssd1306_display_text(
//         Oled_handle, 4,
//         "Wearable ID: 01", false
//     );

//     ssd1306_display_text(
//         Oled_handle, 6,
//         "RESCUE REQUIRED", true
//     );
// }


// // Receive LoRa packets continuously
// static void receiver_task(void *pvParameters)
// {
//     uint8_t rx_buffer[128];

//     const char *expected_message =
//         "MOB|ID=01|MAN OVERBOARD";

//     while (1)
//     {
//         int length = lora_receive(
//             rx_buffer,
//             sizeof(rx_buffer)
//         );

//         if (length > 0)
//         {
//             ESP_LOGI(TAG, "Received: %s",
//                      (char *)rx_buffer);

//             // Verify expected packet format
//             if ((size_t)length ==
//                     strlen(expected_message) &&
//                 memcmp(
//                     rx_buffer,
//                     expected_message,
//                     length
//                 ) == 0)
//             {
//                 if (!emergency_active)
//                 {
//                     emergency_active = true;

//                     ESP_LOGE(TAG,
//                         "MAN OVERBOARD ALERT!");

//                     display_emergency();
//                 }
//                 else
//                 {
//                     ESP_LOGW(TAG,
//                         "Repeated emergency received");
//                 }
//             }
//         }
//         else if (length < 0)
//         {
//             ESP_LOGW(TAG,
//                 "Invalid LoRa packet");
//         }

//         vTaskDelay(pdMS_TO_TICKS(20));
//     }
// }


// void app_main(void)
// {
//     ESP_LOGI(TAG, "Bridge receiver starting");

//     ESP_ERROR_CHECK(i2c_init());

//     ESP_ERROR_CHECK(oled_init());

//     ESP_ERROR_CHECK(lora_init());

//     ESP_ERROR_CHECK(lora_start_receive());

//     display_normal();

//     ESP_LOGI(TAG, "Waiting for LoRa packets");

//     BaseType_t result = xTaskCreate(
//         receiver_task,
//         "lora_receiver",
//         4096,
//         NULL,
//         5,
//         NULL
//     );

//     if (result != pdPASS)
//     {
//         ESP_LOGE(TAG, "Task creation failed");
//         abort();
//     }
// }



#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <inttypes.h>

#include "driver/gpio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_err.h"
#include "esp_timer.h"

#include "lora.h"

#define BUZZER_PIN GPIO_NUM_25
#define LED_PIN    GPIO_NUM_26

// Set to 0 for active LOW buzzer
#define BUZZER_ON  1
#define BUZZER_OFF (!BUZZER_ON)

#define BEEP_INTERVAL_MS 500

#define EMERGENCY_MESSAGE "MOB|ID=01|MAN OVERBOARD"
#define CLEAR_MESSAGE     "MOB|ID=01|CLEAR"

static const char *TAG = "BRIDGE_RX";

static bool emergency_active = false;
static bool buzzer_state = false;

static uint32_t packet_count = 0;

static int64_t last_beep_time = 0;


// Initialize buzzer and LED
static esp_err_t output_init(void)
{
    gpio_config_t output_config = {

        .pin_bit_mask =
            (1ULL << LED_PIN) |
            (1ULL << BUZZER_PIN),

        .mode = GPIO_MODE_OUTPUT,

        .pull_up_en = GPIO_PULLUP_DISABLE,

        .pull_down_en = GPIO_PULLDOWN_DISABLE,

        .intr_type = GPIO_INTR_DISABLE

    };

    esp_err_t err = gpio_config(&output_config);

    if (err != ESP_OK)
        return err;

    gpio_set_level(LED_PIN, 0);

    gpio_set_level(BUZZER_PIN, BUZZER_OFF);

    ESP_LOGI(TAG, "LED and buzzer initialized");

    return ESP_OK;
}


// Activate emergency
static void emergency_activate(void)
{
    emergency_active = true;

    // Turn ON LED
    gpio_set_level(LED_PIN, 1);

    // Turn ON buzzer
    buzzer_state = true;

    gpio_set_level(BUZZER_PIN, BUZZER_ON);

    last_beep_time =
        esp_timer_get_time() / 1000;

    ESP_LOGW(TAG, "========================");
    ESP_LOGW(TAG, "!! MAN OVERBOARD !!");
    ESP_LOGW(TAG, "Wearable ID: 01");
    ESP_LOGW(TAG, "LED ON");
    ESP_LOGW(TAG, "Buzzer ON");
    ESP_LOGW(TAG, "========================");
}


// Deactivate emergency
static void emergency_clear(void)
{
    emergency_active = false;

    buzzer_state = false;

    // Turn OFF LED
    gpio_set_level(LED_PIN, 0);

    // Turn OFF buzzer
    gpio_set_level(BUZZER_PIN, BUZZER_OFF);

    ESP_LOGI(TAG, "========================");
    ESP_LOGI(TAG, "EMERGENCY CLEARED");
    ESP_LOGI(TAG, "LED OFF");
    ESP_LOGI(TAG, "Buzzer OFF");
    ESP_LOGI(TAG, "System back to normal");
    ESP_LOGI(TAG, "========================");
}


// Generate repeated buzzer beeps
static void buzzer_update(void)
{
    if (!emergency_active)
    {
        return;
    }

    int64_t now =
        esp_timer_get_time() / 1000;

    if (now - last_beep_time >=
        BEEP_INTERVAL_MS)
    {
        buzzer_state = !buzzer_state;

        gpio_set_level(
            BUZZER_PIN,
            buzzer_state ?
                BUZZER_ON : BUZZER_OFF
        );

        last_beep_time = now;
    }
}


// Process received LoRa message
static void process_packet(
    const uint8_t *buffer,
    int length)
{
    packet_count++;

    ESP_LOGI(TAG, "Packet number: %" PRIu32,
             packet_count);

    ESP_LOGI(TAG, "Received: %.*s",
             length, (const char *)buffer);


    // Check emergency activation message
    if ((size_t)length ==
            strlen(EMERGENCY_MESSAGE) &&

        memcmp(
            buffer,
            EMERGENCY_MESSAGE,
            length
        ) == 0)
    {
        if (!emergency_active)
        {
            emergency_activate();
        }
        else
        {
            ESP_LOGI(TAG, "Emergency still active");
        }
    }


    // Check emergency clear message
    else if ((size_t)length ==
                strlen(CLEAR_MESSAGE) &&

             memcmp(
                 buffer,
                 CLEAR_MESSAGE,
                 length
             ) == 0)
    {
        if (emergency_active)
        {
            emergency_clear();
        }
        else
        {
            ESP_LOGI(TAG, "System already normal");
        }
    }


    // Unknown message
    else
    {
        ESP_LOGW(TAG, "Unknown LoRa message");
    }
}


// Main application
void app_main(void)
{
    ESP_LOGI(TAG, "Bridge LoRa Receiver Test");

    // Initialize LED and buzzer
    ESP_ERROR_CHECK(output_init());

    // Initialize LoRa
    ESP_ERROR_CHECK(lora_init());

    // Start continuous receive mode
    ESP_ERROR_CHECK(lora_start_receive());

    ESP_LOGI(TAG, "Waiting for wearable signal...");

    uint8_t rx_buffer[128];

    while (1)
    {
        // Receive LoRa packet
        int length = lora_receive(
            rx_buffer,
            sizeof(rx_buffer)
        );

        if (length > 0)
        {
            process_packet(rx_buffer, length);
        }
        else if (length < 0)
        {
            ESP_LOGW(TAG, "Invalid LoRa packet");
        }

        // Update buzzer without blocking reception
        buzzer_update();

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
