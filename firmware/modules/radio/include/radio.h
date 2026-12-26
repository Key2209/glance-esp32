#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { RADIO_MAX_PEERS = 16, RADIO_NAME_SIZE = 33, RADIO_KEY_SIZE = 64 };
typedef enum { RADIO_WIFI, RADIO_BLE, RADIO_COUNT } radio_kind_t;
typedef enum { RADIO_ENABLE, RADIO_DISABLE, RADIO_SCAN, RADIO_JOIN, RADIO_LEAVE, RADIO_FORGET } radio_op_t;
typedef enum {
    RADIO_IDLE, RADIO_STARTING, RADIO_SCANNING, RADIO_CONNECTING, RADIO_RETRY,
    RADIO_FAILED, RADIO_AUTH_FAILED, RADIO_UNAVAILABLE
} radio_phase_t;

typedef struct {
    char name[RADIO_NAME_SIZE];
    int8_t rssi;
    bool secured;
    uint8_t address[6], address_type;
} radio_peer_t;

typedef struct {
    bool enabled, connected;
    radio_phase_t phase;
    radio_peer_t current;
    radio_peer_t peers[RADIO_MAX_PEERS];
    uint8_t count;
    char ip[16];
    char saved_name[RADIO_NAME_SIZE];
    bool save_failed;
} radio_state_t;

typedef struct {
    radio_kind_t kind;
    radio_op_t op;
    radio_peer_t peer;
    char password[RADIO_KEY_SIZE];
} radio_request_t;

bool radio_init(void);
bool radio_time_synced(void);
bool radio_submit(const radio_request_t *request);
bool radio_poll(radio_kind_t kind, radio_state_t *state);
