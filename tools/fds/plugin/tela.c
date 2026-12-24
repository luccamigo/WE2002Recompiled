/* Desenho das telas do FDS: retângulos, imagens e letras em OpenGL. Veja tela.h. */
#include "fds.h"
#include "tela.h"
#include "host_overlay.h"
#include "psx_sdl.h"
#if defined(PSX_SDL3)
#include <SDL3/SDL_opengl.h>
#else
#include <SDL_opengl.h>
#endif
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include "../../../recomp-ui/src/third_party/stb_truetype.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif
unsigned char *stbi_load_from_memory(const unsigned char *, int, int *, int *, int *, int);   /* psx_window_icon.cpp */
void stbi_image_free(void *);

typedef struct { float x, y, u, v, lx, ly, mw, mh, raio, borda; uint8_t cor[4], corb[4]; } Vert;
typedef struct { int tex, ini, n; float corte[4]; } Lote;      /* tex: -1 nada, 0 letras, 1.. imagem + 1 */
typedef struct { Vert *v; int nv, cv; Lote *l; int nl, cl; } Lista;

static SDL_mutex *trava;
static Lista lista[2]; static int pronta = 1;                   /* a outra é a que está sendo montada */
#define NOVA (&lista[!pronta])
static float mdx, mdy, mesc = 1, malfa = 1, corte[4];
static volatile float escala = 1;                               /* pontos da janela por ponto do quadro */
static volatile uint32_t quadros_gl;

/* ---- letras ---- */
#define ATL 2048
#define NFONTE 11       /* a última é a dos nomes da abertura (clubes.c) */
typedef struct { uint8_t *dados; stbtt_fontinfo f; char nome[72]; } Fonte;
typedef struct { uint32_t chave; int16_t x, y, w, h, ox, oy; } Glifo;      /* chave = fonte, tamanho e letra */
static Fonte fonte[NFONTE];
static Glifo glifo[8192];
static uint8_t *atlas; static int atl_x, atl_y, atl_h, atl_n, atl_sujo;

int tela_fonte(int n, const char *arquivo) {
    uint8_t *d;
    if (n < 0 || n >= NFONTE) return 0;
    if (fonte[n].dados && !strcmp(fonte[n].nome, arquivo)) return 1;
    d = fds_le(arquivo, NULL);
    if (!d) return 0;
    free(fonte[n].dados); fonte[n].dados = NULL;
    if (stbtt_GetFontOffsetForIndex(d, 0) < 0 || !stbtt_InitFont(&fonte[n].f, d, stbtt_GetFontOffsetForIndex(d, 0))) { free(d); return 0; }
    fonte[n].dados = d; snprintf(fonte[n].nome, sizeof fonte[n].nome, "%s", arquivo);
    memset(glifo, 0, sizeof glifo); atl_x = atl_y = atl_h = atl_n = 0;      /* letras da fonte antiga não servem mais */
    return 1;
}

static int letra(const char **p) {      /* próximo caractere em UTF-8 */
    const uint8_t *s = (const uint8_t *)*p; int c = *s, n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
    if (!c) return 0;
    if (!n) { (*p)++; return '?'; }
    if (n > 1) c &= 0x7F >> n;
    for (int i = 1; i < n; i++) { if ((s[i] & 0xC0) != 0x80) { *p += i; return '?'; } c = c << 6 | (s[i] & 0x3F); }
    *p += n;
    return c;
}

static Glifo *pega(int nf, int px, int c) {
    Fonte *f = &fonte[nf]; uint32_t ch = (uint32_t)(nf + 1) << 27 | (uint32_t)(px & 0x3FF) << 17 | (uint32_t)(c & 0x1FFFF), i = ch * 2654435761u >> 19;
    int x0, y0, x1, y1, w, h; float s;
    for (; glifo[i].chave; i = (i + 1) & 8191) if (glifo[i].chave == ch) return &glifo[i];
    if (!atlas) atlas = calloc(ATL, ATL);
    if (!atlas) return NULL;
    s = stbtt_ScaleForPixelHeight(&f->f, (float)px);
    stbtt_GetCodepointBitmapBox(&f->f, c, s, s, &x0, &y0, &x1, &y1); w = x1 - x0; h = y1 - y0;
    if (atl_x + w + 2 > ATL) { atl_x = 0; atl_y += atl_h; atl_h = 0; }
    if (atl_y + h + 2 > ATL || atl_n > 6000) {                  /* cheio: recomeça; este quadro sai com letras trocadas, o próximo não */
        memset(glifo, 0, sizeof glifo); atl_x = atl_y = atl_h = atl_n = 0;
        i = ch * 2654435761u >> 19;
    }
    for (int y = 0; y < h + 2 && atl_y + y < ATL; y++) memset(atlas + (atl_y + y) * ATL + atl_x, 0, (size_t)(w + 2 > ATL - atl_x ? ATL - atl_x : w + 2));
    if (w > 0 && h > 0 && w + 2 <= ATL && h + 2 <= ATL) stbtt_MakeCodepointBitmap(&f->f, atlas + (atl_y + 1) * ATL + atl_x + 1, w, h, ATL, s, s, c);
    else w = h = 0;
    glifo[i] = (Glifo){ ch, (int16_t)(atl_x + 1), (int16_t)(atl_y + 1), (int16_t)w, (int16_t)h, (int16_t)x0, (int16_t)y0 };
    atl_x += w + 2; if (h + 2 > atl_h) atl_h = h + 2;
    atl_n++; atl_sujo = 1;
    return &glifo[i];
}

int tela_alfa(int nf, float px, const char *t, float inclina, int max, uint8_t *b, int w, int h, int base) {
    enum { G = 64 };
    static uint8_t g[G * G]; float s, sx, x = 0, maior = 0; int c, ant = 0, av, lsb, dir = 0; const char *p = t;
    const stbtt_fontinfo *f;
    memset(b, 0, (size_t)w * (size_t)h);
    if (nf < 0 || nf >= NFONTE || !fonte[nf].dados) return 0;
    f = &fonte[nf].f; s = sx = stbtt_ScaleForPixelHeight(f, px);
    while ((c = letra(&p)) != 0) { if (ant) x += stbtt_GetCodepointKernAdvance(f, ant, c) * s; stbtt_GetCodepointHMetrics(f, c, &av, &lsb); x += av * s; ant = c; }
    maior = x + inclina * (float)base;
    if (maior > (float)max && x > 0) sx = s * ((float)max - inclina * (float)base) / x;
    x = 0; ant = 0; p = t;
    while ((c = letra(&p)) != 0) {
        int x0, y0, x1, y1, gw, gh;
        if (ant) x += stbtt_GetCodepointKernAdvance(f, ant, c) * sx;
        stbtt_GetCodepointBitmapBoxSubpixel(f, c, sx, s, x - (float)(int)x, 0, &x0, &y0, &x1, &y1); gw = x1 - x0; gh = y1 - y0;
        if (gw > 0 && gh > 0 && gw <= G && gh <= G) {
            stbtt_MakeCodepointBitmapSubpixel(f, g, gw, gh, G, sx, s, x - (float)(int)x, 0, c);
            for (int j = 0; j < gh; j++) {
                const int yy = base + y0 + j; const float d = inclina * (float)(base - yy), fr = d - (float)(int)d;
                if (yy < 0 || yy >= h || d < 0) continue;
                for (int i = 0; i <= gw; i++) {
                    const int xx = (int)x + x0 + i + (int)d;
                    const float v = (i < gw ? (float)g[j * G + i] * (1 - fr) : 0) + (i ? (float)g[j * G + i - 1] * fr : 0) + (xx >= 0 && xx < w ? (float)b[yy * w + xx] : 0);
                    if (xx >= 0 && xx < w && v >= 1) { b[yy * w + xx] = (uint8_t)(v > 255 ? 255 : v); if (v > 90 && xx >= dir) dir = xx + 1; }
                }
            }
        }
        stbtt_GetCodepointHMetrics(f, c, &av, &lsb); x += av * sx; ant = c;
    }
    return dir;
}

/* ---- imagens ---- ficam até o jogo fechar: o nome vem do conteúdo, então nunca envelhecem */
#define NIMG 256
static struct { char nome[72]; uint8_t *px; int w, h; GLuint tex; } img[NIMG];
static int nimg;
int tela_imagem(const char *arquivo) {
    uint32_t n; uint8_t *d, *px; int w, h, c;
    if (!arquivo || !*arquivo) return -1;
    for (int i = 0; i < nimg; i++) if (!strcmp(img[i].nome, arquivo)) return i;
    if (nimg == NIMG || !(d = fds_le(arquivo, &n))) return -1;
    px = stbi_load_from_memory(d, (int)n, &w, &h, &c, 4); free(d);
    if (!px) return -1;
    if (trava) SDL_LockMutex(trava);
    snprintf(img[nimg].nome, sizeof img[nimg].nome, "%s", arquivo);
    img[nimg].px = px; img[nimg].w = w; img[nimg].h = h; img[nimg].tex = 0; nimg++;
    if (trava) SDL_UnlockMutex(trava);
    return nimg - 1;
}
int tela_imagem_tam(int i, int *w, int *h) { if (i < 0 || i >= nimg) return 0; *w = img[i].w; *h = img[i].h; return 1; }

/* ---- montagem ---- */
void tela_comeca(void) { NOVA->nv = NOVA->nl = 0; tela_muda(0, 0, 1, 1); tela_solta(); if (trava) SDL_LockMutex(trava); }
void tela_termina(void) { pronta = !pronta; if (trava) SDL_UnlockMutex(trava); }
void tela_muda(float dx, float dy, float e, float a) { mdx = dx; mdy = dy; mesc = e; malfa = a < 0 ? 0 : a > 1 ? 1 : a; }
static float mx(float x) { return (x - TELA_L / 2) * mesc + TELA_L / 2 + mdx; }
static float my(float y) { return (y - TELA_A / 2) * mesc + TELA_A / 2 + mdy; }
void tela_corta(float x, float y, float w, float h) { corte[0] = mx(x); corte[1] = my(y); corte[2] = mx(x + w); corte[3] = my(y + h); }
void tela_solta(void) { corte[0] = corte[1] = -9e4f; corte[2] = corte[3] = 9e4f; }

static void pinta(uint8_t *o, Cor c) { o[0] = (uint8_t)(c >> 24); o[1] = (uint8_t)(c >> 16); o[2] = (uint8_t)(c >> 8); o[3] = (uint8_t)((c & 255) * malfa + .5f); }
static void quad(int tex, float x, float y, float w, float h, const float uv[4], Cor cima, Cor baixo, float raio, float borda, Cor cb) {
    Lista *l = NOVA; Lote *k = l->nl ? &l->l[l->nl - 1] : NULL; Vert v[4];
    if (l->nv + 6 > 60000) return;
    if (l->nv + 6 > l->cv) { int n = l->cv ? l->cv * 2 : 6144; Vert *p = realloc(l->v, (size_t)n * sizeof *p); if (!p) return; l->v = p; l->cv = n; }
    if (!k || k->tex != tex || memcmp(k->corte, corte, sizeof corte)) {
        if (l->nl == l->cl) { int n = l->cl ? l->cl * 2 : 64; Lote *p = realloc(l->l, (size_t)n * sizeof *p); if (!p) return; l->l = p; l->cl = n; }
        k = &l->l[l->nl++]; k->tex = tex; k->ini = l->nv; k->n = 0; memcpy(k->corte, corte, sizeof corte);
    }
    if (raio > w / 2) raio = w / 2;
    if (raio > h / 2) raio = h / 2;
    for (int i = 0; i < 4; i++) {
        int d = i & 1, b = i >> 1; Vert *t = &v[i];
        t->x = mx(x + d * w); t->y = my(y + b * h); t->u = uv ? uv[d * 2] : 0; t->v = uv ? uv[b * 2 + 1] : 0;
        t->mw = w * mesc / 2; t->mh = h * mesc / 2; t->lx = d ? t->mw : -t->mw; t->ly = b ? t->mh : -t->mh;
        t->raio = raio * mesc; t->borda = borda * mesc; pinta(t->cor, b ? baixo : cima); pinta(t->corb, cb);
    }
    static const int o[6] = { 0, 1, 2, 2, 1, 3 };
    for (int i = 0; i < 6; i++) l->v[l->nv++] = v[o[i]];
    k->n += 6;
}
void tela_ret(float x, float y, float w, float h, Cor a, Cor b, float raio, float borda, Cor cb) {
    if (w > 0 && h > 0 && ((a | b) & 255 || (borda > 0 && cb & 255))) quad(-1, x, y, w, h, NULL, a, b, raio, borda, cb);
}
void tela_img(int i, float x, float y, float w, float h, Cor t, float raio) {
    static const float uv[4] = { 0, 0, 1, 1 };
    if (i >= 0 && i < nimg && w > 0 && h > 0) quad(i + 1, x, y, w, h, uv, t, t, raio, 0, 0);
}

/* a letra é feita no tamanho exato em que aparece: nada de letra esticada */
static float escreve(int nf, float tam, float x, float y, Cor cor, const char *s, int desenha) {
    Fonte *f; float e = escala * mesc, x0 = x, su, sp; int px, asc, desc, ant = 0, c, av, lsb;
    if (nf < 0 || nf >= NFONTE || !fonte[nf].dados) nf = 0;
    f = &fonte[nf];
    if (!f->dados || !s) return 0;
    px = (int)(tam * e + .5f); if (px < 4) px = 4; if (px > 600) px = 600;
    su = stbtt_ScaleForPixelHeight(&f->f, tam); sp = 1 / e;
    stbtt_GetFontVMetrics(&f->f, &asc, &desc, NULL);
    while ((c = letra(&s))) {
        if (ant) x += stbtt_GetCodepointKernAdvance(&f->f, ant, c) * su;
        stbtt_GetCodepointHMetrics(&f->f, c, &av, &lsb);
        if (desenha && c != ' ') {
            Glifo *g = pega(nf, px, c);
            if (g && g->w) {
                /* encosta na grade de pontos da janela: sem isso a letra fica borrada quando está parada */
                float gx = floorf(x * e + .5f) * sp + (g->ox - .0f) * sp, gy = floorf((y + asc * su) * e + .5f) * sp + g->oy * sp;
                float uv[4] = { g->x / (float)ATL, g->y / (float)ATL, (g->x + g->w) / (float)ATL, (g->y + g->h) / (float)ATL };
                quad(0, gx, gy, g->w * sp, g->h * sp, uv, cor, cor, 0, 0, 0);
            }
        }
        x += av * su; ant = c;
    }
    return x - x0;
}
float tela_texto(int f, float tam, float x, float y, Cor cor, const char *s) { return escreve(f, tam, x, y, cor, s, 1); }
float tela_largura(int f, float tam, const char *s) { return escreve(f, tam, 0, 0, 0, s, 0); }

/* ---- vídeo ---- */
#define GLF(X) X(PFNGLCREATESHADERPROC, CreateShader) X(PFNGLSHADERSOURCEPROC, ShaderSource) X(PFNGLCOMPILESHADERPROC, CompileShader) \
    X(PFNGLGETSHADERIVPROC, GetShaderiv) X(PFNGLCREATEPROGRAMPROC, CreateProgram) X(PFNGLATTACHSHADERPROC, AttachShader) X(PFNGLLINKPROGRAMPROC, LinkProgram) \
    X(PFNGLGETPROGRAMIVPROC, GetProgramiv) X(PFNGLUSEPROGRAMPROC, UseProgram) X(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation) X(PFNGLUNIFORM1IPROC, Uniform1i) \
    X(PFNGLUNIFORM3FPROC, Uniform3f) X(PFNGLGENBUFFERSPROC, GenBuffers) X(PFNGLBINDBUFFERPROC, BindBuffer) X(PFNGLBUFFERDATAPROC, BufferData) \
    X(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays) X(PFNGLBINDVERTEXARRAYPROC, BindVertexArray) X(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer) \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray) X(PFNGLBLENDFUNCSEPARATEPROC, BlendFuncSeparate) X(PFNGLBLENDEQUATIONSEPARATEPROC, BlendEquationSeparate) \
    X(PFNGLDELETESHADERPROC, DeleteShader) X(PFNGLBINDSAMPLERPROC, BindSampler)
#define X(t, n) static t p##n;
GLF(X)
#undef X
static PFNGLACTIVETEXTUREPROC pActive;
static void *contexto; static GLuint prog, vao, vbo, tex_letras; static int gl_ruim; static GLint u_modo, u_janela;

static const char *VS = "#version 330 core\nlayout(location=0) in vec2 p; layout(location=1) in vec2 uv; layout(location=2) in vec4 l; layout(location=3) in vec2 rb;"
    "layout(location=4) in vec4 c; layout(location=5) in vec4 cb; uniform vec3 jan; out vec2 u; out vec4 q; flat out vec2 r; out vec4 k; flat out vec4 kb;"
    "void main(){ u=uv; q=l; r=rb; k=c; kb=cb; vec2 s=p*jan.z; gl_Position=vec4((s.x-640.0*jan.z)*2.0/jan.x, (360.0*jan.z-s.y)*2.0/jan.y, 0, 1); }";
static const char *FS = "#version 330 core\nin vec2 u; in vec4 q; flat in vec2 r; in vec4 k; flat in vec4 kb; uniform sampler2D t; uniform int modo; uniform vec3 jan; out vec4 o;"
    "void main(){ vec4 c=k; if(modo==1) c.a*=texture(t,u).r; else { if(modo==2) c*=texture(t,u);"
    " vec2 d=abs(q.xy)-q.zw+r.x; float s=(length(max(d,0.0))+min(max(d.x,d.y),0.0)-r.x)*jan.z;"
    " if(r.y>0.0) { float m=clamp(s+r.y*jan.z+0.5,0.0,1.0); float a=mix(c.a,kb.a,m); c.rgb=a>0.0?mix(c.rgb*c.a,kb.rgb*kb.a,m)/a:c.rgb; c.a=a; }"
    " if(r.x>0.0) c.a*=clamp(0.5-s,0.0,1.0); } o=c; }";

static GLuint compila(GLenum tipo, const char *txt) {
    GLuint s = pCreateShader(tipo); GLint ok = 0;
    pShaderSource(s, 1, &txt, NULL); pCompileShader(s); pGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    return ok ? s : 0;
}
static int prepara(void) {
    void *c = (void *)SDL_GL_GetCurrentContext(); GLuint v, f; GLint ok = 0;
    if (c == contexto) return !gl_ruim;
    contexto = c; gl_ruim = 1;
    for (int i = 0; i < nimg; i++) img[i].tex = 0;
#define X(t, n) if (!(p##n = (t)SDL_GL_GetProcAddress("gl" #n))) return 0;
    GLF(X)
#undef X
    if (!(pActive = (PFNGLACTIVETEXTUREPROC)SDL_GL_GetProcAddress("glActiveTexture"))) return 0;
    if (!(v = compila(GL_VERTEX_SHADER, VS)) || !(f = compila(GL_FRAGMENT_SHADER, FS))) return 0;
    prog = pCreateProgram(); pAttachShader(prog, v); pAttachShader(prog, f); pLinkProgram(prog); pDeleteShader(v); pDeleteShader(f);
    pGetProgramiv(prog, GL_LINK_STATUS, &ok); if (!ok) return 0;
    u_modo = pGetUniformLocation(prog, "modo"); u_janela = pGetUniformLocation(prog, "jan");
    pGenVertexArrays(1, &vao); pGenBuffers(1, &vbo); glGenTextures(1, &tex_letras); atl_sujo = 1;
    gl_ruim = 0;
    return 1;
}
static void textura(GLint formato, GLenum entra, int w, int h, const void *px) {
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glPixelStorei(GL_UNPACK_ROW_LENGTH, 0); glPixelStorei(GL_UNPACK_SKIP_ROWS, 0); glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, formato, w, h, 0, entra, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

static void desenha(int w, int h, void *ctx) {
    static const GLenum caps[6] = { GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_STENCIL_TEST, GL_SCISSOR_TEST, GL_FRAMEBUFFER_SRGB };
    GLint a_prog, a_vao, a_vbo, a_ativa, a_tex, a_samp, a_vp[4], a_sc[4], a_bf[4], a_be[2], a_un[4], a_pbo; GLboolean a_cap[6], a_msk[4];
    float e = h / (float)TELA_A, ox, oy; Lista *l;
    (void)ctx;
    if (w / (float)TELA_L < e) e = w / (float)TELA_L;
    escala = e; quadros_gl++;
    SDL_LockMutex(trava);
    l = &lista[pronta];
    if (!l->nl) { SDL_UnlockMutex(trava); return; }
    glGetIntegerv(GL_CURRENT_PROGRAM, &a_prog); glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &a_vao); glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &a_vbo);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &a_ativa); glGetIntegerv(GL_VIEWPORT, a_vp); glGetIntegerv(GL_SCISSOR_BOX, a_sc); glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &a_pbo);
    glGetIntegerv(GL_BLEND_SRC_RGB, &a_bf[0]); glGetIntegerv(GL_BLEND_DST_RGB, &a_bf[1]); glGetIntegerv(GL_BLEND_SRC_ALPHA, &a_bf[2]); glGetIntegerv(GL_BLEND_DST_ALPHA, &a_bf[3]);
    glGetIntegerv(GL_BLEND_EQUATION_RGB, &a_be[0]); glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &a_be[1]); glGetBooleanv(GL_COLOR_WRITEMASK, a_msk);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &a_un[0]); glGetIntegerv(GL_UNPACK_ROW_LENGTH, &a_un[1]); glGetIntegerv(GL_UNPACK_SKIP_ROWS, &a_un[2]); glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &a_un[3]);
    for (int i = 0; i < 6; i++) a_cap[i] = glIsEnabled(caps[i]);
    if (prepara()) {
        pActive(GL_TEXTURE0); glGetIntegerv(GL_TEXTURE_BINDING_2D, &a_tex); glGetIntegerv(GL_SAMPLER_BINDING, &a_samp);
        pBindSampler(0, 0); pBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        for (int i = 0; i < 6; i++) glDisable(caps[i]);
        glEnable(GL_BLEND); glEnable(GL_SCISSOR_TEST); glColorMask(1, 1, 1, 1); glViewport(0, 0, w, h);
        pBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD); pBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        pUseProgram(prog); pUniform3f(u_janela, (float)w, (float)h, e);
        pBindVertexArray(vao); pBindBuffer(GL_ARRAY_BUFFER, vbo); pBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)l->nv * (GLsizeiptr)sizeof(Vert), l->v, GL_STREAM_DRAW);
#define AT(i, n, t, norm, campo) pEnableVertexAttribArray(i); pVertexAttribPointer(i, n, t, norm, sizeof(Vert), (const void *)offsetof(Vert, campo))
        AT(0, 2, GL_FLOAT, 0, x); AT(1, 2, GL_FLOAT, 0, u); AT(2, 4, GL_FLOAT, 0, lx); AT(3, 2, GL_FLOAT, 0, raio); AT(4, 4, GL_UNSIGNED_BYTE, 1, cor); AT(5, 4, GL_UNSIGNED_BYTE, 1, corb);
        if (atl_sujo && atlas) { glBindTexture(GL_TEXTURE_2D, tex_letras); textura(GL_R8, GL_RED, ATL, ATL, atlas); atl_sujo = 0; }
        ox = w / 2.f - TELA_L / 2 * e; oy = h / 2.f - TELA_A / 2 * e;
        for (int i = 0; i < l->nl; i++) {
            const Lote *k = &l->l[i]; float x0 = ox + k->corte[0] * e, y0 = oy + k->corte[1] * e, x1 = ox + k->corte[2] * e, y1 = oy + k->corte[3] * e;
            if (x0 < 0) x0 = 0;
            if (y0 < 0) y0 = 0;
            if (x1 > w) x1 = (float)w;
            if (y1 > h) y1 = (float)h;
            if (x1 <= x0 || y1 <= y0) continue;
            glScissor((int)(x0 + .5f), h - (int)(y1 + .5f), (int)(x1 + .5f) - (int)(x0 + .5f), (int)(y1 + .5f) - (int)(y0 + .5f));
            if (k->tex >= 1) {
                GLuint *t = &img[k->tex - 1].tex;
                if (!*t) { glGenTextures(1, t); glBindTexture(GL_TEXTURE_2D, *t); textura(GL_RGBA8, GL_RGBA, img[k->tex - 1].w, img[k->tex - 1].h, img[k->tex - 1].px); }
                else glBindTexture(GL_TEXTURE_2D, *t);
            } else glBindTexture(GL_TEXTURE_2D, k->tex ? 0 : tex_letras);
            pUniform1i(u_modo, k->tex < 0 ? 0 : k->tex ? 2 : 1);
            glDrawArrays(GL_TRIANGLES, k->ini, k->n);
        }
        glBindTexture(GL_TEXTURE_2D, (GLuint)a_tex); pBindSampler(0, (GLuint)a_samp); pActive((GLenum)a_ativa);
        pBindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)a_pbo); pBindBuffer(GL_ARRAY_BUFFER, (GLuint)a_vbo); pBindVertexArray((GLuint)a_vao); pUseProgram((GLuint)a_prog);
        pBlendEquationSeparate((GLenum)a_be[0], (GLenum)a_be[1]); pBlendFuncSeparate((GLenum)a_bf[0], (GLenum)a_bf[1], (GLenum)a_bf[2], (GLenum)a_bf[3]);
        glPixelStorei(GL_UNPACK_ALIGNMENT, a_un[0]); glPixelStorei(GL_UNPACK_ROW_LENGTH, a_un[1]); glPixelStorei(GL_UNPACK_SKIP_ROWS, a_un[2]); glPixelStorei(GL_UNPACK_SKIP_PIXELS, a_un[3]);
        for (int i = 0; i < 6; i++) if (a_cap[i]) glEnable(caps[i]); else glDisable(caps[i]);
        glColorMask(a_msk[0], a_msk[1], a_msk[2], a_msk[3]); glViewport(a_vp[0], a_vp[1], a_vp[2], a_vp[3]); glScissor(a_sc[0], a_sc[1], a_sc[2], a_sc[3]);
    }
    SDL_UnlockMutex(trava);
}

void tela_liga(void) { if (!trava) trava = SDL_CreateMutex(); if (trava) psx_host_set_hud_draw_cb(desenha, NULL); }
int tela_viva(void) {                   /* 1 enquanto o vídeo chamar o desenho; meio segundo de tolerância */
    static uint32_t visto, quando; uint32_t q = fds_quadro();
    if (quadros_gl != visto) { visto = quadros_gl; quando = q; }
    return !gl_ruim && visto && q - quando < 30;
}
