// Bad Apple on ESP32-S3 + ST7735 (160x128 landscape)
// Reads 1-bit 160x120 frames from the "frames" flash partition.
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_partition.h"
#include "esp_heap_caps.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"

#define PIN_CS   9
#define PIN_DC   10
#define PIN_MOSI 11
#define PIN_SCK  12
#define PIN_RST  14

#define W 160
#define H 128
#define VH 120
#define FRAME_BYTES 2400
#define FRAME_COUNT 3481
#define FRAME_US 66667

static const char *TAG = "bad_apple";
static esp_lcd_panel_io_handle_t io;

static void cmd(int c, const uint8_t *d, size_t n)
{
    ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(io, c, d, n));
}
#define CMD(c, ...) do { const uint8_t d_[] = { __VA_ARGS__ }; cmd(c, d_, sizeof d_); } while (0)

static void lcd_init(void)
{
    gpio_config_t g = { .pin_bit_mask = 1ULL << PIN_RST, .mode = GPIO_MODE_OUTPUT };
    gpio_config(&g);
    gpio_set_level(PIN_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(50));
    gpio_set_level(PIN_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(150));

    spi_bus_config_t bus = {
        .mosi_io_num = PIN_MOSI, .miso_io_num = -1, .sclk_io_num = PIN_SCK,
        .quadwp_io_num = -1, .quadhd_io_num = -1,
        .max_transfer_sz = W * H * 2 + 16,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_spi_config_t cfg = {
        .dc_gpio_num = PIN_DC, .cs_gpio_num = PIN_CS,
        .pclk_hz = 40 * 1000 * 1000,
        .lcd_cmd_bits = 8, .lcd_param_bits = 8,
        .spi_mode = 0, .trans_queue_depth = 4,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &cfg, &io));

    cmd(0x01, NULL, 0);                       // software reset
    vTaskDelay(pdMS_TO_TICKS(150));
    cmd(0x11, NULL, 0);                       // sleep out
    vTaskDelay(pdMS_TO_TICKS(150));
    CMD(0xB1, 0x01, 0x2C, 0x2D);
    CMD(0xB2, 0x01, 0x2C, 0x2D);
    CMD(0xB3, 0x01, 0x2C, 0x2D, 0x01, 0x2C, 0x2D);
    CMD(0xB4, 0x07);
    CMD(0xC0, 0xA2, 0x02, 0x84);
    CMD(0xC1, 0xC5);
    CMD(0xC2, 0x0A, 0x00);
    CMD(0xC3, 0x8A, 0x2A);
    CMD(0xC4, 0x8A, 0xEE);
    CMD(0xC5, 0x0E);
    cmd(0x20, NULL, 0);                       // inversion off
    CMD(0x36, 0x60);                          // landscape (same value as pico_chat)
    CMD(0x3A, 0x05);                          // 16-bit color
    CMD(0xE0, 0x02, 0x1C, 0x07, 0x12, 0x37, 0x32, 0x29, 0x2D, 0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10);
    CMD(0xE1, 0x03, 0x1D, 0x07, 0x06, 0x2E, 0x2C, 0x29, 0x2D, 0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10);
    cmd(0x13, NULL, 0);                       // normal display mode
    cmd(0x29, NULL, 0);                       // display on
    CMD(0x2A, 0x00, 0x00, 0x00, W - 1);       // column window
    CMD(0x2B, 0x00, 0x00, 0x00, H - 1);       // row window
}

void app_main(void)
{
    const esp_partition_t *part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, 0x40, "frames");
    if (!part) {
        ESP_LOGE(TAG, "frames partition not found");
        return;
    }
    ESP_LOGI(TAG, "frames partition: %u bytes", (unsigned)part->size);

    lcd_init();

    uint16_t *buf = heap_caps_malloc(W * H * 2, MALLOC_CAP_DMA);
    uint8_t *frame = malloc(FRAME_BYTES);
    if (!buf || !frame) {
        ESP_LOGE(TAG, "out of memory");
        return;
    }
    memset(buf, 0, W * H * 2);

    int n = 0;
    int64_t next = esp_timer_get_time();
    while (1) {
        ESP_ERROR_CHECK(esp_partition_read(part, (size_t)n * FRAME_BYTES, frame, FRAME_BYTES));
        for (int y = 0; y < VH; y++) {
            uint16_t *row = buf + (y + (H - VH) / 2) * W;
            for (int x = 0; x < W; x++) {
                row[x] = (frame[y * (W / 8) + (x >> 3)] & (0x80 >> (x & 7))) ? 0xFFFF : 0x0000;
            }
        }
        ESP_ERROR_CHECK(esp_lcd_panel_io_tx_color(io, 0x2C, buf, W * H * 2));

        n = (n + 1) % FRAME_COUNT;
        next += FRAME_US;
        int64_t wait = next - esp_timer_get_time();
        if (wait > 0) {
            vTaskDelay(pdMS_TO_TICKS(wait / 1000));
        } else {
            next = esp_timer_get_time();
        }
    }
}
