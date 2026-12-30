#pragma once
#include <stdbool.h>
#include <stdint.h>

enum Phase {
  INVITE,
  CHAT,
  OFFER,
  RULE,
  PICK,
  INSPECT,
  TARGET,
  SECOND,
  TOAST,
  RESULT,
  DISCARD,
  REWARD,
  FINISHED
};
enum Card { CHECK, TWO, COOL, BLESS, BELL, BREAK, DOPING, FLIP, KISS, RESET, EMPTY };
enum Rule {
  NORMAL,
  DOUBLE,
  TRIPLE,
  WATER,
  STRONG,
  SPECIAL,
  ASTA,
  CHAOS,
  SUDDEN,
  FOG,
  UNUSED,
  ARMAGEDDON,
  LIMIT,
  DECREE,
  LAST_CALL,
  HANGOVER,
  BLIND,
  PUNISH,
  BLOCK,
  TAX
};
enum Outcome { PLAYING, WON, LOST, DRAW };

typedef struct {
  int round, xp, coins, souls, chats, bonus;
  int pending, miser;
  uint64_t collected, active;
  unsigned char spots[8];
  int losses, return_line, hard;
} Progress;

typedef struct {
  Progress progress;
  enum Phase phase;
  enum Outcome outcome;
  int turn, player, femme, maximum, goal, drinks, trigger, rule;
  int bottles[3], glass[3], value[3], owner[3];
  int hand[15], count, limit, drawn;
  int revealed, slot, first, liver, buzz, award, gain, hers;
  int blocked, chat, spot, line, xp, asta, liver_turns, free_changes;
  int base, type_bonus, house, extra_checks;
  bool double_fist, bell, kiss, committed;
  const char *notice;
} Showdown;

typedef struct {
  int level, earned, needed;
  int alcohol, lives, starting, limit;
} PlayerStatus;
PlayerStatus player_status(Progress p);
Progress new_run(Progress previous, int hard);
int player_level(Progress p);
int playable_round(Progress p);
int multiplier(const Showdown *s);
int required(const Showdown *s, int card);
int change_price(const Showdown *s);
void invite(Showdown *s, Progress p);
void visit_soul(Showdown *s, Progress p, int spot);
void restore_souls(Progress *p);
void migrate_search(Progress *p);
void relocate_souls(Progress *p);
void debug_refresh_souls(Progress *p);
int max_drink(Progress p);
int trick_rank(const Showdown *s, int card);
void choose(Showdown *s, int action);
