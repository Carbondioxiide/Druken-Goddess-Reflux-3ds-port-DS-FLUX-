#include <3ds.h>
#include <citro2d.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include "audio.h"
#include "battle.h"
#include "showdown.h"
#include "demo.h"
#include "intro_assets.h"
#include "pause_lines.h"

enum Page {
  PAGE_MENU,
  PAGE_DIFFICULTY,
  PAGE_START,
  PAGE_BATTLE,
  PAGE_SOUL,
  PAGE_CONTINUE,
  PAGE_SETTINGS,
  PAGE_LEVEL,
  PAGE_ENTRY,
  PAGE_CLEAR,
  PAGE_PAUSE,
  PAGE_EXIT,
};

#define MENU_X 72
#define MENU_Y 42
#define MENU_W 176
#define MENU_H 35
#define MENU_STEP 40
#define MENU_COUNT 4
#define SKIP_X 52
#define SKIP_Y 91
#define SKIP_W 216
#define SKIP_H 58

static C2D_TextBuf text_buf;

static const u32 pink = 0xff7540f4;
static const u32 white = 0xffeae7f5;
static const u32 dim = 0xffafa2bc;

static void button(int y, const char *name, bool selected, C2D_Image artwork) {
  C2D_DrawImageAt(artwork, MENU_X, y, 0, NULL, MENU_W / 532.0f, MENU_H / 109.0f);
  ui_text(name, 160, y + 7, 21, 144, selected ? white : pink);
}

static int touched_row(touchPosition touch) {
  if(touch.px < MENU_X || touch.px >= MENU_X + MENU_W || touch.py < MENU_Y ||
    touch.py >= MENU_Y + MENU_STEP * MENU_COUNT)
    return -1;
  int var3 = (touch.py - MENU_Y) / MENU_STEP;
  return touch.py < MENU_Y + var3 * MENU_STEP + MENU_H ? var3 : -1;
}

static const int sound_channels[] = {0, 2, 1};
static int sound_row;
static bool clear_yes, clear_failed;
static const struct {
  const char *path, *text;
  float duration;
} greetings[] = {{"romfs:/story_SYS_NEWGAME_000.pcm", "Abandon all despair, ye who enter here.", 5.2f},
  {"romfs:/story_SYS_CONTINUE_000.pcm", "I've been waiting for so, so long.", 3.184f},
  {"romfs:/story_SYS_CONTINUE_010.pcm", "Who have you been with all this time?", 3.184f},
  {"romfs:/story_SYS_CONTINUE_020.pcm", "Hell with me beats reality, doesn't it?", 4.693f}};
static int entry_line;
static float entry_time;

static void start_entry(bool resume) {
  entry_line = resume ? 1 + rand() % 3 : 0;
  entry_time = 0;
  effect_play(resume ? "romfs:/story_me001.pcm" : "romfs:/story_OpenBarDoor_Entrance.pcm");
  voice_play(greetings[entry_line].path);
}

static void draw_bottom(enum Page page, int selection, C2D_Image background, C2D_Image button_art,
  C2D_Image selected_art, C2D_Image frame) {
  C2D_DrawImageAt(background, 0, 0, 0, NULL, 1, 1);
  C2D_DrawRectSolid(0, 0, 0, 320, 240, C2D_Color32(0, 0, 0, page == PAGE_MENU ? 55 : 182));
  C2D_DrawImageAt(frame, 0, 0, 0, NULL, .8f, 1);
  if(page == PAGE_DIFFICULTY) {
    button(29, "[Straight]", !selection, selection ? button_art : selected_art);
    button(68, "[Strong]", selection, selection ? selected_art : button_art);
    ui_text(
      selection ? "A stronger dose of difficulty." : "Straightforward difficulty.", 160, 106, 17, 263, white);
    ui_text(selection ? "Recommended for humans who want to" : "Recommended for humans who want", 160, 125,
      16, 263, dim);
    ui_text(selection ? "puke their guts out on Hell's liquor." : "to savor Hell's liquor.", 160, 142, 16,
      263, dim);
    button(166, "Confirm", true, selected_art);
    ui_text("Back", 160, 206, 16, 64, white);
    return;
  }
  if(page == PAGE_MENU) {
    static const char *items[] = {"New Game", "Continue", "Settings", "Quit Game"};
    for(int i = 0; i < MENU_COUNT; i++)
      if(i != selection)
        button(MENU_Y + i * MENU_STEP, items[i], false, button_art);
    button(MENU_Y + selection * MENU_STEP, items[selection], true, selected_art);
  } else if(page == PAGE_CONTINUE) {
    ui_text("No save data.", 160, 87, 23, 232, white);
    button(151, "Back", true, selected_art);
  } else if(page == PAGE_SETTINGS) {
    static const char *names[] = {"Music", "Sound Effects", "Voice"};
    ui_text("Settings", 160, 17, 21, 200, white);
    for(int i = 0; i < 3; i++) {
      int y = 41 + i * 36;
      char value[8];
      snprintf(value, sizeof value, "%d", audio_level(sound_channels[i]));
      C2D_DrawImageAt(sound_row == i ? selected_art : button_art, 31, y, 0, NULL, 258.f / 532, 35.f / 109);
      ui_text(names[i], 94, y + 7, 20, 110, white);
      ui_text("-", 171, y + 3, 28, 21, white);
      ui_text(value, 212, y + 6, 22, 32, white);
      ui_text("+", 256, y + 5, 23, 21, white);
    }
    button(149, "Clear Carryover", sound_row == 3, sound_row == 3 ? selected_art : button_art);
    button(185, "Back", sound_row == 4, sound_row == 4 ? selected_art : button_art);
  } else if(page == PAGE_CLEAR) {
    ui_text(clear_failed ? "Could not save setting." : "Clear New Game carryover?", 160, 36, 22, 270, white);
    ui_text("Start at Level 1 with 100 coins.", 160, 72, 18, 265, white);
    ui_text("Continue keeps your current save.", 160, 96, 17, 269, dim);
    button(129, "Clear", clear_yes, clear_yes ? selected_art : button_art);
    button(170, "Cancel", !clear_yes, clear_yes ? button_art : selected_art);
  }
}

static void draw_intro_bottom(void) {
  C2D_DrawRectSolid(0, 0, 0, 320, 240, C2D_Color32(0, 0, 0, 255));
  const u32 border = C2D_Color32(155, 155, 155, 255);
  C2D_DrawRectSolid(SKIP_X + 4, SKIP_Y, 0, SKIP_W - 8, 2, border);
  C2D_DrawRectSolid(SKIP_X + 4, SKIP_Y + SKIP_H - 2, 0, SKIP_W - 8, 2, border);
  C2D_DrawRectSolid(SKIP_X, SKIP_Y + 4, 0, 2, SKIP_H - 8, border);
  C2D_DrawRectSolid(SKIP_X + SKIP_W - 2, SKIP_Y + 4, 0, 2, SKIP_H - 8, border);
  C2D_DrawRectSolid(SKIP_X + 2, SKIP_Y + 2, 0, 2, 2, border);
  C2D_DrawRectSolid(SKIP_X + SKIP_W - 4, SKIP_Y + 2, 0, 2, 2, border);
  C2D_DrawRectSolid(SKIP_X + 2, SKIP_Y + SKIP_H - 4, 0, 2, 2, border);
  C2D_DrawRectSolid(SKIP_X + SKIP_W - 4, SKIP_Y + SKIP_H - 4, 0, 2, 2, border);
  ui_text("Skip", SKIP_X + SKIP_W / 2, SKIP_Y + 12, 34, 170, white);
}

int main(void) {
  gfxInitDefault();
  if(!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)) {
    gfxExit();
    return 1;
  }
  if(!C2D_Init(C2D_DEFAULT_MAX_OBJECTS)) {
    C3D_Fini();
    gfxExit();
    return 1;
  }
  C2D_Prepare();
  if(romfsInit() != 0) {
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 1;
  }
  C2D_SpriteSheet top_sheet = C2D_SpriteSheetLoad("romfs:/top.t3x");
  C2D_SpriteSheet bottom_sheet = C2D_SpriteSheetLoad("romfs:/bottom.t3x");
  C2D_SpriteSheet frame_sheet = C2D_SpriteSheetLoad("romfs:/frame.t3x");
  C2D_SpriteSheet message = C2D_SpriteSheetLoad("romfs:/message.t3x");
  C2D_SpriteSheet logo_sheet = C2D_SpriteSheetLoad("romfs:/logo.t3x");
  C2D_SpriteSheet button_sheet = C2D_SpriteSheetLoad("romfs:/button.t3x");
  C2D_SpriteSheet selected_sheet = C2D_SpriteSheetLoad("romfs:/button_selected.t3x");
  text_buf = C2D_TextBufNew(1024);
  if(!top_sheet || !bottom_sheet || !frame_sheet || !message || !logo_sheet || !button_sheet ||
    !selected_sheet || !text_buf || !demo_init() || !battle_init(text_buf)) {
    if(top_sheet)
      C2D_SpriteSheetFree(top_sheet);
    if(bottom_sheet)
      C2D_SpriteSheetFree(bottom_sheet);
    if(frame_sheet)
      C2D_SpriteSheetFree(frame_sheet);
    if(message)
      C2D_SpriteSheetFree(message);
    if(logo_sheet)
      C2D_SpriteSheetFree(logo_sheet);
    if(button_sheet)
      C2D_SpriteSheetFree(button_sheet);
    if(selected_sheet)
      C2D_SpriteSheetFree(selected_sheet);
    battle_exit();
    demo_exit();
    if(text_buf)
      C2D_TextBufDelete(text_buf);
    romfsExit();
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 1;
  }
  C3D_RenderTarget *top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
  C3D_RenderTarget *bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
  FILE *opening = fopen("romfs:/opening.bin", "rb");
  FILE *entry = fopen("romfs:/entry.bin", "rb");
  C3D_Tex film = {0};
  bool film_ready = C3D_TexInit(&film, 256, 256, GPU_RGB565);
  bool intro = opening && film_ready;
  if(film_ready)
    C3D_TexSetFilter(&film, GPU_LINEAR, GPU_LINEAR);
  const Tex3DS_SubTexture visible = {256, 144, 0, 1, 1, 1 - 144 / 256.f};
  u32 intro_frame = UINT32_MAX;
  u64 intro_start;
  bool intro_touch = false;
  u64 last_update = osGetTime();
  music_init();
  music_play(intro ? "romfs:/intro_audio.pcm" : "romfs:/menu_music.pcm", !intro);
  intro_start = osGetTime();
  enum Page page = PAGE_MENU;
  enum Page settings_return = PAGE_MENU;
  int pause_row = 0, pause_card = -1;
  int pause_greeting = -1;
  const MenuLine *menu_line = NULL;
  float menu_time = 0;
  u32 resume_held = 0;
  int selection = 0;
  int touch_selection = -1;
  bool running = true;
  enum { DEBUG_OFF, DEBUG_TOOLS, DEBUG_STORY } debug = DEBUG_OFF;
  bool from_tools = false;
  float search_notice = 0;
  while(aptMainLoop() && running) {
    hidScanInput();
    u32 down = hidKeysDown();
    u32 held = hidKeysHeld();
    resume_held &= held;
    u32 up = hidKeysUp();
    u64 now = osGetTime();
    float delta = (now - last_update) / 1000.0f;
    last_update = now;
    music_update();
    if(menu_line)
      menu_time += delta;
    enum Page previous_page = page;
    if(debug == DEBUG_STORY) {
      bool back = down & KEY_B;
      if(down & KEY_SELECT)
        debug = DEBUG_OFF;
      else if(down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        int x = t.px - 6, y = t.py - 26;
        if(x >= 0 && x < 312 && x % 156 < 152 && y >= 0 && y < 180 && y % 30 < 28) {
          enum StoryPoint point = 2 * (y / 30) + x / 156;
          if(point == JUMP_OPENING || point == JUMP_AISLE)
            demo_enter_bar();
          else
            demo_at_bar();
          debug_jump(point);
          page = (point == JUMP_SILVER || point == JUMP_GOLD) ? PAGE_SOUL : PAGE_BATTLE;
          search_notice = 0;
          touch_selection = -1;
          debug = DEBUG_OFF;
        } else if(t.py >= 208 && t.py < 236) {
          if(t.px >= 16 && t.px < 156)
            back = true;
          else if(t.px >= 164 && t.px < 304) {
            page = PAGE_MENU;
            selection = 0;
            touch_selection = -1;
            music_play("romfs:/menu_music.pcm", true);
            debug = DEBUG_OFF;
          }
        }
      }
      if(back)
        debug = from_tools ? DEBUG_TOOLS : DEBUG_OFF;
    } else if(debug == DEBUG_TOOLS) {
      if(down & (KEY_SELECT | KEY_B))
        debug = DEBUG_OFF;
      else if(down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        if(t.px >= 26 && t.px < 294 && t.py >= 34 && t.py < 230 && (t.py - 34) % 40 < 36) {
          int row = (t.py - 34) / 40;
          if(row == 4) {
            if(t.px < 156)
              debug = DEBUG_STORY;
            else if(t.px >= 164)
              debug = DEBUG_OFF;
          } else {
            if(row == 3 && page == PAGE_START)
              demo_at_bar();
            else
              debug_action(page == PAGE_START, row);
            debug = DEBUG_OFF;
          }
        }
      }
    } else if(!intro && (down & KEY_SELECT) &&
      (page == PAGE_MENU || page == PAGE_START || page == PAGE_BATTLE || page == PAGE_SOUL)) {
      from_tools = page == PAGE_START || (page == PAGE_BATTLE && debug_available());
      debug = from_tools ? DEBUG_TOOLS : DEBUG_STORY;
      touch_selection = -1;
    } else if(intro) {
      if(held & KEY_TOUCH) {
        touchPosition touch;
        hidTouchRead(&touch);
        intro_touch = touch.px >= SKIP_X && touch.px < SKIP_X + SKIP_W && touch.py >= SKIP_Y &&
          touch.py < SKIP_Y + SKIP_H;
      }
      bool skip = (down & (KEY_A | KEY_B | KEY_START)) != 0;
      if(up & KEY_TOUCH) {
        skip |= intro_touch;
        intro_touch = false;
      }
      if(osGetTime() - intro_start >= INTRO_DURATION_MS)
        skip = true;
      if(skip) {
        intro = false;
        music_play("romfs:/menu_music.pcm", true);
      }
    } else if(page == PAGE_MENU) {
      if(down & KEY_DOWN)
        selection = (selection + 1) % MENU_COUNT;
      if(down & KEY_UP)
        selection = (selection + MENU_COUNT - 1) % MENU_COUNT;
      if(held & KEY_TOUCH) {
        touchPosition touch;
        hidTouchRead(&touch);
        touch_selection = touched_row(touch);
        if(touch_selection >= 0)
          selection = touch_selection;
      }
      if(up & KEY_TOUCH) {
        if(touch_selection >= 0)
          down |= KEY_A;
        touch_selection = -1;
      }
      if(down & KEY_A) {
        if(selection == 0) {
          prepare_new_game();
          page = PAGE_DIFFICULTY;
        } else if(selection == 1) {
          if(battle_load()) {
            start_entry(true);
            intro_frame = UINT32_MAX;
            page = PAGE_ENTRY;
          } else
            page = PAGE_CONTINUE;
        } else if(selection == 2) {
          settings_return = PAGE_MENU;
          page = PAGE_SETTINGS;
          sound_row = 0;
        } else
          running = false;
      }
      if(down & (KEY_B | KEY_START))
        running = false;
    } else if(page == PAGE_SETTINGS) {
      if(down & KEY_UP)
        sound_row = (sound_row + 4) % 5;
      if(down & KEY_DOWN)
        sound_row = (sound_row + 1) % 5;
      int change = (down & KEY_RIGHT ? 1 : 0) - (down & KEY_LEFT ? 1 : 0);
      if(down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        if(t.py >= 41 && t.py < 149 && t.px >= 31 && t.px < 289) {
          sound_row = (t.py - 41) / 36;
          change = t.px < 148 ? 0 : t.px < 212 ? -1 : 1;
        } else if(t.py >= 149 && t.py < 220 && t.px >= MENU_X && t.px < MENU_X + MENU_W) {
          sound_row = t.py < 185 ? 3 : 4;
          down |= KEY_A;
        }
      }
      if((down & KEY_B) || (sound_row == 4 && (down & KEY_A)))
        page = settings_return;
      else if(sound_row == 3 && (down & KEY_A)) {
        clear_yes = clear_failed = false;
        page = PAGE_CLEAR;
      } else if(sound_row < 3 && change) {
        int channel = sound_channels[sound_row];
        audio_set_level(channel, audio_level(channel) + change);
      }
    } else if(page == PAGE_CLEAR) {
      if(down & (KEY_UP | KEY_DOWN))
        clear_yes = !clear_yes;
      if(down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        if(t.px >= MENU_X && t.px < MENU_X + MENU_W) {
          if(t.py >= 129 && t.py < 164) {
            clear_yes = true;
            down |= KEY_A;
          }
          if(t.py >= 170 && t.py < 205)
            down |= KEY_B;
        }
      }
      if((down & KEY_B) || ((down & KEY_A) && !clear_yes))
        page = PAGE_SETTINGS;
      else if(down & KEY_A) {
        if(clear_carryover())
          page = PAGE_SETTINGS;
        else
          clear_failed = true;
      }
    } else if(page == PAGE_DIFFICULTY) {
      if(down & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT))
        selection ^= 1;
      if(down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        if(t.px >= MENU_X && t.px < MENU_X + MENU_W) {
          if(t.py >= 29 && t.py < 64)
            selection = 0;
          if(t.py >= 68 && t.py < 103)
            selection = 1;
          if(t.py >= 166 && t.py < 201)
            down |= KEY_A;
          if(t.py >= 201)
            down |= KEY_B;
        }
      }
      if(down & KEY_B) {
        page = PAGE_MENU;
        selection = 0;
      } else if(down & KEY_A) {
        start_entry(false);
        intro_frame = UINT32_MAX;
        page = PAGE_ENTRY;
      }
    } else if(page == PAGE_ENTRY) {
      entry_time += delta;
      music_volume(1 - .7f * fminf(1, entry_time / .3f));
      bool skip = down & (KEY_A | KEY_B | KEY_START);
      if(down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        skip |= t.px >= SKIP_X && t.px < SKIP_X + SKIP_W && t.py >= SKIP_Y && t.py < SKIP_Y + SKIP_H;
      }
      if(skip || entry_time >= greetings[entry_line].duration) {
        effect_play(NULL);
        voice_stop();
        if(entry_line) {
          demo_reset();
          search_notice = soul_mask() ? 3.2f : 0;
          battle_music(false);
          page = PAGE_START;
        } else {
          demo_enter_bar();
          battle_new(selection);
          selection = 0;
          page = PAGE_BATTLE;
        }
      }
    } else if(page == PAGE_LEVEL) {
      if(!level_update(down, delta)) {
        battle_music(false);
        music_volume(1);
        page = PAGE_START;
      }
    } else if(page == PAGE_EXIT) {
      music_volume(fmaxf(0, 1 - menu_time / .3f));
      if(menu_time >= menu_line->duration + 1.25f || (down & (KEY_A | KEY_START)))
        running = false;
    } else if(page == PAGE_PAUSE) {
      int hit = -1;
      if(down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        hit = pause_touch(t.px, t.py, pause_card >= 0);
      }
      if(down & KEY_START)
        page = PAGE_START;
      else if(pause_card >= 0) {
        if((down & KEY_B) || hit == EMPTY)
          pause_card = -1;
        else if(hit >= 0)
          pause_card = hit;
        else if(down & (KEY_RIGHT | KEY_DOWN))
          pause_card = pause_card_step(pause_card, 1);
        else if(down & (KEY_LEFT | KEY_UP))
          pause_card = pause_card_step(pause_card, -1);
      } else if(down & KEY_B)
        page = PAGE_START;
      else {
        if(down & KEY_UP)
          pause_row = (pause_row + 4) % 5;
        if(down & KEY_DOWN)
          pause_row = (pause_row + 1) % 5;
        if(hit >= 0)
          pause_row = hit == EMPTY ? 4 : hit;
        if(hit >= 0 || (down & KEY_A))
          switch(pause_row) {
          case 0:
            pause_card = CHECK;
            break;
          case 1:
            settings_return = PAGE_PAUSE;
            page = PAGE_SETTINGS;
            sound_row = 0;
            break;
          case 2:
            page = PAGE_MENU;
            selection = 1;
            touch_selection = -1;
            music_play("romfs:/menu_music.pcm", true);
            break;
          case 3:
            page = PAGE_EXIT;
            menu_line = &exit_lines[rand() % 3];
            menu_time = 0;
            effect_play("romfs:/story_me007.pcm");
            voice_play(menu_line->path);
            break;
          case 4:
            page = PAGE_START;
            break;
          }
      }
      if(page == PAGE_START) {
        resume_held = held & (KEY_A | KEY_B | KEY_TOUCH);
        voice_stop();
        effect_play(NULL);
      }
    } else if(page == PAGE_START) {
      search_notice -= delta;
      search_dialogue_update(delta);
      int focus = demo_focus(search_mask());
      bool talk = false;
      if(down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        talk |= t.px >= 155 && t.px < 311 && t.py >= 11 && t.py < 49;
      }
      if(down & KEY_START) {
        search_dialogue_close();
        demo_update(0, 0);
        page = PAGE_PAUSE;
        pause_row = 0;
        pause_card = -1;
        pause_greeting = pause_greeting < 0 ? rand() % 5 : (pause_greeting + 1 + rand() % 4) % 5;
        effect_play("romfs:/story_OpenMenu.pcm");
        voice_play(pose_lines[pause_greeting].path);
      } else if(talk && focus >= 0) {
        if(soul_mask() & (1u << focus)) {
          search_dialogue_close();
          soul_open(focus);
          page = PAGE_SOUL;
        } else {
          search_notice = 0;
          search_door(focus);
        }
      } else if((talk || battle_meeting()) && demo_near_femme()) {
        search_dialogue_close();
        battle_open();
        page = PAGE_BATTLE;
      } else {
        bool inside = demo_at_entrance();
        demo_update(held & ~resume_held, delta);
        if(!inside && demo_at_entrance()) {
          search_notice = 0;
          search_door(ENTRANCE_DOOR);
        }
      }
    } else if(page == PAGE_SOUL) {
      if(!soul_update(down, delta)) {
        page = soul_story() ? PAGE_BATTLE : PAGE_START;
        if(page == PAGE_BATTLE)
          demo_at_bar();
      }
    } else if(page == PAGE_BATTLE) {
      if(!battle_update(down, delta)) {
        if(battle_returned())
          demo_at_bar();
        search_notice = battle_search_notice() ? 3.2f : 0;
        page = level_open() ? PAGE_LEVEL : PAGE_START;
        if(page == PAGE_START)
          battle_music(false);
      }
    } else if(down & (KEY_A | KEY_B | KEY_TOUCH)) {
      page = PAGE_MENU;
      touch_selection = -1;
    }
    if(page == PAGE_SETTINGS && (previous_page == PAGE_MENU || previous_page == PAGE_PAUSE)) {
      menu_line = &settings_lines[rand() % 4];
      menu_time = 0;
      voice_play(menu_line->path);
    } else if(previous_page == PAGE_SETTINGS && page != PAGE_SETTINGS) {
      voice_stop();
      menu_line = NULL;
    }
    C2D_TextBufClear(text_buf);
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    if(intro || (page == PAGE_ENTRY && entry && film_ready)) {
      FILE *movie = intro ? opening : entry;
      u32 next_frame = intro ? (osGetTime() - intro_start) * INTRO_FPS / 1000 : (u32)(entry_time * 30);
      u32 count = intro ? INTRO_FRAME_COUNT : 90;
      if(next_frame >= count)
        next_frame = count - 1;
      if(next_frame != intro_frame) {
        if(((intro_frame != UINT32_MAX && next_frame == intro_frame + 1) ||
             !fseek(movie, next_frame * 73728L, SEEK_SET)) &&
          fread(film.data, 73728, 1, movie) == 1) {
          C3D_TexFlush(&film);
          intro_frame = next_frame;
        }
      }
    } else if(opening) {
      fclose(opening);
      opening = NULL;
    }
    C2D_TargetClear(top, C2D_Color32(9, 6, 15, 255));
    C2D_SceneBegin(top);
    if(intro || page == PAGE_ENTRY) {
      if(!intro)
        C2D_DrawRectSolid(0, 0, 0, 400, 240, 0xff000000);
      if(film_ready && intro_frame != UINT32_MAX && (intro || entry_time < 3.f))
        C2D_DrawImageAt((C2D_Image){&film, &visible}, 0, 7, 0, NULL, 400.f / 256, 225.f / 144);
      if(!intro) {
        if(entry_time < .5f) {
          C2D_ImageTint fade;
          C2D_AlphaImageTint(&fade, 1 - entry_time * 2);
          C2D_DrawImageAt(C2D_SpriteSheetGetImage(logo_sheet, 0), 75, 43, 0, &fade, 250.f / 370, 143.f / 211);
        }
        entry_caption(greetings[entry_line].text, entry_time);
      }
    } else if(page == PAGE_PAUSE || page == PAGE_EXIT) {
      pause_top(pause_card, pause_greeting);
      if(page == PAGE_EXIT) {
        int alpha = 255 * fminf(1, menu_time / 3.f);
        C2D_DrawRectSolid(0, 0, 0, 400, 240, C2D_Color32(0, 0, 0, alpha));
        C2D_DrawRectSolid(0, 89, 0, 400, 62, C2D_Color32(0, 0, 0, 224));
        if(menu_line == &exit_lines[1]) {
          ui_text("You'll come out and play with me", 200, 96, 19, 352, white);
          ui_text("again some night, won't you...?", 200, 119, 19, 352, white);
        } else
          ui_text(menu_line->text, 200, 109, 19, 352, white);
      }
    } else if(page == PAGE_LEVEL) {
      level_top();
    } else if(page == PAGE_DIFFICULTY) {
      C2D_DrawImageAt(C2D_SpriteSheetGetImage(frame_sheet, 0), 0, 0, 0, NULL, 1, 1);
      difficulty_top(selection);
    } else if(page == PAGE_START || (page == PAGE_BATTLE && battle_room())) {
      demo_draw(
        top, page == PAGE_START ? search_mask() : soul_mask(), -1, false, pedestal_mask(), tavern_level());
      float sx, sy, scale;
      bool wave = battle_meeting() && demo_shoulder(&sx, &sy, &scale);
      if(battle_meeting() || search_notice > 0 || search_dialogue_visible() || page == PAGE_BATTLE) {
        C2D_SceneBegin(top);
        C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
        if(battle_meeting())
          C2D_DrawRectSolid(0, 0, 0, 400, 240, C2D_Color32(0, 0, 0, 139));
        if(wave)
          battle_wave(sx, sy, scale);
        if(search_notice > 0 && page == PAGE_START) {
          C2D_DrawImageAt(C2D_SpriteSheetGetImage(message, 0), 0, 104, 0, NULL, 1, 1);
          ui_text("You sense the presence of souls Femme puked up.", 200, 111, 18, 360, 0xffffffff);
        }
        if(page == PAGE_START)
          search_dialogue_top(C2D_SpriteSheetGetImage(message, 0));
        if(page == PAGE_BATTLE)
          battle_top();
        C2D_Flush();
        C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
      }
    } else if(page == PAGE_SOUL) {
      demo_draw(top, 0, soul_spot(), soul_look_down(), pedestal_mask(), tavern_level());
      C2D_SceneBegin(top);
      C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
      soul_top();
      C2D_Flush();
      C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
    } else if(page == PAGE_BATTLE) {
      battle_top();
      if(battle_comic()) {
        C2D_DrawImageAt(C2D_SpriteSheetGetImage(frame_sheet, 0), 0, 0, 0, NULL, 1, 1);
        battle_foreground();
      }
    } else {
      C2D_DrawImageAt(C2D_SpriteSheetGetImage(top_sheet, 0), 0, 0, 0, NULL, 1, 1);
      C2D_DrawImageAt(C2D_SpriteSheetGetImage(frame_sheet, 0), 0, 0, 0, NULL, 1, 1);
      C2D_DrawImageAt(
        C2D_SpriteSheetGetImage(logo_sheet, 0), 75, 43, 0, NULL, 250.0f / 370.0f, 143.0f / 211.0f);
    }
    if(page == PAGE_SETTINGS && menu_line && menu_time < menu_line->duration + .5f) {
      C2D_DrawRectSolid(22, 181, 0, 356, 30, C2D_Color32(0, 0, 0, 208));
      ui_text(menu_line->text, 200, 186, 18, 333, white);
    }
    if(page == PAGE_LEVEL || page == PAGE_START || page == PAGE_BATTLE || page == PAGE_SOUL) {
      autosave_banner(top, delta, page == PAGE_LEVEL);
    }
    C2D_TargetClear(bottom, C2D_Color32(9, 6, 15, 255));
    C2D_SceneBegin(bottom);
    if(debug == DEBUG_STORY) {
      debug_story_bottom();
    } else if(debug == DEBUG_TOOLS) {
      debug_bottom(page == PAGE_START);
    } else if(intro || page == PAGE_ENTRY) {
      draw_intro_bottom();
    } else if(page == PAGE_EXIT) {
      C2D_DrawRectSolid(0, 0, 0, 320, 240, 0xff000000);
    } else if(page == PAGE_PAUSE) {
      pause_bottom(pause_row, pause_card);
    } else if(page == PAGE_LEVEL) {
      level_bottom();
    } else if(page == PAGE_START) {
      search_bottom(demo_focus(search_mask()), demo_near_femme());
    } else if(page == PAGE_SOUL) {
      soul_bottom();
    } else if(page == PAGE_BATTLE) {
      battle_bottom();
    } else {
      draw_bottom(page, selection, C2D_SpriteSheetGetImage(bottom_sheet, 0),
        C2D_SpriteSheetGetImage(button_sheet, 0), C2D_SpriteSheetGetImage(selected_sheet, 0),
        C2D_SpriteSheetGetImage(frame_sheet, 0));
    }
    C3D_FrameEnd(0);
  }
  music_exit();
  battle_exit();
  if(opening)
    fclose(opening);
  if(entry)
    fclose(entry);
  if(film_ready)
    C3D_TexDelete(&film);
  C2D_TextBufDelete(text_buf);
  C2D_SpriteSheetFree(selected_sheet);
  demo_exit();
  C2D_SpriteSheetFree(button_sheet);
  C2D_SpriteSheetFree(logo_sheet);
  C2D_SpriteSheetFree(frame_sheet);
  C2D_SpriteSheetFree(message);
  C2D_SpriteSheetFree(bottom_sheet);
  C2D_SpriteSheetFree(top_sheet);
  romfsExit();
  C2D_Fini();
  C3D_Fini();
  gfxExit();
  return 0;
}
