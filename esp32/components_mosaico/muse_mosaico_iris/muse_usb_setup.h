#pragma once
#include "esp_iris.h"
esp_err_t muse_usb_setup_rpc(const esp_iris_rpc_request_t *request,uint8_t *response,
                            size_t capacity,size_t *size,void *ctx);
