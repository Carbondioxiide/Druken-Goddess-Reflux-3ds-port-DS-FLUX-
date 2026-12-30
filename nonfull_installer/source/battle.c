#include "battle.h"
#include "demo.h"
#include "approach.h"
#include "story.h"
#include "audio.h"
#include "showdown.h"
#include "soul_data.h"
#include "battle_data.h"
#include "hud.h"
#include "motion.h"
#include "powers.h"
#include "level1.h"
#include "key_scenes.h"
#include "bar.h"
#include "recovery.h"
#include "return_audio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "save.h"

#define WHITE 0xfff5efff
#define PINK 0xffab7bff
#define GOLD 0xff92d9ff
#define INK 0xff1a0b21
#define SHADE 0xee1b0c1a

static C2D_SpriteSheet sheet, hud_sheet, seated, soul_sheet;
static FILE *movies, *prayer, *level1, *keys, *bar, *powers;
static C2D_SpriteSheet skill_frame, level_sheet, pause_sheet;
static float level_time, level_exit, save_notice;
static bool level_pending, level_help;
static int xp_start, recovery_line;
static PlayerStatus tally_start;
#define XP_BEGIN .70f
#define XP_END 1.50f
#define XP_READY 1.70f
#define RECOVERY_AT 4.9f
static int soul_offer;
static C3D_Tex frames[3];
static int loaded[3] = {-1, -1, -1};
static int power_rank, power_target;
static bool kiss_pending, rule_seen;
static const PowerLine *proposal;
static Showdown before_card;
static int before_you, before_femme, before_trigger;
static int cutin = -1;
static float cutin_time;
#define RULE_FLASH (.58f + .33f)
#define RULE_RECOVER (RULE_FLASH + 1.45f)
#define DRAW_STAGGER .34f
#define DRAW_LENGTH 2.24f
static bool shuffled;
static float focus_time;
static float selection_focus, idle_time;
static float color_split;
static int wave_level = -1;
static bool invite_touch;
static unsigned greeting, next_greeting = 6;
static C2D_TextBuf text;
static Progress progress;
static Progress carry = {.coins = 100};
static bool new_game_pending;
static Showdown game;
static int cursor;
static bool save_failed;
static float elapsed;
static int win_page;
static float win_line_start;
static int story = -1, story_last;
static bool toast_ready, first_meeting;
static bool level_two_pending;
static bool returned, search_notice;
static bool practice;
static int current_track = -1;
enum BarStep { BAR_GLASS, BAR_DRINK, BAR_FIRST, BAR_SECOND };
static enum BarStep bar_step;
static int bar_cheers, bar_result;
#define BAR_RAISE .6f
#define BAR_DRINK_AT 2.4f
#define BAR_REACT (BAR_DRINK_AT + ev_strong.count / 12.f + .6f)
enum Insert { NONE, DOOR, LOCK, GLASS_DOWN, END_PANEL };
static enum Insert insert;
static int gesture = -1;
static float gesture_time;
static float transition, transition_length, panel_time;
static int reply_hand = -1;

static void transition_start(float duration) {
  transition = transition_length = duration;
  voice_stop();
}

#define RAISE_AT 1.12f
#define DRINK_AT 3.08f
#define STORY_RAISE (.6f + script[EVE_000_050].duration)
#define STORY_DRINK (STORY_RAISE + 1.9f)
#define STORY_FIELD(id, field) \
  ((id) >= EVE_050_000 ? gold_script[(id) - EVE_050_000].field : script[id].field)

static int game_level(Progress p) {
  int level = playable_round(p) / 3;
  return level > 4 ? 4 : level;
}

void battle_music(bool showdown) {
  static const char *const tracks[] = {"bgm070", "bgm080", "bgm090", "bgm100", "bgm140", "bgm020-1",
    "bgm030-1", "bgm040-1", "bgm050-1", "bgm060_1"};
  int track = game_level(progress) + (showdown ? 5 : 0);
  if(track == current_track)
    return;
  char path[64];
  snprintf(path, sizeof path, "romfs:/story_%s.pcm", tracks[track]);
  current_track = music_play(path, true) ? track : -1;
}

bool battle_returned(void) {
  return returned;
}

bool battle_search_notice(void) {
  bool show = search_notice;
  search_notice = false;
  return show;
}

static void battle_cue(int group) {
  char path[48];
  snprintf(path, sizeof path, "romfs:/story_cue%d_%d.pcm", group, game.line);
  voice_play(path);
}

static bool key_fade_in(int id) {
  return id == EVE_030_000 || id == EVE_030_010 || id == EVE_050_000 || id == EVE_050_010;
}

static void story_line(int id) {
  story = id;
  insert = NONE;
  toast_ready = false;
  elapsed = 0;
  const char *path = STORY_FIELD(id, path);
  if(id == EVE_000_090) {
    music_play("romfs:/story_bgm150_2.pcm", true);
    current_track = -1;
    music_volume(0);
  }
  if(id == EVE_000_060 || id == EVE_000_120 || id == EVE_000_130)
    panel_time = 0;
  if(path && !key_fade_in(id) && id != EVE_END01_000 && id != EVE_000_050 && id != EVE_000_020 &&
    id != EVE_000_030)
    voice_play(path);
  else
    voice_stop();
  if(id == EVE_000_000 || id == EVE_000_060 || id == EVE_000_110 || id == EVE_000_120 || id == EVE_000_130 ||
    id == EVE_END01_010 || id == EVE_END01_040)
    effect_play("romfs:/story_ArtNext.pcm");
}

static void story_begin(int first, int last) {
  transition = 0;
  reply_hand = -1;
  story_last = last;
  story_line(first);
}

static bool story_choice(void) {
  return story == EVE_000_CHOISE_000 || story == EVE_030_045 || story == EVE_050_013;
}

static bool story_update(u32 down, float seconds) {
  if((down & KEY_TOUCH) && !story_choice() && (story != EVE_000_050 || toast_ready || insert)) {
    touchPosition t;
    hidTouchRead(&t);
    if(t.px >= 52 && t.px < 268 && t.py >= 164 && t.py < 222)
      down |= KEY_B;
  }
  elapsed += seconds;
  panel_time += seconds;
  bool finishing = false;
  if(transition > 0 && !(down & (KEY_B | KEY_START))) {
    transition -= seconds;
    if(toast_ready)
      music_volume(fmaxf(0, transition / transition_length));
    if(transition > 0)
      return true;
    transition = 0;
    if(reply_hand >= 0) {
      story_line(reply_hand ? EVE_000_120 : EVE_000_130);
      reply_hand = -1;
      return true;
    }
    finishing = true;
    down = KEY_A;
  }
  if(story == EVE_000_030) {
    if(elapsed >= .8f && elapsed - seconds < .8f)
      effect_play("romfs:/story_LightOn.pcm");
    if(elapsed >= 1.3f && elapsed - seconds < 1.3f)
      effect_play("romfs:/story_SitDown.pcm");
  }
  float delay = story == EVE_END01_000 ? 3.425f
    : key_fade_in(story)               ? 1.f
    : story == EVE_000_030             ? 1.3f
    : story == EVE_000_020             ? .5f
    : 0;
  if(delay && elapsed >= delay && elapsed - seconds < delay)
    voice_play(STORY_FIELD(story, path));
  if(story == EVE_000_090 && elapsed - seconds < 1)
    music_volume(fminf(1, elapsed));
  if(toast_ready && elapsed >= .6f && elapsed - seconds < .6f)
    voice_play(script[story].path);
  if(toast_ready && elapsed >= STORY_DRINK + .22f && elapsed - seconds < STORY_DRINK + .22f)
    effect_play("romfs:/story_Drinking.pcm");
  if(!(down & (KEY_B | KEY_START))) {
    if(insert != NONE) {
      if(!(down & (KEY_A | KEY_TOUCH)) && elapsed < (insert == DOOR ? 2.1f : insert == LOCK ? 4.2f : 2.f))
        return true;
      if(!finishing && insert != END_PANEL) {
        transition_start(insert == LOCK ? 1.35f : insert == DOOR ? .6f : .85f);
        return true;
      }
      if(insert == DOOR) {
        insert = LOCK;
        elapsed = 0;
        effect_play("romfs:/story_JustLocked.pcm");
      } else if(insert == END_PANEL) {
        insert = NONE;
        story = -1;
        return false;
      } else
        story_line(insert == LOCK ? EVE_000_020 : EVE_000_060);
      return true;
    }
    if(story == EVE_000_050 && !toast_ready) {
      if(!(down & KEY_TOUCH))
        return true;
      touchPosition t;
      hidTouchRead(&t);
      if(t.px >= 115 && t.px < 205 && t.py >= 50 && t.py < 165) {
        toast_ready = true;
        effect_play("romfs:/story_SelectGlass.pcm");
        elapsed = 0;
      }
      return true;
    }
    if(story_choice()) {
      if(!(down & KEY_TOUCH))
        return true;
      touchPosition t;
      hidTouchRead(&t);
      if(t.px < 25 || t.px >= 295 || t.py < 64 || t.py >= 178 || (t.py >= 114 && t.py < 128))
        return true;
      bool second = t.py >= 128;
      if(story == EVE_030_045)
        story_line(second ? EVE_030_060 : EVE_030_050);
      else if(story == EVE_050_013)
        story_line(EVE_050_020);
      else {
        choice_sound(second);
        reply_hand = second;
        transition_start(1.25f);
      }
      return true;
    }
    float duration = toast_ready ? STORY_DRINK + 2.22f
      : STORY_FIELD(story, duration) + delay + (story == EVE_000_020 ? 1.f : .35f);
    if(!(down & (KEY_A | KEY_TOUCH)) && elapsed < duration)
      return true;
    if(!finishing) {
      float pause = (story == EVE_030_000 || story == EVE_050_000 || story == EVE_030_050 ||
                      story == EVE_030_060 || story == EVE_050_030)
        ? .5f
        : toast_ready          ? 1.3f
        : story == EVE_000_010 ? .6f
        : story == EVE_000_100 ? .85f
        : story == EVE_000_150 ? 1.95f
        : 0;
      if(pause) {
        transition_start(pause);
        return true;
      }
    }
    if(story == EVE_000_010 || toast_ready || story == EVE_END01_060) {
      voice_stop();
      insert = toast_ready ? GLASS_DOWN : story == EVE_000_010 ? DOOR : END_PANEL;
      effect_play(toast_ready ? "romfs:/story_PutGlass.pcm"
        : insert == DOOR    ? "romfs:/story_CloseBarDoor.pcm"
        : "romfs:/story_ArtNext.pcm");
      toast_ready = false;
      elapsed = 0;
      return true;
    }
    if(story != story_last && story != EVE_030_050) {
      story_line(story == EVE_000_120 ? EVE_000_140 : story + 1);
      return true;
    }
  }
  voice_stop();
  effect_play(NULL);
  transition = 0;
  reply_hand = -1;
  insert = NONE;
  story = -1;
  if(story_last == EVE_000_020) {
    first_meeting = true;
    return false;
  }
  if(story_last == EVE_000_150 || story_last == EVE_040_030) {
    elapsed = 0;
    battle_music(true);
    choose(&game, 0);
    if(!game.drawn)
      battle_cue(0);
    cursor = 0;
    return true;
  }
  if(story_last == EVE_021_040 || story_last == EVE_022_030 || story_last == EVE_023_050) {
    elapsed = 0;
    voice_play(greetings[greeting].path);
    return true;
  }
  return false;
}

static bool player_won(void) {
  return game.phase == RESULT && game.outcome == WON;
}

static void win_dialogue(int page) {
  win_page = page;
  win_line_start = elapsed;
  if(page < 8)
    voice_play(loss_lines[page].path);
  else
    voice_stop();
}

static void advance_match(int action);

static bool player_strong(void) {
  return story < 0 && game.phase == TOAST && cutin < 0 && game.gain >= 5;
}

static bool femme_strong(void) {
  return game.hers >= 5;
}

bool battle_init(C2D_TextBuf buffer) {
  text = buffer;
  sheet = C2D_SpriteSheetLoad("romfs:/battle.t3x");
  hud_sheet = C2D_SpriteSheetLoad("romfs:/hud.t3x");
  seated = C2D_SpriteSheetLoad("romfs:/seated.t3x");
  soul_sheet = C2D_SpriteSheetLoad("romfs:/soul.t3x");
  prayer = fopen("romfs:/pray.bin", "rb");
  movies = fopen("romfs:/motion.bin", "rb");
  level1 = fopen("romfs:/level1.bin", "rb");
  keys = fopen("romfs:/keys.bin", "rb");
  bar = fopen("romfs:/bar.bin", "rb");
  powers = fopen("romfs:/powers.bin", "rb");
  skill_frame = C2D_SpriteSheetLoad("romfs:/skill_frame.t3x");
  level_sheet = C2D_SpriteSheetLoad("romfs:/player_level.t3x");
  pause_sheet = C2D_SpriteSheetLoad("romfs:/pause.t3x");
  if(!level_sheet || !pause_sheet)
    return false;
  C3D_TexSetFilter(C2D_SpriteSheetGetImage(pause_sheet, 0).tex, GPU_LINEAR, GPU_LINEAR);
  C3D_TexSetFilter(C2D_SpriteSheetGetImage(level_sheet, 0).tex, GPU_LINEAR, GPU_LINEAR);
  if(!powers || !skill_frame)
    return false;
  if(!keys || !bar)
    return false;
  if(!sheet || !hud_sheet || !seated || !movies || !soul_sheet || !prayer || !level1)
    return false;
  C3D_TexSetFilter(C2D_SpriteSheetGetImage(soul_sheet, 0).tex, GPU_LINEAR, GPU_LINEAR);
  for(int i = 0; i < 3; i++) {
    if(!C3D_TexInit(&frames[i], 256, 256, GPU_RGBA4))
      return false;
    C3D_TexSetFilter(&frames[i], GPU_LINEAR, GPU_LINEAR);
  }
  C3D_TexSetFilter(C2D_SpriteSheetGetImage(hud_sheet, 0).tex, GPU_LINEAR, GPU_LINEAR);
  C3D_TexSetFilter(C2D_SpriteSheetGetImage(sheet, 0).tex, GPU_LINEAR, GPU_LINEAR);
  srand((unsigned)osGetTime());
  return true;
}

void battle_exit(void) {
  if(powers)
    fclose(powers);
  if(skill_frame)
    C2D_SpriteSheetFree(skill_frame);
  if(level_sheet)
    C2D_SpriteSheetFree(level_sheet);
  if(pause_sheet)
    C2D_SpriteSheetFree(pause_sheet);
  if(movies)
    fclose(movies);
  if(level1)
    fclose(level1);
  if(keys)
    fclose(keys);
  if(bar)
    fclose(bar);
  if(prayer)
    fclose(prayer);
  if(soul_sheet)
    C2D_SpriteSheetFree(soul_sheet);
  for(int i = 0; i < 3; i++)
    if(frames[i].data)
      C3D_TexDelete(&frames[i]);
  if(hud_sheet)
    C2D_SpriteSheetFree(hud_sheet);
  if(seated)
    C2D_SpriteSheetFree(seated);
  if(sheet)
    C2D_SpriteSheetFree(sheet);
}

void battle_new(int hard) {
  save_notice = 0;
  level_pending = false;
  practice = false;
  progress = new_run(carry, hard);
  new_game_pending = true;
  rule_seen = false;
  returned = search_notice = false;
  current_track = -1;
  battle_music(false);
  save_failed = false;
  first_meeting = false;
  level_two_pending = false;
  story_begin(EVE_000_000, EVE_000_020);
}

void prepare_new_game(void) {
  carry = load_carryover();
}

bool clear_carryover(void) {
  if(!reset_carryover())
    return false;
  carry = (Progress){.coins = 100};
  return true;
}

bool battle_load(void) {
  Save save;
  if(!load_save(&save))
    return false;
  Progress p = save.progress;
  if(save.version < 3)
    restore_souls(&p);
  if(save.version < 4 && (p.round == 3 || p.round == 6) && playable_round(p) != p.round && !p.spots[6]) {
    p.spots[6] = p.round == 3 ? SPECIAL_SILVER01 : SPECIAL_GOLD01;
    if(p.pending < 112)
      ++p.pending;
  }
  relocate_souls(&p);
  if(save.version < 4)
    migrate_search(&p);
  practice = false;
  story = -1;
  progress = p;
  new_game_pending = false;
  save_notice = 0;
  level_pending = false;
  rule_seen = save.rule_seen;
  current_track = -1;
  returned = search_notice = false;
  level_two_pending = save.level_two_pending && p.round == 3 && playable_round(p) == 3;
  first_meeting = false;
  save_failed = false;
  return true;
}

static void write_progress(void) {
  save_notice = 0;
  if(practice)
    return;
  save_failed = !store_save(&progress, level_two_pending, rule_seen, new_game_pending);
  if(!save_failed) {
    new_game_pending = false;
    save_notice = 2.45f;
  }
}

static void save_match(void) {
  progress = game.progress;
  write_progress();
}

void battle_open(void) {
  level_pending = false;
  selection_focus = 0;
  kiss_pending = false;
  proposal = NULL;
  returned = false;
  invite(&game, progress);
  greeting = next_greeting;
  next_greeting = (greeting + 1) % (sizeof greetings / sizeof greetings[0]);
  if(first_meeting) {
    first_meeting = false;
    story_begin(EVE_000_030, EVE_000_150);
  } else if(progress.return_line) {
    static const int first[] = {EVE_021_020, EVE_022_020, EVE_023_030};
    static const int last[] = {EVE_021_040, EVE_022_030, EVE_023_050};
    int index = progress.return_line - 1;
    game.progress.return_line = 0;
    save_match();
    story_begin(first[index], last[index]);
  } else
    voice_play(level_two_pending ? script[EVE_040_000].path : greetings[greeting].path);
  cursor = progress.bonus ? 0 : 2;
  invite_touch = false;
  elapsed = 0;
  shuffled = false;
  cutin = -1;
  gesture = -1;
}

static bool picking(void) {
  return game.phase == PICK || game.phase == SECOND || game.phase == TARGET;
}

static int option_count(void) {
  switch(game.phase) {
  case INVITE:
    return game.progress.bonus ? 2 : 3;
  case TARGET:
  case SECOND:
    return 3;
  case OFFER:
  case RULE:
  case INSPECT:
    return 2;
  case PICK:
    return game.committed ? 3 : 3 + game.count;
  case DISCARD:
    return game.count;
  default:
    return 1;
  }
}

typedef struct {
  int x, y, w, h;
} Rect;
static int shot_offset(void) {
  if(cutin >= 0)
    return 0;
  if(game.phase == TOAST || game.phase == RESULT)
    return 43;
  if(!picking())
    return 0;
  for(int i = 0; i < game.count; i++)
    if(game.hand[i] != EMPTY)
      return 0;
  return 43;
}

static Rect card_rect(int i) {
  int step = game.count <= 4 ? 67 : 312 / game.count;
  return (Rect){160 - step * game.count / 2 + step * i, 137, step, 92};
}

static Rect option_bounds(int i) {
  if(game.phase == DISCARD) {
    int cols = (game.count + 1) / 2, w = 310 / cols;
    return (Rect){5 + i % cols * w, 31 + i / cols * 91, w, 89};
  }
  if(picking()) {
    if(i < 3)
      return (Rect){22 + 94 * i, 15 + shot_offset(), 88, 90};
    return card_rect(i - 3);
  }
  if(game.phase == INVITE)
    return (Rect){39, 43 + 52 * i, 242, 43};
  if(game.phase == OFFER || game.phase == RULE)
    return (Rect){i ? 1 : 202, 169, 117, 43};
  if(option_count() == 2)
    return (Rect){12 + 151 * i, 169, 145, 43};
  return (Rect){48, 169, 224, 43};
}

static void propose(void) {
  proposal = rule_seen ? &rule_data[game.rule].lines[rand() % 2] : &first_rule;
  if(!rule_seen) {
    rule_seen = true;
    write_progress();
  }
  voice_play(proposal->path);
}

static float reaction_at(void) {
  return cutin == FLIP ? 1.6f : skills[cutin].count / 12.f;
}

static void start_power(int id) {
  cutin = id;
  cutin_time = 0;
  if(id == EMPTY)
    return;
  effect_play(trick_data[id].sound);
  if(id == KISS)
    voice_play(trick_data[id].reaction[power_rank].path);
  else
    voice_stop();
}

static void update_power(float dt, bool skip) {
  float old = cutin_time;
  cutin_time += dt;
  float end;
  if(cutin == EMPTY) {
    const Flip *flip = rule_data[game.rule].flip;
    if(old < RULE_FLASH && cutin_time >= RULE_FLASH)
      effect_play(rule_data[game.rule].sound);
    end = RULE_FLASH + (float)flip->count / flip->fps + .32f;
  } else {
    float at = reaction_at();
    const PowerLine *line = &trick_data[cutin].reaction[power_rank];
    end = cutin == KISS ? at : at + fmaxf(line->duration, cutin == FLIP ? 3.535f : 1.5f);
    if(cutin != KISS && old < at && cutin_time >= at) {
      voice_play(line->path);
      switch(cutin) {
      case CHECK:
        effect_play("romfs:/story_Trick_Check_Ignite.pcm");
        break;
      case BLESS:
        effect_play("romfs:/story_Trick_DemonBlessing_Effect.pcm");
        break;
      case BELL:
        effect_play("romfs:/story_Trick_MadnessBell_Fail.pcm");
        break;
      case FLIP:
        effect_play(game.glass[power_target] == 2 ? "romfs:/story_Trick_HeavenHell_Water.pcm"
          : "romfs:/story_Trick_HeavenHell_Spirytus.pcm");
        break;
      default:
        break;
      }
    }
    if(cutin == BREAK && old < 2 && cutin_time >= 2)
      effect_play("romfs:/story_Trick_Breakthrough_Shatter.pcm");
  }
  if(!skip && cutin_time < end)
    return;
  effect_play(NULL);
  voice_stop();
  int done = cutin;
  cutin = -1;
  if(done == EMPTY)
    battle_cue(0);
  if(done == BREAK)
    battle_cue(2);
  if(done == KISS)
    advance_match(0);
}

static void advance_match(int action) {
  enum Phase previous = game.phase;
  int card = (previous == INSPECT || previous == TARGET) ? game.hand[game.slot] : EMPTY;
  if(card != EMPTY || previous == RULE)
    before_card = game;
  if(previous != TOAST)
    before_trigger = game.trigger;
  if(previous == TOAST) {
    before_you = game.player;
    before_femme = game.femme;
  }
  choose(&game, action);
  if(game.phase == TOAST && previous != TOAST)
    effect_play("romfs:/story_SelectGlass.pcm");
  if(previous == TOAST)
    effect_play(NULL);
  if(card != EMPTY && (previous == TARGET || !action) &&
    (game.hand[game.slot] == EMPTY || (card == RESET && game.phase == PICK))) {
    power_rank = trick_rank(&before_card, card) - 1;
    power_target = action;
    if(card == KISS)
      kiss_pending = true;
    else
      start_power(card);
  }
  if(previous == RULE && game.phase == OFFER)
    start_power(EMPTY);
  shuffled = previous == OFFER && game.phase == PICK;
  if((previous == CHAT || previous == OFFER || previous == RULE) && !game.notice)
    elapsed = 0;
  if(game.phase != previous) {
    elapsed = focus_time = 0;
    cursor = game.phase == INVITE ? 2 : 0;
  }
  if(game.phase == CHAT && previous != CHAT)
    bar_step = BAR_GLASS;
  if(previous == INVITE && game.phase == OFFER)
    battle_music(true);
  if(previous == TOAST && game.outcome != PLAYING)
    returned = true;
  if(previous == TOAST && game.outcome == WON)
    search_notice = true;
  if(previous == TOAST && game.outcome == LOST && playable_round(game.progress) < 3) {
    game.progress.losses = (game.progress.losses + 1) % 4;
    game.progress.return_line = game.progress.losses;
  }
  if(previous == TOAST && player_won()) {
    if(game.progress.round == 1)
      win_dialogue(0);
    else {
      char path[64];
      win_page = 0;
      recovery_line = game_level(progress) >= 3 ? (int[]){4, 7, 8}[rand() % 3]
        : (int[]){0, 1, 2, 3, 5, 6, 9, 10}[rand() % 8];
      snprintf(path, sizeof path, "romfs:/story_BATTLE_WIN_PHASE000_0%d0.pcm", game.line % 3);
      voice_play(path);
    }
  }
  if(previous == TOAST && game.outcome != PLAYING) {
    xp_start = progress.xp;
    level_pending = true;
    save_match();
  }
  if(previous == TOAST && game.outcome == PLAYING) {
    char path[48];
    bool high = femme_strong();
    snprintf(path, sizeof path, "romfs:/story_%s%d.pcm", high ? "HIGH" : "LOW", game.line % (high ? 5 : 4));
    voice_play(path);
  }
  if(previous == RESULT)
    voice_stop();
  if(!game.notice && !game.drawn && game.phase == RULE)
    propose();
  if(!game.notice && !game.drawn && game.phase == OFFER && cutin < 0)
    battle_cue(0);
  if(shuffled)
    battle_cue(1);
  if(game.phase == TOAST && previous != TOAST && cutin < 0)
    battle_cue(2);
}

bool debug_available(void) {
  return story < 0 && gesture < 0 && cutin < 0 && !game.drawn &&
    (game.phase == OFFER || game.phase == RULE || game.phase == PICK);
}

void debug_action(bool exploring, int row) {
  Progress *p = exploring ? &progress : &game.progress;
  if(row == 0) {
    p->coins = p->coins > 999899 ? 999999 : p->coins + 100;
  } else if(exploring) {
    if(row == 1)
      debug_refresh_souls(p);
    if(row == 2)
      p->bonus = 0;
  } else if(row == 1 || row == 2) {
    voice_stop();
    game.gain = row == 2 ? game.maximum - game.player : 0;
    game.hers = row == 1 ? game.goal - game.femme + (game.rule == LAST_CALL ? 10 : 0) : 0;
    game.phase = TOAST;
    advance_match(0);
  } else if(row == 3 && game.phase == PICK) {
    game.revealed = 7;
  }
}

void debug_jump(enum StoryPoint point) {
  search_dialogue_close();
  save_notice = 0;
  level_pending = false;
  selection_focus = 0;
  practice = true;
  progress = (Progress){.coins = 100, .hard = progress.hard};
  story = -1;
  insert = NONE;
  reply_hand = gesture = cutin = -1;
  kiss_pending = rule_seen = false;
  proposal = NULL;
  transition = elapsed = panel_time = focus_time = 0;
  first_meeting = level_two_pending = returned = search_notice = false;
  toast_ready = invite_touch = shuffled = save_failed = false;
  cursor = 0;
  current_track = -1;
  voice_stop();
  effect_play(NULL);
  if(point == JUMP_CHAT)
    progress.round = 1;
  if(point == JUMP_SILVER || point == JUMP_LEVEL_TWO)
    progress.round = 3;
  if(point == JUMP_GOLD)
    progress.round = 6;
  rule_seen = progress.round > 0;
  if(point == JUMP_LEVEL_TWO || point == JUMP_GOLD)
    progress.collected |= UINT64_C(1) << SPECIAL_SILVER01;
  if(progress.round)
    debug_refresh_souls(&progress);
  invite(&game, progress);
  battle_music(point == JUMP_MATCH || point == JUMP_WIN);
  switch(point) {
  case JUMP_OPENING:
    story_begin(EVE_000_000, EVE_000_020);
    break;
  case JUMP_AISLE:
    story_begin(EVE_000_020, EVE_000_020);
    break;
  case JUMP_SEATED:
    story_begin(EVE_000_030, EVE_000_150);
    break;
  case JUMP_TOAST:
    story_begin(EVE_000_050, EVE_000_150);
    break;
  case JUMP_REPLY:
    music_play("romfs:/story_bgm150_2.pcm", true);
    current_track = -1;
    story_begin(EVE_000_110, EVE_000_150);
    break;
  case JUMP_MATCH:
    advance_match(0);
    break;
  case JUMP_WIN:
    advance_match(0);
    advance_match(0);
    debug_action(false, 1);
    break;
  case JUMP_CHAT:
    advance_match(1);
    break;
  case JUMP_SILVER:
  case JUMP_GOLD:
    progress.spots[6] = point == JUMP_SILVER ? SPECIAL_SILVER01 : SPECIAL_GOLD01;
    ++progress.pending;
    soul_open(6);
    break;
  case JUMP_LEVEL_TWO:
    story_begin(EVE_040_010, EVE_040_030);
    break;
  case JUMP_END:
    story_begin(EVE_END01_000, EVE_END01_060);
    break;
  case JUMP_COUNT:
    break;
  }
}

static bool bar_update(u32 down, float seconds) {
  elapsed += seconds;
  if(bar_step == BAR_GLASS) {
    if(down & (KEY_B | KEY_START))
      return false;
    if(!(down & KEY_TOUCH))
      return true;
    touchPosition t;
    hidTouchRead(&t);
    if(t.px < 115 || t.px >= 205 || t.py < 50 || t.py >= 165)
      return true;
    int level = game_level(game.progress);
    int first = bar_offsets[level], count = bar_offsets[level + 1] - first;
    game.chat = 2 * (first + rand() % count);
    game.progress.bonus = 1;
    ++game.progress.chats;
    save_match();
    bar_cheers = rand() % 3;
    bar_result = 2 + rand() % 2;
    bar_step = BAR_DRINK;
    elapsed = 0;
    effect_play("romfs:/story_SelectGlass.pcm");
    return true;
  }
  if(down & (KEY_B | KEY_START)) {
    voice_stop();
    effect_play(NULL);
    returned = true;
    return false;
  }
  if(bar_step == BAR_DRINK) {
    float prev = elapsed - seconds;
    if(prev < BAR_RAISE && elapsed >= BAR_RAISE) {
      game.line = bar_cheers;
      battle_cue(2);
    }
    if(prev < BAR_DRINK_AT + .22f && elapsed >= BAR_DRINK_AT + .22f)
      effect_play("romfs:/story_Drinking.pcm");
    if(prev < BAR_DRINK_AT + 2.2f && elapsed >= BAR_DRINK_AT + 2.2f)
      voice_play(bar_result == 2 ? "romfs:/story_HIGH2.pcm" : "romfs:/story_HIGH3.pcm");
    if(elapsed < BAR_REACT + 3.1f && !(down & (KEY_A | KEY_TOUCH)))
      return true;
    effect_play(NULL);
    bar_step = BAR_FIRST;
  } else {
    if(elapsed < bar_lines[game.chat].duration + .35f && !(down & (KEY_A | KEY_TOUCH)))
      return true;
    if(bar_step == BAR_SECOND) {
      voice_stop();
      returned = true;
      return false;
    }
    ++game.chat;
    bar_step = BAR_SECOND;
  }
  elapsed = 0;
  voice_play(bar_lines[game.chat].path);
  return true;
}

bool battle_update(u32 down, float seconds) {
  idle_time = fmodf(idle_time + seconds, 6.f);
  bool selecting = story < 0 && cutin < 0 && !game.drawn && (picking() || game.phase == INSPECT);
  selection_focus =
    selecting ? fminf(1, selection_focus + seconds / .5f) : fmaxf(0, selection_focus - seconds / .2f);
  if(story >= 0)
    return story_update(down, seconds);
  if(game.phase == CHAT)
    return bar_update(down, seconds);
  if(gesture >= 0) {
    gesture_time += seconds;
    if(gesture_time >= .52f || (down & (KEY_TOUCH | KEY_A | KEY_B))) {
      int action = gesture;
      gesture = -1;
      advance_match(action);
    }
    return true;
  }
  if(player_won() && win_page < 8) {
    elapsed += seconds;
    if(game.progress.round != 1) {
      float end = RECOVERY_AT + recovery[recovery_line].duration + 1.f;
      if(elapsed - seconds < RECOVERY_AT && elapsed >= RECOVERY_AT)
        voice_play(recovery[recovery_line].path);
      if(elapsed < end + 2.45f && !(down & KEY_B)) {
        if(!(down & (KEY_A | KEY_TOUCH)))
          return true;
        if(elapsed < RECOVERY_AT) {
          elapsed = RECOVERY_AT;
          voice_play(recovery[recovery_line].path);
          return true;
        }
      }
      voice_stop();
      advance_match(0);
      return false;
    }
    static const float cue[] = {4.4f, 5.5f, 10.35f, 9.3f, 6.f, 6.9f, 5.25f, 4.9f};
    if(down & KEY_B)
      win_dialogue(8);
    else if(down & (KEY_A | KEY_TOUCH))
      win_dialogue(win_page < 3 ? 3 : win_page + 1);
    else if(elapsed - (win_page < 3 ? 0 : win_line_start) >= cue[win_page])
      win_dialogue(win_page + 1);
    if(win_page == 8) {
      advance_match(0);
      return false;
    }
    return true;
  }
  if(game.drawn) {
    float last = (game.drawn - 1) * DRAW_STAGGER;
    if(elapsed < .5f && elapsed + seconds >= .5f)
      effect_play("romfs:/story_TakeTrickCard.pcm");
    elapsed += seconds;
    if(elapsed >= DRAW_LENGTH + last || (down & (KEY_TOUCH | KEY_A))) {
      effect_play(NULL);
      elapsed = 0;
      game.drawn = 0;
      if(game.phase == RULE)
        propose();
      if(game.phase == OFFER)
        battle_cue(0);
    }
    return true;
  }
  if(cutin >= 0) {
    update_power(seconds, down & (KEY_TOUCH | KEY_A | KEY_B));
    return true;
  }
  if(game.phase == RULE && proposal == &first_rule) {
    elapsed += seconds;
    if(elapsed >= first_rule.duration || (down & (KEY_TOUCH | KEY_A | KEY_B))) {
      elapsed = 0;
      propose();
    }
    return true;
  }
  elapsed += seconds;
  focus_time += seconds;
  if(game.phase == PICK && shuffled && elapsed < 1) {
    if(down & (KEY_TOUCH | KEY_A))
      elapsed = 1;
    return true;
  }
  if(game.phase == TOAST) {
    if(kiss_pending && (elapsed >= DRINK_AT || (down & (KEY_A | KEY_TOUCH)))) {
      kiss_pending = false;
      start_power(KISS);
      return true;
    }
    if(elapsed >= DRINK_AT && elapsed - seconds < DRINK_AT)
      effect_play("romfs:/story_Drinking.pcm");
    float end = DRINK_AT + (femme_strong() ? ev_strong.count : clip_SIP.count) / 12.f;
    if(elapsed >= end || (down & (KEY_A | KEY_TOUCH)))
      advance_match(0);
    return true;
  }
  if(game.phase == RESULT || game.phase == FINISHED) {
    float duration = 2.7f;
    if(elapsed >= duration || (down & (KEY_A | KEY_TOUCH | KEY_B))) {
      if(game.phase == FINISHED)
        return false;
      advance_match(0);
      if(game.phase == FINISHED) {
        if(game.outcome != LOST || playable_round(progress) >= 3 || (down & KEY_B))
          return false;
        static const int first[] = {EVE_END01_000, EVE_021_000, EVE_022_000, EVE_023_000};
        static const int last[] = {EVE_END01_060, EVE_021_010, EVE_022_010, EVE_023_020};
        story_begin(first[game.progress.losses], last[game.progress.losses]);
      }
    }
    return true;
  }
  if(down & (KEY_B | KEY_START)) {
    if(game.phase == INVITE) {
      voice_stop();
      return false;
    } else if(game.phase == INSPECT)
      advance_match(1);
    else if(game.phase == TARGET) {
      game.phase = PICK;
      cursor = 0;
    }
    return true;
  }
  int n = option_count();
  int old_cursor = cursor;
  if(down & KEY_LEFT)
    cursor = (cursor + n - 1) % n;
  if(down & KEY_RIGHT)
    cursor = (cursor + 1) % n;
  int stride = game.phase == DISCARD ? (n + 1) / 2 : game.phase == PICK && n > 3 ? 3 : 1;
  if(down & KEY_UP)
    cursor = (cursor + n - stride) % n;
  if(down & KEY_DOWN)
    cursor = (cursor + stride) % n;
  if(cursor != old_cursor)
    focus_time = 0;
  int action = (down & KEY_A) ? cursor : -1;
  if(game.phase == INVITE && (down & KEY_TOUCH || invite_touch)) {
    touchPosition t;
    hidTouchRead(&t);
    if(hidKeysHeld() & KEY_TOUCH) {
      invite_touch = false;
      for(int i = 0; i < n; i++) {
        Rect r = option_bounds(i);
        if(t.px >= r.x && t.px < r.x + r.w && t.py >= r.y && t.py < r.y + r.h) {
          cursor = i;
          invite_touch = true;
        }
      }
      return true;
    }
    if(invite_touch)
      action = cursor;
    invite_touch = false;
  } else if(down & KEY_TOUCH) {
    touchPosition t;
    hidTouchRead(&t);
    for(int i = 0; i < n; ++i) {
      if(picking() && i >= 3 && game.hand[i - 3] == EMPTY)
        continue;
      Rect r = option_bounds(i);
      if(t.px >= r.x && t.px < r.x + r.w && t.py >= r.y && t.py < r.y + r.h)
        action = i;
    }
  }
  if(action < 0)
    return true;
  if(game.phase == INVITE) {
    voice_stop();
    if(action == 1)
      return false;
    if(action == 0 && level_two_pending) {
      level_two_pending = false;
      save_match();
      story_begin(EVE_040_010, EVE_040_030);
      return true;
    }
    if(action == 2)
      action = 1;
  }
  if(game.phase == OFFER || game.phase == RULE) {
    choice_sound(action == 0);
    gesture = action;
    gesture_time = 0;
    cursor = action;
    return true;
  }
  advance_match(action);
  if(cursor >= option_count())
    cursor = option_count() - 1;
  return true;
}

static void tinted_region(
  C2D_SpriteSheet page, const int *r, float x, float y, float w, float h, const C2D_ImageTint *tint) {
  C3D_Tex *tex = C2D_SpriteSheetGetImage(page, 0).tex;
  Tex3DS_SubTexture sub = {r[2], r[3], (r[0] + .5f) / tex->width, 1 - (r[1] + .5f) / tex->height,
    (r[0] + r[2] - .5f) / tex->width, 1 - (r[1] + r[3] - .5f) / tex->height};
  if(w < 0) {
    float left = sub.left;
    sub.left = sub.right;
    sub.right = left;
    x += w;
    w = -w;
  }
  C2D_Image img = {tex, &sub};
  C2D_DrawImageAt(img, x, y, 0, tint, w / r[2], h / r[3]);
}

static void region(C2D_SpriteSheet page, const int *r, float x, float y, float w, float h) {
  tinted_region(page, r, x, y, w, h, NULL);
}

static void sprite(int id, float x, float y, float w, float h) {
  if(id == TABLE) {
    u32 var1 = C2D_Color32(23, 12, 17, 255);
    u32 var2 = C2D_Color32(62, 34, 32, 255), var3 = C2D_Color32(31, 16, 20, 255);
    C2D_DrawRectangle(x, y, 0, w, h, var2, var2, var3, var3);
    C2D_DrawRectangle(x, y, 0, w, 8, var1, var1, 0, 0);
    C2D_DrawRectangle(x, y, 0, w * .25f, h, 0x74000000, 0, 0x74000000, 0);
    C2D_DrawRectangle(x + w * .75f, y, 0, w * .25f, h, 0, 0x74000000, 0, 0x74000000);
    return;
  }
  region(sheet, art[id], x, y, w, h);
}

static void hud(int id, float x, float y, float w, float h) {
  region(hud_sheet, hud_rect[id], x, y, w, h);
}

static void movie_alpha(FILE *stream, int layer, int index, float x, float y, float w, float h, float alpha) {
  C3D_Tex *tex = &frames[layer];
  int cache_id = stream == movies ? index
    : stream == level1            ? 10000 + index
    : stream == keys              ? 20000 + index
    : stream == bar               ? 30000 + index
    : stream == powers            ? 40000 + index
    : -2 - index;
  if(loaded[layer] != cache_id) {
    if(fseek(stream, index * 131072L, SEEK_SET) || fread(tex->data, 131072, 1, stream) != 1)
      return;
    C3D_TexFlush(tex);
    loaded[layer] = cache_id;
  }
  Tex3DS_SubTexture sub = {256, 256, w < 0 ? 1 : 0, 1, w < 0 ? 0 : 1, 0};
  C2D_ImageTint tint;
  C2D_AlphaImageTint(&tint, alpha);
  C2D_DrawImageAt((C2D_Image){tex, &sub}, x, y, 0, &tint, fabsf(w) / 256, h / 256);
  if(wave_level >= 0 && layer == 0 && w > 0)
    demo_ripple((C2D_Image){tex, &sub}, x, y, w, h, wave_level, 1);
  if(layer == 0 && color_split > 0) {
    for(int side = -1; side <= 1; side += 2) {
      u32 rgb = side < 0 ? 0x004138ff : 0x00ffca45;
      C2D_PlainImageTint(&tint, rgb | ((u32)(45 * color_split) << 24), .68f);
      C2D_DrawImageAt(
        (C2D_Image){tex, &sub}, x + side * 4 * color_split, y, 0, &tint, fabsf(w) / 256, h / 256);
    }
  }
}

static void movie_frame(FILE *stream, int layer, int index, float x, float y, float w, float h) {
  movie_alpha(stream, layer, index, x, y, w, h, 1);
}

static void flipbook(const Flip *clip, float time, float x, float y, float w, float h) {
  int index = (int)(time * clip->fps);
  if(time >= 0 && index < clip->count)
    movie_frame(powers, 2, clip->frames[index], x, y, w, h);
}

static void motion(int layer, Clip clip, float time, bool loop, float x, float y, float w, float h) {
  int step = (int)(time * 12);
  int index = clip.start + (loop ? step % clip.count : step >= clip.count ? clip.count - 1 : step);
  movie_frame(movies, layer, index, x, y, w, h);
}

static void event_frame(
  int layer, Clip clip, float time, bool loop, float x, float y, float width, float height) {
  int step = (int)(fmaxf(0, time) * 12);
  if(loop)
    step %= clip.count;
  else if(step >= clip.count)
    step = clip.count - 1;
  movie_frame(level1, layer, clip.start + step, x, y, width, height);
}

bool battle_meeting(void) {
  return first_meeting || story == EVE_000_020;
}

bool battle_room(void) {
  return story == EVE_030_000 || story == EVE_050_000 || story == EVE_000_020 ||
    (story == EVE_000_030 && elapsed < .5f) || (story < 0 && player_won() && win_page == 7);
}

void battle_wave(float x, float y, float scale) {
  if(story == EVE_000_020 && elapsed < .5f)
    return;
  int step = (osGetTime() / 96) % 12;
  if(step > 6)
    step = 12 - step;
  movie_frame(level1, 0, ev_wave.start + step, x - 86 * scale, y - 78 * scale, 86 * scale, 86 * scale);
}

static int glyph(char c, bool score) {
  if(score)
    return c == '-' ? AM10 : c == '?' ? AM11 : c == '+' ? AM12 : AM0 + c - '0';
  return OS0 + (c >= 32 && c < 127 ? c - 32 : 0);
}

static void draw_letters(const char *s, float x, float y, float height, float limit, bool score, int count,
  const C2D_ImageTint *tint) {
  float width = 0, scale = height / (score ? 46 : 32);
  int overlap = score ? 3 : 0;
  for(int i = 0; s[i]; i++)
    width += hud_rect[glyph(s[i], score)][2] - overlap;
  if(width * scale > limit)
    scale = limit / width;
  x -= width * scale / 2;
  for(int i = 0; s[i] && i < count; i++) {
    int id = glyph(s[i], score), w = hud_rect[id][2];
    tinted_region(hud_sheet, hud_rect[id], x, y, w * scale, height, tint);
    x += (w - overlap) * scale;
  }
}

static void lettering(const char *s, float x, float y, float height, float limit, bool score, int count) {
  draw_letters(s, x, y, height, limit, score, count, NULL);
}

void ui_text(const char *s, float x, float y, float height, float limit, u32 color) {
  C2D_ImageTint tint;
  C2D_PlainImageTint(&tint, color, 1);
  C2D_SetTintMode(C2D_TintMult);
  draw_letters(s, x, y, height, limit, false, strlen(s), &tint);
  C2D_SetTintMode(C2D_TintSolid);
}

void entry_caption(const char *s, float seconds) {
  lettering(s, 200, 9, 19, 335, false, 1 + (int)(seconds * 12.5f));
}

static void number(int n, int x, int y, int height, int limit) {
  char tmp[16];
  snprintf(tmp, sizeof tmp, "%d", n);
  lettering(tmp, x, y, height, limit, true, 15);
}

static void rect(int x, int y, int w, int h, u32 color) {
  C2D_DrawRectSolid(x, y, 0, w, h, color);
}

static void line(const char *msg, float x, float y, float size, float limit, u32 color) {
  const unsigned char *p = (const unsigned char *)msg;
  while(*p >= 32 && *p <= 126)
    ++p;
  if(!*p && color != INK) {
    ui_text(msg, x, y - 2, size * 39, limit, color);
    return;
  }
  C2D_Text t;
  C2D_TextParse(&t, text, msg);
  float w;
  C2D_TextGetDimensions(&t, size, size, &w, NULL);
  if(w > limit) {
    size *= limit / w;
    w = limit;
  }
  C2D_DrawText(&t, C2D_WithColor, x - w / 2, y, 0, size, size, color);
}

static void button(int i, const char *label) {
  Rect r = option_bounds(i);
  hud(i == cursor ? FOCUS : DARK, r.x, r.y, r.w, r.h);
  lettering(label, r.x + r.w / 2, r.y + 8, 25, r.w - 15, false, 100);
}

unsigned soul_mask(void) {
  unsigned mask = 0;
  for(int i = 0; i < 8; i++)
    if(progress.spots[i])
      mask |= 1u << i;
  return mask;
}

unsigned search_mask(void) {
  return soul_mask() | (1u << ENTRANCE_DOOR) | (1u << RESTROOM_DOOR) | (1u << BACKROOM_DOOR);
}

static const char *search_caption;
static float caption_time;

void search_dialogue_close(void) {
  search_caption = NULL;
}

bool search_dialogue_visible(void) {
  return search_caption != NULL;
}

void search_dialogue_update(float seconds) {
  if(search_caption && (caption_time -= seconds) <= 0)
    search_dialogue_close();
}

void search_door(int spot) {
  search_dialogue_close();
  int id = spot == ENTRANCE_DOOR ? 0 : spot == RESTROOM_DOOR ? 1 : 2;
  search_caption = door_lines[id];
  caption_time = 3.2f;
  effect_play("romfs:/story_DoorIsLocked.pcm");
}

int tavern_level(void) {
  return progress.round ? game_level(progress) : -1;
}

unsigned pedestal_mask(void) {
  unsigned mask = 0;
  if(progress.collected & (UINT64_C(1) << SPECIAL_SILVER01))
    mask |= 1;
  if(progress.collected & (UINT64_C(1) << SPECIAL_GOLD01))
    mask |= 2;
  return mask;
}

int soul_spot(void) {
  return game.spot;
}

void debug_bottom(bool exploring) {
  static const char *search[] = {"+100 coins", "Refresh souls", "Reset bar drink", "Go to bar"};
  static const char *match[] = {"+100 coins", "Win round", "Lose round", "Reveal glasses"};
  const Progress *p = exploring ? &progress : &game.progress;
  char title[68];
  snprintf(title, sizeof title, "Debug   /   Round %d   /   %d coins", playable_round(*p) + 1, p->coins);
  rect(0, 0, 320, 240, SHADE);
  ui_text(title, 160, 6, 21, 298, WHITE);
  for(int i = 0; i < 4; i++) {
    int y = 34 + i * 40;
    hud(DARK, 26, y, 268, 36);
    bool disabled = !exploring && i == 3 && game.phase != PICK;
    ui_text(exploring ? search[i] : match[i], 160, y + 7, 21, 248, disabled ? 0xff777777 : WHITE);
  }
  hud(FOCUS, 26, 194, 130, 36);
  lettering("Story Jump", 91, 201, 21, 118, false, 12);
  hud(DARK, 164, 194, 130, 36);
  lettering("Close", 229, 201, 21, 118, false, 5);
}

void debug_story_bottom(void) {
  static const char *names[JUMP_COUNT] = {"Opening", "Enter the Bar", "Meet Femme", "First Toast",
    "First Reply", "First Battle", "First Win", "One Drink, One Chat", "Silver Key", "Level 2", "Golden Key",
    "Ending 01"};
  rect(0, 0, 320, 240, SHADE);
  ui_text("Story Jump   /   Practice", 160, 2, 20, 280, WHITE);
  for(int i = 0; i < JUMP_COUNT; i++) {
    int x = 6 + 156 * (i % 2), y = 26 + 30 * (i / 2);
    hud(DARK, x, y, 152, 28);
    lettering(names[i], x + 76, y + 4, 19, 141, false, 32);
  }
  hud(FOCUS, 16, 208, 140, 28);
  lettering("Back", 86, 212, 19, 114, false, 4);
  hud(DARK, 164, 208, 140, 28);
  lettering("Title Menu", 234, 212, 19, 114, false, 12);
}

static const char *const stat_names[] = {
  "Max Intoxication", "Lives (number of candles)", "Starting Hand Size", "Max Hand Size"};

bool level_open(void) {
  if(!level_pending)
    return false;
  music_stop();
  current_track = -1;
  level_time = level_exit = 0;
  Progress previous = progress;
  previous.xp = xp_start;
  tally_start = player_status(previous);
  level_help = false;
  return true;
}

static PlayerStatus tally_status(void) {
  Progress shown = progress;
  float fill = fminf(1, fmaxf(0, (level_time - XP_BEGIN) / (XP_END - XP_BEGIN)));
  shown.xp = xp_start + lroundf((progress.xp - xp_start) * fill);
  return player_status(shown);
}

bool level_update(u32 down, float seconds) {
  if(level_exit > 0) {
    level_exit += seconds;
    if(level_exit >= .5f)
      level_pending = false;
    return level_pending;
  }
  bool ok = down & (KEY_A | KEY_B);
  if(down & KEY_TOUCH) {
    touchPosition t;
    hidTouchRead(&t);
    if(level_time < XP_READY)
      ok = t.px >= 150 && t.py >= 159;
    else if(t.px >= 255 && t.py < 64)
      level_help = !level_help;
    else
      ok = t.px >= 55 && t.px < 265 && t.py >= 155 && t.py < 215;
  }
  if(ok && level_help) {
    level_help = false;
    return true;
  }
  if(level_help)
    return true;
  float before = level_time;
  if(ok && level_time < XP_READY)
    level_time = XP_READY;
  else if(ok || level_time >= XP_READY + 5.f)
    level_exit = .001f;
  else
    level_time += seconds;
  bool fill = progress.xp > xp_start && tally_start.level < 20;
  float cue_at = fill ? XP_BEGIN : XP_END;
  if((before < cue_at && level_time >= cue_at) || (ok && before < XP_END)) {
    PlayerStatus end = player_status(progress);
    bool stats = end.alcohol > tally_start.alcohol || end.starting > tally_start.starting ||
      end.limit > tally_start.limit || end.lives > tally_start.lives;
    tally_sound(level_time >= XP_END, end.level > tally_start.level, stats);
  }
  return true;
}

void autosave_banner(C3D_RenderTarget *top, float seconds, bool on_level) {
  if(save_notice <= 0 || (level_pending && (!on_level || level_time < XP_BEGIN)))
    return;
  C2D_SceneBegin(top);
  C2D_ViewReset();
  C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
  float slide = fminf(1, fminf((2.45f - save_notice) / .15f, save_notice / .30f));
  region(level_sheet, (int[]){20, 214, 336, 40}, 146 * (slide - 1), 215, 146, 18);
  C2D_Flush();
  C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL);
  save_notice = fmaxf(0, save_notice - seconds);
}

static void level_digits(const char *digits, int center, int y, bool dark) {
  int x = center - (int)strlen(digits) * 5;
  for(; *digits; digits++, x += 10) {
    int i = *digits == '/' ? 10 : *digits - '0';
    region(level_sheet, (int[]){266 + i * 20, dark ? 11 : 47, 20, 28}, x, y, 10, 15);
  }
}

void level_top(void) {
  PlayerStatus status = tally_status();
  rect(0, 0, 400, 240, 0xff000000);
  C2D_DrawImageAt(C2D_SpriteSheetGetImage(skill_frame, 0), 0, 7, 0, NULL, 1, 1);
  if(level_time < .5f)
    rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * (1 - level_time / .5f))));
  region(level_sheet, (int[]){353, 164, 114, 40}, 132, 55, 61, 21);
  char label[32];
  snprintf(label, sizeof label, "%d", status.level);
  C2D_ImageTint green;
  C2D_PlainImageTint(&green, C2D_Color32(0, 255, 170, 255), 1);
  C2D_SetTintMode(C2D_TintMult);
  draw_letters(label, 212, 37, 39, 38, true, 2, &green);
  C2D_SetTintMode(C2D_TintSolid);
  ui_text("/20", 250, 53, 22, 36, WHITE);
  region(level_sheet, (int[]){0, 124, 384, 18}, 101, 80, 219, 16);
  int fill = status.needed ? 384 * status.earned / status.needed : 384;
  if(fill) {
    region(level_sheet, (int[]){0, 144, fill, 18}, 101, 80, 219 * fill / 384.f, 16);
    PlayerStatus old = tally_start;
    int banked = old.level == status.level && old.needed ? 219 * old.earned / old.needed : 0;
    int total = 219 * fill / 384;
    if(banked)
      rect(101, 80, banked, 16, C2D_Color32(0, 0, 0, 55));
    float settle = fminf(1, fmaxf(0, (level_time - XP_END) / .3f));
    if(total > banked && settle > 0)
      rect(101 + banked, 80, total - banked, 16, C2D_Color32(0, 0, 0, (int)(55 * settle)));
  }
  hud(CUP0, 79, 64, 26, 38);
  if(status.needed) {
    snprintf(label, sizeof label, "%d/%d", status.earned, status.needed);
    level_digits(label, 210, 80, true);
  } else
    ui_text("MAX", 210, 80, 15, 48, INK);
  if(level_time < .62f)
    return;
  const int values[] = {status.alcohol, status.starting, status.limit, status.lives};
  for(int i = 0; i < 4; i++) {
    int y = 109 + 22 * i;
    region(level_sheet, (int[]){0, 6 + 29 * i, 250, 28}, 80, y, 157, 17);
    snprintf(label, sizeof label, "%02d", values[i]);
    level_digits(label, 275, y, false);
    region(level_sheet, (int[]){0, 0, 480, 3}, 80, y + 18, 240, 1.5f);
  }
  if(level_time < .85f)
    rect(78, 105, 244, 94, C2D_Color32(0, 0, 0, (int)(255 * (.85f - level_time) / .23f)));
  if(level_exit > 0)
    rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * level_exit / .5f)));
}

void level_bottom(void) {
  rect(0, 0, 320, 240, 0xff000000);
  if(level_exit > .12f)
    return;
  if(level_time < XP_READY) {
    if(level_time >= .55f) {
      hud(DARK, 151, 160, 161, 57);
      lettering("Skip", 231, 172, 30, 122, false, 4);
    }
    return;
  }
  region(level_sheet, (int[]){240, 164, 48, 48}, 267, 14, 39, 39);
  if(level_help) {
    ui_text("The \"Intoxication\" you build up", 160, 61, 19, 286, WHITE);
    ui_text("from drinking is your experience!", 160, 83, 19, 286, WHITE);
    ui_text("The more you drink, the higher", 160, 105, 19, 286, WHITE);
    ui_text("your LEVEL climbs!", 160, 127, 19, 286, WHITE);
  }
  bool selected = level_exit > 0;
  if(hidKeysHeld() & KEY_TOUCH) {
    touchPosition t;
    hidTouchRead(&t);
    selected = t.px >= 55 && t.px < 265 && t.py >= 155 && t.py < 215;
  }
  region(level_sheet, (int[]){selected ? 266 : 0, selected ? 76 : 164, 232, 46}, 57, 161, 206, 46);
  if(level_time < XP_READY + .25f)
    rect(0, 0, 320, 240, C2D_Color32(0, 0, 0, (int)(255 * (XP_READY + .25f - level_time) / .25f)));
}

void search_bottom(int focus, bool near) {
  sprite(TABLE, 0, 0, 320, 240);
  sprite(MAT, 6, 56, 308, 148);
  hud(MONEY, -9, 12, 119, 32);
  number(progress.coins, 44, 16, 24, 64);
  if(progress.miser)
    lettering("x2", 115, 18, 19, 30, false, 2);
  if(focus >= 0 || near) {
    hud(FOCUS, 155, 11, 156, 38);
    lettering(focus >= 0 ? "Examine" : "Talk", 233, 18, 23, 132, false, 12);
  }
}

void difficulty_top(int hard) {
  PlayerStatus base = player_status(new_run(carry, hard));
  const int values[] = {base.alcohol, base.lives, base.starting, base.limit};
  ui_text("Difficulty", 200, 16, 24, 165, 0xffa5fd79);
  hud(MONEY, 42, 49, 121, 33);
  number(carry.coins, 94, 53, 24, 64);
  hud(CUP0, 207, 47, 24, 34);
  lettering("LEVEL", 257, 54, 20, 49, false, 5);
  number(base.level, 299, 46, 32, 28);
  lettering("/ 20", 327, 55, 18, 38, false, 4);
  for(int i = 0; i < 4; i++) {
    int y = 91 + 29 * i;
    hud(ALCLINE, 53, y + 23, 294, 4);
    ui_text(stat_names[i], 165, y, 19, 218, WHITE);
    number(values[i], 324, y, 21, 34);
  }
}

static bool key_confirmed;

static void soul_marker(float size) {
  int art = soul_data[soul_offer].art;
  int n = art * 8 + (int)(elapsed * 8) % 8;
  if(!art)
    size *= 1.24f;
  movie_frame(prayer, 1, 50 + n, 200 - size * .5f, 126 - size * .5f + 3 * sinf(elapsed * 3), size, size);
}

void soul_open(int spot) {
  key_confirmed = false;
  returned = false;
  effect_play("romfs:/story_Soul_Interact.pcm");
  visit_soul(&game, progress, spot);
  soul_offer = progress.spots[spot];
  elapsed = 0;
  cursor = 1;
}

static bool key_soul(void) {
  return soul_offer == SPECIAL_SILVER01 || soul_offer == SPECIAL_GOLD01;
}

bool soul_story(void) {
  if(!key_soul() || game.phase != FINISHED)
    return false;
  music_volume(1);
  if(soul_offer == SPECIAL_GOLD01)
    story_begin(EVE_050_000, EVE_050_030);
  else
    story_begin(EVE_030_000, EVE_030_060);
  return true;
}

#define SOUL_ACCEPT (key_PLAYER_PRAY_SOUL_A.count / 24.f)
#define SOUL_DRINK (SOUL_ACCEPT + 3.0f)
#define SOUL_END (SOUL_DRINK + 1.72f)
static Clip key_movie(void) {
  return soul_offer == SPECIAL_GOLD01 ? key_PRERENDER_PUNISHMENT : key_PRERENDER_CRIME;
}

static float key_accept(void) {
  return key_movie().count / 30.f + 1.9f;
}

static float key_drink(void) {
  return key_accept() + 3.f;
}

static float key_reveal(void) {
  return key_drink() + 5.07f;
}

static float key_wait(void) {
  return key_reveal() + .95f;
}

static float key_item(void) {
  return key_wait() + .95f;
}

bool soul_look_down(void) {
  return key_soul() && game.phase == FINISHED && elapsed >= key_drink() + 2.07f &&
    elapsed < key_wait() + .35f;
}

static bool key_update(u32 down, float seconds) {
  float before = elapsed - seconds;
  if(!key_confirmed && elapsed >= key_wait()) {
    elapsed = key_wait();
    if(down & (KEY_A | KEY_B | KEY_TOUCH | KEY_START))
      key_confirmed = true;
    return true;
  }
  if(elapsed >= key_item() + .3f && (down & (KEY_A | KEY_B | KEY_TOUCH | KEY_START)))
    return false;
  if(!key_confirmed && (down & (KEY_B | KEY_START))) {
    effect_play(NULL);
    elapsed = elapsed < key_accept() ? key_accept() : key_reveal();
    before = elapsed - seconds;
  }
  if(before < .25f && elapsed >= .25f)
    effect_play(
      soul_offer == SPECIAL_GOLD01 ? "romfs:/story_T_PRERENDER_PUNISHMENT.pcm" : "romfs:/story_CRIME.pcm");
  const float at[] = {key_accept(), key_drink() + .22f, key_drink() + 2.72f, key_reveal(), key_item()};
  static const char *const paths[] = {"romfs:/story_TextType_SOUL.pcm", "romfs:/story_Drinking.pcm",
    "romfs:/story_KeyPuke.pcm", "romfs:/story_KeyReveal.pcm", "romfs:/story_me006.pcm"};
  for(int i = 0; i < 5; i++)
    if(before < at[i] && elapsed >= at[i])
      effect_play(paths[i]);
  if(elapsed >= key_item() && before < key_item() + .3f)
    music_volume(fmaxf(.3f, 1 - .7f * (elapsed - key_item()) / .3f));
  return true;
}

bool soul_update(u32 down, float seconds) {
  elapsed += seconds;
  if(game.phase == FINISHED) {
    if(key_soul())
      return key_update(down, seconds);
    if(down & (KEY_A | KEY_B | KEY_TOUCH | KEY_START)) {
      if(elapsed >= SOUL_END)
        return false;
      elapsed = elapsed < SOUL_ACCEPT ? SOUL_ACCEPT : elapsed < SOUL_DRINK ? SOUL_DRINK : SOUL_END;
    }
    float prev = elapsed - seconds;
    if(prev < SOUL_ACCEPT && elapsed >= SOUL_ACCEPT)
      effect_play("romfs:/story_TextType_SOUL.pcm");
    if(prev < SOUL_DRINK + .22f && elapsed >= SOUL_DRINK + .22f)
      effect_play("romfs:/story_Drinking.pcm");
    if(prev < SOUL_END && elapsed >= SOUL_END)
      effect_play("romfs:/story_Soul_Gain.pcm");
    return true;
  }
  if(down & (KEY_B | KEY_START))
    return false;
  if(down & KEY_LEFT)
    cursor = 0;
  if(down & KEY_RIGHT)
    cursor = 1;
  if(down & (KEY_UP | KEY_DOWN))
    cursor ^= 1;
  bool accept = down & KEY_A;
  if(down & KEY_TOUCH) {
    touchPosition t;
    hidTouchRead(&t);
    if(t.py >= 165 && t.py < 215) {
      cursor = t.px >= 160;
      accept = true;
    }
  }
  if(accept) {
    if(!cursor)
      return false;
    choose(&game, soul_offer);
    if(game.phase == FINISHED) {
      if(!key_soul())
        effect_play("romfs:/story_Soul_Confess.pcm");
      if(soul_offer == SPECIAL_SILVER01 && game.progress.round == 3)
        level_two_pending = true;
      save_match();
      elapsed = 0;
    }
  }
  return true;
}

static int wrap_text(const char *msg, char rows[][64], int width, int limit) {
  int n = 0;
  while(*msg && n < limit) {
    int len = 0, space = 0;
    while(msg[len] && msg[len] != '\n' && len < width) {
      if(msg[len] == ' ')
        space = len;
      ++len;
    }
    if(len == width && msg[len] && msg[len] != ' ' && msg[len] != '\n' && space)
      len = space;
    snprintf(rows[n++], 64, "%.*s", len, msg);
    msg += len;
    while(*msg == ' ' || *msg == '\n')
      ++msg;
  }
  return n;
}

void search_dialogue_top(C2D_Image banner) {
  if(!search_caption)
    return;
  C2D_DrawImageAt(banner, 0, 104, 0, NULL, 1, 1);
  ui_text(search_caption, 200, 111, 18, 360, WHITE);
}

static bool pause_unlocked(int card) {
  if(card <= COOL)
    return true;
  for(int i = 0; i < 7; i++)
    if((progress.souls & (1 << i)) && special_card[i + 4] == card)
      return true;
  return false;
}

int pause_card_step(int card, int direction) {
  do
    card = (card + direction + EMPTY) % EMPTY;
  while(!pause_unlocked(card));
  return card;
}

static void pause_frame(int width) {
  C2D_DrawImageAt(C2D_SpriteSheetGetImage(seated, 0), 0, 0, 0, NULL, width / 400.f, 1);
  rect(0, 0, width, 240, C2D_Color32(0, 0, 0, 144));
  region(
    pause_sheet, (int[]){0, 256, 400, 158}, 12, width == 400 ? 56 : 22, width - 24, width == 400 ? 155 : 196);
  C2D_DrawImageAt(C2D_SpriteSheetGetImage(skill_frame, 0), 0, 0, 0, NULL, width / 400.f, 240.f / 225);
  region(pause_sheet, (int[]){0, 0, 224, 30}, width / 2 - 112, 3, 224, 30);
}

static void pause_digits(const char *digits, int center, int y, bool dark) {
  int step = dark ? 8 : 10;
  int x = center - (int)strlen(digits) * step / 2;
  for(; *digits; digits++, x += step) {
    int i = *digits == '/' ? 10 : *digits - '0';
    region(pause_sheet, (int[]){226 + i * 13, dark ? 421 : 443, 13, 20}, x - 1, y, step + 2, dark ? 16 : 19);
  }
}

void pause_top(int card, int greeting) {
  pause_frame(400);
  Showdown preview;
  invite(&preview, progress);
  char text[64];
  if(card >= 0) {
    ui_text("Drunken Deception", 200, 29, 20, 250, WHITE);
    sprite(CARD0 + card, 37, 71, 68, 121);
    hud(OBI, 116, 66, 249, 24);
    line(card_name[card], 240, 68, .5f, 230, INK);
    int rank = trick_rank(&preview, card);
    snprintf(text, sizeof text, "Lv. %d    Required intoxication: %d", rank, required(&preview, card));
    ui_text(text, 240, 94, 16, 242, WHITE);
    char rows[6][64];
    int count = wrap_text(trick_data[card].description[rank - 1], rows, 36, 6);
    for(int i = 0; i < count; i++)
      ui_text(rows[i], 240, 114 + i * 15, 15, 244, WHITE);
    return;
  }
  PlayerStatus status = player_status(progress);
  hud(MONEY, 24, 31, 88, 23);
  number(progress.coins, 58, 32, 20, 56);
  region(pause_sheet, (int[]){401, 256 + 22 * greeting, 110, 20}, 116, 32, 158, 20);
  int round = playable_round(progress);
  snprintf(text, sizeof text, "Level %d Round %d", game_level(progress) + 1,
    round < 12 ? round % 3 + 1 : round - 11);
  sprite(BANNER, 276, 34, 101, 17);
  line(text, 326, 34, .4f, 92, INK);
  hud(CUP0, 42, 61, 26, 38);
  region(pause_sheet, (int[]){228, 470, 64, 28}, 134, 57, 60, 26);
  snprintf(text, sizeof text, "%d", status.level);
  C2D_ImageTint green;
  C2D_PlainImageTint(&green, C2D_Color32(0, 255, 170, 255), 1);
  C2D_SetTintMode(C2D_TintMult);
  draw_letters(text, 210, 54, 29, 34, true, 2, &green);
  C2D_SetTintMode(C2D_TintSolid);
  region(pause_sheet, (int[]){304, 470, 48, 28}, 227, 58, 44, 26);
  region(level_sheet, (int[]){0, 124, 384, 18}, 72, 83, 276, 14);
  int fill = status.needed ? 384 * status.earned / status.needed : 384;
  if(fill)
    region(level_sheet, (int[]){0, 144, fill, 18}, 72, 83, 276 * fill / 384.f, 14);
  if(status.needed) {
    snprintf(text, sizeof text, "%d/%d", status.earned, status.needed);
    pause_digits(text, 210, 82, true);
  } else
    line("MAX", 214, 80, .42f, 50, INK);
  int values[] = {preview.maximum, status.lives,
    status.starting + !!(progress.active & (UINT64_C(1) << COMMON_BLESSED01)), preview.limit};
  int base[] = {status.alcohol, status.lives, status.starting, status.limit};
  for(int i = 0; i < 4; i++) {
    int y = 99 + 18 * i;
    region(pause_sheet, (int[]){0, 415 + i * 19, 200, 19}, 44, y, 200, 18);
    region(level_sheet, (int[]){0, 0, 480, 3}, 44, y + 17, 306, 1);
    snprintf(text, sizeof text, "%d", values[i]);
    pause_digits(text, 293, y, false);
    if(values[i] > base[i]) {
      snprintf(text, sizeof text, "(+%d)", values[i] - base[i]);
      ui_text(text, 330, y + 1, 16, 39, 0xffaaff00);
    }
  }
  region(pause_sheet, (int[]){0, 491, 60, 19}, 44, 181, 60, 19);
  unsigned seen = 0;
  int x = 90;
  for(int id = 1; id < SOUL_COUNT; id++) {
    uint64_t owned = id <= COMMON_WRATH05 ? progress.active : progress.collected;
    if(!(owned & (UINT64_C(1) << id)) || id == SPECIAL_GOLD01 || id == SPECIAL_SILVER01)
      continue;
    int art = soul_data[id].art;
    if(seen & (1u << art))
      continue;
    seen |= 1u << art;
    int n = art * 8 + (osGetTime() / 125) % 8;
    region(soul_sheet, (int[]){n % 10 * 50, n / 10 * 46, 48, 46}, x - 9, 169, 46, 44);
    x += 23;
  }
}

static Rect pause_rect(int i, bool cards) {
  if(i == EMPTY)
    return (Rect){89, 186, 142, 28};
  if(cards)
    return (Rect){35 + 51 * (i % 5), 31 + 76 * (i / 5), 45, 72};
  return (Rect){51, 32 + 38 * i, 218, 34};
}

int pause_touch(int x, int y, bool cards) {
  for(int i = 0; i <= EMPTY; i++) {
    if(i != EMPTY && (cards ? !pause_unlocked(i) : i >= 4))
      continue;
    Rect r = pause_rect(i, cards);
    if(x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h)
      return i;
  }
  return -1;
}

void pause_bottom(int row, int card) {
  pause_frame(320);
  if(card >= 0) {
    for(int i = 0; i < EMPTY; i++)
      if(pause_unlocked(i)) {
        Rect r = pause_rect(i, true);
        if(i == card)
          rect(r.x - 1, r.y - 1, r.w + 2, r.h + 2, PINK);
        sprite(CARD0 + i, r.x, r.y, r.w, r.h);
      }
  }
  for(int i = card >= 0 ? 4 : 0; i < 5; i++) {
    Rect r = pause_rect(i == 4 ? EMPTY : i, false);
    region(pause_sheet, (int[]){row == i ? 256 : 0, 36 + 44 * i, 240, 40}, r.x, r.y, r.w, r.h);
  }
}

static void soul_film(Clip clip, float time, int fps) {
  int frame = (int)(time * fps);
  if(frame >= clip.count)
    frame = clip.count - 1;
  rect(0, 0, 400, 8, 0xff000000);
  rect(0, 232, 400, 8, 0xff000000);
  movie_frame(keys, 0, clip.start + frame, 0, 7.5f, 400, 225);
}

static void key_top(void) {
  float t = elapsed - key_drink();
  float end = key_movie().count / 30.f;
  float black = 0;
  if(elapsed < end) {
    Clip clip = key_movie();
    soul_marker(164);
    soul_film(clip, elapsed, 30);
    black = (elapsed - (soul_offer == SPECIAL_GOLD01 ? 5.65f : 5.5f)) / .65f;
  } else if(t < 2.97f) {
    motion(0, clip_DRINK, fmaxf(0, t) * .625f, false, 0, 15, 400, 225);
    black = fmaxf((end + 1.65f - elapsed) / .65f, (t - 1.72f) / .35f);
    if(elapsed >= key_accept() && t < 0) {
      hud(SHADOW, 0, 0, 400, 54);
      lettering(soul_data[soul_offer].accept, 200, 6, 20, 378, false, 64);
    }
  } else {
    if(elapsed < key_item()) {
      soul_film(key_PLAYER_BLOODVOMIT_A, t - 2.97f, 24);
      black = fmaxf((4.67f - t) / .5f, (elapsed - key_item() + .95f) / .35f);
    } else
      black = (key_item() + .3f - elapsed) / .3f;
    if(elapsed >= key_reveal()) {
      bool panel = elapsed >= key_item();
      float size = panel ? 172 : 224;
      movie_alpha(keys, 1, KEY_ART_START + (soul_offer == SPECIAL_GOLD01) + (panel ? 2 : 0),
        (panel ? 200 : 231) - size / 2, (panel ? 120 : 107) - size / 2, size, size,
        fminf(1, (elapsed - key_reveal()) / .7f));
    }
  }
  if(black > 0)
    rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * fminf(1, black))));
}

void soul_top(void) {
  bool taking = game.phase == FINISHED;
  if(taking && key_soul()) {
    key_top();
    return;
  }
  float size = taking ? 164 * fminf(1, fmaxf(0, (SOUL_ACCEPT - elapsed) * 2)) : 164;
  if(size > 0)
    soul_marker(size);
  if(taking && elapsed < SOUL_ACCEPT) {
    soul_film(key_PLAYER_PRAY_SOUL_A, elapsed, 24);
    return;
  }
  if(taking && elapsed < SOUL_END)
    motion(0, clip_DRINK, fmaxf(0, elapsed - SOUL_DRINK) * .625f, false, 0, 15, 400, 225);
  hud(MONEY, -12, 95, 104, 26);
  number(game.progress.coins, 35, 96, 21, 59);
  if(taking && elapsed >= SOUL_DRINK)
    return;
  char rows[6][64];
  int n = wrap_text(taking ? soul_data[soul_offer].accept : soul_data[soul_offer].offer, rows, 52, 6);
  hud(SHADOW, 0, 0, 400, n * 20 + 24);
  for(int i = 0; i < n; i++)
    lettering(rows[i], 200, 2 + i * 20, 18, 378, false, 64);
}

void soul_bottom(void) {
  char tmp[96];
  sprite(TABLE, 0, 0, 320, 240);
  hud(PANEL, 7, 5, 306, 230);
  if(game.phase == FINISHED) {
    if(key_soul()) {
      if(elapsed < key_item()) {
        if(elapsed >= key_wait() && !key_confirmed)
          hud(NEXT, 150, 194, 20, 10);
        return;
      }
      bool gold = soul_offer == SPECIAL_GOLD01;
      lettering(gold ? "Golden Key" : "Silver Key", 160, 40, 30, 260, false, 32);
      line(gold ? "Key of Absolution. Opens and closes Hell." : "Key of Sin. Opens and closes Hell.", 160, 99,
        .48f, 280, WHITE);
      if(save_failed)
        line("SD save failed", 160, 132, .45f, 270, PINK);
      hud(FOCUS, 62, 171, 196, 40);
      lettering("OK", 160, 179, 23, 180, false, 10);
      return;
    }
    if(elapsed < SOUL_END) {
      lettering(soul_data[soul_offer].name, 160, 91, 25, 270, false, 40);
      hud(NEXT, 150, 207, 20, 10);
      return;
    }
    int n = soul_data[soul_offer].art * 8 + (int)(elapsed * 8) % 8;
    int icon[] = {n % 10 * 50, n / 10 * 46, 48, 46};
    region(soul_sheet, icon, 33, 12, 48, 46);
    lettering("Soul acquired", 175, 22, 28, 203, false, 40);
    line(soul_data[soul_offer].name, 160, 63, .5f, 260, GOLD);
    char rows[5][64];
    int lines = wrap_text(soul_data[soul_offer].effect, rows, 48, 5);
    for(int i = 0; i < lines; i++)
      ui_text(rows[i], 160, 85 + 16 * i, 15, 280, WHITE);
    if(save_failed)
      line("SD save failed", 160, 156, .4f, 270, PINK);
    hud(FOCUS, 62, 171, 196, 40);
    lettering("OK", 160, 179, 23, 180, false, 10);
    return;
  }
  event_frame(0, ev_Wait, elapsed * .45f, true, -94, 119, -300, 169);
  event_frame(0, ev_Wait, elapsed * .45f, true, 114, 119, 300, 169);
  hud(OBI, 30, 18, 260, 27);
  line(soul_data[soul_offer].name, 160, 21, .5f, 226, INK);
  char rows[6][64];
  int n = wrap_text(soul_data[soul_offer].effect, rows, 43, 6);
  for(int i = 0; i < n; i++)
    line(rows[i], 160, 92 + (i - n * .5f) * 14, .41f, 280, WHITE);
  if(game.notice)
    ui_text(game.notice, 160, 141, 18, 280, PINK);
  else {
    hud(MONEY, 101, 132, 118, 30);
    number(progress.coins, 153, 136, 23, 65);
  }
  snprintf(tmp, sizeof tmp, "Swallow  -%d", soul_data[soul_offer].price);
  for(int i = 0; i < 2; i++) {
    hud(i == cursor ? FOCUS : DARK, 13 + i * 150, 169, 144, 42);
    lettering(i ? (soul_data[soul_offer].price ? tmp : "Swallow") : "Don't swallow", 85 + i * 150, 178, 22,
      130, false, 30);
  }
}

static void meter(int side, int amount, int maximum) {
  int x = 322 + 40 * side, tube = side ? 387 : 291;
  hud(TITLE0 + side, x - 22, 89, 44, 15);
  number(amount, x, 102, 34, 36);
  hud(SCORELINE, x - 17, 135, 34, 5);
  number(maximum, x, 138, 24, 34);
  int fill = amount >= maximum ? 82 : 82 * amount / maximum;
  hud(TUBE, tube, 88, 6, 86);
  rect(tube, 89, 6, 84, 0xeb100911);
  if(fill)
    hud(LIQUID0 + side, tube + 1, 172 - fill, 4, fill);
}

static int bottle_value(int id) {
  return (id == 11 ? game.asta : strength[id]) * multiplier(&game);
}

static const Clip *battle_idle(int round, int alcohol) {
  int level = round < 12 ? round / 3 + 1 : 5;
  if(level == 4 || (level == 5 && (round - 11) % 10 == 0))
    return alcohol < 36 ? &clip_LEAN : &clip_PEEK;
  if(level == 5 && alcohol >= 55)
    return &clip_TIPSY;
  if(level == 3 && alcohol >= 41)
    return &clip_TIPSY;
  if(level >= 2 && alcohol >= (level == 5 ? 36 : 27))
    return &clip_PUMP;
  if(alcohol >= (level == 5 ? 19 : level == 3 ? 14 : 9))
    return &ev_face3;
  return &clip_IDLE;
}

static void seated_idle(bool intro) {
  const Clip *pose =
    intro || game.phase == CHAT ? &clip_IDLE : battle_idle(playable_round(game.progress), game.femme);
  if(pose == &ev_face3) {
    event_frame(0, *pose, idle_time, true, 58, -6, 268, 268);
    return;
  }
  if(pose == &clip_IDLE && idle_time >= 4)
    pose = &clip_BLINK;
  if(intro)
    motion(0, *pose, idle_time, true, 76, 15, 248, 248);
  else
    motion(0, *pose, idle_time, true, 58, -6, 268, 268);
}

static void toast_femme(bool strong) {
  bool intro = story == EVE_000_050;
  bool chat = game.phase == CHAT;
  float t = elapsed - (intro ? STORY_DRINK - .1f : chat ? BAR_DRINK_AT : DRINK_AT);
  float raise = intro ? STORY_RAISE : chat ? BAR_RAISE : .7f;
  color_split = player_strong() ? fmaxf(0, 1 - fabsf(t - .94f) / .46f) : 0;
  if(intro) {
    motion(0, t < 0 ? clip_CHEERS : clip_SIP, t < 0 ? fmaxf(0, elapsed - raise) : t, false, 76, 15, 248, 248);
  } else if(t < 0)
    motion(0, clip_CHEERS, fmaxf(0, elapsed - raise), false, 58, -6, 268, 268);
  else if(strong)
    event_frame(0, ev_strong, t, false, -46, -6, 476, 268);
  else
    motion(0, clip_SIP, t, false, 58, -6, 268, 268);
  color_split = 0;
}

static float firefly_sample(u32 seed) {
  seed ^= seed >> 16;
  seed *= 0x7feb352du;
  seed ^= seed >> 15;
  seed *= 0x846ca68bu;
  return (seed >> 16) / 65536.f;
}

static void firefly_dot(float x, float y, float radius, float opacity) {
  if(opacity < .035f || y < -5)
    return;
  C2D_DrawCircleSolid(x, y, 0, radius * 1.65f, C2D_Color32(158, 135, 255, (int)(38 * opacity)));
  C2D_DrawCircleSolid(x, y, 0, radius * 1.18f, C2D_Color32(188, 165, 255, (int)(76 * opacity)));
  C2D_DrawCircleSolid(x, y, 0, radius, C2D_Color32(231, 208, 255, (int)(154 * opacity)));
}

static void fireflies(float seconds) {
  int last = (int)(seconds * 10);
  for(int i = last; i >= 0 && i >= last - 80; --i) {
    u32 seed = 131 * i + 17;
    float age = seconds - i * .1f;
    float life = 2 + 3 * firefly_sample(seed);
    float speed = 35 + 20 * firefly_sample(seed + 1);
    float drift = 38 * firefly_sample(seed + 2) - 19;
    float phase = 6.283185f * firefly_sample(seed + 3);
    float start = 201 + 12 * firefly_sample(seed + 4) - 6;
    float radius = 1 + 1.5f * firefly_sample(seed + 5);
    int trail = (int)(fminf(age, life) * 7);
    for(int j = trail - (trail + i) % 3; j > 0 && age - j / 7.f < 3; j -= 3) {
      float t = j / 7.f, delay = age - t;
      u32 speck = seed + 6 + 3 * j;
      float fade = 1 - delay / (1 + 2 * firefly_sample(speck));
      if(fade <= 0)
        continue;
      float x =
        start + drift * t + 5 * sinf(phase + 3 * t) + (firefly_sample(speck + 1) - .5f) * (4 + 12 * delay);
      float y = 207 - speed * t - 24 * delay;
      firefly_dot(x, y, .5f + firefly_sample(speck + 2), .78f * fade * fminf(1, (life - t) * 2));
    }
    if(age < life) {
      float x = start + drift * age + 5 * sinf(phase + 3 * age);
      float fade = fminf(1, fminf(age * 8, (life - age) * 2));
      firefly_dot(x, 207 - speed * age, radius, fade);
    }
  }
}

static void draw_femme(void) {
  float time = elapsed;
  if(player_won()) {
    if(game.progress.round != 1) {
      if(elapsed >= RECOVERY_AT - .5f) {
        event_frame(0, ev_face4, elapsed - RECOVERY_AT + .5f, true, 58, -6, 268, 268);
        return;
      }
      time += 3.55f;
    }
    if(win_page >= 3 || time >= 9.15f) {
      event_frame(0, ev_face4, time, true, 58, -6, 268, 268);
    } else {
      Clip fall = {clip_BUST.start + 15, clip_BUST.count - 15};
      float pose = time < 4.4f ? fmodf(time, 4 / 12.f) : 4 / 12.f + time - 4.4f;
      motion(0, fall, pose, false, 86, 3, 226, 226);
      if(time > 5.3f)
        fireflies(time - 5.3f);
    }
    return;
  }
  Clip clip;
  if(game.phase == TOAST && cutin < 0) {
    toast_femme(femme_strong());
    return;
  } else if(game.phase == RESULT && game.outcome == DRAW)
    clip = clip_BUST;
  else if(game.phase == RESULT && game.outcome == LOST)
    clip = clip_DEFEAT;
  else if(game.phase == RESULT) {
    if(!femme_strong())
      event_frame(0, ev_face8, time, true, 58, -6, 268, 268);
    else if(time < clip_REACT.count / 12.f)
      motion(0, clip_REACT, time, false, 58, -6, 268, 268);
    else
      event_frame(0, ev_face4, time - clip_REACT.count / 12.f, true, 58, -6, 268, 268);
    return;
  } else if(game.phase == PICK && shuffled && time < 1)
    clip = clip_SHUFFLE;
  else {
    seated_idle(false);
    return;
  }
  motion(0, clip, time, false, 58, -6, 268, 268);
}

static void power_caption(const char *msg) {
  char rows[3][64];
  int n = wrap_text(msg, rows, 46, 3);
  hud(SHADOW, 0, 0, 400, 62);
  for(int i = 0; i < n; i++)
    lettering(rows[i], 200, 3 + i * 21, 20, 370, false, 64);
}

static void timed_dialogue(const char *msg, float time) {
  int count = (int)(time * 40) + 1;
  char rows[6][64];
  int n = wrap_text(msg, rows, 44, 6);
  hud(SHADOW, 0, 0, 400, n * 22 + 22);
  int remaining = count;
  for(int i = 0; i < n; i++) {
    lettering(rows[i], 200, 3 + i * 22, 21, 346, false, remaining);
    remaining -= (int)strlen(rows[i]) + 1;
  }
  if((game.phase == CHAT || game.phase == INVITE || player_won()) && count >= (int)strlen(msg))
    hud(NEXT, 377, 11 + 22 * (n - 1), 14, 7);
}

static void dialogue(const char *msg) {
  timed_dialogue(msg, elapsed);
}

static void loss_caption(void) {
  if(game.progress.round != 1) {
    float t = elapsed - RECOVERY_AT;
    float end = recovery[recovery_line].duration + 1.f;
    if(t < -.5f)
      dialogue(win_line[game.line % 3]);
    else if(t >= 0 && t < end + .45f)
      timed_dialogue(recovery[recovery_line].text, t);
    float fade = t < 0 ? (t + .7f) / .2f : fmaxf(1 - t / .2f, (t - end) / .45f);
    if(fade > 0)
      rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * fminf(1, fade))));
    return;
  }
  if(win_page >= 8)
    return;
  const char *msg = loss_lines[win_page].text;
  const char *split = strchr(msg, '\n');
  int count = (int)((elapsed - win_line_start) * 45) + 1;
  hud(SHADOW, 0, 0, 400, 58);
  if(split) {
    char first[64];
    int n = split - msg;
    snprintf(first, sizeof first, "%.*s", n, msg);
    lettering(first, 200, 2, 19, 350, false, count);
    lettering(split + 1, 200, 23, 19, 350, false, count - n - 1);
  } else
    lettering(msg, 200, 4, 19, 350, false, count);
  if(win_page >= 3 && count >= (int)strlen(msg))
    hud(NEXT, 378, (split ? 26 : 11) + sinf(elapsed * 5), 12, 6);
}

static void rack(void) {
  float t = fminf(1, elapsed / .52f);
  float y = 213 * (1 - (1 - t) * (1 - t));
  hud(RACK, 94, y - 218, 200, 218);
  for(int i = 0; i < 3; i++) {
    int id = game.bottles[i], x = 139 + i * 55;
    sprite(BOTTLE0 + id, x - bottle_width[id] * .5f, y - 89, bottle_width[id], 81);
    number(bottle_value(id), x, y - 121, 34, 53);
  }
}

static void vignette(float intensity);

static void bar_background(float x, float y, float scale) {
  C2D_Image room = C2D_SpriteSheetGetImage(seated, 0);
  C2D_DrawImageAt(room, x, y, 0, NULL, scale, scale);
  if(wave_level >= 0)
    demo_ripple(room, x, y, room.subtex->width * scale, room.subtex->height * scale, wave_level, 0);
  demo_seated_keys(pedestal_mask(), x, y, scale);
}

static void conversation(void) {
  bar_background(0, -12, 1.3f);
  if(game.phase == CHAT) {
    Clip face = bar_faces[bar_lines[game.chat].face];
    movie_frame(bar, 0, face.start + (int)(elapsed * 12) % face.count, 77, -12, 400, 400);
    vignette(.55f);
    char rows[5][64];
    int n = wrap_text(bar_lines[game.chat].text, rows, 47, 5);
    hud(SHADOW, 0, 0, 400, n * 22 + 24);
    for(int i = 0; i < n; i++)
      lettering(rows[i], 200, 3 + i * 22, 20, 375, false, 64);
    return;
  }
  float beat = fmodf(elapsed, 6);
  Clip face = bar_faces[beat >= 3.9f && beat < 4.06f ? 5 : beat >= 2 && beat < 3.9f ? 2 : 3];
  movie_frame(bar, 0, face.start + (int)(elapsed * 12) % face.count, 77, -12, 400, 400);
  vignette(.55f);
  if(level_two_pending) {
    dialogue(script[EVE_040_000].text);
    return;
  }
  if(greeting != 6) {
    dialogue(greetings[greeting].text);
    return;
  }
  hud(SHADOW, 0, 0, 400, 54);
  int caption[4];
  memcpy(caption, hud_rect[GREETING], sizeof caption);
  float visible = fminf(1, elapsed / .94f);
  caption[2] = (int)(caption[2] * visible);
  if(caption[2] > 1)
    region(hud_sheet, caption, 90, 9, 220 * visible, 16);
  if(visible == 1)
    hud(NEXT, 313, 14 + sinf(elapsed * 5), 12, 6);
}

static void toast_hands(void) {
  bool intro = story == EVE_000_050;
  bool chat = game.phase == CHAT;
  float raise = intro ? STORY_RAISE + .1f : chat ? BAR_RAISE + .1f : RAISE_AT;
  float drink = intro ? STORY_DRINK : chat ? BAR_DRINK_AT : DRINK_AT;
  float start = (intro || chat) ? .3f : 0;
  if(elapsed < start)
    return;
  float enter = fminf(1, (elapsed - start) / .28f);
  float lift = (1 - enter) * (1 - enter);
  if(elapsed < raise)
    motion(1, clip_HOLD, 0, false, 30 * lift, 15 + 145 * lift, 400, 225);
  else if(elapsed < drink) {
    float pull = fmaxf(0, (elapsed - drink + .18f) / .18f);
    motion(1, clip_RAISE, elapsed - raise, false, -44 * pull, 15 + 105 * pull * pull, 400, 225);
  } else {
    float t = elapsed - drink;
    if(t < 1.6f)
      motion(1, clip_DRINK, t * .625f, false, 0, 15, 400, 225);
    float flash = fmaxf(0, 1 - fabsf(t - .94f) / .35f);
    if(player_strong() && flash > 0)
      rect(0, 0, 400, 240, C2D_Color32(255, 215, 230, (int)(70 * flash)));
  }
}

static void choice_hands(void) {
  if(gesture >= 0) {
    float t = gesture_time;
    event_frame(1, gesture ? ev_No : ev_Yes, t, false, gesture ? -110 : 95,
      92 + 155 * fmaxf(0, (t - .36f) / .16f), 320, 180);
    return;
  }
  float enter = fmaxf(0, 1 - elapsed / .32f);
  float y = 119 + enter * enter * 134 + 3 * sinf(elapsed * 3);
  event_frame(1, ev_Wait, elapsed * .45f, true, -98, y + 12 * (cursor != 1), -300, 169);
  event_frame(1, ev_Wait, elapsed * .45f, true, 118, y + 12 * (cursor != 0), 300, 169);
}

bool battle_comic(void) {
  return story >= 0 &&
    (insert || story <= EVE_000_010 || (story >= EVE_000_060 && story <= EVE_000_150) ||
      (story >= EVE_END01_010 && story <= EVE_END01_060));
}

static bool story_panel(int id) {
  Clip panel;
  float t = elapsed;
  if(insert == DOOR)
    panel = ev_000_040;
  else if(insert == LOCK)
    panel = ev_000_050;
  else if(insert == GLASS_DOWN)
    panel = ev_000_080;
  else if(insert == END_PANEL)
    panel = ev_020_025;
  else
    switch(id) {
    case EVE_000_000:
    case EVE_000_010:
      panel = ev_000_020;
      break;
    case EVE_000_060:
    case EVE_000_070:
    case EVE_000_080:
    case EVE_000_090:
    case EVE_000_100:
      panel = ev_comic;
      break;
    case EVE_000_110:
      panel = ev_000_100;
      break;
    case EVE_000_120:
    case EVE_000_130:
    case EVE_000_140:
    case EVE_000_150:
      panel = ev_000_120;
      break;
    case EVE_END01_010:
    case EVE_END01_020:
    case EVE_END01_030:
      panel = ev_020_010;
      break;
    case EVE_END01_040:
    case EVE_END01_050:
    case EVE_END01_060:
      panel = ev_020_020;
      break;
    default:
      return false;
    }
  if(!insert &&
    (id == EVE_000_010 || id == EVE_000_140 || id == EVE_000_150 ||
      (id >= EVE_000_080 && id <= EVE_000_100) || story_choice()))
    t += 8;
  rect(0, 0, 400, 240, 0xff000000);
  if(panel.start == ev_comic.start)
    event_frame(0, panel, panel_time, false, 63, 65, 274, 129);
  else if(panel.start == ev_000_120.start)
    event_frame(0, panel, 0, false, 27, 24 + fminf(1, panel_time / 10) * 8, 346, 184);
  else
    event_frame(0, panel, t, false, 27, 28, 346, 184);
  if(t < .3f)
    rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * (1 - t / .3f))));
  return true;
}

static void reply_hands(void) {
  if(story == EVE_000_CHOISE_000) {
    if(reply_hand < 0) {
      float y = 143 + 110 * fmaxf(0, 1 - elapsed / .32f);
      event_frame(1, ev_Wait, elapsed * .45f, true, -98, y, -300, 169);
      event_frame(1, ev_Wait, elapsed * .45f, true, 118, y + 12, 300, 169);
    } else {
      float t = transition_length - transition;
      if(t < .65f)
        event_frame(1, reply_hand ? ev_Yes : ev_No, t, false, reply_hand ? 106 : -144,
          111 + 140 * fmaxf(0, (t - .43f) / .22f), 360, 203);
    }
  }
}

void battle_foreground(void) {
  if(transition > 0 && (insert == LOCK || story == EVE_000_150)) {
    rect(0, 0, 400, 240, 0xff000000);
  }
}

static void vignette(float intensity) {
  if(intensity <= 0)
    return;
  u32 edge = C2D_Color32(0, 0, 0, (int)(206 * fminf(1, intensity)));
  C2D_DrawRectangle(0, 0, 0, 84, 240, edge, 0, edge, 0);
  C2D_DrawRectangle(316, 0, 0, 84, 240, 0, edge, 0, edge);
  C2D_DrawRectangle(0, 0, 0, 400, 40, edge, edge, 0, 0);
  C2D_DrawRectangle(0, 196, 0, 400, 44, 0, 0, edge, edge);
}

static void camera_view(float scale, float dx, float dy);
static void room_camera(float select, float result);
static void backdrop(float judge, float drink);

static void story_top(void) {
  int id = story_choice() ? story - 1 : story;
  if(id == EVE_END01_000 && elapsed < 3.425f) {
    backdrop(-1, -1);
    motion(0, elapsed < 2 ? clip_TIPSY : clip_DEFEAT, fmaxf(0, elapsed - 2), false, 58, -6, 268, 268);
    sprite(TABLE, 0, 213, 400, 27);
    C2D_ViewReset();
    vignette(1);
    if(elapsed > 2.825f)
      rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * fminf(1, (elapsed - 2.825f) * 10))));
    return;
  }
  if(id == EVE_000_030 && elapsed < .8f) {
    rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * fminf(1, elapsed / .5f))));
    return;
  }
  if(id == EVE_000_020 && elapsed < .5f) {
    rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * fmaxf(0, 1 - elapsed / .3f))));
    return;
  }
  if(!battle_room() && !story_panel(id)) {
    bool closeup = id == EVE_000_030 || id == EVE_000_040;
    bool key_scene = (id >= EVE_030_010 && id <= EVE_030_060) || (id >= EVE_050_010 && id <= EVE_050_030);
    if(key_scene)
      camera_view(1.24f, -26, -9);
    if(id == EVE_000_050)
      room_camera(toast_ready ? fmaxf(0, 1 - elapsed / .2f) : 1, 0);
    float scale = closeup ? 1.53f : 1;
    bar_background(closeup ? -29 : 0, closeup ? -34 : 0, scale);
    Clip face = ev_face3;
    if(id == EVE_000_030 || id == EVE_030_030)
      face = ev_face2;
    else if(id == EVE_030_010 || id == EVE_050_020)
      face = ev_face6;
    else if(id == EVE_050_030)
      face = ev_face4;
    else if(id == EVE_030_020)
      face = ev_face5;
    else if(id == EVE_030_060 || id == EVE_040_010)
      face = ev_face9;
    else if(id == EVE_040_020 || id == EVE_040_030)
      face = ev_face4;
    else if(id == EVE_021_000)
      face = ev_face7;
    if(id == EVE_030_050 || id == EVE_050_010) {
      Clip pose = bar_faces[id == EVE_030_050 ? 15 : 11];
      movie_frame(bar, 0, pose.start + (int)(elapsed * 12) % pose.count, 58, -6, 268, 268);
    } else if(toast_ready)
      toast_femme(false);
    else if(id == EVE_000_050)
      seated_idle(true);
    else if(closeup)
      event_frame(0, face, elapsed, true, 89, -1, 445, 445);
    else {
      if(fmodf(elapsed, 3.8f) > 3.62f)
        face = ev_face6;
      event_frame(0, face, elapsed, true, 58, -6, 268, 268);
    }
    if(!closeup) {
      int table = id == EVE_000_050 ? 196 : 213;
      sprite(TABLE, 0, table, 400, 240 - table);
    }
    if(key_scene || id == EVE_000_050)
      C2D_ViewReset();
    if(key_scene)
      vignette(.55f);
    if(closeup || id == EVE_000_050) {
      rect(0, 0, 400, 240, C2D_Color32(48, 4, 22, 47));
      vignette(toast_ready ? fmaxf(0, 1 - elapsed / .3f) : 1);
    }
    if(toast_ready)
      toast_hands();
    if(id == EVE_000_030 && elapsed < 1.3f) {
      rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * (1.3f - elapsed) / .5f)));
      return;
    }
  }
  if(key_fade_in(id) && !story_choice() && elapsed < 1 && !transition) {
    rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * fminf(1, 2 * (1 - elapsed)))));
    return;
  }
  if(transition > 0 && reply_hand < 0 && !insert) {
    float a = fminf(1, (transition_length - transition) / .3f);
    rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * a)));
    return;
  }
  if(transition > 0 && (insert || transition < .6f)) {
    float a = fminf(1, ((insert ? transition_length : .6f) - transition) / .3f);
    rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * a)));
    return;
  }
  if(insert)
    return;
  if(id == EVE_000_050 && (!toast_ready || elapsed < .6f))
    id = EVE_000_040;
  char rows[6][64];
  int n = wrap_text(STORY_FIELD(id, text), rows, 63, 6);
  int y = battle_comic() ? 28 : 3;
  if(!battle_comic())
    hud(SHADOW, 0, 0, 400, n * 21 + 24);
  float age = elapsed -
    (id == EVE_END01_000    ? 3.425f
      : key_fade_in(id)   ? 1.f
      : id == EVE_000_030 ? 1.3f
      : id == EVE_000_020 ? .5f
      : id == EVE_000_050 ? .6f
      : 0);
  int count = story_choice() || (story == EVE_000_050 && id == EVE_000_040) ? 400 : (int)(age * 85);
  for(int i = 0; i < n; i++) {
    lettering(rows[i], 200, y + i * 21, 19, 338, false, count);
    count -= (int)strlen(rows[i]);
  }
  if(count >= 0 && !story_choice() && !toast_ready && story != EVE_000_050 && id != EVE_000_020)
    hud(NEXT, 375, y + n * 21 - 9, 9, 5);
}

static void story_bottom(void) {
  if(battle_comic())
    rect(0, 0, 320, 240, 0xff000000);
  else
    sprite(TABLE, 0, 0, 320, 240);
  if(story_choice()) {
    reply_hands();
    if(reply_hand >= 0)
      return;
    int first = story == EVE_000_CHOISE_000 ? EVE_000_CHOISE_010 : story;
    int second = story == EVE_030_045 ? EVE_030_055 : story == EVE_050_013 ? EVE_050_015 : EVE_000_CHOISE_000;
    for(int i = 0; i < 2; i++) {
      hud(i ? DARK : FOCUS, 25, 64 + 64 * i, 270, 50);
      int reply = i ? second : first;
      lettering(STORY_FIELD(reply, text), 160, 76 + 64 * i, 24, 246, false, 64);
    }
  } else if(story == EVE_000_050 && !toast_ready && !insert) {
    sprite(MAT, 6, 40, 308, 116);
    hud(CUP0 + (int)(elapsed * 8) % 4, 128, 60, 64, 90);
    lettering("?", 160, 27, 32, 36, true, 1);
    lettering("Choose", 160, 173, 23, 210, false, 32);
  } else {
    hud(DARK, 52, 164, 216, 58);
    lettering("Skip", 160, 176, 34, 170, false, 4);
  }
}

static float ease_draw(float t);

static void camera_view(float scale, float dx, float dy) {
  C3D_Mtx view;
  Mtx_Identity(&view);
  view.r[0] = FVec4_New(scale, 0, 0, dx);
  view.r[1] = FVec4_New(0, scale, 0, dy);
  C2D_ViewRestore(&view);
}

static float judge_focus(float t) {
  return ease_draw(t / .35f) * (1 - ease_draw((t - 2.15f) / .38f));
}

static void board_camera(float focus) {
  float scale = 1 + .48f * focus;
  camera_view(scale, 342 * (1 - scale) - 106 * focus, 126 * (1 - scale));
}

static void room_camera(float select, float result) {
  float scale = 1 + .065f * select + .52f * result;
  float x = (200 + 182 * result) * (1 - scale);
  float y = 120 * (1 - scale);
  camera_view(scale, x, y);
}

static void backdrop(float judge, float drink) {
  C2D_Image room = C2D_SpriteSheetGetImage(seated, 0);
  bar_background(0, 0, 1);
  float blur = judge >= 0 && judge < .35f ? sinf(judge * 3.141593f / .35f) : 0;
  float pulse = player_strong() ? fmaxf(0, 1 - fabsf(drink - .94f) / .42f) : 0;
  if(blur <= 0 && pulse <= 0)
    return;
  C2D_ImageTint tint;
  C2D_AlphaImageTint(&tint, .21f);
  for(int i = 1; i <= 4; i++) {
    float s = i * (.039f * blur + .016f * pulse);
    C2D_DrawImageAt(room, -s * (blur > 0 ? 342 : 200), -120 * s, 0, &tint, 1 + s, 1 + s);
  }
}

static void bar_top(void) {
  if(bar_step >= BAR_FIRST) {
    conversation();
    return;
  }
  bool drinking = bar_step == BAR_DRINK;
  bool result = drinking && elapsed >= BAR_REACT;
  float judge = drinking ? elapsed - BAR_REACT : -1;
  float drink = drinking ? elapsed - BAR_DRINK_AT : -1;
  float focus = judge_focus(judge);
  float select = drinking ? 1 - ease_draw(elapsed / .2f) : 1;
  room_camera(select, focus);
  backdrop(judge, drink);
  if(!drinking)
    seated_idle(false);
  else if(!result)
    toast_femme(true);
  else
    event_frame(0, ev_face4, elapsed - BAR_REACT, true, 58, -6, 268, 268);
  sprite(TABLE, 0, 213, 400, 27);
  C2D_ViewReset();
  vignette(select);
  board_camera(focus);
  hud(BOARD, 289, 58, 106, 136);
  hud(DIVIDER, 341, 92, 3, 67);
  int last = game.progress.round ? game.progress.round - 1 : 0;
  meter(0, result, targets[last] * (game.progress.hard ? 3 : 2) / 2);
  meter(1, result, game.maximum);
  C2D_ViewReset();
  if(drinking) {
    toast_hands();
    if(elapsed >= BAR_DRINK_AT + 2.2f)
      dialogue(high_line[bar_result]);
    else if(elapsed >= BAR_RAISE)
      dialogue(toast_line[bar_cheers]);
  }
  float fade = drinking ? (elapsed - BAR_REACT - 2.8f) / .3f : 1 - elapsed / .5f;
  if(fade > 0)
    rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * fminf(1, fade))));
}

static void draw_battle_top(void) {
  if(story >= 0) {
    story_top();
    return;
  }
  if(battle_room()) {
    loss_caption();
    return;
  }
  if(game.phase == CHAT) {
    bar_top();
    return;
  }
  if(game.phase == INVITE) {
    conversation();
    return;
  }
  char tmp[64];
  float judge = game.phase == RESULT && !player_won() ? elapsed : -1;
  float drink = game.phase == TOAST && cutin < 0 ? elapsed - DRINK_AT : -1;
  float focus = judge_focus(judge);
  float select = ease_draw(selection_focus);
  room_camera(select, focus);
  backdrop(judge, drink);
  rect(0, 0, 400, 240, 0x360a0009);
  if(cutin == KISS) {
    C2D_ViewReset();
    motion(0, skills[cutin], cutin_time, false, 0, 7.5f, 400, 225);
    if(cutin_time >= kiss_dialogue[power_rank].first && cutin_time < kiss_dialogue[power_rank].end)
      power_caption(cutin_time < kiss_dialogue[power_rank].second ? trick_data[KISS].reaction[power_rank].text
        : kiss_dialogue[power_rank].reply);
    return;
  }
  if(cutin == EMPTY) {
    if(cutin_time < RULE_RECOVER)
      motion(0, clip_NOD, cutin_time, false, 58, -6, 268, 268);
    else
      seated_idle(false);
  } else if(cutin >= 0) {
    float reaction = cutin_time - reaction_at();
    if(reaction < 0)
      seated_idle(false);
    else
      event_frame(0, ev_face2, reaction, true, 58, -6, 268, 268);
  } else if(game.phase == RULE && !game.drawn)
    motion(0, clip_SUGGEST, elapsed, false, 58, -6, 268, 268);
  else
    draw_femme();
  sprite(TABLE, 0, 213, 400, 27);
  if(game.phase == OFFER && !game.drawn && cutin < 0)
    rack();
  C2D_ViewReset();
  vignette(.7f * select + .45f * focus);
  board_camera(focus);
  int you = game.player, her = game.femme;
  if(cutin == EMPTY && cutin_time < RULE_RECOVER)
    her = before_card.femme;
  if(cutin == COOL && cutin_time < reaction_at())
    you = before_card.player;
  if(game.phase == RESULT) {
    float hers = player_won() ? elapsed / .7f : (elapsed - .35f) / .7f;
    float yours = player_won() ? elapsed / .7f : (elapsed - 1.08f) / .7f;
    you = before_you + lroundf((you - before_you) * ease_draw(yours));
    her = before_femme + lroundf((her - before_femme) * ease_draw(hers));
  }
  hud(BOARD, 289, 58, 106, 136);
  hud(DIVIDER, 341, 92, 3, 67);
  meter(0, her, game.goal);
  meter(1, you, cutin == COOL && cutin_time < reaction_at() ? before_card.maximum : game.maximum);
  hud(STICKER, 308, 162, 20, 20);
  int trigger = game.phase == TOAST ? before_trigger : game.trigger;
  snprintf(tmp, sizeof tmp, "%d / 3", trigger >= 3 ? 3 : trigger);
  lettering(tmp, 355, 160, 20, 34, false, 10);
  if(game.phase == RESULT && (!player_won() || elapsed < .7f)) {
    number(game.hers, 273, 104, 36, 39);
    number(game.gain, 378, 197, 36, 40);
  }
  C2D_ViewReset();
  if(cutin == EMPTY) {
    flipbook(rule_data[game.rule].flip, cutin_time - RULE_FLASH, 65, -13, 270, 270);
    if(proposal && cutin_time < RULE_RECOVER)
      power_caption(proposal->text);
    return;
  }
  if(cutin >= 0) {
    float t = cutin_time - reaction_at();
    if(t < 0) {
      if(cutin_time * 12 < skills[cutin].count)
        motion(1, skills[cutin], cutin_time, false, 0, 7.5f, 400, 225);
      C2D_DrawImageAt(C2D_SpriteSheetGetImage(skill_frame, 0), 0, 7.5f, 0, NULL, 1, 1);
    } else {
      if(cutin == BELL)
        flipbook(&fx_CONFUSE, fmodf(t, fx_CONFUSE.count / (float)fx_CONFUSE.fps), 82, 5, 220, 220);
      power_caption(trick_data[cutin].reaction[power_rank].text);
    }
    return;
  }
  if(game.rule) {
    hud(DARK, 1, 55, 106, 26);
    lettering(rule_name[game.rule], 54, 57, 20, 98, false, 40);
  }
  if(!game.drawn && (game.phase == OFFER || game.phase == RULE)) {
    hud(MONEY, -15, 105, 103, 26);
    number(game.progress.coins, 34, 106, 22, 56);
    int round = playable_round(game.progress);
    snprintf(tmp, sizeof tmp, "Level %d    Round %d", round < 12 ? round / 3 + 1 : 5,
      round < 12 ? round % 3 + 1 : round - 11);
    sprite(BANNER, 292, 49, 104, 17);
    line(tmp, 344, 50, .37f, 96, INK);
    snprintf(tmp, sizeof tmp, "TURN  %d", game.turn);
    lettering(tmp, 344, 68, 17, 78, false, 20);
  }
  if(player_won()) {
    if(game.progress.round != 1) {
      hud(MONEY, -9, 101, 119, 32);
      number(game.progress.coins, 44, 105, 24, 64);
    }
    if(win_page == 2) {
      float fade = fminf(1, fminf((elapsed - 8.1f) / .8f, (10.15f - elapsed) / .8f));
      if(fade > 0)
        rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(255 * fade)));
    }
    loss_caption();
    return;
  }
  if(game.phase == TOAST)
    toast_hands();
  if(game.drawn) {
    float remaining = DRAW_LENGTH + DRAW_STAGGER * (game.drawn - 1) - elapsed;
    float dim = fminf(1, fminf(elapsed / .24f, remaining / .28f));
    rect(0, 0, 400, 240, C2D_Color32(0, 0, 0, (int)(160 * dim)));
    return;
  }
  if(game.phase == DISCARD)
    return;
  const char *msg = offer_line[0];
  if(game.phase == OFFER)
    msg = offer_line[game.line];
  else if(game.phase == RULE) {
    if(proposal)
      power_caption(proposal->text);
    return;
  } else if(picking() || game.phase == INSPECT)
    msg = pick_line[game.line];
  else if(game.phase == TOAST)
    msg = toast_line[game.line];
  else if(game.phase >= RESULT)
    msg = femme_strong() ? high_line[game.line] : low_line[game.line % 4];
  dialogue(msg);
}

void battle_top(void) {
  bool at_bar = !battle_room() && !battle_comic() && cutin != KISS;
  wave_level = at_bar ? tavern_level() : -1;
  draw_battle_top();
  wave_level = -1;
}

static void table(void) {
  sprite(TABLE, 0, 0, 320, 240);
  sprite(MAT, 6, 5 + shot_offset(), 308, 110);
}

static void shots(void) {
  int y = shot_offset();
  if(picking())
    hud(DARK, 58, y + 115, 204, 21);
  for(int i = 0; i < 3; i++) {
    int x = 66 + 94 * i;
    const Showdown *view = cutin >= 0 && cutin < EMPTY && cutin_time < reaction_at() ? &before_card : &game;
    bool seen = view->revealed & (1 << i);
    bool show = seen && (game.phase != TOAST || elapsed > DRINK_AT);
    float shift =
      game.phase == PICK && shuffled && elapsed < 1 ? (1 - i) * 94 * (1 - cosf(elapsed * 6.283185f)) : 0;
    int center = x + (int)shift;
    bool lifted = game.phase == TOAST && (game.owner[i] == 1 || (game.owner[i] == 2 && elapsed > .7f));
    if(game.owner[i] != 3 && !lifted) {
      if(cursor == i && picking())
        hud(SELECTED1 + (int)fminf(8, focus_time * 24), center - 24, y + 31, 48, 69);
      else
        hud(CUP0 + (int)(elapsed * 8) % 4, center - 16, y + 43, 32, 45);
    }
    if(show) {
      number(view->value[i], x, y + 13, 26, 50);
      lettering(drink_name[view->glass[i]], x, y + 88, 16, 88, false, 30);
    } else if(!lifted && game.owner[i] != 3)
      lettering("?", center, y + 13, 27, 30, true, 1);
    if(game.phase == RESULT || game.phase == TOAST) {
      const char *owners[] = {"LEFT", "YOU", "FEMME", "BROKEN"};
      lettering(owners[game.owner[i]], x, y + 116, 18, 84, false, 8);
    }
  }
}

static void hand(void) {
  for(int i = 0; i < game.count; i++) {
    Rect r = card_rect(i);
    int card = game.hand[i], x = r.x + r.w / 2, w = r.w > 52 ? 48 : r.w - 4, h = w * 170 / 96;
    int y = r.y + (r.h - h) / 2;
    if(card == EMPTY)
      continue;
    bool hidden = game.rule == BLIND;
    if(cursor == i + 3)
      rect(x - w / 2 - 2, y - 2, w + 4, h + 4, PINK);
    if(!hidden)
      sprite(CARD0 + card, x - w / 2, y, w, h);
    else {
      rect(x - w / 2, y, w, h, INK);
      line("?", x, r.y + 26, .8f, 30, WHITE);
    }
    if(game.committed || game.phase != PICK || (game.blocked & (1 << i)) ||
      game.player < required(&game, card))
      rect(x - w / 2, y, w, h, 0x90000000);
  }
}

static float ease_draw(float t) {
  t = fminf(1, fmaxf(0, t));
  return t * t * (3 - 2 * t);
}

static void draw_cards(void) {
  float end = elapsed - DRAW_STAGGER * (game.drawn - 1);
  float enter = ease_draw(elapsed / .21f), leave = ease_draw((end - 1.96f) / .21f);
  float dip = ease_draw((end - 1.07f) / .24f) - ease_draw((end - 1.31f) / .29f);
  float spacing = fminf(52, 280.f / game.count);
  float width = fminf(48, spacing + 6);
  float base = 192 + 82 * (1 - enter + leave) + 65 * dip;
  for(int i = game.count - 1; i >= 0; i--) {
    int j = i - game.count + game.drawn;
    float t = elapsed - DRAW_STAGGER * j;
    float offset = i - (game.count - 1) * .5f;
    float slide = j < 0 ? 1 : ease_draw((t - 1.02f) / .32f);
    float x = 160 + (j - (game.drawn - 1) * .5f) * 56;
    x += (160 + offset * spacing - x) * slide;
    float y = 112 + (base + fabsf(offset) * 2 - 112) * slide;
    if(j >= 0 && t < .59f) {
      float h = 44 * ease_draw(t / .15f) * (1 - ease_draw((t - .48f) / .11f));
      if(h > 0)
        hud(CUP0 + (int)(t * 12) % 4, x - 16, y - h / 2, 32, h);
      continue;
    }
    float w = 48 + (width - 48) * slide;
    float h = w * 170 / 96 * (j < 0 ? 1 : ease_draw((t - .59f) / .13f));
    C3D_Mtx saved;
    C2D_ViewSave(&saved);
    C2D_ViewTranslate(x, y);
    C2D_ViewRotate(offset * .048f * slide);
    sprite(CARD0 + game.hand[i], -w / 2, -h / 2, w, h);
    C2D_ViewRestore(&saved);
  }
}

static void hammer(void) {
  int target = game.owner[0] == 3 ? 0 : game.owner[1] == 3 ? 1 : 2;
  float impact = cutin_time - 2.0f;
  for(int i = 0; i < 3; i++) {
    int x = 66 + 94 * i;
    if(i != target || impact < 0)
      hud(CUP0 + (int)(cutin_time * 8) % 4, x - 16, 40, 32, 45);
    else
      flipbook(&fx_HAMMER, impact, x - 53, 7, 106, 106);
  }
}

static void power_description(const char *msg, int y) {
  char rows[5][64];
  int n = wrap_text(msg, rows, 46, 5);
  for(int i = 0; i < n; i++)
    ui_text(rows[i], 160, y + i * 16, 15, 288, WHITE);
}

void battle_bottom(void) {
  char tmp[96];
  if(story >= 0) {
    story_bottom();
    return;
  }
  if(game.phase == CHAT) {
    sprite(TABLE, 0, 0, 320, 240);
    if(bar_step == BAR_GLASS) {
      sprite(MAT, 6, 40, 308, 116);
      hud(CUP0 + (int)(elapsed * 8) % 4, 128, 60, 64, 90);
      number(1, 160, 29, 30, 40);
      lettering("Choose", 160, 173, 23, 210, false, 32);
    } else {
      hud(NEXT, 150, 197, 20, 10);
    }
    return;
  }
  if(game.phase == INVITE) {
    sprite(TABLE, 0, 0, 320, 240);
    hud(PANEL, 7, 9, 306, 222);
    for(int i = 0; i < option_count(); i++) {
      Rect r = option_bounds(i);
      hud((cursor == i ? CHOICE1_0 : CHOICE0_0) + i, r.x, r.y, r.w, r.h);
    }
    if(game.progress.bonus) {
      hud(CUP0, 135, 193, 20, 29);
      lettering("+1", 172, 196, 22, 32, true, 2);
    }
    return;
  }
  if(cutin >= 0 && cutin < EMPTY && !game.drawn) {
    table();
    if(cutin == BREAK)
      hammer();
    else if(cutin != KISS) {
      shots();
      float t = cutin_time - reaction_at();
      int x = 66 + 94 * power_target;
      if(cutin == CHECK)
        flipbook(&fx_FIRE, t, x - 48, 4, 96, 108);
      if(cutin == BLESS)
        flipbook(&fx_THUNDER, t, x - 48, 4, 96, 108);
      if(cutin == FLIP)
        flipbook(&fx_SMOKE, t, x - 56, 17, 112, 84);
    }
    lettering(card_name[cutin], 160, 116, 20, 196, false, 40);
    return;
  }
  if(game.drawn) {
    sprite(TABLE, 0, 0, 320, 240);
    rect(0, 0, 320, 240, 0xa8000000);
    C2D_DrawImageAt(C2D_SpriteSheetGetImage(skill_frame, 0), 0, 0, 0, NULL, 320.f / 400, 240.f / 225);
    draw_cards();
    return;
  }
  if(cutin >= 0) {
    table();
    return;
  }
  table();
  if(player_won() && win_page < 8) {
    if(game.progress.round != 1 && elapsed >= RECOVERY_AT - .5f) {
      rect(0, 0, 320, 240, 0xff000000);
      return;
    }
    shots();
    hud(NEXT, 150, 209, 20, 10);
    return;
  }
  switch(game.phase) {
  case INVITE:
    break;
  case CHAT:
    line("One Drink, One Chat", 160, 23, .64f, 300, PINK);
    line("Both start the next round at +1.", 160, 61, .48f, 300, WHITE);
    button(0, "Continue");
    break;
  case RULE:
  case OFFER:
    if(game.phase == RULE) {
      if(proposal == &first_rule)
        break;
      hud(PANEL, 5, 4, 310, 130);
      ui_text("Rule Change", 160, 10, 16, 180, WHITE);
      hud(FOCUS, 54, 25, 212, 30);
      lettering(rule_name[game.rule], 160, 29, 21, 186, false, 40);
      power_description(rule_data[game.rule].description, 55);
    } else {
      hud(PANEL, 47, 24, 226, 78);
      lettering("Challenge Bonus", 160, 28, 21, 174, false, 20);
      snprintf(tmp, sizeof tmp, "Base Score: %d     Type Bonus: x%d.%d", game.base, game.type_bonus / 2,
        game.type_bonus % 2 ? 5 : 0);
      lettering(tmp, 160, 51, 17, 206, false, 60);
      snprintf(tmp, sizeof tmp, "House Special: %d", game.house);
      lettering(tmp, 117, 74, 18, 113, false, 30);
      sprite(COIN, 184, 72, 21, 21);
      number(game.award * (game.progress.miser ? 2 : 1), 229, 69, 26, 39);
    }
    choice_hands();
    button(0, game.phase == RULE ? "Accept" : "Lock In");
    snprintf(tmp, sizeof tmp, "Change  -%d", change_price(&game));
    button(1, tmp);
    break;
  case DISCARD:
    rect(0, 0, 320, 218, SHADE);
    snprintf(tmp, sizeof tmp, "Hand %d / %d   -   Choose a card to discard", game.count, game.limit);
    lettering(tmp, 160, 4, 22, 300, false, 60);
    for(int i = 0; i < game.count; i++) {
      Rect r = option_bounds(i);
      int x = r.x + r.w / 2;
      if(cursor == i)
        rect(r.x, r.y, r.w, 89, PINK);
      sprite(CARD0 + game.hand[i], x - 19, r.y + 2, 38, 68);
      line(card_name[game.hand[i]], x, r.y + 70, .4f, r.w - 3, WHITE);
    }
    break;
  case PICK:
  case SECOND:
  case TARGET:
    shots();
    hand();
    if(game.phase == TARGET)
      snprintf(tmp, sizeof tmp, "%s: choose a glass", card_name[game.hand[game.slot]]);
    else
      snprintf(tmp, sizeof tmp, "%s",
        game.phase == SECOND ? "Pick a Second Shot"
          : game.double_fist ? "Pick Two Shots"
          : "Pick a Shot");
    if(game.notice)
      ui_text(game.notice, 160, 116 + shot_offset(), 18, 198, PINK);
    else
      lettering(tmp, 160, 116 + shot_offset(), 19, 196, false, 60);
    break;
  case INSPECT: {
    int card = game.hand[game.slot];
    bool hidden = game.rule == BLIND;
    hud(PANEL, 6, 6, 308, 148);
    if(!hidden)
      sprite(CARD0 + card, 30, 12, 35, 62);
    hud(OBI, 85, 19, 215, 23);
    line(hidden ? "Blind Shuffle" : card_name[card], 191, 21, .48f, 202, INK);
    snprintf(
      tmp, sizeof tmp, "Lv. %d    Required intoxication: %d", trick_rank(&game, card), required(&game, card));
    line(tmp, 191, 56, .43f, 210, WHITE);
    power_description(
      hidden ? "Use a face-down card?" : trick_data[card].description[trick_rank(&game, card) - 1], 77);
    button(0, game.rule == TAX ? "Use  -2" : "Use Card");
    button(1, "Back");
    break;
  }
  case TOAST:
  case RESULT:
    shots();
    break;
  case REWARD:
    break;
  case FINISHED:
    break;
  }
  if(save_failed || (game.notice && !picking()))
    ui_text(save_failed ? "SD save failed" : game.notice, 160, 136, 18, 280, PINK);
}
