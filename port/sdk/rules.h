#ifndef RULES_H
#define RULES_H
/* What the two versions do differently, each to be had by itself (port/sdk/rules.c). The order is that of the bits in saved games: only add at the end. RULE_UNUSED was the Archangel who stops the player at the beginning (a switch of its own in 0.9.1); he goes by the dialogue now. */
enum { RULE_TOWER, RULE_FLOORS, RULE_ENEMIES, RULE_STATS, RULE_HP, RULE_ITEMS, RULE_COLLECTOR, RULE_UNUSED, RULE_TRAINING, RULE_DIALOGUE, RULE_COUNT };
#define RULES_ALL ((1 << RULE_COUNT) - 1)
enum { RULESET_PS1, RULESET_SATURN, RULESET_CUSTOM };
extern s32 rule(s32 which);                     /* 1 = as on the Saturn, whose disc is there */
extern s32 rules_kind(u16 kept);                /* which of the three a saved game has */
#endif
