/* One pose drives the fur, the blocks and the live hair. */
#pragma once
#include "vec.h"
/* Limbs: 0 body 1 head 2 her left ear 3 her right ear 4 tail 5 her left front leg 6 her right front leg 7/8 back legs.
 * rot[0] turns the whole of her about (0, 11, 0); rot[1..8] turn each limb about its pivot, in radians, order x y z,
 * with the same sense as mat3_euler(). Ears turn about their own pivot and then with the head. pos moves her, in model units. */
#define LIMBS 9
typedef struct { vec3 pos; vec3 rot[LIMBS]; } pose_t;
/* In the artwork pack a pose is 30 int16: pos * 100, then rot * 1000. */
#define POSE_INTS 30
void pose_unpack(const int16_t *in, pose_t *out);
