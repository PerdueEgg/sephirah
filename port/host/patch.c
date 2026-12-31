/* Writes a jump to our function over each original one, once its program is in memory (tools/build.py makes the lists). */
#include <windows.h>
#include <string.h>
#include "host.h"

static int missing;

/* Something was called that is not written yet. It says so once and returns 0. */
EITHER_SIDE static unsigned not_there(const PortFunction *f) {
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
extern const struct { unsigned name, function; } port_instead[];      /* (pointers of the game's side: low.h) */
EITHER_SIDE extern void film_play_either(void), render_quad_add_16(void), render_quad_add_4(void), render_face_finish_picture(void), render_floor_load(void), render_picture_split(void), render_scene_begin(void), render_scene_end(void), render_floor_draw(void), render_actor_near(void), render_position_near(void), render_part_draw(void), render_model_show(void), render_model_draw(void), render_job_run(void), render_frame_draw(void), walk_player(void), walk_step(void), walk_camera_turn(void), walk_swing_draw(void);
EITHER_SIDE extern void restored_room_sounds(void), warp_floor_choose(void), warp_status_screen(void), warp_stage_start(void), warp_save_store(void), warp_save_load(void), warp_scores_update(void), rules_item_level(void), progress_leave(void), progress_prepare(void), progress_draw_large(void), progress_draw_level(void), progress_draw(void), progress_score(void), warp_hp_take(void), warp_floor_make(void), below_banks(void), below_item_make(void), below_shelf(void), below_run_script(void), below_keeper_take(void), below_shelf_forget(void),
    cut_item_info(void), cut_item_known_bit(void), cut_items_known_count(void), cut_kind_know(void), cut_item_pick_kind(void), cut_bone_strike(void), cut_torturer_strike(void), cut_parasite_strike(void), cut_player_wing_power(void), cut_bone_use(void), cut_parasite_step(void), cut_parasite_look_into(void), cut_box_use(void), cut_box_burst_add(void),
    pointer_press_start(void), pointer_bright_menu(void), pointer_bright_confirm(void), pointer_bright_test(void), pointer_bright_adjust(void), pointer_list_move(void), pointer_chest_move(void), pointer_item_menu(void), pointer_leave_ask(void), pointer_card_menu(void), pointer_title_menu(void), pointer_start_menu(void), pointer_start_menu_draw(void), pointer_options(void), pointer_buttons(void), pointer_films(void), pointer_items(void), pointer_cards(void), pointer_scores(void), pointer_save_copy(void), pointer_save_load(void), pointer_save_make(void), pointer_save_check(void), pointer_save_before_name(void), pointer_save_menu(void);
EITHER_SIDE extern void slots_save_begin(void), options_sound_apply(void), options_bright(void);
EITHER_SIDE extern void cheat_bits_get(void), cheat_bits_get_from_top(void), cheat_half_get_bit(void), cheat_film_show(void);
EITHER_SIDE extern void depth_gauge_draw_all(void), depth_gauge_update(void), depth_card_status_draw(void), depth_tiles_draw(void), map_player_update(void), map_wait_release(void);
EITHER_SIDE extern void fixes_camera_set_eye(int x, int y, int z), fixes_light_table_build(void);
extern unsigned place_fool_flame_away;
EITHER_SIDE extern void limits_actor_add(void), limits_big_effect_add(void), limits_small_effect_add(void), limits_carried_add(void), limits_clut_fade_find_free(void);
EITHER_SIDE extern void quick_bag_open(void), quick_bag_close(void);
EITHER_SIDE extern int rumble_hit(unsigned char strength, short frames), rumble_ready(void);
EITHER_SIDE extern void rumble_stop(void), rumble_die(void *player);
static void *instead(const char *name) {
    static const struct { const char *name; void *function; } drawing[] = {
        {"quad_add_16", render_quad_add_16}, {"quad_add_4", render_quad_add_4}, {"face_finish_picture", render_face_finish_picture}, {"floor_images_load", render_floor_load}, {"picture_split", render_picture_split},
        {"scene_begin", render_scene_begin}, {"scene_end", render_scene_end}, {"floor_draw", render_floor_draw}, {"actor_is_near_camera", render_actor_near}, {"position_is_near_camera", render_position_near},
        {"part_draw", render_part_draw}, {"model_show", render_model_show}, {"model_draw", render_model_draw}, {"job_run", render_job_run}, {"frame_draw", render_frame_draw},
        {"film_play", film_play_either}, {"player_walk", walk_player}, {"player_step", walk_step}, {"camera_turn", walk_camera_turn}, {"swing_draw", walk_swing_draw},
        {"room_sounds_update", restored_room_sounds}, {"floor_choose", warp_floor_choose}, {"stage_leave", progress_leave}, {"floor_prepare", progress_prepare}, {"number_draw_large", progress_draw_large}, {"gauge_draw_level", progress_draw_level},
        {"number_draw", progress_draw}, {"score_insert", progress_score}, {"status_screen", warp_status_screen}, {"stage_start", warp_stage_start},
        {"save_store", warp_save_store}, {"save_load", warp_save_load}, {"item_level", rules_item_level}, {"scores_update", warp_scores_update}, {"hp_take", warp_hp_take}, {"floor_make", warp_floor_make}, {"banks_choose", below_banks},
        {"item_make", below_item_make}, {"shelf_lay_out", below_shelf}, {"actor_run_script", below_run_script},
        {"keeper_take", below_keeper_take}, {"shelf_forget", below_shelf_forget},
        {"item_info", cut_item_info}, {"item_known_bit", cut_item_known_bit}, {"items_known_count", cut_items_known_count}, {"kind_know", cut_kind_know}, {"item_pick_kind", cut_item_pick_kind},
        {"bone_strike", cut_bone_strike}, {"torturer_strike", cut_torturer_strike}, {"parasite_strike", cut_parasite_strike}, {"player_wing_power", cut_player_wing_power}, {"bone_use", cut_bone_use}, {"parasite_step", cut_parasite_step}, {"parasite_look_into", cut_parasite_look_into}, {"box_use", cut_box_use}, {"box_burst_add", cut_box_burst_add},
        {"warning_screen_show", pointer_press_start}, {"menu_input_task", pointer_bright_menu}, {"confirm_input_task", pointer_bright_confirm}, {"test_input_task", pointer_bright_test}, {"adjust_input_task", pointer_bright_adjust},
    {"list_move", pointer_list_move}, {"chest_move", pointer_chest_move}, {"item_menu_choose", pointer_item_menu}, {"leave_ask", pointer_leave_ask}, {"card_menu_step", pointer_card_menu}, {"title_menu", pointer_title_menu}, {"start_menu", pointer_start_menu}, {"start_menu_draw", pointer_start_menu_draw}, {"options_screen", pointer_options}, {"buttons_screen", pointer_buttons}, {"films_gallery", pointer_films}, {"items_gallery", pointer_items}, {"cards_gallery", pointer_cards}, {"scores_screen", pointer_scores}, {"save_copy_screen", pointer_save_copy}, {"save_load_screen", pointer_save_load}, {"save_make_screen", pointer_save_make}, {"save_check_screen", pointer_save_check}, {"save_before_name_screen", pointer_save_before_name}, {"save_menu_run", pointer_save_menu}, {"save_begin", slots_save_begin}, {"sound_settings_apply", options_sound_apply}, {"bright_main", options_bright},
        {"bits_get", cheat_bits_get}, {"bits_get_from_top", cheat_bits_get_from_top}, {"half_get_bit", cheat_half_get_bit}, {"film_show", cheat_film_show},
        {"gauge_draw_all", depth_gauge_draw_all}, {"gauge_update", depth_gauge_update}, {"card_status_draw", depth_card_status_draw}, {"tiles_draw", depth_tiles_draw},
        {"actor_add", limits_actor_add}, {"big_effect_add", limits_big_effect_add}, {"small_effect_add", limits_small_effect_add}, {"carried_add", limits_carried_add}, {"clut_fade_find_free", limits_clut_fade_find_free},
        {"camera_set_eye", fixes_camera_set_eye}, {"light_table_build", fixes_light_table_build},
        {"motor_set", rumble_hit}, {"motor_ready", rumble_ready}, {"motor_stop", rumble_stop}, {"player_die", rumble_die},
        {"player_update", map_player_update}, {"menu_wait_release", map_wait_release},
        {"bag_script_start", quick_bag_open}, {"bag_screen_close", quick_bag_close}, {0, 0},
    };
    int i;
    for (i = 0; drawing[i].name; i++) {
        if (!strcmp(drawing[i].name, name)) {
            return drawing[i].function;
        }
    }
    for (i = 0; port_instead[i].name; i++) {
        if (!strcmp(WIDEN(const char *, port_instead[i].name), name)) {
            return WIDEN(void *, port_instead[i].function);
        }
    }
    return 0;
}

/* functions of the floors that others stand before, and call (port/sdk/restored.c): where the one of the floor that is loaded goes */
#define BEFORE(name, stands) extern unsigned before_##name; extern void restored_##stands(void);
BEFORE(hanged_man_swing, hanged_man_swing) BEFORE(hanged_man_go, hanged_man_go) BEFORE(hanged_man_ground_strike, hanged_man_ground_strike)
BEFORE(bf13_square_tremble, square_tremble) BEFORE(bf13_square_spin, square_spin) BEFORE(bf13_square_sway, square_sway)
BEFORE(reaper_blade_thrown, reaper_blade_thrown) BEFORE(absolute_god_feather, absolute_god_feather) BEFORE(tower_choose, tower_choose)
BEFORE(archangel_5_make, archangel_5) BEFORE(collector_1_make, collector_1) BEFORE(collector_2_make, collector_2) BEFORE(collector_3_make, collector_3) BEFORE(collector_4_make, collector_4)
BEFORE(collector_note_hit, collector_note_hit) BEFORE(ground_knows_20_items, ground_knows_20_items)
BEFORE(coffin_man_player_passes, coffin_passes) BEFORE(coffin_man_player_moves, coffin_moves)
BEFORE(temperance_hit, temperance_hit) BEFORE(temperance_b_hit, temperance_b_hit) BEFORE(fool_flames, fool_flames) BEFORE(angelicus6_07, angelicus6_07)
BEFORE(collector_9_make, collector_9) BEFORE(collector_5_make, collector_5) BEFORE(collector_6_make, collector_6) BEFORE(collector_7_make, collector_7) BEFORE(collector_8_make, collector_8)
static const struct { const char *name; unsigned *before; void *function; } befores[] = {
#define ROW(name, stands) {#name, &before_##name, restored_##stands}
    ROW(hanged_man_swing, hanged_man_swing), ROW(hanged_man_go, hanged_man_go), ROW(hanged_man_ground_strike, hanged_man_ground_strike),
    ROW(bf13_square_tremble, square_tremble), ROW(bf13_square_spin, square_spin), ROW(bf13_square_sway, square_sway),
    ROW(reaper_blade_thrown, reaper_blade_thrown), ROW(absolute_god_feather, absolute_god_feather), ROW(tower_choose, tower_choose),
    ROW(archangel_5_make, archangel_5), ROW(collector_1_make, collector_1), ROW(collector_2_make, collector_2), ROW(collector_3_make, collector_3), ROW(collector_4_make, collector_4),
    ROW(collector_note_hit, collector_note_hit), ROW(ground_knows_20_items, ground_knows_20_items),
    ROW(coffin_man_player_passes, coffin_passes), ROW(coffin_man_player_moves, coffin_moves),
    ROW(temperance_hit, temperance_hit), ROW(temperance_b_hit, temperance_b_hit), ROW(fool_flames, fool_flames), ROW(angelicus6_07, angelicus6_07),
    ROW(collector_9_make, collector_9), ROW(collector_5_make, collector_5), ROW(collector_6_make, collector_6), ROW(collector_7_make, collector_7), ROW(collector_8_make, collector_8), {0, 0, 0},
};
static const PortFunction *last_list;

/* Where a function of the program that was loaded last is; 0 = it has none of that name. */
EITHER_SIDE void *patch_at(const char *name) {
    const PortFunction *f;
    for (f = last_list; f && f->at; f++) {
        if (f->name && !strcmp(f->name, name)) {
            return (void *)(size_t)f->at;
        }
    }
    return 0;
}

int patch_missing(void) { return missing; }

static void write_over(const PortFunction *list) {
    static unsigned char *stubs;                /* push f; call not_there; add esp, 4; ret. With 64 bits: mov edi, f; mov eax, not_there; jmp rax */
    static unsigned used;
    int i;
    if (!stubs) {
#ifdef WIDE_POINTERS
        stubs = VirtualAlloc((void *)0x1f900000, 0x4000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
#else
        stubs = VirtualAlloc(0, 0x4000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
#endif
    }
    for (; list->at; list++) {
        unsigned char *at = (unsigned char *)(size_t)list->at;
        unsigned to = NARROW(list->function);
        if (list->name && !strcmp(list->name, "fool_flame_away")) {
            place_fool_flame_away = list->at;
        }
        if (list->name && instead(list->name)) {
            to = NARROW(instead(list->name));
        }
        for (i = 0; to && list->name && befores[i].name; i++) {
            if (!strcmp(befores[i].name, list->name)) {
                *befores[i].before = to;
                to = NARROW(befores[i].function);
                break;
            }
        }
        if (!to) {
            unsigned char *s = stubs + used;
            unsigned v;
            if (used + 16 > 0x4000) {
                host_end("too many missing functions");
            }
            v = NARROW(list);
#ifdef WIDE_POINTERS
            s[0] = 0xbf; memcpy(s + 1, &v, 4);
            v = NARROW((void *)not_there);
            s[5] = 0xb8; memcpy(s + 6, &v, 4);
            s[10] = 0xff; s[11] = 0xe0;
#else
            s[0] = 0x68; memcpy(s + 1, &v, 4);
            v = (unsigned)not_there - (unsigned)(s + 10);
            s[5] = 0xe8; memcpy(s + 6, &v, 4);
            s[10] = 0x83; s[11] = 0xc4; s[12] = 4; s[13] = 0xc3;
#endif
            used += 16;
            to = NARROW(s);
        }
        to -= NARROW(at + 5);
        at[0] = 0xe9;
        memcpy(at + 1, &to, 4);
    }
}

void patch_program(const PortFunction *list) {
    last_list = list;
    write_over(list);
}

/* A second copy of some floor file, beside the program that is there. */
void patch_guest(const PortFunction *list) { write_over(list); }
