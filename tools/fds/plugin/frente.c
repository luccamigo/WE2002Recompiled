/* Frente a frente: a escolha dos dois times (país, liga e time, um lado de cada vez) e o elenco com a ficha de cada
 * jogador. As telas do projeto abrem as duas com as ações "selecao" e "elencos"; o resto dos menus é de menus.c.
 *
 * Dados: [clube] pais, liga, curto, ata, mei, def e jogador = camisa, posição, nome, idade, altura, pé, nível (na ordem
 * das vagas do jogo); [notas] grupo = nome, quantas ; nota = nome ; sem = as que ainda não mudam nada no jogo.
 * Os times que o projeto não usa aparecem como seleções, com o nome e os jogadores que estão na memória. */
#include "fds.h"
#include "tela.h"
#include "taticas.h"
#include "motor_jogo.h"
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

enum { FECHADA, ESCOLHA, LISTA, ELENCO, ESCALA, TATICA };
#define TINTA 0x15181CFFu
#define PAPEL 0xE9EBE6FFu
#define BRANCO 0xFFFFFFFFu
#define FIO 0xD3D6CFFFu
#define CINZA 0x5F656CFFu
#define FRACO 0xA3A89FFFu
#define OURO 0xFFD23FFFu

static int T, volta_t, sujo, lado, linha_, ani, no_menu_; static char apos[64];
static struct { int pais, liga, i; } S[2];
static struct { int sel, topo; } L;
static int el_t[2], el_l, el_s, el_topo, el_pag;
static volatile uint32_t apertou, segura; static int repete;

/* ---- países, ligas e times ---- */
typedef struct { char pais[24], liga[24]; int16_t t[95]; int n; } Liga;
static Liga ligas[32]; static int nl; static const char *paises[32]; static int np;
static const char *nome_(int t) {
    static char b[8][64]; static int k; const FdsClube *c = fds_clube(t);
    if (c->curto) return c->curto;
    fds_nome_time(t, b[k = (k + 1) & 7], 64); return b[k];
}
static int ordem(const void *a, const void *b) {        /* alfabética, sem ligar para acento */
    char x[2][64];
    for (int k = 0; k < 2; k++) {
        const uint8_t *s = (const uint8_t *)nome_(*(const int16_t *)(k ? b : a)); int n = 0;
        static const char base[] = "aaaaaaaceeeeiiiidnooooo/ouuuuypsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
        for (; *s && n < 62; s++) x[k][n++] = *s == 0xC3 && s[1] ? base[*++s & 63] : *s >= 'A' && *s <= 'Z' ? (char)(*s + 32) : (char)*s;
        x[k][n] = 0;
    }
    return strcmp(x[0], x[1]);
}
static void poe(const char *pais, const char *liga, int t) {
    int k = 0;
    while (k < nl && (strcmp(ligas[k].pais, pais) || strcmp(ligas[k].liga, liga))) k++;
    if (k == nl) { if (nl == 32) return; memset(&ligas[nl], 0, sizeof *ligas); snprintf(ligas[nl].pais, 24, "%s", pais); snprintf(ligas[nl++].liga, 24, "%s", liga); }
    ligas[k].t[ligas[k].n++] = (int16_t)t;
}
static int por_nome(const void *a, const void *b) { const Liga *x = a, *y = b; int c = strcmp(x->pais, y->pais); return c ? c : strcmp(x->liga, y->liga); }
static void junta(void) {
    char n[64]; nl = np = 0;
    for (int t = 0; t < 95; t++) { const FdsClube *c = fds_clube(t); if (c->sec && c->vaga == t && c->pais) poe(c->pais, c->liga, t); }
    qsort(ligas, (size_t)nl, sizeof *ligas, por_nome);
    for (int t = 0; t < 63; t++) if (!fds_nome_clube(t) && fds_nome_time(t, n, sizeof n)) poe("Sele\xC3\xA7\xC3\xB5" "es", "Sele\xC3\xA7\xC3\xB5" "es do jogo", t);
    for (int k = 0; k < nl; k++) { qsort(ligas[k].t, (size_t)ligas[k].n, sizeof(int16_t), ordem); if (!k || strcmp(ligas[k].pais, ligas[k - 1].pais)) paises[np++] = ligas[k].pais; }
}
static int acha_liga(int pais, int n) { for (int k = 0; k < nl; k++) if (!strcmp(ligas[k].pais, paises[pais]) && !n--) return k; return -1; }
static int quantas(int pais) { int n = 0; while (acha_liga(pais, n) >= 0) n++; return n; }
static Liga *liga_de(int l) { int k = acha_liga(S[l].pais, S[l].liga); return &ligas[k < 0 ? 0 : k]; }
static int time_de(int l) { Liga *g = liga_de(l); return g->n ? g->t[S[l].i % g->n] : 0; }
static void acha_time(int l, int t) {
    for (int p = 0; p < np; p++) for (int n = 0, k; (k = acha_liga(p, n)) >= 0; n++) for (int i = 0; i < ligas[k].n; i++) if (ligas[k].t[i] == t) { S[l].pais = p; S[l].liga = n; S[l].i = i; return; }
}

/* ---- notas ---- */
static struct { const char *nome; int n; } grupo[12]; static int ng;
static const char *rotulo[N_TOTAL]; static uint8_t sem_[N_TOTAL]; static int nr;
static void carrega(void) {
    const FdsSec *s = fds_acha("notas", 0); ng = nr = 0; memset(sem_, 0, sizeof sem_);
    for (int k = 0; s && k < s->n; k++) {
        char *v = s->par[k].valor, *c;
        if (!strcmp(s->par[k].chave, "grupo") && ng < 12 && (c = strrchr(v, ',')) != NULL) { static char g[12][32]; snprintf(g[ng], 32, "%.*s", (int)(c - v), v); grupo[ng].nome = g[ng]; grupo[ng++].n = atoi(c + 1); }
        else if (!strcmp(s->par[k].chave, "nota") && nr < N_TOTAL) rotulo[nr++] = v;
        else if (!strcmp(s->par[k].chave, "sem")) { int x[N_TOTAL], n = fds_lista(v, x, N_TOTAL); for (int i = 0; i < n; i++) if (x[i] >= 0 && x[i] < N_TOTAL) sem_[x[i]] = 1; }
    }
    if (nr != N_TOTAL) nr = 0;
    if (T) { junta(); if (!nl) T = FECHADA; sujo = 1; }
}

/* ---- desenho ---- */
static char *q_(void) { static char b[16][160]; static int i; return b[i = (i + 1) & 15]; }
static const char *f_(const char *f, ...) { char *b = q_(); va_list a; va_start(a, f); vsnprintf(b, 160, f, a); va_end(a); return b; }
static const char *cabe(int f, float t, const char *s, float w) {
    char *b; size_t n;
    if (tela_largura(f, t, s) <= w) return s;
    b = q_(); snprintf(b, 150, "%s", s); n = strlen(b);
    while (n) { do n--; while (n && (b[n] & 0xC0) == 0x80); while (n && b[n - 1] == ' ') n--; strcpy(b + n, "\xE2\x80\xA6"); if (tela_largura(f, t, b) <= w) break; }
    return b;
}
static void te(int f, float t, float x, float y, Cor c, const char *s) { tela_texto(f, t, x, y, c, s); }
static void td(int f, float t, float x, float y, Cor c, const char *s) { tela_texto(f, t, x - tela_largura(f, t, s), y, c, s); }
static void tc(int f, float t, float x, float y, Cor c, const char *s) { tela_texto(f, t, x - tela_largura(f, t, s) / 2, y, c, s); }
static void cx(float x, float y, float w, float h, Cor c) { tela_ret(x, y, w, h, c, c, 0, 0, 0); }
static void tri(float x, float y, float l, int d, Cor c) {      /* 0 cima, 1 direita, 2 baixo, 3 esquerda */
    int n = 10; for (int i = 0; i < n; i++) { float a = l / (float)n, p = l * (float)(i + 1) / (float)n; if (d & 1) cx(x + (d == 1 ? l - (float)(i + 1) * a : (float)i * a), y + (l - p) / 2, a + .3f, p, c); else cx(x + (l - p) / 2, y + (d ? l - (float)(i + 1) * a : (float)i * a), p, a + .3f, c); }
}
static void estrela(float x, float y, float l, Cor c) {
    float px[10], py[10];
    for (int i = 0; i < 10; i++) { float r = l / 2 * (i & 1 ? .42f : 1), a = 3.14159265f * ((float)i / 5 - .5f); px[i] = x + l / 2 + r * cosf(a); py[i] = y + l / 2 + r * sinf(a); }
    for (float yy = y + .4f; yy < y + l; yy += .8f) {
        float v[10]; int n = 0;
        for (int i = 0; i < 10; i++) { int j = (i + 1) % 10; if ((py[i] <= yy) != (py[j] <= yy)) v[n++] = px[i] + (yy - py[i]) * (px[j] - px[i]) / (py[j] - py[i]); }
        for (int i = 1; i < n; i++) for (int k = i; k && v[k] < v[k - 1]; k--) { float t = v[k]; v[k] = v[k - 1]; v[k - 1] = t; }
        for (int i = 0; i + 1 < n; i += 2) cx(v[i], yy - .4f, v[i + 1] - v[i], .9f, c);
    }
}
static float botao_(float x, float y, char b) {
    switch (b) {
    case 'O': tela_ret(x, y + 3, 20, 20, 0, 0, 10, 3, 0xFF7A8AFF); return 20;
    case 'X': for (int i = 0; i < 28; i++) { const float a = (float)i * .5f; cx(x + 3 + a, y + 6 + a, 3, 2.4f, 0x8FB6FFFF); cx(x + 16.5f - a, y + 6 + a, 3, 2.4f, 0x8FB6FFFF); } return 20;
    case 'Q': tela_ret(x + 1, y + 4, 18, 18, 0, 0, 2, 3, 0xF29BE0FF); return 20;
    case 'T': tri(x + 1, y + 4, 18, 0, 0x5FE0B5FF); return 20;
    case 'L': tela_ret(x, y + 2, 60, 22, 0x343A42FF, 0x343A42FF, 6, 0, 0); tc(1, 16, x + 30, y + 5, BRANCO, "L1 R1"); return 60;
    case 'V': tri(x, y + 1, 10, 0, BRANCO); tri(x, y + 15, 10, 2, BRANCO); return 10;
    case 'H': tri(x, y + 7, 12, 3, BRANCO); tri(x + 16, y + 7, 12, 1, BRANCO); return 28;
    default: return 0;
    }
}
static void dicas(const char *s) {
    float x = 48; cx(-4000, 668, 9280, 3000, TINTA);
    while (s && *s) { const char *f = strchr(s, '|'); char b[64]; snprintf(b, sizeof b, "%.*s", f ? (int)(f - s) : (int)strlen(s), s); x += botao_(x, 681, b[0]) + 9; te(0, 20, x, 683, BRANCO, b + 2); x += tela_largura(0, 20, b + 2) + 30; s = f ? f + 1 : NULL; }
}
static int luz(Cor c) { return (int)((c >> 24) * 3 + (c >> 16 & 255) * 6 + (c >> 8 & 255)) / 10; }
static Cor escurece(Cor c, float k) { return (Cor)((float)(c >> 24) * k) << 24 | (Cor)((float)(c >> 16 & 255) * k) << 16 | (Cor)((float)(c >> 8 & 255) * k) << 8 | 255; }
static int longe(Cor a, Cor b) { return abs((int)(a >> 24) - (int)(b >> 24)) + abs((int)(a >> 16 & 255) - (int)(b >> 16 & 255)) + abs((int)(a >> 8 & 255) - (int)(b >> 8 & 255)); }
/* cor de fundo de cada lado: a do clube, desde que letra branca apareça em cima; o visitante não repete a do mandante */
static Cor cor_time(int t, Cor evita) {
    const FdsClube *c = fds_clube(t); Cor a = c->cor1, b = c->cor2;
    if (!c->sec) { static const Cor s[6] = { 0x1F4E79FF, 0x2E6B4AFF, 0x7A2E2EFF, 0x5A4A1FFF, 0x4A3472FF, 0x2B5F66FF }; a = s[t % 6]; b = s[(t + 1) % 6]; }
    if (luz(a) > 150 && luz(b) < luz(a)) { Cor x = a; a = b; b = x; }
    if ((a >> 24) > 200 && luz(a) < 100) a = escurece(a, 200.f / (float)(a >> 24));
    if (evita && longe(a, evita) < 120) a = luz(b) <= 150 && longe(b, evita) >= 120 ? b : luz(a) > 60 ? escurece(a, .5f) : 0x3A414AFF;
    if (luz(a) > 150) a = escurece(a, 140.f / (float)luz(a));
    return luz(a) < 16 ? 0x1B1B1DFF : a;
}
static void escudo(int t, float x, float y, float l) {
    const FdsClube *c = fds_clube(t); int w = 1, h = 1; float e; Cor a = c->cor1, b = c->cor2; const char *s = c->sigla; char n[8];
    if (c->img >= 0 && tela_imagem_tam(c->img, &w, &h) && w && h) { e = l / (float)(w > h ? w : h); tela_img(c->img, x + (l - (float)w * e) / 2, y + (l - (float)h * e) / 2, (float)w * e, (float)h * e, 0xFFFFFFFFu, 0); return; }
    if (!c->sec) { int k = 0; const char *p = nome_(t); while (k < 3 && p[k] && !(p[k] & 0x80)) { n[k] = p[k] >= 'a' && p[k] <= 'z' ? (char)(p[k] - 32) : p[k]; k++; } n[k] = 0; s = n; a = 0xF4F5F1FF; b = cor_time(t, 0); }
    tela_ret(x + l * .06f, y, l * .88f, l, a, a, l * .3f, l * .06f, b);
    if (l >= 26) tc(1, l * .32f, x + l / 2, y + l * .33f, luz(a) > 140 ? TINTA : BRANCO, s);
}
static void meia(int l, float x) {      /* um lado da escolha */
    const int t = time_de(l), ativo = lado == l && T == ESCOLHA; const FdsClube *c = fds_clube(t); Liga *g = liga_de(l);
    const Cor fundo = cor_time(t, l ? cor_time(time_de(0), 0) : 0); const float m = x + 320; const char *v[3]; int modo = 0, *pm = fds_menus_variavel("modo");
    static const char *const r[3] = { "Pa\xC3\xADs", "Liga", "Time" };
    if (pm) modo = *pm;
    cx(l ? x : -4000, -4000, l ? 9280 : 4000 + x + 640, 9000, fundo);
    for (float y = 0; y < 668; y += 2) cx(x + 40 + y * .62f, y, 200 - y * .02f, 2, l ? 0xFFFFFF12 : 0xFFFFFF16);
    cx(l ? x : -4000, 386, l ? 9280 : 4000 + x + 640, 282, 0x00000052);
    te(1, 21, x + 48, 32, BRANCO, l ? "Fora" : "Casa"); td(0, 21, x + 592, 32, BRANCO, modo == 3 ? l ? "Jogador 2" : "Jogador 1" : modo == 1 || l != (modo == 2) ? "Computador" : "Voc\xC3\xAA");
    escudo(t, m - 107, 62, 214);
    { float tam = 46; while (tam > 26 && tela_largura(1, tam, nome_(t)) > 500) tam -= 2; tc(1, tam, m, 290 + (46 - tam) / 2, BRANCO, nome_(t)); }
    if (c->forca) {
        const int n = nr ? 1 + (c->forca >= 65) + (c->forca >= 68) + (c->forca >= 71) + (c->forca >= 74) : 1 + (c->forca >= 74) + (c->forca >= 79) + (c->forca >= 84) + (c->forca >= 88), z[3] = { c->ata, c->mei, c->def }; static const char *const d[3] = { "Ataque", "Meio", "Defesa" };
        for (int i = 0; i < 5; i++) estrela(m - 72 + (float)i * 30, 347, 24, i < n ? OURO : 0xFFFFFF30);
        for (int i = 0; i < 3; i++) { tc(1, 38, m - 106 + (float)i * 106, 394, BRANCO, f_("%d", z[i])); tc(0, 18, m - 106 + (float)i * 106, 434, 0xFFFFFFCC, d[i]); }
    } else tc(0, 20, m, 410, 0xFFFFFFCC, "Time original do jogo");
    v[0] = np ? paises[S[l].pais] : ""; v[1] = g->liga; v[2] = nome_(t);
    for (int i = 0; i < 3; i++) {
        const float y = 480 + (float)i * 58; const int foco = lado == l && linha_ == i; const Cor k = foco ? TINTA : BRANCO, seta = 0xA8A8A8FF;
        cx(x + 48, y, 544, 52, foco ? ativo ? BRANCO : 0xFFFFFFE0 : 0x00000059);
        te(0, 18, x + 66, y + 17, foco ? CINZA : 0xFFFFFFB0, r[i]); tc(1, 26, m, y + 12, k, cabe(1, 26, v[i], 330));
        tri(x + 126, y + 18, 16, 3, foco ? k : seta); tri(x + 498, y + 18, 16, 1, foco ? k : seta);
    }
}
static void d_lista(void) {
    Liga *g = liga_de(lado); const float x = lado ? 0 : 640; int nl_ = (g->n + 1) / 2;
    if (L.sel / 2 < L.topo) L.topo = L.sel / 2;
    if (L.sel / 2 >= L.topo + 10) L.topo = L.sel / 2 - 9;
    cx(lado ? -4000 : 640, -4000, lado ? 4640 : 9280, 9000, PAPEL);
    te(1, 38, x + 40, 28, TINTA, g->liga); td(0, 21, x + 600, 42, CINZA, f_("%d times", g->n));
    for (int i = L.topo * 2; i < g->n && i < L.topo * 2 + 20; i++) {
        const float a = x + 40 + (float)(i & 1) * 290, y = 84 + (float)(i / 2 - L.topo) * 56; const int t = g->t[i], s = i == L.sel; const FdsClube *c = fds_clube(t);
        if (s) cx(a, y, 270, 54, TINTA); else cx(a, y + 54, 270, 1, FIO);
        escudo(t, a + 10, y + 8, 38); te(1, 22, a + 60, y + 16, s ? BRANCO : TINTA, cabe(1, 22, nome_(t), c->forca ? 160 : 200)); if (c->forca) td(1, 22, a + 260, y + 16, s ? BRANCO : TINTA, f_("%d", c->forca));
    }
    if (nl_ > 10) { cx(x + 614, 84, 5, 560, FIO); cx(x + 614, 84 + 560.f * (float)L.topo / (float)nl_, 5, 5600.f / (float)nl_, CINZA); }
}

/* ---- elenco e ficha ---- */
static const char *linha_jog(int t, int i) {    /* a linha do pacote; no time original do jogo, só o nome */
    const FdsClube *c = fds_clube(t);
    if (c->sec) { for (int k = 0; k < c->sec->n; k++) if (!strcmp(c->sec->par[k].chave, "jogador") && !i--) return c->sec->par[k].valor; return NULL; }
    if (i >= 23 || t < 0 || t > 94) return NULL;
    { char *b = q_(); int n = snprintf(b, 16, "-\t\t"); for (int k = 0; k < 10; k++) { int x = r8(0x80055FF8u + (uint32_t)(t * 23 + i) * 10 + (uint32_t)k); if (!x) break; b[n++] = x < 32 || x > 126 ? ' ' : (char)x; } b[n] = 0; return b; }
}
static const char *campo(const char *s, int n) { char *b = q_(); size_t k; while (n-- && s) { s = strchr(s, '\t'); if (s) s++; } if (!s) return ""; k = strcspn(s, "\t"); if (k > 150) k = 150; memcpy(b, s, k); b[k] = 0; return b; }
static int quantos_jog(int t) { int n = 0; while (linha_jog(t, n)) n++; return n; }
static Cor cor_pos(const char *p) { return !strcmp(p, "GOL") ? 0xB98524FF : !strcmp(p, "ZAG") || !strcmp(p, "LAT") ? 0x2F6FB8FF : !strcmp(p, "ATA") || !strcmp(p, "PON") ? 0xB33A3AFF : 0x2F8357FF; }
static Cor tom(int v) { return v >= 80 ? 0x1C7A45FF : v >= 65 ? 0x6E8B1FFF : v >= 50 ? 0xB9851EFF : 0xB24A36FF; }
static const int PAG[4] = { 0, 3, 6, 9 };
static void d_ficha(int t, const char *j, float x) {
    const uint8_t *n = fds_notas_linha(t, el_s); int k = 0, falta = 0, gol = !strcmp(campo(j, 1), "GOL"); const FdsClube *c = fds_clube(t);
    cx(x, 100, 744, 552, BRANCO);
    te(1, 34, x + 28, 118, TINTA, cabe(1, 34, campo(j, 2), 470));
    if (c->sec) {
        te(0, 20, x + 28, 160, CINZA, f_("%s, camisa %s, %s anos, %s cm, %s", campo(j, 1), campo(j, 0), campo(j, 3), campo(j, 4), campo(j, 5)));
        td(1, 44, x + 716, 114, tom(atoi(campo(j, 6))), campo(j, 6)); td(0, 17, x + 716, 162, CINZA, nr ? "M\xC3\xA9" "dia na posi\xC3\xA7\xC3\xA3o" : "N\xC3\xADvel");
    }
    if (!n || !nr || !c->sec) { tc(0, 22, x + 372, 380, CINZA, c->sec ? "As notas modernas est\xC3\xA3o desligadas neste projeto." : "Os times originais do jogo n\xC3\xA3o t\xC3\xAAm notas modernas."); return; }
    { int p = 0; float w = 228; for (; p < 3; p++) { char b[96] = ""; for (int g = PAG[p]; g < PAG[p + 1] && g < ng; g++) { if (*b) strcat(b, ", "); strncat(b, p == 0 && g == 1 ? "Controle" : p == 0 && g == 2 ? "Passe" : p == 1 && g == 5 ? "T\xC3\xA1tica" : grupo[g].nome, 28); }
        cx(x + 28 + (float)p * (w + 2), 194, w, 32, p == el_pag ? TINTA : PAPEL); tc(1, 17, x + 28 + (float)p * (w + 2) + w / 2, 202, p == el_pag ? BRANCO : CINZA, cabe(1, 17, b, w - 12)); } }
    for (int g = 0; g < ng; g++) {
        const int col = g - PAG[el_pag]; const float a = x + 28 + (float)col * 236;
        if (col >= 0 && g < PAG[el_pag + 1]) {
            const int so_gol = !strcmp(grupo[g].nome, "Goleiro") && !gol;
            te(1, 21, a, 240, TINTA, grupo[g].nome); cx(a, 266, 216, 2, TINTA);
            if (so_gol) te(0, 18, a, 282, CINZA, "S\xC3\xB3 para goleiros");
            for (int i = 0; i < grupo[g].n && !so_gol; i++) {
                const int q = k + i, v = n[q], ap = sem_[q]; const float y = 274 + (float)i * 34; const int est = q == N_FINTAS;
                falta |= ap;
                te(0, 18, a, y + 4, ap ? FRACO : TINTA, cabe(0, 18, rotulo[q], est ? 120 : 178));
                if (est) for (int e = 0; e < 5; e++) estrela(a + 126 + (float)e * 18, y + 5, 16, e < v ? ap ? FRACO : 0xD9A514FF : FIO);
                else td(1, 20, a + 216, y + 3, ap ? FRACO : tom(v), f_("%d", v));
                cx(a, y + 27, 216, 3, 0xE9EBE6FF); if (!est && v > 1) cx(a, y + 27, 216.f * (float)v / 99, 3, ap ? FIO : tom(v));
            }
        }
        k += grupo[g].n;
    }
    if (falta) te(0, 17, x + 28, 626, CINZA, "Em cinza: a nota ainda n\xC3\xA3o muda nada na partida.");
}
static void d_elenco(void) {
    const int t = el_t[el_l], n = quantos_jog(t); const char *j;
    if (el_s >= n) el_s = n ? n - 1 : 0;
    if (el_s < el_topo) el_topo = el_s;
    if (el_s >= el_topo + 16) el_topo = el_s - 15;
    cx(-4000, -4000, 9280, 9000, PAPEL);
    escudo(t, 48, 24, 60); te(1, 40, 124, 34, TINTA, nome_(t));
    if (el_t[0] != el_t[1]) { const int o = el_t[!el_l]; float w = tela_largura(1, 22, nome_(o)); td(1, 22, 1232, 44, CINZA, nome_(o)); escudo(o, 1232 - w - 48, 36, 36); }
    cx(48, 100, 420, 552, BRANCO);
    for (int i = el_topo; i < n && i < el_topo + 16; i++) {
        const float y = 104 + (float)(i - el_topo) * 34; const int s = i == el_s; const char *l = linha_jog(t, i), *p = campo(l, 1);
        if (s) cx(52, y, 412, 34, TINTA); else if (i == 10) cx(52, y + 33, 412, 2, CINZA); else cx(64, y + 33, 388, 1, FIO);
        tc(1, 20, 78, y + 8, s ? BRANCO : CINZA, campo(l, 0));
        if (*p) { cx(100, y + 7, 44, 21, cor_pos(p)); tc(1, 15, 122, y + 10, BRANCO, p); }
        te(1, 21, 156, y + 7, s ? BRANCO : TINTA, cabe(1, 21, campo(l, 2), 250)); td(1, 21, 452, y + 7, s ? BRANCO : TINTA, campo(l, 6));
    }
    if (n > 16) { cx(472, 104, 4, 544, FIO); cx(472, 104 + 544.f * (float)el_topo / (float)n, 4, 544.f * 16 / (float)n, CINZA); }
    if ((j = linha_jog(t, el_s)) != NULL) d_ficha(t, j, 488);
    dicas(el_t[0] != el_t[1] ? "V Jogador|H Ver mais notas|L Outro time|X Voltar" : "V Jogador|H Ver mais notas|X Voltar");
}
/* ---- escalação e formação ---- os dados e as regras são de nativo.c */
static int bate(int v, int d, int n);
static void abre(int t);
static int es_l, es_i, es_m, es_nf, es_n; static char es_msg[96]; static uint32_t es_q;
static const char *papel_nome(int p) { return p < 2 ? "GOL" : p < 7 ? "ZAG" : p < 9 ? "LAT" : p < 12 ? "VOL" : p < 14 ? "MEI" : p < 17 ? "MEI" : p < 18 ? "PON" : "ATA"; }
static int es_meu(int l) { int gente = 0; for (uint32_t i = 0; i < 4; i++) if (r8(0x800758D9u + i) < 4) { gente = 1; if (r8(0x800758DDu + i) == l) return 1; } return !gente; }
static const char *forma_nome(int l) {   /* quantos atrás, no meio e na frente, contados de onde eles jogam */
    int d = 0, m = 0, a = 0; for (int i = 1; i < 11; i++) { int x, y; fds_escala_lugar(l, i, &x, &y); if (x < 17 && fds_escala_papel(l, i) < 9) d++; else if (x < 38) m++; else a++; }
    return f_("%d-%d-%d", d, m, a);
}
const char *fds_elenco(int t, int i, int c) { const char *s = linha_jog(t, i); return s ? campo(s, c) : ""; }
static const char *es_nome(int t, int v) { const char *n = campo(linha_jog(t, v), 2); return *n ? n : "-"; }
static void es_diz(const char *s) { snprintf(es_msg, sizeof es_msg, "%s", s); es_q = fds_quadro(); }
static void d_escala(void) {
    const int t = r8(TIMES + (uint32_t)es_l), meu = es_meu(es_l), n = fds_forma_pronta(es_l), r = fds_escala_restam(es_l); const Cor cor = cor_time(t, 0);
    cx(-4000, -4000, 9280, 9000, PAPEL);
    escudo(t, 48, 22, 60); te(1, 38, 124, 34, TINTA, cabe(1, 38, nome_(t), 420));
    tc(1, 34, 640, 28, TINTA, forma_nome(es_l)); tc(0, 18, 640, 68, CINZA, n >= 0x30 ? "Forma\xC3\xA7\xC3\xA3o do time" : f_("Forma\xC3\xA7\xC3\xA3o pronta %d de %d", n + 1, es_nf));
    if (r < 99) { td(1, 26, 1232, 30, TINTA, r == 1 ? "1 troca" : f_("%d trocas", r)); td(0, 18, 1232, 64, CINZA, r == 1 ? "ainda pode ser feita" : "ainda podem ser feitas"); }
    /* campo: o gol da gente embaixo */
    tela_ret(412, 104, 456, 548, 0x2C7A4BFF, 0x25693FFF, 0, 0, 0); for (int i = 0; i < 6; i += 2) cx(412, 104 + (float)i * 91.3f, 456, 91.3f, 0xFFFFFF0A);
    tela_ret(424, 116, 432, 524, 0, 0, 0, 2, 0xFFFFFF80); cx(424, 116, 432, 2, 0xFFFFFF80); tela_ret(584, 60, 112, 112, 0, 0, 56, 0, 0);
    tela_ret(544, 552, 192, 88, 0, 0, 0, 2, 0xFFFFFF80); tela_corta(424, 116, 432, 80); tela_ret(576, 52, 128, 128, 0, 0, 64, 2, 0xFFFFFF80); tela_solta();
    for (int i = 0; i < 11; i++) {
        int x, y; const int v = fds_escala(es_l, i), foco = es_i == i, m = es_m == i, fora = fds_escala_fora(es_l, i); const Cor disco = foco ? BRANCO : m ? OURO : fora ? 0x00000050 : cor; float a, b; fds_escala_lugar(es_l, i, &x, &y);
        a = 424 + 432.f * (float)y / 104; b = i ? 566 - (float)(x - 9) * 11.6f : 604;
        tela_ret(a - 19, b - 19, 38, 38, disco, disco, 19, 2, foco || m ? TINTA : fora ? 0xFFFFFF60 : 0xFFFFFFFF);
        tc(1, 19, a, b - 10, foco || m ? TINTA : fora ? 0xFFFFFF80 : BRANCO, campo(linha_jog(t, v), 0)[0] == '-' ? f_("%d", i + 1) : campo(linha_jog(t, v), 0));
        tc(1, 15, a, b + 20, fora ? 0xFFFFFF80 : BRANCO, fora ? "expulso" : cabe(1, 15, es_nome(t, v), 100));
    }
    for (int c = 0; c < 2; c++) {
        const float x = c ? 892 : 48, h = c ? 40 : 45; const int q = c ? es_n - 11 : 11;
        te(1, 20, x, 104, TINTA, c ? "Banco" : "Titulares"); cx(x, 130, 340, 2, TINTA); cx(x, 132, 340, h * (float)q, BRANCO);
        for (int i = 0; i < q; i++) {
            const int k = c * 11 + i, v = fds_escala(es_l, k), foco = es_i == k, m = es_m == k, fora = fds_escala_fora(es_l, k), par = fds_escala_pedida(es_l, k); const float y = 132 + (float)i * h, ty = y + (h - 20) / 2; const char *j = linha_jog(t, v), *p = c ? campo(j, 1) : papel_nome(fds_escala_papel(es_l, k)); const Cor z = foco ? BRANCO : fora ? FRACO : TINTA;
            cx(x, y, 340, h, foco ? TINTA : m ? OURO : BRANCO); if (!foco) cx(x + 10, y + h - 1, 320, 1, FIO);
            tc(1, 19, x + 24, ty, foco ? BRANCO : m ? TINTA : CINZA, *campo(j, 0) == '-' ? f_("%d", k + 1) : campo(j, 0));
            if (*p && *p != '-') { cx(x + 46, ty - 1, 44, 21, cor_pos(p)); tc(1, 15, x + 68, ty + 2, BRANCO, p); }
            te(1, 20, x + 102, ty, z, cabe(1, 20, es_nome(t, v), par >= 0 || fora ? 130 : 176));
            if (par >= 0) td(1, 16, x + 328, ty + 2, foco ? 0x8BE0A8FF : 0x1C7A45FF, cabe(1, 16, f_(c ? "por %s" : "entra %s", es_nome(t, fds_escala(es_l, par))), 96));
            else if (fora) td(0, 16, x + 328, ty + 2, foco ? BRANCO : 0xB33A3AFF, fora == 1 ? "j\xC3\xA1 saiu" : fora == 2 ? "expulso" : "fora do jogo");
            else td(1, 19, x + 328, ty, z, campo(j, 6));
        }
    }
    if (*es_msg && fds_quadro() - es_q < 200) { float w = tela_largura(1, 22, es_msg) + 48; tela_ret(640 - w / 2, 596, w, 48, TINTA, TINTA, 0, 0, 0); tc(1, 22, 640, 609, BRANCO, es_msg); }
    dicas(!meu ? "V Jogador|L Outro time|X Voltar" : fds_fifa() ? "O Trocar jogador|Q Forma\xC3\xA7\xC3\xA3o|T T\xC3\xA1tica|L Outro time|X Voltar" : "V Jogador|H Titulares e banco|O Trocar jogador|Q Forma\xC3\xA7\xC3\xA3o|L Outro time|X Voltar");
}
#include "taticas_tela.h"
static void desenha(void) {
    const float e = (float)ani / 14, r = (1 - e) * (1 - e) * (1 - e);
    tela_liga(); tela_comeca(); tela_muda(0, 0, 1, 1);
    if (T == ELENCO) d_elenco(); else if (T == ESCALA) d_escala(); else if (T == TATICA) { if (fds_motor_versao()) d_motor(); else d_tatica(); }
    else if (T) {
        cx(-4000, -4000, 9280, 9000, TINTA);
        if (T == ESCOLHA || lado == 1) { tela_muda(r * 640, 0, 1, 1); meia(1, 640); }
        if (T == ESCOLHA || lado == 0) { tela_corta(-4000, -4000, 4640, 9000); tela_muda(-r * 640, 0, 1, 1); meia(0, 0); tela_solta(); }
        tela_muda(0, 0, 1, 1);
        if (T == LISTA) d_lista(); else { tela_ret(596, 150, 88, 88, BRANCO, BRANCO, 44, 0, 0); tc(1, 44, 640, 164, TINTA, "x"); }
        dicas(T == LISTA ? "O Escolher|X Fechar a lista" : lado ? "V Pa\xC3\xADs, liga e time|H Trocar|O Pronto|T Lista|Q Sortear|L Ver elenco|X Voltar" : "V Pa\xC3\xADs, liga e time|H Trocar|O Pronto|T Lista|Q Sortear|L Ver elenco|X Sair");
    }
    tela_termina();
}

/* ---- controle ---- */
static int bate(int v, int d, int n) { return n < 1 ? 0 : ((v + d) % n + n) % n; }
static void grava(void) { int *v = fds_menus_variavel("casa"); if (v) *v = time_de(0); if ((v = fds_menus_variavel("fora")) != NULL) *v = time_de(1); }
static void abre(int t) { T = t; ani = t == ESCOLHA ? 0 : 14; apertou = 0; no_menu_ = fds_no_menu(); sujo = 1; }
void fds_frente_escolha(const char *depois) {
    const int *a = fds_menus_variavel("casa"), *b = fds_menus_variavel("fora");
    junta(); if (!nl) { fds_erro("nenhum time para escolher"); return; }
    snprintf(apos, sizeof apos, "%s", depois ? depois : "");
    memset(S, 0, sizeof S); if (a) acha_time(0, *a); if (b) acha_time(1, *b);
    lado = 0; linha_ = 2; abre(ESCOLHA);
}
void fds_frente_elenco(int a, int b) { el_t[0] = a; el_t[1] = b < 0 ? a : b; el_l = el_s = el_topo = el_pag = 0; volta_t = T == ESCOLHA ? ESCOLHA : FECHADA; abre(ELENCO); }
void fds_frente_escala(void) {
    if (!fds_partida() && !fds_nativo_antes()) return;
    es_n = 23; es_l = es_meu(0) ? 0 : 1; es_i = 0; es_m = -1; es_nf = fds_forma_quantas(); *es_msg = 0; volta_t = FECHADA; abre(ESCALA);
}
int fds_frente_ocupa(void) { return T != FECHADA; }
int fds_frente_controle(uint16_t v, uint16_t novo, int porta) { if (!T) return 0; apertou |= novo; if (!porta || v) segura = v; return 1; }
static void trata(uint32_t b) {
    const int dx = b & B_DIR ? 1 : b & B_ESQ ? -1 : 0, dy = b & B_BAIXO ? 1 : b & B_CIMA ? -1 : 0;
    if (T == TATICA) ta_trata(b, dx, dy);
    else if (T == ESCALA) {
        const int col = es_i > 10, l0 = col ? 11 : 0, q = col ? es_n - 11 : 11, meu = es_meu(es_l);
        if (b & B_X) { fds_som(0x505); if (es_m >= 0) es_m = -1; else T = volta_t; }
        else if (b & (B_L1 | B_R1)) { es_l = !es_l; es_i = 0; es_m = -1; fds_som(0x50D); }
        else if (dy) { es_i = l0 + bate(es_i - l0, dy, q); fds_som(0x50D); }
        else if (dx) { const int y = es_i - l0; es_i = col ? (y > 10 ? 10 : y) : 11 + (y < es_n - 11 ? y : es_n - 12); fds_som(0x50D); }
        else if (!meu) { if (b & (B_O | B_QUAD | B_TRI)) { fds_som(0x512); es_diz("Quem cuida deste time \xC3\xA9 o computador"); } }
        else if (b & B_TRI) { if (fds_fifa()) { fds_som(0x504); ta_abre(es_l); } }
        else if (b & B_QUAD) { int n = fds_forma_pronta(es_l); n = n >= 0x30 ? 0 : n + 1 >= es_nf ? 0x30 + es_l : n + 1; fds_forma_usa(es_l, n); fds_tatica_solta(es_l); fds_som(0x50D); }
        else if (b & B_O) {
            if (es_m < 0) { es_m = es_i; fds_som(0x504); }
            else if (es_m == es_i) { es_m = -1; fds_som(0x505); }
            else {
                const int k = fds_escala_troca(es_l, es_m, es_i); static const char *const m[5] = { "", "As tr\xC3\xAAs trocas j\xC3\xA1 foram usadas", "Esse jogador n\xC3\xA3o pode trocar", "Vale na pr\xC3\xB3xima bola parada", "Troca desfeita" };
                fds_som(k == 1 || k == 2 ? 0x512 : 0x504); es_diz(m[k]); if (k != 1 && k != 2) es_i = es_m < es_i ? es_m : es_i; es_m = -1;
            }
        }
    } else if (T == ELENCO) {
        const int n = quantos_jog(el_t[el_l]);
        if (b & B_X) { fds_som(0x505); T = volta_t; }
        else if (b & (B_L1 | B_R1) && el_t[0] != el_t[1]) { el_l = !el_l; el_s = el_topo = 0; fds_som(0x50D); }
        else if (dy) { el_s = bate(el_s, dy, n); fds_som(0x50D); }
        else if (dx) { el_pag = bate(el_pag, dx, 3); fds_som(0x50D); }
    } else if (T == LISTA) {
        const int n = liga_de(lado)->n;
        if (b & B_X) { fds_som(0x505); T = ESCOLHA; }
        else if (b & B_O) { S[lado].i = L.sel; linha_ = 2; grava(); fds_som(0x504); T = ESCOLHA; }
        else if (dy) { int k = L.sel + 2 * dy; if (k >= n && L.sel / 2 < (n - 1) / 2) k = n - 1; if (k < 0 || k >= n) k = k < 0 ? ((n - 1) / 2 * 2 + (L.sel & 1) < n ? (n - 1) / 2 * 2 + (L.sel & 1) : n - 1) : L.sel & 1; L.sel = k; fds_som(0x50D); }
        else if (dx) { L.sel = bate(L.sel, dx, n); fds_som(0x50D); }
    } else {
        if (b & B_X) { fds_som(0x505); if (lado) lado = 0; else T = FECHADA; }
        else if (b & B_O) { grava(); fds_som(0x504); if (!lado) lado = 1; else { T = FECHADA; if (*apos) { char a[80]; snprintf(a, sizeof a, "abrir %s", apos); fds_acao(a); } } }
        else if (b & B_TRI) { L.sel = S[lado].i; L.topo = 0; fds_som(0x504); T = LISTA; }
        else if (b & B_QUAD) { const int n = liga_de(lado)->n; if (n > 1) S[lado].i = (S[lado].i + 1 + fds_sorte(n - 1)) % n; linha_ = 2; grava(); fds_som(0x50D); }
        else if (b & (B_L1 | B_R1)) { const int l = lado; fds_som(0x504); fds_frente_elenco(time_de(0), time_de(1)); el_l = l; }
        else if (dy) { linha_ = bate(linha_, dy, 3); fds_som(0x50D); }
        else if (dx) {
            if (linha_ == 0) { if (np > 1) { S[lado].pais = bate(S[lado].pais, dx, np); S[lado].liga = S[lado].i = 0; } }
            else if (linha_ == 1) { int n = quantas(S[lado].pais); if (n > 1) { S[lado].liga = bate(S[lado].liga, dx, n); S[lado].i = 0; } }
            else S[lado].i = bate(S[lado].i, dx, liga_de(lado)->n);
            grava(); fds_som(0x50D);
        }
    }
    sujo = 1;
}
static void quadro(void) {
    uint32_t b;
    if (!T) return;
    if ((no_menu_ != fds_no_menu() && !fds_partida()) || ((T == ESCALA || T == TATICA) && r8(FASE) != 6 && !fds_nativo_antes())) { if (T == TATICA && fds_motor_versao()) mt_guarda(); T = FECHADA; return; }
    b = apertou; apertou = 0;
    if (segura & 0xF000) { if (++repete >= 20 && repete % 5 == 0) b |= segura & 0xF000; } else repete = 0;
    if (ani < 14) { ani++; sujo = 1; }
    if ((T == ESCALA && fds_quadro() - es_q == 200) || (T == TATICA && (motor_ia_mudou() || fds_quadro() - es_q == 240))) sujo = 1;
    if (b) trata(b);
    if (T && sujo) { sujo = 0; desenha(); }
}
static void zera(void) { T = FECHADA; apertou = segura = 0; }
static int comando(const char *a, char *r, int cap) {
    if (strncmp(a, "frente", 6) || (a[6] && a[6] != ' ')) return 0;
    if (!strcmp(a + 6, " taticas")) fds_frente_taticas();        /* testes: abre a tela e aperta sem controle */
    if (!strncmp(a + 6, " aperta ", 8)) apertou |= (uint32_t)strtoul(a + 14, NULL, 0);
    if (!T) { snprintf(r, (size_t)cap, "{\"ok\":true,\"tela\":0}"); return 1; }
    if (T == TATICA && fds_motor_versao()) { snprintf(r, (size_t)cap, "{\"ok\":true,\"tela\":%d,\"modo\":%d,\"pagina\":%d,\"dentro\":%d,\"plano\":%d,\"fase\":%d,\"linha\":\"%s\",\"msg\":\"%s\"}", T, fds_motor_modo(-1), mt_pg(), mt_e, ta_k, mt_f, mt_e == ES_NOME ? mt_nome_b : mt_diz, es_msg); return 1; }
    snprintf(r, (size_t)cap, "{\"ok\":true,\"tela\":%d,\"lado\":%d,\"linha\":%d,\"casa\":%d,\"fora\":%d,\"paises\":%d,\"ligas\":%d,\"jogador\":%d,\"pagina\":%d}", T, lado, linha_, nl ? time_de(0) : -1, nl ? time_de(1) : -1, np, nl, el_s, el_pag);
    return 1;
}
const FdsModulo fds_frente = { "frente", carrega, quadro, zera, comando };
