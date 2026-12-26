#include "usb_screen.h"
#include "packet.h"
#include "driver/jpeg_decode.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#if CONFIG_GLANCE_SCREEN_SERIAL
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#endif
#if CONFIG_GLANCE_SCREEN_VENDOR
#include "vendor.h"
#endif

enum { RGB_BYTES = SCREEN_WIDTH * SCREEN_HEIGHT * 2, INPUTS = 3, OUTPUTS = 2 };
typedef struct {
    uint8_t *data;
    unsigned session;
    size_t size;
    uint16_t number;
} frame_t;

static const char *const tag = "glance.screen";
static QueueHandle_t empty, compressed, available, ready;
static TaskHandle_t reader;
static jpeg_decoder_handle_t decoder;
static atomic_uint requested, failed, mounted, live;
static frame_t displayed;

static bool open_port(screen_source_t source)
{
#if CONFIG_GLANCE_SCREEN_VENDOR
    if (source == SCREEN_VENDOR) return vendor_start();
#endif
#if CONFIG_GLANCE_SCREEN_SERIAL
    if (source == SCREEN_SERIAL) {
        usb_serial_jtag_driver_config_t config = {.rx_buffer_size = 16384, .tx_buffer_size = 1024};
        if (usb_serial_jtag_driver_install(&config) != ESP_OK) return false;
        usb_serial_jtag_vfs_use_driver();
        return true;
    }
#endif
    return false;
}

static void close_port(screen_source_t source)
{
#if CONFIG_GLANCE_SCREEN_VENDOR
    if (source == SCREEN_VENDOR) vendor_stop();
#endif
#if CONFIG_GLANCE_SCREEN_SERIAL
    if (source == SCREEN_SERIAL) {
        usb_serial_jtag_vfs_use_nonblocking();
        usb_serial_jtag_driver_uninstall();
    }
#endif
}

static int read_port(screen_source_t source, uint8_t *bytes, size_t size, unsigned session)
{
#if CONFIG_GLANCE_SCREEN_VENDOR
    if (source == SCREEN_VENDOR) {
        unsigned count = vendor_read(bytes, size);
        atomic_store(&mounted, vendor_mounted() ? session : 0);
        return count;
    }
#endif
#if CONFIG_GLANCE_SCREEN_SERIAL
    if (source == SCREEN_SERIAL) {
        atomic_store(&mounted, session);
        return usb_serial_jtag_read_bytes(bytes, size, pdMS_TO_TICKS(15));
    }
#endif
    return 0;
}

static void receive_task(void *context)
{
    (void)context;
    static uint8_t bytes[1024];
    for (;;) {
        unsigned session = atomic_load(&requested);
        screen_source_t source = session & 3;
        if (source == SCREEN_LOCAL || session == atomic_load(&failed)) {
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            continue;
        }
        if (!open_port(source)) {
            ESP_LOGE(tag, "USB source %d unavailable", source);
            atomic_store(&failed, session);
            continue;
        }
        ESP_LOGI(tag, "Waiting for %dx%d JPEG over %s", SCREEN_WIDTH, SCREEN_HEIGHT,
                 source == SCREEN_SERIAL ? "Serial/JTAG" : "USB HS");
        screen_packet_t packet = {0};
        frame_t input = {0};
        int64_t last_byte = 0;
        while (session == atomic_load(&requested)) {
            if (!input.data) {
                if (xQueueReceive(empty, &input, pdMS_TO_TICKS(20)) != pdPASS) continue;
                packet = (screen_packet_t){0};
                last_byte = 0;
            }
            int count = read_port(source, bytes, sizeof(bytes), session);
            if (count <= 0) continue;
            int64_t now = esp_timer_get_time();
            if (now - last_byte > 1000000) packet = (screen_packet_t){0};
            last_byte = now;
            size_t offset = 0;
            while (offset < (size_t)count) {
                offset += screen_packet_read(&packet, input.data, bytes + offset, count - offset);
                if (!packet.length || packet.received != packet.length) continue;
                input.session = session;
                input.size = packet.length;
                input.number = packet.number;
                if (xQueueSend(compressed, &input, 0) != pdPASS)
                    xQueueSend(empty, &input, 0);
                input = (frame_t){0};
                packet = (screen_packet_t){0};
            }
        }
        if (input.data) xQueueSend(empty, &input, 0);
        close_port(source);
        if (atomic_load(&mounted) == session) atomic_store(&mounted, 0);
        if (atomic_load(&live) == session) atomic_store(&live, 0);
        ESP_LOGI(tag, "USB screen stopped");
    }
}

static bool decode(const frame_t *input, uint8_t *pixels)
{
    static const jpeg_decode_cfg_t format = {
        .output_format = JPEG_DECODE_OUT_FORMAT_RGB565,
        .rgb_order = JPEG_DEC_RGB_ELEMENT_ORDER_BGR,
        .conv_std = JPEG_YUV_RGB_CONV_STD_BT601,
    };
    jpeg_decode_picture_info_t info;
    if (input->size < 64 || input->data[0] != 0xff || input->data[1] != 0xd8 ||
        jpeg_decoder_get_info(input->data, input->size, &info) != ESP_OK ||
        info.width != SCREEN_WIDTH || info.height != SCREEN_HEIGHT) return false;
    uint32_t written = 0;
    return jpeg_decoder_process(decoder, &format, input->data, input->size,
                                pixels, RGB_BYTES, &written) == ESP_OK && written == RGB_BYTES;
}

static void decode_task(void *context)
{
    (void)context;
    for (;;) {
        frame_t input, output;
        xQueueReceive(compressed, &input, portMAX_DELAY);
        if (input.session == atomic_load(&requested) && xQueueReceive(available, &output, 0)) {
            output.session = input.session;
            output.number = input.number;
            if (!decode(&input, output.data) || !xQueueSend(ready, &output, 0))
                xQueueSend(available, &output, 0);
        }
        xQueueSend(empty, &input, 0);
    }
}

static bool allocate_frames(QueueHandle_t queue, int count, size_t size, jpeg_dec_buffer_alloc_direction_t direction)
{
    jpeg_decode_memory_alloc_cfg_t config = {.buffer_direction = direction};
    for (int index = 0; index < count; ++index) {
        size_t allocated;
        frame_t frame = {.data = jpeg_alloc_decoder_mem(size, &config, &allocated)};
        if (!frame.data) return false;
        xQueueSend(queue, &frame, 0);
    }
    return true;
}

static void free_queue(QueueHandle_t queue)
{
    if (!queue) return;
    frame_t frame;
    while (xQueueReceive(queue, &frame, 0)) free(frame.data);
    vQueueDelete(queue);
}

unsigned usb_screen_init(void)
{
    const jpeg_decode_engine_cfg_t config = {.timeout_ms = 100};
    TaskHandle_t worker = NULL;
    empty = xQueueCreate(INPUTS, sizeof(frame_t));
    compressed = xQueueCreate(INPUTS, sizeof(frame_t));
    available = xQueueCreate(OUTPUTS, sizeof(frame_t));
    ready = xQueueCreate(1, sizeof(frame_t));
    if (!empty || !compressed || !available || !ready ||
        !allocate_frames(empty, INPUTS, SCREEN_MAX_JPEG, JPEG_DEC_ALLOC_INPUT_BUFFER) ||
        !allocate_frames(available, OUTPUTS, RGB_BYTES, JPEG_DEC_ALLOC_OUTPUT_BUFFER) ||
        jpeg_new_decoder_engine(&config, &decoder) != ESP_OK ||
        xTaskCreate(decode_task, "screen_decode", 6144, NULL, 4, &worker) != pdPASS ||
        xTaskCreatePinnedToCore(receive_task, "screen_rx", 6144, NULL, 5, &reader, 1) != pdPASS) {
        if (worker) vTaskDelete(worker);
        if (decoder) jpeg_del_decoder_engine(decoder);
        free_queue(empty);
        free_queue(compressed);
        free_queue(available);
        free_queue(ready);
        ESP_LOGW(tag, "USB screen unavailable; keeping local desktop");
        return 0;
    }
    unsigned sources = 0;
#if CONFIG_GLANCE_SCREEN_SERIAL
    sources |= SCREEN_SERIAL;
#endif
#if CONFIG_GLANCE_SCREEN_VENDOR
    sources |= SCREEN_VENDOR;
#endif
    return sources;
}

void usb_screen_select(screen_source_t source)
{
    unsigned generation = (atomic_load(&requested) & ~3U) + 4;
    atomic_store(&requested, generation | source);
    if (reader) xTaskNotifyGive(reader);
}

screen_phase_t usb_screen_status(void)
{
    unsigned session = atomic_load(&requested);
    if ((session & 3) == SCREEN_LOCAL) return SCREEN_WAITING;
    if (session == atomic_load(&failed)) return SCREEN_ERROR;
    if (session == atomic_load(&live)) return SCREEN_LIVE;
    return session == atomic_load(&mounted) ? SCREEN_MOUNTED : SCREEN_WAITING;
}

const uint16_t *usb_screen_take(void)
{
    frame_t next;
    if (!xQueueReceive(ready, &next, 0)) return NULL;
    if (next.session != atomic_load(&requested)) {
        xQueueSend(available, &next, 0);
        return NULL;
    }
    if (displayed.data) xQueueSend(available, &displayed, 0);
    displayed = next;
    atomic_store(&live, next.session);
    return (const uint16_t *)next.data;
}
