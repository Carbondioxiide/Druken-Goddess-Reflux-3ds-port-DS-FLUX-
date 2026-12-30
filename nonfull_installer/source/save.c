#include "save.h"
#include "soul_data.h"
#include <stdio.h>
#include <sys/stat.h>

#define SAVE_DIR "sdmc:/3ds"
#define SAVE_PATH SAVE_DIR "/drunkengoddess-menu.sav"
#define CLEAR_CARRY SAVE_PATH ".fresh"

static bool read_souls(FILE *file, Save *save) {
  Progress *p = &save->progress;
  unsigned long long owned, active;
  if(fscanf(file, "%llx %llx", &owned, &active) != 2 || owned >> SOUL_COUNT || active >> (COMMON_WRATH05 + 1))
    return false;
  p->collected = owned;
  p->active = active;
  int placed = 0;
  for(size_t i = 0; i < sizeof p->spots; i++) {
    unsigned id;
    if(fscanf(file, "%u", &id) != 1 || id >= SOUL_COUNT)
      return false;
    p->spots[i] = id;
    placed += id != NO_SOUL;
  }
  return save->version == 4 ? placed == p->pending : placed <= p->pending;
}

static bool read_save(FILE *file, Save *save) {
  Progress *p = &save->progress;
  int fields = fscanf(file, "DGR%d %d %d %d %d %d %d %d %d", &save->version, &p->round, &p->xp, &p->coins,
    &p->souls, &p->chats, &p->bonus, &p->pending, &p->miser);
  if(save->version < 1 || save->version > 4 || fields != (save->version == 1 ? 7 : 9))
    return false;
  if((unsigned)p->pending > 112 || (unsigned)p->miser > 1 || (unsigned)p->round > 110 ||
    (unsigned)p->xp > 999999 || (unsigned)p->coins > 999999 || (unsigned)p->souls > 1023 ||
    (unsigned)p->chats > 999999 || (unsigned)p->bonus > 1)
    return false;
  save->rule_seen = p->round > 0;
  if(save->version < 3)
    return true;
  if(!read_souls(file, save))
    return false;
  int transition = 0, seen = save->rule_seen;
  fields = fscanf(file, "%d %d %d", &p->losses, &p->return_line, &transition);
  if(fields == 1 || fields == 0 || (unsigned)p->losses > 3 || (unsigned)p->return_line > 3 ||
    (unsigned)transition > 1)
    return false;
  save->level_two_pending = transition;
  if(save->version == 3)
    return true;
  if(fields != 3 || fscanf(file, "%d", &p->hard) != 1 || (unsigned)p->hard > 1)
    return false;
  if(fscanf(file, "%d", &seen) == 1 && (unsigned)seen > 1)
    return false;
  save->rule_seen = seen;
  return true;
}

bool load_save(Save *save) {
  FILE *file = fopen(SAVE_PATH, "rb");
  if(!file)
    file = fopen(SAVE_PATH ".bak", "rb");
  if(!file)
    return false;
  Save data = {0};
  bool valid = read_save(file, &data);
  fclose(file);
  if(valid)
    *save = data;
  return valid;
}

Progress load_carryover(void) {
  Save save;
  struct stat marker;
  if(stat(CLEAR_CARRY, &marker) == 0 || !load_save(&save))
    return (Progress){.coins = 100};
  return save.progress;
}

bool reset_carryover(void) {
  mkdir(SAVE_DIR, 0777);
  FILE *file = fopen(CLEAR_CARRY, "wb");
  return file && fclose(file) == 0;
}

bool store_save(const Progress *p, bool level_two_pending, bool rule_seen, bool new_game) {
  mkdir(SAVE_DIR, 0777);
  FILE *file = fopen(SAVE_PATH ".tmp", "wb");
  if(!file)
    return false;
  int n =
    fprintf(file, "DGR4 %d %d %d %d %d %d %d %d %llx %llx", p->round, p->xp, p->coins, p->souls, p->chats,
      p->bonus, p->pending, p->miser, (unsigned long long)p->collected, (unsigned long long)p->active);
  for(size_t i = 0; i < sizeof p->spots && n > 0; i++)
    n = fprintf(file, " %u", (unsigned)p->spots[i]);
  if(n > 0)
    n = fprintf(file, " %d %d %d %d %d\n", p->losses, p->return_line, level_two_pending, p->hard, rule_seen);
  if(fclose(file) || n <= 0)
    return false;
  remove(SAVE_PATH ".bak");
  rename(SAVE_PATH, SAVE_PATH ".bak");
  if(rename(SAVE_PATH ".tmp", SAVE_PATH))
    return false;
  if(new_game)
    remove(CLEAR_CARRY);
  return true;
}
