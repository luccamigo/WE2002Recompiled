/* Blocos: dados novos (peças 3D, animações, estádios) numa memória própria, e os ponteiros do jogo que
 * passam a apontar para eles. Nada do original é sobrescrito além dos ponteiros, que voltam quando o
 * projeto sai. Formato de blocos.bin: packages/core/src/blocks.ts no football-dev-studio.
 *
 * Vários arquivos do disco dividem o mesmo endereço; as "provas" (endereço, valor) de cada bloco dizem
 * se o arquivo dele está mesmo na memória. */
#include "fds.h"
#include <stdlib.h>
#include <string.h>

#define MODELO   0x8016E800u            /* MODEL.BIN: 9 corpos, cada um [perto, longe] */
#define CABECAS  0x8016E820u            /* -> lista que aponta para a tabela de cabeças */
#define ANIME    0x8017EE00u            /* ANIME.BIN: ponteiro da lista de quadros de cada animação */
#define ANIMES   204
#define ESTILO   0x800529C0u            /* estilo de cabelo -> modelo de cabeça */
#define FICHAS   24                     /* bola, 22 jogadores e o árbitro */

typedef struct { uint32_t tam, nprova, nreloc, ntroca, base; const uint32_t *prova, *reloc, *troca, *dados; int posto; } Bloco;
enum { MAX_BLOCO = 32, MAX_CLIPE = 192 };
static Bloco bloco[MAX_BLOCO]; static int nbloco;
static struct { int id; uint32_t lista; } clipe[MAX_CLIPE]; static int nclipe;
static uint32_t *arquivo; static uint32_t arquivo_tam;
static uint32_t memoria, cabe;

static int na_memoria(const Bloco *b) {
    for (uint32_t i = 0; i < b->nprova; i++) if (psx_mod_read_word(b->prova[2 * i]) != b->prova[2 * i + 1]) return 0;
    return 1;
}
static uint32_t novo(const Bloco *b, const uint32_t *t) { return t[2] + (t[3] ? b->base : 0); }

/* Devolve quantos ponteiros mudaram. Um valor que não é o esperado foi mexido por outra parte: fica como está. */
static int troca(const Bloco *b, int volta) {
    int n = 0;
    if (!na_memoria(b)) return 0;
    for (uint32_t i = 0; i < b->ntroca; i++) {
        const uint32_t *t = b->troca + 4 * i, a = volta ? novo(b, t) : t[1], d = volta ? t[1] : novo(b, t);
        if (a != d && psx_mod_read_word(t[0]) == a) { w32(t[0], d); n++; }
    }
    return n;
}

uint32_t fds_anim(int id) {
    if (id >= 0 && id < ANIMES) return psx_mod_read_word(ANIME + 4u * (uint32_t)id);
    for (int i = 0; i < nclipe; i++) if (clipe[i].id == id) return clipe[i].lista;
    return 0;
}
int fds_anim_quadros(int id) {
    uint32_t l = fds_anim(id); int n = 0;
    while (l && n < 255 && psx_mod_read_word(l + 4u * (uint32_t)n) > 0xFFFFu) n++;      /* a lista termina em 11, não em zero */
    return n;
}

/* As fichas guardam ponteiros diretos para as peças e para a animação: refaz como FUN_8001B6A8 e FUN_80027094. */
static void peca(uint32_t f, int longe, int k, uint32_t m) {
    uint32_t p = f + (uint32_t)longe * 0x30 + (uint32_t)k * 4, n = psx_mod_read_word(m + 4);
    w32(p + 0xA0, m + 8); w32(p + 0x40, m + 8 + n * 24); w32(p + 0x100, n);
}
static void corpo(uint32_t f) {
    uint32_t reg = psx_mod_read_word(ATRIB + r8(f + J_TIME) * 0x120u + r8(f + J_VAGA) * 12u);
    for (int longe = 0; longe < 2; longe++) {
        uint32_t l = psx_mod_read_word(f + 0x38 + 4 * longe);
        for (int k = 0; k < 12 && r8(l) != 0xFF; k++, l += 8) {
            int tipo = r8(l); uint32_t m = psx_mod_read_word(l + 4);
            if (!tipo) continue;
            if (tipo == 3 || tipo == 0x80 || tipo == 0x11) {
                uint32_t estilo = tipo == 0x11 ? r8(0x800A3E50u + r8(f + J_ID)) : reg >> 4 & 31;
                if (tipo != 0x80) m = psx_mod_read_word(psx_mod_read_word(CABECAS) + 4);
                m = psx_mod_read_word(m + r8(ESTILO + estilo) * 8u + (tipo != 0x11 && (reg >> 13 & 15) > 4 ? 4 : 0));
            }
            peca(f, longe, k, m);
        }
    }
}
void fds_corpo(uint32_t f) { corpo(f); }
int fds_ficha_viva(uint32_t f) { uint32_t l = psx_mod_read_word(f + 0x38); return r8(f + 1) && l >= MODELO && l < ANIME; }
static void refaz_fichas(void) {
    if (!fds_partida()) return;
    for (int i = 0; i < FICHAS; i++) {
        uint32_t f = fds_jog(i), l, a; int n, q;
        if (!fds_ficha_viva(f)) continue;
        corpo(f);
        a = r16(f + J_ANIM) & 0xFF;
        if (!(n = fds_anim_quadros((int)a))) { a = 2; w16(f + J_ANIM, 2); n = fds_anim_quadros(2); }
        q = r8(f + J_QUADRO); if (q >= n) w8(f + J_QUADRO, (uint8_t)(q = 0));
        l = fds_anim((int)a); w32(f + 0x18, l);
        if (r8(f + 0x344)) w32(f + 0x1C, psx_mod_read_word(l + 4u * (uint32_t)q));
    }
}

static void solta(void) {
    int n = 0;
    for (int i = 0; i < nbloco; i++) n += troca(&bloco[i], 1);
    nbloco = nclipe = 0;
    if (n) refaz_fichas();
    free(arquivo); arquivo = NULL; arquivo_tam = 0;
}

static int interpreta(void) {
    const uint32_t *p = arquivo, *fim = arquivo + arquivo_tam / 4, *cl; uint32_t total = 0, n, c;
    if (arquivo_tam < 16 || arquivo_tam % 4 || p[0] != 0x42534446u || p[1] != 1 || p[2] > MAX_BLOCO || p[3] > MAX_CLIPE) return 0;
    n = p[2]; c = p[3]; cl = p += 4; p += 2 * c;
    for (uint32_t i = 0; i < n; i++) {
        Bloco *b = &bloco[i]; uint64_t quer;
        if (fim - p < 4) return 0;
        *b = (Bloco){ p[0], p[1], p[2], p[3], total, NULL, NULL, NULL, NULL, 0 }; p += 4;
        quer = 2ull * b->nprova + b->nreloc + 4ull * b->ntroca + b->tam / 4;
        if (b->tam % 4 || !b->nprova || quer > (uint64_t)(fim - p)) return 0;
        b->prova = p; p += 2 * b->nprova; b->reloc = p; p += b->nreloc; b->troca = p; p += 4 * b->ntroca; b->dados = p; p += b->tam / 4;
        for (uint32_t k = 0; k < b->nreloc; k++) if (b->reloc[k] % 4 || b->reloc[k] >= b->tam) return 0;
        total += b->tam;
    }
    if (total > cabe) {                 /* a memória própria não é devolvida: pega com folga e reaproveita */
        uint32_t t = (total + total / 2 + 0xFFFFu) & ~0xFFFFu, m = psx_mod_alloc_guest_memory(t, 16);
        if (!m) m = psx_mod_alloc_guest_memory(t = total, 16);
        if (!m) { fds_erro("os modelos e animacoes novos nao cabem na memoria; feche e abra o jogo de novo"); return 0; }
        memoria = m; cabe = t;
    }
    for (uint32_t i = 0; i < n; i++) {
        Bloco *b = &bloco[i];
        b->base += memoria;
        for (uint32_t k = 0; k < b->tam / 4; k++) w32(b->base + 4 * k, b->dados[k]);
        for (uint32_t k = 0; k < b->nreloc; k++) if (b->dados[b->reloc[k] / 4] != 11) w32(b->base + b->reloc[k], b->dados[b->reloc[k] / 4] + b->base);
    }
    for (uint32_t i = 0; i < c; i++, cl += 2) {
        if (cl[0] >> 16 >= n) return 0;
        clipe[nclipe].id = (int)(cl[0] & 0xFFFF); clipe[nclipe++].lista = bloco[cl[0] >> 16].base + cl[1];
    }
    nbloco = (int)n;
    return 1;
}

static void carrega(void) {
    const char *nome = fds_txt(fds_acha("blocos", 0), "arquivo", NULL); uint32_t tam = 0;
    uint8_t *b = nome ? fds_le(nome, &tam) : NULL;
    if (b && arquivo && tam == arquivo_tam && !memcmp(b, arquivo, tam)) { free(b); return; }
    solta();
    if (!nome) return;
    arquivo = (uint32_t *)b; arquivo_tam = tam;
    if (!b || !interpreta()) { fds_erro("%s: arquivo invalido", nome); nbloco = nclipe = 0; free(arquivo); arquivo = NULL; arquivo_tam = 0; }
}

static void quadro(void) {
    int n = 0;
    for (int i = 0; i < nbloco; i++) { int t = troca(&bloco[i], 0); bloco[i].posto += t; n += t; }
    if (n) refaz_fichas();
}

static int comando(const char *a, char *r, int cap) {
    int n;
    if (strcmp(a, "blocos")) return 0;
    n = snprintf(r, cap, "{\"memoria\":%u,\"clipes\":%d,\"blocos\":[", (unsigned)cabe, nclipe);
    for (int i = 0; i < nbloco && n < cap - 80; i++)
        n += snprintf(r + n, cap - n, "%s{\"bytes\":%u,\"trocas\":%u,\"postas\":%d,\"na_memoria\":%d}", i ? "," : "",
            (unsigned)bloco[i].tam, (unsigned)bloco[i].ntroca, bloco[i].posto, na_memoria(&bloco[i]));
    return n + snprintf(r + n, cap - n, "]}");
}

const FdsModulo fds_blocos = { "blocos", carrega, quadro, NULL, comando };
