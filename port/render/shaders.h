/* The programs that run on the graphics chip. */
static const char *const vertex_shader = "#version 330 core\n"
"layout(location=0) in vec3 at;\n"              /* dots in video memory, and the distance */
"layout(location=1) in vec4 color;\n"
"layout(location=2) in vec2 uv;\n"
"layout(location=3) in uvec4 place;\n"          /* the page: x, y; the table of colors: x, y */
"layout(location=4) in uvec4 how;\n"            /* flags, window, the picture's least and most dot (x | y << 8) */
"layout(location=5) in vec4 raw;\n"             /* for the Saturn's light: the corner's own color, kind of darkness */
"layout(location=6) in vec4 light;\n"           /* the light, the distance */
"noperspective out vec4 plain_color; out vec4 c; out vec2 t; flat out uvec4 p; flat out uvec4 h; out vec4 r; out vec4 l;\n"
"void main() {\n"
"    gl_Position = vec4((at.x / 512.0 - 1.0) * at.z, (at.y / 256.0 - 1.0) * at.z, 0.0, at.z);\n"
"    plain_color = c = color; t = uv; p = place; h = how; r = raw; l = light;\n"
"}\n";

static const char *const fragment_shader = "#version 330 core\n"
"uniform usampler2D memory;\n"
"uniform int part;\n"                           /* 0 = everything; when the picture is darkened: 1 = the solid dots, 2 = the others */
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
"void main() {\n"
"    uint flags = h.x;\n"
"    bool textured = (flags & 1u) != 0u, through = (flags & 4u) != 0u;\n"
"    vec3 o;\n"
"    vec3 dot5 = vec3(0.0);\n"
"    if (textured) {\n"
"        ivec2 near = ivec2(floor(t));\n"
"        uint d = texel(near);\n"
"        if ((flags & 64u) != 0u) {\n"          /* smooth: four dots, but not the empty ones */
"            vec2 q = t - 0.5; ivec2 b = ivec2(floor(q)); vec2 f = q - vec2(b); float all = 0.0;\n"
"            for (int i = 0; i < 4; i++) {\n"
"                ivec2 s = ivec2(i & 1, i >> 1); uint e = texel(b + s);\n"
"                float w = (s.x == 1 ? f.x : 1.0 - f.x) * (s.y == 1 ? f.y : 1.0 - f.y);\n"
"                if (e != 0u) { dot5 += rgb(e) * w; all += w; if (d == 0u) d = e; }\n"
"            }\n"
"            if (all < 0.5) discard;\n"
"            dot5 /= all;\n"
"        } else {\n"
"            if (d == 0u && (flags & 128u) == 0u) discard;\n"
"            dot5 = rgb(d);\n"
"        }\n"
"        through = through && (d & 0x8000u) != 0u;\n"
"    }\n"
"    if (part == 1 && through || part == 2 && !through) discard;\n"
"    if ((flags & 32u) != 0u) {\n"
"        float most = max(max(l.r, l.g), max(l.b, 0.001));\n"
"        vec3 g = r.rgb * 255.0 / 8.0 + 32.0 * left_there(l.w, r.a) * most * mix(vec3(1.0), l.rgb / most, 0.5) - 32.0;\n"
"        g = clamp(g, 0.0, 31.0);\n"
"        o = (textured ? clamp(dot5 + g - 16.0, 0.0, 31.0) : g) / 31.0;\n"
"    } else if (textured) {\n"
"        o = (flags & 2u) != 0u ? dot5 / 31.0 : min(dot5 / 31.0 * c.rgb * (255.0 / 128.0), 1.0);\n"
"    } else o = c.rgb;\n"
"    uint kind = flags >> 3 & 3u;\n"
"    float share = !through ? 1.0 : kind == 0u ? 0.5 : kind == 3u ? 0.25 : 1.0;\n"
"    dot_out = vec4(o * share, 1.0);\n"
"    keep = vec4(!through ? 0.0 : kind == 0u ? 0.5 : 1.0);\n"
"}\n";

static const char *const show_vertex = "#version 330 core\n"
"uniform vec4 from;\n"
"out vec2 t;\n"
"void main() { vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1); gl_Position = vec4(q * 2.0 - 1.0, 0.0, 1.0); t = mix(from.xy, from.zw, q); }\n";
static const char *const show_fragment = "#version 330 core\n"
"uniform sampler2D picture; in vec2 t; out vec4 o;\n"
"void main() { o = texture(picture, t); }\n";
