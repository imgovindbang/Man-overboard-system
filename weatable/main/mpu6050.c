
#include "mpu6050.h"
#include "esp_log.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define MPU_ADDR          0x68

#define WHO_AM_I          0x75
#define PWR_MGMT_1        0x6B
#define PWR_MGMT_2        0x6C
#define ACCEL_CONFIG      0x1C
#define GYRO_CONFIG       0x1B
#define CONFIG            0x1A
#define SMPLRT_DIV        0x19

#define ACCEL_XOUT_H      0x3B

static const char *TAG = "MPU6050";

static i2c_master_dev_handle_t mpu_handle;


static esp_err_t write_reg(
    uint8_t reg,
    uint8_t value)
{
    uint8_t buffer[2] = {reg, value};

    return i2c_master_transmit(
        mpu_handle,
        buffer,
        sizeof(buffer),
        100
    );
}


static esp_err_t read_reg(
    uint8_t reg,
    uint8_t *data,
    size_t len)
{
    return i2c_master_transmit_receive(
        mpu_handle,
        &reg,
        1,
        data,
        len,
        100
    );
}


esp_err_t mpu6050_init(
    i2c_master_bus_handle_t bus)
{
    i2c_device_config_t config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = MPU_ADDR,
        .scl_speed_hz = 100000
    };

    ESP_RETURN_ON_ERROR(
        i2c_master_bus_add_device(
            bus, &config, &mpu_handle
        ),
        TAG, "Device configuration failed"
    );

    uint8_t id = 0;

    ESP_RETURN_ON_ERROR(
        read_reg(WHO_AM_I, &id, 1),
        TAG, "WHO_AM_I read failed"
    );

    if (id != 0x68)
    {
        ESP_LOGE(TAG, "Invalid ID: 0x%02X", id);
        return ESP_ERR_INVALID_RESPONSE;
    }

    // Reset sensor
    ESP_RETURN_ON_ERROR(
        write_reg(PWR_MGMT_1, 0x80),
        TAG, "Reset failed"
    );

    vTaskDelay(pdMS_TO_TICKS(100));

    // Wake up and select PLL clock
    ESP_RETURN_ON_ERROR(
        write_reg(PWR_MGMT_1, 0x01),
        TAG, "Wake up failed"
    );

    vTaskDelay(pdMS_TO_TICKS(100));

    // Enable all accelerometer and gyro axes
    ESP_RETURN_ON_ERROR(
        write_reg(PWR_MGMT_2, 0x00),
        TAG, "Axis configuration failed"
    );

    // Accelerometer range: +/-8g
    ESP_RETURN_ON_ERROR(
        write_reg(ACCEL_CONFIG, 0x10),
        TAG, "Accelerometer configuration failed"
    );

    // Gyroscope range: +/-500 degrees/s
    ESP_RETURN_ON_ERROR(
        write_reg(GYRO_CONFIG, 0x08),
        TAG, "Gyroscope configuration failed"
    );

    // Digital low-pass filter
    ESP_RETURN_ON_ERROR(
        write_reg(CONFIG, 0x02),
        TAG, "Filter configuration failed"
    );

    // Sample rate: 1000 / (1 + 9) = 100 Hz
    ESP_RETURN_ON_ERROR(
        write_reg(SMPLRT_DIV, 0x09),
        TAG, "Sample rate configuration failed"
    );

    ESP_LOGI(TAG, "MPU6050 initialized");

    return ESP_OK;
}


static int16_t combine_bytes(
    uint8_t high,
    uint8_t low)
{
    return (int16_t)(
        ((uint16_t)high << 8) | low
    );
}


esp_err_t mpu6050_read(
    mpu6050_data_t *data)
{
    if (data == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t buffer[14];

    esp_err_t err = read_reg(
        ACCEL_XOUT_H,
        buffer,
        sizeof(buffer)
    );

    if (err != ESP_OK)
        return err;

    int16_t ax_raw = combine_bytes(
        buffer[0], buffer[1]
    );

    int16_t ay_raw = combine_bytes(
        buffer[2], buffer[3]
    );

    int16_t az_raw = combine_bytes(
        buffer[4], buffer[5]
    );

    int16_t gx_raw = combine_bytes(
        buffer[8], buffer[9]
    );

    int16_t gy_raw = combine_bytes(
        buffer[10], buffer[11]
    );

    int16_t gz_raw = combine_bytes(
        buffer[12], buffer[13]
    );

    // Accelerometer sensitivity at +/-8g
    data->ax = ax_raw / 4096.0f;
    data->ay = ay_raw / 4096.0f;
    data->az = az_raw / 4096.0f;

    // Gyroscope sensitivity at +/-500 dps
    data->gx = gx_raw / 65.5f;
    data->gy = gy_raw / 65.5f;
    data->gz = gz_raw / 65.5f;

    return ESP_OK;
}
