/* Carreira: regras do mundo. Veja carreira_mundo.h. */
#include "carreira_mundo.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Config cfg;
void cm_padrao(void) {
#define A(n, p) p,
    static const int v[NCFG] = { CARREIRA_AJUSTES(A) };
#undef A
    free(cfg.nome); free(cfg.sobrenome); memset(&cfg, 0, sizeof cfg); memcpy(cfg.v, v, sizeof v);
    cfg.inicio_dia = 12; cfg.inicio_mes = 1; cfg.duracao = 340; strcpy(cfg.moeda, "R$");
}
#define USU(m, k) ((m)->usuario >= 0 && (m)->usuario == (k))
static int lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int sorte(Mundo *m, int n) { uint32_t s = m->sorte; s ^= s << 13; s ^= s >> 17; s ^= s << 5; m->sorte = s; return n > 0 ? (int)(s % (uint32_t)n) : 0; }
static double azar(Mundo *m) { return sorte(m, 1000003) / 1000003.0; }
static int arred(Mundo *m, double v) { double f = floor(v); return (int)f + (azar(m) < v - f); }     /* na média, exato */
static void embaralha(Mundo *m, int16_t *v, int n) { for (int i = n - 1; i > 0; i--) { int k = sorte(m, i + 1); int16_t t = v[i]; v[i] = v[k]; v[k] = t; } }

/* ---- notas de carreira ---- bytes 94 e 95 de cada jogador em carreira.bin, quatro notas de 1 a 15 (0 = sem nota, nada muda).
 * Não vão para o arquivo salvo: são do cadastro. Quem subiu da base não tem. */
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static const uint8_t *cadastro; static int ncad;
void cm_notas(const uint8_t *d, uint32_t tam) {
    cadastro = NULL; ncad = 0;
    if (!d || tam < 16 || le32(d + 8) > MAXC || le32(d + 12) > MAXJ || tam < 16 + 192 * le32(d + 8) + 96 * le32(d + 12)) return;
    cadastro = d + 16 + 192 * le32(d + 8); ncad = (int)le32(d + 12);
}
enum { DURA, APRENDE, PROFI, DESCANSA };
static double nota_de(const Mundo *m, const Jogador *j, int qual) {    /* -1 a 1; 0 é a nota 50 */
    int i = (int)(j - m->j), n;
    if (!ncad || j->formado >= 0) return 0;
    if (i >= ncad || strncmp(j->nome, (const char *)cadastro + 96 * i, 27)) for (i = 0; i < ncad && strncmp(j->nome, (const char *)cadastro + 96 * i, 27); i++) ;
    if (i >= ncad) return 0;
    n = cadastro[96 * i + 94 + qual / 2] >> (qual & 1 ? 4 : 0) & 15;
    return n ? (n - 8) / 7.0 : 0;
}

/* ---- datas ---- dias corridos desde 1/3/2000 */
static int corridos(int d, int me, int a) { a -= me <= 2; me = (me + 9) % 12; return 365 * a + a / 4 - a / 100 + a / 400 + (me * 306 + 5) / 10 + d - 1 - 730485; }
static void de_corridos(int n, int *d, int *me, int *a) {
    int y, dd, mi; n += 730485; y = (int)((10000LL * n + 14780) / 3652425); dd = n - (365 * y + y / 4 - y / 100 + y / 400);
    if (dd < 0) { y--; dd = n - (365 * y + y / 4 - y / 100 + y / 400); }
    mi = (100 * dd + 52) / 3060; *me = (mi + 2) % 12 + 1; *a = y + (mi + 2) / 12; *d = dd - (mi * 306 + 5) / 10 + 1;
}
static int semana_de(int n) { return ((n + 2) % 7 + 7) % 7; }          /* 0 = segunda; 1/3/2000 foi quarta */
static int comeco(int ano) { int n = corridos(cfg.inicio_dia, cfg.inicio_mes, ano); while (semana_de(n)) n++; return n; }
void cm_data(const Mundo *m, int dia, int *d, int *mes, int *ano, int *sem) { int D, M, A; de_corridos(m->base + dia, &D, &M, &A); if (d) *d = D; if (mes) *mes = M; if (ano) *ano = A; if (sem) *sem = semana_de(m->base + dia); }
int cm_idade(const Mundo *m, const Jogador *j) { int d, me, a; de_corridos(m->base + m->dia, &d, &me, &a); return a - j->nano - (me < j->nmes || (me == j->nmes && d < j->ndia)); }
int cm_janela(const Mundo *m, int dia) { (void)m; for (int i = 0; i < cfg.njanela; i++) if (dia >= cfg.janela[i][0] && dia <= cfg.janela[i][1]) return 1; return 0; }

/* ---- notícias ---- */
void cm_noticia(Mundo *m, int tipo, const char *fmt, ...) {
    va_list a; Noticia *n = &m->nt[m->nn++ % MAXN]; size_t k;
    n->ano = m->ano; n->dia = m->dia; n->tipo = (int16_t)tipo; va_start(a, fmt); vsnprintf(n->txt, sizeof n->txt, fmt, a); va_end(a);
    for (k = strlen(n->txt); k == sizeof n->txt - 1 && k && ((uint8_t)n->txt[k - 1] & 0xC0) == 0x80;) n->txt[--k] = 0;       /* não corta letra acentuada ao meio */
}
const char *cm_milhares(int v, char *o, int cap) {
    const char *s = v < 0 ? "-" : ""; double x = v < 0 ? -(double)v : v;
    if (x >= 999950) snprintf(o, (size_t)cap, "%s%s %.1f bi", s, cfg.moeda, x / 1e6); else if (x >= 1000) snprintf(o, (size_t)cap, "%s%s %.1f mi", s, cfg.moeda, x / 1e3); else snprintf(o, (size_t)cap, "%s%s %.0f mil", s, cfg.moeda, x);
    for (char *p = o; *p; p++) if (*p == '.') *p = ',';
    return o;
}

/* ---- dinheiro e nível ---- */
int cm_valor(const Mundo *m, const Jogador *j) {
    static const int f[8] = { 90, 78, 65, 52, 40, 30, 22, 16 };
    int i = cm_idade(m, j); double v = 300 * exp((j->nivel / 10.0 - 50) * .105);
    if (i < 23) v *= 1 + (j->pot > j->nivel ? j->pot - j->nivel : 0) / 400.0; else if (i > 27) v *= f[lim(i - 28, 0, 7)] / 100.0;
    if (j->clube >= 0 && j->fim <= m->ano) v *= .75;
    return v < 10 ? 10 : (int)v;
}
int cm_salario(const Mundo *m, const Jogador *j) { (void)m; return lim((int)(25 * exp((j->nivel / 10.0 - 50) * .08) * CV(salarios) / 100 + .5), 2, 1 << 20); }
int cm_folha(const Mundo *m, int c) { int t = 0; for (int i = 0; i < m->nj; i++) if (m->j[i].vive && m->j[i].clube == c) t += m->j[i].salario; return t; }
int cm_pode(const Jogador *j) { return j->lesao <= 0 && !j->suspenso; }
static void paga(Mundo *m, int c, int v, int32_t *mes, int32_t *ano) { m->c[c].saldo += v; if (USU(m, c)) { *mes += v; *ano += v; } }
#define PAGA(m, c, v, campo) paga(m, c, v, &(m)->mes.campo, &(m)->anoc.campo)

int cm_elenco(const Mundo *m, int c, int16_t *o) {
    int n = 0;
    for (int i = 0; i < m->nj; i++) if (m->j[i].vive && m->j[i].clube == c) { if (o && n < 120) o[n] = (int16_t)i; n++; }
    if (n > 120) n = 120;
    for (int i = 1; o && i < n; i++) for (int k = i; k > 0; k--) {
        const Jogador *a = &m->j[o[k - 1]], *b = &m->j[o[k]]; int16_t t;
        if (a->pos < b->pos || (a->pos == b->pos && a->nivel >= b->nivel)) break;
        t = o[k]; o[k] = o[k - 1]; o[k - 1] = t;
    }
    return n;
}

/* ---- escalação ---- */
int cm_encaixe(int pos, int quer) {
    static const uint8_t t[8][8] = {    /* linha: posição dele; coluna: onde joga */
        { 100, 25, 25, 25, 25, 25, 25, 25 }, { 20, 100, 82, 86, 72, 62, 62, 60 }, { 20, 84, 100, 84, 82, 72, 62, 78 }, { 20, 88, 82, 100, 93, 80, 66, 68 },
        { 20, 72, 82, 93, 100, 93, 76, 86 }, { 20, 62, 72, 82, 94, 100, 87, 91 }, { 20, 60, 60, 64, 76, 87, 100, 92 }, { 20, 60, 78, 68, 86, 92, 91, 100 } };
    return t[pos & 7][quer & 7];
}
static int posicao_de(int papel) { return papel == 0 ? 0 : papel <= 6 ? 1 : papel <= 8 ? 2 : papel <= 11 ? 3 : papel <= 13 ? 4 : papel <= 16 ? 5 : papel <= 19 ? 6 : 7; }
static void posicoes(const Clube *c, uint8_t p[11]) {
    p[0] = 0;
    if (c->tatica && c->tatica <= cfg.nforma) { for (int i = 0; i < 10; i++) p[i + 1] = (uint8_t)posicao_de(cfg.forma[c->tatica - 1].papel[i]); }
    else memcpy(p, c->pos11, 11);
}
void cm_posicoes(const Clube *c, uint8_t p[11]) { posicoes(c, p); }
static double rende(const Jogador *j, int quer) { return j->nivel / 10.0 * cm_encaixe(j->pos, quer) / 100 * (.72 + .28 * j->fisico / 100.0) * (1 + (j->moral - 60) * .0008 * CV(efeito_moral) / 100); }
void cm_escala(Mundo *m, int k, int auto_) {
    Clube *c = &m->c[k]; int16_t e[120]; int n = cm_elenco(m, k, e); uint8_t p[11], usado[120] = { 0 }; int16_t out[ESC];
    int so = USU(m, k) && !auto_;
    posicoes(c, p); for (int i = 0; i < ESC; i++) out[i] = -1;
    if (so) for (int i = 0; i < ESC; i++) for (int q = 0; q < n; q++) if (e[q] == m->minha[i] && !usado[q] && (i > 10 || cm_pode(&m->j[e[q]]))) { out[i] = e[q]; usado[q] = 1; break; }
    for (int s = 0; s < 2; s++) for (int i = 0; i < 11; i++) if (out[i] < 0) {             /* 2ª volta: nem que seja machucado */
        int b = -1; double bv = -1;
        for (int q = 0; q < n; q++) if (!usado[q] && (s || cm_pode(&m->j[e[q]]))) { double v = rende(&m->j[e[q]], p[i]); if (v > bv) { bv = v; b = q; } }
        if (b >= 0) { out[i] = e[b]; usado[b] = 1; }
    }
    for (int i = 11; i < ESC; i++) if (out[i] < 0) {
        int b = -1, gol = i == ESC - 1; double bv = -1;
        for (int q = 0; q < n; q++) if (!usado[q]) { const Jogador *j = &m->j[e[q]]; double v = j->nivel + (cm_pode(j) ? 5000 : 0) + (gol ? (j->pos == 0) * 9000 : (j->pos != 0) * 2500); if (v > bv) { bv = v; b = q; } }
        if (b >= 0) { out[i] = e[b]; usado[b] = 1; }
    }
    if (!so) for (int i = 12; i < ESC - 1; i++) for (int q = i; q > 11 && out[q] >= 0 && out[q - 1] >= 0 && m->j[out[q]].pos < m->j[out[q - 1]].pos; q--) { int16_t t = out[q]; out[q] = out[q - 1]; out[q - 1] = t; }
    memcpy(c->esc, out, sizeof out);
    if (USU(m, k)) for (int i = 0; i < ESC; i++) m->minha[i] = out[i];
}
double cm_rende(const Jogador *j, int quer) { return rende(j, quer); }
static void setores(const Mundo *m, int k, double *at, double *de) {
    static const double A[8] = { 0, .1, .25, .35, .7, 1, 1.25, 1.05 }, D[8] = { 1.4, 1.1, .85, .8, .5, .25, .1, .15 };
    const Clube *c = &m->c[k]; uint8_t p[11]; double sa = 0, sd = 0, wa = 0, wd = 0; posicoes(c, p);
    for (int i = 0; i < 11; i++) { double v = c->esc[i] < 0 ? 20 : rende(&m->j[c->esc[i]], p[i]); sa += v * A[p[i]]; wa += A[p[i]]; sd += v * D[p[i]]; wd += D[p[i]]; }
    *at = sa / (wa > 0 ? wa : 1); *de = sd / (wd > 0 ? wd : 1);
}
int cm_forca(const Mundo *m, int k) {   /* os 11 melhores na formação, sem cansaço nem moral */
    int16_t e[120]; int n = cm_elenco(m, k, e); uint8_t p[11], u[120] = { 0 }; double t = 0; posicoes(&m->c[k], p);
    for (int i = 0; i < 11; i++) { int b = -1; double bv = -1; for (int q = 0; q < n; q++) if (!u[q]) { double v = m->j[e[q]].nivel * cm_encaixe(m->j[e[q]].pos, p[i]); if (v > bv) { bv = v; b = q; } } if (b >= 0) { u[b] = 1; t += bv / 1000; } }
    return (int)(t / 11 + .5);
}

/* ---- ficha do jogo ---- bits na ordem do registro de 12 bytes (docs/runtime) */
static void poe(uint8_t *f, int bit, int larg, int v) { for (int i = 0; i < larg; i++, bit++) { f[bit >> 3] &= (uint8_t)~(1 << (bit & 7)); if (v >> i & 1) f[bit >> 3] |= (uint8_t)(1 << (bit & 7)); } }
void cm_ficha(const Jogador *j, uint8_t o[12]) {
    static const uint8_t b[NAT] = { 42, 46, 49, 52, 55, 58, 61, 64, 67, 70, 73, 76, 79, 82, 85 };
    int extra = ((j->moral - 60) * 16 / 40 + (j->fisico < 60 ? (j->fisico - 60) / 3 : 0)) * CV(efeito_moral) / 100;      /* um ponto a mais ou a menos nos extremos */
    memcpy(o, j->ficha, 12); poe(o, 0, 4, j->pos); poe(o, 26, 5, (j->numero ? j->numero : 1) - 1);
    for (int i = 0; i < NAT; i++) poe(o, b[i], 3, lim((j->at[i] + lim(extra, -20, 16)) / 16, 0, 7));
}

/* ---- nomes ---- */
static void curto_de(const char *n, char *o) {          /* último nome em maiúsculas sem acento, até 10 letras */
    static const char L[] = "AAAAAAACEEEEIIIIDNOOOOOXOUUUUYTS"; char b[40]; int k = 0; const char *u;
    for (const uint8_t *s = (const uint8_t *)n; *s && k < 39; s++) {
        int c = *s; if (c == 0xC3 && s[1]) { c = *++s; b[k++] = L[c & 31]; } else if (c >= 0x80) { while ((s[1] & 0xC0) == 0x80) s++; } else b[k++] = (char)(c >= 'a' && c <= 'z' ? c - 32 : (c >= 'A' && c <= 'Z') || c == ' ' ? c : ' ');
    }
    b[k] = 0; u = k > 10 ? strrchr(b, ' ') : NULL; snprintf(o, 11, "%s", u && u[1] ? u + 1 : b);
}
static int numero_livre(const Mundo *m, int c, int quer) {
    uint8_t u[33] = { 0 }; for (int i = 0; i < m->nj; i++) if (m->j[i].vive && m->j[i].clube == c && m->j[i].numero <= 32) u[m->j[i].numero] = 1;
    if (quer > 0 && quer < 33 && !u[quer]) return quer;
    for (int i = 2; i < 33; i++) if (!u[i]) return i;
    return u[1] ? 32 : 1;
}
static void numera(Mundo *m) {          /* ninguém repete camisa; com mais de 32 no elenco, os que sobram ficam com a 32 */
    uint8_t u[MAXC][33] = { 0 };
    for (int i = 0; i < m->nj; i++) { Jogador *j = &m->j[i]; if (!j->vive || j->clube < 0) continue; if (!j->numero || j->numero > 32 || u[j->clube][j->numero]) j->numero = 0; else u[j->clube][j->numero] = 1; }
    for (int i = 0; i < m->nj; i++) { Jogador *j = &m->j[i]; int n = 2; if (!j->vive || j->clube < 0 || j->numero) continue; while (n < 32 && u[j->clube][n]) n++; if (u[j->clube][n] && !u[j->clube][1]) n = 1; j->numero = (uint8_t)n; u[j->clube][n] = 1; }
}
static int vaga_jogador(Mundo *m) { for (int i = 0; i < m->nj; i++) if (!m->j[i].vive) return i; return m->nj < MAXJ ? m->nj++ : -1; }

static int revela(Mundo *m, int c, int pos, int idade, int brilho) {    /* um garoto da base */
    int i = vaga_jogador(m), dono = -1; Jogador *j; double n, p;
    if (i < 0) return -1;
    if (pos < 0) { static const uint8_t P[16] = { 0, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7 }; pos = P[sorte(m, 16)]; }
    for (int t = 0; t < 400 && dono < 0; t++) { int k = sorte(m, m->nj); if (k != i && m->j[k].vive && m->j[k].pos == pos) dono = k; }
    j = &m->j[i]; memset(j, 0, sizeof *j);
    if (dono >= 0) { memcpy(j->ficha, m->j[dono].ficha, 12); }
    j->vive = 1; j->pos = (uint8_t)pos; j->clube = (int16_t)c; j->formado = (int16_t)c;
    snprintf(j->nome, sizeof j->nome, "%s %s", cfg.nnome ? cfg.nome[sorte(m, cfg.nnome)] : "Garoto", cfg.nsobrenome ? cfg.sobrenome[sorte(m, cfg.nsobrenome)] : "da Base");
    curto_de(j->nome, j->curto); snprintf(j->pais, sizeof j->pais, "%s", c >= 0 ? "" : "");
    { int d, me, a; de_corridos(m->base + m->dia - idade * 365 - sorte(m, 360), &d, &me, &a); j->ndia = (uint8_t)d; j->nmes = (uint8_t)me; j->nano = (uint16_t)a; }
    n = (36 + azar(m) * 16 + brilho * .1) * CV(nivel_juvenil) / 100; p = n + 14 + azar(m) * 22 + azar(m) * azar(m) * 22 + brilho * .06;
    j->nivel = (uint16_t)lim((int)(n * 10), 100, 800); j->pot = (uint16_t)lim((int)(p * 10), j->nivel + 30, 990);
    for (int k = 0; k < NAT; k++) j->at[k] = (uint8_t)lim(dono >= 0 ? m->j[dono].at[k] + (j->nivel - m->j[dono].nivel) / 8 + sorte(m, 13) - 6 : j->nivel / 8, 0, 127);
    poe(j->ficha, 4, 5, sorte(m, 28)); poe(j->ficha, 13, 4, sorte(m, 6)); poe(j->ficha, 32, 2, sorte(m, 4)); poe(j->ficha, 20, 6, lim((pos <= 1 || pos == 6 ? 32 : 26) + sorte(m, 14) - 5, 14, 55));
    poe(j->ficha, 94, 1, sorte(m, 4) == 0); poe(j->ficha, 91, 3, sorte(m, 8));
    j->moral = 65; j->fisico = 100; j->fim = (uint16_t)(m->ano + 2); j->salario = cm_salario(m, j) / 2 + 1; j->numero = (uint8_t)(c >= 0 ? numero_livre(m, c, 0) : 0);
    return i;
}
static void completa(Mundo *m, int c) {         /* todo clube precisa de 23 e de dois goleiros */
    int16_t e[120]; int n = cm_elenco(m, c, e), g = 0; for (int i = 0; i < n; i++) g += m->j[e[i]].pos == 0;
    while (g < 2) { if (revela(m, c, 0, 18, m->c[c].rep) < 0) break; g++; n++; }
    while (n < ESC) { if (revela(m, c, -1, 18, m->c[c].rep) < 0) break; n++; }
}

/* ---- arquivo de dados ---- "FDSK", versão, clubes, jogadores; registros de 192 e 96 bytes */
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
int cm_clubes(const uint8_t *d, uint32_t tam, Clube *c, int max) {
    int n, j;
    if (!d || tam < 16 || memcmp(d, "FDSK", 4) || le32(d + 4) != 1) return 0;
    n = (int)le32(d + 8); j = (int)le32(d + 12);
    if (n < 2 || n > MAXC || j < 1 || j > MAXJ || tam < 16u + 192u * (uint32_t)n + 96u * (uint32_t)j) return 0;
    for (int i = 0; i < n && i < max; i++) {
        const uint8_t *p = d + 16 + 192 * i; Clube *k = &c[i]; memset(k, 0, sizeof *k);
        memcpy(k->id, p, 23); memcpy(k->nome, p + 24, 31); memcpy(k->curto, p + 56, 11); memcpy(k->sigla, p + 68, 5); memcpy(k->escudo, p + 76, 39);
        k->cor1 = le32(p + 116); k->cor2 = le32(p + 120); k->vaga = (int16_t)le16(p + 124); k->capacidade = (int32_t)le32(p + 128); k->rep = p[132];
        memcpy(k->pos11, p + 136, 11); memcpy(k->papel, p + 148, 10); memcpy(k->fx, p + 158, 10); memcpy(k->fy, p + 168, 10); k->divisao = -1;
    }
    return n;
}

/* ---- temporada ---- */
static Jogo *novo_jogo(Mundo *m, int comp, int fase, int rodada, int casa, int fora, int dia) {
    Jogo *g; if (m->ng >= MAXG) return NULL;
    g = &m->g[m->ng++]; memset(g, 0, sizeof *g); g->comp = (uint8_t)comp; g->fase = (uint8_t)fase; g->rodada = (uint8_t)rodada; g->casa = (int16_t)casa; g->fora = (int16_t)fora; g->dia = (int16_t)dia; g->chave = -1; g->p[0] = g->p[1] = -1;
    return g;
}
static int data_de(const Comp *c, int r, int hoje) { int d = !c->ndata ? 7 * r + 5 : r < c->ndata ? c->data[r] : c->data[c->ndata - 1] + 7 * (r - c->ndata + 1); return d > hoje ? d : hoje + 1 + (r & 1); }
static int todos_contra_todos(Mundo *m, int comp, int fase, int grupo, const int16_t *t, int n, int turnos, int r0) {     /* devolve quantas rodadas */
    int q = n + (n & 1), nr = q - 1; int16_t v[MAXC + 1];
    for (int i = 0; i < q; i++) v[i] = i < n ? t[i] : -1;
    for (int u = 0; u < turnos; u++) for (int r = 0; r < nr; r++) for (int i = 0; i < q / 2; i++) {
        int a = i == 0 ? q - 1 : (r + i) % (q - 1), b = i == 0 ? r : (r - i + q - 1) % (q - 1), x = v[a], y = v[b], rr = r0 + u * nr + r; Jogo *g;
        if (x < 0 || y < 0) continue;
        if ((i == 0 ? r & 1 : i & 1) ^ (u & 1)) { int s = x; x = y; y = s; }
        g = novo_jogo(m, comp, fase, rr, x, y, data_de(&cfg.comp[comp], rr, m->dia - 1)); if (g) g->grupo = (uint8_t)grupo;
    }
    return nr * turnos;
}
static void por_rep(const Mundo *m, int16_t *v, int n) { for (int i = 1; i < n; i++) for (int k = i; k > 0 && m->c[v[k]].rep > m->c[v[k - 1]].rep; k--) { int16_t s = v[k]; v[k] = v[k - 1]; v[k - 1] = s; } }

static void sorteia_fase(Mundo *m, int k) {     /* monta o próximo mata-mata com quem está vivo */
    EComp *e = &m->ec[k]; const Comp *c = &cfg.comp[k]; int n = e->nvivos, p = 2, jogos, folga; int16_t v[MAXC]; int final_, pernas, usado[MAXC] = { 0 };
    while (p < n) p *= 2;
    jogos = n - p / 2; folga = p - n; final_ = n == 2; pernas = final_ && c->final_unica ? 1 : c->pernas == 2 ? 2 : 1;
    memcpy(v, e->vivos, sizeof v); e->fase++;
    if (!(e->fase == 1 && c->tipo == GRUPOS)) por_rep(m, v, n);         /* dos grupos já vêm em ordem: primeiros antes dos segundos */
    /* metade de cima contra metade de baixo, no sorteio; quem folga são os melhores */
    embaralha(m, v + folga + jogos, jogos);
    for (int i = 0; i < jogos; i++) {
        int a = v[folga + i], b = -1;
        for (int q = 0; q < jogos && b < 0; q++) { int w = folga + jogos + q; if (usado[w]) continue;
            if (e->fase == 1 && c->tipo == GRUPOS) { int ga = -1, gb = -2, livre = 0; for (int x = 0; x < e->n; x++) { if (e->clube[x] == a) ga = e->grupo[x]; if (e->clube[x] == v[w]) gb = e->grupo[x]; }
                for (int x = q + 1; x < jogos; x++) livre |= !usado[folga + jogos + x]; if (ga == gb && livre) continue; }
            b = v[w]; usado[w] = 1; }
        for (int r = 0; r < pernas; r++) { int casa = pernas == 2 ? !r : sorte(m, 2);      /* o melhor decide em casa */
            Jogo *g = novo_jogo(m, k, e->fase, e->rodadas + r, casa ? b : a, casa ? a : b, data_de(c, e->rodadas + r, m->dia)); if (g) { g->grupo = (uint8_t)p; g->perna = (uint8_t)(pernas == 2 ? r + 1 : 0); g->chave = (int16_t)i; g->neutro = (uint8_t)(final_ && pernas == 1); } }
    }
    for (int i = 0; i < folga; i++) e->ordem[i] = v[i];
    e->nvivos = folga; memcpy(e->vivos, e->ordem, sizeof e->vivos); e->rodadas += pernas;
}
static void monta_metas(Mundo *m) {
    m->nmeta = 0;
    if (m->usuario < 0) return;
    for (int i = 0; i < cfg.nmeta && m->nmeta < 16; i++) {
        const Meta *t = &cfg.meta[i]; MetaViva *v = &m->meta[m->nmeta]; const EComp *e = t->comp >= 0 ? &m->ec[t->comp] : NULL; int dentro = 0, frente = 1, f = cm_forca(m, m->usuario);
        if (t->tipo != 3) {
            if (!e) continue;
            for (int k = 0; k < e->n; k++) { dentro |= e->clube[k] == m->usuario; if (e->clube[k] != m->usuario) frente += cm_forca(m, e->clube[k]) > f; }
            if (!dentro) continue;
            if (t->tipo == 1 && frente > (t->valor ? t->valor : 4)) continue;           /* só se cobra título de quem pode ganhar */
        }
        v->comp = (int16_t)t->comp; v->tipo = t->tipo; v->premio = t->premio; v->punicao = t->punicao; v->estado = 0;
        v->valor = t->tipo == 0 ? (t->valor ? t->valor : lim(frente + 2, 1, e->n)) : 0;
        if (t->texto[0]) snprintf(v->texto, sizeof v->texto, "%s", t->texto);
        else if (t->tipo == 0) snprintf(v->texto, sizeof v->texto, "Terminar entre os %d primeiros: %s", v->valor, cfg.comp[t->comp].nome);
        else if (t->tipo == 1) snprintf(v->texto, sizeof v->texto, "Ser campe\xC3\xA3o: %s", cfg.comp[t->comp].nome);
        else if (t->tipo == 2) snprintf(v->texto, sizeof v->texto, "N\xC3\xA3o cair: %s", cfg.comp[t->comp].nome);
        else snprintf(v->texto, sizeof v->texto, "Fechar o ano com dinheiro em caixa");
        m->nmeta++;
    }
}
static void divisoes(Mundo *m) { for (int i = 0; i < m->nc; i++) m->c[i].divisao = -1; for (int k = 0; k < cfg.ncomp; k++) if (cfg.comp[k].tipo == LIGA) for (int i = 0; i < m->ec[k].n; i++) if (m->c[m->ec[k].clube[i]].divisao < 0) m->c[m->ec[k].clube[i]].divisao = (int16_t)k; }
static void monta_temporada(Mundo *m, int primeira) {
    static EComp antes[MAXK]; memcpy(antes, m->ec, sizeof antes);
    m->ng = 0; m->dia = 0; m->pend = -1; m->fim_temp = 0; m->base = comeco(m->ano);
    for (int k = 0; k < cfg.ncomp; k++) {
        const Comp *c = &cfg.comp[k]; EComp *e = &m->ec[k]; uint8_t tem[MAXC] = { 0 }; int fixo = !primeira && c->tipo == LIGA && antes[k].n;
        memset(e, 0, sizeof *e); e->campeao = e->vice = -1;
        if (fixo) { e->n = antes[k].n; memcpy(e->clube, antes[k].clube, sizeof e->clube); }
        else {
#define ENTRA(x) do { int x_ = (x); if (x_ >= 0 && x_ < m->nc && !tem[x_] && e->n < MAXC) { tem[x_] = 1; e->clube[e->n++] = (int16_t)x_; } } while (0)
            for (int i = 0; i < c->nclube; i++) ENTRA(c->clube[i]);
            if (c->todos) for (int i = 0; i < m->nc; i++) ENTRA(i);
            for (int q = 0; q < c->nmelhores; q++) { int de = c->melhores_de[q], n = 0; int16_t r[MAXC]; int nr = 0;
                if (de < 0 || de >= cfg.ncomp) continue;
                if (!primeira && antes[de].n) { nr = antes[de].n; memcpy(r, antes[de].ordem, sizeof r); }
                else { nr = cfg.comp[de].nclube; memcpy(r, cfg.comp[de].clube, sizeof r); por_rep(m, r, nr); }
                for (int i = 0; i < nr && n < c->melhores_n[q]; i++) if (r[i] >= 0) { ENTRA(r[i]); n++; } }
#undef ENTRA
        }
    }
    divisoes(m);
    for (int k = 0; k < cfg.ncomp; k++) {
        const Comp *c = &cfg.comp[k]; EComp *e = &m->ec[k]; int16_t v[MAXC];
        if (e->n < 2) { e->acabou = 1; continue; }
        memcpy(v, e->clube, sizeof v);
        if (c->tipo == LIGA) { embaralha(m, v, e->n); e->rodadas = todos_contra_todos(m, k, 0, 0, v, e->n, c->turnos, 0); }
        else if (c->tipo == COPA) { e->nvivos = e->n; memcpy(e->vivos, v, sizeof v); sorteia_fase(m, k); }
        else {
            int gr = lim(c->grupos, 1, e->n / 2), maior = 0; e->grupos = gr; por_rep(m, v, e->n);       /* potes: um de cada faixa por grupo */
            for (int i = 0; i < e->n; i += gr) embaralha(m, v + i, e->n - i < gr ? e->n - i : gr);
            for (int g = 0; g < gr; g++) { int16_t t[MAXC]; int n = 0, r; for (int i = g; i < e->n; i += gr) { t[n++] = v[i]; for (int x = 0; x < e->n; x++) if (e->clube[x] == v[i]) e->grupo[x] = (uint8_t)g; }
                embaralha(m, t, n); r = todos_contra_todos(m, k, 0, g, t, n, c->turnos, 0); if (r > maior) maior = r; }
            e->rodadas = maior;
        }
    }
    monta_metas(m);
}

int cm_novo(Mundo *m, const uint8_t *d, uint32_t tam, int usuario, uint32_t semente) {
    cm_notas(d, tam); memset(m, 0, sizeof *m); m->nc = cm_clubes(d, tam, m->c, MAXC);
    if (!m->nc) return 0;
    memcpy(m->magica, "FDSCAR2", 8); m->tam = sizeof *m; m->sorte = semente ? semente : 1; snprintf(m->projeto, sizeof m->projeto, "%s", cfg.id);
    m->nj = (int)le32(d + 12); m->ano = CV(ano_inicial); m->base = comeco(m->ano); m->usuario = usuario < 0 || usuario >= m->nc ? -1 : usuario; m->pend = -1; m->confianca = CV(confianca_inicial); m->temporada = 1;
    for (int i = 0; i < cfg.nvar; i++) m->var[i] = cfg.var_valor[i];
    for (int i = 0; i < m->nj; i++) {
        const uint8_t *p = d + 16 + 192 * m->nc + 96 * i; Jogador *j = &m->j[i]; int id;
        memcpy(j->nome, p, 27); memcpy(j->curto, p + 28, 10); memcpy(j->pais, p + 40, 15); memcpy(j->ficha, p + 56, 12); memcpy(j->at, p + 68, NAT);
        j->pos = p[83] & 7; j->nano = le16(p + 84); j->nmes = p[86]; j->ndia = p[87]; j->clube = (int16_t)le16(p + 88); j->numero = p[90]; j->nivel = (uint16_t)(p[91] * 10);
        if (j->clube >= m->nc || j->clube < 0) j->clube = LIVRE;
        j->vive = 1; j->formado = -1; j->moral = 60; j->fisico = 100; id = cm_idade(m, j);
        j->pot = (uint16_t)(p[92] ? lim(p[92] * 10, j->nivel, 990) : lim(j->nivel + (id < 27 ? (int)((27 - id) * 18 * azar(m) + (27 - id) * 7) : 0), j->nivel, 990));
        j->fim = (uint16_t)(m->ano + (p[93] ? p[93] - 1 : sorte(m, id > 32 ? 2 : 4))); j->salario = cm_salario(m, j);
        if (j->clube == LIVRE) j->fim = 0;
    }
    /* camisas sem repetir no clube */
    numera(m);
    for (int c = 0; c < m->nc; c++) {
        Clube *k = &m->c[c]; int f; completa(m, c); f = cm_folha(m, c);
        if (!k->rep) k->rep = (uint8_t)lim((cm_forca(m, c) - 55) * 23 / 10, 5, 98);
        if (k->capacidade <= 0) k->capacidade = 8000 + k->rep * 450;
        k->receita = (int)(f * .9 * CV(receita) / 100); k->saldo = (int)(f * 3.0 * CV(caixa_inicial) / 100); k->torcida = k->capacidade / 1000 * CV(publico) / 100 + 1; k->moral = 60;
        for (int i = 0; i < 5; i++) k->ult[i] = 3;
        cm_escala(m, c, 1);
    }
    monta_temporada(m, 1);
    cm_noticia(m, 0, "Come\xC3\xA7" "a a temporada %d.", m->ano);
    if (m->usuario >= 0) cm_noticia(m, 3, "%s apresenta o novo t\xC3\xA9" "cnico. A diretoria espera cumprir os objetivos.", m->c[m->usuario].nome);
    return 1;
}

/* ---- regras do projeto ---- */
static struct { int gp, gc; } ultimo;
static int posicao_atual(const Mundo *m, int c) { Posicao p[MAXC]; int k = m->c[c].divisao, n; if (k < 0) return 0; n = cm_tabela(m, k, -1, p); for (int i = 0; i < n; i++) if (p[i].clube == c) return i + 1; return 0; }
static int32_t *variavel(Mundo *m, const char *n, size_t t) { for (int i = 0; i < cfg.nvar; i++) if (strlen(cfg.variavel[i]) == t && !memcmp(cfg.variavel[i], n, t)) return &m->var[i]; return NULL; }
static int valor_de(const Mundo *m, const char *n, size_t t) {
    int c = m->usuario, d, me, a; const int32_t *p = variavel((Mundo *)m, n, t);
#define E(s) (t == sizeof s - 1 && !memcmp(n, s, t))
    if (p) return *p;
    cm_data(m, m->dia, &d, &me, &a, NULL);
    if (E("confianca")) return m->confianca;
    if (E("temporada")) return m->temporada;
    if (E("mes")) return me;
    if (E("vitorias_seguidas")) return m->seq_v;
    if (E("sem_vencer")) return m->seq_sv;
    if (E("gols_pro")) return ultimo.gp;
    if (E("gols_contra")) return ultimo.gc;
    if (c < 0) return 0;
    if (E("saldo")) return m->c[c].saldo;
    if (E("folha")) return cm_folha(m, c);
    if (E("moral_elenco")) { int16_t e[120]; int k = cm_elenco(m, c, e), s = 0; for (int i = 0; i < k; i++) s += m->j[e[i]].moral; return k ? s / k : 0; }
    if (E("torcida")) return m->c[c].torcida;
    if (E("reputacao")) return m->c[c].rep;
    if (E("posicao")) return posicao_atual(m, c);
    if (E("forca")) return cm_forca(m, c);
    if (E("elenco")) return cm_elenco(m, c, NULL);
#undef E
    return 0;
}
static int termo(const Mundo *m, const char **p) {
    const char *s = *p; int v = 0;
    while (*s == ' ') s++;
    if ((*s >= '0' && *s <= '9') || *s == '-') { char *f; v = (int)strtol(s, &f, 10); s = f == s ? s + 1 : f; }
    else { const char *i = s; while (*s && !strchr(" <>=!+-&;", *s)) s++; if (s > i) v = valor_de(m, i, (size_t)(s - i)); }
    while (*s == ' ') s++;
    *p = s; return v;
}
static int soma_(const Mundo *m, const char **s) { int v = termo(m, s); while (**s == '+' || **s == '-') { int neg = *(*s)++ == '-', w = termo(m, s); v = neg ? v - w : v + w; } return v; }
int cm_conta(const Mundo *m, const char *s) {
    if (!s || !*s) return 1;
    for (;;) {
        int a = soma_(m, &s), r = a != 0;
        if (*s && strchr("<>=!", *s)) { char o = *s++, ig = *s == '='; int b; if (ig) s++; b = soma_(m, &s); r = o == '<' ? (ig ? a <= b : a < b) : o == '>' ? (ig ? a >= b : a > b) : o == '!' ? a != b : a == b; }
        if (!r) return 0;
        if (*s != '&') return 1;
        s++;
    }
}
void cm_faz(Mundo *m, const char *s) {                                   /* "saldo + 500 ; confianca = 50" */
    while (s && *s) {
        const char *i, *nx = strchr(s, ';'); size_t t; int op, v, c = m->usuario; int32_t *p;
        while (*s == ' ') s++;
        i = s; while (*s && !strchr(" +-=;", *s)) s++; t = (size_t)(s - i); while (*s == ' ') s++;
        if (t && *s && strchr("+-=", *s)) {
            op = *s++; v = soma_(m, &s);
#define E(q) (t == sizeof q - 1 && !memcmp(i, q, t))
#define NOVO(x) (op == '=' ? v : op == '+' ? (x) + v : (x) - v)
            if ((p = variavel(m, i, t))) *p = NOVO(*p);
            else if (E("confianca")) m->confianca = lim(NOVO(m->confianca), 0, 100);
            else if (c < 0) { }
            else if (E("saldo")) { int d = NOVO(m->c[c].saldo) - m->c[c].saldo; PAGA(m, c, d, outros); }
            else if (E("torcida")) m->c[c].torcida = lim(NOVO(m->c[c].torcida), 1, 200);
            else if (E("reputacao")) m->c[c].rep = (uint8_t)lim(NOVO(m->c[c].rep), 1, 99);
            else if (E("moral_elenco")) { for (int k = 0; k < m->nj; k++) if (m->j[k].vive && m->j[k].clube == c) m->j[k].moral = (uint8_t)lim(NOVO(m->j[k].moral), 0, 100); }
#undef E
        }
        s = nx ? nx + 1 : NULL;
    }
}
static void acontece(Mundo *m, int q) {
    if (m->usuario < 0) return;
    for (int i = 0; i < cfg.nregra; i++) { const Regra *r = &cfg.regra[i];
        if (r->quando != q || (r->uma_vez && m->regra_feita[i]) || sorte(m, 100) >= r->chance || !cm_conta(m, r->se)) continue;
        m->regra_feita[i] = 1; cm_faz(m, r->faz); if (r->noticia[0]) cm_noticia(m, 0, "%s", r->noticia);
    }
}

/* ---- tabela ---- */
static int compara(const Mundo *m, const Comp *c, int k, const Posicao *a, const Posicao *b) {
    if (a->pts != b->pts) return a->pts > b->pts ? -1 : 1;
    for (int i = 0; i < c->ncrit; i++) { int x = 0, y = 0;
        switch (c->crit[i]) {
        case 0: x = a->v; y = b->v; break; case 1: x = a->gp - a->gc; y = b->gp - b->gc; break; case 2: x = a->gp; y = b->gp; break; case 4: x = -a->d; y = -b->d; break;
        case 3: for (int g = 0; g < m->ng; g++) { const Jogo *j = &m->g[g]; if (j->comp != k || !j->feito || j->fase) continue;
                if (j->casa == a->clube && j->fora == b->clube) { x += j->g[0]; y += j->g[1]; } else if (j->casa == b->clube && j->fora == a->clube) { x += j->g[1]; y += j->g[0]; } } break;
        default: break; }
        if (x != y) return x > y ? -1 : 1; }
    return m->c[a->clube].rep > m->c[b->clube].rep ? -1 : m->c[a->clube].rep < m->c[b->clube].rep ? 1 : a->clube - b->clube;
}
int cm_tabela(const Mundo *m, int k, int grupo, Posicao *o) {
    const EComp *e = &m->ec[k]; const Comp *c = &cfg.comp[k]; int n = 0; int16_t onde[MAXC]; memset(onde, -1, sizeof onde);
    for (int i = 0; i < e->n; i++) if (grupo < 0 || e->grupo[i] == grupo) { memset(&o[n], 0, sizeof *o); o[n].clube = e->clube[i]; onde[e->clube[i]] = (int16_t)n++; }
    for (int g = 0; g < m->ng; g++) { const Jogo *j = &m->g[g]; if (j->comp != k || !j->feito || j->fase) continue;
        for (int s = 0; s < 2; s++) { int q = onde[s ? j->fora : j->casa], x = j->g[s], y = j->g[!s]; Posicao *p; if (q < 0) continue; p = &o[q]; p->j++; p->gp = (int16_t)(p->gp + x); p->gc = (int16_t)(p->gc + y); if (x > y) { p->v++; p->pts = (int16_t)(p->pts + c->pv); } else if (x == y) { p->e++; p->pts = (int16_t)(p->pts + c->pe); } else { p->d++; p->pts = (int16_t)(p->pts + c->pd); } } }
    for (int i = 1; i < n; i++) for (int q = i; q > 0 && compara(m, c, k, &o[q], &o[q - 1]) < 0; q--) { Posicao t = o[q]; o[q] = o[q - 1]; o[q - 1] = t; }
    return n;
}
const char *cm_fase(const Mundo *m, const Jogo *g, char *o, int cap) {
    const char *f = g->grupo == 2 ? "Final" : g->grupo == 4 ? "Semifinal" : g->grupo == 8 ? "Quartas de final" : g->grupo == 16 ? "Oitavas de final" : g->grupo == 32 ? "16 avos de final" : "Fase inicial"; (void)m;
    if (!g->fase) { if (cfg.comp[g->comp].tipo == GRUPOS) snprintf(o, (size_t)cap, "Grupo %c, rodada %d", 'A' + g->grupo, g->rodada + 1); else snprintf(o, (size_t)cap, "Rodada %d", g->rodada + 1); }
    else snprintf(o, (size_t)cap, "%s%s", f, g->perna == 1 ? ", ida" : g->perna == 2 ? ", volta" : "");
    return o;
}
int cm_proximo(const Mundo *m, int c) { int b = -1; for (int i = 0; i < m->ng; i++) { const Jogo *g = &m->g[i]; if (!g->feito && (g->casa == c || g->fora == c) && (b < 0 || g->dia < m->g[b].dia)) b = i; } return b; }

/* ---- partida ---- */
static const Jogo *ida(const Mundo *m, const Jogo *g) { for (int i = 0; i < m->ng; i++) { const Jogo *a = &m->g[i]; if (a->comp == g->comp && a->fase == g->fase && a->chave == g->chave && a->perna == 1) return a; } return NULL; }
int cm_mata(const Mundo *m, const Jogo *g) { (void)m; return !g->fase || g->perna == 1 ? 0 : g->perna == 2 ? 2 : 1; }
void cm_soma(const Mundo *m, const Jogo *g, int s[2]) { const Jogo *a = g->perna == 2 ? ida(m, g) : NULL; s[0] = a ? a->g[1] : 0; s[1] = a ? a->g[0] : 0; }
static int vencedor(const Mundo *m, const Jogo *g) {                    /* do confronto: 0 casa, 1 fora, -1 empate */
    int s[2]; cm_soma(m, g, s); s[0] += g->g[0]; s[1] += g->g[1];
    if (s[0] != s[1]) return s[1] > s[0];
    if (g->perna == 2 && cfg.comp[g->comp].gol_fora) { const Jogo *a = ida(m, g); if (a && a->g[1] != g->g[1]) return g->g[1] > a->g[1]; }
    if (g->p[0] >= 0 && g->p[0] != g->p[1]) return g->p[1] > g->p[0];
    return -1;
}
int cm_empatado(const Mundo *m, const Jogo *g, int casa, int fora) { Jogo t = *g; t.g[0] = (int8_t)casa; t.g[1] = (int8_t)fora; t.p[0] = t.p[1] = -1; return vencedor(m, &t) < 0; }
static int poisson(Mundo *m, double l) { double p = exp(-l), s = p, u = azar(m); int k = 0; while (u > s && k < 9) { k++; p *= l / k; s += p; } return k; }
static void penaltis(Mundo *m, int p[2]) {
    int n = 0; p[0] = p[1] = 0;
    for (; n < 5; n++) { p[0] += azar(m) < .75; if (abs(p[0] - p[1]) > 5 - n) break; p[1] += azar(m) < .75; }
    while (p[0] == p[1]) { p[0] += azar(m) < .75; p[1] += azar(m) < .75; }
}
static int sorteia_autor(Mundo *m, int c, const double *peso) {
    double t = 0, x; const int16_t *e = m->c[c].esc; double w[14] = { 0 }; int n = 14;
    for (int i = 0; i < n; i++) if (e[i] >= 0) t += w[i] = peso[m->j[e[i]].pos] * (i > 10 ? .25 : 1) * (m->j[e[i]].at[6] + 40);
    x = azar(m) * t; for (int i = 0; i < n; i++) if ((x -= w[i]) <= 0 && w[i] > 0) return e[i];
    return e[10];
}
static void aplica(Mundo *m, int gi, const Sumula *s) {
    Jogo *g = &m->g[gi]; const Comp *cp = &cfg.comp[g->comp];
    g->feito = 1; g->wo = (uint8_t)s->wo; for (int i = 0; i < 2; i++) { g->g[i] = (int8_t)lim(s->g[i], 0, 99); g->p[i] = (int8_t)s->p[i]; }
    for (int l = 0; l < 2; l++) {
        int c = l ? g->fora : g->casa, x = g->g[l], y = g->g[!l], r = x > y ? 2 : x == y ? 1 : 0; Clube *k = &m->c[c]; int16_t em[24]; int ne = 0, u = USU(m, c);
        for (int i = 0; i < 11; i++) if (k->esc[i] >= 0) em[ne++] = k->esc[i];
        for (int i = 0; i < s->nsai && ne < 24; i++) if (s->sai[i] >= 0 && m->j[s->sai[i]].clube == c) em[ne++] = s->sai[i];       /* entraram do banco */
        for (int i = 0; i < m->nj; i++) {
            Jogador *j = &m->j[i]; int jogou = 0, n;
            if (!j->vive || j->clube != c) continue;
            for (int q = 0; q < ne; q++) jogou |= em[q] == i;
            if (jogou && !s->wo) {
                n = 60 + (r - 1) * 5 + sorte(m, 13) - 6 + (j->nivel - 700) / 60;
                for (int q = 0; q < s->ngol; q++) if (s->gol[q] == i) { if (s->gol_lado[q] == l) { j->gols++; j->cgols++; if (j->gcomp[g->comp] < 255) j->gcomp[g->comp]++; n += 10; } else n -= 10; }
                if (j->pos <= 1) n += y == 0 ? 6 : y > 2 ? -5 : 0;
                j->jogos++; j->cjogos++; j->nota = (uint16_t)(j->nota + lim(n, 30, 100));
                j->fisico = (uint8_t)lim(j->fisico - arred(m, (14 + azar(m) * 10) * CV(cansaco) / 100), 20, 100);
                j->moral = (uint8_t)lim(j->moral + (r == 2 ? CV(moral_vitoria) : r == 0 ? -CV(moral_derrota) : 0), 5, 100);
                if (azar(m) < .011 * (1 - .5 * nota_de(m, j, DURA)) * CV(lesoes) / 100 * (1 + (100 - j->fisico) / 60.0)) {
                    int d = 4 + (int)(azar(m) * azar(m) * 90); j->lesao = (int16_t)d;
                    if (u) { cm_noticia(m, 6, "%s se machucou e fica %d dias fora.", j->nome, d); acontece(m, R_LESAO); }
                }
            } else {
                if (j->suspenso) j->suspenso--;
                if (j->nivel > 650 || u) j->moral = (uint8_t)lim(j->moral - (cm_pode(j) && sorte(m, 2) ? CV(moral_reserva) : 0) + (r == 2), 5, 100);
            }
        }
        k->moral = (uint8_t)lim(k->moral + (r == 2 ? 4 : r == 0 ? -5 : 0), 5, 100); memmove(k->ult + 1, k->ult, 4); k->ult[0] = (uint8_t)r;
        k->torcida = lim(k->torcida + (r == 2 ? 1 : r == 0 && sorte(m, 2) ? -1 : 0), 1, k->capacidade / 1000 + 1);
        if (u && !s->wo) { m->seq_v = r == 2 ? m->seq_v + 1 : 0; m->seq_sv = r == 2 ? 0 : m->seq_sv + 1; ultimo.gp = x; ultimo.gc = y; }
        if (u) { int d = lim((cm_forca(m, c) - cm_forca(m, l ? g->casa : g->fora)) / 5 + (l ? -1 : 1), -4, 4);        /* ganhar do mais forte vale mais; perder do mais fraco pesa mais */
            m->confianca = lim(m->confianca + (r == 2 ? lim(3 - d / 2, 1, 5) : r == 1 ? -lim(d / 2, -1, 2) : -lim(2 + d / 2, 1, 4)) * CV(rigor_diretoria) / 100, 0, 100); }
    }
    for (int i = 0; i < s->namar; i++) if (s->amar[i] >= 0) { Jogador *j = &m->j[s->amar[i]]; j->cama++; if (++j->amarelos >= CV(amarelos_suspensao)) { j->amarelos = 0; j->suspenso = 1; if (USU(m, j->clube)) cm_noticia(m, 1, "%s levou o cart\xC3\xA3o que faltava e n\xC3\xA3o joga a pr\xC3\xB3xima.", j->nome); } }
    for (int i = 0; i < s->nverm; i++) if (s->verm[i] >= 0) { Jogador *j = &m->j[s->verm[i]]; j->cver++; j->suspenso = 1; }
    { Clube *k = &m->c[g->casa]; int pg = k->torcida * 1000, tk; const Clube *f = &m->c[g->fora]; pg = pg * (80 + f->rep / 2 + sorte(m, 20)) / 100; if (g->fase) pg = pg * 5 / 4; if (pg > k->capacidade) pg = k->capacidade; tk = (int)((int64_t)pg * CV(ingresso) / 1000);
      if (g->neutro) { PAGA(m, g->casa, tk / 2, bilheteria); PAGA(m, g->fora, tk / 2, bilheteria); } else PAGA(m, g->casa, tk, bilheteria); }
    if (USU(m, g->casa) || USU(m, g->fora)) {
        int l = USU(m, g->fora), x = g->g[l], y = g->g[!l]; Partida *p = &m->part[m->np++ % 400]; char f[48], pn[40] = "";
        p->ano = m->ano; p->dia = m->dia; p->comp = g->comp; p->casa = (uint8_t)!l; p->rival = l ? g->casa : g->fora; p->g[0] = (int8_t)x; p->g[1] = (int8_t)y; p->p[0] = g->p[l]; p->p[1] = g->p[!l];
        if (g->p[0] >= 0 && g->p[0] + g->p[1] > 0) snprintf(pn, sizeof pn, ", %d x %d nos p\xC3\xAAnaltis", g->p[0], g->p[1]);
        cm_noticia(m, 1, "%s %d x %d %s%s (%s, %s)", m->c[g->casa].nome, g->g[0], g->g[1], m->c[g->fora].nome, pn, cp->curto[0] ? cp->curto : cp->nome, cm_fase(m, g, f, sizeof f));
        acontece(m, x > y ? R_VITORIA : x == y ? R_EMPATE : R_DERROTA); acontece(m, R_JOGO);
    }
}
static void desempata(Mundo *m, Jogo *g, Sumula *s) {
    int w; if (!cm_mata(m, g)) return;
    { Jogo t = *g; t.g[0] = (int8_t)s->g[0]; t.g[1] = (int8_t)s->g[1]; t.p[0] = (int8_t)s->p[0]; t.p[1] = (int8_t)s->p[1]; w = vencedor(m, &t); }
    if (w < 0) penaltis(m, s->p);
}
void cm_simula(Mundo *m, int gi) {
    static const double GOL[8] = { 0, .25, .2, .3, .7, 1.2, 2.6, 1.7 }, CAR[8] = { .2, 1.3, 1.1, 1.4, .9, .6, .6, .5 };
    Jogo *g = &m->g[gi]; double a[2], d[2]; Sumula s; memset(&s, 0, sizeof s); s.p[0] = s.p[1] = -1;
    for (int l = 0; l < 2; l++) { cm_escala(m, l ? g->fora : g->casa, 0); setores(m, l ? g->fora : g->casa, &a[l], &d[l]); }
    for (int l = 0; l < 2; l++) {
        int c = l ? g->fora : g->casa, mando = g->neutro ? 0 : l ? -1 : 1; double x = 1.28 * CV(gols) / 100 * exp(.05 * (a[l] - d[!l]) + mando * .13 * CV(mando) / 100); const int16_t *e = m->c[c].esc;
        s.g[l] = poisson(m, x > 6 ? 6 : x);
        for (int i = 0; i < s.g[l] && s.ngol < 24; i++) { s.gol[s.ngol] = (int16_t)sorteia_autor(m, c, GOL); s.gol_lado[s.ngol++] = (int8_t)l; }
        for (int i = poisson(m, 1.9); i > 0 && s.namar < 12; i--) { int q = sorteia_autor(m, c, CAR), ja = 0; for (int z = 0; z < s.namar; z++) ja |= s.amar[z] == q; if (!ja) s.amar[s.namar++] = (int16_t)q; }
        if (azar(m) < .07) s.verm[s.nverm++] = (int16_t)sorteia_autor(m, c, CAR);
        for (int i = 11; i < 14 && s.nsai < 12; i++) if (e[i + sorte(m, 3) * 3] >= 0) s.sai[s.nsai++] = e[i];
    }
    desempata(m, g, &s); aplica(m, gi, &s);
}
void cm_resultado(Mundo *m, int gi, const Sumula *s0) { Sumula s = *s0; if (s.g[0] == s.g[1] || cm_mata(m, &m->g[gi]) == 2) desempata(m, &m->g[gi], &s); aplica(m, gi, &s); if (m->pend == gi) m->pend = -1; }

/* ---- fim de fase e de competição ---- */
static void campeao(Mundo *m, int k, int c, int v) {
    EComp *e = &m->ec[k]; const Comp *p = &cfg.comp[k]; e->campeao = c; e->vice = v; e->acabou = 1;
    for (int i = 0; i < m->nj; i++) if (m->j[i].vive && m->j[i].clube == c && m->j[i].jogos) m->j[i].titulos++;
    cm_noticia(m, 5, "%s \xC3\xA9 campe\xC3\xA3o: %s %d.", m->c[c].nome, p->nome, m->ano);
    if (USU(m, c)) { m->confianca = lim(m->confianca + 20, 0, 100); m->c[c].torcida = lim(m->c[c].torcida + 3, 1, m->c[c].capacidade / 1000 + 1); acontece(m, R_TITULO); }
}
static void premia(Mundo *m, int k) { EComp *e = &m->ec[k]; const Comp *p = &cfg.comp[k]; for (int i = 0; i < e->n && i < p->npremio; i++) if (e->ordem[i] >= 0) { int v = (int)((int64_t)p->premio[i] * CV(premios) / 100); PAGA(m, e->ordem[i], v, premio); if (v && USU(m, e->ordem[i])) { char b[32]; cm_noticia(m, 0, "Pr\xC3\xAAmio de %s pela campanha: %s.", cm_milhares(v, b, sizeof b), p->nome); } } }
static void anda_comp(Mundo *m, int k) {
    EComp *e = &m->ec[k]; const Comp *c = &cfg.comp[k]; int fal = 0; Posicao t[MAXC];
    if (e->acabou) return;
    for (int i = 0; i < m->ng; i++) fal += m->g[i].comp == k && !m->g[i].feito;
    if (fal) return;
    if (c->tipo == LIGA) { int n = cm_tabela(m, k, -1, t); for (int i = 0; i < n; i++) e->ordem[i] = t[i].clube; campeao(m, k, t[0].clube, t[1].clube); premia(m, k); return; }
    if (c->tipo == GRUPOS && !e->fase) {
        int n = cm_tabela(m, k, -1, t); int16_t cai[MAXC]; int nc = 0; for (int i = 0; i < n; i++) e->ordem[i] = t[i].clube;
        e->nvivos = 0;
        for (int p = 0; p < lim(c->passam, 1, MAXC); p++) for (int g = 0; g < e->grupos; g++) { int q = cm_tabela(m, k, g, t); if (p < q) e->vivos[e->nvivos++] = t[p].clube; }
        for (int i = 0; i < n; i++) { int v = 0; for (int q = 0; q < e->nvivos; q++) v |= e->vivos[q] == e->ordem[i]; if (!v) cai[nc++] = e->ordem[i]; }
        for (int i = 0; i < nc; i++) e->ordem[n - nc + i] = cai[i];     /* quem passou ainda disputa as primeiras colocações */
        if (e->nvivos < 2) { campeao(m, k, e->vivos[0], -1); premia(m, k); return; }
        sorteia_fase(m, k); return;
    }
    {   /* mata-mata: guarda quem passou; os eliminados ocupam as colocações de baixo para cima */
        int16_t pas[MAXC], cai[MAXC]; int np = 0, nc = 0, total;
        for (int i = 0; i < m->ng; i++) { const Jogo *g = &m->g[i]; int w; if (g->comp != k || g->fase != e->fase || g->perna == 1) continue; w = vencedor(m, g); if (w < 0) w = 0; pas[np++] = w ? g->fora : g->casa; cai[nc++] = w ? g->casa : g->fora; }
        por_rep(m, cai, nc); total = e->nvivos + np;
        { int16_t v[MAXC]; int nv = e->nvivos; memcpy(v, e->vivos, sizeof v); for (int i = 0; i < np; i++) v[nv++] = pas[i]; e->nvivos = nv; memcpy(e->vivos, v, sizeof v); }
        for (int i = 0; i < nc && total + i < MAXC; i++) e->ordem[total + i] = cai[i];
        if (e->nvivos == 1) { e->ordem[0] = e->vivos[0]; campeao(m, k, e->vivos[0], nc ? cai[0] : -1); premia(m, k); }
        else { int16_t resto[MAXC]; memcpy(resto, e->ordem, sizeof resto); sorteia_fase(m, k); for (int i = e->nvivos ? total : total; i < e->n; i++) e->ordem[i] = resto[i]; }
    }
}

/* ---- mercado ---- */
static int importancia(const Mundo *m, const Jogador *j) { int f = 0; for (int i = 0; i < m->nj; i++) f += m->j[i].vive && m->j[i].clube == j->clube && m->j[i].nivel > j->nivel; return f < 3 ? 160 : f < 8 ? 125 : f < 14 ? 105 : 85; }     /* os melhores custam mais */
int cm_pedido(const Mundo *m, int i) { const Jogador *j = &m->j[i]; if (j->clube < 0) return 0; return (int)((int64_t)cm_valor(m, j) * CV(preco_pedido) / 100 * (j->venda ? 80 : importancia(m, j)) / 100); }
static void transfere(Mundo *m, int i, int c, int valor, int salario, int anos) {
    Jogador *j = &m->j[i]; int de = j->clube; char b[32];
    if (de >= 0) PAGA(m, de, valor, vendas);
    if (c >= 0) PAGA(m, c, -valor, compras);
    j->clube = (int16_t)c; j->chegou = (uint16_t)m->ano; j->salario = salario; j->fim = (uint16_t)(m->ano + anos - 1); j->venda = 0; j->moral = (uint8_t)lim(j->moral + 10, 30, 100); j->numero = 0; numera(m);
    for (int p = 0; p < MAXO; p++) if (m->prop[p].vale && m->prop[p].jog == i) m->prop[p].vale = 0;
    if (USU(m, de) || USU(m, c) || j->nivel > 860) { if (de >= 0) cm_noticia(m, 2, "%s troca o %s pelo %s por %s.", j->nome, m->c[de].nome, m->c[c].nome, cm_milhares(valor, b, sizeof b)); else cm_noticia(m, 2, "%s, sem clube, assina com o %s.", j->nome, m->c[c].nome); }
}
static int quer_ir(const Mundo *m, const Jogador *j, int c, int *sal) {        /* 0 não aceita; sal = o mínimo que pede */
    int de = j->clube >= 0 ? m->c[j->clube].rep : lim((j->nivel / 10 - 55) * 23 / 10, 5, 98) - 15, dif = de - m->c[c].rep, s = cm_salario(m, j); if (j->clube >= 0 && j->salario > s) s = j->salario;
    if (dif > 0) s = s * (100 + dif * 12 / 10) / 100;
    *sal = s; return dif <= 40 || j->venda;
}
int cm_quer(const Mundo *m, int i, int *sal) {   /* o mínimo que ele pede para assinar com o usuário */
    const Jogador *j = &m->j[i]; if (m->usuario < 0) { *sal = 0; return 0; } if (j->clube == m->usuario) { int s = cm_salario(m, j); if (j->moral < 40) s = s * (140 - j->moral) / 100; *sal = s; return 1; }
    return quer_ir(m, j, m->usuario, sal);
}
static int segura(const Mundo *m, int i) {                              /* nenhum clube vende o penúltimo goleiro nem fica sem elenco */
    int c = m->j[i].clube, g = 0; if (c < 0) return 0; if (cm_elenco(m, c, NULL) <= ESC) return 1; if (m->j[i].pos) return 0;
    for (int k = 0; k < m->nj; k++) g += m->j[k].vive && m->j[k].clube == c && !m->j[k].pos; return g <= 2;
}
int cm_vende(const Mundo *m, int i) { return !segura(m, i); }
int cm_compra(Mundo *m, int i, int valor, int salario, int anos, char *r, int cap) {
    Jogador *j = &m->j[i]; int c = m->usuario, q = cm_pedido(m, i), s, livre = j->clube == LIVRE; char b[32];
#define DIZ(...) return snprintf(r, (size_t)cap, __VA_ARGS__), 0
    if (c < 0) DIZ("Voc\xC3\xAA est\xC3\xA1 sem clube.");
    if (!j->vive || j->clube == c || j->clube == FORA) DIZ("Esse jogador n\xC3\xA3o pode ser contratado.");
    if (!livre && !cm_janela(m, m->dia)) DIZ("A janela de transfer\xC3\xAAncias est\xC3\xA1 fechada.");
    if (cm_elenco(m, c, NULL) >= CV(elenco_maximo)) DIZ("O elenco est\xC3\xA1 cheio: o limite \xC3\xA9 %d.", CV(elenco_maximo));
    if (!livre && valor > m->c[c].saldo) DIZ("N\xC3\xA3o h\xC3\xA1 dinheiro em caixa para essa oferta.");
    if (segura(m, i)) DIZ("O %s n\xC3\xA3o vende: ficaria sem ningu\xC3\xA9m para a posi\xC3\xA7\xC3\xA3o.", m->c[j->clube].nome);
    if (!livre && valor < q) { if (valor < q * 7 / 10) DIZ("O %s nem respondeu. A oferta est\xC3\xA1 longe do valor.", m->c[j->clube].nome); DIZ("O %s recusou, mas aceita conversar por %s.", m->c[j->clube].nome, cm_milhares(q, b, sizeof b)); }
    if (!quer_ir(m, j, c, &s)) DIZ("%s n\xC3\xA3o quer jogar aqui agora.", j->nome);
    if (salario < s) DIZ("%s pede pelo menos %s por m\xC3\xAAs.", j->nome, cm_milhares(s, b, sizeof b));
    transfere(m, i, c, livre ? 0 : valor, salario, lim(anos, 1, CV(contrato_maximo))); acontece(m, R_COMPRA);
    return snprintf(r, (size_t)cap, "%s \xC3\xA9 do %s!", j->nome, m->c[c].nome), 1;
}
int cm_renova(Mundo *m, int i, int salario, int anos, char *r, int cap) {
    Jogador *j = &m->j[i]; int s = cm_salario(m, j); char b[32]; if (j->moral < 40) s = s * (140 - j->moral) / 100;
    if (!USU(m, j->clube)) DIZ("Ele n\xC3\xA3o \xC3\xA9 do seu clube.");
    if (cm_idade(m, j) >= CV(idade_parada) + 3) DIZ("%s pensa em parar e n\xC3\xA3o quer renovar.", j->nome);
    if (j->moral < 20) DIZ("%s est\xC3\xA1 insatisfeito e n\xC3\xA3o quer renovar.", j->nome);
    if (salario < s) DIZ("%s pede pelo menos %s por m\xC3\xAAs.", j->nome, cm_milhares(s, b, sizeof b));
    j->salario = salario; j->fim = (uint16_t)(m->ano + lim(anos, 1, CV(contrato_maximo)) - 1 + (j->fim > m->ano ? 0 : 1)); j->moral = (uint8_t)lim(j->moral + 8, 0, 100); if (j->fim > m->ano + CV(contrato_maximo)) j->fim = (uint16_t)(m->ano + CV(contrato_maximo));
    return snprintf(r, (size_t)cap, "%s renovou at\xC3\xA9 o fim de %d.", j->nome, j->fim), 1;
}
int cm_multa(const Mundo *m, int i) { const Jogador *j = &m->j[i]; int meses = (j->fim - m->ano) * 12 + lim(12 - m->dia / 30, 1, 12); return j->salario * meses / 2; }
int cm_dispensa(Mundo *m, int i, char *r, int cap) {
    Jogador *j = &m->j[i]; int v = cm_multa(m, i); char b[32];
    if (!USU(m, j->clube)) DIZ("Ele n\xC3\xA3o \xC3\xA9 do seu clube.");
    if (cm_elenco(m, j->clube, NULL) <= CV(elenco_minimo)) DIZ("O elenco n\xC3\xA3o pode ter menos de %d jogadores.", CV(elenco_minimo));
    if (v > m->c[j->clube].saldo) DIZ("Falta dinheiro para a rescis\xC3\xA3o: %s.", cm_milhares(v, b, sizeof b));
    PAGA(m, j->clube, -v, outros); j->clube = LIVRE; j->numero = 0; j->venda = 0; for (int p = 0; p < MAXO; p++) if (m->prop[p].jog == i) m->prop[p].vale = 0;
    return snprintf(r, (size_t)cap, "%s foi dispensado. Rescis\xC3\xA3o: %s.", j->nome, cm_milhares(v, b, sizeof b)), 1;
}
int cm_responde(Mundo *m, int p, int aceita, char *r, int cap) {
    Proposta *o = &m->prop[p]; Jogador *j; int s;
    if (p < 0 || p >= MAXO || !o->vale) DIZ("Essa proposta n\xC3\xA3o vale mais.");
    j = &m->j[o->jog]; if (!aceita) { o->vale = 0; if (o->valor > cm_valor(m, j) * 14 / 10 && j->moral > 25) j->moral = (uint8_t)(j->moral - 6); return snprintf(r, (size_t)cap, "Proposta recusada."), 1; }
    if (cm_elenco(m, m->usuario, NULL) <= CV(elenco_minimo)) DIZ("O elenco n\xC3\xA3o pode ter menos de %d jogadores.", CV(elenco_minimo));
    if (m->c[o->clube].saldo < o->valor) { o->vale = 0; DIZ("O %s ficou sem dinheiro e desistiu.", m->c[o->clube].nome); }
    quer_ir(m, j, o->clube, &s); transfere(m, o->jog, o->clube, o->valor, s, 1 + sorte(m, 3) + 1); acontece(m, R_VENDA);
    return snprintf(r, (size_t)cap, "%s foi vendido ao %s.", j->nome, m->c[j->clube].nome), 1;
}
static void convida(Mundo *m) {         /* clubes para quem está sem emprego: os mais modestos primeiro */
    m->nconv = 0; for (int t = 0; t < 400 && m->nconv < 3; t++) { int c = sorte(m, m->nc), ja = m->c[c].divisao < 0 || m->c[c].rep > 45 + t / 8 || c == m->demitido - 1; for (int i = 0; i < m->nconv; i++) ja |= m->convite[i] == c; if (!ja) m->convite[m->nconv++] = (int16_t)c; }
}
int cm_assume(Mundo *m, int k, char *r, int cap) {
    if (k < 0 || k >= m->nconv) DIZ("Esse convite n\xC3\xA3o vale mais.");
    m->usuario = m->convite[k]; m->nconv = 0; m->demitido = 0; m->confianca = CV(confianca_inicial); m->seq_v = m->seq_sv = 0; memset(&m->mes, 0, sizeof m->mes); memset(&m->anoc, 0, sizeof m->anoc); memset(m->prop, 0, sizeof m->prop);
    cm_escala(m, m->usuario, 1); monta_metas(m); cm_noticia(m, 3, "%s apresenta o novo t\xC3\xA9" "cnico.", m->c[m->usuario].nome); acontece(m, R_INICIO);
    return snprintf(r, (size_t)cap, "Bem-vindo ao %s!", m->c[m->usuario].nome), 1;
}
static void mercado_do_dia(Mundo *m) {
    int janela = cm_janela(m, m->dia), vezes = arred(m, m->nc * (janela ? .16 : .03) * CV(mercado) / 100);
    while (vezes-- > 0) {
        int c = sorte(m, m->nc), n, pos, melhor = -1; int16_t e[120]; Clube *k = &m->c[c]; double bv = 0; uint8_t p11[11]; int pior;
        if (USU(m, c)) continue;
        n = cm_elenco(m, c, e); if (n >= CV(elenco_maximo) - 2) continue;
        cm_escala(m, c, 1); posicoes(k, p11); { int q = 0; double w = 1e9; for (int i = 0; i < 11; i++) { double v = k->esc[i] < 0 ? 0 : m->j[k->esc[i]].nivel * cm_encaixe(m->j[k->esc[i]].pos, p11[i]) / 100.0 + sorte(m, 90); if (v < w) { w = v; q = i; } } pos = p11[q]; pior = k->esc[q] < 0 ? 0 : m->j[k->esc[q]].nivel; }
        for (int t = 0; t < 260; t++) {
            int i = sorte(m, m->nj), pr, s; const Jogador *j = &m->j[i]; double v;
            if (!j->vive || j->pos != pos || j->clube == c || j->clube == FORA || j->nivel < pior - 20 || (j->clube >= 0 && (!janela || j->chegou == m->ano)) || USU(m, j->clube)) continue;
            if (segura(m, i)) continue;
            pr = cm_pedido(m, i); if (pr > k->saldo * 6 / 10 || !quer_ir(m, j, c, &s) || s > (k->receita + 1) / 4) continue;
            v = j->nivel + (30 - cm_idade(m, j)) * 6 - pr / (k->saldo / 100.0 + 1); if (melhor < 0 || v > bv) { bv = v; melhor = i; }
        }
        if (melhor >= 0) { int s; quer_ir(m, &m->j[melhor], c, &s); transfere(m, melhor, c, cm_pedido(m, melhor), s, 2 + sorte(m, 3)); }
    }
    if (janela && m->usuario >= 0) for (int i = 0; i < m->nj; i++) {      /* propostas pelos jogadores do usuário */
        const Jogador *j = &m->j[i]; int c, v, s, vaga = -1, ja = 0;
        if (!j->vive || j->clube != m->usuario || (j->chegou == m->ano && !j->venda) || azar(m) > (j->venda ? .09 : j->nivel > 700 ? .0035 : .001) * CV(mercado) / 100) continue;
        c = sorte(m, m->nc); v = (int)(cm_valor(m, j) * (j->venda ? .75 + azar(m) * .35 : 1 + azar(m) * .6));
        for (int p = 0; p < MAXO; p++) { if (!m->prop[p].vale) vaga = p; else ja |= m->prop[p].jog == i && m->prop[p].clube == c; }
        if (c == m->usuario || ja || vaga < 0 || v > m->c[c].saldo || !quer_ir(m, j, c, &s) || m->c[c].rep + 25 < j->nivel / 10 - 20) continue;
        m->prop[vaga] = (Proposta){ (int16_t)i, (int16_t)c, v, m->dia + 7, 1 }; { char b[32]; cm_noticia(m, 2, "O %s oferece %s por %s.", m->c[c].nome, cm_milhares(v, b, sizeof b), j->nome); }
    }
    for (int p = 0; p < MAXO; p++) if (m->prop[p].vale && m->prop[p].ate < m->dia) m->prop[p].vale = 0;
}

/* ---- passagem do tempo ---- */
static void evolui(Mundo *m) {          /* uma vez por mês */
    for (int i = 0; i < m->nj; i++) {
        Jogador *j = &m->j[i]; int id, novo; double d = 0, profi; if (!j->vive) continue;
        id = cm_idade(m, j); profi = nota_de(m, j, PROFI);
        if (id < CV(auge_inicio)) d = (1 + .4 * nota_de(m, j, APRENDE) + .15 * profi) * (j->pot - j->nivel) * .021 * (1 + j->jogos * .012 * CV(peso_minutos) / 100) * CV(crescimento) / 100;
        else if (id > CV(auge_fim)) d = -(1 - .35 * profi) * (1.1 + (id - CV(auge_fim)) * .55) * CV(queda) / 100;
        d += (azar(m) - .5) * 5 * (1 - .4 * profi) * CV(acaso_evolucao) / 100; if (d > 0 && j->nivel >= j->pot) d *= .3;
        novo = lim(j->nivel + arred(m, d), 80, 990); d = novo - j->nivel; j->nivel = (uint16_t)novo;
        for (int k = 0; k < NAT; k++) { double x = d * .13; if (id > CV(auge_fim) && (k == 4 || k == 5 || k == 2)) x *= 1.8; else if (id > CV(auge_fim) && (k == 11 || k == 10)) x *= .4; j->at[k] = (uint8_t)lim(j->at[k] + arred(m, x), 0, 127); }
    }
}
static void fecha_mes(Mundo *m) {
    for (int c = 0; c < m->nc; c++) {
        int f = cm_folha(m, c), cota = 0; for (int k = 0; k < cfg.ncomp; k++) for (int i = 0; i < m->ec[k].n; i++) if (m->ec[k].clube[i] == c) cota += cfg.comp[k].cota;
        PAGA(m, c, m->c[c].receita + (int)((int64_t)cota * CV(premios) / 100), cotas); PAGA(m, c, -f, salarios);
        if (!USU(m, c) && m->c[c].saldo < 0) { int16_t e[120]; int n = cm_elenco(m, c, e), b = -1; for (int i = 0; i < n; i++) if (b < 0 || m->j[e[i]].nivel > m->j[b].nivel) b = e[i]; if (b >= 0) m->j[b].venda = 1; m->c[c].saldo += f / 3; }
    }
    if (m->usuario >= 0 && m->c[m->usuario].saldo < 0) { m->confianca = lim(m->confianca - 8, 0, 100); cm_noticia(m, 3, "O caixa est\xC3\xA1 no vermelho e a diretoria cobra provid\xC3\xAAncias."); }
    evolui(m); acontece(m, R_MES);
}
static void fecha_temporada(Mundo *m) {
    Temporada *h = &m->hist[m->nh % MAXH]; int art = -1; memset(h, 0, sizeof *h); h->ano = m->ano; h->clube = (int16_t)m->usuario;
    for (int k = 0; k < MAXK; k++) { h->campeao[k] = k < cfg.ncomp ? (int16_t)m->ec[k].campeao : -1; for (int i = 0; k < cfg.ncomp && i < m->ec[k].n; i++) if (m->ec[k].ordem[i] == m->usuario && m->usuario >= 0) h->pos[k] = (int8_t)(i + 1); }
    for (int i = 0; i < m->ng; i++) { const Jogo *g = &m->g[i]; int l = g->fora == m->usuario, x, y; if (m->usuario < 0 || !g->feito || (g->casa != m->usuario && !l)) continue; x = g->g[l]; y = g->g[!l]; h->gp = (int16_t)(h->gp + x); h->gc = (int16_t)(h->gc + y); if (x > y) h->v++; else if (x == y) h->e++; else h->d++; }
    for (int i = 0; i < m->nj; i++) if (m->j[i].vive && m->j[i].gols && (art < 0 || m->j[i].gols > m->j[art].gols)) art = i;
    if (art >= 0) { snprintf(h->artilheiro, sizeof h->artilheiro, "%s", m->j[art].nome); h->artilheiro_gols = (int16_t)m->j[art].gols; cm_noticia(m, 5, "%s termina como artilheiro do ano, com %d gols.", m->j[art].nome, m->j[art].gols); }
    m->nh++; m->fim_temp = 1;
    if (m->usuario < 0) return;
    for (int i = 0; i < m->nmeta; i++) {
        MetaViva *v = &m->meta[i]; const EComp *e = v->comp >= 0 ? &m->ec[v->comp] : NULL; int pos = 99, ok; if (v->estado) continue;
        for (int q = 0; e && q < e->n; q++) if (e->ordem[q] == m->usuario) pos = q + 1;
        ok = v->tipo == 0 ? pos <= v->valor : v->tipo == 1 ? e && e->campeao == m->usuario : v->tipo == 2 ? e && pos <= e->n - cfg.comp[v->comp].desce : m->c[m->usuario].saldo >= 0;
        v->estado = ok ? 1 : -1; m->confianca = lim(m->confianca + (ok ? v->premio : -v->punicao), 0, 100);
        cm_noticia(m, 3, ok ? "Objetivo cumprido: %s." : "Objetivo n\xC3\xA3o cumprido: %s.", v->texto);
    }
    acontece(m, R_TEMPORADA);
}
static void demite(Mundo *m) {
    cm_noticia(m, 3, "O %s demite o t\xC3\xA9" "cnico.", m->c[m->usuario].nome); m->demitido = m->usuario + 1; m->usuario = -1; m->pend = -1; m->nmeta = 0; memset(m->prop, 0, sizeof m->prop); convida(m);
}
int cm_dia(Mundo *m) {
    int parou = 0, nn = m->nn, d, me0, me1, sem, tudo = 1, fez[MAXK] = { 0 };
    if (m->fim_temp) return ACABOU_TEMPORADA;
    if (!m->dia && !m->c[0].posforma) { m->c[0].posforma = 1; acontece(m, R_INICIO); }
    if (m->usuario >= 0) for (int i = 0; i < m->ng; i++) if (!m->g[i].feito && m->g[i].dia <= m->dia && (m->g[i].casa == m->usuario || m->g[i].fora == m->usuario)) { m->pend = i; return TEM_JOGO; }
    m->pend = -1;
    for (int i = 0; i < m->ng; i++) if (m->g[i].dia <= m->dia) { if (!m->g[i].feito) cm_simula(m, i); if (m->g[i].dia == m->dia) fez[m->g[i].comp] = 1; }
    for (int k = 0; k < cfg.ncomp; k++) { if (fez[k]) anda_comp(m, k); tudo &= m->ec[k].acabou; }
    mercado_do_dia(m); numera(m);
    for (int i = 0; i < m->nj; i++) { Jogador *j = &m->j[i]; if (!j->vive) continue; { double q = nota_de(m, j, DESCANSA); j->fisico = (uint8_t)lim(j->fisico + 5 + (q ? arred(m, 2 * q) : 0), 0, 100); } if (j->lesao > 0 && !--j->lesao && USU(m, j->clube)) cm_noticia(m, 6, "%s est\xC3\xA1 recuperado.", j->nome); if (j->moral > 60 && !sorte(m, 14)) j->moral--; else if (j->moral < 60 && !sorte(m, 10)) j->moral++; }
    cm_data(m, m->dia, &d, &me0, NULL, &sem); m->dia++; cm_data(m, m->dia, &d, &me1, NULL, NULL);
    if (sem == 6) acontece(m, R_SEMANA);
    if (me0 != me1) { fecha_mes(m); memset(&m->mes, 0, sizeof m->mes); if (m->usuario < 0) convida(m); }
    if (m->usuario >= 0 && m->confianca < CV(confianca_minima) && CV(confianca_minima)) { demite(m); return PARE; }
    if (tudo && m->dia >= cfg.duracao) { fecha_temporada(m); if (m->usuario >= 0 && m->confianca < CV(confianca_minima)) demite(m); return ACABOU_TEMPORADA; }
    for (int i = nn; i < m->nn; i++) parou |= m->nt[i % MAXN].tipo == 2 && strstr(m->nt[i % MAXN].txt, " oferece ") != NULL;
    return parou || (m->usuario < 0 && me0 != me1) ? PARE : PASSOU;
}
void cm_proxima(Mundo *m) {
    int16_t e[120];
    /* sobe e desce: troca só entre ligas que existem no projeto */
    { static int16_t vai[MAXK][MAXC]; int nv[MAXK]; memset(nv, 0, sizeof nv);
      for (int k = 0; k < cfg.ncomp; k++) { const Comp *c = &cfg.comp[k]; EComp *q = &m->ec[k]; uint8_t sai[MAXC] = { 0 }; int n = 0;
        if (c->tipo != LIGA || q->n < 2) continue;
        for (int i = 0; i < q->n; i++) { int x = q->ordem[i], p = i < c->sobe && c->sobe_para >= 0 ? c->sobe_para : i >= q->n - c->desce && c->desce_para >= 0 ? c->desce_para : -1; if (p < 0 || cfg.comp[p].tipo != LIGA) continue; vai[p][nv[p]++] = (int16_t)x; sai[x] = 1; if (USU(m, x)) { cm_noticia(m, 5, i < c->sobe ? "Acesso garantido: %s na pr\xC3\xB3xima temporada!" : "Rebaixado: %s na pr\xC3\xB3xima temporada.", cfg.comp[p].nome); acontece(m, i < c->sobe ? R_ACESSO : R_QUEDA); } }
        for (int i = 0; i < q->n; i++) if (!sai[q->clube[i]]) q->clube[n++] = q->clube[i];
        q->n = n; }
      for (int k = 0; k < cfg.ncomp; k++) for (int i = 0; i < nv[k] && m->ec[k].n < MAXC; i++) m->ec[k].clube[m->ec[k].n++] = vai[k][i]; }
    for (int c = 0; c < m->nc; c++) {   /* reputação e receita acompanham o ano */
        Clube *k = &m->c[c]; int d = k->divisao, alvo = k->rep, velho = k->rep; if (d >= 0) { const EComp *q = &m->ec[d]; int n = 0; for (int i = 0; i < MAXC && q->ordem[i] != c; i++) n++; alvo = lim(k->rep + 6 - n * 12 / (cfg.comp[d].nclube > 1 ? cfg.comp[d].nclube : 20), 5, 98); }
        for (int q = 0; q < cfg.ncomp; q++) if (m->ec[q].campeao == c) alvo = lim(alvo + 3, 5, 98);
        k->rep = (uint8_t)lim((k->rep * 2 + alvo) / 3, 5, 98); k->receita = (int)(k->receita * (1 + (k->rep - velho) * .02));
    }
    m->ano++; m->temporada++; m->base = comeco(m->ano); m->dia = 0;
    for (int i = 0; i < m->nj; i++) {
        Jogador *j = &m->j[i]; int id, para; if (!j->vive) continue;
        id = cm_idade(m, j); para = id >= CV(idade_parada) && sorte(m, 100) < CV(chance_parada) * (1 + (id - CV(idade_parada)) / 2); if (id > 42) para = 1;
        if (j->clube == LIVRE && (id > 30 || j->nivel < 550 || !sorte(m, 3))) para = 1;                       /* ninguém contratou: deixa o futebol */
        if (para) {
            if (USU(m, j->clube) || j->cgols > 80 || j->cjogos > 250) { Lenda *l = &m->lenda[m->nl++ % 80]; snprintf(l->nome, sizeof l->nome, "%s", j->nome); l->clube = j->clube; l->jogos = j->cjogos; l->gols = j->cgols; l->ano = m->ano - 1; }
            if (USU(m, j->clube)) cm_noticia(m, 2, "%s encerra a carreira aos %d anos.", j->nome, id);
            j->vive = 0; j->clube = FORA; continue;
        }
        if (j->clube >= 0 && j->fim < m->ano) {
            int fica = !USU(m, j->clube) && sorte(m, 100) < (j->nivel > 600 ? 82 : 55) && (id < 34 || sorte(m, 2));
            if (fica) { j->fim = (uint16_t)(m->ano + (id > 31 ? 0 : sorte(m, 3))); j->salario = cm_salario(m, j); }
            else { if (USU(m, j->clube)) cm_noticia(m, 2, "%s fica sem contrato e deixa o clube.", j->nome); j->clube = LIVRE; j->numero = 0; }
        }
        j->jogos = j->gols = j->cama = j->cver = j->nota = 0; j->amarelos = 0; j->suspenso = 0; j->fisico = 100; j->lesao = (int16_t)lim(j->lesao - 30, 0, 400); memset(j->gcomp, 0, sizeof j->gcomp);
    }
    for (int c = 0; c < m->nc; c++) {
        int n = arred(m, CV(juvenis)), q; char b[142] = ""; int nb = 0;
        for (int i = 0; i < n && cm_elenco(m, c, NULL) < CV(elenco_maximo) + 4; i++) { int k = revela(m, c, -1, lim(CV(idade_juvenil) + sorte(m, 3) - 1, 15, 20), m->c[c].rep); if (k >= 0 && USU(m, c) && nb < 90) nb += snprintf(b + nb, sizeof b - (size_t)nb, "%s%s", nb ? ", " : "", m->j[k].nome); }
        if (nb) cm_noticia(m, 4, "Sobem da base: %s.", b);
        completa(m, c);
        q = cm_elenco(m, c, e);
        if (!USU(m, c)) {
            while (q > CV(elenco_maximo) - 3) { int p = -1; for (int i = 0; i < q; i++) if ((p < 0 || m->j[e[i]].nivel + (cm_idade(m, &m->j[e[i]]) < 21 ? 150 : 0) < m->j[p].nivel + (cm_idade(m, &m->j[p]) < 21 ? 150 : 0)) && (m->j[e[i]].pos || q > 30)) p = e[i]; if (p < 0) break; m->j[p].clube = LIVRE; m->j[p].numero = 0; q = cm_elenco(m, c, e); }
            completa(m, c); { int alvo = cm_folha(m, c) * 3; m->c[c].saldo = (m->c[c].saldo + alvo) / 2; m->c[c].receita = (m->c[c].receita * 3 + (int)(cm_folha(m, c) * .9 * CV(receita) / 100)) / 4; }
            m->c[c].tatica = 0; cm_escala(m, c, 1);
        }
    }
    memset(&m->anoc, 0, sizeof m->anoc); memset(&m->mes, 0, sizeof m->mes); memset(m->prop, 0, sizeof m->prop); m->c[0].posforma = 0;
    if (m->usuario < 0) convida(m); else m->confianca = (m->confianca * 2 + CV(confianca_inicial)) / 3;
    numera(m); monta_temporada(m, 0); if (m->usuario >= 0) cm_escala(m, m->usuario, 0);
    cm_noticia(m, 0, "Come\xC3\xA7" "a a temporada %d.", m->ano);
}
