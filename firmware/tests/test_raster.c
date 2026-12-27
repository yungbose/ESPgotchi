#include "test.h"
#include "cubes.h"
static uint16_t px[480 * 480];
static surf_t S = {px, 480, 480, 0, 480};
static int count(uint16_t c) { int n = 0; for (int i = 0; i < 480 * 480; i++) n += px[i] == c; return n; }
static void quad_fills_exact_pixels(void)
{
    memset(px, 0, sizeof px);
    ras_quad(&S, (vec2[]){{10, 10}, {20, 10}, {20, 25}, {10, 25}}, 0xFFFF);
    CHECK(count(0xFFFF) == 150);
    memset(px, 0, sizeof px);
    ras_quad16(&S, (int16_t[]){160, 160, 320, 160, 320, 400, 160, 400}, 0xFFFF);
    CHECK(count(0xFFFF) == 150);
}
static void neighbours_share_an_edge_without_gaps(void)
{
    memset(px, 0, sizeof px);
    for (int i = 0; i < 6; i++) ras_quad16(&S, (int16_t[]){(int16_t)(1600 + i * 101), 1600, (int16_t)(1701 + i * 101), 1613, (int16_t)(1687 + i * 101), 1800, (int16_t)(1586 + i * 101), 1787}, 0x1234);
    for (int y = 102; y < 111; y++) for (int x = 102; x < 134; x++) CHECK(px[y * 480 + x] == 0x1234);
}
static void drawing_off_screen_is_safe(void)
{
    ras_quad(&S, (vec2[]){{-50, -50}, {600, -20}, {580, 700}, {-80, 600}}, 1);
    ras_quad16(&S, (int16_t[]){-400, -400, 300, -300, 200, 300, -300, 200}, 2);
    ras_blend_line(&S, (vec2){-40, 300}, (vec2){530, -90}, 3, 0xFFFFFFFF);
}
static void two_bands_equal_one_pass(void)
{
    static uint16_t whole[480 * 480];
    void *mem = malloc(cubelist_size(2000));
    cubelist_t *l = cubelist_init(mem, 2000);
    for (int i = 0; i < 300; i++) {
        mat3 m = mat3_euler(v3(i * .1f, i * .2f, i * .3f));
        cube_rot_t r; cube_rot(&r, &m, 6);
        cubelist_add(l, &r, v3((float)(i * 37 % 400 - 200), (float)(i * 53 % 400 - 200), (float)(i % 90 - 45)), 1, 0, (rgb_t){200, 100, 50}, 1, 1);
    }
    memset(px, 0, sizeof px); cubelist_draw(&S, l); memcpy(whole, px, sizeof px);
    memset(px, 0, sizeof px);
    surf_t a = S, b = S; a.y1 = 233; b.y0 = 233;
    cubelist_draw(&b, l); cubelist_draw(&a, l);
    CHECK(!memcmp(whole, px, sizeof px));
    int box[4]; CHECK(cubelist_bounds(l, box));
    for (int y = 0; y < 480; y++) for (int x = 0; x < 480; x++) if (x < box[0] || y < box[1] || x >= box[2] || y >= box[3]) CHECK(!px[y * 480 + x]);
    free(mem);
}
static void cube_is_where_the_camera_says(void)
{
    void *mem = malloc(cubelist_size(20)); cubelist_t *l = cubelist_init(mem, 20);
    mat3 m = mat3_euler(v3(0, 0, 0)); cube_rot_t r; cube_rot(&r, &m, 6);
    cubelist_add(l, &r, v3(100, 50, 40), 1, 0, (rgb_t){255, 255, 255}, 1, 0);
    memset(px, 0, sizeof px); cubelist_draw(&S, l);
    /* front face: z = 46, x 94..106, y 44..56 */
    vec2 a = project(v3(94, 56, 46)), b = project(v3(106, 44, 46));
    CHECK(px[(int)(a.y + 1.2f) * 480 + (int)(a.x + 1.2f)]); CHECK(px[(int)(b.y - 1.2f) * 480 + (int)(b.x - 1.2f)]);
    CHECK(!px[(int)(a.y - 1.6f) * 480 + (int)(b.x + 1.6f)]);
    free(mem);
}
static void fast_sine_is_close(void)
{
    for (int i = -40000; i < 40000; i++) { float x = i * .013f; NEAR(fsin(x), sin(x), .0004); NEAR(fcos(x), cos(x), .0004); }
}
int main(void)
{
    RUN(quad_fills_exact_pixels); RUN(neighbours_share_an_edge_without_gaps); RUN(drawing_off_screen_is_safe);
    RUN(two_bands_equal_one_pass); RUN(cube_is_where_the_camera_says);
    RUN(fast_sine_is_close);
    DONE();
}
