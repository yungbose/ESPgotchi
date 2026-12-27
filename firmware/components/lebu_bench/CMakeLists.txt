idf_component_register(SRCS "bench.c" INCLUDE_DIRS "include"
    REQUIRES lebu_core
    PRIV_REQUIRES esp_timer heap esp_driver_jpeg esp_mm freertos
    EMBED_FILES "assets/body.jpg" "assets/alpha.jpg")
target_compile_options(${COMPONENT_LIB} PRIVATE -O3 -ffast-math)
