#pragma once
#include <3ds.h>
#include <citro2d.h>

bool demo_init(void);
void demo_exit(void);
void demo_reset(void);
void demo_enter_bar(void);
void demo_at_bar(void);
void demo_update(u32 held, float seconds);
bool demo_near_femme(void);
bool demo_at_entrance(void);
bool demo_shoulder(float *sx, float *sy, float *scale);
int demo_focus(unsigned mask);
enum { RESTROOM_DOOR = 7, ENTRANCE_DOOR = 9, BACKROOM_DOOR = 10 };
void demo_draw(C3D_RenderTarget *top, unsigned mask, int encounter, bool look_down, unsigned keys, int level);
void demo_ripple(C2D_Image image, float x, float y, float width, float height, int level, int layer);
void demo_seated_keys(unsigned mask, float x, float y, float scale);
