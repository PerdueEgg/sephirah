/* The new picture. The game still draws as on the console: every command goes to the console's own picture (port/gpu) and to this one, which is a copy of the
 * video memory in a high resolution. Pictures and tables of colors are read from the console's video memory, dots are 8 bits a color without the console's
 * pattern of dots, and corners are where they would be if the console did not round (exact.c). */
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "../gpu/gpu_internal.h"
#include "../host/host.h"
#include "../host/controls.h"
#include "../host/settings.h"
#include "../host/film_look.h"
#include "between.h"
#include "exact.h"
#include "render.h"
#include "shaders.h"

#define glBlendEquation found_glBlendEquation    /* (the header has one of its own) */
#define FUNCTIONS(F) \
    F(PFNGLCREATESHADERPROC, glCreateShader) F(PFNGLSHADERSOURCEPROC, glShaderSource) F(PFNGLCOMPILESHADERPROC, glCompileShader) \
    F(PFNGLGETSHADERIVPROC, glGetShaderiv) F(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) F(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
    F(PFNGLATTACHSHADERPROC, glAttachShader) F(PFNGLLINKPROGRAMPROC, glLinkProgram) F(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
    F(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) F(PFNGLUSEPROGRAMPROC, glUseProgram) F(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) \
    F(PFNGLUNIFORM1IPROC, glUniform1i) F(PFNGLUNIFORM4FPROC, glUniform4f) F(PFNGLGENBUFFERSPROC, glGenBuffers) F(PFNGLBINDBUFFERPROC, glBindBuffer) \
    F(PFNGLBUFFERDATAPROC, glBufferData) F(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) F(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) \
    F(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) F(PFNGLVERTEXATTRIBIPOINTERPROC, glVertexAttribIPointer) \
    F(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) F(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) \
    F(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) F(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) \
    F(PFNGLCHECKFRAMEBUFFERSTATUSPROC, glCheckFramebufferStatus) F(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer) \
    F(PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers) F(PFNGLDELETERENDERBUFFERSPROC, glDeleteRenderbuffers) F(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer) \
    F(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC, glRenderbufferStorageMultisample) F(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer) \
    F(PFNGLUNIFORM3IPROC, glUniform3i) F(PFNGLUNIFORM2FPROC, glUniform2f) F(PFNGLBLENDEQUATIONPROC, glBlendEquation)
#define DECLARE(type, name) static type name;
FUNCTIONS(DECLARE)
/* the old ones, which opengl32.dll has: found in the same way, so that nothing has to be linked */
#define OLD(F) \
    F(void, GenTextures, (GLsizei, GLuint *)) F(void, DeleteTextures, (GLsizei, const GLuint *)) F(void, BindTexture, (GLenum, GLuint)) \
    F(void, TexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *)) \
    F(void, TexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
    F(void, TexParameteri, (GLenum, GLenum, GLint)) F(void, PixelStorei, (GLenum, GLint)) F(void, Viewport, (GLint, GLint, GLsizei, GLsizei)) \
    F(void, Scissor, (GLint, GLint, GLsizei, GLsizei)) F(void, Enable, (GLenum)) F(void, Disable, (GLenum)) \
    F(void, BlendFunc, (GLenum, GLenum)) F(void, ClearColor, (GLfloat, GLfloat, GLfloat, GLfloat)) F(void, Clear, (GLbitfield)) \
    F(void, DrawArrays, (GLenum, GLint, GLsizei)) F(void, ReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *)) \
    F(void, GetIntegerv, (GLenum, GLint *)) F(const GLubyte *, GetString, (GLenum))
#define MORE_OLD(F) F(void, DrawElements, (GLenum, GLsizei, GLenum, const void *)) F(void, PolygonOffset, (GLfloat, GLfloat)) F(void, DepthFunc, (GLenum)) F(void, DepthMask, (GLboolean)) F(void, ClearDepth, (GLdouble)) F(GLenum, GetError, (void))
#define DECLARE_OLD(type, name, parameters) static type (APIENTRY *gl_##name) parameters;
OLD(DECLARE_OLD)
MORE_OLD(DECLARE_OLD)

typedef struct {
    float x, y, z;
    unsigned char color[4];
    float u, v;
    unsigned short place[4];
    unsigned how[4];
    unsigned char raw[4];
    float light[4];
    float front[2];
    short at[3];                                /* its place in the model, and which way is its (0 = none: it is flat) */
    unsigned short job;
    unsigned all[4];                            /* the own colors of the face's four corners, and where on it this one is */
    float side[2];
} Corner;

enum { TEXTURED = 1, RAW = 2, THROUGH = 4, SATURN = 32, COPY = 128, WORLD = 1024, FOUR = 2048, LIT = 4096 };    /* FOUR: the color goes by all four corners; LIT: the PlayStation's light, dot by dot */
enum { SKY = 65535, SKY_FIGURE = 65534 };        /* for Corner.job */
#define MOST 24000
static Corner waiting_own[MOST], *waiting = waiting_own;      /* while a picture is written down: right behind what it has already */
static int count, darkens, solid, area[4];            /* what waits to be drawn, all in one way: does it take away light? where may it draw? */
static PFNGLACTIVETEXTUREPROC found_active;
static SDL_Window *window;
static GLuint program, show_program, memory, target, target_frame, corners, corners_array, sorted_corners, sorted_array, ways_texture, empty_array, shown_dots, shown_words;
static GLuint darkness;                         /* the light table (darkness_bring) */
static GLint at_part, at_again, at_from, at_finer, at_far, home_from;
static float across = 1;                       /* the new picture's dots across, for one of its dots down: more for a wide one */
static int covered;                             /* the next program's picture lies where this one still seems to be seen */
static int wide_now, wide_shown, world_here, world_finished;      /* the world is in this picture; the effects are too */
static int works, on, scale, most_scale, most_wide, drawn[4], anything_drawn;       /* drawn: where the console's picture has changed by drawing, and memory has not */

EITHER_SIDE int render_on(void) { return on; }

/* ---- the shape ---- */

#define OWN 1.6f                                /* 384 x 240 */

static GLuint texture(int smooth);
static void flush(void), scene_close(void), record_begin(void), record_end(void), records_forget(void);
static int recording, world_faces, thing_faces;
static float shape(void) {                      /* across / down */
    static const float shapes[] = {0, OWN, 16 / 9.0f, 21 / 9.0f, 32 / 9.0f, 4 / 3.0f};
    int w, h;
    float a = shapes[settings.aspect];
    if (!a) {
        SDL_GetWindowSizeInPixels(window, &w, &h);
        a = h ? w / (float)h : OWN;
        a = a < OWN ? OWN : a > 32 / 9.0f ? 32 / 9.0f : a;
    }
    return a;
}

/* ---- what lies over the picture ----
 *
 * The settings menu and the two small displays are drawn on 480 x 270 dots (port/host/pixel.c). The graphics chip makes them as large as the window: for the processor that was too much in a large one. */
static struct { unsigned dots[LAYER_HIGH][LAYER_WIDE]; GLuint t; int is, x, y, w, h; } layers[LAYERS];
static int layers_dark;
static GLuint layer_program, dark_dot;

void render_layer(int n, const unsigned *dots, int x, int y, int w, int h) {
    int new = !layers[n].t;
    if (new) {
        layers[n].t = texture(0);
    }
    if (new || memcmp(layers[n].dots, dots, sizeof layers[n].dots)) {
        memcpy(layers[n].dots, dots, sizeof layers[n].dots);
        gl_BindTexture(GL_TEXTURE_2D, layers[n].t);
        gl_PixelStorei(GL_UNPACK_ALIGNMENT, 4);
        gl_TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, LAYER_WIDE, LAYER_HIGH, 0, GL_RGBA, GL_UNSIGNED_BYTE, dots);
    }
    layers[n].is = 1;
    layers[n].x = x;
    layers[n].y = y;
    layers[n].w = w;
    layers[n].h = h;
}
void render_layer_dark(void) { layers_dark = 1; }

static void put(GLuint t, float x0, float y0, float x1, float y1);
static void layers_show(int wide, int high) {
    int n;
    gl_Enable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    gl_BlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    if (layers_dark) {
        static const unsigned char dark[4] = {0, 0, 0, 110};
        if (!dark_dot) {
            dark_dot = texture(0);
            gl_TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, dark);
        }
        gl_Viewport(0, 0, wide, high);
        glUseProgram(show_program);
        put(dark_dot, 0, 0, 1, 1);
    }
    for (n = 0; n < LAYERS; n++) {
        if (layers[n].is && layers[n].w > 1 && layers[n].h > 1) {
            gl_Viewport(layers[n].x, high - layers[n].y - layers[n].h, layers[n].w, layers[n].h);
            glUseProgram(layer_program);
            glUniform4f(glGetUniformLocation(layer_program, "at"), layers[n].x, high - layers[n].y, layers[n].w, layers[n].h);
            gl_BindTexture(GL_TEXTURE_2D, layers[n].t);
            gl_DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        }
        layers[n].is = 0;
    }
    layers_dark = 0;
    gl_Disable(GL_BLEND);
}

static float squeeze(void) { return on ? 1 / across : 1; }
EITHER_SIDE int render_squeeze(void) { return (int)(squeeze() * 4096 + 0.5f); }
EITHER_SIDE void render_wide(int is) {
    if (on) {
        flush();
        if (!recording) {
            scene_close();
        }
    }
    record_end();
    wide_now = is;
    world_here = world_finished = world_faces = thing_faces = 0;
    if (is && on) {
        record_begin();
    }
}
void render_shown(void) {
    wide_shown = wide_now;
    covered = 0;
    if (!wide_now) {
        records_forget();
    }
}

static int flat_group, flat_down;               /* flat_down: so many dots lower than the game has it */
/* Something flat in a wide picture: x0 and x1 are where it is across. Returns how often it has to be drawn, 512 dots apart (the sky goes round). */
static int put_flat(const void *words, float *x, int count, int textured, float *apart) {
    float by = squeeze(), left = area[0] < 384 ? 0 : 384, least = 9999, most = -9999, middle;
    int i, group, at;
    *apart = 0;
    flat_group = flat_down = 0;
    if (!wide_now) {
        return 1;
    }
    for (i = 0; i < count; i++) {
        least = x[i] < least ? x[i] : least;
        most = x[i] > most ? x[i] : most;
    }
    if (most - least >= 384) {                  /* all over the picture: a fade, what is behind the world */
        return 1;
    }
    at = (int)(least - left);
    group = render_group(words, &at, &flat_down);
    flat_group = group == GROUP_SKY ? SKY : group == GROUP_FAR ? SKY_FIGURE : 0;
    if (group == GROUP_NOT || group <= GROUP_SHADE && (at + most - least <= 0 || at >= 384)) {
        return 0;                               /* what was not in the console's picture is not to be seen beside it */
    }
    middle = group == GROUP_LEFT ? 0 : 192;
    for (i = 0; i < count; i++) {
        float is = x[i] - least + at;
        if (textured && group != GROUP_SHADE || is > 0 && is < 384) {   /* a shade that goes to the edge still does */
            is = middle + (is - middle) * by;
        }
        x[i] = left + is;
    }
    if (group == GROUP_SKY) {
        *apart = 512 * by;
        return 3;
    }
    return 1;
}

#define VERSION "#version 330 core\n"
static GLuint shader(GLenum kind, const char *more, const char *text) {      /* more: goes behind the text's first line */
    GLuint s = glCreateShader(kind);
    GLint good;
    const char *const parts[3] = {VERSION, more, text + sizeof VERSION - 1};
    glShaderSource(s, 3, (const GLchar *const *)parts, 0);
    glCompileShader(s);
    glGetShaderiv(s, GL_COMPILE_STATUS, &good);
    if (!good) {
        char why[2000];
        glGetShaderInfoLog(s, sizeof why, 0, why);
        host_log("shader: %s", why);
        works = 0;
    }
    return s;
}

static GLuint make_program(const char *more, const char *vertex, const char *fragment) {
    GLuint p = glCreateProgram();
    GLint good;
    glAttachShader(p, shader(GL_VERTEX_SHADER, "", vertex));
    glAttachShader(p, shader(GL_FRAGMENT_SHADER, more, fragment));
    glLinkProgram(p);
    glGetProgramiv(p, GL_LINK_STATUS, &good);
    if (!good) {
        char why[2000];
        glGetProgramInfoLog(p, sizeof why, 0, why);
        host_log("shaders: %s", why);
        works = 0;
    }
    return p;
}

static GLuint texture(int smooth) {
    GLuint t;
    gl_GenTextures(1, &t);
    gl_BindTexture(GL_TEXTURE_2D, t);
    gl_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    gl_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    gl_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

/* ---- drawing ---- */

static int target_wide;                         /* 1,024 dots of the console */
static void scissor(int x, int y, int w, int h, int left) {
    int from = (int)(x * across * scale + 0.5f), to = (int)((x + w) * across * scale + 0.5f);
    gl_Scissor(from - (int)(left * across * scale + 0.5f), y * scale, to - from, h * scale);
}

/* ---- the scene ----
 *
 * A picture of the game (384 x 240, in one of two places of video memory) is drawn into a place of its own, with several samples for a dot, more steps of
 * color, and the distance of what is seen. When the world is finished and the first of what lies flat over it comes, the effects are worked in; when the
 * picture is needed, it goes to where the console has it. */

static GLuint scene_frame, scene_buffers[2], copy_frame, copy_color, copy_depth, shade_frame, shade, corners_program, world_program, home_program, television_program, film_program;
static int scene_is = -1, scene_wide, samples, most_samples;       /* scene_is: 0 or 384 = the place that is being drawn; -1 = none */
static void put(GLuint t, float x0, float y0, float x1, float y1);
static void flush(void);

static void one_way(GLuint frame, int w, int h) {
    glBindFramebuffer(GL_FRAMEBUFFER, frame);
    gl_Viewport(0, 0, w, h);
    gl_Disable(GL_SCISSOR_TEST);
    gl_Disable(GL_BLEND);
    gl_Disable(GL_DEPTH_TEST);
    gl_Disable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    glBindVertexArray(empty_array);
}

/* The scene as it is, one sample for a dot. */
static void scene_copy(int depth) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, scene_frame);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, copy_frame);
    gl_Disable(GL_SCISSOR_TEST);
    glBlitFramebuffer(0, 0, scene_wide, 240 * scale, 0, 0, scene_wide, 240 * scale, GL_COLOR_BUFFER_BIT | (depth ? GL_DEPTH_BUFFER_BIT : 0), GL_NEAREST);
}

static void with(int unit, GLuint t) {
    found_active(GL_TEXTURE0 + unit);
    gl_BindTexture(GL_TEXTURE_2D, t);
    found_active(GL_TEXTURE0);
}

/* A picture of the game is written down when it is drawn, so that it can be drawn again (between.c). */
typedef struct { int kind, first, count, darkens, solid, area[4]; unsigned color; } Step;
enum { DRAW, EFFECTS, FILL };
typedef struct { Corner *corners; Step *steps; int count, room, step_count, step_room, half, there; Moment moment; GLuint memory, buffer, array; int sky, figure; float figure_at; } Record;
static Record records[3];                       /* the last two, and room for the next one */
static int record_now, paired;      /* records[record_now]: the last one, or the one that is being written */
static Record *record_last(int before) { return &records[(record_now + 3 - before - recording) % 3]; }      /* 0 = the last whole one, 1 = the one before it */
static double clock_now;                        /* in the console's pictures */

static Step *step(int kind) {
    Record *r = &records[record_now];
    Step *s;
    if (r->step_count == r->step_room) {
        r->step_room = r->step_room * 2 + 100;
        r->steps = SDL_realloc(r->steps, r->step_room * sizeof *r->steps);
    }
    s = &r->steps[r->step_count++];
    memset(s, 0, sizeof *s);
    s->kind = kind;
    return s;
}

static void draw_waiting(void);
static int signed11(int v);

/* The effects, over what has been drawn of the world. */
static void world_effects(void) {
    int corners_dark = settings.corners;
    if (recording) {
        if (world_here && !world_finished) {
            world_finished = 1;
            step(EFFECTS);
        }
        return;
    }
    if (scene_is < 0 || !world_here || world_finished) {
        return;
    }
    world_finished = 1;
    if (!corners_dark && !settings.edges && !settings.grain && !settings.deeper && !settings.colors_apart) {
        return;
    }
    scene_copy(corners_dark);
    if (corners_dark) {
        one_way(shade_frame, (scene_wide + 1) / 2, (240 * scale + 1) / 2);
        glUseProgram(corners_program);
        glUniform4f(glGetUniformLocation(corners_program, "lens"), 1.0f / scale, 1.0f / scale, scene_wide / 2.0f / scale, 384 * render_view_by());
        glUniform2f(glGetUniformLocation(corners_program, "reach"), 52, scale);
        gl_BindTexture(GL_TEXTURE_2D, copy_depth);
        gl_DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    one_way(scene_frame, scene_wide, 240 * scale);
    glUseProgram(world_program);
    with(1, copy_depth);
    with(2, shade);
    glUniform4f(glGetUniformLocation(world_program, "looks"), corners_dark / 100.0f, settings.edges / 100.0f, settings.grain / 100.0f, settings.deeper / 100.0f);
    glUniform4f(glGetUniformLocation(world_program, "more"), settings.colors_apart / 100.0f, scale, 0, 0);
    glUniform1i(glGetUniformLocation(world_program, "seed"), (int)(clock_now * 0.4));
    gl_BindTexture(GL_TEXTURE_2D, copy_color);
    gl_DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void world_done(void) {
    if (world_here && !world_finished) {
        flush();
        world_effects();
    }
}

/* The scene goes where the console has it. */
static void scene_close(void) {
    int at;
    if (scene_is < 0) {
        return;
    }
    world_effects();
    at = scene_is;
    scene_is = -1;
    scene_copy(0);
    one_way(target_frame, 0, 0);
    gl_Viewport(at / 384 * scene_wide, 0, scene_wide, 240 * scale);
    glUseProgram(home_program);
    glUniform4f(home_from, 0, 0, 1, 1);
    gl_BindTexture(GL_TEXTURE_2D, copy_color);
    gl_DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void scene_open(int at) {
    if (scene_is == at) {
        return;
    }
    scene_close();
    scene_is = at;
    one_way(scene_frame, scene_wide, 240 * scale);
    gl_ClearDepth(0);
    gl_DepthMask(1);
    gl_Clear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(show_program);
    put(target, at / 1024.0f, 0, (at + 384) / 1024.0f, 240 / 512.0f);
}

static void scene_close_for(int x, int y, int w, int h) {      /* something else is done to this part of the memory */
    if (scene_is >= 0 && x < scene_is + 384 && x + w > scene_is && y < 240 && y + h > 0) {
        scene_close();
    }
}

static void waiting_place(Record *r) {
    if (r->count + MOST > r->room) {
        r->room = r->count * 3 / 2 + MOST;
        r->corners = SDL_realloc(r->corners, r->room * sizeof *r->corners);
    }
    waiting = r->corners + r->count;
}

static void flush(void) {
    int left = area[0] < 384 ? 0 : 384;
    if (!count) {
        return;
    }
    if (recording) {
        Record *r = &records[record_now];
        Step *s = step(DRAW);
        s->first = r->count;
        s->count = count;
        s->darkens = darkens;
        s->solid = solid;
        memcpy(s->area, area, sizeof area);
        r->count += count;
        count = 0;
        waiting_place(r);
        return;
    }
    if (area[2] == 1023) {                      /* only loaded pictures: render_loaded has seen to the scene */
    } else if (area[0] <= area[2] && area[2] < left + 384 && area[1] >= 0 && area[3] < 240) {
        scene_open(left);
    } else {
        scene_close_for(area[0], area[1], area[2] - area[0] + 1, area[3] - area[1] + 1);
    }
    draw_waiting();
}

/* The faces of a buffer from the last one to the first. The game goes from far to near; so what is near comes first, and the graphics chip has no work with what lies behind it. Where two are equally
 * near, the game's later one is seen as before: it comes first now, and only what is nearer than it covers it. */
static GLuint backwards;
static int backwards_has;
static void draw_backwards(int first, int count) {
    if (backwards_has < first + count) {
        int n = backwards_has = (first + count + 2999) / 3000 * 3000 * 2, i;
        unsigned *order = SDL_malloc(n * sizeof *order);
        for (i = 0; i < n; i++) {
            order[i] = n - 3 - i / 3 * 3 + i % 3;
        }
        if (!backwards) {
            glGenBuffers(1, &backwards);
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, backwards);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, n * sizeof *order, order, GL_STATIC_DRAW);
        SDL_free(order);
    }
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, backwards);      /* (belongs to the array of corners) */
    gl_DrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, (const void *)((backwards_has - first - count) * sizeof(unsigned)));
}

/* Draws what is in the buffer of corners, all in one way. parts: 1 = what is solid, 2 = what one can see through, 3 = both; SOLID_FIRST = what is solid, and nothing depends on the order */
#define SOLID_FIRST 4
static const float in_place[4];
static void draw(int first, int count, int darkens, int solid, const int area[4], GLuint memory, int parts, GLuint array, const float again[4]) {
    int left = scene_is >= 0 && area[0] >= scene_is && area[2] < scene_is + 384 && area[3] < 240 ? scene_is : -1;
    float reach = settings.reach && !settings.dark_now ? render_reach() : 1e6f;
    glBindFramebuffer(GL_FRAMEBUFFER, left < 0 ? target_frame : scene_frame);
    gl_Viewport(left < 0 ? 0 : -left / 384 * scene_wide, 0, target_wide, 512 * scale);
    gl_Enable(GL_SCISSOR_TEST);
    scissor(area[0], area[1], area[2] - area[0] + 1, area[3] - area[1] + 1, left < 0 ? 0 : left);
    if (left < 0 || !solid) {
        gl_Disable(GL_DEPTH_TEST);
    } else {
        gl_Enable(GL_DEPTH_TEST);               /* with the console's order the distance is only written down */
        gl_DepthFunc(parts == SOLID_FIRST ? GL_GREATER : settings.depth ? GL_GEQUAL : GL_ALWAYS);
        gl_DepthMask(1);
    }
    if (left >= 0 && samples > 1) {
        gl_Enable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    } else {
        gl_Disable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    }
    /* The vertex program gives a distance that is never less than the true one, which the fragment program writes. So what is covered can be left out before that one runs. */
    gl_Enable(GL_CLIP_DISTANCE0);
    gl_Enable(GL_DEPTH_CLAMP);
    gl_Enable(GL_POLYGON_OFFSET_FILL);
    gl_PolygonOffset(2, 4);
    if (parts == SOLID_FIRST) {
        gl_Disable(GL_BLEND);
    } else {
        gl_Enable(GL_BLEND);
    }
    glUseProgram(program);
    with(1, darkness);
    gl_BindTexture(GL_TEXTURE_2D, memory);
    glBindVertexArray(array);
    glUniform4f(at_again, again[0], again[1], again[2], again[3]);
    glBlendEquation(GL_FUNC_ADD);
    gl_BlendFunc(GL_ONE, GL_SRC1_COLOR);
    glUniform3i(at_finer, settings.finer, left >= 0 && samples > 1, settings.smooth_pictures);
    glUniform4f(at_far, render_fog_bend(), 1 / reach, 5, 0);   /* the Saturn's light never ends: over the last fifth it does */
    if (parts & (1 | SOLID_FIRST)) {
        glUniform1i(at_part, darkens || solid == 1 ? 1 : 0);
        if (parts == SOLID_FIRST) {
            draw_backwards(first, count);
        } else {
            gl_DrawArrays(GL_TRIANGLES, first, count);
        }
    }
    if (parts & 2 && (darkens || solid == 1)) {                /* what one can see through does not cover what comes after it */
        gl_DepthMask(0);
        if (darkens) {
            glBlendEquation(GL_FUNC_REVERSE_SUBTRACT);
            gl_BlendFunc(GL_ONE, GL_ONE);
        }
        glUniform1i(at_part, 2);
        gl_DrawArrays(GL_TRIANGLES, first, count);
        gl_DepthMask(1);
    }
    gl_Disable(GL_CLIP_DISTANCE0);
    gl_Disable(GL_DEPTH_CLAMP);
    gl_Disable(GL_POLYGON_OFFSET_FILL);
}

static void bring_corners(GLuint buffer, const Corner *c, int n) {
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, n * sizeof *c, c, GL_STREAM_DRAW);
}

static void draw_waiting(void) {
    if (count) {
        bring_corners(corners, waiting, count);
        draw(0, count, darkens, solid, area, memory, 3, corners_array, in_place);
        count = 0;
    }
}

/* ---- the town's sky ----
 *
 * The game has a band of clouds, 512 x 64 dots, that goes once around the player, and the tower as another flat picture that moves with the camera. With looking
 * up both have to stand in the world. The band goes around five times: so its dots are as large as they were when one looks at it. Above it the sky fades to
 * black. The tower is far away in its own direction. */
static unsigned char sky_dots[64][512][4], figure_dots[128][80][4];
static GLuint sky_texture, figure_texture, sky_program, figure_program;

static void tile_dots(const unsigned *quad, unsigned char *to, int step) {      /* 8 x 8 dots with 256 colors */
    const unsigned char *b = (const unsigned char *)(quad + 1);
    int u = b[8], v = b[9], table = quad[3] >> 16, page = quad[5] >> 16, x, y, k, raw = b[3] & 1;
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            int at = gpu_vram[((page >> 4 & 1) * 256 + (v + y & 255)) * 1024 + ((page & 15) * 64 + ((u + x & 255) >> 1) & 1023)] >> ((u + x) & 1) * 8 & 255;
            unsigned c = gpu_vram[(table >> 6 & 511) * 1024 + ((table & 63) * 16 + at & 1023)];
            unsigned char *d = to + y * step + x * 4;
            for (k = 0; k < 3; k++) {
                int light = (c >> k * 5 & 31) * 255 / 31 * (raw ? 128 : b[k]) / 128;
                d[k] = light > 255 ? 255 : light;
            }
            d[3] = c ? 255 : 0;
        }
    }
}

static void sky_take(Record *r) {
    const Sky *sky = render_sky_there();
    int i;
    r->sky = sky->there;
    r->figure = sky->there && sky->figure;
    r->figure_at = sky->figure_at;
    if (!r->sky) {
        return;
    }
    for (i = 0; i < 512; i++) {                 /* by their order: where they are on the picture and how far the game says it has scrolled do not belong to the same moment */
        const unsigned *quad = WIDEN(const unsigned *, sky->tiles) + i * 10;
        int x = i % 64 * 8, y = i / 64 * 8, k;
        unsigned char eight[8][8][4];
        tile_dots(quad, eight[0][0], 32);
        for (k = 0; k < 64; k++) {
            memcpy(sky_dots[y + k / 8][x + k % 8 & 511], eight[k / 8][k % 8], 4);
        }
    }
    for (i = 0; i < 160 && r->figure; i++) {
        tile_dots(WIDEN(const unsigned *, sky->figure) + i * 10, figure_dots[i / 10 * 8][i % 10 * 8], sizeof figure_dots[0]);
    }
    gl_PixelStorei(GL_UNPACK_ALIGNMENT, 4);
    if (!sky_texture) {
        sky_texture = texture(1);
        gl_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        figure_texture = texture(1);
    }
    gl_BindTexture(GL_TEXTURE_2D, sky_texture);
    gl_TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 512, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, sky_dots);
    if (r->figure) {
        gl_BindTexture(GL_TEXTURE_2D, figure_texture);
        gl_TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 80, 128, 0, GL_RGBA, GL_UNSIGNED_BYTE, figure_dots);
    }
}

static void sky_draw(const Record *r, const Eye *eye, float figure_at) {
    int smooth = settings.smooth_pictures ? GL_LINEAR : GL_NEAREST;
    float d, back[9], a = figure_at / 57.29578f;
    const float (*m)[3] = eye->m;
    int i, k;
    GLuint p;
    d = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    if (!d) {
        return;
    }
    for (i = 0; i < 3; i++) {                   /* from the camera to the world */
        for (k = 0; k < 3; k++) {
            int q = (k + 1) % 3, w = (k + 2) % 3, e = (i + 1) % 3, f = (i + 2) % 3;
            back[i * 3 + k] = (m[q][e] * m[w][f] - m[q][f] * m[w][e]) / d;
        }
    }
    one_way(scene_frame, scene_wide, 240 * scale);
    for (i = 0; i < 1 + r->figure; i++) {
        p = i ? figure_program : sky_program;
        glUseProgram(p);
        glUniform4f(glGetUniformLocation(p, "from"), 0, 0, 1, 1);
        for (k = 0; k < 3; k++) {
            static const char *const names[] = {"back0", "back1", "back2"};
            glUniform4f(glGetUniformLocation(p, names[k]), back[k * 3], back[k * 3 + 1], back[k * 3 + 2], 0);
        }
        glUniform4f(glGetUniformLocation(p, "lens"), across * scale, scale, 192 , 120);
        glUniform4f(glGetUniformLocation(p, "tower"), sinf(a), cosf(a), 0, 0);
        gl_BindTexture(GL_TEXTURE_2D, i ? figure_texture : sky_texture);
        gl_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, i ? smooth : GL_LINEAR);
        gl_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, i ? smooth : GL_LINEAR);
        if (i) {
            gl_Enable(GL_BLEND);
            glBlendEquation(GL_FUNC_ADD);
            gl_BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        gl_DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    gl_Disable(GL_BLEND);
}

static void records_forget(void) { records[0].there = records[1].there = records[2].there = 0; }

/* How dark it is at a distance, for the shader: the game's own table. */
static void darkness_bring(void) {
    static float now[256];
    float table[256];
    int i;
    for (i = 0; i < 256; i++) {
        table[i] = render_darkness(i * 4.0f);
    }
    if (!darkness) {
        darkness = texture(0);
    } else if (!memcmp(now, table, sizeof now)) {
        return;
    }
    memcpy(now, table, sizeof now);
    gl_BindTexture(GL_TEXTURE_2D, darkness);
    gl_PixelStorei(GL_UNPACK_ALIGNMENT, 4);
    gl_TexImage2D(GL_TEXTURE_2D, 0, GL_R32F, 256, 1, 0, GL_RED, GL_FLOAT, table);
}

static void corners_make(GLuint *buffer, GLuint *array);
static void record_begin(void) {
    record_now = (record_now + 1) % 3;
    records[record_now].count = records[record_now].step_count = records[record_now].there = 0;
    recording = 1;
    waiting_place(&records[record_now]);
}

static void record_end(void) {
    Record *r = &records[record_now];
    if (!recording) {
        return;
    }
    recording = 0;
    waiting = waiting_own;
    paired = 0;
    if (!r->step_count) {
        return;
    }
    r->half = gpu_ds.area_x1 < 384 ? 0 : 384;
    if (!r->memory) {
        r->memory = texture(0);
        gl_TexImage2D(GL_TEXTURE_2D, 0, GL_R16UI, 1024, 512, 0, GL_RED_INTEGER, GL_UNSIGNED_SHORT, 0);
    }
    gl_BindTexture(GL_TEXTURE_2D, r->memory);   /* the game loads the next pictures before this one has been seen */
    gl_PixelStorei(GL_UNPACK_ALIGNMENT, 2);
    gl_TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 1024, 512, GL_RED_INTEGER, GL_UNSIGNED_SHORT, gpu_vram);
    if (!r->buffer) {
        corners_make(&r->buffer, &r->array);
    }
    bring_corners(r->buffer, r->corners, r->count);        /* once: the graphics chip puts them where they are between two pictures */
    moment_take(&r->moment, video_blanks() + 1);
    sky_take(r);
    darkness_bring();
    r->there = 1;
}

/* What one can see through, the farthest first. The game goes by the nearest or the farthest corner of a face and by whole models, which is too rough where
 * one lies behind another. */
typedef struct { float away; int first, count, step, order; } Pane;

static int compare_panes(const void *a, const void *b) {
    const Pane *p = a, *q = b;
    return p->away != q->away ? (p->away < q->away ? 1 : -1) : p->order - q->order;
}

static void draw_see_through(const Record *r, int from, int end, const Way *ways, const float again[4]) {
    static Pane *panes;
    static Corner *sorted;
    static int pane_room, room;
    int i, k, n = 0, all = 0, at;
    for (i = from; i < end; i++) {
        const Step *s = &r->steps[i];
        for (k = s->first; (s->darkens || s->solid == 1) && k < s->first + s->count; n++) {
            const Corner *c = &r->corners[k];
            Pane *p;
            int m = 0;
            if (n == pane_room) {
                pane_room = pane_room * 2 + 500;
                panes = SDL_realloc(panes, pane_room * sizeof *panes);
            }
            p = &panes[n];
            p->away = 0;
            p->first = k;
            p->step = i;
            p->order = n;
            while (k < s->first + s->count && m < 6 && r->corners[k].front[1] == c->front[1]) {     /* the corners of one face */
                const Corner *o = &r->corners[k];
                if (o->job && o->job < again[0]) {
                    const Way *w = &ways[o->job];
                    p->away += (w->m[2][0] * o->at[0] + w->m[2][1] * o->at[1] + w->m[2][2] * o->at[2] + w->t[2]) / 64;
                } else {
                    p->away += o->z;
                }
                k++;
                m++;
            }
            p->away = p->away / m - c->front[0];
            p->count = m;
            all += m;
        }
    }
    if (!n) {
        return;
    }
    if (room < all) {
        room = all * 2;
        sorted = SDL_realloc(sorted, room * sizeof *sorted);
    }
    qsort(panes, n, sizeof *panes, compare_panes);
    for (i = at = 0; i < n; i++) {
        memcpy(sorted + at, r->corners + panes[i].first, panes[i].count * sizeof *sorted);
        panes[i].first = at;
        at += panes[i].count;
    }
    bring_corners(sorted_corners, sorted, all);
    for (i = 0; i < n; i = k) {
        const Step *s = &r->steps[panes[i].step];
        for (k = i + 1; k < n && r->steps[panes[k].step].darkens == s->darkens && !memcmp(r->steps[panes[k].step].area, s->area, sizeof s->area); k++) {
        }
        draw(panes[i].first, (k < n ? panes[k].first : all) - panes[i].first, s->darkens, 1, s->area, r->memory, 2, sorted_array, again);
    }
}

/* The last picture of the game again, as it is now between it and the one before. */
static void draw_again(void) {
    static Way *ways;
    static float (*rows)[4];
    static int way_room;
    Record *r = record_last(0), *was = record_last(1);
    double long_one = r->moment.at - was->moment.at;
    float part = !settings.motion || !was->there || long_one <= 0 || long_one > 8 ? 1 : (float)((clock_now - r->moment.at) / long_one), sky[2], by = squeeze(), again[4] = {0};
    Lead lead = {0, 0, 0, walk_steepest()};
    Eye seen = r->moment.eye;
    int i, k, sky_drawn = !r->sky, state[3] = {recording, world_here, world_finished};     /* (the next one may just be coming) */
    recording = 0;
    part = part < 0 ? 0 : part > 1 ? 1 : part;
    if (way_room < r->moment.count) {
        way_room = r->moment.count + 1000;
        ways = SDL_realloc(ways, way_room * sizeof *ways);
        rows = SDL_realloc(rows, (way_room + 256) * 4 * sizeof *rows);
    }
    if (settings.motion && r->moment.eye.is) {
        float turned, looked;
        controls_mouse(&turned, &looked);
        walk_mouse(&lead.turned, &lead.looked);
        lead.turned += turned;
        lead.looked += looked;
        lead.is = lead.turned != r->moment.eye.turned || lead.looked != r->moment.eye.looked || part < 1;
    }
    if (r->moment.eye.is && !paired) {
        moment_pair(&was->moment, &r->moment);
        paired = 1;
    }
    if (r->moment.eye.is && r->moment.count) {
        moment_between(&was->moment, &r->moment, part, &lead, ways, sky, &seen);
        for (i = 0; i < r->moment.count; i++) {
            const Way *w = &ways[i];
            float (*to)[4] = &rows[i * 4];
            for (k = 0; k < 3; k++) {
                memcpy(to[k], w->m[k], sizeof w->m[k]);
                to[k][3] = w->t[k];
            }
            to[3][0] = w->h;
            to[3][1] = w->x;
            to[3][2] = w->y;
            to[3][3] = 0;
        }
        with(3, ways_texture);
        found_active(GL_TEXTURE3);
        gl_PixelStorei(GL_UNPACK_ALIGNMENT, 4);
        gl_TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 1024, (r->moment.count + 255) / 256, GL_RGBA, GL_FLOAT, rows);
        found_active(GL_TEXTURE0);
        again[0] = r->moment.count;
        again[1] = r->half;
        again[2] = sky[0] * by;
        again[3] = sky[1] * by;
    }
    world_here = world_finished = 0;
    scene_is = -1;
    scene_open(r->half);
    for (i = 0; i < r->step_count; i++) {
        const Step *s = &r->steps[i];
        if (s->kind == DRAW && s->solid && !sky_drawn) {
            sky_drawn = 1;
            sky_draw(r, &seen, was->there && was->figure && !(fabsf(was->figure_at - r->figure_at) > 5) ? was->figure_at + (r->figure_at - was->figure_at) * part : r->figure_at);
        }
        if (s->kind == DRAW && s->solid && settings.depth) {
            /* The world: all that is solid first, whatever the game's order, then what one can see through. */
            int k, end = i;
            while (end < r->step_count && r->steps[end].kind == DRAW && r->steps[end].solid) {
                end++;
            }
            for (k = end - 1; k >= i; k--) {
                draw(r->steps[k].first, r->steps[k].count, r->steps[k].darkens, r->steps[k].solid, r->steps[k].area, r->memory, SOLID_FIRST, r->array, again);
            }
            draw_see_through(r, i, end, ways, again);
            i = end - 1;
        } else if (s->kind == DRAW) {
            draw(s->first, s->count, s->darkens, s->solid, s->area, r->memory, 3, r->array, again);
        } else if (s->kind == EFFECTS) {
            world_here = 1;
            world_finished = 0;
            world_effects();
        } else {
            glBindFramebuffer(GL_FRAMEBUFFER, scene_frame);
            gl_Disable(GL_SCISSOR_TEST);
            gl_ClearColor((s->color & 255) / 255.0f, (s->color >> 8 & 255) / 255.0f, (s->color >> 16 & 255) / 255.0f, 1);
            gl_Clear(GL_COLOR_BUFFER_BIT);
        }
    }
    world_here = 0;
    scene_close();
    recording = state[0];
    world_here = state[1];
    world_finished = state[2];
}

/* Video memory for the graphics chip: one area is brought up to date. */
static void bring(int x, int y, int w, int h) {
    if (x < 0 || y < 0 || x + w > 1024 || y + h > 512) {
        x = y = 0;
        w = 1024;
        h = 512;
    }
    gl_BindTexture(GL_TEXTURE_2D, memory);
    gl_PixelStorei(GL_UNPACK_ALIGNMENT, 2);
    gl_PixelStorei(GL_UNPACK_ROW_LENGTH, 1024);
    gl_TexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, GL_RED_INTEGER, GL_UNSIGNED_SHORT, gpu_vram + y * 1024 + x);
    gl_PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
}

/* The way of drawing for what comes next. Taking light away cannot be in one go with the rest, as one thing may lie over another. */
static void begin(int through, int kind, int corners_needed, int in_world) {
    int dark = through && kind == 2, is = in_world ? through ? 1 : 2 : 0;
    if (count && (count + corners_needed > MOST || dark != darkens || is != solid || (dark && darkens) || memcmp(area, &gpu_ds.area_x1, sizeof area))) {
        flush();
    }
    darkens = dark;
    solid = is;
    memcpy(area, &gpu_ds.area_x1, sizeof area);
}

/* Pictures out of what has been drawn itself: the console's own drawing is taken. */
static void check_drawn(int x, int y, int w) {
    if (anything_drawn && x <= drawn[2] && x + w > drawn[0] && y <= drawn[3] && y + 256 > drawn[1]) {
        flush();
        bring(drawn[0], drawn[1], drawn[2] - drawn[0] + 1, drawn[3] - drawn[1] + 1);
        anything_drawn = 0;
    }
}

static void note_drawn(void) {
    if (!anything_drawn) {
        memcpy(drawn, &gpu_ds.area_x1, sizeof drawn);
        anything_drawn = 1;
        return;
    }
    drawn[0] = drawn[0] < gpu_ds.area_x1 ? drawn[0] : gpu_ds.area_x1;
    drawn[1] = drawn[1] < gpu_ds.area_y1 ? drawn[1] : gpu_ds.area_y1;
    drawn[2] = drawn[2] > gpu_ds.area_x2 ? drawn[2] : gpu_ds.area_x2;
    drawn[3] = drawn[3] > gpu_ds.area_y2 ? drawn[3] : gpu_ds.area_y2;
}

static void picture_of(Corner *c, unsigned page, unsigned table) {
    int depth = page >> 7 & 3;
    c->place[0] = (page & 15) * 64;
    c->place[1] = (page >> 4 & 1) * 256;
    c->place[2] = (table & 63) * 16;
    c->place[3] = table >> 6 & 511;
    c->how[0] |= TEXTURED | (depth > 2 ? 2 : depth) << 8;
    c->how[1] = gpu_ds.window;
    check_drawn(c->place[0], c->place[1], depth == 0 ? 64 : depth == 1 ? 128 : 256);
}

static int signed11(int v) { return (int)((unsigned)v << 21) >> 21; }

int render_polygon(const unsigned *w) {
    static const int order[6] = {0, 1, 2, 1, 3, 2};
    unsigned op = *w >> 24, page = gpu_ds.mode, table = 0;
    int plain = 0, n = op & 8 ? 4 : 3, each = 1 + (op >> 2 & 1) + (op >> 4 & 1), i, k, first = op & 16 ? 0 : 1, all = 1, lit = settings.saturn_light != 0, dots = 1;
    Corner c[4];
    const Exact *exact[4], *color[4], *dot[4];
    Eye eye;
    unsigned char least[2] = {255, 255}, most[2] = {0, 0};
    if (!on) {
        return 0;
    }
    if (recording && !(world_faces & 255)) {
        video_breathe();
    }
    memset(c, 0, sizeof c);
    for (i = 0; i < n; i++) {
        const unsigned *at = w + first + i * each + (first ? 0 : 1);
        /* flat: color, then places; shaded: color and place in turns. A picture's word follows its place. */
        const unsigned *own = first ? w : w + i * each;
        memcpy(c[i].color, own, 3);
        c[i].x = signed11(signed11(*at & 0xffff) + gpu_ds.ofs_x);
        c[i].y = signed11(signed11(*at >> 16) + gpu_ds.ofs_y);
        c[i].z = 1;
        exact[i] = exact_find(at, ~0u);
        color[i] = first ? 0 : exact_find(own, 0xffffff);
        all &= exact[i] != 0;
        lit &= color[i] != 0;
        if (op & 4) {
            const unsigned char *t = (const unsigned char *)(at + 1);
            for (k = 0; k < 2; k++) {
                least[k] = t[k] < least[k] ? t[k] : least[k];
                most[k] = t[k] > most[k] ? t[k] : most[k];
            }
            if (i == 0) {
                table = at[1] >> 16;
            } else if (i == 1) {
                page = at[1] >> 16;
            }
            dot[i] = exact_find(at + 1, 0xffff);
            dots &= dot[i] != 0;
        }
    }
    if (all && wide_now && !lit && !first && !(op & 4 && op & 1)) {
        for (plain = 1, i = 0; i < n; i++) {
            plain &= color[i] != 0;
        }
    }
    if (!all) {
        lit = 0;
    }
    if (!all) {
        world_done();
    }
    begin(op & 2, page >> 5 & 3, 18, all);
    world_here |= all && wide_now;
    world_faces += all;
    thing_faces += all && exact[0]->is.corner.level >= LEVEL_THINGS;
    c[0].how[0] = (op & 2 ? THROUGH : 0) | (page >> 5 & 3) << 3 | (op & 4 && op & 1 ? RAW : 0) | (lit ? SATURN : 0) | (all ? WORLD : 0) | (plain ? LIT : 0) | (n == 4 && (lit || plain) ? FOUR : 0);
    if (op & 4) {
        picture_of(c, page, table);
    }
    for (i = 0; i < n; i++) {
        const unsigned *at = w + first + i * each + (first ? 0 : 1);
        memcpy(c[i].place, c[0].place, sizeof c[0].place);
        c[i].how[0] = c[0].how[0];
        c[i].how[1] = c[0].how[1];
        if (all) {
            c[i].z = exact[i]->is.point.z / 64;
            c[i].x = exact[i]->is.point.x / 64 + gpu_ds.ofs_x * c[i].z;
            c[i].y = exact[i]->is.point.y / 64 + gpu_ds.ofs_y * c[i].z;
            memcpy(c[i].at, exact[i]->is.corner.at, sizeof c[i].at);
            c[i].job = exact[i]->is.corner.job;
            c[i].front[0] = exact_ways(&k, &eye)[c[i].job].kind == WAY_FACING ? 24 : 0;     /* a flat picture of something round: its feet are not to sink into the floor */
            /* What lies in one plane: exact.c. Creatures are flat pictures in several layers, all in one plane: there the later one is seen, as on the console, each a clear step before the last. The last part
             * only gives every face a number of its own. */
            c[i].front[1] = exact[0]->is.corner.level * 4e-6f + (exact[0]->is.corner.level >= LEVEL_THINGS ? thing_faces * 1e-6f : 0) + world_faces * 1e-9f;
        }
        if (lit || plain) {
            memcpy(c[i].raw, &color[i]->is.color.raw, 3);
            c[i].raw[3] = settings.dark_now ? 255 : 0;
            for (k = 0; k < 3; k++) {
                c[i].light[k] = color[i]->is.color.light[k] / 4096.0f;
            }
            for (k = 0; k < n; k++) {
                c[i].all[k] = color[k]->is.color.raw;
            }
            c[i].side[0] = i & 1;
            c[i].side[1] = i >> 1;
            c[i].light[3] = c[i].z;
        }
        if (op & 4) {
            const unsigned char *t = (const unsigned char *)(at + 1);
            if (dots) {
                c[i].u = dot[i]->is.dot.u;
                c[i].v = dot[i]->is.dot.v;
                c[i].how[2] = dot[i]->is.dot.least_u | dot[i]->is.dot.least_v << 8;
                c[i].how[3] = dot[i]->is.dot.most_u | dot[i]->is.dot.most_v << 8;
            } else {                            /* the last dot belongs to the picture as well */
                c[i].u = t[0] + (n == 4 ? t[0] == most[0] && most[0] > least[0] : 0.5f);
                c[i].v = t[1] + (n == 4 ? t[1] == most[1] && most[1] > least[1] : 0.5f);
                c[i].how[2] = least[0] | least[1] << 8;
                c[i].how[3] = most[0] | most[1] << 8;
            }
        }
    }
    if (all) {
        for (i = 0; i < (n == 4 ? 6 : 3); i++) {
            waiting[count++] = c[order[i]];
        }
    } else {
        float x[4], apart;
        int times;
        for (i = 0; i < n; i++) {
            x[i] = c[i].x;
        }
        times = put_flat(w, x, n, op & 4, &apart);
        for (k = 0; k < times; k++) {
            float move = times > 1 ? (k - 1) * apart : 0;
            for (i = 0; i < (n == 4 ? 6 : 3); i++) {
                waiting[count] = c[order[i]];
                waiting[count].job = flat_group;
                waiting[count++].x = x[order[i]] + move;
            }
        }
    }
    note_drawn();
    return all && wide_now;
}

static void four(const Corner *c, float x0, float y0, float x1, float y1, float u1, float v1) {
    int i;
    for (i = 0; i < 6; i++) {
        static const int order[6] = {0, 1, 2, 1, 3, 2};
        Corner *to = &waiting[count++];
        *to = *c;
        to->x = order[i] & 1 ? x1 : x0;
        to->y = order[i] & 2 ? y1 : y0;
        to->u = order[i] & 1 ? u1 : c->u;
        to->v = order[i] & 2 ? v1 : c->v;
    }
}

void render_rectangle(const unsigned *words, int w, int h) {
    unsigned op = *words >> 24;
    Corner c;
    if (!on || w <= 0 || h <= 0) {
        return;
    }
    memset(&c, 0, sizeof c);
    memcpy(c.color, words, 3);
    c.x = signed11(signed11(words[1] & 0xffff) + gpu_ds.ofs_x);
    c.y = signed11(signed11(words[1] >> 16) + gpu_ds.ofs_y);
    c.z = 1;
    world_done();
    begin(op & 2, gpu_ds.mode >> 5 & 3, 6, 0);
    c.how[0] = (op & 2 ? THROUGH : 0) | (gpu_ds.mode >> 5 & 3) << 3 | (op & 4 && op & 1 ? RAW : 0);
    if (op & 4) {
        c.u = words[2] & 255;
        c.v = words[2] >> 8 & 255;
        c.how[3] = 0xffff;
        picture_of(&c, gpu_ds.mode, words[2] >> 16);
    }
    {
        float x[2] = {c.x, c.x + w}, apart;
        if (put_flat(words, x, 2, op & 4, &apart)) {
            c.y += flat_down;
            four(&c, x[0], c.y, x[1], c.y + h, c.u + w, c.v + h);
        }
    }
    note_drawn();
}

/* A line is as wide as a dot of the console. */
void render_line(const int from[5], const int to[5], int through) {
    static const int order[6] = {0, 1, 2, 1, 3, 2};
    float x = to[0] - from[0], y = to[1] - from[1], side[2] = {0, 0};
    int i, k;
    if (!on || SDL_abs(to[0] - from[0]) >= 1024 || SDL_abs(to[1] - from[1]) >= 512) {
        return;
    }
    side[SDL_fabsf(x) >= SDL_fabsf(y)] = 0.5f;
    begin(through, gpu_ds.mode >> 5 & 3, 6, 0);
    for (i = 0; i < 6; i++) {
        const int *end = order[i] & 1 ? to : from;
        Corner *c = &waiting[count++];
        memset(c, 0, sizeof *c);
        c->x = end[0] + 0.5f + (order[i] & 2 ? side[0] : -side[0]);
        c->y = end[1] + 0.5f + (order[i] & 2 ? side[1] : -side[1]);
        c->z = 1;
        for (k = 0; k < 3; k++) {
            c->color[k] = end[2 + k];
        }
        c->how[0] = (through ? THROUGH : 0) | (gpu_ds.mode >> 5 & 3) << 3;
    }
    note_drawn();
}

void render_fill(int x, int y, int w, int h, unsigned color) {
    x &= 0x3f0;
    y &= 0x1ff;
    w = ((w & 0x3ff) + 15) & ~15;
    h &= 0x1ff;
    if (!on) {
        return;
    }
    flush();
    if (recording && w >= 384 && y == 0 && h >= 240) {
        step(FILL)->color = color;
        return;
    }
    scene_close_for(x, y, w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, target_frame);
    gl_Enable(GL_SCISSOR_TEST);
    scissor(x, y, w, h, 0);
    gl_ClearColor((color & 255) / 255.0f, (color >> 8 & 255) / 255.0f, (color >> 16 & 255) / 255.0f, 1);
    gl_Clear(GL_COLOR_BUFFER_BIT);
}

/* What waits is drawn with the pictures as they are now. */
void render_before_load(void) {
    if (on) {
        flush();
    }
}

/* A picture has come into video memory: it is new for the graphics chip, and it may be what is to be seen itself. */
void render_loaded(int x, int y, int w, int h) {
    static const int everywhere[4] = {0, 0, 1023, 511};
    Corner c;
    int row;
    if (!on) {
        return;
    }
    bring(x, y, w, h);
    if (recording) {                            /* for tables of colors and the like: they are in the picture's own copy of the memory */
        return;
    }
    /* The title comes into the memory while the game's last picture is still the one to be seen. To draw that again now would leave it on top of the title. */
    if (wide_shown && x % 384 == 0 && w >= 384 && y == 0 && h >= 240) {
        records_forget();
        covered = 1;
    }
    if (scene_is >= 0 && x < scene_is + 384 && x + w > scene_is && y < 240) {
        flush();
        scene_close();
    } else if (memcmp(area, everywhere, sizeof area)) {
        flush();
    }
    memcpy(area, everywhere, sizeof area);
    darkens = solid = 0;
    for (row = 0; row < h; row += 256) {       /* a page is 256 x 256 */
        int column, high = h - row > 256 ? 256 : h - row;
        for (column = 0; column < w; column += 128) {
            int wide = w - column > 128 ? 128 : w - column, left = (x + column) & ~63, top = (y + row) & 256;
            int down = y + row - top, two = down + high > 256 ? 256 - down : high;
            memset(&c, 0, sizeof c);
            c.z = 1;
            c.color[0] = c.color[1] = c.color[2] = 128;
            c.how[0] = TEXTURED | RAW | COPY | 2 << 8;
            c.how[3] = 0xffff;
            c.place[0] = left;
            c.place[1] = top;
            c.u = x + column - left;
            c.v = down;
            four(&c, x + column, y + row, x + column + wide, y + row + two, c.u + wide, c.v + two);
            if (two < high) {
                c.place[1] = top ^ 256;
                c.v = 0;
                four(&c, x + column, y + row + two, x + column + wide, y + row + high, c.u + wide, high - two);
            }
        }
    }
}

/* ---- the window ---- */

static int wanted_scale(void) {
    int w, h, s = settings.resolution;
    if (!s) {
        SDL_GetWindowSizeInPixels(window, &w, &h);
        if (h > w / shape()) {
            h = (int)(w / shape());
        }
        s = (h + 239) / 240;
    }
    return s < 1 ? 1 : s > most_scale ? most_scale : s;
}

/* Room for the scene (see there). */
static int scene_make(void) {
    int high = 240 * scale, good;
    scene_wide = (int)(384 * across * scale + 0.5f);
    if (copy_color) {
        GLuint old[3] = {copy_color, copy_depth, shade};
        gl_DeleteTextures(3, old);
        glDeleteRenderbuffers(2, scene_buffers);
    }
    while (gl_GetError() != GL_NO_ERROR) {
    }
    glGenRenderbuffers(2, scene_buffers);
    glBindFramebuffer(GL_FRAMEBUFFER, scene_frame);
    glBindRenderbuffer(GL_RENDERBUFFER, scene_buffers[0]);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples > 1 ? samples : 0, GL_RGB10_A2, scene_wide, high);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, scene_buffers[0]);
    glBindRenderbuffer(GL_RENDERBUFFER, scene_buffers[1]);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples > 1 ? samples : 0, GL_DEPTH_COMPONENT32F, scene_wide, high);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, scene_buffers[1]);
    good = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    copy_color = texture(0);
    gl_TexImage2D(GL_TEXTURE_2D, 0, GL_RGB10_A2, scene_wide, high, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    copy_depth = texture(0);
    gl_TexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT32F, scene_wide, high, 0, GL_DEPTH_COMPONENT, GL_FLOAT, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, copy_frame);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, copy_color, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, copy_depth, 0);
    good &= glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    shade = texture(0);
    gl_TexImage2D(GL_TEXTURE_2D, 0, GL_R8, (scene_wide + 1) / 2, (high + 1) / 2, 0, GL_RED, GL_UNSIGNED_BYTE, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, shade_frame);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, shade, 0);
    good &= glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    return good && gl_GetError() == GL_NO_ERROR;
}

/* What the player wants may have changed, or the window's size. Everything of the high resolution can be made again from the console's memory. */
void render_settings(void) {
    int s, n;
    float a;
    if (!works) {
        on = 0;
        return;
    }
    if (!settings.new_picture) {
        count = 0;
        on = 0;
        return;
    }
    s = wanted_scale();
    a = settings.aspect == 5 ? 1 : shape() / OWN;
    while (s > 1 && 1024 * s * a > most_wide) {
        s--;
    }
    /* The game draws in turn at 0 and at 384: both have to begin at a whole dot, or every other picture is a part of a dot beside the last one. By 6: the
     * middle (192) and the whole memory (1,024) come out even too. */
    a = (int)(384 * s * a / 6 + 0.5f) * 6 / (384.0f * s);
    n = settings.samples > most_samples ? most_samples : settings.samples < 1 ? 1 : settings.samples;
    if (on && s == scale && a == across && n == samples) {
        return;
    }
    if (on) {
        flush();
        scene_close();
    }
    if (s != scale || a != across || n != samples) {
        scale = s;
        samples = n;
        across = a;
        target_wide = (int)(1024 * scale * across + 0.5f);
        if (target) {
            gl_DeleteTextures(1, &target);
        }
        target = texture(1);
        gl_TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, target_wide, 512 * scale, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, target_frame);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE || !scene_make()) {
            host_log("no room for a picture of %d x %d, %d samples", target_wide, 512 * scale, samples);
            if (samples > 1) {
                most_samples = samples / 2;
                render_settings();
            } else if (scale > 1) {
                most_scale = scale - 1;
                render_settings();
            } else {
                works = on = 0;
            }
            return;
        }
        host_log("new picture: %d times, %.2f to 1, %d samples", scale, across * OWN, samples);
    }
    on = 1;
    anything_drawn = 0;
    render_loaded(0, 0, 1024, 512);
}

static void corners_make(GLuint *buffer, GLuint *array) {
    static const struct { int count, kind, whole; size_t at; } parts[] = {
        {3, GL_FLOAT, 0, offsetof(Corner, x)}, {4, GL_UNSIGNED_BYTE, 0, offsetof(Corner, color)}, {2, GL_FLOAT, 0, offsetof(Corner, u)},
        {4, GL_UNSIGNED_SHORT, 1, offsetof(Corner, place)}, {4, GL_UNSIGNED_INT, 1, offsetof(Corner, how)}, {4, GL_UNSIGNED_BYTE, 0, offsetof(Corner, raw)},
        {4, GL_FLOAT, 0, offsetof(Corner, light)}, {2, GL_FLOAT, 0, offsetof(Corner, front)}, {4, GL_UNSIGNED_INT, 1, offsetof(Corner, all)}, {2, GL_FLOAT, 0, offsetof(Corner, side)}, {4, GL_SHORT, 1, offsetof(Corner, at)},
    };
    int i;
    glGenBuffers(1, buffer);
    glGenVertexArrays(1, array);
    glBindVertexArray(*array);
    glBindBuffer(GL_ARRAY_BUFFER, *buffer);
    for (i = 0; i < (int)(sizeof parts / sizeof *parts); i++) {
        glEnableVertexAttribArray(i);
        if (parts[i].whole) {
            glVertexAttribIPointer(i, parts[i].count, parts[i].kind, sizeof(Corner), (void *)parts[i].at);
        } else {
            glVertexAttribPointer(i, parts[i].count, parts[i].kind, parts[i].kind == GL_UNSIGNED_BYTE, sizeof(Corner), (void *)parts[i].at);
        }
    }
}

int render_start(SDL_Window *in) {
    GLint most;
    window = in;
    if (!SDL_GL_CreateContext(window)) {
        host_log("OpenGL: %s", SDL_GetError());
        return 0;
    }
#define FIND(type, name) if (!(name = (type)SDL_GL_GetProcAddress(#name))) { host_log("OpenGL has no %s", #name); return 0; }
    FUNCTIONS(FIND)
#define FIND_OLD(type, name, parameters) if (!(*(void **)&gl_##name = (void *)SDL_GL_GetProcAddress("gl" #name))) { host_log("OpenGL has no gl%s", #name); return 0; }
    OLD(FIND_OLD)
    MORE_OLD(FIND_OLD)
    if (!(found_active = (PFNGLACTIVETEXTUREPROC)SDL_GL_GetProcAddress("glActiveTexture"))) { return 0; }
    host_log("OpenGL: %s, %s", gl_GetString(GL_VERSION), gl_GetString(GL_RENDERER));
    works = 1;
    program = make_program(settings.early_depth ? early_depth : "", vertex_shader, fragment_shader);
    show_program = make_program("", show_vertex, show_fragment);
    corners_program = make_program("", show_vertex, corners_fragment);
    world_program = make_program("", show_vertex, world_fragment);
    home_program = make_program("", show_vertex, home_fragment);
    sky_program = make_program("", show_vertex, sky_fragment);
    figure_program = make_program("", show_vertex, figure_fragment);
    film_program = make_program("", show_vertex, film_fragment);
    television_program = make_program("", show_vertex, television_fragment);
    layer_program = make_program("", show_vertex, layer_fragment);
    if (!works) {
        return 0;
    }
    home_from = glGetUniformLocation(home_program, "from");
    glUseProgram(world_program);
    glUniform1i(glGetUniformLocation(world_program, "depth"), 1);
    glUniform1i(glGetUniformLocation(world_program, "shade"), 2);
    glUniform4f(glGetUniformLocation(world_program, "from"), 0, 0, 1, 1);
    glUseProgram(corners_program);
    glUniform4f(glGetUniformLocation(corners_program, "from"), 0, 0, 1, 1);
    gl_GetIntegerv(GL_MAX_SAMPLES, &most_samples);
    glGenFramebuffers(1, &scene_frame);
    glGenFramebuffers(1, &copy_frame);
    glGenFramebuffers(1, &shade_frame);
    at_part = glGetUniformLocation(program, "part");
    at_finer = glGetUniformLocation(program, "finer");
    at_far = glGetUniformLocation(program, "far");
    at_again = glGetUniformLocation(program, "again");
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "darkness"), 1);
    glUniform1i(glGetUniformLocation(program, "ways"), 3);
    at_from = glGetUniformLocation(show_program, "from");
    gl_GetIntegerv(GL_MAX_TEXTURE_SIZE, &most);
    most_scale = most / 1024 > 9 ? 9 : most / 1024;
    most_wide = most;
    memory = texture(0);
    gl_TexImage2D(GL_TEXTURE_2D, 0, GL_R16UI, 1024, 512, 0, GL_RED_INTEGER, GL_UNSIGNED_SHORT, 0);
    shown_dots = texture(0);
    shown_words = texture(0);
    glGenFramebuffers(1, &target_frame);
    corners_make(&corners, &corners_array);
    corners_make(&sorted_corners, &sorted_array);
    ways_texture = texture(0);
    gl_TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 1024, 128, 0, GL_RGBA, GL_FLOAT, 0);
    glGenVertexArrays(1, &empty_array);
    SDL_GL_SetSwapInterval(0);
    render_settings();
    return 1;
}

static void put(GLuint t, float x0, float y0, float x1, float y1) {
    gl_BindTexture(GL_TEXTURE_2D, t);
    glUniform4f(at_from, x0, y0, x1, y1);
    gl_DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

/* The finished picture into the window, as a television shows it if the player wants. */
static void television(GLuint t, float x0, float y0, float x1, float y1, int x, int y, int w, int h, int lines) {
    static const float kinds[2][8] = {{0.45f, 0.20f, 0, 0.12f, 0, 0.20f}, {0.85f, 0.45f, 0.5f, 0.25f, 1, 0.40f}};     /* lines, mask, curve, glow, kind of mask, dark edges */
    const float *k = kinds[settings.television > 1];
    if (!settings.television) {
        put(t, x0, y0, x1, y1);
        return;
    }
    glUseProgram(television_program);
    glUniform4f(glGetUniformLocation(television_program, "from"), x0, y0, x1, y1);
    glUniform4f(glGetUniformLocation(television_program, "CRT_A"), k[0], k[1], k[2], k[3]);
    glUniform4f(glGetUniformLocation(television_program, "CRT_B"), k[4], k[5], settings.television > 1 ? 0.45f : 0.3f, h >= 1800 ? 2 : 1);
    glUniform4f(glGetUniformLocation(television_program, "screen"), x, y, w, h);
    glUniform2f(glGetUniformLocation(television_program, "CRT_GRID"), (float)lines * w / h, lines);
    gl_BindTexture(GL_TEXTURE_2D, t);
    gl_DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void render_show(const unsigned char *dots, int w, int h, SDL_Surface *over, int over_new, double now, int film) {
    GpuDisplay d;
    float form, fit;
    float seen[4] = {0, 0, 0, 0};               /* the part of the picture that is shown */
    int ww, wh, wide, high, fit_wide, fit_high, smooth = settings.smooth ? GL_LINEAR : GL_NEAREST;
    clock_now = now;
    gpu_get_display(&d);
    if (on) {
        flush();
        scene_close();
        if (wide_shown && record_last(0)->there) {
            draw_again();
            d.x = record_last(0)->half;     /* it is seen at once: the console shows it only when the next one is drawn */
        }
    }
    SDL_GetWindowSizeInPixels(window, &ww, &wh);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    gl_Disable(GL_SCISSOR_TEST);
    gl_Disable(GL_BLEND);
    gl_Disable(GL_DEPTH_TEST);
    gl_Disable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    gl_Viewport(0, 0, ww, wh);
    gl_ClearColor(0, 0, 0, 1);
    gl_Clear(GL_COLOR_BUFFER_BIT);
    glUseProgram(show_program);
    glBindVertexArray(empty_array);
    /* The world has the shape that is wanted. A picture as it is (films, titles) keeps square dots and goes into the middle; with 4 to 3 all is as on a TV. */
    seen[2] = w, seen[3] = h;
    if (film) {                                 /* without the black lines above and below; the Saturn's last two rows and columns are rubbish */
        seen[1] = FILM_BARS;
        seen[2] = film == FILM_SATURN ? w - 2 : w;
        seen[3] = h - FILM_BARS - (film == FILM_SATURN ? 2 : 0);
    }
    form = film ? film_look_shape() * seen[2] / w * h / (seen[3] - seen[1]) : settings.aspect == 5 ? 4 / 3.0f : on && wide_shown ? shape() : d.w && d.h ? d.w / (float)d.h : OWN;
    fit = shape();
    fit_wide = ww > wh * fit ? (int)(wh * fit + 0.5f) : ww;
    fit_high = (int)(fit_wide / fit + 0.5f);
    wide = fit_wide > fit_high * form ? (int)(fit_high * form + 0.5f) : fit_wide;
    high = (int)(wide / form + 0.5f);
    gl_Viewport((ww - wide) / 2, (wh - high) / 2, wide, high);
    if (film) {                                 /* where the whole picture would be: what is written over it goes by that */
        float dot_wide = wide / seen[2], dot_high = high / (seen[3] - seen[1]);
        controls_picture((ww - wide) / 2, (wh - high) / 2 - seen[1] * dot_high, w * dot_wide, h * dot_high, 384, 240, 1);
    } else controls_picture((ww - wide) / 2, (wh - high) / 2, wide, high, !d.w ? 384 : d.w, d.h ? d.h : 240, on && wide_shown ? across : 1);
    if (on && !d.rgb24 && !film) {
        if (d.enabled && d.w && d.h && !covered) {
            float edge = 0.5f / scale, side = edge / across;             /* (not into what lies beside it) */
            television(target, (d.x + side) / 1024.0f, (d.y + d.h - edge) / 512.0f, (d.x + d.w - side) / 1024.0f, (d.y + edge) / 512.0f, (ww - wide) / 2, (wh - high) / 2, wide, high, 240);
        }
    } else if (dots) {
        gl_BindTexture(GL_TEXTURE_2D, shown_dots);
        gl_PixelStorei(GL_UNPACK_ALIGNMENT, 4);
        gl_TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, dots);
        gl_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, on ? GL_LINEAR : smooth);
        gl_TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, on ? GL_LINEAR : smooth);
        if (film && settings.film_filter && !settings.television) {
            glUseProgram(film_program);
            glUniform4f(glGetUniformLocation(film_program, "from"), seen[0] / w, seen[3] / h, seen[2] / w, seen[1] / h);
            glUniform4f(glGetUniformLocation(film_program, "inside"), seen[0], seen[1], seen[2] - 1, seen[3] - 1);
            gl_DrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        } else {
            float in = film ? 0.5f : 0;         /* (not into the black lines) */
            television(shown_dots, seen[0] / w, (seen[3] - in) / h, seen[2] / w, (seen[1] + in) / h, (ww - wide) / 2, (wh - high) / 2, wide, high, (int)(seen[3] - seen[1]));
        }
    }
    glUseProgram(show_program);
    if (over) {
        gl_Viewport(0, 0, ww, wh);
        gl_Enable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        gl_BlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        gl_BindTexture(GL_TEXTURE_2D, shown_words);
        gl_PixelStorei(GL_UNPACK_ALIGNMENT, 4);
        if (over_new) {
            gl_TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, over->w, over->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, over->pixels);
        }
        put(shown_words, 0, 1, 1, 0);
    }
    layers_show(ww, wh);
}

SDL_Surface *render_read(void) {
    int w, h, y;
    SDL_Surface *s, *up;
    SDL_GetWindowSizeInPixels(window, &w, &h);
    s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    up = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    gl_PixelStorei(GL_PACK_ALIGNMENT, 4);
    gl_ReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, s->pixels);
    for (y = 0; y < h; y++) {
        memcpy((char *)up->pixels + y * up->pitch, (char *)s->pixels + (h - 1 - y) * s->pitch, w * 4);
    }
    SDL_DestroySurface(s);
    return up;
}
