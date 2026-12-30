#pragma once
#include <3ds.h>
#include <citro2d.h>
#include "showdown.h"

bool battle_init(C2D_TextBuf buffer);
void ui_text(const char *s, float x, float y, float height, float limit, u32 color);
void entry_caption(const char *s, float seconds);
void search_bottom(int focus, bool near);
void pause_top(int card, int greeting);
void pause_bottom(int row, int card);
int pause_card_step(int card, int direction);
int pause_touch(int x, int y, bool cards);
bool level_open(void);
bool level_update(u32 down, float seconds);
void level_top(void);
void level_bottom(void);
void autosave_banner(C3D_RenderTarget *top, float seconds, bool on_level);
void difficulty_top(int hard);
void prepare_new_game(void);
bool clear_carryover(void);
bool debug_available(void);
void debug_bottom(bool exploring);
void debug_action(bool exploring, int row);
enum StoryPoint {
  JUMP_OPENING,
  JUMP_AISLE,
  JUMP_SEATED,
  JUMP_TOAST,
  JUMP_REPLY,
  JUMP_MATCH,
  JUMP_WIN,
  JUMP_CHAT,
  JUMP_SILVER,
  JUMP_LEVEL_TWO,
  JUMP_GOLD,
  JUMP_END,
  JUMP_COUNT
};
void debug_story_bottom(void);
void debug_jump(enum StoryPoint point);
void battle_exit(void);
void battle_new(int hard);
void battle_music(bool showdown);
bool battle_returned(void);
bool battle_search_notice(void);
bool battle_comic(void);
void battle_foreground(void);
bool battle_meeting(void);
bool battle_room(void);
void battle_wave(float x, float y, float scale);
bool battle_load(void);
void battle_open(void);
bool battle_update(u32 down, float seconds);
void battle_top(void);
void battle_bottom(void);
unsigned soul_mask(void);
unsigned search_mask(void);
void search_door(int spot);
void search_dialogue_update(float seconds);
bool search_dialogue_visible(void);
void search_dialogue_top(C2D_Image banner);
void search_dialogue_close(void);
unsigned pedestal_mask(void);
int tavern_level(void);
int soul_spot(void);
bool soul_look_down(void);
void soul_open(int spot);
bool soul_story(void);
bool soul_update(u32 down, float seconds);
void soul_top(void);
void soul_bottom(void);
