/* Jogo em português: troca cada texto na hora de desenhar.
 *
 * O jogo tem duas rotinas de texto (e uma cópia de cada uma no SELECT3.BIN). Todas recebem a mesma
 * ficha de 20 bytes: x, y, prioridade, largura, texto, fonte, alinhamento, espaços e cor. Aqui o texto
 * é reconhecido pelo hash dos bytes originais e desenhado com letras próprias, proporcionais e com
 * acento, feitas de retângulos de uma cor. Assim nenhuma textura do jogo é ocupada. O que não estiver
 * na tabela continua com a rotina original.
 *
 * WE_PTBR_LOG=arquivo anota cada texto desenhado; é assim que se acham os que faltam.
 */
#include "mod_plugins.h"
#include "cpu_state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint16_t gpu_vram_peek(int x, int y);

#include "fonte.h"
#include "textos.h"

#define PLUGIN "br.traducao.ptbr"
#define ARENA (256u * 1024u)
#define MAX_TXT 2048
#define FONTE_LIVRE 0x1E                /* texto solto (ajuda, avisos): célula de 12 ou 16 pontos */

typedef struct { uint32_t h; int usado; const char *pt; } Achado;
typedef struct { const unsigned char *a, *b; int larg; } Linha;

static Achado cache[4096];
static int ncache;
static uint32_t arena, pos;
static int no_editor;
static uint32_t vistos[8192];
static int nvistos;
static FILE *diario;
static const char *pasta_img;

static uint32_t fnv(uint32_t h, uint8_t c) { return (h ^ c) * 16777619u; }

static const char *na_tabela(uint32_t h) {
    int a = 0, b = NTEXTOS - 1;
    while (a <= b) {
        const int m = (a + b) / 2;
        if (indice[m].h == h) return (const char *)textos + indice[m].o;
        if (indice[m].h < h) a = m + 1; else b = m - 1;
    }
    return NULL;
}

static int duplo(uint8_t c) { return (c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC); }

/* Letra, número ou sinal de largura cheia no equivalente comum; 0 = não tem. */
static int comum(uint32_t c) {
    if (c >= 0x824F && c <= 0x8258) return (int)(c - 0x824F) + '0';
    if (c >= 0x8260 && c <= 0x8279) return (int)(c - 0x8260) + 'A';
    if (c >= 0x8281 && c <= 0x829A) return (int)(c - 0x8281) + 'a';
    switch (c) {
    case 0x8140: return ' ';  case 0x8144: return '.';  case 0x8146: return ':'; case 0x8149: return '!';
    case 0x8148: return '?';  case 0x815E: return '/';  case 0x817C: case 0x815D: return '-';
    case 0x8169: return '(';  case 0x816A: return ')';  case 0x8142: return '.'; case 0x8141: return ',';
    case 0x819B: case 0x819C: return 1; case 0x819A: case 0x8199: return 2;
    case 0x81A1: case 0x81A0: return 3; case 0x81A2: case 0x81A3: return 4;
    }
    return 0;
}

enum { BARRA = 6, COLUNA = 11 };        /* códigos nossos: traço do medidor e salto para a coluna em pontos */

/* O jogo monta alguns textos juntando pedaços ("Entrada" + "1-A" + aviso). Cada pedaço conhecido é
 * trocado pelo maior trecho que existir na tabela. Se sobrar japonês, fica o original inteiro. */
static char *por_partes(const uint8_t *s, int n) {
    char *out = malloc(MAX_TXT * 2);
    int o = 0, achou = 0, cheias = 1;   /* cheias: tudo em letras largas (nome de clube digitado no jogo) */
    if (!out) return NULL;
    for (int i = 0; i < n && o < MAX_TXT * 2 - 600; ) {
        uint32_t h = 2166136261u;
        const char *melhor = NULL; int fim = 0;
        const int coluna = !i || (i >= 2 && s[i - 2] == 0x09);
        for (int j = i; j < n; ) {
            const int t = duplo(s[j]) && j + 1 < n ? 2 : 1;
            for (int k = 0; k < t; k++) h = fnv(h, s[j + k]);
            j += t;
            const char *p = j - i >= 4 || (coluna && (j == n || s[j] == 0x0D || s[j] == 0x09)) ? na_tabela(h) : NULL;
            if (p && strlen(p) < 500) { melhor = p; fim = j; }
        }
        if (melhor) { strcpy(out + o, melhor); o += (int)strlen(melhor); i = fim; achou = 1; cheias = 0; continue; }
        if (s[i] == 0x0D && i + 3 < n) {
            out[o++] = 0x0D;
            for (int k = 1; k < 4; k++) out[o++] = (char)(s[i + k] ? s[i + k] : 1);
            i += 4; continue;
        }
        if (s[i] == 0x09 && i + 1 < n && s[i + 1]) { out[o++] = COLUNA; out[o++] = (char)s[i + 1]; i += 2; continue; }
        if (s[i] == 'P' && i + 1 < n && s[i + 1] == 0xFE) break;     /* fim da faixa de resultados que corre na tela */
        if (s[i] == 0x0B && i + 1 < n) {        /* desce s[i+1] pontos: só importa quando desconta uma linha */
            i += s[i + 1] >= 8 && i + 2 < n && s[i + 2] == '\n' ? 3 : 2; continue;
        }
        if (s[i] == 0x0C && i + 1 < n) { i += 2; continue; }        /* troca de fonte: a letra é sempre a nossa */
        if (duplo(s[i]) && i + 1 < n) {
            const int c = comum((uint32_t)s[i] << 8 | s[i + 1]);
            if (!c) { free(out); return NULL; }
            out[o++] = (char)c; i += 2;
        } else if (s[i] == '\n' || (s[i] >= 0x20 && s[i] < 0x7F)) { cheias = 0; out[o++] = (char)(s[i] == '\\' ? BARRA : s[i]); i++; }
        else { free(out); return NULL; }
    }
    out[o] = 0;
    if (achou || cheias) return out;
    free(out);
    return NULL;
}

static const char *traduz(const uint8_t *s, int n, uint32_t h) {
    uint32_t i = h & 4095;
    while (cache[i].usado) { if (cache[i].h == h) return cache[i].pt; i = (i + 1) & 4095; }
    const char *p = na_tabela(h);
    int alto = 0;
    for (int k = 0; k < n; k++) alto |= s[k] >= 0x80;
    if (!p && alto) p = por_partes(s, n);
    if (ncache < 3500) { cache[i].h = h; cache[i].pt = p; cache[i].usado = 1; ncache++; }
    return p;
}

static int glifo_larg(int f, unsigned char c) { return c == BARRA ? 8 : c == ' ' ? fontes[f].esp : glifos[fontes[f].g + c].w; }

/* Quebra o texto em linhas de até `larg` pontos; devolve quantas. *passou = maior sobra na largura. */
static int quebra(const char *txt, int f, int larg, int esp0, int col, Linha *l, int max, int *passou) {
    const unsigned char *p = (const unsigned char *)txt;
    int n = 0;
    *passou = 0;
    while (n < max) {
        const unsigned char *ini = p, *corte = NULL;
        int w = 0, wc = 0, inicio = 1;
        for (;;) {
            if (!*p || *p == '\n') break;
            if (*p == '\t') { w = (p[1] - 32) * col; p += 2; corte = NULL; inicio = 0; continue; }
            if (*p == COLUNA) { w = p[1]; p += 2; corte = NULL; inicio = 0; continue; }
            if (*p == 0x0D && p[1] && p[2] && p[3]) { p += 4; continue; }
            if (*p == 0x0B) { p++; continue; }
            if (*p == ' ') { if (!inicio) { corte = p; wc = w; } w += inicio ? esp0 : fontes[f].esp; }
            else { w += glifo_larg(f, *p); inicio = 0; }
            p++;
            if (w > larg && corte) { p = corte; w = wc; break; }
        }
        l[n].a = ini; l[n].b = p; l[n].larg = w; n++;
        if (w - larg > *passou) *passou = w - larg;
        if (!*p) break;
        p++;                            /* pula o espaço do corte ou a quebra */
    }
    return n;
}

/* Lista de comandos do desenho, dividida em nós de até 240 palavras. */
static uint32_t cmd[24000];
static int ncmd;

static void retangulo(int x, int y, int w, int h, uint32_t cor) {
    if (ncmd + 3 > (int)(sizeof cmd / sizeof *cmd)) return;
    cmd[ncmd++] = 0x60000000u | cor;
    cmd[ncmd++] = (uint32_t)(y & 0xFFFF) << 16 | (uint32_t)(x & 0xFFFF);
    cmd[ncmd++] = (uint32_t)h << 16 | (uint32_t)w;
}

static uint32_t tom(uint32_t cor, int v) {
    static const int peso[4] = { 0, 90, 170, 256 };
    uint32_t r = 0;
    for (int k = 0; k < 24; k += 8) { uint32_t c = (cor >> k & 255) * 2; if (c > 248) c = 248; r |= (c * peso[v] >> 8) << k; }
    return r;
}

static void escreve(const Linha *l, int f, int x, int y, int esp0, int col, uint32_t *cor, int *resta) {
    static const uint32_t botoes[5] = { 0, 0x1C1C74, 0x7C4030, 0x68387C, 0x407828 };
    int inicio = 1;
    const int x0 = x;
    for (const unsigned char *p = l->a; p < l->b && *resta > 0; p++, --*resta) {
        if (*p == '\t') { x = x0 + (p[1] - 32) * col; p++; inicio = 0; continue; }
        if (*p == COLUNA) { x = x0 + p[1]; p++; inicio = 0; continue; }
        if (*p == 0x0B) continue;
        if (*p == BARRA) { retangulo(x + 2, y + (fontes[f].alt - 10) / 2, 3, 10, tom(*cor, 3)); x += 8; continue; }
        if (*p == 0x0D && p + 3 < l->b) { *cor = p[1] | (uint32_t)p[2] << 8 | (uint32_t)p[3] << 16; p += 3; continue; }
        if (*p == ' ') { x += inicio ? esp0 : fontes[f].esp; continue; }
        inicio = 0;
        const Glifo *g = &glifos[fontes[f].g + *p];
        for (int i = 0; i < g->n; i++) {
            const Ret *r = &rets[g->r + i];
            retangulo(x + r->x, y + r->y, r->w, r->h, tom(*p <= 4 ? botoes[*p] : *cor, r->v));
        }
        x += g->w;
    }
}

static void envia(uint32_t ot, int pri) {
    const uint32_t entrada = psx_mod_read_word(ot + 4) + 4u * (uint32_t)pri - 4u * psx_mod_read_word(ot + 8);
    uint32_t prox = psx_mod_read_word(entrada) & 0xFFFFFFu;
    static uint32_t no[241];
    /* do último pedaço para o primeiro: cada pedaço entra na frente da fila, então saem na ordem certa */
    for (int i = (ncmd - 1) / 240 * 240; i >= 0; i -= 240) {
        int n = ncmd - i; if (n > 240) n = 240;
        const uint32_t bytes = 4u * (uint32_t)(n + 1);
        if (pos + bytes > ARENA) pos = 0;
        no[0] = (uint32_t)n << 24 | prox;
        memcpy(no + 1, cmd + i, 4u * (uint32_t)n);
        if (!psx_mod_write_gpu_draw_memory(arena + pos, no, bytes)) return;
        prox = (arena + pos) & 0xFFFFFFu;
        pos += bytes;
    }
    psx_mod_write_word(entrada, (psx_mod_read_word(entrada) & 0xFF000000u) | prox);
}

static void anota(uint32_t s, const uint8_t *txt, int n, uint32_t h, const char *pt, int nota) {
    const uint32_t k = h ^ psx_mod_read_word(s) * 31u ^ psx_mod_read_half(s + 6) * 7919u;
    for (int i = 0; i < nvistos; i++) if (vistos[i] == k) return;
    if (nvistos == 8192) return;
    vistos[nvistos++] = k;
    fprintf(diario, "%s %08x x%d y%d w%d f%d al%d ls%d v%d ini%d vis%d tot%d nota%d ", pt ? "pt" : "FALTA", h,
            (int16_t)psx_mod_read_half(s), (int16_t)psx_mod_read_half(s + 2), psx_mod_read_half(s + 6),
            psx_mod_read_byte(s + 12), psx_mod_read_byte(s + 13), (int8_t)psx_mod_read_byte(s + 14),
            (int8_t)psx_mod_read_byte(s + 15), psx_mod_read_byte(s + 16), psx_mod_read_byte(s + 17),
            psx_mod_read_byte(s + 18), nota);
    for (int i = 0; i < n; i++) fprintf(diario, "%02x", txt[i]);
    fputc('\n', diario); fflush(diario);
}

/* s = ficha do texto, ot = lista de desenho. Devolve 1 se desenhou em português. */
static int desenha(uint32_t s, uint32_t ot) {
    static uint8_t txt[MAX_TXT];
    static Linha l[40];
    uint32_t p = psx_mod_read_word(s + 8);
    /* "Jogar mais uma partida" depois do jogo: a segunda linha aponta para a mesma frase e só muda o lugar das letras já prontas */
    if (p == psx_mod_read_word(0x80055620u) && psx_mod_read_byte(s + 12) == FONTE_LIVRE && psx_mod_read_byte(s + 16) == 0x20) p = psx_mod_read_word(0x80055624u);
    if (!arena || p < 0x80000000u || p >= 0x80200000u) return 0;
    int n = 0, linhas = 1;
    uint32_t h = 2166136261u;
    for (; n < MAX_TXT - 1; n++) {
        txt[n] = psx_mod_read_byte(p + (uint32_t)n);
        if (!txt[n]) break;
        h = fnv(h, txt[n]);
        linhas += txt[n] == '\n';
        for (int k = txt[n] == 0x0D ? 3 : 0; k && n < MAX_TXT - 2; k--) {      /* cor: pode ter zero no meio */
            txt[n + 1] = psx_mod_read_byte(p + (uint32_t)n + 1);
            h = fnv(h, txt[++n]);
        }
    }
    if (!n) return 0;
    const char *pt = traduz(txt, n, h);
    if (!pt) { if (diario) anota(s, txt, n, h, pt, 0); return 0; }

    const int fonte = psx_mod_read_byte(s + 12), livre = fonte == FONTE_LIVRE;
    const int cel = psx_mod_read_byte(0x800754E7u) ? 12 : 16;
    const int ls = (int8_t)psx_mod_read_byte(s + 14), v = (int8_t)psx_mod_read_byte(s + 15);
    const int editor = no_editor && fonte >= 0x20;          /* fontes a mais do modo de edição */
    const int alt = livre ? 16 : editor ? (fonte == 0x24 ? 8 : 12) : psx_mod_read_byte(0x800551F8u + (uint32_t)fonte);
    int larg = psx_mod_read_half(s + 6);
    if (livre) {                        /* o jogo conta letras, mas quase sempre com um número folgado: vale a tela */
        const int x = (int16_t)psx_mod_read_half(s);
        if (larg <= 60) larg *= cel;
        else if (x < -60) larg = x < -240 ? 464 : -2 * x;
        else if (larg > 232 - x) larg = 232 - x;
    }
    const int esp0 = livre ? 8 + ls : 4 + ls, col = livre ? cel + ls : 8;
    /* aviso de uma linha que o jogo põe no meio da caixa: começa metade do texto antes do centro */
    const int meio = livre && linhas == 1 && (int16_t)psx_mod_read_half(s) == -6 * psx_mod_read_byte(s + 18);
    const int recuo = meio ? -(int16_t)psx_mod_read_half(s) - 160 : 0;
    if (meio) larg = 320;
    const int al = meio ? 3 : livre ? 0 : psx_mod_read_byte(s + 13);
    if (livre) {                        /* linhas que o original ocupava, com a quebra dele */
        int w = 0;
        linhas = 1;
        for (int i = 0; i < n; i++) {
            if (w >= larg) { w = 0; linhas++; }
            if (txt[i] == '\n') { linhas++; w = 0; } else if (txt[i] == ' ') w += 8 + ls;
            else if (duplo(txt[i])) { w += cel + ls; i++; }
        }
        if (linhas < 2) linhas = 2;
    }
    static const int cand_livre[] = { F_N, F_C, F_S }, cand_g[] = { F_G, F_B, F_BC, F_C, F_S },
                     cand_b[] = { F_B, F_BC, F_C, F_S }, cand_n[] = { F_N, F_C, F_S }, cand_s[] = { F_S }, cand_m[] = { F_M };
    const int junto = !livre && linhas > 2 && abs(alt + v) <= 10;   /* lista de linhas quase coladas */
    const int *c = junto ? cand_m : livre ? cand_livre : alt >= 24 ? cand_g : alt >= 16 ? cand_b : alt >= 12 ? cand_n : cand_s;
    const int nc = junto ? 1 : livre ? 3 : alt >= 24 ? 5 : alt >= 16 ? 4 : alt >= 12 ? 3 : 1;
    int f = c[0], nl = 0, passou = 0;
    for (int i = 0; i < nc; i++) {
        f = c[i];
        nl = quebra(pt, f, larg, esp0, col, l, 40, &passou);
        if (nl <= linhas && passou <= 0) break;
    }
    const int nota = passou > 0 ? 1000 + passou : nl > linhas ? nl * 10 + linhas : 0;
    if (diario) anota(s, txt, n, h, pt, nota);

    uint32_t cor = 0x808080;
    if (!livre) cor = psx_mod_read_byte(s + 16) | (uint32_t)psx_mod_read_byte(s + 17) << 8 | (uint32_t)psx_mod_read_byte(s + 18) << 16;
    int resta = 1 << 20;
    if (livre) {                        /* texto que aparece aos poucos */
        const int vis = psx_mod_read_byte(s + 17), tot = psx_mod_read_byte(s + 18);
        if (!vis) return 1;
        if (vis < tot) resta = (int)strlen(pt) * vis / tot;
    }
    const int x = (int16_t)(psx_mod_read_half(s) + psx_mod_read_half(0x800649C0u));
    int y = (int16_t)(psx_mod_read_half(s + 2) + psx_mod_read_half(0x800649C2u)) + (alt - fontes[f].alt) / 2;
    ncmd = 0;
    for (int i = 0; i < nl && resta > 0; i++) {
        if (l[i].a < l[i].b && *l[i].a == 0x0B) y += (alt + v) / 2;      /* linha que começa meia linha abaixo */
        const int dx = al == 3 ? (larg - l[i].larg) / 2 : al == 2 ? larg - l[i].larg : 0;
        escreve(&l[i], f, x + recuo + dx, y, esp0, col, &cor, &resta);
        y += alt + v;
    }
    if (ncmd) envia(ot, psx_mod_read_half(s + 4));
    return 1;
}

static int texto_editor(CPUState *cpu) {
    no_editor = 1;
    const int r = desenha(cpu->gpr[4], psx_mod_read_word(0x1F8000A0u));
    no_editor = 0;
    return r;
}

static int texto(CPUState *cpu) { return desenha(cpu->gpr[4], psx_mod_read_word(0x1F8000A0u)); }

/* SELECT3.BIN: o segundo argumento escolhe entre as duas listas de desenho da tela. */
static int texto_lista(CPUState *cpu) {
    const uint32_t base = cpu->gpr[5] ? 0x800F275Cu : 0x80064920u;
    return desenha(cpu->gpr[4], base + 0x14u * psx_mod_read_byte(0x1F8000ABu));
}

/* Envio de imagem à memória de vídeo: a0 = {x, y, larg, alt}, a1 = dados.
 * Guarda o hash da imagem que está em cada canto, para reconhecer os letreiros feitos de recortes.
 * WE_PTBR_IMG=pasta grava cada imagem nova, para achar as que têm texto desenhado. */
typedef struct { int x, y, w, a; uint32_t h; } Folha;
static Folha folhas[512];
static int nfolhas;

/* Palavras desenhadas dentro de uma moldura, na própria imagem de 16 cores: apaga o miolo e escreve em português.
 * x, y, w, a = miolo; os outros números são cores da paleta (sombra 16 = sem sombra). `novo` = hash depois do retoque. */
static struct { uint32_t h; int x, y, w, a, fundo, claro, medio, sombra; const char *t; uint32_t novo; } retoques[] = {
    { 0xD3535EE1u, 30, 2, 88, 9, 9, 13, 11, 7, "Refazer", 0 },
    { 0xD3535EE1u, 30, 14, 88, 9, 9, 13, 11, 7, "Concluir", 0 },
    { 0x5BB55BEAu, 0, 114, 50, 10, 0, 8, 12, 16, "Capit\xE3o", 0 },
    { 0xBD2897FEu, 122, 114, 6, 10, 0, 0, 0, 16, "", 0 } };
#define NRETOQUES (int)(sizeof retoques / sizeof *retoques)

static void ponto(uint8_t *img, int passo, int x, int y, int c) {
    uint8_t *b = &img[y * passo + x / 2];
    *b = (uint8_t)(x & 1 ? (*b & 0x0F) | c << 4 : (*b & 0xF0) | c);
}

/* Devolve o hash que vale para reconhecer a imagem: o do original, retocada ou não. */
static uint32_t retoca(uint8_t *img, uint32_t dados, int n, int passo, uint32_t h) {
    int mudou = 0;
    for (int i = 0; i < NRETOQUES; i++) if (retoques[i].novo == h) return retoques[i].h;
    for (int i = 0; i < NRETOQUES; i++) if (retoques[i].h == h) {
        const int x0 = retoques[i].x, y0 = retoques[i].y, w = retoques[i].w, a = retoques[i].a;
        int larg = 0;
        for (const char *t = retoques[i].t; *t; t++) larg += glifo_larg(F_S, (unsigned char)*t);
        for (int y = 0; y < a; y++) for (int x = 0; x < w; x++) ponto(img, passo, x0 + x, y0 + y, retoques[i].fundo);
        for (int s = retoques[i].sombra < 16 ? 1 : 0; s >= 0; s--) {
            int x = (w - 2 * larg) / 2 + s;            /* tela de 512 colunas: letra com o dobro da largura */
            for (const char *t = retoques[i].t; *t; t++) {
                const Glifo *g = &glifos[fontes[F_S].g + (unsigned char)*t];
                for (int k = 0; k < g->n; k++) {
                    const Ret *r = &rets[g->r + k];
                    if (r->v < 2) continue;
                    for (int q = 0; q < r->h; q++) for (int j = 0; j < 2 * r->w; j++) {
                        const int px = x + 2 * r->x + j, py = r->y - 2 + s + q;
                        if (px >= 0 && px < w && py >= 0 && py < a)
                            ponto(img, passo, x0 + px, y0 + py, s ? retoques[i].sombra : r->v == 3 ? retoques[i].claro : retoques[i].medio);
                    }
                }
                x += 2 * g->w;
            }
        }
        mudou = 1;
    }
    if (!mudou) return h;
    uint32_t novo = 2166136261u;
    for (int i = 0; i < n; i++) { psx_mod_write_byte(dados + (uint32_t)i, img[i]); novo = fnv(novo, img[i]); }
    for (int i = 0; i < NRETOQUES; i++) if (retoques[i].h == h) retoques[i].novo = novo;
    return h;
}

static int imagem(CPUState *cpu) {
    const uint32_t r = cpu->gpr[4], p = cpu->gpr[5];
    const int x = psx_mod_read_half(r), y = psx_mod_read_half(r + 2);
    const int w = psx_mod_read_half(r + 4), a = psx_mod_read_half(r + 6), n = w * a * 2;
    static uint8_t img[1024 * 512 * 2];
    if (p < 0x80000000u || p + (uint32_t)n > 0x80200000u || n <= 0 || n > (int)sizeof img) return 0;
    if (n < 256 || (w == 24 && a == 128)) return 0;      /* filme e letras soltas não */
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) { img[i] = psx_mod_read_byte(p + (uint32_t)i); h = fnv(h, img[i]); }
    h = retoca(img, p, n, w * 2, h);
    int k = 0;
    for (int i = 0; i < nfolhas; i++) {
        const Folha *f = &folhas[i];
        if (f->x < x || f->y < y || f->x + f->w > x + w || f->y + f->a > y + a) folhas[k++] = *f;
    }
    if (k == 512) memmove(folhas, folhas + 1, sizeof *folhas * (size_t)--k);
    folhas[k] = (Folha){ x, y, w, a, h };
    nfolhas = k + 1;
    if (!pasta_img) return 0;
    char nome[600];
    snprintf(nome, sizeof nome, "%s/%08x_%d_%d_%d_%d.bin", pasta_img, h, x, y, w, a);
    FILE *f = fopen(nome, "wb");
    if (f) { fwrite(img, 1, (size_t)n, f); fclose(f); }
    return 0;
}

/* Imagem de onde sai o recorte (u, v) da página de textura. */
static const Folha *folha(int tp, int cores, int u, int v) {
    const int x = (tp & 15) * 64 + (cores == 0 ? u / 4 : cores == 1 ? u / 2 : u), y = (tp >> 4 & 1) * 256 + v;
    for (int i = nfolhas - 1; i >= 0; i--) {
        const Folha *f = &folhas[i];
        if (x >= f->x && x < f->x + f->w && y >= f->y && y < f->y + f->a) return f;
    }
    return NULL;
}

static int novo(uint32_t k) {
    for (int i = 0; i < nvistos; i++) if (vistos[i] == k) return 0;
    if (nvistos == 8192) return 0;
    vistos[nvistos++] = k;
    return 1;
}

/* Um recorte de imagem na tela. fu, fv = posição dentro da imagem de origem. */
typedef struct { int x, y, w, a, u, v, tp, pal; uint32_t modo, cor, fh; int fu, fv; } Peca;

static void origem(Peca *p) {
    const int cores = (int)(p->modo >> 24 & 3);
    const Folha *f = folha(p->tp, cores, p->u, p->v);
    p->fh = f ? f->h : 0;
    p->fu = p->u - (f ? (f->x - (p->tp & 15) * 64) * (cores ? 2 : 4) : 0);
    p->fv = p->v - (f ? f->y - (p->tp >> 4 & 1) * 256 : 0);
}

static uint32_t junta(uint32_t h, const Peca *p) {
    h = fnv(fnv(fnv(fnv(h, (uint8_t)p->w), (uint8_t)p->a), (uint8_t)p->fu), (uint8_t)p->fv);
    return fnv(fnv(fnv(fnv(h, (uint8_t)p->fh), (uint8_t)(p->fh >> 8)), (uint8_t)(p->fh >> 16)), (uint8_t)(p->fh >> 24));
}

static int rotulo(uint32_t h) {
    int a = 0, b = NROTULOS - 1;
    while (a <= b) {
        const int m = (a + b) / 2;
        if (rotulos[m].h == h) return m;
        if (rotulos[m].h < h) a = m + 1; else b = m - 1;
    }
    return -1;
}

/* Cor mais clara da paleta, no mesmo formato da cor dos textos; 0 = paleta vazia, recorte escondido. */
static uint32_t cor_da_paleta(const Peca *p) {
    int melhor = 0, algo = 0; uint32_t r = 0;
    if ((p->modo >> 24 & 3) > 1) return 0x808080;
    for (int i = 0; i < 16; i++) {
        const int c = gpu_vram_peek((p->pal & 15) * 16 + i, 0x1F0 + (p->pal >> 4));
        const int m[3] = { c & 31, c >> 5 & 31, c >> 10 & 31 }, s = m[0] * 3 + m[1] * 6 + m[2];
        algo |= c;
        if (s < melhor) continue;
        melhor = s; r = 0;
        for (int k = 0; k < 3; k++) { uint32_t v = (uint32_t)(m[k] * 4) * (p->cor >> 8 * k & 255) / 128; r |= (v > 255 ? 255 : v) << 8 * k; }
    }
    return algo ? r | 0x01000000u : 0;
}

/* Letra de 5 pontos de altura para a ficha das substituições, onde as linhas ficam a 6 pontos uma da outra. */
static void escreve_miudo(const char *t, int x, int y, uint32_t cor) {
    static const uint8_t letra[27][6] = {       /* largura e cinco linhas, um bit por ponto */
        {4,6,9,15,9,9}, {4,14,9,14,9,14}, {4,7,8,8,8,7}, {4,14,9,9,9,14}, {4,15,8,14,8,15}, {4,15,8,14,8,8}, {4,7,8,11,9,7}, {4,9,9,15,9,9}, {1,1,1,1,1,1},
        {4,1,1,1,9,6}, {4,9,10,12,10,9}, {4,8,8,8,8,15}, {5,17,27,21,17,17}, {4,9,13,11,9,9}, {4,6,9,9,9,6}, {4,14,9,14,8,8}, {4,6,9,9,10,5}, {4,14,9,14,10,9},
        {4,7,8,6,1,14}, {5,31,4,4,4,4}, {4,9,9,9,9,6}, {5,17,17,10,10,4}, {5,17,17,21,27,17}, {4,9,9,6,9,9}, {5,17,10,4,4,4}, {4,15,1,6,8,15}, {1,0,0,0,0,1} };
    for (; *t; t++) {
        if (*t == ' ') { x += 3; continue; }
        const uint8_t *g = letra[*t == '.' ? 26 : (*t - 'A') % 26];
        for (int i = 0; i < 5; i++)
            for (int j = 0; j < g[0]; j++) {
                int n = 0;
                while (j + n < g[0] && g[1 + i] >> (g[0] - 1 - j - n) & 1) n++;
                if (n) { retangulo(x + j, y + i, n, 1, tom(cor, 3)); j += n; }
            }
        x += g[0] + 1;
    }
}

static void desenha_rotulo(int m, int x0, int y0, int x1, int y1, uint32_t cor) {
    static const int cand[] = { F_B, F_BC, F_N, F_C, F_S };
    Linha l[3];
    const char *t = (const char *)textos + rotulos[m].o;
    const int larg = rotulos[m].larg, al = rotulos[m].al, duas = strchr(t, '\n') != NULL;
    const int ox = (int16_t)psx_mod_read_half(0x800649C0u), oy = (int16_t)psx_mod_read_half(0x800649C2u);
    int f = F_S, passou = 0, resta = 1 << 20, nl = 1;
    if (!*t) return;
    if (*t == '~') { escreve_miudo(t + 1, x0 + ox, (y0 + y1 - 5) / 2 + oy, cor & 0xFFFFFF); return; }
    for (int i = y1 - y0 >= 18 && !duas ? 0 : 2; i < 5; i++) {
        int w = 0;
        f = cand[i]; nl = quebra(t, f, 1000, 3, 8, l, 2, &passou);
        for (int k = 0; k < nl; k++) if (l[k].larg > w) w = l[k].larg;
        if (w <= larg) break;
    }
    cor &= 0xFFFFFF;
    int y = (y0 + y1 - nl * fontes[f].alt) / 2 + oy;
    for (int k = 0; k < nl; k++, y += fontes[f].alt) {
        const int w = l[k].larg;
        int x = rotulos[m].dx + (al == 0 ? x0 : al == 1 ? (x0 + x1 - w) / 2 : x1 - w);
        if (x0 < 240 && x1 <= 256 && x + w > 244) x = 244 - w;      /* o português é mais comprido: não sai da tela */
        if (y0 < -180) {                /* título na faixa clara do alto: contorno escuro para dar leitura */
            static const signed char lado[8][2] = { {-1,0}, {1,0}, {0,-1}, {0,1}, {-1,-1}, {1,-1}, {-1,1}, {1,1} };
            for (int i = 0; i < 8; i++) { uint32_t preto = 0; int tudo = 1 << 20; escreve(&l[k], f, x + ox + lado[i][0], y + lado[i][1], 3, 8, &preto, &tudo); }
        }
        escreve(&l[k], f, x + ox, y, 3, 8, &cor, &resta);
    }
}

/* O mesmo comando que o jogo monta para um recorte (0x8003E8BC). */
static void desenha_peca(const Peca *p) {
    if (ncmd + 6 > (int)(sizeof cmd / sizeof *cmd)) return;
    const uint32_t t = p->modo;
    const int x = p->x + psx_mod_read_half(0x800649C0u), y = p->y + psx_mod_read_half(0x800649C2u);
    cmd[ncmd++] = 0xE1000200u | (t >> 17 & 0x180) | (t >> 23 & 0x60) | (uint32_t)(p->tp & 31);
    cmd[ncmd++] = 0x64000000u | (t >> 5 & 0x02000000u) | (t << 18 & 0x01000000u) | p->cor;
    cmd[ncmd++] = (uint32_t)(y & 0xFFFF) << 16 | (uint32_t)(x & 0xFFFF);
    cmd[ncmd++] = (uint32_t)(0x7C00 + (p->pal >> 4) * 64 + (p->pal & 15)) << 16 | (uint32_t)p->v << 8 | (uint32_t)p->u;
    cmd[ncmd++] = (uint32_t)p->a << 16 | (uint32_t)p->w;
    cmd[ncmd++] = 0;                    /* completa 6 palavras: envia() corta a lista de 240 em 240 */
}

/* Troca os trechos conhecidos por texto e redesenha o resto. Devolve 1 se trocou algum. */
static int troca_pecas(const Peca *p, int n, uint32_t ot, int pri) {
    static int fim[200], qual[200];
    int achou = 0;
    for (int i = 0; i < n; ) {
        uint32_t h = 2166136261u;
        fim[i] = i + 1; qual[i] = -1;
        for (int j = i; j < n; j++) {
            h = junta(h, &p[j]);
            const int m = rotulo(h);
            if (m >= 0) { fim[i] = j + 1; qual[i] = m; achou = 1; }
        }
        if (n == 1) {                   /* o mesmo recorte pode valer outra coisa em outra coluna da tela */
            const int m = rotulo(fnv(fnv(h, (uint8_t)p->x), (uint8_t)(p->x >> 8)));
            if (m >= 0) { qual[0] = m; achou = 1; }
        }
        i = fim[i];
    }
    if (!achou) return 0;
    ncmd = 0;
    for (int i = n - 1; i >= 0; i--) {   /* no jogo o primeiro recorte fica por cima */
        int dono = 0;
        while (fim[dono] <= i) dono = fim[dono];
        if (qual[dono] < 0) desenha_peca(&p[i]);
    }
    for (int i = 0; i < n; i = fim[i]) if (qual[i] >= 0) {
        int x0 = 9999, y0 = 9999, x1 = -9999, y1 = -9999;
        for (int j = i; j < fim[i]; j++) {
            if (p[j].x < x0) x0 = p[j].x;
            if (p[j].y < y0) y0 = p[j].y;
            if (p[j].x + p[j].w > x1) x1 = p[j].x + p[j].w;
            if (p[j].y + p[j].a > y1) y1 = p[j].y + p[j].a;
        }
        desenha_rotulo(qual[i], x0, y0, x1, y1, cor_da_paleta(&p[i]));
    }
    if (ncmd) envia(ot, pri);
    return 1;
}

static void anota_pecas(const char *tipo, const Peca *p, int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) h = junta(h, &p[i]);
    if (!n || !novo(h)) return;
    fprintf(diario, "%s %08x x%d y%d cores%d cor%06x n%d", tipo, h, p->x, p->y, (int)(p->modo >> 24 & 3), p->cor, n);
    for (int i = 0; i < n; i++) fprintf(diario, " %08x,%d,%d,%d,%d,%d,%d", p[i].fh, p[i].w, p[i].a, p[i].fu, p[i].fv, p[i].x, p[i].y);
    fputc('\n', diario); fflush(diario);
}

/* Letreiro montado com recortes de 10 bytes: {larg, alt, u, v, x, y, fim, paleta}; fim = FF no último, 08 separa.
 * a0 = {prioridade, modo +4, recortes +8, x +C, y +E, escala e giro +14, página +1C, paleta +1D, cor +1E}. */
static int letreiro(CPUState *cpu) {
    static Peca p[200];
    const uint32_t s = cpu->gpr[4], ini = psx_mod_read_word(s + 8);
    if (!arena || ini < 0x80000000u || ini > 0x80200000u) return 0;
    if (psx_mod_read_word(s + 20) != 0x10001000u || psx_mod_read_word(s + 24)) return 0;
    const uint32_t modo = psx_mod_read_word(s + 4);
    if (modo >> 31) return 0;
    const int pal = psx_mod_read_byte(s + 29);
    int n = 0;
    for (uint32_t r = ini; n < 200; r += 10) {
        const int fim = psx_mod_read_byte(r + 8);
        if (fim != 8) {
            Peca *q = &p[n];
            q->w = psx_mod_read_byte(r); q->a = psx_mod_read_byte(r + 1);
            q->u = psx_mod_read_byte(r + 2); q->v = psx_mod_read_byte(r + 3);
            q->x = (int16_t)(psx_mod_read_half(r + 4) + psx_mod_read_half(s + 12));
            q->y = (int16_t)(psx_mod_read_half(r + 6) + psx_mod_read_half(s + 14));
            q->tp = psx_mod_read_byte(s + 28); q->pal = pal ? pal : psx_mod_read_byte(r + 9);
            q->cor = psx_mod_read_byte(s + 30) | (uint32_t)psx_mod_read_byte(s + 31) << 8 | (uint32_t)psx_mod_read_byte(s + 32) << 16;
            q->modo = modo;
            if (cor_da_paleta(q)) { origem(q); n++; }
        }
        if (fim == 0xFF) break;
    }
    if (diario) anota_pecas("RECORTE", p, n);
    return troca_pecas(p, n, psx_mod_read_word(0x1F8000A0u), psx_mod_read_half(s));
}

/* Recorte solto. a0 = {modo, x +4, y +6, larg +8, alt +A, página +C, u +E, v +F, paleta +10 +12, cor +14}. */
static int recorte(CPUState *cpu) {
    const uint32_t s = cpu->gpr[4];
    Peca p;
    p.modo = psx_mod_read_word(s);
    p.w = psx_mod_read_half(s + 8); p.a = psx_mod_read_half(s + 10);
    if (!arena || p.modo >> 31 || !p.w || !p.a) return 0;
    p.x = (int16_t)psx_mod_read_half(s + 4); p.y = (int16_t)psx_mod_read_half(s + 6);
    p.tp = psx_mod_read_half(s + 12); p.u = psx_mod_read_byte(s + 14); p.v = psx_mod_read_byte(s + 15);
    p.pal = (psx_mod_read_half(s + 16) >> 4 & 15) | (psx_mod_read_half(s + 18) - 0x1F0) << 4;
    p.cor = psx_mod_read_byte(s + 20) | (uint32_t)psx_mod_read_byte(s + 21) << 8 | (uint32_t)psx_mod_read_byte(s + 22) << 16;
    origem(&p);
    if (diario) anota_pecas("SOLTO", &p, 1);
    return troca_pecas(&p, 1, cpu->gpr[5], (int)(cpu->gpr[6] & 0xFFFF));
}

/* Nomes de jogadores e times que o disco guarda em japonês. Ficam em tabelas na RAM: a cada quadro, o que
 * for reconhecido pelo hash vira o nome em letras latinas, antes que as telas e a partida o copiem.
 * Assim vale também depois de trocar o banco de times ou de abrir um arquivo de opções antigo. */
#define PASSO_NOME 12u
static uint32_t nomes_ram;

static int nome_latino(uint32_t p, int max) {
    uint32_t h = 2166136261u;
    int n = 0, alto = 0;
    for (; n < max; n++) {
        const uint8_t c = psx_mod_read_byte(p + (uint32_t)n);
        if (!c) break;
        alto |= c & 0x80;
        h = fnv(h, c);
    }
    if (!alto) return -1;
    int a = 0, b = NNOMES - 1;
    while (a <= b) {
        const int m = (a + b) / 2;
        if (nomes[m].h == h) return m;
        if (nomes[m].h < h) a = m + 1; else b = m - 1;
    }
    return -1;
}

static void troca_jogadores(uint32_t p, int n) {
    for (; n--; p += 10) {
        if (!((psx_mod_read_byte(p) | psx_mod_read_byte(p + 1) | psx_mod_read_byte(p + 2)) & 0x80)) continue;
        const int k = nome_latino(p, 10);
        if (k < 0) continue;
        for (uint32_t i = 0; i < 10; i++) psx_mod_write_byte(p + i, i < 8 ? (uint8_t)nomes[k].n[i] : 0);
    }
}

/* "vaga livre" nas listas do editor: um texto fixo do executável e 48 do SELECTC */
static void troca_vagas(void) {
    for (uint32_t i = 0; i <= 48; i++) {
        const uint32_t p = i < 48 ? 0x8010EA88u + 16 * i : 0x80050B34u;
        if (psx_mod_read_word(p) != 0x6F93A296u || psx_mod_read_half(p + 4) != 0x5E98u) {
            const int k = i < 48 ? nome_latino(p, 16) : -1;     /* reservas da convocação do Japão */
            if (k >= 0) for (uint32_t j = 0; j < 10; j++) psx_mod_write_byte(p + j, j < 8 ? (uint8_t)nomes[k].n[j] : 0);
            continue;
        }
        psx_mod_write_word(p, 0x495A4156u);         /* VAZI */
        psx_mod_write_half(p + 4, 0x004Fu);         /* O */
    }
    /* a lista de onde saem esses reservas (SELECT): 15 nomes de 10 letras */
    if (psx_mod_read_word(0x800C4FA4u) == 0x7A927393u)
        for (uint32_t i = 0; i < 15; i++) {
            const uint32_t p = 0x800C4FA4u + 10 * i;
            const int k = nome_latino(p, 10);
            if (k >= 0) for (uint32_t j = 0; j < 10; j++) psx_mod_write_byte(p + j, j < 8 ? (uint8_t)nomes[k].n[j] : 0);
        }
    /* pé que chuta, na ficha da convocação: três textos fixos de 8 letras */
    static const uint32_t pe[3][3] = { { 0xBC97u, 0x800CB760u, 0x6F626D41u }, { 0xB68Du, 0x800CB768u, 0x2E717345u }, { 0x4589u, 0x800CB770u, 0x2E726944u } };
    for (int i = 0; i < 3; i++) {
        const uint32_t v = psx_mod_read_word(pe[i][1]);
        if (psx_mod_read_word(pe[i][1] + 4) || (v & 0xFFFF0000u) != 0xAB910000u) continue;
        if ((v & 0xFFFFu) != pe[i][0]) continue;
        psx_mod_write_word(pe[i][1], pe[i][2]);
        if (!i) psx_mod_write_byte(pe[i][1] + 4, 's');     /* Ambos */
    }
}

static void troca_nomes(void) {
    /* tabelas de ponteiros com o nome curto dos times, uma por tela (SELECT3, SELECTC, REPLAYS, SELFORM, RESULT) */
    static const struct { uint32_t base, tab; int n; } telas[] = {
        { 0x800CB000u, 0x13B88u, 130 }, { 0x800FC000u, 0x12868u, 129 }, { 0x8014A000u, 0xE1B8u, 129 },
        { 0x8014A000u, 0x13BC4u, 95 }, { 0x80149800u, 0x4164u, 95 } };
    if (!arena) return;
    if (!nomes_ram) {
        nomes_ram = psx_mod_alloc_guest_memory(NNOMES * PASSO_NOME, 16);
        if (!nomes_ram) return;
        for (uint32_t i = 0; i < NNOMES; i++)
            for (uint32_t j = 0; j < PASSO_NOME; j++) psx_mod_write_byte(nomes_ram + i * PASSO_NOME + j, j < 11 ? (uint8_t)nomes[i].n[j] : 0);
    }
    troca_vagas();
    troca_jogadores(0x80055FF8u, 63 * 23);
    troca_jogadores(0x80080340u, 462);
    for (size_t t = 0; t < sizeof telas / sizeof *telas; t++)
        for (int i = 0; i < telas[t].n; i++) {
            const uint32_t onde = telas[t].base + telas[t].tab + 4u * (uint32_t)i, p = psx_mod_read_word(onde);
            if (p < telas[t].base || p >= telas[t].base + 0x18000u) continue;
            const int k = nome_latino(p, 32);
            if (k >= 0) psx_mod_write_word(onde, nomes_ram + (uint32_t)k * PASSO_NOME);
        }
}

static void limpa(void) {
    memset(cache, 0, sizeof cache); ncache = 0;
    arena = pos = nomes_ram = 0;
    nfolhas = 0;
}

static void ativa(void) {
    limpa();
    const char *d = getenv("WE_PTBR_LOG");
    pasta_img = getenv("WE_PTBR_IMG");
    if (d && !diario) diario = fopen(d, "w");
    arena = psx_mod_alloc_gpu_dma_memory(ARENA, 16);
    if (!arena) fprintf(stderr, "ptbr: sem memoria para o texto, o jogo fica em japones\n");
    if (diario) { fprintf(diario, "arena %08x\n", arena); fflush(diario); }
}

PSX_MOD_CONSTRUCTOR(traducao_ptbr) {
    static const uint32_t lista_a[] = { 0x27BDFFA0u, 0xAFB20040u, 0x00809021u, 0xAFB5004Cu };
    static const uint32_t lista_b[] = { 0x27BDFF90u, 0xAFB5005Cu, 0x0080A821u, 0x3C081F80u };
    static const uint32_t lista_c[] = { 0x27BDFFB8u, 0xAFB40030u, 0x0080A021u, 0xAFBF0044u };
    static const uint32_t lista_d[] = { 0x27BDFFD0u, 0xAFB10014u, 0x00808821u, 0xAFB20018u };
    psx_mod_register_activation_plugin(PLUGIN, ativa);
    psx_mod_register_session_reset_plugin(PLUGIN, limpa);
    psx_mod_register_vblank_plugin(PLUGIN, troca_nomes);
    psx_mod_register_function_override(PLUGIN ":livre", 0x800324B4u, texto, NULL, 0, 600);
    psx_mod_register_function_override(PLUGIN ":fonte", 0x80031BA4u, texto, NULL, 0, 600);
    psx_mod_register_function_override(PLUGIN ":livre3", 0x800D7348u, texto_lista, lista_a, 4, 600);
    psx_mod_register_function_override(PLUGIN ":fonte3", 0x800D6B54u, texto_lista, lista_b, 4, 600);
    psx_mod_register_function_override(PLUGIN ":imagem", 0x80039264u, imagem, NULL, 0, 600);
    psx_mod_register_function_override(PLUGIN ":letreiro", 0x8008D944u, letreiro, lista_d, 4, 600);
    psx_mod_register_function_override(PLUGIN ":recorte", 0x8003E8BCu, recorte, NULL, 0, 600);
    psx_mod_register_function_override(PLUGIN ":recorte2", 0x8003E32Cu, recorte, NULL, 0, 600);
    psx_mod_register_function_override(PLUGIN ":editor", 0x8010AA0Cu, texto_editor, lista_c, 4, 600);
}
