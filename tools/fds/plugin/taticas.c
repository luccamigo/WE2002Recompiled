/* Táticas: cada time tem a inicial e oito atalhos (L2 + seta), todos completos: forma com e sem a bola, estilo e ordens
 * de cada jogador de linha. Vêm do pacote ([tatica] e [atalho]); o que o jogador muda na tela do jogo fica guardado por
 * clube e passa na frente. Quem põe em campo é gameplay.c; a tela é taticas_tela.c.
 *
 * [atalho] times = vagas ; seta = 1 cima, 2 direita, 4 baixo, 8 esquerda, somados na diagonal ; nome ; campos de [tatica]
 * [tatica] e [atalho]: ordens_com, ordens_sem, marca = dez números na ordem da formação */
#include "fds.h"
#include "taticas.h"
#include "motor_jogo.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

const FdsTaticaCampo fds_tatica_campo[TA_CAMPOS] = {
    { "mentalidade", 0, 5, 1 }, { "linha_defesa", -15, 25, 5 }, { "avanco_ataque", -25, 15, 5 }, { "largura", 40, 140, 10 },
    { "compactacao", 50, 250, 10 }, { "marcacao", 40, 400, 20 }, { "pressao", 0, 5, 1 },
};
const uint8_t fds_tatica_seta[9] = { 0, 1, 3, 2, 6, 4, 12, 8, 9 };    /* cima e o resto no sentido do relógio */

/* formações prontas: dez casas x, y, as mesmas do Studio (formation-types.ts) e mais duas */
static const struct { const char *nome; uint8_t d[20]; } pronta[] = {
    { "4-4-2", { 10,38, 10,66, 14,22, 14,82, 21,42, 21,62, 28,24, 28,80, 42,40, 42,64 } },
    { "4-3-3", { 10,38, 10,66, 14,22, 14,82, 20,52, 32,38, 32,66, 39,27, 39,77, 43,52 } },
    { "4-2-3-1", { 10,38, 10,66, 14,22, 14,82, 21,42, 21,62, 28,24, 28,80, 32,52, 43,52 } },
    { "3-5-2", { 10,38, 10,52, 10,66, 21,42, 21,62, 28,24, 28,80, 32,52, 42,40, 42,64 } },
    { "5-3-2", { 10,38, 10,52, 10,66, 14,22, 14,82, 21,42, 21,62, 32,52, 42,40, 42,64 } },
    { "4-2-4", { 10,38, 10,66, 14,22, 14,82, 22,42, 22,62, 39,27, 39,77, 42,42, 42,62 } },
    { "5-4-1", { 10,38, 10,52, 10,66, 14,22, 14,82, 21,42, 21,62, 28,24, 28,80, 42,52 } },
};
#define NPRONTA ((int)(sizeof pronta / sizeof *pronta))
#define G TA_GERAL
/* o ponto de partida de cada atalho que o projeto não definiu: mentalidade, linha, ataque, largura, compactação, marcação, pressão */
static const struct { const char *nome; int8_t forma; int16_t e[TA_CAMPOS]; } de_fabrica[9] = {
    { "Inicial", -1, { G, G, G, G, G, G, G } },
    { "Ataque total", 5, { 5, 10, 5, 110, 100, 100, 2 } },
    { "Press\xC3\xA3o alta", -1, { 4, 15, 0, 100, 130, 160, 3 } },
    { "Contra-ataque", -1, { 3, -5, 10, 100, 80, 120, 0 } },
    { "Segurar o resultado", -1, { 2, -5, -5, 90, 120, 160, 0 } },
    { "Fechar o time", 6, { 1, -10, -10, 80, 140, 140, 0 } },
    { "Cinco atr\xC3\xA1s", 4, { 2, -5, 0, 90, 120, 120, 0 } },
    { "Posse de bola", -1, { 3, 5, -5, 110, 140, 100, 1 } },
    { "Jogo pelas pontas", -1, { 4, 5, 0, 130, 90, 100, 1 } },
};

typedef struct { uint32_t versao; FdsTatica t[9]; } Guardado;
#define VERSAO 0x31544146u
static FdsTatica ta[2][9]; static int ativa[2], de[2] = { -1, -1 }, relido;
static FdsTaticaAviso aviso;

static int cabe(int x, int a, int b) { return x < a ? a : x > b ? b : x; }
static void le(FdsTatica *k, const FdsSec *s) {
    static const char *const forma[2] = { "sem_bola", "com_bola" }, *const ordem[2] = { "ordens_sem", "ordens_com" }; int q[20];
    for (int i = 0; i < TA_CAMPOS; i++) { int x = fds_num(s, fds_tatica_campo[i].nome, G); k->e[i] = (int16_t)(x == G ? G : cabe(x, fds_tatica_campo[i].min, fds_tatica_campo[i].max)); }
    k->forma = -1; k->tem = 0;
    for (int i = 0; i < NPRONTA; i++) if (!strcmp(fds_txt(s, "forma", ""), pronta[i].nome)) k->forma = (int8_t)i;
    for (int f = 0; f < 2; f++) {
        if (fds_lista(fds_txt(s, forma[f], ""), q, 20) == 20) { for (int i = 0; i < 20; i++) k->d[f][i] = (uint8_t)cabe(q[i], 0, i & 1 ? 104 : 48); k->tem |= (uint8_t)(1 << f); }
        if (fds_lista(fds_txt(s, ordem[f], ""), q, 10) == 10) for (int i = 0; i < 10; i++) k->ordem[f][i] = (uint8_t)cabe(q[i], 0, 4);
    }
    if (fds_lista(fds_txt(s, "marca", ""), q, 10) == 10) for (int i = 0; i < 10; i++) k->marca[i] = (uint8_t)cabe(q[i], 0, 9);
}
static int do_time(const FdsSec *s, int vaga) { int q[8], n = fds_lista(fds_txt(s, "times", ""), q, 8); while (n--) if (q[n] == vaga) return 1; return 0; }
static void do_projeto(int vaga, int k, FdsTatica *o) {
    const FdsSec *s;
    memset(o, 0, sizeof *o); snprintf(o->nome, sizeof o->nome, "%s", de_fabrica[k].nome); o->forma = de_fabrica[k].forma; memcpy(o->e, de_fabrica[k].e, sizeof o->e);
    for (int n = 0; (s = fds_acha(k ? "atalho" : "tatica", n)) != NULL; n++)
        if (do_time(s, vaga) && (!k || fds_num(s, "seta", 0) == fds_tatica_seta[k])) { le(o, s); snprintf(o->nome, sizeof o->nome, "%s", fds_txt(s, "nome", o->nome)); }
}
static const char *arquivo_de(int vaga) {      /* pelo nome do clube: a vaga pode mudar quando o projeto muda */
    static char b[32]; const char *n = fds_nome_clube(vaga); uint32_t h = 2166136261u;
    if (!n) { snprintf(b, sizeof b, "tatica-vaga%d.dat", vaga); return b; }
    while (*n) h = (h ^ (uint8_t)*n++) * 16777619u;
    snprintf(b, sizeof b, "tatica-%08x.dat", h); return b;
}
static const char *arquivo(int t) { return arquivo_de(r8(TIMES + t)); }
static int certa(const FdsTatica *k) {   /* arquivo do disco: nada fora da faixa entra */
    if (!memchr(k->nome, 0, sizeof k->nome) || k->tem > 3 || k->forma < -1 || k->forma >= NPRONTA) return 0;
    for (int i = 0; i < TA_CAMPOS; i++) if (k->e[i] != G && (k->e[i] < fds_tatica_campo[i].min || k->e[i] > fds_tatica_campo[i].max)) return 0;
    for (int i = 0; i < 20; i++) if (k->d[0][i] > (i & 1 ? 104 : 48) || k->d[1][i] > (i & 1 ? 104 : 48)) return 0;
    for (int i = 0; i < 10; i++) if (k->ordem[0][i] > 4 || k->ordem[1][i] > 4 || k->marca[i] > 9) return 0;
    return 1;
}
static void carrega_time(int t) {
    uint32_t n = 0; Guardado *g = NULL;
    for (int k = 0; k < 9; k++) do_projeto(r8(TIMES + t), k, &ta[t][k]);
    if (fds_fifa() && (g = (Guardado *)fds_guardado_le(arquivo(t), &n)) != NULL && n == sizeof *g && g->versao == VERSAO)
        for (int k = 0; k < 9; k++) if (g->t[k].mexida && certa(&g->t[k])) ta[t][k] = g->t[k];
    free(g); de[t] = r8(TIMES + t); ativa[t] = 0;
}
void fds_tatica_nomes(int vaga, char nome[9][28]) {     /* sem time em campo: os nomes dos atalhos deste clube */
    uint32_t n = 0; FdsTatica x; Guardado *g = (Guardado *)fds_guardado_le(arquivo_de(vaga), &n); int ok = g && n == sizeof *g && g->versao == VERSAO;
    for (int k = 0; k < 9; k++) { do_projeto(vaga, k, &x); memcpy(nome[k], ok && g->t[k].mexida && certa(&g->t[k]) ? g->t[k].nome : x.nome, 28); }
    free(g); if (fds_motor_versao()) fds_motor_nomes(vaga, nome);
}
static void confere(void) { for (int t = 0; t < 2; t++) if (relido || de[t] != r8(TIMES + t)) carrega_time(t); relido = 0; }

/* cada jogador vai para a casa mais perto da que ele tem na formação do time */
void fds_tatica_encaixa(int t, int forma, uint8_t *o) {
    int c[10], a[20];
    for (int i = 0; i < 10; i++) { a[i * 2] = r8(TA_CASAS + (uint32_t)(t * 20 + i)); a[i * 2 + 1] = r8(TA_CASAS + (uint32_t)(t * 20 + 10 + i)); c[i] = i; }
#define CUSTO(i, j) ((a[(i) * 2] - pronta[forma].d[(j) * 2]) * (a[(i) * 2] - pronta[forma].d[(j) * 2]) * 4 + (a[(i) * 2 + 1] - pronta[forma].d[(j) * 2 + 1]) * (a[(i) * 2 + 1] - pronta[forma].d[(j) * 2 + 1]))
    for (int mudou = 1, voltas = 0; mudou && voltas < 40; voltas++) { mudou = 0;
        for (int i = 0; i < 10; i++) for (int j = i + 1; j < 10; j++) if (CUSTO(i, c[j]) + CUSTO(j, c[i]) < CUSTO(i, c[i]) + CUSTO(j, c[j])) { int x = c[i]; c[i] = c[j]; c[j] = x; mudou = 1; } }
    for (int i = 0; i < 10; i++) { o[i * 2] = pronta[forma].d[c[i] * 2]; o[i * 2 + 1] = pronta[forma].d[c[i] * 2 + 1]; }
}
int fds_tatica_prontas(void) { return NPRONTA; }
const char *fds_tatica_pronta(int i) { return i < 0 || i >= NPRONTA ? NULL : pronta[i].nome; }

FdsTatica *fds_tatica(int t, int k) {
    FdsTatica *x; confere(); x = &ta[t & 1][k];
    if (x->forma >= 0 && !x->tem && (fds_partida() || fds_nativo_antes())) { fds_tatica_encaixa(t & 1, x->forma, x->d[0]); memcpy(x->d[1], x->d[0], 20); x->tem = 3; }
    return x;
}
int fds_tatica_ativa(int t) { return ativa[t & 1]; }
void fds_tatica_guarda(int t) {
    Guardado g = { VERSAO }; int algum = 0; const int cpu = r8(0x800758E9u + (uint32_t)(t & 1)) == 0xFF, outro = r8(0x800758E9u + (uint32_t)!(t & 1)) == 0xFF;
    if (de[0] == de[1] && cpu && !outro) return;       /* clube contra ele mesmo: o arquivo é o de quem joga */
    memcpy(g.t, ta[t & 1], sizeof g.t); for (int k = 0; k < 9; k++) algum |= g.t[k].mexida;
    if (!algum) fds_guardado_apaga(arquivo(t & 1));
    else if (!fds_guardado_grava(arquivo(t & 1), &g, sizeof g)) fds_erro("n\xC3\xA3o deu para guardar as t\xC3\xA1ticas");
    if (de[0] == de[1] && cpu == outro) memcpy(ta[!(t & 1)], ta[t & 1], sizeof ta[0]);
}
void fds_tatica_original(int t, int k) { do_projeto(r8(TIMES + (t & 1)), k, &ta[t & 1][k]); fds_tatica_guarda(t); }
void fds_tatica_solta(int t) {      /* trocou a formação na escalação: vale ela, até o fim da partida, e as prontas se encaixam de novo */
    confere(); ta[t & 1][0].forma = -1; ta[t & 1][0].tem = 0;
    for (int k = 1; k < 9; k++) if (ta[t & 1][k].forma >= 0 && !ta[t & 1][k].mexida) ta[t & 1][k].tem = 0;
    if (fds_motor_versao()) fds_motor_formacao(t);
}
void fds_tatica_atalho(int t, int setas) {      /* o mesmo atalho de novo volta para a inicial */
    int k = 8; while (k && fds_tatica_seta[k] != setas) k--;
    if (!k) return;
    t &= 1; if (fds_motor_versao() && fds_motor_atalho(t, k)) return;
    fds_tatica_poe(t, ativa[t] == k ? 0 : k, 1);
}
void fds_tatica_poe(int t, int k, int avisa) {
    confere(); t &= 1; ativa[t] = k;
    if (avisa) { aviso.time = t; aviso.qual = k; aviso.quando = fds_quadro(); aviso.vale = 1; aviso.texto[0] = 0; }
    fds_evento("tatica", "\"time\":%d,\"atalho\":%d", t, ativa[t]);
}
void fds_tatica_diz(int t, int k, const char *s) { aviso.time = t & 1; aviso.qual = k; aviso.quando = fds_quadro(); aviso.vale = 1; snprintf(aviso.texto, sizeof aviso.texto, "%s", s); }
const FdsTaticaAviso *fds_tatica_aviso(void) { return aviso.vale && fds_quadro() - aviso.quando < 150 ? &aviso : NULL; }

/* ---- ordens de cada um ---- x para o gol deles, em unidades do jogo (260 = 1 m); c: 0 sem a bola, 1 com ela */
static int impedimento(int t, int frente) {     /* o penúltimo deles */
    int a = -20000, b = -20000;
    for (int i = 1; i < 23; i++) { uint32_t p = fds_jog(i); int x; if ((r8(p + J_TIME) & 1) == t || !r8(p + 1)) continue; x = frente * r16(p + J_X); if (x > a) { b = a; a = x; } else if (x > b) b = x; }
    return b;
}
static double entre(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
/* buscar jogo: em vez de andar atrás de quem tem a bola, ele escolhe um lugar livre em volta dela, com linha de passe, e espera ali.
 * O lugar vale por um segundo e meio (ou até a linha fechar), para ele se oferecer parado e não perseguir a bola. */
static struct { int x, z, tem; uint32_t ate; } vaga[23];
static double corredor;                  /* folga até o adversário mais perto da linha de passe, na última conta de valor() */
static double linha(double ax, double az, double bx, double bz, double x, double z) {     /* do ponto ao segmento a-b */
    double dx = bx - ax, dz = bz - az, k = dx * dx + dz * dz; k = k > 1 ? entre(((x - ax) * dx + (z - az) * dz) / k, 0, 1) : 0;
    return hypot(ax + dx * k - x, az + dz * k - z);
}
static double valor(uint32_t p, int id, int t, int frente, double bx, double bz, double x, double z, double cx, double cz) {
    double livre = 600, espaco = 1300, irmao = 1500, d = hypot(cx - bx, cz - bz), adiante = d > 1 ? (cx - bx) / d : 0;
    for (int j = 2; j < 23; j++) {
        uint32_t q = fds_jog(j); double qx = frente * r16(q + J_X), qz = r16(q + J_Z), k;
        if (j == 12 || j == id || !r8(q + 1)) continue;
        if ((r8(q + J_TIME) & 1) != t) { if ((k = linha(bx, bz, cx, cz, qx, qz)) < livre) livre = k; if ((k = hypot(cx - qx, cz - qz)) < espaco) espaco = k; }
        else { if (vaga[j].tem) { qx = frente * vaga[j].x; qz = vaga[j].z; } if ((k = hypot(cx - qx, cz - qz)) < irmao) irmao = k; }
    }
    corredor = livre;
    return livre / 600 * 3 + espaco / 1300 * 2 + irmao / 1500 * 1.5 - hypot(cx - frente * r16(p + J_X), cz - r16(p + J_Z)) / 2600 * 1.2
        - hypot(cx - x, cz - z) / 7800 * .8 - (adiante < -.8 ? 3 : adiante < -.2 ? 2 : 0) + (adiante > .1 && adiante < .9 ? 1 : 0);
}
static int busca(int t, int i, int frente, double x, double z, double *ax, double *az) {
    int id = r8(fds_jog(i + 2) + J_TIME) % 2 == t ? i + 2 : i + 13, dono = r8(DONO); uint32_t p = fds_jog(id), q; double bx, bz, d, melhor = -1e9, era = -1e9, mx = 0, mz = 0, l;
    if (id > 22 || dono == id) { vaga[id % 23].tem = 0; return 0; }
    if (vaga[id].tem && fds_quadro() - vaga[id].ate < 600) { *ax = frente * vaga[id].x; *az = vaga[id].z; if (!dono) return 1; } else vaga[id].tem = 0;        /* com o passe no ar, fica onde se ofereceu */
    q = dono ? fds_jog(dono) : JOG; bx = frente * r16(q + J_X); bz = r16(q + J_Z);
    if (vaga[id].tem) {
        d = hypot(*ax - bx, *az - bz); era = valor(p, id, t, frente, bx, bz, x, z, *ax, *az);
        /* a linha fechou ou quem tem a bola já passou dele: procura outro lugar, mas não troca de ideia a cada instante */
        { const uint32_t ha = fds_quadro() - vaga[id].ate; if (ha < 24 || (d > 1300 && d < 3900 && ha < 90 && corredor > 420 && *ax > bx - 700)) return 1; }
    }
    const double corredor_ = corredor;
    if (dono) { bx += entre(frente * r32(q + 8) * 32, -1600, 1600); bz += entre(r32(q + 0x10) * 32, -1600, 1600); }     /* onde ele estará em um segundo */
    l = impedimento(t, frente) - 130; if (l < bx) l = bx; if (l > 12000) l = 12000;
    for (int r = 1900; r <= 3300; r += 700) for (int k = 0; k < 16; k++) {
        double cx = bx + r * cos(k * .3926991), cz = bz + r * sin(k * .3926991), v;
        if (cx > l || cx < -12000 || cz > 7800 || cz < -7800 || hypot(cx - x, cz - z) > 7800) continue;
        if ((v = valor(p, id, t, frente, bx, bz, x, z, cx, cz)) > melhor) { melhor = v; mx = cx; mz = cz; }
    }
    if (melhor < -1e8) { vaga[id].tem = 0; return 0; }     /* a bola está longe demais do setor dele */
    if (!vaga[id].tem || melhor > era + (corredor_ > 420 ? .8 : .2) || hypot(*ax - bx, *az - bz) > 3900 || hypot(*ax - bx, *az - bz) < 1300) { vaga[id].x = frente * (int)mx; vaga[id].z = (int)mz; *ax = mx; *az = mz; }
    vaga[id].tem = 1; vaga[id].ate = fds_quadro();
    return 1;
}
void fds_tatica_posto(int t, int i, int frente, double c, int *px, int *pz) {
    const FdsTatica *k = &ta[t][ativa[t]]; const int com = k->ordem[1][i], sem = k->ordem[0][i];
    double x = frente * *px, z = *pz, bx = frente * r16(JOG + J_X), bz = r16(JOG + J_Z), ax = x, az = z, dx = x, dz = z;
    if (!com && !sem) return;
    if (com && c > 0) {
        if (com == TA_FICA) { ax = entre(x, -13000, entre(bx - 3900, -9000, 2600)); }
        else if (com == TA_AREA) { double w = entre((bx + 1300) / 5200, 0, 1), l = entre(impedimento(t, frente) - 130, bx, 11400); if (l > x) ax = x + (l - x) * w; az = z + (entre(z, -2300, 2300) - z) * w; }
        else if (com == TA_ABRE) { double l = z < 0 ? -1 : 1; if (z > -900 && z < 900) l = (k->d[1][i * 2 + 1] ? k->d[1][i * 2 + 1] : 52) < 52 ? -l : l; az = l * 7500; }
        else if (com == TA_BUSCA) busca(t, i, frente, x, z, &ax, &az);
    }
    if (sem && c < 1) {
        if (sem == TA_VOLTA) dx = entre(x, -13000, entre(bx - 2600, -11000, 13000));
        else if (sem == TA_FRENTE) dx = entre(x, entre(impedimento(t, frente) - 260, -13000, 2600), 13000);
        else if (sem == TA_MARCA) {
            uint32_t r = 0; for (int j = 1; j < 23 && !r; j++) if ((r8(fds_jog(j) + J_TIME) & 1) != t && (j - 1) % 11 == k->marca[i] + 1) r = fds_jog(j);
            if (r && r8(r + 1)) { double rx = frente * r16(r + J_X), rz = r16(r + J_Z), gx = -13100 - rx, gz = -rz, h = gx * gx + gz * gz; h = h > 1 ? 420 / sqrt(h) : 0; dx = rx + gx * h; dz = rz + gz * h; }
        }
    }
    x = dx + (ax - dx) * c; z = dz + (az - dz) * c;
    *px = frente * (int)x; *pz = (int)z;
}
int fds_tatica_ordem(uint32_t p, int com) {      /* a ordem do jogador; goleiro não tem */
    int id = r8(p + J_ID), t = r8(p + J_TIME) & 1;
    return id < 2 || id > 22 || id == 12 ? 0 : ta[t][ativa[t]].ordem[com][(id - 2) % 11];
}

static void carrega(void) { relido = 1; }
static void quadro(void) { if (!fds_partida()) ativa[0] = ativa[1] = aviso.vale = 0; }
static void zera(void) { memset(vaga, 0, sizeof vaga); ativa[0] = ativa[1] = aviso.vale = 0; relido = 1; }
/* taticas <time> ; taticas <time> usa <atalho> ; taticas <time> <atalho> ordem <com> <jogador> <ordem> <marca> */
static int comando(const char *a, char *r, int cap) {
    int t, k, c, i, o, m = 0, n;
    if (sscanf(a, "taticas %d %d ordem %d %d %d %d", &t, &k, &c, &i, &o, &m) >= 5 && k >= 0 && k < 9 && i >= 0 && i < 10 && o >= 0 && o < 5) { FdsTatica *x = fds_tatica(t, k); x->ordem[c & 1][i] = (uint8_t)o; x->marca[i] = (uint8_t)cabe(m, 0, 9); return snprintf(r, cap, "{\"ok\":true}"); }
    if (sscanf(a, "taticas %d usa %d", &t, &k) == 2 && k > 0 && k < 9) { fds_tatica_atalho(t, fds_tatica_seta[k]); return snprintf(r, cap, "{\"ativa\":%d}", ativa[t & 1]); }
    if (strncmp(a, "taticas", 7) || (a[7] && a[7] != ' ')) return 0;
    t = atoi(a + 7) & 1; n = snprintf(r, cap, "{\"vaga\":%d,\"ativa\":%d,\"taticas\":[", r8(TIMES + t), ativa[t]);     /* a resposta tem 1 kB */
    for (k = 0; k < 9 && n < cap - 120; k++) {
        const FdsTatica *x = fds_tatica(t, k); n += snprintf(r + n, cap - n, "%s[\"%s\",%d,%d", k ? "," : "", x->nome, x->tem, x->mexida);
        for (i = 0; i < TA_CAMPOS; i++) n += snprintf(r + n, cap - n, ",%d", x->e[i]);
        n += snprintf(r + n, cap - n, "]");
    }
    return n + snprintf(r + n, cap - n, "]}");
}
const FdsModulo fds_taticas = { "taticas", carrega, quadro, zera, comando };
