#pragma once
#include "host/ble_gatt.h"
#include "host/ble_gap.h"
void xiao_ble_speech_init(uint16_t *status_handle);
int xiao_ble_speech_write(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctx,void *arg);
int xiao_ble_speech_read(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *ctx,void *arg);
void xiao_ble_speech_gap(struct ble_gap_event *event);
void xiao_ble_speech_security(void);
