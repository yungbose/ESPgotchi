#include "pose.h"

void pose_unpack(const int16_t *in, pose_t *out)
{
    out->pos = v3_scale(v3(in[0], in[1], in[2]), .01f);
    for (int i = 0; i < LIMBS; i++) {
        in += 3;
        out->rot[i] = v3_scale(v3(in[0], in[1], in[2]), .001f);
    }
}
