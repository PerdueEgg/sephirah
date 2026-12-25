/* Writes a jump to our function over each original one, once its program is in memory (tools/build.py makes the lists). */
#include <windows.h>
#include <string.h>
#include "host.h"

static int missing;

/* Something was called that is not written yet. It says so once and returns 0. */
static unsigned __cdecl not_there(const PortFunction *f) {
    static const PortFunction *said[256];
    int i;
    for (i = 0; i < missing && i < 256; i++) {
        if (said[i] == f) {
            return 0;
        }
    }
    if (missing < 256) {
        said[missing] = f;
    }
    missing++;
    host_log("not written yet: %s (0x%08x)", f->name, f->at);
    return 0;
}

/* functions that stand in for the game's own ones (port/sdk/language.c, render.c, walk.c); they call those if they need them */
extern const struct { const char *name; void *function; } port_instead[];
extern void render_quad_add_16(void), render_quad_add_4(void), render_picture_split(void), render_scene_begin(void), render_scene_end(void), render_floor_draw(void), render_actor_near(void), render_position_near(void), render_part_draw(void), render_model_show(void), render_model_draw(void), render_job_run(void), render_frame_draw(void), walk_player(void), walk_camera_turn(void), walk_swing_draw(void);
static void *instead(const char *name) {
    static const struct { const char *name; void *function; } drawing[] = {
        {"quad_add_16", render_quad_add_16}, {"quad_add_4", render_quad_add_4}, {"picture_split", render_picture_split},
        {"scene_begin", render_scene_begin}, {"scene_end", render_scene_end}, {"floor_draw", render_floor_draw}, {"actor_is_near_camera", render_actor_near}, {"position_is_near_camera", render_position_near},
        {"part_draw", render_part_draw}, {"model_show", render_model_show}, {"model_draw", render_model_draw}, {"job_run", render_job_run}, {"frame_draw", render_frame_draw},
        {"player_walk", walk_player}, {"camera_turn", walk_camera_turn}, {"swing_draw", walk_swing_draw}, {0, 0},
    };
    int i;
    for (i = 0; drawing[i].name; i++) {
        if (!strcmp(drawing[i].name, name)) {
            return drawing[i].function;
        }
    }
    for (i = 0; port_instead[i].name; i++) {
        if (!strcmp(port_instead[i].name, name)) {
            return port_instead[i].function;
        }
    }
    return 0;
}

int patch_missing(void) { return missing; }

void patch_program(const PortFunction *list) {
    static unsigned char *stubs;                /* push f; call not_there; add esp, 4; ret */
    static unsigned used;
    if (!stubs) {
        stubs = VirtualAlloc(0, 0x4000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    }
    for (; list->at; list++) {
        unsigned char *at = (unsigned char *)list->at;
        unsigned to = (unsigned)list->function;
        if (list->name && instead(list->name)) {
            to = (unsigned)instead(list->name);
        }
        if (!to) {
            unsigned char *s = stubs + used;
            unsigned v;
            if (used + 16 > 0x4000) {
                host_end("too many missing functions");
            }
            v = (unsigned)list;
            s[0] = 0x68; memcpy(s + 1, &v, 4);
            v = (unsigned)not_there - (unsigned)(s + 10);
            s[5] = 0xe8; memcpy(s + 6, &v, 4);
            s[10] = 0x83; s[11] = 0xc4; s[12] = 4; s[13] = 0xc3;
            used += 16;
            to = (unsigned)s;
        }
        to -= (unsigned)(at + 5);
        at[0] = 0xe9;
        memcpy(at + 1, &to, 4);
    }
}
