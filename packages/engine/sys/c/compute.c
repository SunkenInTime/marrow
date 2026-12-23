/* Compute shaders for mods: programs, storage buffers, images and dispatches on the game's own GL context.
 *
 * One entry point, msys_cs_call, takes a small header and whatever bytes the call needs. It runs on the
 * render thread only, inside a hook, and leaves the GL state it touches as it found it: the current
 * program and the pixel buffers, which the game keeps at none between uses. The storage, image and high
 * texture units it uses are ones the game and Marrow's own renderer don't.
 *
 * Nothing on the way of a frame asks GL a question, nor writes to a buffer the card may be reading: either
 * makes a threaded driver stop and catch up, which costs more than the work itself. What the processor sends
 * goes through a ring of memory that stays mapped, and the card copies it from there. */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define CS_GLAPI __stdcall
#else
#define CS_GLAPI
#endif

void *msys_gl_proc(const char *name);
uint32_t msys_gl_current_program(void);

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef unsigned char GLboolean;
typedef char GLchar;
typedef unsigned int GLbitfield;
typedef intptr_t GLintptr;
typedef ptrdiff_t GLsizeiptr;
typedef void *GLsync;

enum {
    CS_CAPS = 0,
    CS_PROGRAM = 1,
    CS_BUFFER = 2,
    CS_WRITE = 3,
    CS_IMAGE = 4,
    CS_DISPATCH = 5,
    CS_READ = 6,
    CS_POLL = 7,
    CS_UPLOAD = 8,
    CS_FREE_BUFFER = 9,
    CS_FREE_IMAGE = 10,
    CS_TIME = 11,
    CS_CLEAR = 12,
    CS_FREE_PROGRAM = 13,
    CS_READ_BUFFER = 14
};

enum {
    CS_FIRST_UNIT = 20,
    CS_MAX_TEXTURES = 8,
    CS_FIRST_UBO = 28,
    CS_MAX_READS = 32,
    CS_TIMERS = 16,
    CS_RING_PARTS = 4,
    CS_ERR = -1
};

#define GL_COMPUTE_SHADER 0x91B9
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_CURRENT_PROGRAM 0x8B8D
#define GL_ACTIVE_TEXTURE 0x84E0
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE_2D_ARRAY 0x8C1A
#define GL_TEXTURE_BINDING_2D_ARRAY 0x8C1D
#define GL_SHADER_STORAGE_BUFFER 0x90D2
#define GL_UNIFORM_BUFFER 0x8A11
#define GL_PIXEL_PACK_BUFFER 0x88EB
#define GL_PIXEL_UNPACK_BUFFER 0x88EC
#define GL_RGBA8 0x8058
#define GL_RGBA 0x1908
#define GL_UNSIGNED_BYTE 0x1401
#define GL_UNSIGNED_INT 0x1405
#define GL_R32UI 0x8236
#define GL_RED_INTEGER 0x8D94
#define GL_READ_ONLY 0x88B8
#define GL_WRITE_ONLY 0x88B9
#define GL_READ_WRITE 0x88BA
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_TEXTURE_MAX_LEVEL 0x813D
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_LINEAR 0x2601
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
#define GL_ALL_BARRIER_BITS 0xFFFFFFFFu
#define GL_SYNC_GPU_COMMANDS_COMPLETE 0x9117
#define GL_ALREADY_SIGNALED 0x911A
#define GL_CONDITION_SATISFIED 0x911C
#define GL_MAP_READ_BIT 1
#define GL_MAP_WRITE_BIT 2
#define GL_MAP_PERSISTENT_BIT 0x40
#define GL_MAP_COHERENT_BIT 0x80
#define GL_CLIENT_STORAGE_BIT 0x200
#define GL_SYNC_FLUSH_COMMANDS_BIT 1
#define GL_QUERY_BUFFER 0x9192
#define GL_TIME_ELAPSED 0x88BF
#define GL_QUERY_RESULT 0x8866
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#define GL_UNPACK_SKIP_ROWS 0x0CF3
#define GL_UNPACK_SKIP_PIXELS 0x0CF4
#define GL_PACK_ALIGNMENT 0x0D05
#define GL_PACK_ROW_LENGTH 0x0D02
#define GL_MAX_COMPUTE_SHADER_STORAGE_BLOCKS 0x90DB

#define CS_PROCS(X) \
    X(GLuint, CreateShader, (GLenum)) \
    X(void, ShaderSource, (GLuint, GLsizei, const GLchar *const *, const GLint *)) \
    X(void, CompileShader, (GLuint)) \
    X(void, GetShaderiv, (GLuint, GLenum, GLint *)) \
    X(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *)) \
    X(void, DeleteShader, (GLuint)) \
    X(GLuint, CreateProgram, (void)) \
    X(void, AttachShader, (GLuint, GLuint)) \
    X(void, LinkProgram, (GLuint)) \
    X(void, GetProgramiv, (GLuint, GLenum, GLint *)) \
    X(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei *, GLchar *)) \
    X(void, DeleteProgram, (GLuint)) \
    X(void, UseProgram, (GLuint)) \
    X(void, DispatchCompute, (GLuint, GLuint, GLuint)) \
    X(void, MemoryBarrier, (GLbitfield)) \
    X(void, BindImageTexture, (GLuint, GLuint, GLint, GLboolean, GLint, GLenum, GLenum)) \
    X(void, CreateBuffers, (GLsizei, GLuint *)) \
    X(void, DeleteBuffers, (GLsizei, const GLuint *)) \
    X(void, BindBuffer, (GLenum, GLuint)) \
    X(void, BindBufferBase, (GLenum, GLuint, GLuint)) \
    X(void, NamedBufferStorage, (GLuint, GLsizeiptr, const void *, GLbitfield)) \
    X(void *, MapNamedBufferRange, (GLuint, GLintptr, GLsizeiptr, GLbitfield)) \
    X(void, CopyNamedBufferSubData, (GLuint, GLuint, GLintptr, GLintptr, GLsizeiptr)) \
    X(void, ClearNamedBufferData, (GLuint, GLenum, GLenum, GLenum, const void *)) \
    X(void, GenTextures, (GLsizei, GLuint *)) \
    X(void, DeleteTextures, (GLsizei, const GLuint *)) \
    X(void, BindTexture, (GLenum, GLuint)) \
    X(void, ActiveTexture, (GLenum)) \
    X(void, BindSampler, (GLuint, GLuint)) \
    X(void, TexStorage3D, (GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLsizei)) \
    X(void, TextureSubImage3D, (GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
    X(void, TexParameteri, (GLenum, GLenum, GLint)) \
    X(void, GetTextureSubImage, (GLuint, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, GLsizei, void *)) \
    X(void, CopyImageSubData, (GLuint, GLenum, GLint, GLint, GLint, GLint, GLuint, GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei)) \
    X(void, PixelStorei, (GLenum, GLint)) \
    X(void, GetIntegerv, (GLenum, GLint *)) \
    X(GLsync, FenceSync, (GLenum, GLbitfield)) \
    X(GLenum, ClientWaitSync, (GLsync, GLbitfield, uint64_t)) \
    X(void, DeleteSync, (GLsync)) \
    X(void, GenQueries, (GLsizei, GLuint *)) \
    X(void, BeginQuery, (GLenum, GLuint)) \
    X(void, EndQuery, (GLenum)) \
    X(void, GetQueryObjectui64v, (GLuint, GLenum, uint64_t *)) \
    X(void, BindTextureUnit, (GLuint, GLuint)) \
    X(void, BindBufferRange, (GLenum, GLuint, GLuint, GLintptr, GLsizeiptr)) \
    X(GLenum, GetError, (void))

#define X(ret, name, args) typedef ret (CS_GLAPI *Cs##name) args;
CS_PROCS(X)
#undef X

static struct {
#define X(ret, name, args) Cs##name name;
    CS_PROCS(X)
#undef X
} gl;

typedef struct {
    GLuint buffer;
    const uint8_t *mem;
    uint64_t room;
    GLsync fence;
    uint64_t len;
    int used;
    int looks;
    uint64_t turn;
} CsRead;

static int g_ready; /* 0 not tried, 1 works, -1 doesn't */
static CsRead g_reads[CS_MAX_READS];
/* Reads are numbered as they start, and finish in that order: how many have started, and the last known done. */
static uint64_t g_read_turn;
static uint64_t g_read_done;

static GLuint g_spread;
static int g_spread_tried;

/* The ring. Each part is waited for before it's written again, which is a few frames after it was. */
#define CS_PART ((uint64_t)16u << 20)
static GLuint g_ring;
static uint8_t *g_ring_mem;
static uint64_t g_ring_at;
static GLsync g_ring_fence[CS_RING_PARTS];

/* Times the card took. It writes each into g_clock itself, over the mark of one still to come. */
static const uint64_t CS_UNTIMED = UINT64_MAX;
static GLuint g_timers[CS_TIMERS];
static uint64_t g_timer_tag[CS_TIMERS];
static int g_timer_state[CS_TIMERS]; /* 0 free, 1 waiting */
static GLuint g_clock;
static volatile uint64_t *g_clock_mem;
static uint64_t g_last_ns;
static uint64_t g_total_ns;
static uint64_t g_timed;

static int cs_load(void) {
    if (g_ready != 0) return g_ready > 0;
    int ok = 1;
#define X(ret, name, args) do { \
        void *p = msys_gl_proc("gl" #name); \
        if (!p) ok = 0; \
        memcpy(&gl.name, &p, sizeof(p)); \
    } while (0);
    CS_PROCS(X)
#undef X
    g_ready = ok ? 1 : -1;
    return ok;
}

/* The GL objects died with the context; forget them. */
void msys_cs_reset(void) {
    g_ready = 0;
    g_ring = 0;
    g_ring_mem = NULL;
    g_ring_at = 0;
    g_spread = 0;
    g_spread_tried = 0;
    g_clock = 0;
    g_clock_mem = NULL;
    g_read_turn = 0;
    g_read_done = 0;
    memset(g_ring_fence, 0, sizeof(g_ring_fence));
    memset(g_reads, 0, sizeof(g_reads));
    memset(g_timers, 0, sizeof(g_timers));
    memset(g_timer_state, 0, sizeof(g_timer_state));
}

static uint32_t rd32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t rd64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }

static int64_t cs_error(const char *text, uint8_t *out, uint64_t cap) {
    size_t n = strlen(text);
    if (cap > 0) {
        if (n > cap) n = (size_t)cap;
        memcpy(out, text, n);
    }
    return CS_ERR - (int64_t)n;
}

static int64_t cs_program(const uint8_t *src, uint64_t len, uint8_t *out, uint64_t cap) {
    char log[2048];
    GLint ok = 0;
    GLint n = (GLint)len;
    const GLchar *text = (const GLchar *)src;
    GLuint sh = gl.CreateShader(GL_COMPUTE_SHADER);
    if (!sh) return cs_error("no compute shaders", out, cap);
    gl.ShaderSource(sh, 1, &text, &n);
    gl.CompileShader(sh);
    gl.GetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        log[0] = 0;
        gl.GetShaderInfoLog(sh, (GLsizei)sizeof(log), NULL, log);
        log[sizeof(log) - 1] = 0;
        gl.DeleteShader(sh);
        return cs_error(log, out, cap);
    }
    GLuint prog = gl.CreateProgram();
    gl.AttachShader(prog, sh);
    gl.LinkProgram(prog);
    gl.DeleteShader(sh);
    gl.GetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        log[0] = 0;
        gl.GetProgramInfoLog(prog, (GLsizei)sizeof(log), NULL, log);
        log[sizeof(log) - 1] = 0;
        gl.DeleteProgram(prog);
        return cs_error(log, out, cap);
    }
    return (int64_t)prog;
}

static int64_t cs_buffer(uint64_t size) {
    GLuint b = 0;
    const uint32_t zero = 0;
    while (gl.GetError() != 0) {}
    gl.CreateBuffers(1, &b);
    /* Only the card touches it, so the driver keeps it in the card's own memory. */
    gl.NamedBufferStorage(b, (GLsizeiptr)size, NULL, 0);
    if (gl.GetError() != 0) {
        gl.DeleteBuffers(1, &b);
        return CS_ERR;
    }
    gl.ClearNamedBufferData(b, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &zero);
    return (int64_t)b;
}

/* Room for n bytes in the ring, at most a part of it, starting on a multiple of 256. NULL if there's no ring. */
static uint8_t *cs_room(uint64_t n, uint64_t *off) {
    if (n > CS_PART) return NULL;
    if (g_ring == 0) {
        const GLbitfield how = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
        gl.CreateBuffers(1, &g_ring);
        gl.NamedBufferStorage(g_ring, (GLsizeiptr)(CS_PART * CS_RING_PARTS), NULL, how);
        g_ring_mem = (uint8_t *)gl.MapNamedBufferRange(g_ring, 0, (GLsizeiptr)(CS_PART * CS_RING_PARTS), how);
        g_ring_at = 0;
    }
    if (!g_ring_mem) return NULL;
    uint64_t at = (g_ring_at + 255u) & ~(uint64_t)255u;
    uint64_t part = g_ring_at / CS_PART;
    if (at + n > (part + 1) * CS_PART) {
        g_ring_fence[part] = gl.FenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        part = (part + 1) % CS_RING_PARTS;
        at = part * CS_PART;
        if (g_ring_fence[part]) {
            gl.ClientWaitSync(g_ring_fence[part], GL_SYNC_FLUSH_COMMANDS_BIT, 1000000000u);
            gl.DeleteSync(g_ring_fence[part]);
            g_ring_fence[part] = NULL;
        }
    }
    /* One short of the part's end at most, so g_ring_at always names the part in use. */
    g_ring_at = at + n < (part + 1) * CS_PART ? at + n : at + n - 1;
    *off = at;
    return g_ring_mem + at;
}

/* Spreads records of one length over a buffer in a single dispatch: a driver runs copies one after another, and a
 * few thousand small ones take longer than everything else in a frame. */
static const char *const CS_SPREAD =
    "#version 430\n"
    "layout(local_size_x = 64) in;\n"
    "layout(std430, binding = 0) readonly buffer From { uint from[]; };\n"
    "layout(std430, binding = 1) writeonly buffer To { uint to[]; };\n"
    "layout(std140, binding = 28) uniform Block { uvec4 b; };\n"
    "void main() {\n"
    "    uint i = gl_GlobalInvocationID.x;\n"
    "    if (i >= b.z) return;\n"
    "    uint at = i / b.x * b.y, k = i % b.x;\n"
    "    to[from[at] / 4u + k] = from[at + 4u + k];\n"
    "}\n";
/* Something was written that a later dispatch may read. */
static int g_written;

static int64_t cs_program(const uint8_t *src, uint64_t len, uint8_t *out, uint64_t cap);

static GLuint cs_current(void) {
    GLint prog = 0;
    uint32_t known = msys_gl_current_program();
    if (known != UINT32_MAX) return known;
    gl.GetIntegerv(GL_CURRENT_PROGRAM, &prog);
    return (GLuint)prog;
}

/* Whether it could: count records of n bytes each, in the ring at from. */
static int cs_spread(GLuint buffer, uint64_t from, uint64_t bytes, uint64_t count, uint64_t n) {
    uint64_t words = count * (n / 4), at = 0;
    if (count < 4 || (n & 3u) != 0 || words > (uint64_t)65535u * 64u) return 0;
    if (!g_spread_tried) {
        g_spread_tried = 1;
        int64_t made = cs_program((const uint8_t *)CS_SPREAD, strlen(CS_SPREAD), NULL, 0);
        g_spread = made > 0 ? (GLuint)made : 0;
    }
    if (g_spread == 0) return 0;
    uint8_t *mem = cs_room(256, &at);
    if (!mem) return 0;
    uint32_t block[4] = { (uint32_t)(n / 4), (uint32_t)((16 + ((n + 7) & ~(uint64_t)7)) / 4), (uint32_t)words, 0 };
    memcpy(mem, block, sizeof(block));
    GLuint prog = cs_current();
    gl.UseProgram(g_spread);
    gl.BindBufferRange(GL_SHADER_STORAGE_BUFFER, 0, g_ring, (GLintptr)from, (GLsizeiptr)bytes);
    gl.BindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, buffer);
    gl.BindBufferRange(GL_UNIFORM_BUFFER, CS_FIRST_UBO, g_ring, (GLintptr)at, 16);
    gl.DispatchCompute((GLuint)((words + 63) / 64), 1, 1);
    gl.UseProgram(prog);
    return 1;
}

/* data: any number of (u64 offset, u64 length, bytes padded to 8). Ones of the same length mustn't overlap. */
static int64_t cs_write(GLuint buffer, const uint8_t *data, uint64_t len) {
    uint64_t at = 0;
    while (at + 16 <= len) {
        /* As many as fit in a part of the ring go up in one piece, then the card hands them out. */
        uint64_t most = len - at < CS_PART ? len - at : CS_PART;
        uint64_t end = at, from = 0, count = 0, one = rd64(data + at + 8);
        while (end + 16 <= len) {
            uint64_t n = rd64(data + end + 8);
            if (n > len - end - 16) return CS_ERR;
            uint64_t next = end + 16 + ((n + 7) & ~(uint64_t)7);
            if (next - at > most) break;
            if (n != one) one = 0;
            count++;
            end = next;
        }
        if (end == at) {
            /* One that's larger than a part goes in pieces. */
            uint64_t to = rd64(data + at), n = rd64(data + at + 8);
            for (uint64_t k = 0; k < n; k += CS_PART) {
                uint64_t some = n - k < CS_PART ? n - k : CS_PART;
                uint8_t *mem = cs_room(some, &from);
                if (!mem) return CS_ERR;
                memcpy(mem, data + at + 16 + k, (size_t)some);
                gl.CopyNamedBufferSubData(g_ring, buffer, (GLintptr)from, (GLintptr)(to + k), (GLsizeiptr)some);
            }
            at += 16 + ((n + 7) & ~(uint64_t)7);
            continue;
        }
        uint8_t *mem = cs_room(end - at, &from);
        if (!mem) return CS_ERR;
        memcpy(mem, data + at, (size_t)(end - at));
        g_written = 1;
        if (one != 0 && cs_spread(buffer, from, end - at, count, one)) {
            at = end;
            continue;
        }
        for (uint64_t k = at; k < end;) {
            uint64_t to = rd64(data + k), n = rd64(data + k + 8);
            uint64_t src = k + 16, all = n;
            k += 16 + ((n + 7) & ~(uint64_t)7);
            if (all > 0) gl.CopyNamedBufferSubData(g_ring, buffer, (GLintptr)(from + src - at), (GLintptr)to, (GLsizeiptr)all);
        }
        at = end;
    }
    return 0;
}

static int64_t cs_image(uint32_t w, uint32_t h, uint32_t layers, uint32_t levels) {
    GLint unit = 0;
    GLint was = 0;
    GLuint t = 0;
    gl.GetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    gl.ActiveTexture(GL_TEXTURE0 + CS_FIRST_UNIT);
    gl.GetIntegerv(GL_TEXTURE_BINDING_2D_ARRAY, &was);
    gl.GenTextures(1, &t);
    gl.BindTexture(GL_TEXTURE_2D_ARRAY, t);
    while (gl.GetError() != 0) {}
    gl.TexStorage3D(GL_TEXTURE_2D_ARRAY, (GLsizei)levels, GL_RGBA8, (GLsizei)w, (GLsizei)h, (GLsizei)layers);
    GLenum err = gl.GetError();
    gl.TexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, levels > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    gl.TexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl.TexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl.TexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl.TexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, (GLint)levels - 1);
    gl.BindTexture(GL_TEXTURE_2D_ARRAY, (GLuint)was);
    gl.ActiveTexture((GLenum)unit);
    if (err != 0) {
        gl.DeleteTextures(1, &t);
        return CS_ERR;
    }
    return (int64_t)t;
}

static void cs_poll_timers(void) {
    if (!g_clock_mem) return;
    for (int i = 0; i < CS_TIMERS; i++) {
        if (g_timer_state[i] != 1) continue;
        /* It may land a half at a time. */
        uint64_t ns = g_clock_mem[i];
        if ((uint32_t)ns == UINT32_MAX || (ns >> 32) == UINT32_MAX) continue;
        g_timer_state[i] = 0;
        g_last_ns = ns;
        g_total_ns += g_last_ns;
        g_timed += g_timer_tag[i];
    }
}

static int cs_start_timer(uint32_t tag) {
    if (g_clock == 0) {
        const GLbitfield how = GL_MAP_READ_BIT | GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
        gl.CreateBuffers(1, &g_clock);
        gl.NamedBufferStorage(g_clock, CS_TIMERS * 8, NULL, how | GL_CLIENT_STORAGE_BIT);
        g_clock_mem = (volatile uint64_t *)gl.MapNamedBufferRange(g_clock, 0, CS_TIMERS * 8, how);
        gl.GenQueries(CS_TIMERS, g_timers);
    }
    if (!g_clock_mem) return -1;
    for (int i = 0; i < CS_TIMERS; i++) {
        if (g_timer_state[i] != 0) continue;
        gl.BeginQuery(GL_TIME_ELAPSED, g_timers[i]);
        g_timer_tag[i] = tag;
        return i;
    }
    return -1;
}

static void cs_stop_timer(int i) {
    gl.EndQuery(GL_TIME_ELAPSED);
    g_clock_mem[i] = CS_UNTIMED;
    gl.BindBuffer(GL_QUERY_BUFFER, g_clock);
    gl.GetQueryObjectui64v(g_timers[i], GL_QUERY_RESULT, (uint64_t *)(uintptr_t)(i * 8));
    gl.BindBuffer(GL_QUERY_BUFFER, 0);
    g_timer_state[i] = 1;
}

/* data: u32 passes, u32 tag (what the time counts towards, 0 for untimed), then for each pass:
 * u32 program, groups x, y, z, buffers, images, textures, uniform bytes; buffer ids; images as
 * (texture, level, layer, 0 to read, 1 to write or 2 for both); texture ids; the uniform block, padded to 4. */
static int64_t cs_dispatch(const uint8_t *data, uint64_t len) {
    enum { ALIGN = 256, MOST = 1024 };
    if (len < 8) return CS_ERR;
    uint32_t passes = rd32(data);
    uint32_t tag = rd32(data + 4);
    if (passes > MOST) return CS_ERR;
    /* Every pass's uniforms go up together. */
    uint64_t base = 0;
    uint8_t *blocks = cs_room((uint64_t)passes * 512u + ALIGN, &base);
    if (!blocks) return CS_ERR;
    uint64_t at = 8;
    size_t used = 0;
    for (uint32_t p = 0; p < passes && at + 32 <= len; p++) {
        uint32_t h[8];
        memcpy(h, data + at, 32);
        at += 32 + (uint64_t)h[4] * 4 + (uint64_t)h[5] * 16 + (uint64_t)h[6] * 4;
        if (at + h[7] > len || h[7] > 512) return CS_ERR;
        memcpy(blocks + used, data + at, h[7]);
        at += ((uint64_t)h[7] + 3) & ~(uint64_t)3;
        used += (h[7] + ALIGN - 1u) & ~(size_t)(ALIGN - 1u);
    }
    GLuint prog = cs_current();
    if (g_written) gl.MemoryBarrier(GL_ALL_BARRIER_BITS);
    g_written = 0;
    int timer = tag != 0 ? cs_start_timer(tag) : -1;
    at = 8;
    used = 0;
    GLuint last = 0;
    int64_t done = 0;
    for (uint32_t p = 0; p < passes && at + 32 <= len; p++) {
        uint32_t h[8];
        memcpy(h, data + at, 32);
        at += 32;
        if (h[6] > CS_MAX_TEXTURES) break;
        if (h[0] != last) gl.UseProgram(h[0]);
        last = h[0];
        for (uint32_t i = 0; i < h[4]; i++, at += 4) gl.BindBufferBase(GL_SHADER_STORAGE_BUFFER, i, rd32(data + at));
        for (uint32_t i = 0; i < h[5]; i++, at += 16) {
            gl.BindImageTexture(i, rd32(data + at), (GLint)rd32(data + at + 4), 1, (GLint)rd32(data + at + 8),
                rd32(data + at + 12) == 0 ? GL_READ_ONLY : rd32(data + at + 12) == 1 ? GL_WRITE_ONLY : GL_READ_WRITE, GL_RGBA8);
        }
        for (uint32_t i = 0; i < h[6]; i++, at += 4) {
            gl.BindTextureUnit(CS_FIRST_UNIT + i, rd32(data + at));
            gl.BindSampler(CS_FIRST_UNIT + i, 0);
        }
        if (h[7] > 0) {
            gl.BindBufferRange(GL_UNIFORM_BUFFER, CS_FIRST_UBO, g_ring, (GLintptr)(base + used), (GLsizeiptr)((h[7] + 15u) & ~15u));
            used += (h[7] + ALIGN - 1u) & ~(size_t)(ALIGN - 1u);
            at += ((uint64_t)h[7] + 3) & ~(uint64_t)3;
        }
        gl.DispatchCompute(h[1], h[2], h[3]);
        gl.MemoryBarrier(GL_ALL_BARRIER_BITS);
        done++;
    }
    if (timer >= 0) cs_stop_timer(timer);
    gl.UseProgram(prog);
    return done;
}

/* A read's place, its memory at least len bytes. */
static int cs_free_read(uint64_t len) {
    int i = 0;
    while (i < CS_MAX_READS && (g_reads[i].used || (g_reads[i].buffer != 0 && g_reads[i].room != len))) i++;
    if (i == CS_MAX_READS) {
        for (i = 0; i < CS_MAX_READS && g_reads[i].used; i++) {}
        if (i == CS_MAX_READS) return -1;
        gl.DeleteBuffers(1, &g_reads[i].buffer);
        g_reads[i].buffer = 0;
    }
    CsRead *r = &g_reads[i];
    if (r->buffer == 0) {
        const GLbitfield how = GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
        gl.CreateBuffers(1, &r->buffer);
        gl.NamedBufferStorage(r->buffer, (GLsizeiptr)len, NULL, how | GL_CLIENT_STORAGE_BIT);
        r->mem = (const uint8_t *)gl.MapNamedBufferRange(r->buffer, 0, (GLsizeiptr)len, how);
        r->room = len;
        if (!r->mem) {
            gl.DeleteBuffers(1, &r->buffer);
            r->buffer = 0;
            return -1;
        }
    }
    return i;
}

static int64_t cs_reading(int i, uint64_t len) {
    g_reads[i].fence = gl.FenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    g_reads[i].len = len;
    g_reads[i].used = 1;
    g_reads[i].looks = 0;
    g_reads[i].turn = ++g_read_turn;
    return i + 1;
}

/* Starts copying an image layer back to the processor; CS_POLL picks it up. */
static int64_t cs_read(GLuint image, uint32_t level, uint32_t layer, uint32_t w, uint32_t h) {
    uint64_t len = (uint64_t)w * h * 4;
    int i = cs_free_read(len);
    if (i < 0) return CS_ERR;
    gl.BindBuffer(GL_PIXEL_PACK_BUFFER, g_reads[i].buffer);
    gl.PixelStorei(GL_PACK_ALIGNMENT, 4);
    gl.PixelStorei(GL_PACK_ROW_LENGTH, 0);
    gl.GetTextureSubImage(image, (GLint)level, 0, 0, (GLint)layer, (GLsizei)w, (GLsizei)h, 1, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)len, NULL);
    gl.BindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    return cs_reading(i, len);
}

static int64_t cs_read_buffer(GLuint buffer, uint64_t off, uint64_t len) {
    int i = cs_free_read(len);
    if (i < 0) return CS_ERR;
    gl.MemoryBarrier(GL_ALL_BARRIER_BITS);
    gl.CopyNamedBufferSubData(buffer, g_reads[i].buffer, (GLintptr)off, 0, (GLsizeiptr)len);
    return cs_reading(i, len);
}

/* 0 while it isn't there yet, else its length, and it's done with. */
static int64_t cs_poll(uint64_t handle, uint8_t *out, uint64_t cap) {
    if (handle == 0 || handle > CS_MAX_READS || !g_reads[handle - 1].used) return CS_ERR;
    CsRead *r = &g_reads[handle - 1];
    if (r->turn > g_read_done) {
        /* Looking is a question too, so only now and then: nothing waits for a read. */
        if ((++r->looks & 7) != 0) return 0;
        GLenum s = gl.ClientWaitSync(r->fence, 0, 0);
        if (s != GL_ALREADY_SIGNALED && s != GL_CONDITION_SATISFIED) return 0;
        g_read_done = r->turn;
    }
    if (cap < r->len) return CS_ERR;
    memcpy(out, r->mem, (size_t)r->len);
    gl.DeleteSync(r->fence);
    r->fence = NULL;
    r->used = 0;
    return (int64_t)r->len;
}

/* data: u32 level, layer, x, y, w, h, then w * h RGBA pixels. */
static int64_t cs_upload(GLuint image, const uint8_t *data, uint64_t len) {
    if (len < 24) return CS_ERR;
    uint32_t h[6];
    memcpy(h, data, 24);
    uint64_t n = (uint64_t)h[4] * h[5] * 4, from = 0;
    if (n > len - 24) return CS_ERR;
    uint8_t *mem = cs_room(n, &from);
    if (!mem) return CS_ERR;
    memcpy(mem, data + 24, (size_t)n);
    gl.PixelStorei(GL_UNPACK_ALIGNMENT, 4);
    gl.PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    gl.PixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    gl.PixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    gl.BindBuffer(GL_PIXEL_UNPACK_BUFFER, g_ring);
    gl.TextureSubImage3D(image, (GLint)h[0], (GLint)h[2], (GLint)h[3], (GLint)h[1], (GLsizei)h[4], (GLsizei)h[5], 1, GL_RGBA, GL_UNSIGNED_BYTE, (const void *)(uintptr_t)from);
    gl.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    return 0;
}

/* Copies a rectangle of an image layer into the UI's sprite atlas, without it leaving the card. */
int32_t msys_cs_copy(uint32_t src, uint32_t src_layer, int32_t sx, int32_t sy, uint32_t dst, int32_t dx, int32_t dy, int32_t dst_layer, int32_t w, int32_t h) {
    if (!cs_load() || src == 0 || dst == 0 || w <= 0 || h <= 0) return 0;
    gl.CopyImageSubData(src, GL_TEXTURE_2D_ARRAY, 0, sx, sy, (GLint)src_layer, dst, GL_TEXTURE_2D_ARRAY, 0, dx, dy, dst_layer, w, h, 1);
    return 1;
}

/* in: u32 call, u32 unused, u64 a, u64 b, then the call's bytes. Negative on failure; a program that
 * doesn't compile gives -1 less the length of the message in out. */
int64_t msys_cs_call(uint64_t in_ptr, uint64_t in_len, uint64_t out_ptr, uint64_t out_cap) {
    const uint8_t *in = (const uint8_t *)(uintptr_t)in_ptr;
    uint8_t *out = (uint8_t *)(uintptr_t)out_ptr;
    if (!in || in_len < 24) return CS_ERR;
    if (!out) out_cap = 0;
    uint32_t call = rd32(in);
    uint64_t a = rd64(in + 8);
    uint64_t b = rd64(in + 16);
    const uint8_t *data = in + 24;
    uint64_t len = in_len - 24;
    if (!cs_load()) return CS_ERR;
    switch (call) {
        case CS_CAPS: {
            GLint blocks = 0;
            gl.GetIntegerv(GL_MAX_COMPUTE_SHADER_STORAGE_BLOCKS, &blocks);
            return blocks;
        }
        case CS_PROGRAM: return cs_program(data, len, out, out_cap);
        case CS_BUFFER: return cs_buffer(a);
        case CS_WRITE: return cs_write((GLuint)a, data, len);
        case CS_IMAGE: return cs_image((uint32_t)(a & 0xFFFFu), (uint32_t)((a >> 16) & 0xFFFFu), (uint32_t)(a >> 32), (uint32_t)b);
        case CS_DISPATCH: return cs_dispatch(data, len);
        case CS_READ: return cs_read((GLuint)a, (uint32_t)(b & 0xFFu), (uint32_t)((b >> 8) & 0xFFFFFFu), (uint32_t)((b >> 32) & 0xFFFFu), (uint32_t)(b >> 48));
        case CS_READ_BUFFER: return cs_read_buffer((GLuint)a, b & 0xFFFFFFFFu, b >> 32);
        case CS_POLL: return cs_poll(a, out, out_cap);
        case CS_UPLOAD: return cs_upload((GLuint)a, data, len);
        case CS_FREE_BUFFER: { GLuint id = (GLuint)a; gl.DeleteBuffers(1, &id); return 0; }
        case CS_FREE_IMAGE: { GLuint id = (GLuint)a; gl.DeleteTextures(1, &id); return 0; }
        case CS_FREE_PROGRAM: gl.DeleteProgram((GLuint)a); return 0;
        case CS_TIME: {
            cs_poll_timers();
            if (out_cap >= 24) {
                memcpy(out, &g_last_ns, 8);
                memcpy(out + 8, &g_total_ns, 8);
                memcpy(out + 16, &g_timed, 8);
            }
            if (a != 0) { g_total_ns = 0; g_timed = 0; }
            return 24;
        }
        default: return CS_ERR;
    }
}
