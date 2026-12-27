#include "ragdoll.h"
#include "lcd.h"
#include <string.h>

static const rgb_t coat[] = {{38,35,44}, {240,232,222}, {128,66,30}, {12,10,14},
                             {8,6,9}, {255,255,255}, {50,38,40}};
static const vec3 dir[LIMBS] = {{0,1,0}, {0,.95f,.3f}, {.6f,.2f,0}, {-.6f,.2f,0}, {.6f,.8f,0},
                                {0,-1,.1f}, {0,-1,.1f}, {.3f,-.5f,.8f}, {-.3f,-.5f,.8f}};
static const float stiff[LIMBS] = {0,170,120,120,90,220,220,220,220};
static const float bendy[LIMBS] = {0,0,11,11,13};
#define DROP_PX 22.f
enum { SLICES = 4, PARTS = LIMBS + 3 * (SLICES-1), SPINS = 32 };

typedef struct {
    block_t b;
    int8_t cx, cy;
    float shade, delay, blend;
    uint8_t part, neighbour;
} piece_t;

/* Keep the assembly data out of the cache during a tumble. */
typedef struct {
    vec2 swirl;
    float start;
    int16_t grain;          /* which loose cube it was, or -1 */
} source_t;
typedef struct { vec3 from, drift, turn, spin; rgb_t loose; } grain_t;

typedef struct { vec3 offset, speed; bool active; } spring_t;

struct ragdoll {
    uint32_t seed;
    int n;
    vec3 pivot[LIMBS];
    piece_t piece[BLOCKS_MAX];
    source_t source[BLOCKS_MAX];
    grain_t grain[SPILL_MAX];

    vec3 p, v, prev, rot[LIMBS], w[LIMBS], sq, sv;
    float time, fly, still, impact, gather;
    float thrown;              /* seconds since the hand last really threw her */
    bool shaking, resuming, last;
    int toe;
    float away, hop, lift, returning;
    /* Pose at release and where she will land. */
    pose_t release;
    vec3 velocity, squash, floor, side;
    float scale;
    vec2 contact;              /* signed speed into each screen edge this tick */
    hits_t hits;
    hit_point_t screen[BLOCKS_MAX];
    bool assembling, landing, moving;
    int loose;
    int16_t index[BLOCKS_MAX];
    spring_t spring[BLOCKS_MAX];
};

size_t ragdoll_size(void) { return sizeof(ragdoll_t); }

static float random01(ragdoll_t *r)
{
    uint32_t s = r->seed;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    r->seed = s;
    return (s >> 8) * (1.f / 16777216);
}

#define THROW_S .33f

static vec3 point(block_t b) { return v3(b.x, b.y + .5f, b.z); }

/* The unbent end of an ear follows the head, the tail follows the body. */
static int slice_index(int limb, int slice)
{
    if (!slice) return limb == 4 ? 0 : 1;
    return slice == 1 ? limb : LIMBS + (limb-2)*(SLICES-1) + slice-2;
}

bool ragdoll_init(ragdoll_t *r, void *blocks, size_t bytes, uint32_t seed)
{
    int16_t piv[LIMBS][3];
    if (!blocks || bytes <= sizeof piv || (bytes - sizeof piv) % sizeof(block_t) ||
        bytes - sizeof piv > BLOCKS_MAX * sizeof(block_t)) return false;
    memset(r, 0, sizeof *r);
    r->seed = seed ? seed : 1;
    r->sq = v3(1,1,1);
    memcpy(piv, blocks, sizeof piv);
    for (int i = 0; i < LIMBS; i++) r->pivot[i] = v3_scale(v3(piv[i][0],piv[i][1],piv[i][2]), .01f);
    r->toe = -1;
    r->n = (bytes - sizeof piv) / sizeof(block_t);
    for (int i = 0; i < r->n; i++) {
        piece_t *a = &r->piece[i];
        memcpy(&a->b, (uint8_t *)blocks + sizeof piv + i * sizeof(block_t), sizeof(block_t));
        int l = a->b.limb;
        if (l >= LIMBS || a->b.colour >= sizeof coat / sizeof *coat) return false;
        a->part = l;
        /* The foremost white toe on her own left. */
        if (l == 5 && a->b.colour == 1 && (r->toe < 0 || a->b.z > r->piece[r->toe].b.z)) r->toe = i;
        vec3 p = point(a->b);
        if (bendy[l]) {
            float t = v3_len(v3_sub(p,r->pivot[l])) / bendy[l];
            float phase = clampf(t,0,1.25f) * (SLICES / 1.25f);
            int slice = (int)(phase+.5f);
            a->part = slice_index(l,slice);
            a->blend = fabsf(phase-slice);
            if (a->blend) a->neighbour = slice_index(l,slice + (phase > slice ? 1 : -1));
        }
        a->cx = -1;
        a->shade = .9f + random01(r)*.2f;
        a->delay = v3_len(v3(p.x*.8f, p.y-19, (p.z-9)*.7f)) / 30 + random01(r)*.16f;
        r->source[i].swirl = (vec2){fcos(p.x+p.y), fsin(p.x+p.y)};
    }
    /* Greedy in sprite order. Prefer a block nearer the viewer at the same distance. */
    for (int y = 0; y < SPRITE_H; y++) for (int x = 0; x < SPRITE_W; x++) {
        if (!sprite_cell(x,y)) continue;
        float best = 1e9f;
        piece_t *match = NULL;
        for (int i = 0; i < r->n; i++) {
            piece_t *a = &r->piece[i];
            if (a->cx >= 0) continue;
            vec3 p = point(a->b);
            float dx = p.x - (x-17.5f)*.86f, dy = p.y - (30.5f-y)*1.02f;
            float d = dx*dx + dy*dy - p.z*.12f;
            if (d < best) { match = a; best = d; }
        }
        if (!match) return false;
        match->cx = x;
        match->cy = y;
    }
    return true;
}

void ragdoll_pose(ragdoll_t *r, const pose_t *p)
{
    for (int i = 0; i < r->loose; i++) r->spring[r->index[i]] = (spring_t){0};
    r->loose = 0;
    r->p = v3_scale(p->pos, LEBU_Q);
    memcpy(r->rot, p->rot, sizeof r->rot);
    memset(r->w, 0, sizeof r->w);
    r->prev = r->v = r->sv = v3(0,0,0);
    r->sq = v3(1,1,1);
    r->hits.chips = 0;
    r->contact = (vec2){0};
    r->time = r->fly = r->still = r->impact = 0;
    r->shaking = r->resuming = r->last = false;
    r->away = r->hop = r->lift = r->returning = 0;
    r->gather = 1;
    r->assembling = r->landing = r->moving = false;
}

void ragdoll_assemble(ragdoll_t *r, const spill_t *from)
{
    ragdoll_pose(r, &(pose_t){0});
    int16_t cells[SPRITE_H][SPRITE_W] = {0};
    if (from) for (int i = 0; i < from->n; i++) cells[from->c[i].cy][from->c[i].cx] = i+1;
    for (int i = 0; i < r->n; i++) {
        piece_t *a = &r->piece[i];
        int c = a->cx < 0 ? 0 : cells[a->cy][a->cx];
        source_t *src = &r->source[i];
        src->grain = (int16_t)(c - 1);
        if (c) {
            const cube_t *g = &from->c[c-1];
            grain_t *own = &r->grain[c-1];
            own->from = g->p;
            /* where it would coast to, but not off the screen */
            vec3 end = v3_add(g->p,v3_scale(g->v,.3f));
            own->drift = v3_sub(v3(clampf(end.x,-228,228),clampf(end.y,-228,228),clampf(end.z,-60,60)),g->p);
            own->turn = g->r; own->spin = v3_scale(g->w,.3f);
            own->loose = spill_colour(g);
        }
        src->start = random01(r)*.42f + (a->b.y+.5f)*.011f;
    }
    r->p.y = DROP_PX;
    r->assembling = true;
}

void ragdoll_last(ragdoll_t *r) { r->last = r->toe >= 0; }

static float wrap(float a) { return a - roundf(a / 6.2831853f)*6.2831853f; }

static void limp(ragdoll_t *r)
{
    r->resuming = r->moving || r->landing || r->still > 0;
    /* A shake during assembly still owes her the toe after she flops. Once
     * she has left it on the floor, interrupting the trick spends it. */
    if (!r->assembling && (r->away > 0 || r->still > 0)) r->last = false;
    r->returning = r->away;
    r->landing = false;
    r->moving = true;
    r->time = r->still = 0;
    r->fly = fmaxf(r->fly,.001f);
}

void ragdoll_hand(ragdoll_t *r, bool shaking, vec3 swing)
{
    bool start = !r->shaking && shaking;
    if (r->shaking && !shaking && r->moving) {
        r->time = 0;
        r->release.pos = r->p;
        memcpy(r->release.rot,r->rot,sizeof r->rot);
        r->velocity = r->v;
        r->squash = r->sq;
        r->scale = r->fly;
    }
    r->shaking = shaking;
    if (!shaking) return;
    if (r->assembling) {
        r->gather = fmaxf(r->gather,(RAGDOLL_ASSEMBLE_S-r->time)/.3f);
        return;
    }
    if (start) limp(r);
    float g = v3_len(swing);
    if (!g) return;
    /* A real hand turns round seven times a second. Thrown afresh each time she would only tremble in the middle, so she gets
     * room to fly: a full throw every third of a second, and in between just a nudge. */
    if (r->thrown < THROW_S && !start) {
        r->v = v3_add(r->v,v3_scale(swing,70/fmaxf(1,g*.5f)));
        return;
    }
    r->thrown = 0;
    const float k = clampf(.72f+.13f*g,.85f,1.3f), x = swing.x/g, y = swing.y/g;
    /* Along the hand, and always up off the floor or down off the ceiling: that is what bounces. */
    const float up = r->p.y > 110 ? -1 : r->p.y < 60 || y > -.3f ? 1 : -1;
    r->v.x = clampf(r->v.x*.25f + (x*560 + (random01(r)-.5f)*380)*k,-820,820);
    r->v.y = up*(440 + 150*fabsf(y) + random01(r)*230)*k;
    r->v.z = (random01(r)-.5f)*420*k;
    /* Head over heels, mostly on the way she was already turning, and never twice about the same axis. */
    const float way = fabsf(r->w[0].z) > 1.5f && random01(r) < .7f ? r->w[0].z : random01(r) < .5f ? -1 : 1;
    r->w[0] = v3((random01(r)-.5f)*7*k,(random01(r)-.5f)*8*k,copysignf(4.f + random01(r)*4.5f,way)*k);
}

static void jostle(ragdoll_t *r, float speed)
{
    /* One scattered piece in ten, without walking the whole model on every hit. */
    for (int group = 0; group+9 < r->n; group += 10) {
        int i = group + (int)(10*random01(r));
        spring_t *s = &r->spring[i];
        if (!s->active) {
            r->index[r->loose++] = i;
            s->active = true;
        }
        float k = speed*.045f;
        s->speed.x += (random01(r)-.5f)*k;
        s->speed.y += (random01(r)-.3f)*k;
        s->speed.z += (random01(r)-.5f)*k;
    }
}

static void bounce(ragdoll_t *r, float *p, float *v, float *u, float *w, float *compress,
                   float *stretch, float lo, float hi, float dt)
{
    float speed = fabsf(*v);
    *p += *v * dt;
    if (*p >= lo && *p <= hi) return;
    *p = clampf(*p, lo, hi);
    *v *= speed > 90 ? -.8f : 0;
    *u *= .95f;
    *w *= .95f;
    if (speed <= 140) return;
    if (p == &r->p.x) r->contact.x = *p == lo ? -speed : speed;
    if (p == &r->p.y) r->contact.y = *p == lo ? -speed : speed;
    r->impact = clampf(speed / 780, r->impact, 1);
    *compress -= clampf(speed / 80, 0, 10);
    *stretch += clampf(speed / 150, 0, 5.5f);
    r->w[0].z += (random01(r)-.5f)*speed*.008f;
    if (speed <= 260) return;
    jostle(r,speed);
}

static vec3 limit(vec3 a, float b)
{
    return v3(clampf(a.x,-b,b), clampf(a.y,-b,b), clampf(a.z,-b,b));
}

/* Legs, ears and tail go everywhere: thrown about by every change of speed, and never quite in step with one another. */
static void flail(ragdoll_t *r, vec3 gravity, float dt)
{
    const float t = r->time, tail = fcos(t*17);
    const vec3 wave[LIMBS] = {
        {0}, {.3f*fsin(t*9), .25f*fsin(t*6), .38f*fsin(t*7.5f)},
        {.5f*fsin(t*13), 0, .95f*fsin(t*15)}, {.5f*fsin(t*13+1), 0, -.95f*fsin(t*15+.6f)},
        {.8f*fsin(t*17), .5f*tail, .95f*tail},
        {1.25f*fsin(t*14), 0, .55f+.6f*fsin(t*11)}, {1.25f*fsin(t*14+3.1f), 0, -.55f-.6f*fsin(t*11+1.4f)},
        {fsin(t*14+1.6f), 0, .4f+.45f*fsin(t*12)}, {fsin(t*14+4.7f), 0, -.4f-.45f*fsin(t*12+2)}
    };
    const vec3 acc = limit(v3_scale(v3_sub(r->v,r->prev),1/dt),9000);
    r->prev = r->v;
    const mat3 body = mat3_euler(r->rot[0]);
    const vec3 f = mat3_tmul(&body,v3_sub(v3_scale(gravity,20),v3_scale(acc,.026f)));
    for (int i = 1; i < LIMBS; i++) {
        const vec3 d = dir[i], torque = v3(d.y*f.z-d.z*f.y, d.z*f.x-d.x*f.z, d.x*f.y-d.y*f.x);
        const vec3 force = v3_scale(v3_sub(v3_scale(wave[i],r->fly),r->rot[i]),mixf(stiff[i],190,r->fly));
        r->w[i] = v3_add(r->w[i],v3_scale(v3_sub(v3_add(torque,force),v3_scale(r->w[i],9)),dt));
        r->rot[i] = limit(v3_add(r->rot[i],v3_scale(r->w[i],dt)),i == 1 ? .9f : 1.8f);
    }
}

static void tumble(ragdoll_t *r, vec3 gravity, float dt)
{
    vec3 fall = v3_scale(gravity,.62f*1100);
    fall.z -= r->p.z*3;
    r->v = v3_add(r->v,v3_scale(fall,dt));
    bounce(r,&r->p.x,&r->v.x,&r->v.y,&r->v.z,&r->sv.x,&r->sv.y,-112,112,dt);
    bounce(r,&r->p.y,&r->v.y,&r->v.z,&r->v.x,&r->sv.y,&r->sv.z,0,165,dt);
    bounce(r,&r->p.z,&r->v.z,&r->v.x,&r->v.y,&r->sv.z,&r->sv.x,-60,60,dt);
    r->fly += (1-r->fly)*dt*6;
    r->time += dt;
    r->thrown += dt;
    r->w[0] = limit(v3_scale(r->w[0],1-.3f*dt),11);
    vec3 a = v3_add(r->rot[0],v3_scale(r->w[0],dt));
    r->rot[0] = v3(wrap(a.x),wrap(a.y),wrap(a.z));
    r->sv = v3_add(v3_scale(r->sv,1-13*dt),v3_scale(v3_sub(v3(1,1,1),r->sq),330*dt));
    vec3 sq = v3_add(r->sq,v3_scale(r->sv,dt));
    r->sq = v3(clampf(sq.x,.55f,1.4f),clampf(sq.y,.55f,1.4f),clampf(sq.z,.55f,1.4f));
    flail(r,gravity,dt);
}

static void springs(ragdoll_t *r, float dt)
{
    for (int i = r->loose-1; i >= 0; i--) {
        spring_t *s = &r->spring[r->index[i]];
        s->speed = v3_add(v3_scale(s->speed,1-(r->shaking ? 6 : 19)*dt), v3_scale(s->offset,(r->shaking ? -60 : -160)*dt));
        s->offset = v3_add(s->offset,v3_scale(s->speed,dt));
        if (v3_dot(s->offset,s->offset) < .0001f && v3_dot(s->speed,s->speed) < .01f) {
            *s = (spring_t){0};
            r->index[i] = r->index[--r->loose];
        }
    }
}

static vec3 lerp3(vec3 a, vec3 b, float t) { return v3_add(a,v3_scale(v3_sub(b,a),t)); }

/* Lie across the slope, whichever side is closer. Then unfold from the haunches up. */
static event_id_t recover(ragdoll_t *r, vec3 g, float dt)
{
    if (!r->time) {
        float length = sqrtf(g.x*g.x+g.y*g.y);
        vec3 down = length > .1f ? v3(g.x/length,g.y/length,0) : v3(0,-1,0);
        r->floor = v3(112*down.x,82+82*down.y,0);
        /* Near vertical she falls on her side. Against a side wall she folds lengthways. */
        float angle = copysignf(1.48f,down.y) * (1-fabsf(down.x));
        if (down.x < 0) angle = -angle;
        if (fabsf(wrap(angle-r->rot[0].z)) > 1.57f) angle = wrap(angle+3.14159f);
        r->side = v3(.12f,0,angle);
    }
    const float was = r->time;
    r->time += dt;
    float t = r->time;
    float drop = ease(t/.5f), rise = ease((t-.65f)/.38f);
    float coast = t*(1-drop)*(1-drop);
    vec3 p = v3_add(lerp3(r->release.pos,r->floor,drop),v3_scale(r->velocity,coast));
    r->p = v3_scale(v3(clampf(p.x,-112,112),clampf(p.y,0,165),clampf(p.z,-60,60)),1-rise);
    r->v = r->prev = r->sv = v3(0,0,0);
    float bump = ease((t-.88f)/.15f)*(1-ease((t-1.03f)/.07f));
    float squash = .1f*ease((t-.31f)/.1f)*(1-ease((t-.41f)/.09f));
    r->sq = lerp3(r->squash,v3(1,.78f-squash,1),drop);
    r->sq = lerp3(r->sq,v3(1,1,1),rise);
    r->sq.y += .04f*bump;
    r->fly = mixf(r->scale,.8f,drop)*(1-rise);
    static const vec3 folded[LIMBS] = {
        {0}, {.48f,0,-.32f}, {0,0,-.72f}, {0,0,.72f}, {.3f,0,-.65f},
        {-1.28f,0,.65f}, {-1.1f,0,-.58f}, {1.1f,0,.55f}, {1.1f,0,-.55f}
    };
    float back = ease((t-.65f)/.23f), front = ease((t-.73f)/.26f), head = ease((t-.81f)/.29f);
    for (int i = 0; i < LIMBS; i++) {
        vec3 from = r->release.rot[i], goal = i ? folded[i] : r->side;
        if (!i) from.z = goal.z + wrap(from.z-goal.z);
        float up = i >= 7 || i == 4 ? back : i >= 5 ? front : i ? head : rise;
        r->rot[i] = v3_scale(lerp3(from,goal,drop),1-up);
        r->w[i] = v3(0,0,0);
    }
    if (r->last) r->away = ease((t-.24f)/.26f);
    if (was < .32f && t >= .32f) jostle(r,420);
    if (t >= 1.1f-1e-6f) r->moving = false;
    if (was < .5f-1e-6f && t >= .5f-1e-6f) return EV_HEAP;
    return EV_NONE;
}

static event_id_t last_block(ragdoll_t *r, float dt)
{
    const float t = r->still;
    float look = ease((t-.25f)/.25f)*(1-ease((t-.85f)/.25f));
    r->rot[1] = v3(.14f*look,25*RAD*look,-.12f*look);
    r->hop = clampf((t-.5f)*5,0,2);
    r->away = 1-ease(r->hop-1);
    float phase = r->hop > 1 ? r->hop-1 : r->hop;
    r->lift = (r->hop > 1 ? 56 : 25)*4*phase*(1-phase);
    float squash = .035f*(1-ease(fabsf(t-.96f)/.06f));
    r->sq = v3(1+squash*.5f,1-squash,1);
    if (t >= 1.1f-1e-6f) r->last = false;
    if (t-dt < .9f-1e-6f && t >= .9f-1e-6f) return EV_LAST;
    if ((t-dt < .5f-1e-6f && t >= .5f-1e-6f) || (t-dt < .7f-1e-6f && t >= .7f-1e-6f)) return EV_HOP;
    return EV_NONE;
}

event_id_t ragdoll_step(ragdoll_t *r, vec3 gravity, float dt)
{
    if (dt <= 0) return EV_NONE;
    r->contact = (vec2){0};
    hits_step(&r->hits,dt);
    event_id_t beat = EV_NONE;
    /* On picking her up again the new impulse only acts from the moment of contact. */
    if (r->resuming) { dt = fminf(dt,.008f); r->resuming = false; }
    int steps = dt > 2.f/60 ? 3 : dt > 1.f/60 ? 2 : 1;
    dt /= steps;
    for (int i = 0; i < steps; i++) {
        event_id_t e = EV_NONE;
        if (r->assembling) {
            r->time += dt*r->gather;
            /* Gathering under a moving hand, the head and paws already hang loose. */
            float slack = r->shaking ? ease(r->time/RAGDOLL_ASSEMBLE_S) : 0;
            r->rot[1].x = .38f*slack;
            r->rot[5].z = .58f*slack;
            r->rot[6].z = -.48f*slack;
            if (r->last && !r->shaking) r->away = ease(r->time/RAGDOLL_ASSEMBLE_S);
            if (r->time >= RAGDOLL_ASSEMBLE_S - 1e-6f) {
                r->time = 0;
                if (r->shaking) limp(r);
                else r->landing = true;
                r->assembling = false;
            }
        } else if (r->landing) {
            r->time += dt;
            float t = r->time / .12f;
            if (t < 1) r->p.y = DROP_PX * (1 - t*t);
            else {
                if (r->p.y > 0) r->impact = .35f;
                r->p.y = 0;
                float squash = .055f * (1 - ease(fabsf(2*t - 3)));
                r->sq = v3(1 + squash*.5f, 1 - squash, 1 + squash*.5f);
                if (t >= 2) r->landing = false;
            }
        } else if (r->moving) {
            if (r->shaking) tumble(r,gravity,dt);
            else e = recover(r,gravity,dt);
            if (r->returning > 0) {
                r->returning = fmaxf(0,r->returning-dt*3);
                r->away = r->returning;
                r->lift *= 1-12*dt;
            }
            springs(r,dt);
        } else {
            r->still += dt;
            if (r->last) e = last_block(r,dt);
        }
        if (e) beat = e;
    }
    return beat;
}

bool ragdoll_ready(const ragdoll_t *r) { return !r->last && r->still >= RAGDOLL_STILL_S; }

float ragdoll_settled(const ragdoll_t *r) { return r->still; }

float ragdoll_impact(ragdoll_t *r)
{
    float impact = r->impact;
    r->impact = 0;
    return impact;
}

ragdoll_info_t ragdoll_info(const ragdoll_t *r)
{
    return (ragdoll_info_t){{r->p.x,r->p.y}, r->fly};
}

typedef struct { mat3 m; vec3 origin; cube_rot_t cube; } part_t;

static vec3 transform(const part_t *p, vec3 v) { return v3_add(mat3_mul(&p->m,v), p->origin); }

/* Fold the pivots, squash, body turn and camera into one transform per part. */
static void skeleton(const ragdoll_t *r, part_t *part, float yaw, float pitch, float q)
{
    mat3 cam = cam_matrix(yaw,pitch), body = mat3_euler(r->rot[0]);
    mat3 view = mat3_mat(&cam,&body);
    mat3 base = view, head = view;
    cube_rot(&part[0].cube,&base,LEBU_Q*.515f);
    for (int i = 0; i < 9; i += 3) {
        view.m[i] *= q*r->sq.x;
        view.m[i+1] *= q*r->sq.y;
        view.m[i+2] *= q*r->sq.z;
    }
    /* Plant her feet for the soft squash. In flight she turns about her middle. */
    vec3 axis = v3(0, r->landing ? 0 : 11, 0);
    vec3 centre = mat3_mul(&cam, v3_add(r->p, model_px(axis)));
    part[0].m = view;
    part[0].origin = v3_sub(centre,mat3_mul(&view,axis));
    for (int i = 1; i < LIMBS; i++) {
        const part_t *parent = &part[i == 2 || i == 3 ? 1 : 0];
        vec3 pivot = transform(parent,r->pivot[i]);
        for (int j = 1; j <= (bendy[i] ? SLICES : 1); j++) {
            int k = slice_index(i,j);
            float t = bendy[i] ? j*(1.25f/SLICES) : 1;
            mat3 turn = mat3_euler(v3_scale(r->rot[i],t));
            part[k].m = mat3_mat(&parent->m,&turn);
            part[k].origin = v3_sub(pivot,mat3_mul(&part[k].m,r->pivot[i]));
            mat3 face = mat3_mat(parent == part ? &base : &head,&turn);
            if (i == 1) head = face;
            cube_rot(&part[k].cube,&face,LEBU_Q*.515f);
        }
    }
    if (r->moving) {
        /* When she turns head-first into an edge, keep the face in shot. */
        vec3 head_centre = transform(&part[1],v3(0,21.4f,.6f));
        float edge = 240*(1-head_centre.z/LEBU_FOCAL) - 6.55f*q;
        vec3 shift = v3_sub(v3(clampf(head_centre.x,-edge,edge),clampf(head_centre.y,-edge,edge),head_centre.z),head_centre);
        for (int i = 0; i < PARTS; i++) part[i].origin = v3_add(part[i].origin,shift);
    }
}

static vec3 block_centre(const ragdoll_t *r, const part_t *part, int i)
{
    const piece_t *a = &r->piece[i];
    vec3 model = point(a->b);
    vec3 p = transform(&part[a->part],model);
    /* Interpolate centres across slice boundaries so the tips stay attached. */
    if (a->blend) p = lerp3(p,transform(&part[a->neighbour],model),a->blend);
    if (r->loose && r->spring[i].active) p = v3_add(p,mat3_mul(&part[0].m,r->spring[i].offset));
    return p;
}

hits_t *ragdoll_hits(ragdoll_t *r) { return &r->hits; }

float ragdoll_contacts(ragdoll_t *r, float yaw, float pitch)
{
    vec2 hit = r->contact;
    r->contact = (vec2){0};
    if (!hit.x && !hit.y) return 0;
    part_t part[PARTS];
    skeleton(r,part,yaw,pitch,LEBU_Q*(1-.27f*r->fly));
    for (int i = 0; i < r->n; i++) {
        vec3 p = block_centre(r,part,i);
        /* As in cubelist_add, ignore anything too close to project. */
        vec2 at = p.z > LEBU_FOCAL*.8f ? (vec2){-480,-480} : project(p);
        r->screen[i] = (hit_point_t){(int16_t)(clampf(at.x,-480,960)*4), (int16_t)(clampf(at.y,-480,960)*4)};
    }
    if (hit.x) hits_start(&r->hits,hit.x < 0 ? -1 : 1,0,fabsf(hit.x),r->screen,r->n,r->seed);
    if (hit.y) hits_start(&r->hits,0,hit.y < 0 ? -1 : 1,fabsf(hit.y),r->screen,r->n,r->seed);
    return fminf(1,fmaxf(fabsf(hit.x),fabsf(hit.y))/780);
}

void ragdoll_add(cubelist_t *l, const ragdoll_t *r, float yaw, float pitch, float reveal, float push, vec2 lcd_shift)
{
    if (reveal >= 1) return;
    float q = LEBU_Q*(1-.27f*r->fly), back = ease((push-.35f)/.6f);
    part_t part[PARTS];
    skeleton(r,part,yaw,pitch,q);
    cube_rot_t spin[SPINS];
    float arc[SPINS+1] = {0};
    vec3 angle = v3_add(r->rot[0],v3(pitch*RAD,-yaw*RAD,0));
    float cs = 0, sn = 0;
    float coast = 0, wc = 1, ws = 0;
    /* Run the whole swirl, including the last blocks growing in, before she drops. */
    const float gather = r->time * (1.65f / RAGDOLL_ASSEMBLE_S);
    if (r->assembling) {
        cs = fcos(gather*7); sn = fsin(gather*7);
        /* Loose cubes coast on, then the whole swarm turns like water going down a drain, tightening as it goes. */
        coast = gather/(gather+.3f);
        const float whirl = 3.4f*gather*gather/(gather+.35f), tight = 1-.3f*ease(gather*1.2f);
        wc = fcos(whirl)*tight; ws = fsin(whirl)*tight;
    }
    if (r->assembling || reveal > 0 || back > 0 || r->loose) {
        for (int j = 0; j < SPINS; j++) {
            float t = j * (1.f/(SPINS-1));
            vec3 a;
            if (r->assembling) {
                a = lerp3(v3(5,4,0),angle,t);
                arc[j] = (1-t)*fsin(t*3.14f)*140;
            } else if (back > 0) a = v3_scale(angle,1-t);
            else if (reveal > 0) a = v3_add(angle,v3(t*1.6f,t*1.3f,0));
            else a = v3_add(angle,v3(t,-t,t));
            mat3 turn = mat3_euler(a);
            cube_rot(&spin[j],&turn,LEBU_Q*.515f);
        }
    }
    /* At contact the cube is a flat, unshaded 7 px ink mark, with no parallax. */
    cube_rot_t flat = {.n[4] = {0,0,1}};
    if (back > 0) for (int j = 0; j < 8; j++)
        flat.corner[j] = v3(j&1 ? 3.5f : -3.5f, j&2 ? 3.5f : -3.5f, 0);
    cube_rot_t single;
    for (int i = 0; i < r->n; i++) {
        const piece_t *a = &r->piece[i];
        float fl = reveal > 0 ? ease((reveal*1.45f-a->delay)/.3f) : 0;
        if (fl >= 1) continue;
        const part_t *part_i = &part[a->part];
        const cube_rot_t *cube = &part_i->cube;
        vec3 p = block_centre(r,part,i);
        float size = q, light = a->shade, rims = 1;
        rgb_t col = coat[a->b.colour];
        uint8_t hide = a->b.hide;
        if (r->loose && r->spring[i].active) {
            vec3 o = r->spring[i].offset;
            float d = fabsf(o.x)+fabsf(o.y);
            if (d > .08f) {
                hide = 0;
                cube = &spin[(int)(clampf(d,0,1)*(SPINS-1))];
            }
        }
        if (r->assembling) {
            hide = 0;
            const source_t *src = &r->source[i];
            float age = gather-src->start;
            if (src->grain >= 0) {
                const grain_t *g = &r->grain[src->grain];
                float t = ease(age/.8f);
                float phase = t*(SPINS-1);
                int j = (int)phase;
                float w = mixf(arc[j],arc[j+1],phase-j);
                float x = (cs*src->swirl.x-sn*src->swirl.y)*w, y = (sn*src->swirl.x+cs*src->swirl.y)*w*.6f;
                /* Each grain coasts on with the speed it had, and is gathered in from there. */
                vec3 at = v3_add(g->from,v3_scale(g->drift,coast));
                at = v3(wc*at.x-ws*at.y,ws*at.x+wc*at.y,at.z);
                /* A square heap turned on its corner is wider than the screen: draw it in to a round one, then hold it to the glass. */
                const float r2 = at.x*at.x+at.y*at.y;
                if (r2 > 218*218) { const float in = mixf(1,218/sqrtf(r2),fminf(1,gather*5)); at.x *= in; at.y *= in; }
                p = v3_add(lerp3(at,p,t),v3(x,y,y));
                const float edge = 232*(1-fmaxf(p.z,0)*(1/LEBU_FOCAL))-5;
                p.x = clampf(p.x,-edge,edge); p.y = clampf(p.y,-edge,edge);
                col = (rgb_t){mixf(g->loose.r,col.r,t),mixf(g->loose.g,col.g,t),mixf(g->loose.b,col.b,t)};
                if (t < 1) {
                    /* From its own angle to hers, the short way round. */
                    const vec3 own = v3_add(g->turn,v3_scale(g->spin,coast));
                    const mat3 turn = mat3_euler(lerp3(v3(wrap(own.x-angle.x)+angle.x,wrap(own.y-angle.y)+angle.y,wrap(own.z-angle.z)+angle.z),angle,t));
                    cube_rot(&single,&turn,LEBU_Q*.515f);
                    cube = &single;
                }
                size = mixf(10,q,t);
            } else {
                size *= ease((age-.5f)/.35f);
                if (!size) continue;
            }
        }
        if (i == r->toe && r->away > 0) {
            float t = r->hop;
            p = lerp3(p,v3(150-30*fminf(1,t),-209,0),r->away);
            p.y += r->lift;
            mat3 turn = mat3_euler(v3(.3f,.4f,t*3.14159f));
            cube_rot(&single,&turn,LEBU_Q*.515f);
            cube = &single;
            hide = 0;
            size = mixf(size,LEBU_Q*1.15f,r->away);
        }
        if (fl > 0) {
            hide = 0;
            p = v3_add(p,v3(a->b.x*fl*2.4f, fl*(8+a->shade*14), fl*28));
            cube = &spin[(int)(fl*(SPINS-1)+.5f)];
            size *= 1-fl;
        }
        if (back > 0) {
            hide = 0;
            float t = ease(back*1.5f-a->delay*.5f);
            if (a->cx >= 0) {
                vec3 h = v3(SPRITE_X + a->cx*LCD_CELL + 4 - 240 + lcd_shift.x,
                            236 - SPRITE_Y - a->cy*LCD_CELL - lcd_shift.y, 0);
                if (t == 1) {
                    cubelist_add(l,&flat,h,1,0,(rgb_t){36,42,28},1.f/.35f,0);
                    continue;
                }
                p = lerp3(p,h,t);
                cube = &spin[(int)(t*(SPINS-1)+.5f)];
                size = mixf(size,7,t);
                col = (rgb_t){mixf(col.r,36,t),mixf(col.g,42,t),mixf(col.b,28,t)};
                rims = 1-t;
                light = mixf(light,1.05f,t);
            } else {
                size *= 1-ease(t*1.7f);
                p.z *= 1-t;
                if (size < .4f) continue;
            }
        }
        cubelist_add(l,cube,p,size*(1.f/LEBU_Q),hide,col,light,rims);
    }
    for (int i = 0; i < r->hits.chips; i++) {
        const chip_t *c = &r->hits.chip[i];
        const piece_t *a = &r->piece[c->block];
        float t = fminf(1, c->age*4), out = t*(2-t);
        float home = ease((c->age-.25f)*(1.f/.45f));
        vec3 p = v3(c->from.x + out*c->travel.x, c->from.y + out*c->travel.y, 0);
        if (home > 0) p = lerp3(p,block_centre(r,part,c->block),home);
        float turn = c->turn * (out + .4f*home);
        mat3 m = mat3_euler(v3(turn,turn*.7f,turn*.45f));
        cube_rot(&single,&m,LEBU_Q*.515f);
        cubelist_add(l,&single,p,c->scale*(q/LEBU_Q),0,coat[a->b.colour],a->shade,1);
    }
}
