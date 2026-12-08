#ifndef MPU6050_H
#define MPU6050_H

#include <stdint.h>
#include "esp_err.h"
#include "driver/i2c_master.h"

typedef struct
{
    float ax;
    float ay;
    float az;

    float gx;
    float gy;
    float gz;

} mpu6050_data_t;

esp_err_t mpu6050_init(
    i2c_master_bus_handle_t bus
);

esp_err_t mpu6050_read(
    mpu6050_data_t *data
);

#endif