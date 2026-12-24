/* Imagens: texturas e paletas do jogo trocadas na hora em que ele as manda para a memória de vídeo.
 *
 * O jogo lê um arquivo do disco e percorre listas de registros <tipo, x, y, larg, alt, origem>. Aqui se
 * guarda de que arquivo e lista veio cada pedaço da memória de vídeo, com a cópia original. A imagem do
 * projeto entra por cima; quando o projeto muda, tudo é refeito a partir da cópia, sem recarregar a partida.
 *
 * imagens.bin: "FDSI", 1, n; depois n vezes <setor u32, lista u16, x u16, y u16, larg u16, alt u16, 0 u16>
 * e larg * alt pontos de 16 bits (larg em palavras da memória de vídeo), na ordem da lista. */
#include "fds.h"
#include "gpu.h"
#include <stdlib.h>
#include <string.h>

#define TABELA 0x800529E0u              /* carregador: setor, destino e setores de cada arquivo */
enum { MAX_VIVO = 2048, MAX_LEITURA = 24, TEX = 8400, TEX_FIM = 8400 + 20 * 160 };

typedef struct { uint32_t setor; uint16_t lista, x, y, w, h; const uint8_t *px; } Imagem;
typedef struct { uint32_t setor; int lista, x, y, w, h, dx, dy, mudou; uint16_t *orig, *posto; uint8_t *cob; } Vivo;
static Imagem *img; static int nimg;
static uint8_t *dados;
static Vivo vivo[MAX_VIVO]; static int nvivo;
static struct { uint32_t setor, dest, tam; } leitura[MAX_LEITURA];
static int postas, numeros;

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* ---- memória de vídeo ---- */
static void manda(int x, int y, int w, int h, const uint16_t *p) {
    uint32_t n = (uint32_t)(w * h), i;
    gpu_write_gp0(0x01000000u);         /* esquece as texturas guardadas */
    gpu_write_gp0(0xA0000000u); gpu_write_gp0((uint32_t)y << 16 | (uint32_t)x); gpu_write_gp0((uint32_t)h << 16 | (uint32_t)w);
    for (i = 0; i + 1 < n; i += 2) gpu_write_gp0(p[i] | (uint32_t)p[i + 1] << 16);
    if (n & 1) gpu_write_gp0(p[n - 1]);
}
void fds_manda(int x, int y, int w, int h, const uint16_t *p) { manda(x, y, w, h, p); }
static void busca(int x, int y, int w, int h, uint16_t *p) {
    const uint16_t *v = gpu_get_vram();
    for (int j = 0; j < h; j++) memcpy(p + j * w, v + (y + j) * 1024 + x, (size_t)w * 2);
}

/* Põe por cima do original tudo o que o projeto troca nesse pedaço. Ponto que outra imagem já cobriu, ou
 * que o jogo mudou depois, fica como está. */
static void compoe(Vivo *v) {
    const int n = v->w * v->h; uint16_t *b = NULL; int antes = v->mudou;
    v->mudou = 0;
    for (int i = 0; i < nimg; i++) {
        const Imagem *m = &img[i]; int x0, y0, x1, y1;
        if (m->setor != v->setor || m->lista != v->lista) continue;
        x0 = m->x > v->x ? m->x : v->x; x1 = m->x + m->w < v->x + v->w ? m->x + m->w : v->x + v->w;
        y0 = m->y > v->y ? m->y : v->y; y1 = m->y + m->h < v->y + v->h ? m->y + m->h : v->y + v->h;
        if (x0 >= x1 || y0 >= y1) continue;
        if (!b) { b = malloc((size_t)n * 2); if (!b) return; memcpy(b, v->orig, (size_t)n * 2); }
        for (int y = y0; y < y1; y++) memcpy(b + (y - v->y) * v->w + x0 - v->x, m->px + ((y - m->y) * m->w + x0 - m->x) * 2, (size_t)(x1 - x0) * 2);
        v->mudou = 1;
    }
    if (v->mudou || antes) {
        uint16_t *vram = malloc((size_t)n * 2); const uint16_t *novo = b ? b : v->orig;
        if (vram) {
            busca(v->x + v->dx, v->y + v->dy, v->w, v->h, vram);
            for (int i = 0; i < n; i++) if (!v->cob[i] && vram[i] == v->posto[i]) vram[i] = novo[i];
            memcpy(v->posto, novo, (size_t)n * 2);
            manda(v->x + v->dx, v->y + v->dy, v->w, v->h, vram); postas++;
            if (v->setor >= TEX && v->setor < TEX_FIM && v->h > 1) numeros = 1;
            free(vram);
        }
    }
    free(b);
}

static void esquece(int i) { free(vivo[i].orig); vivo[i] = vivo[--nvivo]; }

/* outra imagem foi parar nesse retângulo */
static void cobre(int x, int y, int w, int h) {
    for (int k = nvivo; k--;) {
        Vivo *v = &vivo[k]; int X = x - v->x - v->dx, Y = y - v->y - v->dy, x1 = X + w, y1 = Y + h, livre = 0;
        if (X < 0) X = 0;
        if (Y < 0) Y = 0;
        if (x1 > v->w) x1 = v->w;
        if (y1 > v->h) y1 = v->h;
        if (X >= x1 || Y >= y1) continue;
        for (int j = Y; j < y1; j++) memset(v->cob + j * v->w + X, 1, (size_t)(x1 - X));
        for (int i = v->w * v->h; i-- && !livre;) livre = !v->cob[i];
        if (!livre) esquece(k);
    }
}
static Vivo *novo_vivo(uint32_t setor, int lista, int x, int y, int w, int h, int dx, int dy) {
    Vivo *v = &vivo[nvivo]; size_t n = (size_t)w * h;
    if (nvivo == MAX_VIVO) return NULL;
    *v = (Vivo){ setor, lista, x, y, w, h, dx, dy, 0, malloc(n * 5) };
    if (!v->orig) return NULL;
    v->posto = v->orig + n; v->cob = (uint8_t *)(v->posto + n); memset(v->cob, 0, n);
    nvivo++;
    return v;
}

/* ---- de onde veio ---- */
static void anota(uint32_t id, uint32_t extra) {
    uint32_t t = TABELA + (id & 0xFFFF) * 12, setor = (uint32_t)psx_mod_read_word(t);
    if ((id & 0xFFFF) > 63 || (int32_t)setor < 1) return;
    memmove(leitura + 1, leitura, sizeof leitura - sizeof *leitura);
    leitura[0].setor = setor + extra; leitura[0].dest = (uint32_t)psx_mod_read_word(t + 4); leitura[0].tam = (uint32_t)psx_mod_read_word(t + 8) * 2048u;
}
static int le_ja(CPUState *cpu) { fds_estadio_carrega(cpu, 1); anota(cpu->gpr[4], cpu->gpr[5]); return 0; }
static int le_aos_poucos(CPUState *cpu) { int c = r8(0x800649BEu) == 1; fds_estadio_carrega(cpu, c); if (c) anota(cpu->gpr[4], cpu->gpr[5]); return 0; }

static int sobe_lista(CPUState *cpu) {
    struct { int x, y, w, h; } r[512]; int n = 0, lista = -1, dx = 0, dy = 0; uint32_t p = cpu->gpr[4], q = p, setor = 0;
    for (int i = 0; i < MAX_LEITURA && lista < 0; i++) {
        uint32_t d = leitura[i].dest;
        if (!d || p < d || p >= d + leitura[i].tam) continue;
        for (int k = 0; k < 64 && lista < 0; k++) if ((uint32_t)psx_mod_read_word(d + 4u * k) == p) { lista = k; setor = leitura[i].setor; }
        break;
    }
    if (r8(0x8006712Eu)) { dx = r32(0x800623B0u); dy = r32(0x800623B4u); }
    for (int t; n < 512 && ((t = r8(q)) == 0 || t == 9 || t == 10); q += 16, n++) {
        r[n].x = r16(q + 2); r[n].y = r16(q + 4); r[n].w = r16(q + 6); r[n].h = r16(q + 8);
        if (r[n].w < 1 || r[n].h < 1 || r[n].x + dx < 0 || r[n].y + dy < 0 || r[n].x + dx + r[n].w > 1024 || r[n].y + dy + r[n].h > 512) break;
    }
    func_override_call_original(cpu);
    for (int i = 0; i < n; i++) {
        Vivo *v;
        cobre(r[i].x + dx, r[i].y + dy, r[i].w, r[i].h); fds_estadio_textura(r[i].x + dx, r[i].y + dy, r[i].w, r[i].h);
        v = lista < 0 ? NULL : novo_vivo(setor, lista, r[i].x, r[i].y, r[i].w, r[i].h, dx, dy);
        if (!v) continue;
        busca(r[i].x + dx, r[i].y + dy, v->w, v->h, v->orig); memcpy(v->posto, v->orig, (size_t)v->w * v->h * 2);
        if (nimg) compoe(v);
    }
    numeros = 0;                        /* carregando: o próprio jogo desenha os números depois */
    return 1;
}

/* Cópia dentro da memória de vídeo: o jogo monta o uniforme da partida com metades do titular e do reserva. */
static int copia(CPUState *cpu) {
    const uint32_t a = cpu->gpr[4]; const int x = r16(a), y = r16(a + 2), w = r16(a + 4), h = r16(a + 6), X = (int16_t)cpu->gpr[5], Y = (int16_t)cpu->gpr[6];
    int n;
    if (w < 1 || h < 1 || X < 0 || Y < 0 || X + w > 1024 || Y + h > 512) return 0;
    cobre(X, Y, w, h);
    n = nvivo;
    if (w != 10 || h != 24) for (int k = 0; k < n; k++) {      /* 10 x 24: o pano do número da camisa */
        Vivo o = vivo[k], *v; const int vx = o.x + o.dx, vy = o.y + o.dy;
        const int x0 = vx > x ? vx : x, y0 = vy > y ? vy : y, x1 = vx + o.w < x + w ? vx + o.w : x + w, y1 = vy + o.h < y + h ? vy + o.h : y + h;
        if (x0 >= x1 || y0 >= y1 || !(v = novo_vivo(o.setor, o.lista, x0 - o.dx, y0 - o.dy, x1 - x0, y1 - y0, o.dx + X - x, o.dy + Y - y))) continue;
        v->mudou = o.mudou;
        for (int j = 0; j < v->h; j++) {
            size_t de = (size_t)((y0 - vy + j) * o.w + x0 - vx), pa = (size_t)(j * v->w);
            memcpy(v->orig + pa, o.orig + de, (size_t)v->w * 2); memcpy(v->posto + pa, o.posto + de, (size_t)v->w * 2); memcpy(v->cob + pa, o.cob + de, (size_t)v->w);
        }
    }
    return 0;
}

/* Números das camisas, como o jogo faz em 0x8001F4A4: um pedaço de pano da gola, com os dígitos por cima. */
static void desenha_numero(int lado, int vaga, int num) {
    uint16_t pano[24 * 10], dig[12 * 3]; const int X = lado * 64, i = vaga ? vaga - 1 : 10;
    const int px = vaga ? X + i % 5 * 10 + 0x240 : X + 0x272, py = vaga ? i / 5 * 0x18 + 0x150 : 0x168;
    if (num > 99) num = 99;
    busca(X + (vaga ? 0x256 : 0x276), 0x106, 10, 24, pano);
    for (int k = num > 9 ? 0 : 1; k < 2; k++) {
        int d = k ? num % 10 : num / 10, bx = num < 10 ? 7 : k ? 11 : 3;   /* em pontos de 8 bits */
        busca(X + d * 3 + 0x260, 0x144, 3, 12, dig);
        for (int y = 0; y < 12; y++) for (int x = 0; x < 6; x++) {
            uint8_t c = ((uint8_t *)(dig + y * 3))[x];
            if (c) ((uint8_t *)(pano + (y + 7) * 10))[bx + x] = c;
        }
    }
    manda(px, py, 10, 24, pano);
}
static void refaz_numeros(void) {
    if (!fds_partida()) return;
    for (int l = 0; l < 2; l++) for (int i = 0; i < 11; i++) desenha_numero(l, i, r8(0x80064970u + l * 23 + r8(0x800756C4u + l * 23 + i)) + 1);
}

/* ---- pacote ---- */
static int interpreta(uint32_t tam) {
    const uint8_t *p = dados + 12, *fim = dados + tam; int n;
    if (tam < 12 || memcmp(dados, "FDSI", 4) || le32(dados + 4) != 1 || (n = (int)le32(dados + 8)) < 0 || n > 20000) return 0;
    img = calloc((size_t)n + 1, sizeof *img);
    for (; img && nimg < n; nimg++) {
        Imagem *m = &img[nimg];
        if (fim - p < 16) return 0;
        *m = (Imagem){ le32(p), (uint16_t)le32(p + 4), (uint16_t)(le32(p + 4) >> 16), (uint16_t)le32(p + 8), (uint16_t)(le32(p + 8) >> 16), (uint16_t)le32(p + 12), p + 16 };
        p += 16;
        if (!m->w || !m->h || m->x + m->w > 1024 || m->y + m->h > 512 || fim - p < (long)m->w * m->h * 2) return 0;
        p += (uint32_t)m->w * m->h * 2;
    }
    return img != NULL;
}
static void carrega(void) {
    const char *nome = fds_txt(fds_acha("imagens", 0), "arquivo", NULL); uint32_t tam = 0;
    free(img); free(dados); img = NULL; dados = NULL; nimg = 0; numeros = 0;
    if (nome) {
        dados = fds_le(nome, &tam);
        if (!dados || !interpreta(tam)) { fds_erro("%s: arquivo invalido", nome); free(img); img = NULL; nimg = 0; }
    }
    for (int i = 0; i < nvivo; i++) compoe(&vivo[i]);
    if (numeros) { refaz_numeros(); numeros = 0; }
}
static void zera(void) { while (nvivo) esquece(nvivo - 1); memset(leitura, 0, sizeof leitura); }

static int comando(const char *a, char *r, int cap) {
    int n, t = 0, ini = 0;
    if (!strncmp(a, "numeros", 7)) { refaz_numeros(); return snprintf(r, cap, "{\"numeros\":1}"); }
    if (strncmp(a, "imagens", 7)) return 0;
    fds_lista(a + 7, &ini, 1);
    for (int i = 0; i < nvivo; i++) t += vivo[i].mudou;
    n = snprintf(r, cap, "{\"imagens\":%d,\"na_tela\":%d,\"trocadas\":%d,\"envios\":%d,\"vivas\":[", nimg, nvivo, t, postas);
    for (int i = ini; i < nvivo && n < cap - 60; i++) n += snprintf(r + n, cap - n, "%s[%u,%d,%d,%d,%d,%d]", i > ini ? "," : "", vivo[i].setor, vivo[i].lista, vivo[i].x + vivo[i].dx, vivo[i].y + vivo[i].dy, vivo[i].w, vivo[i].h);
    return n + snprintf(r + n, cap - n, "]}");
}

const FdsModulo fds_imagens = { "imagens", carrega, NULL, zera, comando };

PSX_MOD_CONSTRUCTOR(registra_fds_imagens) {
    FDS_TROCA("lista", 0x8001CA64u, sobe_lista, 0x27BDFFB8u, 0xAFB20040u, 0x3C121F80u, 0xAFB1003Cu);
    FDS_TROCA("copia", 0x80039324u, copia, 0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB20018u);
    FDS_TROCA("le_ja", 0x8001C2FCu, le_ja, 0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0x3203FFFFu);
    FDS_TROCA("le_aos_poucos", 0x8001C3F4u, le_aos_poucos, 0x3C068006u, 0x90C649BEu, 0x27BDFFE8u, 0xAFBF0014u);
}
