/* The programs that run on the graphics chip. */
static const char *const vertex_shader = "#version 330 core\n"
"layout(location=0) in vec3 at;\n"              /* dots in video memory times the distance, and the distance */
"layout(location=1) in vec4 color;\n"
"layout(location=2) in vec2 uv;\n"
"layout(location=3) in uvec4 place;\n"          /* the page: x, y; the table of colors: x, y */
"layout(location=4) in uvec4 how;\n"            /* flags, window, the picture's least and most dot (x | y << 8) */
"layout(location=5) in vec4 raw;\n"             /* for the Saturn's light: the corner's own color, kind of darkness */
"layout(location=6) in vec4 light;\n"           /* the light, the distance */
"layout(location=7) in vec2 front;\n"          /* how much nearer it counts: in distance, in its share */
"layout(location=8) in uvec4 four;\n"          /* the colors of all four corners */
"layout(location=9) in vec2 side;\n"           /* where between them */
"layout(location=10) in ivec4 from;\n"         /* its place in the model, and which way is its */
"uniform sampler2D ways;\n"                    /* the ways to the camera, four dots each: three rows, then the lens */
"uniform vec4 again;\n"                        /* how many ways there are, 0 = the corners are where they are to be; the picture's left edge; how far the sky and its figure go */
"out float gl_ClipDistance[1];\n"
"flat out uvec4 four_; out vec2 side_;\n"
"flat out vec2 k;\n"
"noperspective out vec4 plain_color; out vec4 c; out vec2 t; flat out uvec4 p; flat out uvec4 h; out vec4 r; out vec4 l;\n"
"void main() {\n"
"    vec3 at_ = at; int way = from.w & 65535;\n"
"    if (again.x > 0.0 && way >= 65534) at_.x += way == 65535 ? again.z : again.w;\n"
"    else if (way > 0 && way < int(again.x)) {\n"
"        ivec2 w = ivec2((way & 255) * 4, way >> 8); vec4 v = vec4(vec3(from.xyz), 1.0), lens = texelFetch(ways, w + ivec2(3, 0), 0);\n"
"        vec3 e = vec3(dot(texelFetch(ways, w, 0), v), dot(texelFetch(ways, w + ivec2(1, 0), 0), v), dot(texelFetch(ways, w + ivec2(2, 0), 0), v)) / 64.0;\n"
"        at_ = vec3((lens.y + again.y) * e.z + e.x * lens.x, lens.z * e.z + e.y * lens.x, e.z);\n"
"    }\n"
/* The third number is only a limit: a little nearer than what the fragment program writes. For what counts as nearer than it is (front.x) there is none. */
"    gl_Position = vec4(at_.x / 512.0 - at_.z, at_.y / 256.0 - at_.z, front.x > 0.0 ? at_.z : 1.964 * (1.0 + front.y) - at_.z, at_.z);\n"
"    gl_ClipDistance[0] = at_.z - 0.25;\n"
"    plain_color = c = color; t = uv; p = place; h = how; r = raw; l = light; k = front; four_ = four; side_ = side;\n"
"}\n";

/* The distance that is written is never nearer than the one from the vertex program: so the graphics chip may leave out what is covered before it works out its color. */
static const char *const early_depth = "#extension GL_ARB_conservative_depth : enable\n"
"#ifdef GL_ARB_conservative_depth\n"
"layout(depth_less) out float gl_FragDepth;\n"
"#endif\n";

static const char *const fragment_shader = "#version 330 core\n"
"uniform usampler2D memory;\n"
"uniform int part;\n"                           /* 0 = everything; when the picture is darkened: 1 = the solid dots, 2 = the others */
"uniform sampler2D darkness;\n"
"flat in uvec4 four_; in vec2 side_;\n"
"flat in vec2 k;\n"
"noperspective in vec4 plain_color; in vec4 c; in vec2 t; flat in uvec4 p; flat in uvec4 h; in vec4 r; in vec4 l;\n"
"layout(location=0, index=0) out vec4 dot_out;\n"
"layout(location=0, index=1) out vec4 keep;\n"  /* how much of what is behind stays */
"uint word(uint x, uint y) { return texelFetch(memory, ivec2(int(x & 1023u), int(y & 511u)), 0).r; }\n"
"uint texel(ivec2 at) {\n"
"    uvec2 q = uvec2(clamp(at, ivec2(int(h.z & 255u), int(h.z >> 8)), ivec2(int(h.w & 255u), int(h.w >> 8))));\n"
"    uvec2 mask = uvec2(h.y & 31u, h.y >> 5 & 31u) * 8u, off = uvec2(h.y >> 10 & 31u, h.y >> 15 & 31u) * 8u;\n"
"    q = (q & ~mask) | (off & mask);\n"
"    uint depth = h.x >> 8 & 3u;\n"
"    if (depth == 0u) return word(p.z + (word(p.x + (q.x >> 2), p.y + q.y) >> ((q.x & 3u) * 4u) & 15u), p.w);\n"
"    if (depth == 1u) return word(p.z + (word(p.x + (q.x >> 1), p.y + q.y) >> ((q.x & 1u) * 8u) & 255u), p.w);\n"
"    return word(p.x + q.x, p.y + q.y);\n"
"}\n"
"vec3 rgb(uint d) { return vec3(float(d & 31u), float(d >> 5 & 31u), float(d >> 10 & 31u)); }\n"
"float left_there(float d, float dark) {\n"     /* the Saturn's light at a distance (docs/saturn.md in the decompilation) */
"    float s = dark > 0.5 ? 0.0035 * (d - 64.0) : 0.00116 * (d - 128.0);\n"
"    return 1.0 / (1.15 + s * abs(s));\n"
"}\n"
"uniform ivec3 finer;\n"                       /* the most looks at a picture for a dot; edges by samples; how pictures are drawn: 0 = dots, 1 = smooth */
"uniform vec4 far;\n"                          /* how the fog is drawn out, 1 / how far the world is drawn, 1 / the part of it in which the Saturn's light ends */
"float bent(float z) { return z / max(1.0 + far.x * z, 0.0001); }\n"
/* A picture at one place: the color and how much of it is there. (Written after zeptar's port/render/vk/shaders/scene.frag, MIT License.) */
"vec4 look(vec2 at, inout uint d) {\n"
"    vec2 q = at - 0.5; ivec2 b = ivec2(floor(q)); vec2 f = q - vec2(b); vec4 all = vec4(0.0);\n"
"    for (int i = 0; i < 4; i++) {\n"
"        ivec2 s = ivec2(i & 1, i >> 1); uint e = texel(b + s);\n"
"        float w = (s.x == 1 ? f.x : 1.0 - f.x) * (s.y == 1 ? f.y : 1.0 - f.y);\n"
"        if (e != 0u) { all += vec4(rgb(e), 1.0) * w; if (d == 0u) d = e; }\n"
"    }\n"
"    return all;\n"
"}\n"
"vec3 bytes(uint d) { return vec3(float(d & 255u), float(d >> 8 & 255u), float(d >> 16 & 255u)) / 255.0; }\n"
/* The corner's own color at this place. The console's two triangles show a crease from corner to corner, unless the game has cut the face up, as it does nearby. */
"vec3 own() {\n"
"    if ((h.x & 2048u) == 0u) return r.rgb;\n"
"    vec2 s = clamp(side_, 0.0, 1.0);\n"
"    return mix(mix(bytes(four_.x), bytes(four_.y), s.x), mix(bytes(four_.z), bytes(four_.w), s.x), s.y);\n"
"}\n"
"float dark_at(float z) {\n"
"    float at = clamp(bent(z) / 4.0, 0.0, 254.999); int n = int(at);\n"
"    return mix(texelFetch(darkness, ivec2(n, 0), 0).r, texelFetch(darkness, ivec2(n + 1, 0), 0).r, at - float(n));\n"
"}\n"
"void main() {\n"
"    uint flags = h.x;\n"
"    float z = 1.0 / gl_FragCoord.w;\n"
"    vec2 across = dFdx(t), down = dFdy(t);\n"
"    bool textured = (flags & 1u) != 0u, through = (flags & 4u) != 0u, world = (flags & 1024u) != 0u;\n"
"    vec3 o;\n"
"    vec3 dot5 = vec3(0.0);\n"
"    float there = 1.0;\n"
"    if (textured) {\n"
"        uint d = texel(ivec2(floor(t)));\n"
"        float a = length(across), b = length(down);\n"
"        if (world && finer.x > 1 && max(a, b) > 1.0) {\n"     /* a dot covers more than one of the picture: looks all over it, more along the longer way */
"            vec2 major = a >= b ? across : down, minor = a >= b ? down : across; vec4 all = vec4(0.0);\n"
"            int n = min(int(ceil(max(a, b))), finer.x), m = clamp(int(ceil(min(a, b))), 1, max(finer.x / n, 1));\n"
"            for (int j = 0; j < m; j++) for (int k = 0; k < n; k++)\n"
"                all += look(t + major * ((float(k) + 0.5) / float(n) - 0.5) + minor * ((float(j) + 0.5) / float(m) - 0.5), d);\n"
"            there = all.a / float(n * m); dot5 = all.rgb / max(all.a, 0.0001);\n"
"        } else if (world && finer.z > 0) {\n"
"            vec4 all = look(t, d);\n"
"            there = all.a; dot5 = all.rgb / max(all.a, 0.0001);\n"
"        } else {\n"
"            if (d == 0u && (flags & 128u) == 0u) discard;\n"
"            dot5 = rgb(d);\n"
"        }\n"
"        if (there < (finer.y > 0 ? 0.06 : 0.5)) discard;\n"
"        through = through && (d & 0x8000u) != 0u;\n"
"    }\n"
"    if (part == 1 && through || part == 2 && !through) discard;\n"
"    if ((flags & 32u) != 0u) {\n"
"        float most = max(max(l.r, l.g), max(l.b, 0.001)), end = clamp((1.0 - z * far.y) * far.z, 0.0, 1.0);\n"
"        vec3 g = own() * 255.0 / 8.0 + 32.0 * left_there(bent(z), r.a) * end * (1.23 + max(most - 1.23, 0.0) * 0.10) * mix(vec3(1.0), l.rgb / most, 0.5) - 32.0;\n"
"        g = clamp(g, 0.0, 31.0);\n"
"        o = (textured ? clamp(dot5 + g - 16.0, 0.0, 31.0) : g) / 31.0 * smoothstep(0.0, 0.7, end);\n"        /* (bright pictures would have something left) */
        /* The brightness (1.23 = as it is). On the console it goes into the sum above, with the same range: at one end all is black, at the other all is fog. Here all colors get more or less by the
         * same factor, less so the brighter they are, so that nothing is lost at either end. A tenth of what is added goes into the sum all the same, or black shadows would stay black. */
"        float by = most / 1.23; o *= by <= 1.0 ? by : by / (1.0 + (by - 1.0) * max(o.r, max(o.g, o.b)));\n"
"    } else {\n"
"        vec3 lit = (flags & 4096u) != 0u ? clamp(own() * l.rgb * (1.0 - dark_at(z)), 0.0, 1.0) : c.rgb;\n"
"        o = !textured ? lit : (flags & 2u) != 0u ? dot5 / 31.0 : min(dot5 / 31.0 * lit * (255.0 / 128.0), 1.0);\n"
"    }\n"
"    uint kind = flags >> 3 & 3u;\n"
"    float share = !through ? 1.0 : kind == 0u ? 0.5 : kind == 3u ? 0.25 : 1.0;\n"
"    dot_out = vec4(o * share, there);\n"
"    keep = vec4(!through ? 0.0 : kind == 0u ? 0.5 : 1.0);\n"
"    gl_FragDepth = world ? min(1.0 / max(1.0 / gl_FragCoord.w - k.x, 1.0), 1.0) * (1.0 + k.y) * 0.98 : 0.0;\n"    /* 1 / the distance; 0 = nothing that throws a shadow */
"}\n";

static const char *const show_vertex = "#version 330 core\n"
"uniform vec4 from;\n"
"out vec2 t;\n"
"void main() { vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1); gl_Position = vec4(q * 2.0 - 1.0, 0.0, 1.0); t = mix(from.xy, from.zw, q); }\n";
static const char *const show_fragment = "#version 330 core\n"
"uniform sampler2D picture; in vec2 t; out vec4 o;\n"
"void main() { o = texture(picture, t); }\n";

/* The town's sky (render.c, sky_draw). A dot's direction in the world: its place on the screen, taken back through the camera. lens: dots of the picture for one
 * of the console's, across and down; the middle of the screen. */
#define DIRECTION "uniform sampler2D picture; uniform vec4 back0, back1, back2, lens, tower; out vec4 o;\n" \
"vec3 way() { vec3 e = vec3((gl_FragCoord.xy / lens.xy - lens.zw) / 384.0, 1.0); return vec3(dot(back0.xyz, e), dot(back1.xyz, e), dot(back2.xyz, e)); }\n"
static const char *const sky_fragment = "#version 330 core\n" DIRECTION
"void main() {\n"
"    vec3 d = way(); float row = 120.0 + d.y / max(length(d.xz), 0.0001) * 384.0;\n"
"    float round_ = atan(d.x, d.z) * 512.0 * 5.0 / 6.2831853;\n"
"    vec3 band = row > 63.5 ? vec3(0.0) : textureLod(picture, vec2((round_ + 192.0) / 512.0, (min(abs(row), 63.0) + 0.5) / 64.0), 0.0).rgb;\n"
"    band *= smoothstep(-44.0, 4.0, row);\n"     /* above it is nothing: its upper edge, turned over, goes on for a little and fades away */
"    o = vec4(band, 1.0);\n"
"}\n";
static const char *const figure_fragment = "#version 330 core\n" DIRECTION
"void main() {\n"
"    vec3 d = way(); float ahead = dot(d.xz, tower.xy); if (ahead <= 0.0) discard;\n"
"    vec2 at = vec2(dot(d.xz, vec2(tower.y, -tower.x)) * 384.0 / ahead + 192.0 - 136.0, d.y * 384.0 / ahead + 120.0 - 10.0);\n"
"    if (at.x < 0.0 || at.y < 0.0 || at.x >= 80.0 || at.y >= 128.0) discard;\n"
"    o = textureLod(picture, at / vec2(80.0, 128.0), 0.0);\n"
"}\n";

/* What is done to the world when it is drawn, before the gauges and texts come over it. The light in corners, the edges' darkness, the grain, the deeper shadows
 * and the television are written after zeptar's port/render/vk/shaders (ao_main.glsl, ao_apply.frag, look.frag, crt.glsl), used under the MIT License. */

/* How much light reaches the corners, for every second dot each way. */
static const char *const corners_fragment = "#version 330 core\n"
"uniform sampler2D depth; uniform vec4 lens;\n"      /* lens: dots across and down in the console's dots; the middle's x; the distance of the picture */
"uniform vec2 reach; out vec4 o;\n"                  /* how far a corner's shadow goes; dots of the picture for one of the console's */
"vec3 at(ivec2 p) { float w = texelFetch(depth, p, 0).r; float z = 1.0 / max(w, 0.0001); return vec3(((vec2(p) + 0.5) * lens.xy - vec2(lens.z, 120.0)) * z / lens.w, w > 0.0 ? z : 1e6); }\n"
"const int bayer[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);\n"
"void main() {\n"
"    ivec2 h = ivec2(gl_FragCoord.xy), p = h * 2, most = textureSize(depth, 0) - 1;\n"
"    o = vec4(1.0); p = min(p, most);\n"
"    if (texelFetch(depth, p, 0).r <= 0.0) return;\n"
"    vec3 P = at(p), l = at(max(p - ivec2(1, 0), ivec2(0))), r = at(min(p + ivec2(1, 0), most)), u = at(max(p - ivec2(0, 1), ivec2(0))), d = at(min(p + ivec2(0, 1), most));\n"
"    vec3 dx = abs(r.z - P.z) < abs(P.z - l.z) ? r - P : P - l, dy = abs(d.z - P.z) < abs(P.z - u.z) ? d - P : P - u;\n"
"    vec3 N = normalize(cross(dx, dy)); if (dot(N, P) > 0.0) N = -N;\n"
"    float R = reach.x, dots = min(R * lens.w / P.z * reach.y, float(most.y) * 0.2);\n"
"    if (dots < 2.0) return;\n"
"    int k = bayer[(h.y & 3) * 4 + (h.x & 3)]; float turn0 = float(k) / 16.0 * 6.2831853, more = fract(float(k) * 0.618034), dark = 0.0;\n"
"    vec2 way = vec2(cos(turn0), sin(turn0)); const mat2 turn = mat2(-0.7373688, 0.6754903, -0.6754903, -0.7373688);\n"
"    for (int i = 0; i < 12; i++) {\n"
"        float far = dots * (0.1 + 0.9 * (float(i) + more) / 12.0);\n"
"        vec3 v = at(clamp(p + ivec2(floor(way * far + 0.5)), ivec2(0), most)) - P; way = turn * way;\n"
"        float vv = dot(v, v), up = dot(v, N) * inversesqrt(vv + 0.01);\n"
"        dark += max(up - 0.1, 0.0) * max(0.0, 1.0 - vv / (R * R));\n"
"    }\n"
"    o = vec4(vec3(clamp(1.0 - dark / 12.0 * 3.0, 0.0, 1.0)), 1.0);\n"
"}\n";

static const char *const world_fragment = "#version 330 core\n"
"uniform sampler2D picture, depth, shade;\n"
"uniform vec4 looks, more; uniform int seed; out vec4 o;\n"      /* looks: corners, dark edges, grain, deeper shadows; more: colors apart, dots of the picture for one of the console's */
"uint mixed(uint x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }\n"
"float corner(ivec2 p) {\n"                      /* smoothed over 4 x 4, but only what is about as far away */
"    float w0 = texelFetch(depth, p, 0).r, sum = 0.0, all = 0.0; ivec2 h = p / 2, most = textureSize(shade, 0) - 1;\n"
"    if (w0 <= 0.0) return 1.0;\n"
"    for (int j = -2; j < 2; j++) for (int i = -2; i < 2; i++) {\n"
"        ivec2 q = clamp(h + ivec2(i, j), ivec2(0), most); float w1 = texelFetch(depth, q * 2, 0).r;\n"
"        if (abs(w1 - w0) < 0.05 * w0) { sum += texelFetch(shade, q, 0).r; all += 1.0; }\n"
"    }\n"
"    return all > 0.0 ? sum / all : 1.0;\n"
"}\n"
"vec3 lit(ivec2 p) { vec3 c = texelFetch(picture, p, 0).rgb; return looks.x > 0.0 ? c * mix(1.0, corner(p), looks.x) : c; }\n"
"void main() {\n"
"    ivec2 p = ivec2(gl_FragCoord.xy); vec2 size = vec2(textureSize(picture, 0)), mid = gl_FragCoord.xy / size - 0.5;\n"
"    vec3 c;\n"
"    if (more.x > 0.0) {\n"                      /* red and blue a little farther out and in, more toward the edges */
"        vec2 off = mid * length(mid) * more.x * size.y * 0.03;\n"
"        ivec2 most = ivec2(size) - 1;\n"
"        c = vec3(lit(clamp(ivec2(gl_FragCoord.xy + off), ivec2(0), most)).r, lit(p).g, lit(clamp(ivec2(gl_FragCoord.xy - off), ivec2(0), most)).b);\n"
"    } else c = lit(p);\n"
"    if (looks.w > 0.0) c *= (1.0 - looks.w) + looks.w * c * 1.25 / (c + 0.25);\n"
"    if (looks.y > 0.0) { float a = size.x / size.y; c *= 1.0 - looks.y * 0.85 * smoothstep(0.25, 1.0, length(mid * vec2(a, 1.0)) / (0.5 * length(vec2(a, 1.0)))); }\n"
"    if (looks.z > 0.0) {\n"
"        ivec2 g = ivec2(floor(vec2(p) / max(more.y, 1.0)));\n"
"        uint h = mixed(uint(g.x) * 1973u + uint(g.y) * 9277u + uint(seed) * 26699u);\n"
"        float n = float(h & 0xffffu) / 65535.0 + float(h >> 16) / 65535.0 - 1.0;\n"
"        c = c * (1.0 + n * 0.7 * looks.z) + n * 0.024 * looks.z;\n"
"    }\n"
"    o = vec4(clamp(c, 0.0, 1.0), 1.0);\n"
"}\n";

/* The world's picture has 10 bits a color, what it goes into has 8: a pattern hides the steps. */
static const char *const home_fragment = "#version 330 core\n"
"uniform sampler2D picture; in vec2 t; out vec4 o;\n"
"float ign(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }\n"
"void main() { vec3 c = texelFetch(picture, ivec2(t * vec2(textureSize(picture, 0))), 0).rgb; vec2 f = t * vec2(textureSize(picture, 0));\n"
"    vec3 e = c * 255.0; if (any(greaterThan(abs(e - floor(e + 0.5)), vec3(0.13)))) c += (ign(f) - 0.5) / 255.0; o = vec4(c, 1.0); }\n";

/* The menu and the small displays, 480 x 270 dots made as large as the window allows: between two dots there is one of the window that has some of both, so that all look equally large at any size. */
static const char *const layer_fragment = "#version 330 core\n"
"uniform sampler2D picture; uniform vec4 at; out vec4 o;\n"        /* at: its left and upper edge in the window (from below), how wide, how high */
"void main() {\n"
"    vec2 size = vec2(textureSize(picture, 0)), by = at.zw / size, p = vec2(gl_FragCoord.x - at.x, at.y - gl_FragCoord.y) / by - 0.5, f = floor(p);\n"
"    vec2 part = clamp((p - f - 0.5) * max(by, vec2(1.0)) + 0.5, 0.0, 1.0);\n"
"    if (f.x < 0.0) part.x = 0.0; else if (f.x >= size.x - 1.0) part.x = 1.0;\n"
"    if (f.y < 0.0) part.y = 0.0; else if (f.y >= size.y - 1.0) part.y = 1.0;\n"
"    ivec2 d = ivec2(clamp(f, vec2(0.0), size - 2.0));\n"
"    o = mix(mix(texelFetch(picture, d, 0), texelFetch(picture, d + ivec2(1, 0), 0), part.x), mix(texelFetch(picture, d + ivec2(0, 1), 0), texelFetch(picture, d + ivec2(1, 1), 0), part.x), part.y);\n"
"}\n";

/* A film's picture, 320 x 224 dots, for the window. Each dot comes from the sixteen around it (Lanczos), but the bell is turned along the edge that runs through there and longer in that
 * direction: slanted edges have no steps then. Nothing gets brighter or darker than the four next to it, so there are no halos. inside: the first and the last dot that belong to the film. At
 * last a noise of less than one step, against bands in dark places. */
static const char *const film_fragment = "#version 330 core\n"
"uniform sampler2D picture; uniform vec4 inside; in vec2 t; out vec4 o;\n"
"void main() {\n"
"    vec2 p = t * vec2(textureSize(picture, 0)) - 0.5, b = floor(p), f = p - b; vec3 c[16]; float l[16]; int i;\n"
"    for (i = 0; i < 16; i++) {\n"
"        c[i] = texelFetch(picture, ivec2(clamp(b + vec2(float(i & 3) - 1.0, float(i >> 2) - 1.0), inside.xy, inside.zw)), 0).rgb;\n"
"        l[i] = dot(c[i], vec3(0.3, 0.6, 0.1));\n"
"    }\n"
"    vec3 g = vec3(0.0);\n"                     /* where it gets brighter: x * x, x * y, y * y */
"    for (i = 0; i < 4; i++) {\n"
"        int k = 5 + (i & 1) + (i >> 1) * 4; vec2 d = vec2(l[k + 1] - l[k - 1], l[k + 4] - l[k - 4]), w = mix(1.0 - f, f, vec2(i & 1, i >> 1));\n"
"        g += vec3(d.x * d.x, d.x * d.y, d.y * d.y) * w.x * w.y;\n"
"    }\n"
"    float a = g.x - g.z, e = sqrt(a * a + 4.0 * g.y * g.y); vec2 n = a >= 0.0 ? vec2(a + e, 2.0 * g.y) : vec2(2.0 * g.y, e - a);\n"
"    n = dot(n, n) > 1e-12 ? normalize(n) : vec2(1.0, 0.0);\n"
"    float edge = e / (g.x + g.z + 0.0004); edge *= edge;\n"
"    vec3 sum = vec3(0.0), low = min(min(c[5], c[6]), min(c[9], c[10])), high = max(max(c[5], c[6]), max(c[9], c[10])); float all = 0.0;\n"
"    for (i = 0; i < 16; i++) {\n"
"        vec2 v = vec2(float(i & 3) - 1.0, float(i >> 2) - 1.0) - f; v = vec2(dot(v, n), dot(v, vec2(-n.y, n.x)) * mix(1.0, 0.55, edge));\n"
"        float r = min(dot(v, v), 4.0), x = 0.4 * r - 1.0, y = 0.25 * r - 1.0, w = (1.5625 * x * x - 0.5625) * y * y;\n"
"        sum += c[i] * w; all += w;\n"
"    }\n"
"    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;\n"
"    o = vec4(clamp(sum / all, low, high) + noise / 255.0, 1.0);\n"
"}\n";

static const char *const television_fragment = "#version 330 core\n"
"uniform sampler2D picture; uniform vec4 from, CRT_A, CRT_B; uniform vec4 screen; uniform vec2 CRT_GRID; out vec4 o;\n"
"#define CRT_OUT screen.zw\n"
"vec3 crt_tex(vec2 uv) { return texture(picture, vec2(mix(from.x, from.z, clamp(uv.x, 0.0, 1.0)), mix(from.w, from.y, clamp(uv.y, 0.0, 1.0)))).rgb; }\n"
"vec2 crt_tex_size() { return vec2(textureSize(picture, 0)) * abs(from.zw - from.xy); }\n"
"vec3 crt_lin(vec3 c) {\n"
"    return c * c;\n"
"}\n"
"vec3 crt_disp(vec3 c) {\n"
"    return sqrt(clamp(c, 0.0, 1.0));\n"
"}\n"
"vec3 crt_line(float u, float v, float du, float dv) {\n"
"    vec3 c;\n"
"    if (dv > 0.0) {\n"
"        c = (crt_tex(vec2(u, v - dv)) + crt_tex(vec2(u, v + dv))) * 0.25 +\n"
"            (crt_tex(vec2(u - du, v - dv)) + crt_tex(vec2(u + du, v - dv)) + crt_tex(vec2(u - du, v + dv)) +\n"
"             crt_tex(vec2(u + du, v + dv))) * 0.125;\n"
"    } else {\n"
"        c = crt_tex(vec2(u, v)) * 0.5 + (crt_tex(vec2(u - du, v)) + crt_tex(vec2(u + du, v))) * 0.25;\n"
"    }\n"
"    return crt_lin(c);\n"
"}\n"
"vec3 crt_shade(vec2 px) {\n"
"    vec2 size = CRT_OUT;\n"
"    vec2 uv = px / size;\n"
"    float curvature = CRT_A.z;\n"
"    if (curvature > 0.0) {\n"
"        vec2 c = uv * 2.0 - 1.0;\n"
"        c *= 1.0 + vec2(c.y * c.y, c.x * c.x) * vec2(0.0625, 0.0833) * curvature;\n"
"        uv = c * 0.5 + 0.5;\n"
"    }\n"
"    vec2 e = (0.5 - abs(uv - 0.5)) * size;\n"
"    float r = curvature * 0.05 * size.y;\n"
"    vec2 k = r - e;\n"
"    float outside = length(max(k, 0.0)) + min(max(k.x, k.y), 0.0) - r;\n"
"    float edge = clamp(0.5 - outside, 0.0, 1.0);\n"
"    if (edge <= 0.0) {\n"
"        return vec3(0.0);\n"
"    }\n"
"    float lines = CRT_GRID.y;\n"
"    float du = CRT_B.z / CRT_GRID.x;\n"
"    float dv = crt_tex_size().y > lines * 1.5 ? 0.25 / lines : 0.0;\n"
"    float y = uv.y * lines - 0.5;\n"
"    float yi = floor(y);\n"
"    float f = y - yi;\n"
"    vec3 c0 = crt_line(uv.x, (yi + 0.5) / lines, du, dv);\n"
"    vec3 c1 = crt_line(uv.x, (yi + 1.5) / lines, du, dv);\n"
"    vec3 plain = mix(c0, c1, f);\n"
"    vec3 s0 = mix(vec3(0.20), vec3(0.42), sqrt(c0));\n"
"    vec3 s1 = mix(vec3(0.20), vec3(0.42), sqrt(c1));\n"
"    vec3 beams = c0 * exp(-0.5 * f * f / (s0 * s0)) + c1 * exp(-0.5 * (1.0 - f) * (1.0 - f) / (s1 * s1));\n"
"    float scan = CRT_A.x * smoothstep(1.8, 3.2, size.y / lines);\n"
"    vec3 col = mix(plain, beams * 1.25, scan);\n"
"    if (CRT_A.w > 0.0) {\n"
"        vec2 d = vec2(size.y / size.x, 1.0) * (1.5 / lines);\n"
"        vec2 g = d * 1.4142;\n"
"        vec3 sum = crt_tex(uv + vec2(d.x, 0.0)) + crt_tex(uv - vec2(d.x, 0.0)) + crt_tex(uv + vec2(0.0, d.y)) +\n"
"                   crt_tex(uv - vec2(0.0, d.y)) + crt_tex(uv + g) + crt_tex(uv - g) + crt_tex(uv + vec2(g.x, -g.y)) +\n"
"                   crt_tex(uv + vec2(-g.x, g.y));\n"
"        col += crt_lin(sum * 0.125) * CRT_A.w * 0.6;\n"
"    }\n"
"    if (CRT_A.y > 0.0) {\n"
"        float lo = 1.0 - CRT_A.y;\n"
"        vec2 p = floor(px / CRT_B.w);\n"
"        int kind = int(CRT_B.x + 0.5);\n"
"        float stripe;\n"
"        float gap = 1.0;\n"
"        if (kind == 2) {\n"
"            stripe = floor(mod(p.x + mod(p.y, 2.0) * 3.0, 6.0) * 0.5);\n"
"        } else {\n"
"            stripe = mod(p.x, 3.0);\n"
"            if (kind == 1 && mod(p.y + mod(floor(p.x / 3.0), 2.0) * 2.0, 4.0) < 1.0) {\n"
"                gap = lo;\n"
"            }\n"
"        }\n"
"        vec3 m = mix(vec3(lo), vec3(1.0), vec3(equal(vec3(stripe), vec3(0.0, 1.0, 2.0)))) * gap;\n"
"        col *= m * (3.0 / (1.0 + 2.0 * lo));\n"
"    }\n"
"    if (CRT_B.y > 0.0) {\n"
"        float t = clamp(uv.x * uv.y * (1.0 - uv.x) * (1.0 - uv.y) * 16.0, 0.0, 1.0);\n"
"        col *= mix(1.0, pow(t, 0.35), CRT_B.y);\n"
"    }\n"
"    return crt_disp(col) * edge;\n"
"}\n"
"void main() { o = vec4(crt_shade(vec2(gl_FragCoord.x - screen.x, screen.y + screen.w - gl_FragCoord.y)), 1.0); }\n";
