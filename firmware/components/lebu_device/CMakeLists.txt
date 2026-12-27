idf_component_register(SRCS "rpc.c" "device.c" "store.c" "audio.c" "haptics.c" "nand.c" INCLUDE_DIRS "include"
    REQUIRES lebu_core
    PRIV_REQUIRES esp_iris esp_timer heap log freertos esp_partition esp_driver_jpeg esp_driver_gpio esp_mm nvs_flash esp_driver_i2s esp_codec_dev esp_board_manager gen_bmgr_codes lebu_bench examples_common esp-mosaico mosaico_nand_storage)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2)
