#include "showdown.h"
#include "battle_data.h"
#include "soul_data.h"
#include "search_data.h"
#include "rule_costs.h"
#include <stdlib.h>
#include <string.h>

static int max(int a, int b) {
  return a > b ? a : b;
}

static int min(int a, int b) {
  return a < b ? a : b;
}

PlayerStatus player_status(Progress p) {
  int level = 1;
  int needed = 0;
  while(level < 20) {
    int cost = p.hard ? XPToThisLevelHard[level] : level_cost[level - 1];
    if(p.xp < cost) {
      needed = cost;
      break;
    }
    p.xp -= cost;
    ++level;
  }
  int i = level - 1;
  return (PlayerStatus){level, needed ? p.xp : 0, needed, capacity[i], LP[i], initial_hand[i], hand_limit[i]};
}

int player_level(Progress p) {
  return player_status(p).level;
}

Progress new_run(Progress previous, int hard) {
  Progress p = {.coins = previous.coins, .xp = previous.xp, .hard = hard};
  if(previous.hard != hard) {
    PlayerStatus old = player_status(previous);
    p.xp = 0;
    for(int i = 1; i < old.level; i++)
      p.xp += hard ? XPToThisLevelHard[i] : level_cost[i - 1];
    if(old.needed) {
      int cost = player_status(p).needed;
      p.xp += min(cost - 1, (old.earned * cost + old.needed / 2) / old.needed);
    }
  }
  return p;
}

int multiplier(const Showdown *s) {
  return s->rule == DOUBLE ? 2 : s->rule == TRIPLE ? 3 : 1;
}

#define BIT(id) (UINT64_C(1) << (id))
static const int first_rank[] = {UNIQUE_PRIDE01, UNIQUE_SLOTH01, UNIQUE_LUST01, UNIQUE_WRATH01,
  UNIQUE_GREED01, UNIQUE_ENVY01, UNIQUE_GLUTTONY01};

int trick_rank(const Showdown *s, int card) {
  static const int family[] = {-1, -1, -1, 4, 1, 3, 6, 0, 2, 5};
  int first = family[card] < 0 ? UNIQUE_DAREKA01 : first_rank[family[card]] + 1;
  int rank = 1;
  while(rank < 4 && (s->progress.collected & BIT(first + rank - 1)) && s->player >= 3 * rank)
    ++rank;
  return rank;
}

int change_price(const Showdown *s) {
  if(s->free_changes)
    return 0;
  int level = min(4, playable_round(s->progress) / 3);
  return s->phase == RULE ? rule_pool[level][s->rule].cost : 10 * multiplier(s);
}

int required(const Showdown *s, int card) {
  static const int cost[] = {0, 0, 3, 0, 0, 0, 0, 0, 2, 0};
  return max(
    0, cost[card] + (s->rule == FOG ? 20 : 0) - (s->progress.active & BIT(COMMON_BLESSED01) ? 3 : 0));
}

static void shuffle(int *values, int n) {
  for(int i = n - 1; i > 0; --i) {
    int j = rand() % (i + 1);
    int var1 = values[i];
    values[i] = values[j];
    values[j] = var1;
  }
}

int max_drink(Progress p) {
  int ice = p.collected & BIT(UNIQUE_ICE03) ? 12
    : p.collected & BIT(UNIQUE_ICE02)       ? 8
    : p.collected & BIT(UNIQUE_ICE01)       ? 5
    : 0;
  return player_status(p).alcohol + 5 * (p.souls >> 7) + ice + (p.active & BIT(COMMON_DRUNKARD01) ? 6 : 0);
}

static int changes(Progress p) {
  return !!(p.active & BIT(COMMON_REJECTION01)) + !!(p.collected & BIT(UNIQUE_ICE01));
}

int playable_round(Progress p) {
  if(p.round == 3 && !(p.collected & BIT(SPECIAL_SILVER01)))
    return 2;
  if(p.round == 6 && !(p.collected & BIT(SPECIAL_GOLD01)))
    return 5;
  return p.round;
}

void invite(Showdown *s, Progress p) {
  *s = (Showdown){.progress = p,
    .phase = INVITE,
    .turn = 1,
    .limit = player_status(p).limit + !!(p.collected & BIT(SPECIAL_SILVER01)) +
      !!(p.collected & BIT(SPECIAL_GOLD01)),
    .maximum = max_drink(p),
    .free_changes = changes(p),
    .goal = targets[playable_round(p)] * (p.hard ? 3 : 2) / 2,
    .player = p.bonus,
    .femme = p.bonus,
    .first = -1,
    .slot = -1};
}

void visit_soul(Showdown *s, Progress p, int spot) {
  invite(s, p);
  s->phase = REWARD;
  s->spot = spot;
}

static const int ordinary_spots[] = {0, 3, 4, 5};
enum { ORDINARY_COUNT = sizeof ordinary_spots / sizeof ordinary_spots[0] };

void relocate_souls(Progress *p) {
  for(int old = 1; old <= 2; old++) {
    if(!p->spots[old])
      continue;
    int i = 0;
    while(i < ORDINARY_COUNT && p->spots[ordinary_spots[i]])
      ++i;
    if(i < ORDINARY_COUNT)
      p->spots[ordinary_spots[i]] = p->spots[old];
    else
      --p->pending;
    p->spots[old] = 0;
  }
}

static void assign_souls(Progress *p) {
  int placed = 0;
  uint64_t excluded = p->active;
  for(int i = 0; i < 8; i++)
    if(p->spots[i]) {
      excluded |= BIT(p->spots[i]);
      placed++;
    }
  int level = min(5, 1 + max(0, p->round - 1) / 3);
  int unlocked = __builtin_popcount((unsigned)p->souls & 127);
  while(placed < p->pending) {
    int candidates[ORDINARY_COUNT], n = 0;
    for(int i = 0; i < ORDINARY_COUNT; i++) {
      int spot = ordinary_spots[i];
      if(!p->spots[spot])
        candidates[n++] = spot;
    }
    if(!n)
      break;
    int selected = 0, total = 0;
    for(int id = 1; id < SOUL_COUNT; id++) {
      if(id == SPECIAL_GOLD01 || id == SPECIAL_SILVER01 || (id >= UNIQUE_ICE01 && id <= UNIQUE_ICE03))
        continue;
      if(excluded & BIT(id) || (id > COMMON_WRATH05 && (p->collected & BIT(id))))
        continue;
      int req = soul_data[id].needs;
      if(level < soul_data[id].level || (req && !(p->collected & BIT(req))))
        continue;
      if(id == UNIQUE_ENVY01 && unlocked < 4)
        continue;
      if(soul_data[id].drink == 2 && !(p->collected & BIT(UNIQUE_LUST01)))
        continue;
      if(soul_data[id].art == 11) {
        bool duplicate = false;
        for(int j = 0; j < 6; j++)
          if(soul_data[p->spots[j]].art == 11)
            duplicate = true;
        if(duplicate)
          continue;
      }
      int weight = id <= COMMON_WRATH05 ? 10 : soul_data[id].weight;
      total += weight;
      if(rand() % total < weight)
        selected = id;
    }
    if(!selected)
      break;
    p->spots[candidates[rand() % n]] = selected;
    excluded |= BIT(selected);
    placed++;
  }
  p->pending = placed;
}

static int search_slots(Progress p) {
  return min(ORDINARY_COUNT, SoulCapacity[player_level(p) - 1]);
}

void debug_refresh_souls(Progress *p) {
  for(int i = 0; i < ORDINARY_COUNT; i++)
    p->spots[ordinary_spots[i]] = 0;
  p->pending = search_slots(*p) + !!p->spots[6] + !!p->spots[7];
  assign_souls(p);
}

void migrate_search(Progress *p) {
  if(!p->pending || p->spots[7])
    return;
  p->pending = search_slots(*p) + !!p->spots[6];
  assign_souls(p);
}

void restore_souls(Progress *p) {
  const int virtues[] = {UNIQUE_CHARITY01, UNIQUE_HOPE01, UNIQUE_FAITH01, UNIQUE_PRUDENCE01, UNIQUE_JUSTICE01,
    UNIQUE_COURAGE01, UNIQUE_ORDER01};
  for(int i = 0; i < 7; i++) {
    if(p->souls & (1 << i))
      p->collected |= BIT(first_rank[i]);
    if(i < (p->souls >> 7))
      p->collected |= BIT(virtues[i]);
  }
  if(p->miser)
    p->active |= BIT(COMMON_MISER01);
  assign_souls(p);
}

static void drop_souls(Progress *p, int outcome) {
  p->active = 0;
  p->miser = 0;
  memset(p->spots, 0, sizeof p->spots);
  p->pending = 0;
  if(outcome == WON) {
    int round = playable_round(*p);
    if(round == p->round && round < 110)
      ++p->round;
    p->pending = search_slots(*p);
    if(round == 2 || round == 5) {
      p->spots[6] = round == 2 ? SPECIAL_SILVER01 : SPECIAL_GOLD01;
      ++p->pending;
    }
  } else if(outcome == LOST) {
    for(int id = UNIQUE_ICE01; id <= UNIQUE_ICE03; id++)
      if(!(p->collected & BIT(id))) {
        p->spots[7] = id;
        p->pending = min(111, p->pending + 1);
        break;
      }
  }
  assign_souls(p);
}

static void offer(Showdown *s) {
  int specials[14], count = 0;
  for(int i = 0; i < 7; ++i)
    if(s->progress.souls & (1 << i))
      specials[count++] = i + 4;
  for(int id = 1; id <= COMMON_WRATH05; id++)
    if((s->progress.active & BIT(id)) && soul_data[id].drink >= 0)
      specials[count++] = 4 + soul_data[id].drink;
  int strong = s->rule == STRONG || s->rule == ARMAGEDDON ? 3 : 1;
  int weak = s->rule == WATER || s->rule == ARMAGEDDON ? 2 : 0;
  if(s->rule == SUDDEN) {
    weak = 1;
    strong = 3;
  }
  s->bottles[0] = weak;
  s->bottles[1] = strong;
  s->bottles[2] = rand() % 2 ? weak : strong;
  if(s->rule == ASTA)
    s->bottles[2] = 11;
  else if(count && s->rule != SUDDEN && s->rule != ARMAGEDDON && rand() % 4 < (s->rule == SPECIAL ? 2 : 1))
    s->bottles[2] = specials[rand() % count];
  shuffle(s->bottles, 3);
  s->base = s->house = 0;
  int abv[3];
  for(int i = 0; i < 3; ++i) {
    int id = s->bottles[i];
    abv[i] = id == 11 ? s->asta : strength[id];
    s->base += abv[i];
    if(id >= 2)
      s->house += 5;
  }
  int pairs = (abv[0] == abv[1]) + (abv[1] == abv[2]) + (abv[0] == abv[2]);
  s->type_bonus = pairs == 3 ? 4 : pairs ? 3 : 2;
  s->award = max(0, (s->base + s->house) * s->type_bonus / 2) * multiplier(s);
  s->phase = OFFER;
  s->line = rand() % 5;
}

static void suggest(Showdown *s) {
  int level = min(4, playable_round(s->progress) / 3);
  int old = s->rule, total = 0;
  for(int id = 1; id <= TAX; id++) {
    int weight = rule_pool[level][id].weight;
    if(!weight || id == old || (id == SPECIAL && !(s->progress.souls & 127)))
      continue;
    if(id == ASTA && s->femme * 2 < s->goal)
      continue;
    if(id == LAST_CALL && s->femme * 2 >= s->goal)
      weight *= 2;
    total += weight;
    if(rand() % total < weight)
      s->rule = id;
  }
  s->phase = RULE;
}

static void deal(Showdown *s) {
  s->revealed = s->blocked = 0;
  s->double_fist = s->bell = s->kiss = s->committed = false;
  s->slot = s->first = -1;
  for(int i = 0; i < 3; ++i) {
    s->owner[i] = 0;
    s->glass[i] = s->bottles[i];
  }
  shuffle(s->glass, 3);
  for(int i = 0; i < 3; ++i)
    s->value[i] = (s->glass[i] == 11 ? s->asta : strength[s->glass[i]]) * multiplier(s);
  if(s->rule == BLIND)
    shuffle(s->hand, s->count);
  if(s->count && s->rule == BLOCK)
    s->blocked = 1 << (rand() % s->count);
  if(s->count && s->rule == LIMIT) {
    int allowed = s->hand[rand() % s->count];
    for(int i = 0; i < s->count; i++)
      if(s->hand[i] != allowed)
        s->blocked |= 1 << i;
  }
  if(s->rule == HANGOVER) {
    if(s->count)
      s->hand[rand() % s->count] = EMPTY;
    s->buzz = 2;
  }
  s->phase = PICK;
  s->line = s->turn == 1 ? 0 : 1 + rand() % 5;
}

static int normal_card(int drink) {
  const int *w = draw_weight + drink * 3;
  int roll = rand() % (w[0] + w[1] + w[2]);
  return roll < w[0] ? CHECK : roll < w[0] + w[1] ? TWO : COOL;
}

static void after_draw(Showdown *s) {
  if(s->count > s->limit) {
    s->phase = DISCARD;
    return;
  }
  s->rule = NORMAL;
  if(s->trigger >= 3) {
    s->trigger %= 3;
    suggest(s);
  } else
    offer(s);
}

static void next_turn(Showdown *s) {
  ++s->turn;
  s->free_changes = changes(s->progress);
  int kept = 0;
  if(!s->kiss)
    for(int i = 0; i < s->count; i++)
      if(s->hand[i] != EMPTY)
        s->hand[kept++] = s->hand[i];
  s->count = kept;
  if(!s->kiss)
    for(int i = 0; i < 3; i++)
      if(s->owner[i] == 1) {
        int drink = s->glass[i];
        s->hand[s->count++] = normal_card(drink);
        if(special_card[drink] != EMPTY)
          s->hand[s->count++] = special_card[drink];
      }
  for(int i = 0; i < s->extra_checks; i++)
    s->hand[s->count++] = CHECK;
  s->extra_checks = 0;
  s->drawn = s->count - kept;
  after_draw(s);
}

static void toast(Showdown *s, int pick) {
  if(pick >= 0)
    s->owner[pick] = 1;
  int available[3], n = 0;
  for(int i = 0; i < 3; ++i)
    if(!s->owner[i])
      available[n++] = i;
  if(pick < 0) {
    int j = rand() % 2;
    s->owner[available[j]] = 1;
    s->owner[available[1 - j]] = 2;
  } else if(s->bell) {
    for(int i = 0; i < n; ++i)
      s->owner[available[i]] = 2;
  } else
    s->owner[available[rand() % n]] = 2;
  s->gain = s->hers = 0;
  for(int i = 0; i < 3; ++i) {
    if(s->owner[i] == 1) {
      ++s->drinks;
      int amount = s->value[i];
      if(amount > 0)
        amount = max(0, amount - s->liver + (s->buzz > 0));
      s->gain += amount;
    } else if(s->owner[i] == 2) {
      s->hers += s->value[i];
      s->trigger += multiplier(s);
    }
  }
  if(s->double_fist && s->gain > 0 && rand() % 100 < (int[]){0, 0, 10, 25, 50}[trick_rank(s, TWO)])
    s->gain /= 2;
  if(s->rule == PUNISH && s->gain <= s->hers)
    s->maximum = max(1, s->maximum - 10);
  if(s->rule == DECREE)
    s->hers = -s->hers;
  if(s->kiss && s->gain > 0) {
    s->hers += s->gain;
    s->gain = 0;
  }
  if(s->buzz)
    --s->buzz;
  if(s->liver_turns && !--s->liver_turns)
    s->liver = 0;
  s->revealed = 7;
  s->line = rand() % 5;
  s->phase = TOAST;
}

static void resolve(Showdown *s) {
  s->xp += max(0, s->gain);
  s->player = max(0, s->player + s->gain);
  s->femme = max(0, s->femme + s->hers);
  if(s->rule == LAST_CALL && s->femme >= s->goal && s->femme < s->goal + 10)
    s->femme = max(0, s->goal - 6);
  bool you = s->player >= s->maximum, her = s->femme >= s->goal;
  s->outcome = you && her ? DRAW : you ? LOST : her ? WON : PLAYING;
  if(s->outcome == WON)
    s->award += 10 + max(0, s->femme - s->goal);
  if(s->outcome == LOST)
    s->award /= 2;
  if(s->progress.miser)
    s->award *= 2;
  s->progress.coins = min(999999, s->progress.coins + s->award);
  s->phase = RESULT;
  if(s->outcome != PLAYING) {
    s->progress.xp = min(999999, s->progress.xp + s->xp);
    drop_souls(&s->progress, s->outcome);
    s->progress.bonus = 0;
  }
}

static void play_card(Showdown *s) {
  int card = s->hand[s->slot];
  if(card == CHECK && s->revealed == 7) {
    s->notice = "All glasses are visible.";
    return;
  }
  if(card == DOPING && !s->drinks) {
    s->notice = "Drink at least one shot first.";
    return;
  }
  if(s->blocked & (1 << s->slot)) {
    s->notice = "Femme blocked this card.";
    return;
  }
  if(s->player < required(s, card)) {
    s->notice = "Not enough intoxication.";
    return;
  }
  if(s->rule == TAX && s->progress.coins < 2) {
    s->notice = "You need 2 coins.";
    return;
  }
  if(card == CHECK || card == BLESS || card == FLIP || card == BREAK) {
    s->phase = TARGET;
    return;
  }
  if(s->rule == TAX)
    s->progress.coins -= 2;
  s->hand[s->slot] = EMPTY;
  s->phase = PICK;
  switch(card) {
  case TWO:
    s->double_fist = s->committed = true;
    break;
  case COOL:
    s->maximum = max(1, s->maximum - max(1, 4 - trick_rank(s, COOL)));
    s->player = max(0, s->player - (trick_rank(s, COOL) == 4 ? 10 : 8));
    break;
  case BELL:
    s->committed = true;
    s->bell = rand() % 100 < (int[]){0, 50, 70, 90, 100}[trick_rank(s, BELL)];
    s->notice = s->bell ? "Femme will take two shots!" : "The bell failed. Pick one shot.";
    break;
  case DOPING:
    s->liver += s->drinks * trick_rank(s, DOPING);
    s->liver_turns = 2;
    s->notice = "Demon's Liver activated.";
    break;
  case KISS:
    s->extra_checks = trick_rank(s, KISS) - 1;
    s->kiss = s->committed = true;
    break;
  case RESET:
    for(int j = 0; j < s->count; j++)
      if(s->hand[j] != EMPTY)
        s->hand[j] = normal_card(0);
    if(rand() % 100 < (int[]){0, 0, 25, 50, 100}[trick_rank(s, RESET)])
      s->hand[s->slot] = CHECK;
    break;
  }
}

void choose(Showdown *s, int action) {
  s->notice = NULL;
  switch(s->phase) {
  case INVITE:
    if(action == 1) {
      s->phase = CHAT;
      s->chat = 0;
    } else {
      s->count = player_status(s->progress).starting + !!(s->progress.active & BIT(COMMON_BLESSED01));
      for(int i = 0; i < s->count; i++)
        s->hand[i] = i == 1 ? COOL : CHECK;
      s->drawn = s->count;
      after_draw(s);
    }
    break;
  case CHAT:
    break;
  case OFFER:
  case RULE:
    if(action == 1) {
      int cost = change_price(s);
      if(s->progress.coins < cost) {
        s->notice = "Not enough coins.";
        break;
      }
      s->progress.coins -= cost;
      if(s->free_changes)
        --s->free_changes;
      if(s->phase == RULE)
        suggest(s);
      else
        offer(s);
    } else if(s->phase == RULE) {
      if(s->rule == CHAOS)
        for(int i = 0; i < s->count; i++)
          s->hand[i] = normal_card(0);
      if(s->rule == ASTA)
        s->asta = (s->femme /= 2);
      offer(s);
    } else
      deal(s);
    break;
  case PICK:
    if(action >= 3) {
      if(s->committed || action - 3 >= s->count || s->hand[action - 3] == EMPTY) {
        s->notice = "Choose a glass.";
        break;
      }
      s->slot = action - 3;
      s->phase = INSPECT;
    } else if(s->double_fist) {
      s->first = action;
      s->owner[action] = 1;
      s->phase = SECOND;
    } else
      toast(s, action);
    break;
  case SECOND:
    if(action != s->first)
      toast(s, action);
    else
      s->notice = "Pick a different glass.";
    break;
  case INSPECT:
    if(action == 1)
      s->phase = PICK;
    else
      play_card(s);
    break;
  case TARGET: {
    int card = s->hand[s->slot];
    if(card == CHECK && (s->revealed & (1 << action))) {
      s->notice = "That glass is already visible.";
      break;
    }
    if(s->rule == TAX)
      s->progress.coins -= 2;
    s->hand[s->slot] = EMPTY;
    s->phase = PICK;
    if(card == CHECK) {
      s->revealed |= 1 << action;
      if(rand() % 100 < 30 * (trick_rank(s, CHECK) - 1))
        s->revealed |= 1 << ((action + 1 + rand() % 2) % 3);
    }
    if(card == BLESS) {
      s->value[action] *= 1 + trick_rank(s, BLESS);
      s->notice = "Shot strength increased.";
    }
    if(card == FLIP) {
      s->glass[action] = 2 + rand() % 2;
      s->value[action] = strength[s->glass[action]] * multiplier(s);
      s->revealed |= 1 << action;
    }
    if(card == BREAK) {
      int rank = trick_rank(s, BREAK);
      s->extra_checks = rank == 4 ? 2 : rank == 3 || (rank == 2 && rand() % 2);
      s->owner[action] = 3;
      toast(s, -1);
    }
    break;
  }
  case TOAST:
    resolve(s);
    break;
  case DISCARD:
    if((unsigned)action >= (unsigned)s->count)
      break;
    --s->count;
    for(int i = action; i < s->count; i++)
      s->hand[i] = s->hand[i + 1];
    after_draw(s);
    break;
  case RESULT:
    if(s->outcome == PLAYING)
      next_turn(s);
    else
      s->phase = FINISHED;
    break;
  case REWARD: {
    Progress *p = &s->progress;
    int id = p->spots[s->spot];
    if(!id || !p->pending || action != id)
      break;
    if(p->coins < soul_data[id].price) {
      s->notice = "Not enough coins.";
      break;
    }
    p->coins -= soul_data[id].price;
    if(id <= COMMON_WRATH05)
      p->active |= BIT(id);
    if(id == COMMON_MISER01)
      p->miser = 1;
    if(soul_data[id].drink >= 0)
      p->souls |= 1 << soul_data[id].drink;
    if(soul_data[id].art == 11 && (p->souls >> 7) < 7)
      p->souls += 128;
    p->collected |= BIT(id);
    p->spots[s->spot] = 0;
    --p->pending;
    if(id == SPECIAL_SILVER01 && p->round >= 6 && !(p->collected & BIT(SPECIAL_GOLD01))) {
      p->spots[6] = SPECIAL_GOLD01;
      ++p->pending;
    }
    s->phase = FINISHED;
    break;
  }
  case FINISHED:
    break;
  }
}
