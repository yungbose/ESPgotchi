#include "motion.h"
#include "vec.h"

static vec3 unit(vec3 v)
{
    const float n = v3_len(v);
    return n > 1e-6f ? v3_scale(v, 1.f / n) : v3(0, 1, 0);
}

static vec3 cross(vec3 a, vec3 b)
{
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

void motion_init(motion_t *m)
{
    *m = (motion_t){.grav = {0, 1, 0}, .rest = {0, 1, 0}, .you = {0, 0, 1}, .lost = true};
}

enum { SHAKE = 1, SWING = 2 };

/* Retain the latest push of each sign, separately on each axis. Zero means unused. */
static int reversals(motion_t *m, float dt)
{
    float axis[] = {m->fast.x, m->fast.y, m->fast.z};
    int best = 0;
    for (int i = 0; i < 3; i++) {
        float *age = m->age[i];
        for (int j = MOTION_SHAKE_REVERSALS; j >= 0; j--) {
            age[j] = fmaxf(0,age[j]-dt);
        }
        if (fabsf(axis[i]) > MOTION_PEAK_G) {
            int sign = axis[i] > 0 ? 1 : -1;
            if (m->sign[i] != sign) {
                for (int j = MOTION_SHAKE_REVERSALS; j > 0; j--) age[j] = age[j-1];
                m->sign[i] = sign;
            }
            age[0] = MOTION_SHAKE_WINDOW_S + 1e-6f;
        }
        while (best < MOTION_SHAKE_REVERSALS && age[best+1] > 0) best++;
    }
    return best;
}

static void detect_shake(motion_t *m, float dt)
{
    float power = v3_dot(m->fast, m->fast);
    /* Trapezoidal low pass: close to exponential decay even at the slower sample rates. */
    m->square += (power - m->square) * dt / (MOTION_ENERGY_S + .5f*dt);
    int changes = reversals(m, dt);
    if (!m->shaking) {
        if (changes < MOTION_REVERSALS || m->square <= MOTION_SHAKE_G*MOTION_SHAKE_G) return;
        m->shaking = true;
    }
    m->quiet = m->square < MOTION_END_G*MOTION_END_G ? m->quiet + dt : 0;
    if (m->quiet >= MOTION_END_S - 1e-6f) {
        m->shaking = m->reported = false;
        m->last_swing = m->rising = v3(0,0,0);
        return;
    }
    m->repeat -= dt;
    const float turns = m->turn / MOTION_TILT_DPS_G;
    if (changes >= MOTION_SHAKE_REVERSALS && m->square > fmaxf(MOTION_SHAKE_G*MOTION_SHAKE_G, turns*turns) &&
        (!m->reported || m->repeat <= 1e-6f)) {
        float f = (sqrtf(m->square)-MOTION_SHAKE_G) / (MOTION_SHAKE_HARD_G-MOTION_SHAKE_G);
        m->strength = mixf(MOTION_SHAKE_MIN, 1, clampf(f,0,1));
        m->pending |= SHAKE;
        m->reported = true;
        m->repeat = MOTION_SHAKE_REPEAT_S;
    }

    /* Confirm a peak on the first falling sample. Ignore ripples on the same stroke. */
    vec3 peak = m->rising;
    float high = v3_dot(peak,peak);
    if (power >= high) m->rising = m->fast;
    else {
        if (high > MOTION_PEAK_G*MOTION_PEAK_G && v3_dot(peak,m->last_swing) <= 0 &&
            v3_dot(peak,m->jolt) > MOTION_SWING_COS*sqrtf(high*v3_dot(m->jolt,m->jolt))) {
            m->last_swing = peak;
            m->swing = v3_scale(peak,-1);
            m->pending |= SWING;
        }
        m->rising = v3(0,0,0);
    }
}

/* How far she is turned like a steering wheel, as the person looking sees it: up in the world against up on the screen, both
 * across the line of sight. Turning or leaning the device alone leaves it at 0. Radians, right edge down is positive. */
static float rolled(const motion_t *m, float *sure)
{
    const vec3 up = v3_sub(m->grav, v3_scale(m->you, v3_dot(m->grav, m->you)));
    const vec3 top = v3_sub(v3(0, 1, 0), v3_scale(m->you, m->you.y));
    const float a = v3_len(up), b = v3_len(top);
    *sure = clampf((fminf(a, b) - .2f) * 4, 0, 1);        /* seen from right above there is no telling */
    if (*sure <= 0) return 0;
    return atan2f(v3_dot(cross(top, up), m->you), v3_dot(up, top));
}

/* The one who looks stays put while the device turns: carry them round with the gyro, as gravity is, but with nothing to correct
 * it. So whenever she has been held one way for long enough, that is straight on. */
static void follow_you(motion_t *m, vec3 gyro_dps, float dt)
{
    const vec3 off = v3_sub(gyro_dps, m->drift);
    if (v3_dot(off, off) < 1.f) m->drift = v3_add(m->drift, v3_scale(off, dt / 3));
    const vec3 turn = v3_scale(off, -RAD * dt), delta = cross(turn, m->you);
    m->you = unit(v3_add(v3_add(m->you, delta), v3_scale(cross(turn, delta), .5f)));

    const bool still = !m->shaking && m->square < MOTION_STILL_G*MOTION_STILL_G && m->turn < MOTION_STILL_DPS;
    const bool far = m->you.z < fcos(MOTION_YOU_FAR_DEG * RAD);
    m->you_clock = clampf(m->you_clock + (still ? dt : -2*dt), 0, MOTION_YOU_S);
    /* Once given up it goes all the way back to straight on, not just to where it was given up. */
    m->you_far = (far || (m->lost && m->you_far > 3)) && !m->shaking ? m->you_far + dt : 0;
    /* No hand is as still as a table. Picked up off one, shaken, or turned right round, she cannot know how she will be held:
     * the first steady second in the hand is straight on, for her eyes and for every tilt. */
    m->lying = m->turn < MOTION_TABLE_DPS ? m->lying + dt : 0;
    if (m->lying > 1.5f || m->shaking || m->you_far > 3) m->lost = true;
    float sure;
    const float roll = rolled(m, &sure);
    /* On its side is not how anyone holds it to look at her: wait. */
    const bool upright = m->grav.y > .77f * sqrtf(m->grav.x*m->grav.x + m->grav.y*m->grav.y) || m->grav.z > .9f;
    if (m->lost && upright && (m->you_clock >= MOTION_HELD_S || m->you_far > 3)) {
        const float k = fminf(1, dt / .12f);
        if (m->you.z < -.5f) m->you = v3(0, 0, 1);             /* behind the screen there is no shortest way round */
        m->you = unit(v3_add(m->you, v3_scale(v3_sub(v3(0, 0, 1), m->you), k)));
        m->rest = v3_dot(m->rest, m->grav) < -.9f ? m->grav : unit(v3_add(m->rest, v3_scale(v3_sub(m->grav, m->rest), k)));
        m->roll0 += (roll - m->roll0) * sure * k;
        if (!m->lying && m->you.z > .9998f && v3_dot(m->rest, m->grav) > .9998f) m->lost = false;
        return;
    }
    if (!still) return;
    m->roll0 += (roll - m->roll0) * sure * dt / MOTION_RECENTRE_S;
    if (m->you_clock >= MOTION_YOU_S - 1e-4f)
        m->you = unit(v3_add(m->you, v3_scale(v3_sub(v3(0, 0, 1), m->you), dt / MOTION_YOU_EASE_S)));
}

void motion_feed(motion_t *m, vec3 accel_g, vec3 gyro_dps, float dt)
{
    float length = v3_len(accel_g);
    if (!m->primed) {
        if (length > 0) {
            m->rest = m->grav = v3_scale(accel_g, 1.f / length);
            m->primed = true;
        }
        return;
    }

    /* The world turns opposite to the screen. Second-order rotation for a short IMU step. */
    vec3 turn = v3_scale(gyro_dps, -RAD * dt);
    vec3 delta = cross(turn, m->grav);
    vec3 predicted = v3_add(v3_add(m->grav, delta), v3_scale(cross(turn, delta), .5f));
    float trust = fmaxf(0, 1 - fabsf(length - 1) / MOTION_FILTER_G);
    /* A swing can pass through 1 g without pointing upwards. Follow the gyro then. */
    vec3 residual = v3_sub(accel_g,predicted);
    bool reversing = m->age[0][1] > 0 || m->age[1][1] > 0 || m->age[2][1] > 0;
    if (m->shaking && reversing && v3_dot(residual,residual) > MOTION_PEAK_G*MOTION_PEAK_G) trust = 0;
    float pull = trust * dt / (MOTION_FILTER_S + dt);
    m->grav = unit(v3_add(predicted, v3_scale(residual, pull)));
    m->fast = v3_sub(accel_g, m->grav);
    m->jolt = v3_add(m->jolt, v3_scale(v3_sub(m->fast, m->jolt), dt / (MOTION_JOLT_S + dt)));
    m->turn += (v3_len(gyro_dps) - m->turn) * dt / (MOTION_TURN_S + dt);
    detect_shake(m, dt);
    follow_you(m, gyro_dps, dt);

    if (v3_dot(gyro_dps, gyro_dps) > MOTION_RECENTRE_DPS*MOTION_RECENTRE_DPS ||
        v3_dot(m->fast, m->fast) > MOTION_RECENTRE_G*MOTION_RECENTRE_G) {
        m->clock = 0;
        return;
    }
    float alignment = v3_dot(m->rest, m->grav);
    if (alignment < fcos(MOTION_RECENTRE_TILT * MOTION_FULL_TILT_DEG * RAD)) {
        m->clock += dt;
        if (m->clock < MOTION_RECENTRE_S) return;
    } else {
        m->clock = 0;
    }
    vec3 towards = v3_sub(m->grav, m->rest);
    if (alignment < 0) {
        /* When turned upside down, take a step around the sphere, not through its centre. */
        towards = v3_sub(m->grav, v3_scale(m->rest, alignment));
        if (v3_dot(towards, towards) < 1e-8f)
            towards = cross(m->rest, fabsf(m->rest.x) < .9f ? v3(1, 0, 0) : v3(0, 1, 0));
        towards = unit(towards);
    }
    m->rest = unit(v3_add(m->rest, v3_scale(towards, dt / MOTION_RECENTRE_S)));
}

motion_out_t motion_read(motion_t *m)
{
    motion_out_t out = {.gravity = v3_scale(m->grav, -1), .jolt = v3_scale(m->jolt, -1),
        .shaking = m->shaking, .still = m->square < MOTION_STILL_G*MOTION_STILL_G && m->turn < MOTION_STILL_DPS};
    if (m->pending & SHAKE) out.shake = m->strength;
    if (m->pending & SWING) out.swing = m->swing;
    m->pending = 0;
    out.tracked = m->primed;
    out.you = (vec2){atan2f(m->you.x, m->you.z) / RAD, atan2f(m->you.y, sqrtf(m->you.x*m->you.x + m->you.z*m->you.z)) / RAD};
    float sure;
    out.roll = rolled(m, &sure) - m->roll0;
    out.roll = clampf(out.roll * sure / (MOTION_FULL_TILT_DEG * RAD), -1, 1);

    /* Tangents at rest: top towards the viewer, then right edge down.
     * With a side edge exactly down, use the upright screen's pitch axis as a fallback. */
    vec3 top = v3(0, m->rest.z, -m->rest.y);
    top = v3_dot(top, top) > 1e-6f ? unit(top) : v3(0, 0, -1);
    vec3 right = cross(m->rest, top);
    vec3 change = v3_sub(m->grav, m->rest);
    float x = v3_dot(change, right), y = v3_dot(change, top);
    float sine = sqrtf(x * x + y * y);
    float cosine = v3_dot(m->grav, m->rest);
    if (sine > 1e-6f) {
        float scale = atan2f(sine, cosine) / (sine * MOTION_FULL_TILT_DEG * RAD);
        out.tilt.x = clampf(x * scale, -1, 1);
        out.tilt.y = clampf(y * scale, -1, 1);
    }
    /* Held leaning back, a turn to the left or right looks a little like a wheel to one of these or the other, never to both. */
    const float least = fminf(fabsf(out.roll), fabsf(out.tilt.x));
    out.roll = out.roll * out.tilt.x > 0 ? copysignf(least, out.roll) : 0;
    return out;
}
