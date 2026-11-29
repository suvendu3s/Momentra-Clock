#include "clock_store.h"

#include <stddef.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"

/* write_lock serializes NVS transactions and compare-and-save operations.
 * state_lock protects only the in-memory copy, so readers do not wait for
 * flash writes. Writers acquire write_lock before taking state_lock. */
static SemaphoreHandle_t state_lock;
static SemaphoreHandle_t write_lock;
static clock_config_t current;
static clock_custom_gif_t current_gif;

/** Read an optional byte, retaining the caller's default if the key is absent.
 * @return ESP_OK for a value or missing key; otherwise the NVS error.
 */
static esp_err_t read_optional_u8(nvs_handle_t handle, const char *key, uint8_t *value)
{
    esp_err_t err = nvs_get_u8(handle, key, value);
    return err == ESP_ERR_NVS_NOT_FOUND ? ESP_OK : err;
}

static esp_err_t read_optional_timezone(nvs_handle_t handle, const char *key, char *value)
{
    char name[CLOCK_TIMEZONE_NAME_SIZE] = {0};
    size_t size = sizeof(name);
    esp_err_t err = nvs_get_str(handle, key, name, &size);
    if (err == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (err == ESP_OK) memcpy(value, name, sizeof(name));
    return err;
}

/* This prefix is the exact historical config_v1 blob layout. New options use
 * separate NVS keys so existing devices can retain their saved settings. */
typedef struct {
    uint8_t brightness;
    uint8_t font;
    uint8_t format_12h;
    uint8_t hourly_enabled;
    uint8_t hourly_pattern;
    clock_alarm_t alarms[CLOCK_ALARM_COUNT];
} clock_config_v1_t;

_Static_assert(offsetof(clock_config_t, feedback_enabled) == sizeof(clock_config_v1_t),
               "legacy config layout changed");

esp_err_t clock_store_init(void)
{
    state_lock = xSemaphoreCreateMutex();
    write_lock = xSemaphoreCreateMutex();
    if (!state_lock || !write_lock) {
        if (state_lock) {
            vSemaphoreDelete(state_lock);
            state_lock = NULL;
        }
        if (write_lock) {
            vSemaphoreDelete(write_lock);
            write_lock = NULL;
        }
        return ESP_ERR_NO_MEM;
    }

    nvs_handle_t handle;
    esp_err_t err = nvs_open("clock", NVS_READONLY, &handle);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        clock_config_defaults(&current);
        return ESP_OK;
    }
    if (err != ESP_OK) {
        return err;
    }
    clock_config_defaults(&current);
    size_t size = sizeof(clock_config_v1_t);
    err = nvs_get_blob(handle, "config_v1", &current, &size);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        err = ESP_OK;
    } else if (err == ESP_OK && size != sizeof(clock_config_v1_t)) {
        err = ESP_ERR_INVALID_STATE;
    }
    if (err == ESP_OK) {
        err = read_optional_u8(handle, "feedback", &current.feedback_enabled);
    }
    if (err == ESP_OK) err = read_optional_u8(handle, "colon_blink", &current.colon_blink);
    if (err == ESP_OK) err = read_optional_u8(handle, "seconds_anim", &current.seconds_animation);
    if (err == ESP_OK) err = read_optional_timezone(handle, "tz_primary", current.timezone_primary);
    if (err == ESP_OK) err = read_optional_timezone(handle, "tz_secondary", current.timezone_secondary);
    if (err == ESP_OK) err = read_optional_u8(handle, "tz2_enabled", &current.timezone_secondary_enabled);
    if (err == ESP_OK) err = read_optional_u8(handle, "magic_enabled", &current.magic_enabled);
    if (err == ESP_OK) err = read_optional_u8(handle, "magic_pwm", &current.magic_pwm);
    if (err == ESP_OK) err = read_optional_u8(handle, "quiet_en", &current.quiet_enabled);
    if (err == ESP_OK) err = read_optional_u8(handle, "quiet_start", &current.quiet_start_hour);
    if (err == ESP_OK) err = read_optional_u8(handle, "quiet_end", &current.quiet_end_hour);
    if (err == ESP_OK) err = read_optional_u8(handle, "alarm_vol", &current.alarm_volume);
    if (err == ESP_OK) err = read_optional_u8(handle, "chime_vol", &current.chime_volume);
    if (err == ESP_OK) err = read_optional_u8(handle, "night_bright", &current.night_brightness);
    if (err == ESP_OK) err = read_optional_u8(handle, "digit_trans", &current.digit_transition);
    if (err == ESP_OK) err = read_optional_u8(handle, "disp_mode", &current.display_mode);
    if (err == ESP_OK) err = read_optional_u8(handle, "gif_scene", &current.gif_scene);
    memset(&current_gif, 0, sizeof(current_gif));
    if (err == ESP_OK) {
        size_t gif_size = sizeof(current_gif);
        esp_err_t gerr = nvs_get_blob(handle, "custom_gif", &current_gif, &gif_size);
        if (gerr == ESP_ERR_NVS_NOT_FOUND ||
            (gerr == ESP_OK && (gif_size < 2 || current_gif.count > CLOCK_CUSTOM_GIF_MAX_FRAMES))) {
            memset(&current_gif, 0, sizeof(current_gif));
        } else if (gerr != ESP_OK) {
            err = gerr;
        }
    }
    nvs_close(handle);
    if (err != ESP_OK) {
        return err;
    }
    return clock_config_valid(&current) ? ESP_OK : ESP_ERR_INVALID_STATE;
}

void clock_store_get(clock_config_t *config)
{
    xSemaphoreTake(state_lock, portMAX_DELAY);
    *config = current;
    xSemaphoreGive(state_lock);
}

/** Persist a changed snapshot and publish it only after a successful commit.
 * Caller holds write_lock. Identical settings do not cause a flash write.
 */
static esp_err_t commit_update(const clock_config_t *old, const clock_config_t *config)
{
    if (memcmp(old, config, sizeof(*old)) == 0) {
        return ESP_OK;
    }

    nvs_handle_t handle;
    esp_err_t err = nvs_open("clock", NVS_READWRITE, &handle);
    if (err == ESP_OK) {
        if (memcmp(old, config, sizeof(clock_config_v1_t)) != 0) {
            err = nvs_set_blob(handle, "config_v1", config, sizeof(clock_config_v1_t));
        }
        if (err == ESP_OK && old->feedback_enabled != config->feedback_enabled) {
            err = nvs_set_u8(handle, "feedback", config->feedback_enabled);
        }
        if (err == ESP_OK && old->colon_blink != config->colon_blink) {
            err = nvs_set_u8(handle, "colon_blink", config->colon_blink);
        }
        if (err == ESP_OK && old->seconds_animation != config->seconds_animation) {
            err = nvs_set_u8(handle, "seconds_anim", config->seconds_animation);
        }
        if (err == ESP_OK && strcmp(old->timezone_primary, config->timezone_primary) != 0) {
            err = nvs_set_str(handle, "tz_primary", config->timezone_primary);
        }
        if (err == ESP_OK && strcmp(old->timezone_secondary, config->timezone_secondary) != 0) {
            err = nvs_set_str(handle, "tz_secondary", config->timezone_secondary);
        }
        if (err == ESP_OK && old->timezone_secondary_enabled != config->timezone_secondary_enabled) {
            err = nvs_set_u8(handle, "tz2_enabled", config->timezone_secondary_enabled);
        }
        if (err == ESP_OK && old->magic_enabled != config->magic_enabled) {
            err = nvs_set_u8(handle, "magic_enabled", config->magic_enabled);
        }
        if (err == ESP_OK && old->magic_pwm != config->magic_pwm) {
            err = nvs_set_u8(handle, "magic_pwm", config->magic_pwm);
        }
        if (err == ESP_OK && old->quiet_enabled != config->quiet_enabled) {
            err = nvs_set_u8(handle, "quiet_en", config->quiet_enabled);
        }
        if (err == ESP_OK && old->quiet_start_hour != config->quiet_start_hour) {
            err = nvs_set_u8(handle, "quiet_start", config->quiet_start_hour);
        }
        if (err == ESP_OK && old->quiet_end_hour != config->quiet_end_hour) {
            err = nvs_set_u8(handle, "quiet_end", config->quiet_end_hour);
        }
        if (err == ESP_OK && old->alarm_volume != config->alarm_volume) {
            err = nvs_set_u8(handle, "alarm_vol", config->alarm_volume);
        }
        if (err == ESP_OK && old->chime_volume != config->chime_volume) {
            err = nvs_set_u8(handle, "chime_vol", config->chime_volume);
        }
        if (err == ESP_OK && old->night_brightness != config->night_brightness) {
            err = nvs_set_u8(handle, "night_bright", config->night_brightness);
        }
        if (err == ESP_OK && old->digit_transition != config->digit_transition) {
            err = nvs_set_u8(handle, "digit_trans", config->digit_transition);
        }
        if (err == ESP_OK && old->display_mode != config->display_mode) {
            err = nvs_set_u8(handle, "disp_mode", config->display_mode);
        }
        if (err == ESP_OK && old->gif_scene != config->gif_scene) {
            err = nvs_set_u8(handle, "gif_scene", config->gif_scene);
        }
        if (err == ESP_OK) {
            err = nvs_commit(handle);
        }
        nvs_close(handle);
    }
    if (err == ESP_OK) {
        xSemaphoreTake(state_lock, portMAX_DELAY);
        current = *config;
        xSemaphoreGive(state_lock);
    }
    return err;
}

/** Serialize a validated update; expected, when non-NULL, detects stale writers. */
static esp_err_t store_update(const clock_config_t *expected, const clock_config_t *config)
{
    if (!clock_config_valid(config)) {
        return ESP_ERR_INVALID_ARG;
    }
    xSemaphoreTake(write_lock, portMAX_DELAY);
    clock_config_t old;
    clock_store_get(&old);
    esp_err_t err;
    if (expected && memcmp(&old, expected, sizeof(old)) != 0) {
        err = ESP_ERR_INVALID_STATE;
    } else {
        err = commit_update(&old, config);
    }
    xSemaphoreGive(write_lock);
    return err;
}

esp_err_t clock_store_set(const clock_config_t *config)
{
    return store_update(NULL, config);
}

esp_err_t clock_store_set_if_unchanged(const clock_config_t *expected,
                                       const clock_config_t *config)
{
    if (!expected) {
        return ESP_ERR_INVALID_ARG;
    }
    return store_update(expected, config);
}

esp_err_t clock_store_claim_alarms(const clock_config_t *expected, uint8_t candidates,
                                   uint8_t *claimed, unsigned *duration_seconds)
{
    if (!expected || !claimed || !duration_seconds) return ESP_ERR_INVALID_ARG;
    *claimed = 0;
    *duration_seconds = 0;
    xSemaphoreTake(write_lock, portMAX_DELAY);
    clock_config_t old;
    clock_store_get(&old);
    clock_config_t updated = old;
    if (strcmp(old.timezone_primary, expected->timezone_primary) != 0) {
        xSemaphoreGive(write_lock);
        return ESP_OK;
    }
    uint8_t matching = 0;
    unsigned duration = 0;
    /* Recheck enabled/time against current settings before claiming. Persist
     * disabled one-shot alarms before returning them to the buzzer task. */
    for (unsigned i = 0; i < CLOCK_ALARM_COUNT; ++i) {
        clock_alarm_t *alarm = &updated.alarms[i];
        if (!(candidates & (1U << i)) || !alarm->enabled ||
            alarm->hour != expected->alarms[i].hour ||
            alarm->minute != expected->alarms[i].minute) {
            continue;
        }
        matching |= 1U << i;
        if (alarm->duration_seconds > duration) duration = alarm->duration_seconds;
        if (alarm->repeat == ALARM_ONCE) alarm->enabled = 0;
    }
    esp_err_t err = commit_update(&old, &updated);
    if (err == ESP_OK) {
        *claimed = matching;
        *duration_seconds = duration;
    }
    xSemaphoreGive(write_lock);
    return err;
}

void clock_store_get_gif(clock_custom_gif_t *out)
{
    if (!out) return;
    xSemaphoreTake(state_lock, portMAX_DELAY);
    *out = current_gif;
    xSemaphoreGive(state_lock);
}

esp_err_t clock_store_set_gif(const clock_custom_gif_t *gif)
{
    if (!gif || gif->count > CLOCK_CUSTOM_GIF_MAX_FRAMES ||
        (gif->count > 0 && (gif->fps < 1 || gif->fps > 25))) {
        return ESP_ERR_INVALID_ARG;
    }
    clock_custom_gif_t clean = {0};
    clean.count = gif->count;
    clean.fps = gif->count ? gif->fps : 0;
    if (gif->count > 0) {
        memcpy(clean.frames, gif->frames, (size_t)gif->count * sizeof(clock_frame_t));
    }
    size_t save_size = 2U + (size_t)clean.count * sizeof(clock_frame_t);
    xSemaphoreTake(write_lock, portMAX_DELAY);
    nvs_handle_t handle;
    esp_err_t err = nvs_open("clock", NVS_READWRITE, &handle);
    if (err == ESP_OK) {
        err = nvs_set_blob(handle, "custom_gif", &clean, save_size);
        if (err == ESP_OK) err = nvs_commit(handle);
        nvs_close(handle);
    }
    if (err == ESP_OK) {
        xSemaphoreTake(state_lock, portMAX_DELAY);
        current_gif = clean;
        xSemaphoreGive(state_lock);
    }
    xSemaphoreGive(write_lock);
    return err;
}
