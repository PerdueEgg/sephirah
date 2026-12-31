#include <math.h>
#include "types.h"
#include "globals.h"
#include "story.h"
#include "scene.h"
#include "math3d.h"
#include "sdk/psx.h"
#include "../host/settings.h"
#include "../host/controls.h"
#include "../host/host.h"
#include "../render/exact.h"
#include "../render/render.h"
/* Walking and looking with mouse and keyboard or two sticks: in place of the game's player_walk (src/main/player.c), and the camera's way up and down, which the
 * game never uses. The speeds are the game's: ahead 0x9000, sideways 0x6000, back 0x4000 a frame. Walking ahead and sideways at once adds up in the game (0xad00
 * with L1 or R1); with settings.diagonal keys and buttons go no farther than a stick, which cannot be all the way in both directions. */

extern void n_player_walk(Actor *player);
extern u16 n_player_step(Actor *player, s16 angle, s32 speed);
extern void n_game_camera_turn(s32 x, s32 y, s32 z);
extern void n_game_swing_draw(void *self, u16 last, s32 from, u16 end, u16 bright);
extern __declspec(data) Pad g_pad;
extern __declspec(data) u16 g_region;
extern __declspec(data) s32 g_story_flags;
extern __declspec(data) void *g_task;
extern __declspec(data) s16 g_contact_angle;
extern __declspec(data) s32 g_game_flags;
extern __declspec(data) u16 g_step_sounds[], g_step_sounds_region[], g_step_sounds_tower[];
extern u16 g_step_sounds_no_shoes[2];
extern __declspec(data) s32 g_eye_x, g_eye_y, g_eye_z, g_eye_back, g_screen_z;
extern u32 g_turn_speed;
extern u16 g_frames_to_check, g_confusion;
extern Actor *contact_any(Actor *actor, Actor *first, s32 a2);
extern void actor_set_speed(s32 speed, s16 up, s16 angle, Actor *actor);
extern u16 player_step(Actor *player, s16 angle, s32 speed);
extern void player_update(Actor *self, Actor *other);
extern void player_pushed_back(Actor *self, Actor *other);
extern void room_mark_seen(void);
extern s32 rsin(s32 a), rcos(s32 a);

#define DEGREE (4096 / 360.0f)
#define STEEPEST 30.0f                          /* degrees */
static float g_look;                            /* up, in degrees */
static float g_turn_left_over;
static float g_mouse_turned, g_mouse_looked;    /* all that the mouse has turned so far */

static s32 may_look(void) { return settings.modern && settings.look && render_on(); }
float walk_look(void) { return g_look; }
float walk_steepest(void) { return STEEPEST; }
/* What the camera's angles leave out, in the console's angles: they are whole numbers, and a slow look would go in small jerks. */
void walk_fine(s32 yaw, float *up, float *around) {
    *up = g_look * DEGREE - floorf(g_look * DEGREE + 0.5f);
    *around = settings.modern && !((yaw ^ g_player.turn.y) & 0xfff) ? g_turn_left_over : 0;
}
void walk_mouse(float *turned, float *looked) {
    *turned = g_mouse_turned;
    *looked = g_mouse_looked;
}

static void look_by(float by) {
    g_look += by;
    g_look = g_look > STEEPEST ? STEEPEST : g_look < -STEEPEST ? -STEEPEST : g_look;
}

static void turn_by(Actor *player, float degrees) {
    s32 whole;
    g_turn_left_over += degrees * DEGREE;
    whole = (s32)floorf(g_turn_left_over);
    g_turn_left_over -= whole;
    player->turn.y = (player->turn.y + whole) & 0xfff;
}

/* Against a wall: slides along it. (As the game does; `distance` = how far the step was to be.) */
static void slide(Actor *player, s16 angle, s32 distance) {
    s32 slope_before = g_contact_angle == 0x400 ? 0 : g_contact_angle, slope = slope_before;
    s32 one = (angle + 0x400 - slope) & 0xfff, other = (angle - slope_before - 0x400) & 0xfff, way = -1, by = 0, length = 0, i, blocked = 0;
    if (slope) {
        way = slope < 0 ? other : one;
        by = slope < 0 ? -0x10 : 0x10;
    } else {                                    /* straight on: looks which side is free, further and further away */
        s32 x = player->x, y = player->y, z = player->z, dx = player->dx, dy = player->dy, dz = player->dz, side;
        for (i = 1; i < 8 && way < 0; i++) {
            length += distance;
            for (side = 0; side < 2 && way < 0; side++) {
                Actor *hit;
                if (blocked & 1 << side) {
                    continue;
                }
                actor_set_speed(length, 0, side ? other : one, player);
                if (contact_any(player, &g_actors[1], 0)) {
                    blocked |= 1 << side;
                    continue;
                }
                player->x += player->dx;
                player->y += player->dy;
                player->z += player->dz;
                player->dx = dx;
                player->dy = dy;
                player->dz = dz;
                hit = contact_any(player, &g_actors[1], 0);
                player->x = x;
                player->y = y;
                player->z = z;
                if (!hit) {
                    way = side ? other : one;
                    by = side ? -0x10 : 0x10;
                }
            }
        }
    }
    if (way < 0) {
        return;
    }
    length = distance - distance / 72 * (0x40 - (abs(slope) >> 4));
    for (i = 0; i < 2; i++) {
        actor_set_speed(length, 0, way, player);
        if (!contact_any(player, &g_actors[1], 0)) {
            actor_move(player);
            return;
        }
        way = (way + by) & 0xfff;
    }
}

static void step_sound(Actor *player) {
    s32 i;
    switch (g_region & 0xff00) {
    case 0: sound_play(g_step_sounds_no_shoes[player->foot], 0, 0); break;
    case 0x200: sound_play(g_step_sounds[player->foot], 0, 0); break;
    default:
        if (g_story_flags & STORY_FLOOR_BOTTOM) {
            i = 0x40;
        } else if (g_story_flags & STORY_FLOOR_FALLEN) {
            i = 0x3e;
        } else {
            i = (g_region & 0xff) * 2;
            if (!(g_game_flags & 0x400000) && g_region >= 0x10d && g_region <= 0x110) {
                sound_play(g_step_sounds_tower[i - 26 + player->foot], 0, 0);
                break;
            }
        }
        i += player->foot;
        sound_play((room_inside(player) != 0xffff ? g_step_sounds : g_step_sounds_region)[i], 0, 0);
    }
    player->foot ^= 1;
}

/* --tour 40: goes from one creature or thing to the next every so many frames, and looks at it from 5 units away: straight, up, down. For tests. */
static void tour(Actor *player) {
    static s32 frame, who, look;
    static const float looks[] = {0, 45, -40};
    Actor *a;
    s32 n, k;
    if (frame++ % options.tour) {
        return;
    }
    if (look == 0) {
        for (n = 0; n < 64; n++) {
            who = who % 64 + 1;
            a = &g_actors[who];
            for (k = 0; a->update && a->model && k < 8; k++) {
                s32 way = k * 0x200 + 0x100;
                player->x = a->x - (rsin(way) * 5 << 4);
                player->z = a->z - (rcos(way) * 5 << 4);
                player->dx = player->dy = player->dz = 0;
                if (room_inside(player) == room_inside(a) && !contact_any(player, &g_actors[1], 0)) {
                    player->turn.y = way;
                    n = 64;
                    break;
                }
            }
        }
        host_log("tour: %d, kind %d, at %x %x, picture %u", who, actor_kind(&g_actors[who]), player->x >> 16, player->z >> 16, video_blanks());
    }
    g_look = looks[look];
    look = (look + 1) % 3;
}

/* The console's own walking does one step sideways and then one ahead or back: each is shorter then. */
static float g_step_part = 1;
u16 walk_step(Actor *player, s16 angle, s32 speed) { return n_player_step(player, angle, (s32)(speed * g_step_part)); }

static float step_part(Actor *player) {
    s32 side = g_pad.held & 0xc, way = g_pad.held & 0x5000;
    float ahead = way == 0x1000 || way == 0x4000;
    if (!settings.diagonal || player->flags & CONFUSED || side != 4 && side != 8) {
        return 1;
    }
    if (g_pad.type == 0x16) {
        ahead = (g_pad.y - 0x80) / 128.0f;
    }
    return 1 / sqrtf(1 + ahead * ahead);
}

void walk_player(Actor *player) {
    Moves m;
    float ahead, side, along, across;
    s32 speed_ahead = 0x9000, speed_back = 0x4000, speed_side = 0x6000, distance, turn = 0;
    controls_doing(DOING_PLAY, g_state.buttons);
    controls_moves(&m);
    if (options.tour) {
        tour(player);
    }
    if (!settings.modern) {
        g_step_part = step_part(player);
        n_player_walk(player);
        g_step_part = 1;
        return;
    }
    player->dx = player->dy = player->dz = 0;
    if (player->flags & PARALYSED) {
        speed_ahead = speed_back = speed_side = 0;
    } else if (player->flags & EXHAUSTED) {
        speed_ahead = 0x4800;
        speed_back = 0x2000;
        speed_side = 0x3000;
    }
    /* the console's own buttons still walk, step and turn */
    ahead = m.ahead + !!(g_pad.held & 0x1000) - !!(g_pad.held & 0x4000);
    side = m.side + !!(g_pad.held & 8) - !!(g_pad.held & 4);
    ahead = ahead < -1 ? -1 : ahead > 1 ? 1 : ahead;
    side = side < -1 ? -1 : side > 1 ? 1 : side;
    if (settings.diagonal && ahead * ahead + side * side > 1) {
        float by = 1 / sqrtf(ahead * ahead + side * side);
        ahead *= by;
        side *= by;
    }
    turn = !!(g_pad.held & 0x2000) - !!(g_pad.held & 0x8000);
    if ((player->flags & CONFUSED) && (ahead || side || turn || m.turn)) {      /* confused: goes anywhere */
        if (!(g_frames_to_check & 7)) {
            g_confusion = random_range(0, 5);
        }
        turn = (g_confusion == 1) - (g_confusion == 0);
        ahead = (g_confusion == 2) - (g_confusion == 3);
        side = (g_confusion == 5) - (g_confusion == 4);
        m.turn = 0;
    }
    if (turn) {                                 /* turning by keys begins slowly */
        g_turn_speed = g_pad.pressed & 0xa000 ? 0x400 : g_turn_speed;
        turn_by(player, turn * (0x45 / DEGREE) * g_turn_speed / 4096);
        g_turn_speed = g_turn_speed + 0x10a > 0x1000 ? 0x1000 : g_turn_speed + 0x10a;
    } else {
        g_turn_speed = 0x1000;
    }
    turn_by(player, m.turn + m.mouse_turn);
    g_mouse_turned += m.mouse_turn;
    if (may_look()) {
        float before;
        look_by(m.look);
        before = g_look;
        look_by(m.mouse_look);
        g_mouse_looked += g_look - before;
        if (m.level) {
            g_look -= fabsf(g_look) < 4 ? g_look : g_look > 0 ? 4 + g_look * 0.2f : -4 + g_look * 0.2f;
        }
    }
    player->angle = player->turn.y;
    along = ahead * (ahead > 0 ? speed_ahead : speed_back);
    across = side * speed_side;
    distance = (s32)sqrtf(along * along + across * across);
    /* others look at the buttons too */
    g_pad.held |= (ahead > 0.3f ? 0x1000 : 0) | (ahead < -0.3f ? 0x4000 : 0);
    if (distance) {
        s16 angle = (player->turn.y + (s32)floorf(atan2f(across, along) * 4096 / 6.2831853f + 0.5f)) & 0xfff;
        if (player_step(player, angle, distance) == 3) {
            player->bumped = 0;
        } else {
            slide(player, angle, distance);
        }
        player->own58 = (u32)player->own58 + distance;
    } else {
        player->own58 = 0;
    }
    if ((u32)player->own58 > 0x48000) {
        player->own58 = 0;
        step_sound(player);
    }
    room_mark_seen();
}

/* The head goes up and down with the steps (settings.bob): it is lowest when the step is to be heard, and at its usual height halfway between two. The game adds up the way in own58 and begins again
 * with each step, by whole pictures: so many of them make a step, and the head has the same number. Returns how much lower the eye is. */
#define STEP_LONG 0x48000
#define BOB_MOST 0x2800                         /* a twentieth of the eye's height */
static s32 bob(s32 walks) {
    static u32 way;
    static u8 foot;
    static s32 first;                           /* the first step, from where one stands: only half of the way, down */
    static float part, much;                    /* where between two steps, 0 to 1; how strong it is now: it comes and goes within a moment */
    u32 now = (u32)g_player.own58, by = now > way ? now - way : 0;
    float want = 0;
    if (g_player.foot != foot) {
        part = first = 0;
        want = much;
    } else if (by) {
        if (!way && much < 0.05f) {
            part = 0.5f;
            first = 1;
        }
        part += (first ? 0.5f : 1.0f) / (STEP_LONG / by + 1);
        want = 0.4f + 0.6f * by / 0x9000;
        want = want > 1 ? 1 : want;
    }
    way = now;
    foot = g_player.foot;
    if (!walks || !settings.bob) {
        much = 0;
        return 0;
    }
    much += (want - much) * 0.3f;
    return much < 0.004f ? 0 : (s32)(BOB_MOST * (settings.bob / 100.0f) * much * (0.5f + 0.5f * cosf(part * 6.2831853f)));
}

/* The camera. Looking up and down ends by itself when something else moves the player: a death, the lift, a scene. */
void walk_camera_turn(s32 x, s32 y, s32 z) {
    static u16 region;
    extern void warp_tick(void), options_follow(void), fixes_follow(void);
    s32 own = g_player.update == player_update || g_player.update == player_pushed_back;
    warp_tick();
    options_follow();
    fixes_follow();
    if (g_task) {
        controls_doing(DOING_MENU, g_state.buttons);
    }
    if (!may_look() || region != g_region) {
        g_look = 0;
        region = g_region;
    } else if (!own || (g_player.turn.x & 0xfff)) {
        g_look = fabsf(g_look) < 1.5f ? 0 : g_look * 0.88f - (g_look > 0 ? 0.5f : -0.5f);
    }
    if (g_look) {                               /* the game's eye is 1.2 units behind the player's place and would swing around it: it stays, and only turns */
        float behind = -(g_eye_back + g_screen_z), up = g_look / 57.29578f, yaw = (y & 0xfff) * 6.2831853f / 4096, less = cosf(up) - 1;
        g_eye_x += (s32)(behind * less * sinf(yaw));
        g_eye_y -= (s32)(behind * sinf(up));
        g_eye_z += (s32)(behind * less * cosf(yaw));
    }
    g_eye_y += bob(own);
    n_game_camera_turn(x + (s32)floorf(g_look * DEGREE + 0.5f), y, z);
}

/* The trail of a swing stays before one's eyes, wherever they look. */
s32 walk_in_hand;
void walk_swing_draw(void *self, u16 last, s32 from, u16 end, u16 bright) {
    walk_in_hand = 1;
    n_game_swing_draw(self, last, from, end, bright);
    walk_in_hand = 0;
}
