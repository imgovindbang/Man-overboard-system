
// #include <stdio.h>
// #include <stdint.h>
// #include <stdbool.h>
// #include <math.h>
// #include <string.h>

// #include "driver/i2c_master.h"
// #include "esp_adc/adc_oneshot.h"

// #include "freertos/FreeRTOS.h"
// #include "freertos/task.h"

// #include "esp_log.h"
// #include "esp_err.h"
// #include "esp_timer.h"

// #include "mpu6050.h"
// #include "lora.h"


// // I2C pins
// #define I2C_SDA     21
// #define I2C_SCL     22

// // GPIO 34 = ADC1 Channel 6
// #define WATER_ADC_CHANNEL ADC_CHANNEL_6

// // Water detection thresholds
// // Must be calibrated experimentally
// #define WATER_WET_THRESHOLD  1500
// #define WATER_DRY_THRESHOLD  1000

// // Fall detection parameters
// #define FREE_FALL_THRESHOLD  0.5f
// #define IMPACT_THRESHOLD     2.5f

// #define FREE_FALL_TIME_MS    80
// #define FALL_WINDOW_MS       5000
// #define CONFIRM_TIME_MS      10000
// #define RETRANSMIT_TIME_MS   5000

// #define WATER_DEBOUNCE_MS    200
// #define WATER_DRY_CANCEL_MS  500

// #define WEARABLE_ID          "01"

// static const char *TAG = "MOB_WEARABLE";

// static i2c_master_bus_handle_t I2C_handle;

// static adc_oneshot_unit_handle_t adc_handle;


// typedef enum
// {
//     STATE_NORMAL,
//     STATE_FALL_DETECTED,
//     STATE_CONFIRMING,
//     STATE_EMERGENCY

// } mob_state_t;


// static mob_state_t state = STATE_NORMAL;


// // Return current time in milliseconds
// static int64_t get_time_ms(void)
// {
//     return esp_timer_get_time() / 1000;
// }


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


// // Initialize water sensor ADC
// static esp_err_t water_sensor_init(void)
// {
//     adc_oneshot_unit_init_cfg_t unit_config = {
//         .unit_id = ADC_UNIT_1,
//         .ulp_mode = ADC_ULP_MODE_DISABLE
//     };

//     ESP_ERROR_CHECK(
//         adc_oneshot_new_unit(
//             &unit_config,
//             &adc_handle
//         )
//     );

//     adc_oneshot_chan_cfg_t channel_config = {
//         .bitwidth = ADC_BITWIDTH_12,
//         .atten = ADC_ATTEN_DB_12
//     };

//     return adc_oneshot_config_channel(
//         adc_handle,
//         WATER_ADC_CHANNEL,
//         &channel_config
//     );
// }


// // Read average water sensor ADC value
// static int water_sensor_read(void)
// {
//     int total = 0;

//     for (int i = 0; i < 8; i++)
//     {
//         int raw = 0;

//         esp_err_t err = adc_oneshot_read(
//             adc_handle,
//             WATER_ADC_CHANNEL,
//             &raw
//         );

//         if (err != ESP_OK)
//         {
//             ESP_LOGE(TAG, "Water ADC read failed");
//             return -1;
//         }

//         total += raw;
//     }

//     return total / 8;
// }


// // Transmit emergency packet
// static esp_err_t send_emergency(void)
// {
//     const char *message =
//         "MOB|ID=" WEARABLE_ID "|MAN OVERBOARD";

//     ESP_LOGW(TAG, "Sending: %s", message);

//     esp_err_t err = lora_send(
//         (const uint8_t *)message,
//         strlen(message)
//     );

//     if (err == ESP_OK)
//     {
//         ESP_LOGW(TAG, "Emergency packet sent");
//     }
//     else
//     {
//         ESP_LOGE(TAG, "LoRa transmission failed");
//     }

//     return err;
// }


// // Main detection task
// static void detection_task(void *pvParameters)
// {
//     mpu6050_data_t sensor_data;

//     int64_t free_fall_start = -1;
//     int64_t fall_time = 0;
//     int64_t confirmation_start = 0;
//     int64_t last_transmit = -1;
//     int64_t last_log = 0;

//     int64_t wet_start = -1;
//     int64_t dry_start = -1;

//     bool water_detected = false;

//     TickType_t last_wake = xTaskGetTickCount();

//     TickType_t period = pdMS_TO_TICKS(10);

//     if (period == 0)
//         period = 1;

//     while (1)
//     {
//         int64_t now = get_time_ms();

//         // Emergency remains latched.
//         // Sensor readings are no longer required.
//         if (state == STATE_EMERGENCY)
//         {
//             if (last_transmit < 0 ||
//                 now - last_transmit >=
//                 RETRANSMIT_TIME_MS)
//             {
//                 send_emergency();

//                 last_transmit = get_time_ms();
//             }

//             vTaskDelay(pdMS_TO_TICKS(100));
//             continue;
//         }

//         // Read motion sensor
//         esp_err_t err = mpu6050_read(
//             &sensor_data
//         );

//         if (err != ESP_OK)
//         {
//             ESP_LOGE(TAG, "MPU6050 read failed");

//             free_fall_start = -1;
//             wet_start = -1;
//             dry_start = -1;
//             water_detected = false;
//             state = STATE_NORMAL;

//             vTaskDelay(pdMS_TO_TICKS(100));

//             last_wake = xTaskGetTickCount();
//             continue;
//         }

//         // Read water sensor
//         int water_raw = water_sensor_read();

//         if (water_raw < 0)
//         {
//             free_fall_start = -1;
//             wet_start = -1;
//             dry_start = -1;
//             water_detected = false;
//             state = STATE_NORMAL;

//             vTaskDelay(pdMS_TO_TICKS(100));

//             last_wake = xTaskGetTickCount();
//             continue;
//         }

//         now = get_time_ms();

//         // Calculate total acceleration in g
//         float acceleration = sqrtf(
//             sensor_data.ax * sensor_data.ax +
//             sensor_data.ay * sensor_data.ay +
//             sensor_data.az * sensor_data.az
//         );

//         // Water detection with hysteresis
//         if (!water_detected)
//         {
//             if (water_raw >= WATER_WET_THRESHOLD)
//             {
//                 if (wet_start < 0)
//                     wet_start = now;

//                 if (now - wet_start >=
//                         WATER_DEBOUNCE_MS)
//                 {
//                     water_detected = true;
//                     dry_start = -1;
//                 }
//             }
//             else
//             {
//                 wet_start = -1;
//             }
//         }
//         else
//         {
//             if (water_raw < WATER_DRY_THRESHOLD)
//             {
//                 if (dry_start < 0)
//                     dry_start = now;

//                 if (now - dry_start >=
//                         WATER_DRY_CANCEL_MS)
//                 {
//                     water_detected = false;
//                     wet_start = -1;
//                 }
//             }
//             else
//             {
//                 dry_start = -1;
//             }
//         }

//         // Detect sudden impact
//         bool impact_detected =
//             acceleration >= IMPACT_THRESHOLD;

//         // Detect sustained free fall
//         bool free_fall_detected = false;

//         if (acceleration < FREE_FALL_THRESHOLD)
//         {
//             if (free_fall_start < 0)
//             {
//                 free_fall_start = now;
//             }

//             if (now - free_fall_start >=
//                     FREE_FALL_TIME_MS)
//             {
//                 free_fall_detected = true;
//             }
//         }
//         else
//         {
//             free_fall_start = -1;
//         }

//         bool sudden_fall =
//             impact_detected || free_fall_detected;


//         // Man Overboard state machine
//         switch (state)
//         {
//             case STATE_NORMAL:

//                 if (sudden_fall)
//                 {
//                     fall_time = now;

//                     state = STATE_FALL_DETECTED;

//                     ESP_LOGW(TAG,
//                         "Sudden fall detected: %.2fg",
//                         acceleration);
//                 }

//                 break;


//             case STATE_FALL_DETECTED:

//                 if (water_detected)
//                 {
//                     confirmation_start = now;

//                     state = STATE_CONFIRMING;

//                     ESP_LOGW(TAG,
//                         "Water detected. "
//                         "Starting 10-second timer");
//                 }
//                 else if (now - fall_time >=
//                             FALL_WINDOW_MS)
//                 {
//                     state = STATE_NORMAL;

//                     ESP_LOGI(TAG,
//                         "Fall event expired");
//                 }

//                 break;


//             case STATE_CONFIRMING:

//                 if (!water_detected)
//                 {
//                     state = STATE_NORMAL;

//                     ESP_LOGI(TAG,
//                         "Water removed. Alert cancelled");
//                 }
//                 else if (now - confirmation_start
//                             >= CONFIRM_TIME_MS &&
//                          dry_start < 0)
//                 {
//                     state = STATE_EMERGENCY;

//                     last_transmit = -1;

//                     ESP_LOGE(TAG,
//                         "MAN OVERBOARD CONFIRMED");
//                 }

//                 break;


//             case STATE_EMERGENCY:
//                 break;
//         }


//         // Print sensor information every second
//         if (now - last_log >= 1000)
//         {
//             ESP_LOGI(TAG,
//                 "Ax: %.2f Ay: %.2f Az: %.2f "
//                 "Magnitude: %.2fg Water: %d "
//                 "Wet: %d State: %d",
//                 sensor_data.ax,
//                 sensor_data.ay,
//                 sensor_data.az,
//                 acceleration,
//                 water_raw,
//                 water_detected,
//                 state);

//             if (state == STATE_CONFIRMING)
//             {
//                 int64_t remaining =
//                     CONFIRM_TIME_MS -
//                     (now - confirmation_start);

//                 if (remaining < 0)
//                     remaining = 0;

//                 ESP_LOGW(TAG,
//                     "Confirmation: %.1f seconds",
//                     remaining / 1000.0);
//             }

//             last_log = now;
//         }

//         vTaskDelayUntil(
//             &last_wake,
//             period
//         );
//     }
// }


// void app_main(void)
// {
//     ESP_LOGI(TAG,
//         "Man Overboard Wearable Starting");

//     ESP_ERROR_CHECK(i2c_init());

//     ESP_ERROR_CHECK(
//         mpu6050_init(I2C_handle)
//     );

//     ESP_ERROR_CHECK(water_sensor_init());

//     ESP_ERROR_CHECK(lora_init());

//     ESP_LOGI(TAG, "All sensors initialized");

//     BaseType_t result = xTaskCreate(
//         detection_task,
//         "mob_detection",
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

#include "driver/gpio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_err.h"
#include "esp_timer.h"

#include "lora.h"

#define USER_BUTTON       GPIO_NUM_0
#define DEBOUNCE_MS       50
#define TX_INTERVAL_MS    5000

#define EMERGENCY_MESSAGE "MOB|ID=01|MAN OVERBOARD"
#define CLEAR_MESSAGE     "MOB|ID=01|CLEAR"

static const char *TAG = "WEARABLE_TX";

static bool emergency_active = false;
static bool transmission_enabled = false;


// Initialize BOOT button
static esp_err_t button_init(void)
{
    gpio_config_t button_config = {

        .pin_bit_mask = (1ULL << USER_BUTTON),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE

    };

    return gpio_config(&button_config);
}


// Transmit current emergency status
static esp_err_t send_status(void)
{
    const char *message;

    if (emergency_active)
    {
        message = EMERGENCY_MESSAGE;
    }
    else
    {
        message = CLEAR_MESSAGE;
    }

    ESP_LOGI(TAG, "Sending: %s", message);

    esp_err_t err = lora_send(
        (const uint8_t *)message,
        strlen(message)
    );

    if (err == ESP_OK)
    {
        ESP_LOGI(TAG, "Message transmitted");
    }
    else
    {
        ESP_LOGE(TAG, "Transmission failed: %s",
                 esp_err_to_name(err));
    }

    return err;
}


// Main application
void app_main(void)
{
    ESP_LOGI(TAG, "Wearable LoRa Test Started");

    ESP_ERROR_CHECK(button_init());

    ESP_ERROR_CHECK(lora_init());

    ESP_LOGI(TAG, "LoRa initialized");

    ESP_LOGI(TAG, "Press BOOT to toggle emergency");

    // Wait for button release after startup
    while (gpio_get_level(USER_BUTTON) == 0)
    {
        vTaskDelay(pdMS_TO_TICKS(20));
    }

    bool previous_button = 1;

    int64_t last_tx = -1;

    while (1)
    {
        bool current_button =
            gpio_get_level(USER_BUTTON);

        // Detect HIGH to LOW transition
        if (previous_button == 1 &&
            current_button == 0)
        {
            // Button debounce
            vTaskDelay(pdMS_TO_TICKS(DEBOUNCE_MS));

            if (gpio_get_level(USER_BUTTON) == 0)
            {
                // Toggle emergency status
                emergency_active = !emergency_active;

                transmission_enabled = true;

                if (emergency_active)
                {
                    ESP_LOGW(TAG,
                        "EMERGENCY ACTIVATED");
                }
                else
                {
                    ESP_LOGI(TAG,
                        "EMERGENCY CLEARED");
                }

                // Force immediate transmission
                last_tx = -1;
            }
        }

        previous_button =
            gpio_get_level(USER_BUTTON);

        int64_t now =
            esp_timer_get_time() / 1000;

        // Transmit current status every 5 seconds
        if (transmission_enabled)
        {
            if (last_tx < 0 ||
                now - last_tx >= TX_INTERVAL_MS)
            {
                send_status();

                last_tx =
                    esp_timer_get_time() / 1000;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(40));
    }
}





