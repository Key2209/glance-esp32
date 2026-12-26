#include "weather.h"
#include "weather_data.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include <stdio.h>
#include <string.h>

enum { REFRESH_SECONDS = 900, MANUAL_SECONDS = 30, MAX_BACKOFF = 1800 };
enum { MIN_TIME = 1704067200 };
typedef enum { FETCH_OK, NO_LOCATION, NO_FORECAST } fetch_status_t;
typedef struct {
    uint32_t generation;
    weather_sample_t sample;
    bool persist;
} request_t;
typedef struct {
    uint32_t generation;
    weather_sample_t sample;
    weather_place_t place;
    fetch_status_t status;
} result_t;
typedef struct {
    weather_sample_t sample;
    int64_t next;
    unsigned retry;
    fetch_status_t status;
    bool cached;
} city_state_t;

static const char *const keys[] = {"shanghai", "hangzhou", "shenzhen", "auto"};
static city_state_t cities[CITY_COUNT];
static weather_place_t auto_place;
static int sun_city = -1;
static QueueHandle_t requests, results;
static bool pending, manual, available;
static uint32_t generation;

static bool load(int city, weather_sample_t *sample)
{
    nvs_handle_t handle;
    if (nvs_open("weather", NVS_READONLY, &handle) != ESP_OK) return false;
    size_t size = sizeof(*sample);
    esp_err_t err = nvs_get_blob(handle, keys[city], sample, &size);
    nvs_close(handle);
    return err == ESP_OK && size == sizeof(*sample) && sample->version == WEATHER_V1 &&
        sample->city == city && sample->observed > MIN_TIME && sample->location[0] &&
        memchr(sample->location, '\0', sizeof(sample->location)) && weather_code_description(sample->code) &&
        sample->temperature >= -100 && sample->temperature <= 70;
}

static void save(const weather_sample_t *sample)
{
    nvs_handle_t handle;
    esp_err_t err = nvs_open("weather", NVS_READWRITE, &handle);
    if (err == ESP_OK) {
        err = nvs_set_blob(handle, keys[sample->city], sample, sizeof(*sample));
        if (err == ESP_OK) err = nvs_commit(handle);
        nvs_close(handle);
    }
    if (err != ESP_OK) ESP_LOGW("weather", "Cache write failed: %s", esp_err_to_name(err));
}

static bool fetch(const char *url, char *body, int capacity)
{
    esp_http_client_config_t config = {
        .url = url,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .disable_auto_redirect = true,
        .timeout_ms = 8000,
        .user_agent = "weather-client",
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return false;
    bool success = false;
    if (esp_http_client_open(client, 0) == ESP_OK) {
        int64_t length = esp_http_client_fetch_headers(client);
        if (length >= 0 && length < capacity && esp_http_client_get_status_code(client) == 200) {
            int size = esp_http_client_read_response(client, body, capacity);
            if (size > 0 && size < capacity && (!length || size == length) &&
                esp_http_client_is_complete_data_received(client)) {
                body[size] = 0;
                success = true;
            }
        }
        esp_http_client_close(client);
    }
    esp_http_client_cleanup(client);
    return success;
}

static fetch_status_t query(result_t *result)
{
    static char body[4096];
    static weather_place_t automatic;
    static int64_t lookup_due;
    static uint32_t location_generation;
    weather_sample_t *sample = &result->sample;
    result->place = weather_places[sample->city];
    if (sample->city == AUTO_CITY) {
        int64_t now = esp_timer_get_time() / 1000000;
        if (now >= lookup_due || location_generation != result->generation) {
            if (!fetch("https://ipwho.is/?fields=success,city,latitude,longitude&lang=zh-CN",
                       body, sizeof(body)) || !weather_parse_place(body, &automatic))
                return NO_LOCATION;
            lookup_due = now + 6 * 3600;
            location_generation = result->generation;
        }
        result->place = automatic;
    }
    char url[200];
    snprintf(url, sizeof(url), "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f"
             "&current=temperature_2m,weather_code&timeformat=unixtime", result->place.latitude, result->place.longitude);
    if (!fetch(url, body, sizeof(body)) || !weather_parse_current(body, time(NULL), sample))
        return NO_FORECAST;
    strlcpy(sample->location, result->place.city, sizeof(sample->location));
    return FETCH_OK;
}

static void worker(void *argument)
{
    (void)argument;
    request_t request;
    while (xQueueReceive(requests, &request, portMAX_DELAY) == pdTRUE) {
        if (request.persist) {
            weather_sample_t previous;
            if (!load(request.sample.city, &previous) || previous.observed != request.sample.observed ||
                strcmp(previous.location, request.sample.location) != 0)
                save(&request.sample);
            continue;
        }
        result_t result = {.generation = request.generation, .sample.city = request.sample.city};
        result.status = query(&result);
        if (result.status != FETCH_OK)
            ESP_LOGW("weather", "%s request failed", result.status == NO_LOCATION ? "Location" : "Forecast");
        xQueueOverwrite(results, &result);
    }
    vTaskDelete(NULL);
}

void weather_init(void)
{
    for (int city = 0; city < CITY_COUNT; ++city) {
        weather_sample_t previous;
        if (load(city, &previous)) {
            cities[city].sample = previous;
            cities[city].cached = true;
        }
    }
    requests = xQueueCreate(2, sizeof(request_t));
    results = xQueueCreate(1, sizeof(result_t));
    available = requests && results && xTaskCreate(worker, "weather", 12288, NULL, 3, NULL) == pdPASS;
    if (!available) {
        if (requests) vQueueDelete(requests);
        if (results) vQueueDelete(results);
        ESP_LOGW("weather", "Worker unavailable");
    }
}

void weather_refresh(void)
{
    ++generation;
    manual = true;
}

static bool new_connection(const radio_state_t *wifi, bool online)
{
    static bool connected;
    static char previous_name[RADIO_NAME_SIZE], previous_ip[16];
    if (!online) {
        connected = false;
        return false;
    }
    if (connected && !strcmp(previous_name, wifi->current.name) && !strcmp(previous_ip, wifi->ip))
        return false;
    connected = true;
    strlcpy(previous_name, wifi->current.name, sizeof(previous_name));
    strlcpy(previous_ip, wifi->ip, sizeof(previous_ip));
    return true;
}

static bool update_sun(desk_model_t *model, time_t now)
{
    static time_t last_minute;
    static int last_day, last_offset;
    if (model->local_minute < 0) {
        sun_city = -1;
        return false;
    }
    if (sun_city == model->city && last_minute == now / 60) return false;
    last_minute = now / 60;
    struct tm local, utc;
    if (!localtime_r(&now, &local) || !gmtime_r(&now, &utc)) return false;
    const int day = local.tm_year * 366 + local.tm_yday;
    int offset = (local.tm_hour - utc.tm_hour) * 60 + local.tm_min - utc.tm_min;
    if (local.tm_mday != utc.tm_mday) offset += offset < 0 ? 1440 : -1440;
    if (sun_city == model->city && day == last_day && offset == last_offset) return false;
    sun_city = model->city;
    last_day = day;
    last_offset = offset;
    const weather_place_t *place = model->city == AUTO_CITY ? &auto_place : &weather_places[model->city];
    weather_sun_times(place, &local, offset, &model->sunrise_minute, &model->sunset_minute);
    return true;
}

static bool publish(desk_model_t *model, const city_state_t *state, const char *reason, bool online)
{
    const weather_sample_t *sample = &state->sample;
    bool valid = sample->version == WEATHER_V1;
    const int code = valid ? sample->code : -1;
    bool cached = valid && (!online || state->cached);
    desk_weather_t icon = !valid ? DESK_NO_WEATHER : sample->code >= 51 ? DESK_RAIN : DESK_CLEAR;
    const char *summary = valid ? weather_code_description(sample->code) : reason;
    const char *place = valid ? sample->location : weather_places[model->city].city;
    char stamp[sizeof(model->updated)] = "--:--";
    if (valid) {
        time_t measured = sample->observed;
        struct tm converted;
        if (localtime_r(&measured, &converted))
            strftime(stamp, sizeof(stamp), cached ? "%m-%d %H:%M" : "%H:%M", &converted);
    }
    if (model->weather == icon && model->weather_code == code && model->weather_cached == cached &&
        model->temperature_c == sample->temperature && !strcmp(model->updated, stamp) &&
        !strcmp(model->location, place) && !strcmp(model->weather_summary, summary)) return false;
    model->weather = icon;
    model->weather_code = code;
    model->weather_cached = cached;
    model->temperature_c = sample->temperature;
    strlcpy(model->updated, stamp, sizeof(model->updated));
    strlcpy(model->location, place, sizeof(model->location));
    strlcpy(model->weather_summary, summary, sizeof(model->weather_summary));
    return true;
}

bool weather_poll(desk_model_t *model, bool wifi_connected)
{
    static int64_t earliest;
    if (model->city < 0 || model->city >= CITY_COUNT) return false;
    const int64_t now = esp_timer_get_time() / 1000000;
    const time_t epoch = time(NULL);
    const bool trusted = !model->clock_estimated && epoch > MIN_TIME;
    const bool online = available && wifi_connected && trusted;
    const bool reconnected = new_connection(&model->radios[RADIO_WIFI], online);
    if (reconnected) ++generation;
    for (int city = 0; city < CITY_COUNT; ++city) {
        city_state_t *entry = &cities[city];
        if (trusted && entry->sample.version && !weather_cache_valid(entry->sample.observed, epoch))
            entry->sample = (weather_sample_t){0};
        if (!online || reconnected) entry->cached = true;
        if (reconnected) {
            entry->retry = 0;
            entry->next = 0;
            entry->status = FETCH_OK;
        }
    }
    result_t result;
    if (pending && xQueueReceive(results, &result, 0) == pdTRUE) {
        pending = false;
        if (online && result.generation == generation) {
            city_state_t *target = &cities[result.sample.city];
            if (result.sample.city == AUTO_CITY && result.status != NO_LOCATION &&
                (!auto_place.city[0] || result.place.latitude != auto_place.latitude ||
                 result.place.longitude != auto_place.longitude)) {
                auto_place = result.place;
                if (sun_city == AUTO_CITY) sun_city = -1;
            }
            if (result.status == FETCH_OK && !weather_cache_valid(result.sample.observed, epoch))
                result.status = NO_FORECAST;
            target->status = result.status;
            if (result.status == FETCH_OK) {
                target->sample = result.sample;
                target->retry = 0;
                target->cached = false;
                target->next = now + REFRESH_SECONDS;
                request_t write = {.persist = true, .sample = result.sample};
                xQueueSend(requests, &write, 0);
            } else {
                target->cached = true;
                target->retry = target->retry ? 2 * target->retry : MANUAL_SECONDS;
                if (target->retry > MAX_BACKOFF) target->retry = MAX_BACKOFF;
                target->next = now + target->retry;
            }
        }
    }
    city_state_t *state = &cities[model->city];
    if (online && !pending && now >= earliest && (manual || now >= state->next)) {
        request_t request = {.generation = generation, .sample.city = model->city};
        if (xQueueSend(requests, &request, 0) == pdTRUE) {
            manual = false;
            pending = true;
            earliest = now + MANUAL_SECONDS;
            state->status = FETCH_OK;
        }
    }
    const char *reason = !available ? "服务不可用" : !wifi_connected ? "等待网络" :
        !trusted ? "等待校时" : state->status == NO_LOCATION ? "定位失败" :
        state->status == NO_FORECAST ? "更新失败" : "正在更新";
    const bool sun_changed = update_sun(model, epoch);
    return publish(model, state, reason, online) || sun_changed;
}
