/* Compute shaders for mods: programs, storage buffers, images and dispatches on the game's own GL context.
 *
 * One entry point, msys_cs_call, takes a small header and whatever bytes the call needs. It runs on the
 * render thread only, inside a hook, and leaves the GL state it touches as it found it: the current
 * program, the active texture unit, the generic copy, pixel and uniform bindings. The storage, image and
 * high texture units it uses are ones the game and Marrow's own renderer don't. */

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
    CS_TIMERS = 8,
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
#define GL_UNIFORM_BUFFER_BINDING 0x8A28
#define GL_COPY_WRITE_BUFFER 0x8F37
#define GL_COPY_WRITE_BUFFER_BINDING 0x8F37
#define GL_COPY_READ_BUFFER 0x8F36
#define GL_COPY_READ_BUFFER_BINDING 0x8F36
#define GL_PIXEL_PACK_BUFFER 0x88EB
#define GL_PIXEL_PACK_BUFFER_BINDING 0x88ED
#define GL_PIXEL_UNPACK_BUFFER 0x88EC
#define GL_PIXEL_UNPACK_BUFFER_BINDING 0x88EF
#define GL_DYNAMIC_DRAW 0x88E8
#define GL_DYNAMIC_COPY 0x88EA
#define GL_STREAM_READ 0x88E1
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
#define GL_TIME_ELAPSED 0x88BF
#define GL_QUERY_RESULT 0x8866
#define GL_QUERY_RESULT_AVAILABLE 0x8867
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#define GL_UNPACK_SKIP_ROWS 0x0CF3
#define GL_UNPACK_SKIP_PIXELS 0x0CF4
#define GL_PACK_ALIGNMENT 0x0D05
#define GL_PACK_ROW_LENGTH 0x0D02
#define GL_MAX_COMPUTE_SHADER_STORAGE_BLOCKS 0x90DB
#define GL_MAX_SHADER_STORAGE_BLOCK_SIZE 0x90DE
#define GL_VENDOR 0x1F00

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
    X(void, GenBuffers, (GLsizei, GLuint *)) \
    X(void, DeleteBuffers, (GLsizei, const GLuint *)) \
    X(void, BindBuffer, (GLenum, GLuint)) \
    X(void, BindBufferBase, (GLenum, GLuint, GLuint)) \
    X(void, BufferData, (GLenum, GLsizeiptr, const void *, GLenum)) \
    X(void, BufferSubData, (GLenum, GLintptr, GLsizeiptr, const void *)) \
    X(void, CopyBufferSubData, (GLenum, GLenum, GLintptr, GLintptr, GLsizeiptr)) \
    X(void *, MapBufferRange, (GLenum, GLintptr, GLsizeiptr, GLbitfield)) \
    X(GLboolean, UnmapBuffer, (GLenum)) \
    X(void, ClearBufferData, (GLenum, GLenum, GLenum, GLenum, const void *)) \
    X(void, GenTextures, (GLsizei, GLuint *)) \
    X(void, DeleteTextures, (GLsizei, const GLuint *)) \
    X(void, BindTexture, (GLenum, GLuint)) \
    X(void, ActiveTexture, (GLenum)) \
    X(void, BindSampler, (GLuint, GLuint)) \
    X(void, TexStorage3D, (GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLsizei)) \
    X(void, TexSubImage3D, (GLenum, GLint, GLint, GLint, GLint, GLsizei, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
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
    X(void, GetQueryObjectiv, (GLuint, GLenum, GLint *)) \
    X(void, GetQueryObjectui64v, (GLuint, GLenum, uint64_t *)) \
    X(const unsigned char *, GetString, (GLenum)) \
    X(void, BindTextureUnit, (GLuint, GLuint)) \
    X(void, NamedBufferData, (GLuint, GLsizeiptr, const void *, GLenum)) \
    X(void, NamedBufferSubData, (GLuint, GLintptr, GLsizeiptr, const void *)) \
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
    GLsync fence;
    uint64_t len;
    int used;
} CsRead;

static int g_ready; /* 0 not tried, 1 works, -1 doesn't */
static CsRead g_reads[CS_MAX_READS];
static GLuint g_ubo;
static GLuint g_timers[CS_TIMERS];
static uint64_t g_timer_tag[CS_TIMERS];
static int g_timer_state[CS_TIMERS]; /* 0 free, 1 waiting */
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
    g_ubo = 0;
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
    GLint was = 0;
    GLuint b = 0;
    gl.GetIntegerv(GL_COPY_WRITE_BUFFER_BINDING, &was);
    gl.GenBuffers(1, &b);
    gl.BindBuffer(GL_COPY_WRITE_BUFFER, b);
    while (gl.GetError() != 0) {}
    gl.BufferData(GL_COPY_WRITE_BUFFER, (GLsizeiptr)size, NULL, GL_DYNAMIC_DRAW);
    if (gl.GetError() != 0) {
        gl.BindBuffer(GL_COPY_WRITE_BUFFER, (GLuint)was);
        gl.DeleteBuffers(1, &b);
        return CS_ERR;
    }
    const uint32_t zero = 0;
    gl.ClearBufferData(GL_COPY_WRITE_BUFFER, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &zero);
    gl.BindBuffer(GL_COPY_WRITE_BUFFER, (GLuint)was);
    return (int64_t)b;
}

/* data: any number of (u64 offset, u64 length, bytes padded to 8). */
static int64_t cs_write(GLuint buffer, const uint8_t *data, uint64_t len) {
    uint64_t at = 0;
    while (at + 16 <= len) {
        uint64_t off = rd64(data + at);
        uint64_t n = rd64(data + at + 8);
        at += 16;
        if (n > len - at) break;
        if (n > 0) gl.NamedBufferSubData(buffer, (GLintptr)off, (GLsizeiptr)n, data + at);
        at += (n + 7) & ~(uint64_t)7;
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
    for (int i = 0; i < CS_TIMERS; i++) {
        if (g_timer_state[i] != 1) continue;
        GLint done = 0;
        gl.GetQueryObjectiv(g_timers[i], GL_QUERY_RESULT_AVAILABLE, &done);
        if (!done) continue;
        uint64_t ns = 0;
        gl.GetQueryObjectui64v(g_timers[i], GL_QUERY_RESULT, &ns);
        g_timer_state[i] = 0;
        g_last_ns = ns;
        g_total_ns += ns;
        g_timed += g_timer_tag[i];
    }
}

/* data: u32 passes, u32 tag (what the time counts towards, 0 for untimed), then for each pass:
 * u32 program, groups x, y, z, buffers, images, textures, uniform bytes; buffer ids; images as
 * (texture, level, layer, 0 to read, 1 to write or 2 for both); texture ids; the uniform block, padded to 4. */
static int64_t cs_dispatch(const uint8_t *data, uint64_t len) {
    /* Asking GL anything makes a threaded driver stop and catch up, which costs more than the work itself:
     * the current program is the one thing asked for, and nothing else the game relies on is touched. */
    enum { ALIGN = 256, MOST = 1024 };
    static uint8_t *blocks;
    static size_t room;
    if (len < 8) return CS_ERR;
    uint32_t passes = rd32(data);
    uint32_t tag = rd32(data + 4);
    if (passes > MOST) return CS_ERR;
    if (g_ubo == 0) gl.GenBuffers(1, &g_ubo);
    /* Every pass's uniforms go up together. */
    size_t need = (size_t)passes * 512u;
    if (room < need) {
        uint8_t *more = (uint8_t *)realloc(blocks, need);
        if (!more) return CS_ERR;
        blocks = more;
        room = need;
    }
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
    if (used > 0) gl.NamedBufferData(g_ubo, (GLsizeiptr)used, blocks, GL_DYNAMIC_DRAW);
    GLint prog = 0;
    uint32_t known = msys_gl_current_program();
    if (known != UINT32_MAX) prog = (GLint)known;
    else gl.GetIntegerv(GL_CURRENT_PROGRAM, &prog);
    int timer = -1;
    cs_poll_timers();
    if (tag != 0) {
        for (int i = 0; i < CS_TIMERS && timer < 0; i++) if (g_timer_state[i] == 0) timer = i;
        if (timer >= 0) {
            if (g_timers[timer] == 0) gl.GenQueries(1, &g_timers[timer]);
            gl.BeginQuery(GL_TIME_ELAPSED, g_timers[timer]);
        }
    }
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
            gl.BindBufferRange(GL_UNIFORM_BUFFER, CS_FIRST_UBO, g_ubo, (GLintptr)used, (GLsizeiptr)((h[7] + 15u) & ~15u));
            used += (h[7] + ALIGN - 1u) & ~(size_t)(ALIGN - 1u);
            at += ((uint64_t)h[7] + 3) & ~(uint64_t)3;
        }
        gl.DispatchCompute(h[1], h[2], h[3]);
        gl.MemoryBarrier(GL_ALL_BARRIER_BITS);
        done++;
    }
    if (timer >= 0) {
        gl.EndQuery(GL_TIME_ELAPSED);
        g_timer_state[timer] = 1;
        g_timer_tag[timer] = tag;
    }
    gl.UseProgram((GLuint)prog);
    return done;
}

static int cs_free_read(void) {
    for (int i = 0; i < CS_MAX_READS; i++) if (!g_reads[i].used) return i;
    return -1;
}

/* Starts copying an image layer back to the processor; CS_POLL picks it up. */
static int64_t cs_read(GLuint image, uint32_t level, uint32_t layer, uint32_t w, uint32_t h) {
    int i = cs_free_read();
    if (i < 0) return CS_ERR;
    GLint was = 0;
    uint64_t len = (uint64_t)w * h * 4;
    gl.GetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &was);
    if (g_reads[i].buffer == 0) gl.GenBuffers(1, &g_reads[i].buffer);
    gl.BindBuffer(GL_PIXEL_PACK_BUFFER, g_reads[i].buffer);
    gl.BufferData(GL_PIXEL_PACK_BUFFER, (GLsizeiptr)len, NULL, GL_STREAM_READ);
    gl.PixelStorei(GL_PACK_ALIGNMENT, 4);
    gl.PixelStorei(GL_PACK_ROW_LENGTH, 0);
    gl.GetTextureSubImage(image, (GLint)level, 0, 0, (GLint)layer, (GLsizei)w, (GLsizei)h, 1, GL_RGBA, GL_UNSIGNED_BYTE, (GLsizei)len, NULL);
    gl.BindBuffer(GL_PIXEL_PACK_BUFFER, (GLuint)was);
    g_reads[i].fence = gl.FenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    g_reads[i].len = len;
    g_reads[i].used = 1;
    return i + 1;
}

static int64_t cs_read_buffer(GLuint buffer, uint64_t off, uint64_t len) {
    int i = cs_free_read();
    if (i < 0) return CS_ERR;
    GLint was_r = 0, was_w = 0;
    gl.GetIntegerv(GL_COPY_READ_BUFFER_BINDING, &was_r);
    gl.GetIntegerv(GL_COPY_WRITE_BUFFER_BINDING, &was_w);
    if (g_reads[i].buffer == 0) gl.GenBuffers(1, &g_reads[i].buffer);
    gl.BindBuffer(GL_COPY_WRITE_BUFFER, g_reads[i].buffer);
    gl.BufferData(GL_COPY_WRITE_BUFFER, (GLsizeiptr)len, NULL, GL_STREAM_READ);
    gl.BindBuffer(GL_COPY_READ_BUFFER, buffer);
    gl.CopyBufferSubData(GL_COPY_READ_BUFFER, GL_COPY_WRITE_BUFFER, (GLintptr)off, 0, (GLsizeiptr)len);
    gl.BindBuffer(GL_COPY_READ_BUFFER, (GLuint)was_r);
    gl.BindBuffer(GL_COPY_WRITE_BUFFER, (GLuint)was_w);
    g_reads[i].fence = gl.FenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    g_reads[i].len = len;
    g_reads[i].used = 1;
    return i + 1;
}

/* 0 while it isn't there yet, else its length, and it's done with. */
static int64_t cs_poll(uint64_t handle, uint8_t *out, uint64_t cap) {
    if (handle == 0 || handle > CS_MAX_READS || !g_reads[handle - 1].used) return CS_ERR;
    CsRead *r = &g_reads[handle - 1];
    GLenum s = gl.ClientWaitSync(r->fence, 0, 0);
    if (s != GL_ALREADY_SIGNALED && s != GL_CONDITION_SATISFIED) return 0;
    if (cap < r->len) return CS_ERR;
    GLint was = 0;
    gl.GetIntegerv(GL_COPY_READ_BUFFER_BINDING, &was);
    gl.BindBuffer(GL_COPY_READ_BUFFER, r->buffer);
    const void *p = gl.MapBufferRange(GL_COPY_READ_BUFFER, 0, (GLsizeiptr)r->len, GL_MAP_READ_BIT);
    if (p) memcpy(out, p, (size_t)r->len);
    gl.UnmapBuffer(GL_COPY_READ_BUFFER);
    gl.BindBuffer(GL_COPY_READ_BUFFER, (GLuint)was);
    gl.DeleteSync(r->fence);
    r->fence = NULL;
    r->used = 0;
    return p ? (int64_t)r->len : CS_ERR;
}

/* data: u32 level, layer, x, y, w, h, then w * h RGBA pixels. */
static int64_t cs_upload(GLuint image, const uint8_t *data, uint64_t len) {
    if (len < 24) return CS_ERR;
    uint32_t h[6];
    memcpy(h, data, 24);
    if ((uint64_t)h[4] * h[5] * 4 > len - 24) return CS_ERR;
    GLint unit = 0, was = 0, pbo = 0;
    gl.GetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    gl.GetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &pbo);
    gl.ActiveTexture(GL_TEXTURE0 + CS_FIRST_UNIT);
    gl.GetIntegerv(GL_TEXTURE_BINDING_2D_ARRAY, &was);
    gl.BindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    gl.BindTexture(GL_TEXTURE_2D_ARRAY, image);
    gl.PixelStorei(GL_UNPACK_ALIGNMENT, 4);
    gl.PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    gl.PixelStorei(GL_UNPACK_SKIP_ROWS, 0);
    gl.PixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    gl.TexSubImage3D(GL_TEXTURE_2D_ARRAY, (GLint)h[0], (GLint)h[2], (GLint)h[3], (GLint)h[1], (GLsizei)h[4], (GLsizei)h[5], 1, GL_RGBA, GL_UNSIGNED_BYTE, data + 24);
    gl.BindTexture(GL_TEXTURE_2D_ARRAY, (GLuint)was);
    gl.BindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)pbo);
    gl.ActiveTexture((GLenum)unit);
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
