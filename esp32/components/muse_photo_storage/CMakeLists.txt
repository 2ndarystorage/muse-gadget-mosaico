idf_component_register(SRCS "photo_storage.c" "nand_fs_geometry.c" INCLUDE_DIRS "include"
    REQUIRES freertos joltwallet__littlefs espressif__spi_nand_flash esp_blockdev esp_driver_spi esp_driver_gpio)
idf_component_get_property(littlefs_dir joltwallet__littlefs COMPONENT_DIR)
target_include_directories(${COMPONENT_LIB} PRIVATE "${littlefs_dir}/src")
set_source_files_properties(nand_fs_geometry.c PROPERTIES COMPILE_DEFINITIONS "LFS_CONFIG=lfs_config.h")
