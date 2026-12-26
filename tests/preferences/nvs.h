#pragma once
#include <stddef.h>
#include <stdint.h>

typedef unsigned nvs_handle_t;
enum { ESP_OK = 0, NVS_READWRITE = 1 };
int nvs_open(const char *name, int mode, nvs_handle_t *handle);
int nvs_get_blob(nvs_handle_t handle, const char *key, void *value, size_t *length);
int nvs_set_blob(nvs_handle_t handle, const char *key, const void *value, size_t length);
int nvs_get_i64(nvs_handle_t handle, const char *key, int64_t *value);
int nvs_set_i64(nvs_handle_t handle, const char *key, int64_t value);
int nvs_commit(nvs_handle_t handle);
