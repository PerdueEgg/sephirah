#ifndef WARP_H
#define WARP_H
/* Going to a place at once, to look at something (F1, Warp). Only plain C types: the menu asks, port/sdk/warp.c does it. After a warp nothing is saved any more until a save is read. */
enum { WARP_FLOOR, WARP_LIGHT, WARP_HUNGONES, WARP_SQUARES, WARP_DEATH, WARP_TOWER, WARP_GOD, WARP_ROOM_1, WARP_ROOM_2, WARP_ROOM_3, WARP_ROOM_4, WARP_COFFIN, WARP_BROTHER, WARP_STORY = 70, CHEAT_THINGS = 80, CHEAT_WELL, CHEAT_LEVEL };    /* the cheats: port/sdk/cheats.c */
#define WARP_FLOORS 32                          /* 0 = the town, 1 to 31 = the tower; 301 to 310 = the dungeon in the town */
EITHER_SIDE void warp_ask(int what, int floor);
int warp_floor_now(void);
#endif
