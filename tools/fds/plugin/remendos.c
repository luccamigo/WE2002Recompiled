/* Remendos: trocas nos dados do jogo depois que ele os carrega (elencos, nomes, números, textos...).
 *
 * remendos.bin diz, por arquivo do disco, quais bits mudam. Vários arquivos dividem o mesmo endereço,
 * então cada um só é mexido quando o código dele está mesmo lá. Um trecho só muda se ainda tiver os
 * bytes do disco: o que o próprio jogo alterou (edição, cartão de memória) fica como está.
 * Tirar o projeto, ou ligar os times originais, devolve os bytes do disco. */
#include "fds.h"
#include <stdlib.h>
#include <string.h>

/* bancos.c: põe em `b` o arquivo como o jogo o vê agora; 1 com os times originais ligados */
int brasileirao_arquivo(const char *nome, uint8_t *b, uint32_t tam);

enum { MAX_ARQ = 24, MARCAS = 24 };
typedef struct { uint32_t off; uint16_t len, tipo; const uint8_t *masc, *val; uint32_t texto; } Remendo;
typedef struct {
    char nome[25]; uint32_t base, tam; int n;
    Remendo *r;
    uint8_t *disco, *orig;              /* como está no disco; e o que vale agora (mod ou times originais) */
    uint32_t marca[MARCAS]; int nmarca; /* instruções que provam que o arquivo está na memória */
    int tem, faltam, vez;
} Arq;
static Arq arq[MAX_ARQ]; static int narq;
static uint8_t *dados;
static uint32_t textos, cabe;           /* memória própria para os textos novos */
static int originais, trocados;

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static uint8_t quer(const Remendo *r, const uint8_t *orig, int i) {
    if (r->tipo == 1) return (uint8_t)(r->texto >> (8 * i));
    return (uint8_t)((orig[r->off + i] & ~r->masc[i]) | (r->val[i] & r->masc[i]));
}

/* de = 0: disco -> projeto; 1: projeto -> disco. Só age se tudo estiver no estado de partida. */
static int troca(Arq *a, const Remendo *r, const uint8_t *orig, int volta) {
    const int n = r->tipo == 1 ? 4 : r->len; const uint32_t e = a->base + r->off; int muda = 0;
    for (int i = 0; i < n; i++) {
        uint8_t o = orig[r->off + i], q = quer(r, orig, i), de = volta ? q : o;
        if (r8(e + i) != de) return 0;
        muda |= o != q;
    }
    if (muda) for (int i = 0; i < n; i++) w8(e + i, volta ? orig[r->off + i] : quer(r, orig, i));
    return muda;
}

static int na_memoria(const Arq *a) {
    int erros = 0;
    for (int i = 0; i < a->nmarca; i++) {
        uint32_t o = a->marca[i];
        if ((uint32_t)psx_mod_read_word(a->base + o) != le32(a->disco + o) && ++erros > 3) return 0;
    }
    return a->nmarca > 8;
}

static void escreve_textos(void) {
    for (int k = 0; k < narq; k++) for (int j = 0; j < arq[k].n; j++) {
        const Remendo *r = &arq[k].r[j];
        if (r->tipo == 1) for (int i = 0; i < r->len; i++) w8(r->texto + i, r->val[i]);
    }
}

static void desfaz(void) {
    for (int k = 0; k < narq; k++) if (na_memoria(&arq[k]))
        for (int j = 0; j < arq[k].n; j++) troca(&arq[k], &arq[k].r[j], arq[k].orig, 1);
}

static void solta(void) {
    desfaz();
    for (int k = 0; k < narq; k++) { free(arq[k].r); free(arq[k].disco); free(arq[k].orig); }
    memset(arq, 0, sizeof arq); narq = 0; free(dados); dados = NULL; trocados = 0; originais = 0;
}

/* Marcas: instruções que usam a pilha (lw, sw, addiu sobre $sp). Só existem em código. */
static void escolhe_marcas(Arq *a) {
    uint32_t n = 0, k = 0;
    #define PILHA(w) (((w) >> 26 == 0x23 || (w) >> 26 == 0x2B || (w) >> 26 == 0x09) && ((w) >> 21 & 31) == 29)
    for (uint32_t o = 0; o + 4 <= a->tam; o += 4) n += PILHA(le32(a->disco + o));
    for (uint32_t o = 0; o + 4 <= a->tam && a->nmarca < MARCAS; o += 4)
        if (PILHA(le32(a->disco + o)) && k++ == (uint32_t)a->nmarca * (n / MARCAS ? n / MARCAS : 1)) a->marca[a->nmarca++] = o;
}

static int interpreta(uint32_t tam) {
    const uint8_t *p = dados, *fim = dados + tam; uint32_t total = 0;
    if (tam < 12 || memcmp(p, "FDSR", 4) || le32(p + 4) != 1 || le32(p + 8) > MAX_ARQ) return 0;
    int n = (int)le32(p + 8); p += 12;
    while (narq < n) {
        Arq *a = &arq[narq];
        if (fim - p < 32) return 0;
        memcpy(a->nome, p, 24); a->base = le32(p + 24); a->n = (int)le32(p + 28); p += 32;
        if (a->n < 0 || a->n > (fim - p) / 8) return 0;
        narq++;
        if (!psx_mod_read_disc_file(a->nome, NULL, 0, &a->tam) || !a->tam) { fds_erro("%s nao esta no disco", a->nome); return 0; }
        a->r = calloc((size_t)a->n + 1, sizeof *a->r); a->disco = malloc(a->tam); a->orig = malloc(a->tam);
        if (!a->r || !a->disco || !a->orig || !psx_mod_read_disc_file(a->nome, a->disco, a->tam, &a->tam)) return 0;
        brasileirao_arquivo(a->nome, a->disco, a->tam);
        memcpy(a->orig, a->disco, a->tam);
        for (int j = 0; j < a->n; j++) {
            Remendo *r = &a->r[j]; uint32_t d;
            if (fim - p < 8) return 0;
            r->off = le32(p); r->len = (uint16_t)(p[4] | p[5] << 8); r->tipo = (uint16_t)(p[6] | p[7] << 8); p += 8;
            d = r->tipo == 1 ? r->len : 2u * r->len;
            if (r->tipo > 1 || (uint32_t)(fim - p) < d || r->off > a->tam || (r->tipo == 1 ? 4u : r->len) > a->tam - r->off) return 0;
            if (r->tipo == 1) { r->val = p; r->texto = total; total += (r->len + 3u) & ~3u; }
            else { r->masc = p; r->val = p + r->len; }
            p += (d + 3u) & ~3u;
        }
        escolhe_marcas(a);
    }
    if (total > cabe) { cabe = (total + 0x1FFFu) & ~0xFFFu; textos = psx_mod_alloc_guest_memory(cabe, 16); }
    if (total && !textos) { cabe = 0; fds_erro("sem memoria para os textos"); return 0; }
    for (int k = 0; k < narq; k++) for (int j = 0; j < arq[k].n; j++) if (arq[k].r[j].tipo == 1) arq[k].r[j].texto += textos;
    return 1;
}

static void carrega(void) {
    const char *nome = fds_txt(fds_acha("remendos", 0), "arquivo", NULL); uint32_t tam = 0;
    solta();
    if (!nome) return;
    dados = fds_le(nome, &tam);
    if (!dados || !interpreta(tam)) { fds_erro("%s: arquivo invalido", nome); solta(); return; }
    escreve_textos();
}

/* Os times originais entraram ou saíram: o que vale como "disco" muda junto. */
static void confere_originais(void) {
    int o = brasileirao_arquivo("", NULL, 0);
    if (o == originais) return;
    for (int k = 0; k < narq; k++) {
        Arq *a = &arq[k];
        /* quem trocou o banco já escreveu os bytes dele; o resto do projeto sai por aqui */
        uint8_t *novo = malloc(a->tam);
        if (!novo) return;
        memcpy(novo, a->disco, a->tam); brasileirao_arquivo(a->nome, novo, a->tam);
        if (na_memoria(a)) for (int j = 0; o && j < a->n; j++) {
            const Remendo *r = &a->r[j];
            for (int i = 0; i < (r->tipo == 1 ? 4 : r->len); i++)
                if (r8(a->base + r->off + i) == quer(r, a->orig, i)) w8(a->base + r->off + i, novo[r->off + i]);
        }
        free(a->orig); a->orig = novo; a->faltam = 8;
    }
    originais = o;
}

static void quadro(void) {
    if (!narq) return;
    confere_originais();
    if (originais) return;
    for (int k = 0; k < narq; k++) {
        Arq *a = &arq[k]; int tem = na_memoria(a);
        if (tem && !a->tem) { a->faltam = 8; escreve_textos(); }
        a->tem = tem;
        if (!tem) continue;
        /* chegou agora: passa em tudo por alguns quadros. Depois, um pedaço por quadro pega recargas. */
        int n = a->faltam ? a->n : a->n < 96 ? a->n : 96;
        if (a->faltam) a->faltam--;
        while (n--) { trocados += troca(a, &a->r[a->vez], a->orig, 0); a->vez = (a->vez + 1) % a->n; }
    }
}

static void zera(void) { for (int k = 0; k < narq; k++) arq[k].tem = 0; }

static int comando(const char *a, char *r, int cap) {
    int n, t = 0;
    if (strcmp(a, "remendos")) return 0;
    for (int k = 0; k < narq; k++) t += arq[k].n;
    n = snprintf(r, cap, "{\"total\":%d,\"trocados\":%d,\"originais\":%d,\"na_memoria\":[", t, trocados, originais);
    for (int k = 0, v = 0; k < narq; k++) if (arq[k].tem) n += snprintf(r + n, cap - n, "%s\"%s\"", v++ ? "," : "", arq[k].nome);
    n += snprintf(r + n, cap - n, "],\"fora\":[");
    /* os primeiros que não entraram: o que está na memória e o que se esperava do disco */
    for (int k = 0, v = 0; k < narq && v < 6; k++) for (int j = 0; arq[k].tem && j < arq[k].n && v < 6; j++) {
        const Remendo *q = &arq[k].r[j]; uint32_t e = arq[k].base + q->off; int i = 0, m = q->tipo == 1 ? 4 : q->len;
        while (i < m && r8(e + i) == quer(q, arq[k].orig, i)) i++;
        if (i < m) n += snprintf(r + n, cap - n, "%s[\"%s\",%u,%d,%d,%d]", v++ ? "," : "", arq[k].nome, q->off + i, r8(e + i), arq[k].orig[q->off + i], quer(q, arq[k].orig, i));
    }
    return n + snprintf(r + n, cap - n, "]}");
}

const FdsModulo fds_remendos = { "remendos", carrega, quadro, zera, comando };
