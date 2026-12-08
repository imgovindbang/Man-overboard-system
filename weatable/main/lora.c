
#include "lora.h"

#include "driver/spi_master.h"
#include "driver/gpio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_timer.h"
#include "esp_log.h"
#include "esp_check.h"

#define LORA_MISO       19
#define LORA_MOSI       23
#define LORA_SCK        18
#define LORA_NSS        27
#define LORA_RST        14

#define REG_FIFO                0x00
#define REG_OP_MODE             0x01
#define REG_FRF_MSB             0x06
#define REG_FRF_MID             0x07
#define REG_FRF_LSB             0x08
#define REG_PA_CONFIG           0x09
#define REG_FIFO_ADDR_PTR       0x0D
#define REG_FIFO_TX_BASE_ADDR   0x0E
#define REG_FIFO_RX_BASE_ADDR   0x0F
#define REG_FIFO_RX_CURRENT     0x10
#define REG_IRQ_FLAGS           0x12
#define REG_RX_NB_BYTES         0x13
#define REG_MODEM_CONFIG_1      0x1D
#define REG_MODEM_CONFIG_2      0x1E
#define REG_PREAMBLE_MSB        0x20
#define REG_PREAMBLE_LSB        0x21
#define REG_PAYLOAD_LENGTH      0x22
#define REG_MODEM_CONFIG_3      0x26
#define REG_SYNC_WORD           0x39
#define REG_VERSION             0x42

#define MODE_SLEEP              0x88
#define MODE_STANDBY            0x89
#define MODE_TX                 0x8B
#define MODE_RX_CONTINUOUS      0x8D

#define IRQ_TX_DONE             0x08
#define IRQ_RX_DONE             0x40
#define IRQ_CRC_ERROR           0x20

static const char *TAG = "LORA";

static spi_device_handle_t lora_spi;


// Write one SX1278 register
static esp_err_t lora_write_reg(
    uint8_t reg,
    uint8_t value)
{
    uint8_t tx[2] = {
        (uint8_t)(reg | 0x80),
        value
    };

    spi_transaction_t transaction = {
        .length = 16,
        .tx_buffer = tx
    };

    return spi_device_transmit(
        lora_spi,
        &transaction
    );
}


// Read one SX1278 register
static esp_err_t lora_read_reg(
    uint8_t reg,
    uint8_t *value)
{
    uint8_t tx[2] = {
        (uint8_t)(reg & 0x7F),
        0x00
    };

    uint8_t rx[2] = {0};

    spi_transaction_t transaction = {
        .length = 16,
        .tx_buffer = tx,
        .rx_buffer = rx
    };

    esp_err_t err = spi_device_transmit(
        lora_spi,
        &transaction
    );

    if (err == ESP_OK)
        *value = rx[1];

    return err;
}


// Initialize LoRa hardware
esp_err_t lora_init(void)
{
    spi_bus_config_t bus_config = {
        .miso_io_num = LORA_MISO,
        .mosi_io_num = LORA_MOSI,
        .sclk_io_num = LORA_SCK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 256
    };

    ESP_RETURN_ON_ERROR(
        spi_bus_initialize(
            SPI2_HOST,
            &bus_config,
            SPI_DMA_DISABLED
        ),
        TAG, "SPI initialization failed"
    );

    spi_device_interface_config_t dev_config = {
        .clock_speed_hz = 1000000,
        .mode = 0,
        .spics_io_num = LORA_NSS,
        .queue_size = 1
    };

    ESP_RETURN_ON_ERROR(
        spi_bus_add_device(
            SPI2_HOST,
            &dev_config,
            &lora_spi
        ),
        TAG, "SPI device configuration failed"
    );

    ESP_ERROR_CHECK(
        gpio_set_direction(
            LORA_RST,
            GPIO_MODE_OUTPUT
        )
    );

    gpio_set_level(LORA_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(20));

    gpio_set_level(LORA_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(20));

    uint8_t version = 0;

    ESP_RETURN_ON_ERROR(
        lora_read_reg(REG_VERSION, &version),
        TAG, "Version read failed"
    );

    if (version != 0x12)
    {
        ESP_LOGE(TAG,
            "SX1278 not detected: 0x%02X",
            version);

        return ESP_ERR_INVALID_RESPONSE;
    }

    // Enter sleep before selecting LoRa mode
    ESP_ERROR_CHECK(
        lora_write_reg(REG_OP_MODE, 0x00)
    );

    ESP_ERROR_CHECK(
        lora_write_reg(REG_OP_MODE, MODE_SLEEP)
    );

    // Set frequency to 433 MHz
    uint64_t frf =
        ((uint64_t)433000000 << 19) / 32000000;

    ESP_ERROR_CHECK(lora_write_reg(
        REG_FRF_MSB, (uint8_t)(frf >> 16)
    ));

    ESP_ERROR_CHECK(lora_write_reg(
        REG_FRF_MID, (uint8_t)(frf >> 8)
    ));

    ESP_ERROR_CHECK(lora_write_reg(
        REG_FRF_LSB, (uint8_t)frf
    ));

    // Configure FIFO memory
    ESP_ERROR_CHECK(lora_write_reg(
        REG_FIFO_TX_BASE_ADDR, 0x00
    ));

    ESP_ERROR_CHECK(lora_write_reg(
        REG_FIFO_RX_BASE_ADDR, 0x00
    ));

    // 125 kHz bandwidth, CR 4/5
    // Explicit header
    ESP_ERROR_CHECK(lora_write_reg(
        REG_MODEM_CONFIG_1, 0x72
    ));

    // SF7 and CRC enabled
    ESP_ERROR_CHECK(lora_write_reg(
        REG_MODEM_CONFIG_2, 0x74
    ));

    // Automatic gain control
    ESP_ERROR_CHECK(lora_write_reg(
        REG_MODEM_CONFIG_3, 0x04
    ));

    // PA_BOOST, nominal +10 dBm
    ESP_ERROR_CHECK(lora_write_reg(
        REG_PA_CONFIG, 0x88
    ));

    // Preamble length = 8
    ESP_ERROR_CHECK(lora_write_reg(
        REG_PREAMBLE_MSB, 0x00
    ));

    ESP_ERROR_CHECK(lora_write_reg(
        REG_PREAMBLE_LSB, 0x08
    ));

    ESP_ERROR_CHECK(lora_write_reg(
        REG_SYNC_WORD, 0x12
    ));

    ESP_ERROR_CHECK(lora_write_reg(
        REG_IRQ_FLAGS, 0xFF
    ));

    ESP_ERROR_CHECK(lora_write_reg(
        REG_OP_MODE, MODE_STANDBY
    ));

    ESP_LOGI(TAG, "SX1278 initialized");

    return ESP_OK;
}


// Transmit a LoRa packet
esp_err_t lora_send(
    const uint8_t *data,
    size_t length)
{
    if (data == NULL ||
        length == 0 ||
        length > 255)
    {
        return ESP_ERR_INVALID_ARG;
    }

    ESP_ERROR_CHECK(lora_write_reg(
        REG_OP_MODE, MODE_STANDBY
    ));

    ESP_ERROR_CHECK(lora_write_reg(
        REG_IRQ_FLAGS, 0xFF
    ));

    ESP_ERROR_CHECK(lora_write_reg(
        REG_FIFO_ADDR_PTR, 0x00
    ));

    // Write message into radio FIFO
    for (size_t i = 0; i < length; i++)
    {
        ESP_ERROR_CHECK(
            lora_write_reg(REG_FIFO, data[i])
        );
    }

    ESP_ERROR_CHECK(lora_write_reg(
        REG_PAYLOAD_LENGTH,
        (uint8_t)length
    ));

    // Start transmission
    ESP_ERROR_CHECK(lora_write_reg(
        REG_OP_MODE, MODE_TX
    ));

    int64_t start = esp_timer_get_time();

    while (1)
    {
        uint8_t flags = 0;

        ESP_ERROR_CHECK(
            lora_read_reg(REG_IRQ_FLAGS, &flags)
        );

        if (flags & IRQ_TX_DONE)
        {
            ESP_ERROR_CHECK(lora_write_reg(
                REG_IRQ_FLAGS, IRQ_TX_DONE
            ));

            ESP_ERROR_CHECK(lora_write_reg(
                REG_OP_MODE, MODE_STANDBY
            ));

            ESP_LOGI(TAG, "Packet transmitted");

            return ESP_OK;
        }

        // Transmission timeout: 2 seconds
        if (esp_timer_get_time() - start
                >= 2000000)
        {
            lora_write_reg(
                REG_OP_MODE, MODE_STANDBY
            );

            return ESP_ERR_TIMEOUT;
        }

        vTaskDelay(1);
    }
}


// Start continuous receive mode
esp_err_t lora_start_receive(void)
{
    ESP_ERROR_CHECK(lora_write_reg(
        REG_OP_MODE, MODE_STANDBY
    ));

    ESP_ERROR_CHECK(lora_write_reg(
        REG_IRQ_FLAGS, 0xFF
    ));

    return lora_write_reg(
        REG_OP_MODE,
        MODE_RX_CONTINUOUS
    );
}


// Receive a LoRa packet
int lora_receive(
    uint8_t *buffer,
    size_t max_length)
{
    if (buffer == NULL || max_length < 2)
        return -1;

    uint8_t flags = 0;

    ESP_ERROR_CHECK(
        lora_read_reg(REG_IRQ_FLAGS, &flags)
    );

    if (!(flags & IRQ_RX_DONE))
        return 0;

    // Pause reception while copying FIFO
    ESP_ERROR_CHECK(lora_write_reg(
        REG_OP_MODE, MODE_STANDBY
    ));

    int result = -1;

    if (!(flags & IRQ_CRC_ERROR))
    {
        uint8_t current_address;
        uint8_t packet_length;

        ESP_ERROR_CHECK(lora_read_reg(
            REG_FIFO_RX_CURRENT,
            &current_address
        ));

        ESP_ERROR_CHECK(lora_read_reg(
            REG_RX_NB_BYTES,
            &packet_length
        ));

        if (packet_length < max_length)
        {
            ESP_ERROR_CHECK(lora_write_reg(
                REG_FIFO_ADDR_PTR,
                current_address
            ));

            for (size_t i = 0;
                 i < packet_length; i++)
            {
                ESP_ERROR_CHECK(lora_read_reg(
                    REG_FIFO,
                    &buffer[i]
                ));
            }

            buffer[packet_length] = '\0';
            result = packet_length;
        }
    }

    ESP_ERROR_CHECK(lora_start_receive());

    return result;
}
