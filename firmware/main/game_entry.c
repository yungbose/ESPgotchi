/* The engine supplies app_main; this file only selects our module. */
#include "../components/lebu_app/include/lebu_app.h"

const raylib_lite_game_module_v1_t *raylib_lite_game_module_v1(void)
{
    return lebu_app_module();
}
