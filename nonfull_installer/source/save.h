#pragma once
#include "showdown.h"

typedef struct {
  Progress progress;
  int version;
  bool level_two_pending;
  bool rule_seen;
} Save;

bool load_save(Save *save);
bool store_save(const Progress *progress, bool level_two_pending, bool rule_seen, bool new_game);
Progress load_carryover(void);
bool reset_carryover(void);
