#include "pack.h"
#include <stdio.h>
#include <string.h>

enum { HEADER = 32, ENTRY = 112, NAME = 24 };

/* Reflected CRC-32, eight shifts per table entry with polynomial 0xedb88320. */
static const uint32_t crc_table[256] = {
    0x00000000, 0x77073096, 0xee0e612c, 0x990951ba, 0x076dc419, 0x706af48f, 0xe963a535, 0x9e6495a3,
    0x0edb8832, 0x79dcb8a4, 0xe0d5e91e, 0x97d2d988, 0x09b64c2b, 0x7eb17cbd, 0xe7b82d07, 0x90bf1d91,
    0x1db71064, 0x6ab020f2, 0xf3b97148, 0x84be41de, 0x1adad47d, 0x6ddde4eb, 0xf4d4b551, 0x83d385c7,
    0x136c9856, 0x646ba8c0, 0xfd62f97a, 0x8a65c9ec, 0x14015c4f, 0x63066cd9, 0xfa0f3d63, 0x8d080df5,
    0x3b6e20c8, 0x4c69105e, 0xd56041e4, 0xa2677172, 0x3c03e4d1, 0x4b04d447, 0xd20d85fd, 0xa50ab56b,
    0x35b5a8fa, 0x42b2986c, 0xdbbbc9d6, 0xacbcf940, 0x32d86ce3, 0x45df5c75, 0xdcd60dcf, 0xabd13d59,
    0x26d930ac, 0x51de003a, 0xc8d75180, 0xbfd06116, 0x21b4f4b5, 0x56b3c423, 0xcfba9599, 0xb8bda50f,
    0x2802b89e, 0x5f058808, 0xc60cd9b2, 0xb10be924, 0x2f6f7c87, 0x58684c11, 0xc1611dab, 0xb6662d3d,
    0x76dc4190, 0x01db7106, 0x98d220bc, 0xefd5102a, 0x71b18589, 0x06b6b51f, 0x9fbfe4a5, 0xe8b8d433,
    0x7807c9a2, 0x0f00f934, 0x9609a88e, 0xe10e9818, 0x7f6a0dbb, 0x086d3d2d, 0x91646c97, 0xe6635c01,
    0x6b6b51f4, 0x1c6c6162, 0x856530d8, 0xf262004e, 0x6c0695ed, 0x1b01a57b, 0x8208f4c1, 0xf50fc457,
    0x65b0d9c6, 0x12b7e950, 0x8bbeb8ea, 0xfcb9887c, 0x62dd1ddf, 0x15da2d49, 0x8cd37cf3, 0xfbd44c65,
    0x4db26158, 0x3ab551ce, 0xa3bc0074, 0xd4bb30e2, 0x4adfa541, 0x3dd895d7, 0xa4d1c46d, 0xd3d6f4fb,
    0x4369e96a, 0x346ed9fc, 0xad678846, 0xda60b8d0, 0x44042d73, 0x33031de5, 0xaa0a4c5f, 0xdd0d7cc9,
    0x5005713c, 0x270241aa, 0xbe0b1010, 0xc90c2086, 0x5768b525, 0x206f85b3, 0xb966d409, 0xce61e49f,
    0x5edef90e, 0x29d9c998, 0xb0d09822, 0xc7d7a8b4, 0x59b33d17, 0x2eb40d81, 0xb7bd5c3b, 0xc0ba6cad,
    0xedb88320, 0x9abfb3b6, 0x03b6e20c, 0x74b1d29a, 0xead54739, 0x9dd277af, 0x04db2615, 0x73dc1683,
    0xe3630b12, 0x94643b84, 0x0d6d6a3e, 0x7a6a5aa8, 0xe40ecf0b, 0x9309ff9d, 0x0a00ae27, 0x7d079eb1,
    0xf00f9344, 0x8708a3d2, 0x1e01f268, 0x6906c2fe, 0xf762575d, 0x806567cb, 0x196c3671, 0x6e6b06e7,
    0xfed41b76, 0x89d32be0, 0x10da7a5a, 0x67dd4acc, 0xf9b9df6f, 0x8ebeeff9, 0x17b7be43, 0x60b08ed5,
    0xd6d6a3e8, 0xa1d1937e, 0x38d8c2c4, 0x4fdff252, 0xd1bb67f1, 0xa6bc5767, 0x3fb506dd, 0x48b2364b,
    0xd80d2bda, 0xaf0a1b4c, 0x36034af6, 0x41047a60, 0xdf60efc3, 0xa867df55, 0x316e8eef, 0x4669be79,
    0xcb61b38c, 0xbc66831a, 0x256fd2a0, 0x5268e236, 0xcc0c7795, 0xbb0b4703, 0x220216b9, 0x5505262f,
    0xc5ba3bbe, 0xb2bd0b28, 0x2bb45a92, 0x5cb36a04, 0xc2d7ffa7, 0xb5d0cf31, 0x2cd99e8b, 0x5bdeae1d,
    0x9b64c2b0, 0xec63f226, 0x756aa39c, 0x026d930a, 0x9c0906a9, 0xeb0e363f, 0x72076785, 0x05005713,
    0x95bf4a82, 0xe2b87a14, 0x7bb12bae, 0x0cb61b38, 0x92d28e9b, 0xe5d5be0d, 0x7cdcefb7, 0x0bdbdf21,
    0x86d3d2d4, 0xf1d4e242, 0x68ddb3f8, 0x1fda836e, 0x81be16cd, 0xf6b9265b, 0x6fb077e1, 0x18b74777,
    0x88085ae6, 0xff0f6a70, 0x66063bca, 0x11010b5c, 0x8f659eff, 0xf862ae69, 0x616bffd3, 0x166ccf45,
    0xa00ae278, 0xd70dd2ee, 0x4e048354, 0x3903b3c2, 0xa7672661, 0xd06016f7, 0x4969474d, 0x3e6e77db,
    0xaed16a4a, 0xd9d65adc, 0x40df0b66, 0x37d83bf0, 0xa9bcae53, 0xdebb9ec5, 0x47b2cf7f, 0x30b5ffe9,
    0xbdbdf21c, 0xcabac28a, 0x53b39330, 0x24b4a3a6, 0xbad03605, 0xcdd70693, 0x54de5729, 0x23d967bf,
    0xb3667a2e, 0xc4614ab8, 0x5d681b02, 0x2a6f2b94, 0xb40bbe37, 0xc30c8ea1, 0x5a05df1b, 0x2d02ef8d,
};

static uint32_t u32(const uint8_t *b)
{
    return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}

static int16_t i16(const uint8_t *b)
{
    return (int16_t)(b[0] | b[1] << 8);
}

static bool data_range(const uint8_t *field, size_t start, size_t size)
{
    uint32_t off = u32(field), n = u32(field + 4);
    return off >= start && !(off & 63) && off <= size && n && n <= size - off;
}

static uint32_t crc32(uint32_t crc, const uint8_t *data, size_t n)
{
    crc = ~crc;
    for (size_t i = 0; i < n; i++) crc = crc_table[(crc ^ data[i]) & 255] ^ (crc >> 8);
    return ~crc;
}

size_t pak_dir_bytes(const uint8_t header[32])
{
    uint32_t size = u32(header + 12), count = u32(header + 8);
    if (memcmp(header, "LEBU", 4) || u32(header + 4) != 1 || size < HEADER || size > (40u << 20) ||
        count > (size - HEADER) / ENTRY || u32(header + 24) || u32(header + 28)) return 0;
    return HEADER + count * ENTRY;
}

static bool starts(const void *name, const char *with) { return !strncmp(name, with, strlen(with)); }
/* The groups whose pictures are played in turn. */
static bool is_clip(const void *name) { return starts(name, "clip/") || starts(name, "near/") || starts(name, "hang/"); }

static bool directory(pak_t *p, const uint8_t *base, size_t start, bool mapped)
{
    size_t size = u32(base + 12);
    uint32_t check = u32(base + 20);
    /* Original flash packs predate the directory checksum. They still require the full CRC. */
    if ((!mapped || check) && crc32(crc32(0, base, 20), base + HEADER, start - HEADER) != check) return false;
    uint32_t scratch = 0, picture = 0;
    for (const uint8_t *e = base + HEADER; e < base + start; e += ENTRY) {
        if (!e[0] || (e != base + HEADER && memcmp(e - ENTRY, e, NAME) >= 0)) return false;
        for (int i = 1; i < NAME; i++) if (!e[i - 1] && e[i]) return false;
        if (!data_range(e + 32, start, size)) return false;
        if (e[108] & PAK_RAW) {
            if (u32(e + 40) || u32(e + 44)) return false;
        } else {
            if (!data_range(e + 40, start, size)) return false;
            uint32_t pair = ((u32(e + 36) + 63) & ~63u) + u32(e + 44);
            if (pair > scratch) scratch = pair;
            int x = i16(e + 24), y = i16(e + 26), w = i16(e + 28), h = i16(e + 30);
            if (((x | y | w | h) & 15) || x < 0 || y < 0 || w <= 0 || h <= 0 ||
                x + w > 480 || y + h > 480) return false;
            uint32_t room = 3u * w * h + 4u * h + 128;   /* colour, transparency and the solid run of every row, each aligned */
            if (room > picture) picture = room;
        }
        if (e[109] > 1 || (e[110] && !is_clip(e)) || e[111]) return false;
        if (e[109] && (uintptr_t)(e + 48) % _Alignof(int16_t)) return false;
    }
    *p = (pak_t){.base = base, .size = size, .count = u32(base + 8),
                 .scratch_bytes = mapped ? 0 : scratch, .picture_bytes = picture};
    return true;
}

bool pak_open(pak_t *p, const uint8_t *base, size_t size)
{
    if (size < HEADER || u32(base + 12) != size) return false;
    size_t start = pak_dir_bytes(base);
    return start && crc32(0, base + HEADER, size - HEADER) == u32(base + 16) && directory(p, base, start, true);
}

bool pak_open_file(pak_t *p, pak_read_fn read, void *ctx, uint32_t file_size, void *dir_mem, size_t dir_bytes)
{
    *p = (pak_t){0};
    uint8_t *base = dir_mem;
    if (!read || !base || file_size < HEADER || dir_bytes < HEADER ||
        !read(ctx, 0, base, HEADER) || u32(base + 12) != file_size) return false;
    size_t start = pak_dir_bytes(base);
    if (!start || start > dir_bytes || !read(ctx, HEADER, base + HEADER, start - HEADER) ||
        !directory(p, base, start, false)) return false;
    p->read = read;
    p->ctx = ctx;
    return true;
}

/* Every group of pictures the core pack has must be whole in the file too: she would wait for ever for a missing one. */
static bool grids_whole(const pak_t *core, const pak_t *file)
{
    static const char *const still[] = {"body", "lean", "hold", "tail", "watch"};
    pak_grid_t g;
    for (int i = 0; i < 5; i++) if (pak_grid(core, still[i], &g) && !pak_grid(file, still[i], &g)) return false;
    for (uint32_t i = 0; i < core->count; i++) {
        char name[NAME + 1] = "";
        memcpy(name, core->base + HEADER + i * ENTRY, NAME);
        char *last = strrchr(name, '/');
        if (!is_clip(name) || strcmp(last, "/0")) continue;
        *last = 0;
        if (pak_grid(core, name, &g) && !pak_grid(file, name, &g)) return false;
    }
    return true;
}

/* The two directories are sorted. Walk them together once, ignoring raw file entries. */
void pak_open_best(pak_t *p, const pak_t *core, const pak_t *file)
{
    *p = *core;
    if (!file || !file->read) return;
    const uint8_t *f = file->base + HEADER, *end = f + file->count * ENTRY;
    for (uint32_t i = 0; i < core->count; i++) {
        const uint8_t *e = core->base + HEADER + i * ENTRY;
        if (e[108] & PAK_RAW) continue;
        while (f < end && memcmp(f, e, NAME) < 0) f += ENTRY;
        if (f == end || memcmp(f, e, NAME) || (f[108] & PAK_RAW)) return;
    }
    if (!grids_whole(core, file)) return;
    *p = *file;
    p->core = core;
}

bool pak_load(const pak_t *p, const pak_item_t *it, bool alpha, uint8_t *dst)
{
    uint32_t n = alpha ? it->alpha_n : it->rgb_n;
    const uint8_t *src = alpha ? it->alpha : it->rgb;
    if (!n) return false;
    if (!src) return p->read(p->ctx, alpha ? it->alpha_off : it->rgb_off, dst, n);
    memcpy(dst, src, n);
    return true;
}

bool pak_find(const pak_t *p, const char *name, pak_item_t *out)
{
    if (p->core && (!strcmp(name, "hair") || !strcmp(name, "blocks") ||
                    !strcmp(name, "shadow") || !strncmp(name, "snd/", 4)))
        return pak_find(p->core, name, out);
    uint32_t lo = 0, hi = p->count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        const uint8_t *e = p->base + HEADER + mid * ENTRY;
        int order = strncmp(name, (const char *)e, NAME);
        if (order < 0) hi = mid;
        else if (order > 0) lo = mid + 1;
        else {
            if (e[NAME - 1] && name[NAME]) return false;
            if (p->core && (e[108] & PAK_RAW)) return false;
            *out = (pak_item_t){
                .x = i16(e + 24), .y = i16(e + 26), .w = i16(e + 28), .h = i16(e + 30),
                .rgb_off = u32(e + 32), .rgb = p->read ? NULL : p->base + u32(e + 32), .rgb_n = u32(e + 36),
                .alpha_off = u32(e + 40), .alpha = p->read || (e[108] & PAK_RAW) ? NULL : p->base + u32(e + 40), .alpha_n = u32(e + 44),
                .joints = e[109] ? (const int16_t *)(e + 48) : NULL, .flags = e[108],
            };
            return true;
        }
    }
    return false;
}

/* Where the first name with that start is, or would be: the directory is in byte order. len is at most NAME. */
static uint32_t first_of(const pak_t *p, const char *start, size_t len)
{
    uint32_t lo = 0, hi = p->count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (memcmp(p->base + HEADER + mid * ENTRY, start, len) < 0) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

bool pak_span(const pak_t *p, const char *prefix, uint32_t *from, uint32_t *to)
{
    const size_t len = strlen(prefix);
    if (len > NAME) return false;
    *from = UINT32_MAX; *to = 0;
    for (uint32_t i = first_of(p, prefix, len); i < p->count; i++) {
        const uint8_t *e = p->base + HEADER + i * ENTRY;
        if (memcmp(e, prefix, len)) break;
        if (e[108] & PAK_RAW) continue;
        for (int part = 32; part <= 40; part += 8) {
            const uint32_t off = u32(e + part), end = off + u32(e + part + 4);
            if (off < *from) *from = off;
            if (end > *to) *to = end;
        }
    }
    return *to > *from;
}

static bool have(const pak_t *p, const char *group, int a, int b)
{
    char name[NAME + 1];
    pak_item_t it;
    return snprintf(name, sizeof name, "%s/%d/%d", group, a, b) < (int)sizeof name && pak_find(p, name, &it);
}
/* Each pose, or wag, found at yaw zero must be there at every other yaw. */
static bool every_yaw(const pak_t *p, const char *group, int step)
{
    const size_t len = strlen(group);
    for (uint32_t i = first_of(p, group, len); i < p->count; i++) {
        char name[NAME + 1] = "", *last;
        memcpy(name, p->base + HEADER + i * ENTRY, NAME);
        if (strncmp(name, group, len)) break;
        if (name[len] != '/' || !(last = strrchr(name + len + 1, '/')) || strcmp(last, "/0")) continue;
        pak_item_t it;
        for (int yaw = -24; yaw <= 24; yaw += step) {
            snprintf(last, sizeof name - (size_t)(last - name), "/%d", yaw);
            if (!pak_find(p, name, &it)) return false;
        }
    }
    return true;
}

bool pak_grid(const pak_t *p, const char *group, pak_grid_t *out)
{
    bool body = !strcmp(group, "body"), hold = !strcmp(group, "hold") || !strcmp(group, "tail");   /* poses, or wags, by yaw */
    bool counted = !strcmp(group, "lean") || !strcmp(group, "watch");     /* a grid of places rather than angles */
    const bool needs_joints = starts(group, "near/") || starts(group, "hang/");
    if (!body && !counted && !hold && !is_clip(group)) return false;
    size_t len = strlen(group);
    if (len >= NAME - 1) return false;
    char start[NAME];
    memcpy(start, group, len);
    start[len] = '/';
    int count = 0, across = 0, high = 0, fps = 0, last = -1;
    for (uint32_t i = first_of(p, start, len + 1); i < p->count; i++) {
        const uint8_t *e = p->base + HEADER + i * ENTRY;
        if (memcmp(e, start, len + 1)) break;
        if (e[108] & PAK_RAW) continue;
        if (needs_joints && !e[109]) return false;
        count++;
        const uint8_t *a = e + len + 1, *end = e + NAME;
        if (body || counted || hold) {
            /* Count the two axes through the centre. For holds, count poses at yaw zero. */
            const uint8_t *slash = memchr(a, '/', end - a);
            if (!slash || slash + 1 == end) return false;
            if (a[0] == '0' && slash == a + 1) high++;
            if (slash[1] == '0' && (slash + 2 == end || !slash[2])) across++;
        } else {
            int rate = e[110] ? e[110] : 20;
            if (fps && rate != fps) return false;
            fps = rate;
            if (!*a || (*a == '0' && a + 1 < end && a[1])) return false;
            int frame = 0;
            for (; a < end && *a; a++) {
                if (*a < '0' || *a > '9' || frame > (int)p->count) return false;
                frame = frame * 10 + *a - '0';
            }
            if (frame > last) last = frame;
        }
    }
    if (!count) return false;
    if (fps) {
        if (last != count - 1) return false;
        *out = (pak_grid_t){.frames = count, .fps = fps};
    } else if (hold) {
        if (!across || count % across || count <= across || 48 % (count / across - 1)) return false;
        *out = (pak_grid_t){.yaw_step = 48 / (count / across - 1)};
        if (!every_yaw(p, group, out->yaw_step)) return false;
    } else {
        if (across < 3 || high < 3 || !(across & high & 1) || count / across != high || count % across) return false;
        if (body && (48 % (across - 1) || 16 % (high - 1))) return false;
        const int step = counted ? 1 : 48 / (across - 1);
        for (int x = -(across / 2); x <= across / 2; x++) for (int y = -(high / 2); y <= high / 2; y++) if (!have(p, group, x * step, y)) return false;
        if (counted) *out = (pak_grid_t){.sides = across, .heights = high};
        else *out = (pak_grid_t){.yaw_step = step, .pitch_step = 16 / (high - 1)};
    }
    return true;
}
