/* Block Lebu: assembling out of loose cubes, tumbling, settling, and giving way to fur. */
#pragma once
#include "cubes.h"
#include "pose.h"
#include "hits.h"

/* One block of design/model.py as stored in the pack's `blocks` item: 9 pivots of 3 int16 (units * 100), then these. */
typedef struct { int8_t x, y, z; uint8_t colour, limb, hide; } block_t;
#define BLOCKS_MAX 1700
typedef struct ragdoll ragdoll_t;
size_t ragdoll_size(void);
bool ragdoll_init(ragdoll_t *r, void *blocks, size_t bytes, uint32_t seed);  /* blocks: the pack item, copied */
/* Fly together from the spilled cubes; from may be NULL. Then drop onto her feet unless shaken. */
#define RAGDOLL_ASSEMBLE_S 1.05f
#define RAGDOLL_STILL_S .35f     /* then she counts as settled */
void ragdoll_assemble(ragdoll_t *r, const spill_t *from);
void ragdoll_pose(ragdoll_t *r, const pose_t *p);           /* stand exactly in this pose, at rest */
void ragdoll_hand(ragdoll_t *r, bool shaking, vec3 swing); /* each tick, before step. Never stores a throw */
void ragdoll_last(ragdoll_t *r);                           /* after assembly starts, only on leaving the LCD */
event_id_t ragdoll_step(ragdoll_t *r, vec3 gravity, float dt); /* gravity alone, in g. Returns the beat of the recovery */
bool ragdoll_ready(const ragdoll_t *r);                    /* settled and the last block has landed */
float ragdoll_settled(const ragdoll_t *r);                  /* seconds she has been still and upright */
/* Loudest landing since the last call, 0..1; 0 if none. */
float ragdoll_impact(ragdoll_t *r);
/* Locate contacts in the current camera view. Return the hardest screen-edge hit, 0..1. */
float ragdoll_contacts(ragdoll_t *r, float yaw, float pitch);
hits_t *ragdoll_hits(ragdoll_t *r);
typedef struct { vec2 at; float fly; } ragdoll_info_t;    /* body offset in pixels, how airborne 0..1 */
ragdoll_info_t ragdoll_info(const ragdoll_t *r);
/* yaw and pitch in degrees. reveal 0..1: blocks lift away from the nose outwards to uncover fur.
 * push 0..1: she is pressed flat into her own pixels, which land on the LCD shifted by lcd_shift. */
void ragdoll_add(cubelist_t *l, const ragdoll_t *r, float yaw, float pitch, float reveal, float push, vec2 lcd_shift);
