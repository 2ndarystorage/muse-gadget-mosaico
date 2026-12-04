// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "esp_blockdev.h"
#include "esp_err.h"
/* Read-only mount probe: retain the validated on-disk filesystem extent.
 * A Dhara capacity estimate can change across checkpoints; it is not a
 * filesystem resize request. Reject media smaller than the stored extent. */
esp_err_t mosaico_nand_fs_geometry_pin(esp_blockdev_handle_t dev);
