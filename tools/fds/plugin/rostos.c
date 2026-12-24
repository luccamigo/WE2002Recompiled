/* Rostos: cabeça própria de um jogador. A ficha dele guarda ponteiros diretos para cada peça do corpo; aqui a peça 0
 * passa a apontar para uma cabeça nossa, na memória própria, e volta ao normal quando o projeto sai.
 *
 * A textura é uma só para todos, num canto da memória de vídeo que a partida não usa (864,0), e cada ficha tem a sua
 * paleta em (880, número da ficha). O rosto em si vem do pacote de alta resolução, achado pela paleta.
 *
 * rostos.bin: packages/core/src/own-faces.ts no football-dev-studio. */
#include "fds.h"
#include "gpu.h"
#include <stdlib.h>
#include <string.h>

enum { TX = 864, PX = 880, LADO = 64, TEXW = 16, FICHAS = 23, MAX_ROSTO = 2300, MAX_MALHA = 8192 };
typedef struct { const uint8_t *cores, *malha[2]; uint32_t tam[2]; } Rosto;
static uint8_t *arq; static uint32_t arq_tam;
static uint16_t tex[TEXW * LADO];
static const uint8_t *liga; static uint32_t nliga, nrosto;
static Rosto *rosto;
static int posto[FICHAS];               /* rosto + 1 de cada ficha */
static uint32_t memoria, cabe, passo[2];
static int envios;

static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static int acha(uint32_t time, uint32_t vaga) {
    for (uint32_t i = 0; i < nliga; i++) if (u32(liga + 8 * i) == (time | vaga << 16)) return (int)u32(liga + 8 * i + 4) + 1;
    return 0;
}
/* a malha vai inteira para a memória do jogo, já com a paleta desta ficha */
static void monta(int i, const Rosto *r) {
    for (int k = 0; k < 2; k++) {
        const uint32_t a = memoria + (uint32_t)i * (passo[0] + passo[1]) + (k ? passo[0] : 0), n = u32(r->malha[k] + 4);
        for (uint32_t o = 0; o < r->tam[k]; o += 4) w32(a + o, u32(r->malha[k] + o));
        for (uint32_t q = 0; q < n; q++) w16(a + 8 + q * 24 + 2, (uint16_t)(i << 6 | PX / 16));
    }
}
static void aponta(uint32_t f, int i) {
    for (uint32_t k = 0; k < 2; k++) {
        const uint32_t a = memoria + (uint32_t)i * (passo[0] + passo[1]) + (k ? passo[0] : 0), n = psx_mod_read_word(a + 4), p = f + k * 0x30;
        if (psx_mod_read_word(p + 0xA0) == a + 8 && psx_mod_read_word(p + 0x40) == a + 8 + n * 24) continue;
        w32(p + 0xA0, a + 8); w32(p + 0x40, a + 8 + n * 24); w32(p + 0x100, n);
    }
}
static void video(int x, int y, int w, int h, const uint16_t *p) {
    const uint16_t *v = gpu_get_vram();
    for (int j = 0; j < h; j++) if (memcmp(v + (y + j) * 1024 + x, p + j * w, (size_t)w * 2)) { fds_manda(x, y, w, h, p); envios++; return; }
}

static void solta(void) {
    if (fds_partida()) for (int i = 1; i < FICHAS; i++) if (posto[i] && fds_ficha_viva(fds_jog(i))) fds_corpo(fds_jog(i));
    memset(posto, 0, sizeof posto);
    free(arq); free(rosto); arq = NULL; rosto = NULL; arq_tam = nliga = nrosto = 0;
}
static int interpreta(void) {
    const uint8_t *p = arq + 16, *fim = arq + arq_tam; uint32_t max[2] = { 0, 0 }, quer;
    if (arq_tam < 16 + sizeof tex || memcmp(arq, "FDSR", 4) || u32(arq + 4) != 1 || u32(arq + 8) > MAX_ROSTO || u32(arq + 12) > 4 * MAX_ROSTO) return 0;
    memcpy(tex, p, sizeof tex); p += sizeof tex; liga = p;
    if ((size_t)(fim - p) < 8ull * u32(arq + 12)) return 0;
    p += 8 * u32(arq + 12);
    if (!(rosto = calloc(u32(arq + 8) + 1, sizeof *rosto))) return 0;
    for (uint32_t i = 0; i < u32(arq + 8); i++) {
        if (fim - p < 32) return 0;
        rosto[i].cores = p; p += 32;
        for (int k = 0; k < 2; k++) {
            uint32_t t, v, q;
            if (fim - p < 12) return 0;
            t = u32(p); v = u32(p + 4); q = u32(p + 8); p += 4;
            if (t > MAX_MALHA || t % 4 || (size_t)(fim - p) < t || v > 1024 || q > 1024 || t != 8 + 24 * q + 8 * v) return 0;
            for (uint32_t j = 0; j < q * 4; j++) { const uint8_t *c = p + 8 + 24 * (j / 4) + 16 + 2 * (j % 4); if ((uint32_t)(c[0] | c[1] << 8) >= v) return 0; }
            rosto[i].malha[k] = p; rosto[i].tam[k] = t; p += t;
            if (t > max[k]) max[k] = t;
        }
    }
    for (uint32_t i = 0; i < u32(arq + 12); i++) if (u32(liga + 8 * i + 4) >= u32(arq + 8)) return 0;
    quer = (max[0] + max[1]) * FICHAS;
    if (quer > cabe) {                  /* a memória própria não é devolvida */
        uint32_t m = psx_mod_alloc_guest_memory(quer, 16);
        if (!m) { fds_erro("os rostos nao cabem na memoria; feche e abra o jogo de novo"); return 0; }
        memoria = m; cabe = quer;
    }
    passo[0] = max[0]; passo[1] = max[1]; nrosto = u32(arq + 8); nliga = u32(arq + 12);
    return 1;
}
static void carrega(void) {
    const char *nome = fds_txt(fds_acha("rostos", 0), "arquivo", NULL); uint32_t tam = 0;
    uint8_t *b = nome ? fds_le(nome, &tam) : NULL;
    if (b && arq && tam == arq_tam && !memcmp(b, arq, tam)) { free(b); return; }
    solta();
    if (!nome) return;
    arq = b; arq_tam = tam;
    if (!b || !interpreta()) { fds_erro("%s: arquivo invalido", nome); free(arq); free(rosto); arq = NULL; rosto = NULL; arq_tam = nliga = nrosto = 0; }
}

static void quadro(void) {
    int algum = 0;
    if (!nliga) return;
    if (!fds_partida()) { memset(posto, 0, sizeof posto); return; }
    for (int i = 1; i < FICHAS; i++) {
        const uint32_t f = fds_jog(i); int r;
        if (!fds_ficha_viva(f) || r8(f + J_TIME) > 1) { posto[i] = 0; continue; }
        r = acha(r8(TIMES + r8(f + J_TIME)), r8(f + J_VAGA));
        if (r != posto[i]) { if (r) monta(i, &rosto[r - 1]); else fds_corpo(f); posto[i] = r; }
        if (!r) continue;
        algum = 1; aponta(f, i);
        { uint16_t c[16]; memcpy(c, rosto[r - 1].cores, 32); video(PX, i, 16, 1, c); }
    }
    if (algum) video(TX, 0, TEXW, LADO, tex);
}
static void zera(void) { memset(posto, 0, sizeof posto); }

static int comando(const char *a, char *r, int cap) {
    int n;
    if (strcmp(a, "rostos")) return 0;
    n = snprintf(r, cap, "{\"rostos\":%u,\"envios\":%d,\"fichas\":[", (unsigned)nrosto, envios);
    for (int i = 1; i < FICHAS && n < cap - 16; i++) n += snprintf(r + n, cap - n, "%s%d", i > 1 ? "," : "", posto[i]);
    return n + snprintf(r + n, cap - n, "]}");
}
const FdsModulo fds_rostos = { "rostos", carrega, quadro, zera, comando };
