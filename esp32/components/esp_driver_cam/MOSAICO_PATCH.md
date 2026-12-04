This project-local component overrides esp_driver_cam from the pinned ESP-IDF
v6.1-dev-7333-g7b9cc1ac79. Other projects and the shared ESP-IDF checkout are
unchanged. The DVP changes are the official ESP-Mosaico camera stability patch:
https://github.com/esp-mosaico/esp-mosaico-bsp/tree/master/components/mosaico_module_camera/patches

It resets the DVP FIFO at frame boundaries, isolates frame tail DMA bytes and
keeps cache synchronization within the frame allocation. The original patch
is included in ../../patches/esp-idf-dvp-frame-capture-stability.patch.
