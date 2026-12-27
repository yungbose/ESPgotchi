idf_component_register(SRCS "lebu_app.c" INCLUDE_DIRS "include"
    REQUIRES examples_common
    PRIV_REQUIRES lebu_core lebu_device lebu_bench esp-mosaico raylib-lite-engine esp_timer log)
target_compile_definitions(${COMPONENT_LIB} PRIVATE RAYLIB_LITE_GAME_NATIVE=1)
target_compile_options(${COMPONENT_LIB} PRIVATE -O3)
