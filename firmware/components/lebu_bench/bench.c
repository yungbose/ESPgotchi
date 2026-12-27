#include "bench.h"
#include "bench_blocks.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "driver/jpeg_decode.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#define N 300
static char s_name[16];
static int s_n;
static uint32_t s_draw[N], s_gap[N], s_part[4][N];
static int64_t s_last;

/* ---- second core ---- */
static TaskHandle_t s_task;
static SemaphoreHandle_t s_done;
static void (*s_fn)(int);
static void worker(void *a) { (void)a; for (;;) { ulTaskNotifyTake(pdTRUE, portMAX_DELAY); s_fn(1); xSemaphoreGive(s_done); } }
static void both(void (*fn)(int))
{
    s_fn = fn;
    xTaskNotifyGive(s_task);
    fn(0);
    xSemaphoreTake(s_done, portMAX_DELAY);
}
static surf_t s_band[2];
static void bands(surf_t *s) { s_band[0] = s_band[1] = *s; s_band[0].y1 = 250; s_band[1].y0 = 250; }

/* ---- blocks ---- */
typedef struct { vec2 p[4]; uint16_t c; uint16_t next; } quad_t;
static quad_t *s_quads;
static int s_nq;
#define BUCKETS 256
static uint16_t s_head[BUCKETS];
static const int8_t FN[6][3] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
static const uint8_t COL[7][3] = {{38,35,44},{240,232,222},{128,66,30},{12,10,14},{8,6,9},{255,255,255},{50,38,40}};
typedef struct { float m[9]; } mat3;
static mat3 rot(float x, float y, float z)
{
    float a = cosf(x), b = sinf(x), c = cosf(y), d = sinf(y), e = cosf(z), f = sinf(z);
    return (mat3){{e*c, e*d*b - f*a, e*d*a + f*b, f*c, f*d*b + e*a, f*d*a - e*b, -d, c*b, c*a}};
}
static vec3 mul(const mat3 *m, vec3 v) { return (vec3){m->m[0]*v.x + m->m[1]*v.y + m->m[2]*v.z, m->m[3]*v.x + m->m[4]*v.y + m->m[5]*v.z, m->m[6]*v.x + m->m[7]*v.y + m->m[8]*v.z}; }

static void blocks_prep(uint32_t frame)
{
    float t = frame / 30.f;
    const float Q = 11.6f, F = 826.7f;
    vec3 corner[9][8], nrm[9][6];
    mat3 lm[9];
    float shade[9][6];
    for (int l = 0; l < 9; l++) {
        lm[l] = rot(.3f*sinf(t*2) + (l ? .5f*sinf(t*14 + l) : 0), t*1.1f, .4f*sinf(t*1.7f));
        for (int i = 0; i < 8; i++) corner[l][i] = mul(&lm[l], (vec3){i & 1 ? 5.97f : -5.97f, i & 2 ? 5.97f : -5.97f, i & 4 ? 5.97f : -5.97f});
        for (int i = 0; i < 6; i++) {
            nrm[l][i] = mul(&lm[l], (vec3){FN[i][0], FN[i][1], FN[i][2]});
            float k = -nrm[l][i].x*.35f + nrm[l][i].y*.55f + nrm[l][i].z*.72f;
            shade[l][i] = .35f + .8f*(k > 0 ? k : 0);
        }
    }
    static const uint8_t FACE[6][4] = {{1,3,7,5},{0,4,6,2},{2,6,7,3},{0,1,5,4},{4,5,7,6},{0,2,3,1}};
    memset(s_head, 0xFF, sizeof s_head);
    s_nq = 0;
    for (int n = 0; n < BENCH_BLOCKS; n++) {
        const signed char *b = bench_blocks[n];
        int l = b[4];
        vec3 c = mul(&lm[0], (vec3){b[0]*Q, (b[1] + .5f - 17.9f)*Q, b[2]*Q}); /* limb pivots cost one more add; ignored */
        float k = F/(F - c.z);
        for (int f = 0; f < 6; f++) {
            if (b[5] >> f & 1 || nrm[l][f].z < -.12f || s_nq >= 6000) continue;
            quad_t *q = &s_quads[s_nq];
            for (int i = 0; i < 4; i++) {
                vec3 o = corner[l][FACE[f][i]];
                float kk = k*(1 + o.z*k/F);
                q->p[i] = (vec2){240 + (c.x + o.x)*kk, 240 - (c.y + o.y)*kk};
            }
            const uint8_t *rgb = COL[b[3]];
            float m = shade[l][f];
            q->c = rgb565(rgb[0]*m + 20, rgb[1]*m + 10, rgb[2]*m + 10);
            int d = (int)((c.z + nrm[l][f].z*6 + 260)*(BUCKETS/520.f));
            d = d < 0 ? 0 : d >= BUCKETS ? BUCKETS - 1 : d;
            q->next = s_head[d];
            s_head[d] = s_nq++;
        }
    }
}
static void blocks_fill(int part)
{
    for (int d = 0; d < BUCKETS; d++) for (uint16_t i = s_head[d]; i != 0xFFFF; i = s_quads[i].next) ras_quad(&s_band[part], s_quads[i].p, s_quads[i].c);
}

/* ---- hair: 1,000 strands of three springy segments ---- */
#define HAIRS 1000
typedef struct { vec3 p[4], o, u; } hair_t;
static hair_t *s_hair;
static vec2 (*s_h2)[4];
static void hair_prep(uint32_t frame)
{
    for (int i = 0; i < HAIRS; i++) {
        hair_t *h = &s_hair[i];
        float push = 6*sinf(frame*.2f + i*.01f);
        h->u.x += push - h->o.x*1.5f - h->u.x*.1f; h->u.y -= h->o.y*1.5f + h->u.y*.1f; h->u.z += -h->o.z*1.5f - h->u.z*.1f;
        h->o.x += h->u.x*.033f; h->o.y += h->u.y*.033f; h->o.z += h->u.z*.033f;
        vec3 q = h->p[0];
        static const float bend[4] = {0, .215f, .567f, 1};
        for (int k = 0; k < 4; k++) {
            if (k) {
                vec3 t = {h->p[k].x + h->o.x*bend[k] - q.x, h->p[k].y + h->o.y*bend[k] - q.y, h->p[k].z + h->o.z*bend[k] - q.z};
                float s = 9.f/sqrtf(t.x*t.x + t.y*t.y + t.z*t.z + .001f);
                q = (vec3){q.x + t.x*s, q.y + t.y*s, q.z + t.z*s};
            }
            float z = 826.7f/(826.7f - q.z);
            s_h2[i][k] = (vec2){240 + q.x*z, 240 - q.y*z};
        }
    }
}
static void hair_fill(int part)
{
    for (int i = 0; i < HAIRS; i++) for (int k = 0; k < 3; k++)
        ras_blend_line(&s_band[part], s_h2[i][k], s_h2[i][k + 1], 1.9f - k*.45f, 0xC8BEB4A0u - k*0x101000u);
}

/* ---- decoded picture ---- */
extern const uint8_t body_start[] asm("_binary_body_jpg_start"), body_end[] asm("_binary_body_jpg_end");
extern const uint8_t al_start[] asm("_binary_alpha_jpg_start"), al_end[] asm("_binary_alpha_jpg_end");
static jpeg_decoder_handle_t s_jpeg;
static uint16_t *s_rgb;
static uint8_t *s_al, *s_in[2];
static size_t s_rgbn, s_aln;
static int s_err;
static void jpeg_init(void)
{
    if (s_jpeg) return;
    jpeg_decode_engine_cfg_t e = {.timeout_ms = 60};
    s_err |= jpeg_new_decoder_engine(&e, &s_jpeg);
    jpeg_decode_memory_alloc_cfg_t o = {.buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER}, in = {.buffer_direction = JPEG_DEC_ALLOC_INPUT_BUFFER};
    s_rgb = jpeg_alloc_decoder_mem(336*416*2, &o, &s_rgbn);
    s_al = jpeg_alloc_decoder_mem(336*416, &o, &s_aln);
    size_t n;
    s_in[0] = jpeg_alloc_decoder_mem(body_end - body_start, &in, &n);
    s_in[1] = jpeg_alloc_decoder_mem(al_end - al_start, &in, &n);
    if (!s_rgb || !s_al || !s_in[0] || !s_in[1]) { s_err |= 0x1000000; return; }
}
static void blit_part(int part) { ras_blit_alpha(&s_band[part], 72, 40, s_rgb, s_al, 336, 416, 336, 256); }

void bench_start(const char *name)
{
    if (!s_task) {
        s_done = xSemaphoreCreateBinary();
        s_quads = heap_caps_malloc(6000*sizeof *s_quads, MALLOC_CAP_SPIRAM);
        s_hair = heap_caps_calloc(HAIRS, sizeof *s_hair, MALLOC_CAP_SPIRAM);
        s_h2 = heap_caps_malloc(HAIRS*sizeof *s_h2, MALLOC_CAP_SPIRAM);
        for (int i = 0; i < HAIRS; i++) for (int k = 0; k < 4; k++) s_hair[i].p[k] = (vec3){(i % 40)*6.f - 120, 100 - (i/40)*8.f - k*8, 40 + k};
        xTaskCreatePinnedToCore(worker, "lebu_draw", 8192, NULL, 5, &s_task, 0);
    }
    s_n = 0; s_last = 0; s_err = 0;
    strncpy(s_name, name, sizeof s_name - 1);
    if (!strncmp(s_name, "jpeg", 4)) jpeg_init();
}
bool bench_active(void) { return s_n < N && (!strcmp(s_name, "present") || !strncmp(s_name, "jpeg", 4) || !strncmp(s_name, "blocks", 6) || !strncmp(s_name, "hair", 4)); }

void bench_draw(surf_t *s, uint32_t frame)
{
    int64_t t0 = esp_timer_get_time(), t1;
    bool one = s_name[strlen(s_name) - 1] == '1';
    bands(s);
    for (int y = 84; y < 396; y++) { uint32_t *q = (uint32_t *)(s->px + y*s->w + 84); for (int i = 0; i < 156; i++) q[i] = 0xA592A592u; }
    t1 = esp_timer_get_time(); s_part[0][s_n] = t1 - t0;
    if (s_name[0] == 'b') {
        blocks_prep(frame); int64_t t2 = esp_timer_get_time(); s_part[1][s_n] = t2 - t1;
        if (one) { blocks_fill(0); blocks_fill(1); } else both(blocks_fill);
        s_part[2][s_n] = esp_timer_get_time() - t2;
    } else if (s_name[0] == 'h') {
        hair_prep(frame); int64_t t2 = esp_timer_get_time(); s_part[1][s_n] = t2 - t1;
        if (one) { hair_fill(0); hair_fill(1); } else both(hair_fill);
        s_part[2][s_n] = esp_timer_get_time() - t2;
    } else if (s_name[0] == 'j' && !s_err) {
        jpeg_decode_cfg_t c = {.output_format = JPEG_DECODE_OUT_FORMAT_RGB565, .rgb_order = JPEG_DEC_RGB_ELEMENT_ORDER_BGR, .conv_std = JPEG_YUV_RGB_CONV_STD_BT601}, g = {.output_format = JPEG_DECODE_OUT_FORMAT_GRAY};
        uint32_t n = 0;
        memcpy(s_in[0], body_start, body_end - body_start); /* flash to DMA memory, as the app must */
        memcpy(s_in[1], al_start, al_end - al_start);
        s_err |= jpeg_decoder_process(s_jpeg, &c, s_in[0], body_end - body_start, (uint8_t *)s_rgb, s_rgbn, &n);
        int64_t t2 = esp_timer_get_time(); s_part[1][s_n] = t2 - t1;
        s_err |= jpeg_decoder_process(s_jpeg, &g, s_in[1], al_end - al_start, s_al, s_aln, &n);
        int64_t t3 = esp_timer_get_time(); s_part[2][s_n] = t3 - t2;
        both(blit_part);
        s_part[3][s_n] = esp_timer_get_time() - t3;
    }
    s_draw[s_n] = esp_timer_get_time() - t0;
}
void bench_presented(int64_t now)
{
    s_gap[s_n] = s_last ? now - s_last : 0;
    s_last = now;
    s_n++;
}
static int cmp(const void *a, const void *b) { return *(const int32_t *)a - *(const int32_t *)b; }
static void sum(uint32_t *v, int n, float *mean, float *p95, float *max)
{
    if (n < 3) { *mean = *p95 = *max = 0; return; }
    uint32_t *c = heap_caps_malloc(n*4, MALLOC_CAP_SPIRAM);
    memcpy(c, v + 1, (n - 1)*4); n--;
    qsort(c, n, 4, cmp);
    uint64_t t = 0;
    for (int i = 0; i < n; i++) t += c[i];
    *mean = t/1000.f/n; *p95 = c[n*95/100]/1000.f; *max = c[n - 1]/1000.f;
    heap_caps_free(c);
}
int bench_json(char *out, size_t n)
{
    float a[3], b[3], p[4][3];
    sum(s_draw, s_n, a, a+1, a+2); sum(s_gap, s_n, b, b+1, b+2);
    for (int i = 0; i < 4; i++) sum(s_part[i], s_n, p[i], p[i]+1, p[i]+2);
    return snprintf(out, n, "{\"case\":\"%s\",\"frames\":%d,\"err\":%d,\"quads\":%d,\"draw_ms\":[%.2f,%.2f,%.2f],\"gap_ms\":[%.2f,%.2f,%.2f],\"parts_ms\":[%.2f,%.2f,%.2f,%.2f]}",
                    s_name, s_n, s_err, s_nq, a[0], a[1], a[2], b[0], b[1], b[2], p[0][0], p[1][0], p[2][0], p[3][0]);
}
