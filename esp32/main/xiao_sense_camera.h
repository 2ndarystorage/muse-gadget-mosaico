#pragma once
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
// Muse and the companion both use vertically flipped UXGA (1600x1200).
bool xiao_sense_camera_capture(char **jpeg_base64, const char **error);
bool xiao_sense_camera_capture_reader(char **jpeg_base64, const char **error);
#ifdef __cplusplus
}
#endif
