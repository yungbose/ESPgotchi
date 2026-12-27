#include "gesture.h"
#include "test.h"

static gesturer_t g;
static gesture_place_t place;

static void start(gesture_place_t p)
{
    gesture_init(&g);
    place = p;
}

static gesture_t finger(float t, float x, float y)
{
    return gesture_feed(&g, (touch_t){true, x, y}, place, false, t);
}

static gesture_id_t up(float t)
{
    return gesture_feed(&g, (touch_t){0}, place, false, t).id;
}

static gesture_id_t release(float t)
{
    CHECK(up(t) == G_NONE);
    return up(t + .05f);
}

static gesture_id_t tap(float t, float x, float y)
{
    CHECK(finger(t, x, y).id == G_NONE);
    return release(t + .08f);
}

static void stroke_follows_finger_even_off_her(void)
{
    start(GP_SIT);
    CHECK(finger(0, 240, 200).id == G_NONE);
    CHECK(finger(.02f, 249, 200).id == G_NONE);
    gesture_t s = finger(.04f, 250, 204);
    CHECK(s.id == G_STROKE && s.at.x == 250 && s.at.y == 204);
    CHECK(s.delta.x == 1 && s.delta.y == 4);
    CHECK(finger(.06f, 250, 204).id == G_NONE);
    CHECK(finger(.08f, 249, 204).id == G_STROKE);
    CHECK(finger(.12f, 450, 204).id == G_STROKE);
    CHECK(release(.15f) == G_NONE);
}

static void ear_taps_use_her_left_and_right(void)
{
    start(GP_SIT);
    CHECK(tap(0, 350, 110) == G_EAR_LEFT);
    CHECK(tap(.2f, 130, 110) == G_EAR_RIGHT);
}

static void nose_tap(void)
{
    start(GP_SIT);
    CHECK(tap(0, 240, 240) == G_NOSE);
    CHECK(tap(.2f, 264, 240) == G_NOSE);
    CHECK(tap(.4f, 265, 240) == G_NONE);
}

static void front_paw_taps(void)
{
    start(GP_SIT);
    CHECK(tap(0, 270, 455) == G_PAW_LEFT);
    CHECK(tap(.2f, 211, 479) == G_PAW_RIGHT);
}

static void chest_and_back_rubs_repeat_every_260_px(void)
{
    start(GP_SIT);
    CHECK(finger(0, 240, 300).id == G_NONE);
    for (int i = 1; i <= 6; i++) {
        gesture_t s = finger(i * .05f, 240, i % 2 ? 390 : 300);
        CHECK(s.id == (i % 3 ? G_STROKE : G_BELLY));
    }
    CHECK(release(.35f) == G_NONE);
    start(GP_BACK);
    CHECK(finger(0, 80, 390).id == G_NONE);
    CHECK(finger(.05f, 340, 390).id == G_STROKE);
    CHECK(finger(.1f, 341, 390).id == G_BELLY);
    CHECK(finger(.15f, 82, 390).id == G_STROKE);
    CHECK(finger(.2f, 83, 390).id == G_BELLY);
}

static void belly_distance_is_local_to_one_touch(void)
{
    start(GP_SIT);
    for (int i = 0; i < 2; i++) {
        float t = i * .5f;
        CHECK(finger(t, 240, 10).id == G_NONE);
        CHECK(finger(t + .05f, 240, 300).id == G_STROKE);
        CHECK(finger(t + .1f, 240, 400).id == G_STROKE);
        CHECK(finger(t + .15f, 240, 300).id == G_STROKE);
        CHECK(release(t + .2f) == G_NONE);
    }
}

static void two_tail_touches_spin(void)
{
    start(GP_SIT);
    CHECK(tap(0, 380, 300) == G_NONE);
    CHECK(tap(1.1f, 380, 300) == G_NONE);
    CHECK(finger(1.8f, 380, 300).id == G_NONE);
    CHECK(finger(1.85f, 370, 315).id == G_STROKE);
    CHECK(finger(1.9f, 360, 330).id == G_STROKE);
    CHECK(release(1.95f) == G_SPIN);
    CHECK(tap(2.2f, 380, 300) == G_NONE);
}

static void vertical_swipes_beside_her(void)
{
    start(GP_SIT);
    CHECK(finger(0, 20, 100).id == G_NONE);
    CHECK(finger(.55f, 30, 170).id == G_NONE);
    CHECK(release(.59f) == G_LIE);
    place = GP_LIE;
    CHECK(finger(1, 20, 400).id == G_NONE);
    CHECK(finger(1.2f, 20, 300).id == G_NONE);
    CHECK(release(1.3f) == G_SIT);
    CHECK(finger(2, 20, 200).id == G_NONE);
    CHECK(finger(2.5f, 20, 100).id == G_NONE);
    CHECK(release(2.61f) == G_NONE);
    CHECK(finger(3, 20, 100).id == G_NONE);
    CHECK(finger(3.1f, 150, 180).id == G_NONE);
    CHECK(release(3.2f) == G_NONE);
}

static void double_tap_beside_her(void)
{
    start(GP_SIT);
    CHECK(tap(0, 30, 200) == G_NONE);
    CHECK(tap(.41f, 30, 200) == G_NONE);
    CHECK(tap(.8f, 35, 200) == G_TREAT);
    CHECK(tap(1, 30, 200) == G_NONE);
    CHECK(tap(1.2f, 240, 200) == G_NONE);
}

static void push_begin_and_end_pair_up(void)
{
    for (int p = GP_SIT; p <= GP_CURL; p++) {
        start(p);
        CHECK(finger(0, 240, 370).id == G_NONE);
        CHECK(finger(.29f, 240, 370).id == G_NONE);
        CHECK(finger(.3f, 240, 370).id == G_PUSH_BEGIN);
        CHECK(finger(.5f, 270, 370).id == G_NONE);
        CHECK(up(.52f) == G_NONE);
        CHECK(finger(.55f, 270, 370).id == G_NONE);
        CHECK(release(.6f) == G_PUSH_END);
        CHECK(up(.7f) == G_NONE);
    }
}

static void resting_finger_while_moving_is_not_a_push(void)
{
    start(GP_SIT);
    for (int i = 0; i <= 40; i++)
        CHECK(gesture_feed(&g, (touch_t){true, 240, 240}, place, true, i * .02f).id == G_NONE);
    CHECK(finger(.82f, 240, 240).id == G_NONE);
    CHECK(finger(1.09f, 240, 240).id == G_NONE);
    CHECK(finger(1.13f, 240, 240).id == G_PUSH_BEGIN);
    CHECK(release(1.2f) == G_PUSH_END);
}

static void stroke_starting_beside_her_is_a_stroke(void)
{
    start(GP_SIT);
    CHECK(finger(0, 40, 240).id == G_NONE);
    CHECK(finger(.05f, 100, 240).id == G_NONE);
    gesture_t s = finger(.1f, 150, 240);
    CHECK(s.id == G_STROKE && s.at.x == 150 && s.delta.x == 50);
    CHECK(finger(.5f, 150, 240).id == G_NONE);
    CHECK(release(.55f) == G_NONE);
}

static void swipe_over_her_is_not_lie_down(void)
{
    start(GP_SIT);
    CHECK(finger(0, 240, 30).id == G_NONE);
    CHECK(finger(.1f, 240, 200).id == G_STROKE);
    CHECK(finger(.2f, 240, 478).id == G_STROKE);
    CHECK(release(.25f) == G_NONE);
}

static void flicker_does_not_end_a_stroke(void)
{
    start(GP_SIT);
    CHECK(finger(0, 240, 240).id == G_NONE);
    CHECK(finger(.02f, 250, 240).id == G_STROKE);
    CHECK(up(.04f) == G_NONE);
    gesture_t s = finger(.08f, 251, 242);
    CHECK(s.id == G_STROKE && s.delta.x == 1 && s.delta.y == 2);
    CHECK(release(.1f) == G_NONE);
}

static void new_touch_after_gap_keeps_both_taps(void)
{
    start(GP_SIT);
    CHECK(finger(0, 240, 240).id == G_NONE);
    CHECK(up(.08f) == G_NONE);
    gesture_t first = finger(.13f, 211, 455);
    CHECK(first.id == G_NOSE && first.at.x == 240 && first.at.y == 240);
    CHECK(release(.2f) == G_PAW_RIGHT);
}

static void tap_is_not_a_push(void)
{
    start(GP_SIT);
    CHECK(finger(0, 240, 240).id == G_NONE);
    CHECK(finger(.26f, 245, 240).id == G_NONE);
    CHECK(release(.27f) == G_NOSE);
    start(GP_SIT);
    CHECK(finger(0, 240, 240).id == G_NONE);
    CHECK(release(.28f) == G_NONE);
}

static void low_poses_use_only_the_lower_ellipse(void)
{
    for (int p = GP_LIE; p <= GP_CURL; p++) {
        start(p);
        CHECK(gesture_on_her(60, 390, p));
        CHECK(!gesture_on_her(60, 320, p));
        CHECK(!gesture_on_her(240, 240, p));
        CHECK(tap(0, 270, 455) == G_NONE);
        CHECK(tap(.2f, 240, 240) == G_NONE);
        CHECK(finger(.4f, 60, 390).id == G_NONE);
        CHECK(finger(.45f, 80, 390).id == G_STROKE);
    }
}

static void icons_only_in_pixel(void)
{
    start(GP_PIXEL);
    CHECK(tap(0, 316, 104) == G_BONE);
    CHECK(tap(.2f, 362, 104) == G_MOON);
    CHECK(finger(.4f, 240, 240).id == G_NONE);
    CHECK(finger(.8f, 240, 240).id == G_NONE);
    CHECK(finger(.85f, 260, 240).id == G_NONE);
    CHECK(release(.9f) == G_NONE);
    start(GP_SIT);
    CHECK(tap(0, 316, 104) == G_EAR_LEFT);
    CHECK(tap(.2f, 362, 104) == G_EAR_LEFT);
}

static void icon_targets_are_64_px(void)
{
    start(GP_PIXEL);
    CHECK(tap(0, 316, 72) == G_BONE);
    CHECK(tap(.2f, 316, 135) == G_BONE);
    CHECK(tap(.4f, 362, 72) == G_MOON);
    CHECK(tap(.6f, 362, 135) == G_MOON);
    CHECK(tap(.8f, 338, 104) == G_BONE);
    CHECK(tap(1, 340, 104) == G_MOON);
}

int main(void)
{
    RUN(stroke_follows_finger_even_off_her);
    RUN(ear_taps_use_her_left_and_right); RUN(nose_tap); RUN(front_paw_taps);
    RUN(chest_and_back_rubs_repeat_every_260_px); RUN(belly_distance_is_local_to_one_touch);
    RUN(two_tail_touches_spin); RUN(vertical_swipes_beside_her); RUN(double_tap_beside_her);
    RUN(push_begin_and_end_pair_up); RUN(resting_finger_while_moving_is_not_a_push);
    RUN(stroke_starting_beside_her_is_a_stroke); RUN(swipe_over_her_is_not_lie_down);
    RUN(flicker_does_not_end_a_stroke); RUN(new_touch_after_gap_keeps_both_taps); RUN(tap_is_not_a_push);
    RUN(low_poses_use_only_the_lower_ellipse); RUN(icons_only_in_pixel); RUN(icon_targets_are_64_px);
    DONE();
}
