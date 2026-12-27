/* Everything lebu_core cannot know about: the chip, its sensors and its second core. */
#pragma once
#include "lebu.h"

void device_start(void);                                   /* before lebu_create */
void device_both(void (*fn)(void *ctx, int part), void *ctx);  /* run a job on both cores */
bool device_jpeg(void *ctx, const pak_item_t *it, uint16_t *rgb, uint8_t *alpha);
void *device_alloc(size_t bytes, bool fast);
uint32_t device_now_us(void);
void device_loader(lebu_t *l);                              /* decode pictures in the background from now on */
const uint8_t *device_art(size_t *n);                       /* the artwork partition, mapped into memory */
/* This tick's input: motion, buttons, and anything a remote command is playing. Touch comes from the engine. */
void device_input(lebu_input_t *in, float dt);
void device_events(lebu_t *l);                              /* sound and vibration for what just happened */
size_t device_cache_bytes(void);                            /* what the picture cache may use */
bool store_load(care_t *c);                                 /* false, with 2 hearts, if nothing usable is stored */
bool store_save(const care_t *c);
void device_usb(float dt);      /* once a frame: brings back a USB link that did not survive a restart */
void device_save(lebu_t *l, float dt);                      /* saves changed hearts, off the drawing path */
