/* A parte de baixo da partida: a placa de quem você controla de cada lado e o radar, no desenho do projeto.
 *
 * O jogo monta as placas e o radar a cada quadro na lista de desenho. Com `faixa = 1` em [telas], as figuras dele viram
 * "nada" antes de ir para a GPU e as nossas aparecem no lugar: só quando as dele apareceriam, então gol, repetição e
 * telas de menu continuam limpos. Sem a chave, nada muda. */
#include "fds.h"
#include "tela.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define TINTA 0x15181CFFu
#define BRANCO 0xFFFFFFFFu
#define CINZA 0x5F656CFFu
#define DESCE 136                       /* até onde as placas dele descem quando saem da tela */
#define SEGUROU 14                      /* quadros que a força fica na tela depois de soltar */
#include "gpu.h"

static int ligada;
static uint32_t viu_placa[2], viu_radar, viu_ficha, ficha0;        /* último quadro em que o jogo desenhou cada um */
static float ap[2], ar, af;                 /* 0 a 1: chegada das placas e do radar */
static struct { int n; struct { float x, y; } p[24]; int de[24]; } radar;       /* de: 0 time A, 1 lado B, 2 bola */
static int cpu_id[2]; static uint32_t cpu_q[2];
static struct { int pct, tipo, id; uint32_t q; } carga[4];
static Cor kit[2]; static uint32_t kit_q;

/* ---- o que o jogo ia desenhar ---- */
static int conta; static struct { uint32_t b, q, u; int x, y, x1, y1, n; } visto[256]; static int vistos;      /* `faixa figuras`: para achar a figura de um letreiro */
static void ve(uint32_t b, uint32_t q, uint32_t u, int x, int y) {
    for (int i = 0; i < vistos; i++) if (visto[i].b == b && visto[i].q == q && visto[i].u == (u & 0xFFFF)) { visto[i].x1 = x; visto[i].y1 = y; visto[i].n++; return; }
    if (vistos < 256) { visto[vistos].b = b; visto[vistos].q = q; visto[vistos].u = u & 0xFFFF; visto[vistos].x = visto[vistos].x1 = x; visto[vistos].y = visto[vistos].y1 = y; visto[vistos++].n = 1; }
}
static uint32_t le(uint32_t a) { return psx_mod_read_word(0x80000000u | (a & (a & 0x800000u ? 0xFFFFFCu : 0x1FFFFCu))); }
static void apaga_n(uint32_t a, uint32_t n) {
    static const uint32_t nada[4];
    if (a & 0x800000u) psx_mod_write_gpu_draw_memory(0x80000000u | (a & 0xFFFFFC), nada, 4 * n);
    else for (uint32_t i = 0; i < n; i++) w32(0x80000000u | ((a + 4 * i) & 0x1FFFFC), 0);
}
static void apaga(uint32_t a) { apaga_n(a, 4); }
/* os letreiros em inglês do meio da tela: o jogo desenha letra por letra, da última para a primeira */
static const struct { const char *en, *pt; } LETREIRO[] = {
    { "THROWIN", "Lateral" }, { "CORNERKICK", "Escanteio" }, { "GOALKICK", "Tiro de meta" }, { "FREEKICK", "Falta" }, { "OFFSIDE", "Impedimento" }, { "KICKOFF", "Bola rolando" },
    { "GOLDENGOAL", "Gol de ouro" }, { "FIRSTHALF", "Primeiro tempo" }, { "SECONDHALF", "Segundo tempo" },
};
#define LETREIROS (int)(sizeof LETREIRO / sizeof *LETREIRO)
static int let_qual = -1; static uint32_t let_q; static float al; static char let_txt[24];
static uint32_t viu_multa, viu_troca, troca0, viu_ordem, viu_cobra; static uint8_t marca[2][5];      /* cobranças da série: 0 falta bater, 1 entrou, 2 perdeu */
static char letra(uint32_t uv) {
    static const uint16_t onde[16] = { 0x0050, 0x00D0, 0x11B8, 0x114E, 0x1194, 0x0000, 0x2222, 0x00C0, 0x009A, 0x0078, 0x1126, 0x0028, 0x1100, 0x1170, 0x2200, 0x2248 };
    for (int i = 0; i < 16; i++) if (onde[i] == (uv & 0xFFFF)) return "ACDEFGHIKLNORSTW"[i];
    return 0;
}
/* as letras que entram ou saem pela beirada formam só um pedaço do nome: some junto, e o rótulo novo espera o nome inteiro */
static void letreiro(const uint32_t *a, const char *t, int n) {
    char f[24]; int parte = 0; if (n < 1 || n > 23) return;
    for (int i = 0; i < n; i++) f[i] = t[n - 1 - i];
    f[n] = 0; snprintf(let_txt, sizeof let_txt, "%s", f);
    for (int k = 0; k < LETREIROS; k++) { if (!strcmp(LETREIRO[k].en, f)) { let_qual = k; let_q = fds_quadro(); parte = 1; } else if (strstr(LETREIRO[k].en, f)) parte = 1; }
    if (parte) for (int i = 0; i < n; i++) apaga(a[i]);
}
/* a disputa por pênaltis: a lista de quem bate e, depois, a ficha do cobrador com as bolas de cada série */
#define EM_PENALTIS (r8(TEMPO) == 4 && (r8(SUBFASE) == 8 || r8(SUBFASE) == 10))
static struct { uint32_t a[400]; int n, ordem, cobra, ym, nm; struct { int x, y, v; } m[10]; } pen;
static void penalti(uint32_t a, uint32_t b, uint32_t q, uint32_t u, int x, int y) {
    const uint32_t f = u & 0xFFFF; int e = 0;
    if (b == 0x7CCB && q == 0x00100060u && f == 0x2880) pen.ordem = 1;
    if (b == 0x7CC7 && q == 0x00080038u && y >= 60) pen.cobra = 1;
    if (q == 0x00080018u && y >= 60 && x == 102 && f == 0x6200) { pen.ym = y; e = 1; }
    if (q == 0x00080018u && y >= 60 && x >= 129 && (f == 0xC0C8 || f == 0xC0E0)) { if (pen.nm < 10) { pen.m[pen.nm].x = x; pen.m[pen.nm].y = y; pen.m[pen.nm++].v = b == 0x7C00 ? 0 : f == 0xC0C8 ? 1 : 2; } e = 1; }
    if (b == 0x7C02 || b == 0x7CCB || b == 0x7CCD || b == 0x7CC9 || b == 0x7C41 || b == 0x7D49 || b == 0x7C4E || b == 0x7C49 || b == 0x7C40) e = 1;      /* a lista */
    if (b == 0x7C00 && q == 0x000E000Au) e = 1;
    if (y >= 60 && (b == 0x7CC7 || b == 0x7C8F || b == 0x7C8E || (x == 102 && f == 0x6218) || (b == 0x7C00 && q == 0x00080008u && f >> 8 == 0x58))) e = 1;      /* a ficha */
    if (e && y > -100 && pen.n < 400) pen.a[pen.n++] = a;
}
/* o jogo guarda os lados pelo campo, e eles trocam a cada tempo; a placa fica sempre do lado do time no placar */
static int time_do(int l) { return r8(fds_jog(l ? 12 : 1) + J_TIME) & 1; }
static void mede_forca(int l, int w) {
    static uint32_t vi[2]; const int nova = fds_quadro() - vi[l] > 2; int m = -1; vi[l] = fds_quadro();
    for (int c = 0; c < 4; c++) { const int id = r8(0x800758EBu + (uint32_t)c); if (id >= 1 && id <= 22 && r8(fds_jog(id) + J_LADO) == l && (m < 0 || r8(DONO) == id)) m = c; }
    if (m < 0) return;
    { const int id = r8(0x800758EBu + (uint32_t)m), a = r8(fds_jog(id) + J_ACAO); if (a == 4) carga[m].tipo = 2; else if (a == 8 || a == 9 || a == 10 || a == 0x41) carga[m].tipo = 3; else if (carga[m].id != id || fds_quadro() - carga[m].q > SEGUROU) { const int s = r16(0x8007583Cu + 8u * (uint32_t)m); if (!nova || w > 70) return; /* a barra de quem já chutou */ carga[m].tipo = s & B_QUAD ? 3 : s & B_O ? 2 : 4; } carga[m].id = id; }
    carga[m].pct = w > 136 ? 100 : w * 100 / 136; carga[m].q = fds_quadro();
}
void fds_faixa_lista(uint32_t ot) {
    static struct { uint32_t a; int g; } s[160]; int n = 0, placa[2] = { 0, 0 }, barra[2] = { 0, 0 }, quadro_ = 0, sobe = 0, nl = 0, nfi = 0, temf = 0, ntr = 0, temt = 0; uint32_t la[24], fi[64], tr[64]; char lt[24]; const int gol = r8(SUBFASE) == 7 || r8(SUBFASE) == 11;
    if (!ligada || !tela_viva() || !fds_partida() || r8(FASE) != 6) return;
    radar.n = 0; pen.n = pen.ordem = pen.cobra = pen.nm = 0; pen.ym = -1;
    for (int i = 0; i < 20000; i++) {
        const uint32_t t = le(ot), m = t >> 24, a = ot + 4;
        for (uint32_t k = 0; k + 3 <= m;) {
            const uint32_t c = le(a + 4 * k); uint32_t p, u, q, b; int x, y, g = 0;
            if (c >> 24 == 0xE1 || !c) { k++; continue; }
            if (gol && c >> 24 == 0x62 && (int16_t)(le(a + 4 * k + 4) >> 16) < -70 && le(a + 4 * k + 8) >> 16 == 32) { apaga_n(a + 4 * k, 3); k += 3; continue; }      /* a faixa clara atrás do placar antigo */
            if (sobe && c >> 26 == 0x60 >> 2 && (int16_t)(le(a + 4 * k + 4) >> 16) < -88) { apaga_n(a + 4 * k, 3); k += 3; continue; }      /* o "1ºT" é feito de retângulos */
            if (c >> 26 != 0x64 >> 2 || k + 4 > m) break;
            p = le(a + 4 * k + 4); u = le(a + 4 * k + 8); q = le(a + 4 * k + 12); b = u >> 16; x = (int16_t)p; y = (int16_t)(p >> 16); if (conta) ve(b, q, u, x, y);
            if (EM_PENALTIS && y > -100) { penalti(a + 4 * k, b, q, u, x, y); k += 4; continue; }
            if (b == 0x7CCA && q >> 16 == 17 && letra(u)) { if (nl < 24) { la[nl] = a + 4 * k; lt[nl++] = letra(u); } k += 4; continue; }
            if (gol && y < -70 && q == 0x00100050u && (u & 0xFFFF) == 0x98B0) { apaga(a + 4 * k); k += 4; continue; }      /* "Replay": o placar do projeto já diz */
            if (gol && y < -70 && (q == 0x001C0040u || b == 0x7CC4 || b == 0x7C02)) { apaga(a + 4 * k); k += 4; continue; }      /* o placar antigo da festa */
            if (gol && y >= 60) {       /* na festa e na repetição do gol: a ficha antiga de quem marcou e o "SAVE" */
                if (b >> 4 == 0x7C4 || b == 0x7CC7 || b == 0x7C8E || b == 0x7C81 || (q == 0x00080014u && (u & 0xFF) == 0x60)) apaga(a + 4 * k);
                if (b == 0x7CC7 && r8(SUBFASE) == 7) { if (fds_quadro() - viu_ficha > 6) ficha0 = fds_quadro(); viu_ficha = fds_quadro(); }
                k += 4; continue;
            }
            /* a ficha antiga da substituição ("IN" e "OUT") */
            if (!gol && y >= -60 && y <= 46 && (b == 0x7CC8 || b == 0x7CCB || b == 0x7EC8 || b == 0x7C0D || b == 0x7C40)) { if (ntr < 64) tr[ntr++] = a + 4 * k; if (b == 0x7CC8 && q == 0x00100060u && (u & 0xFFFF) == 0x2880) temt = 1; k += 4; continue; }
            /* a ficha antiga de quem leva o cartão */
            if (r8(SUBFASE) == 6 && y >= 60 && nfi < 64 && (b >> 4 == 0x7C4 || b == 0x7CC7 || b == 0x7C8E || b == 0x7C81 || (q == 0x00080014u && (u & 0xFF) == 0x60))) { fi[nfi++] = a + 4 * k; if (b == 0x7CC7) temf = 1; }
            /* na falta e nas outras paradas o placar antigo sai deslizando para cima, e as placas para baixo */
            if (b == 0x7C40 && q == 0x000A0060u && y < -104) sobe = 1;
            if (sobe && y < -88) { apaga(a + 4 * k); k += 4; continue; }
            if (b >> 4 == 0x7C4 && b != 0x7C40 && q == 0x00080088u && y >= 98 && y < DESCE) { placa[x > 0] = y == 98 ? 1 : 2; g = x > 0 ? 2 : 1; }
            else if (((b == 0x7C49 && y >= 84) || (b == 0x7C40 && q == 0x000C0060u && y >= 86)) && y < DESCE) g = x > 0 ? 2 : 1;
            else if (q == 0x00080014u && (u & 0xFF) == 0x60 && y >= 70 && y < DESCE && (x <= -216 || x >= 206)) g = x > 0 ? 2 : 1;        /* os botões das estratégias */
            else if ((b == 0x7C42 || b == 0x7C43) && y >= 80 && y < DESCE && q >> 16 == 8) { g = x + (int)(q & 0x1FF) / 2 > 0 ? 2 : 1; barra[g - 1] = (int)(q & 0x1FF); }       /* força do chute e do cruzamento, até 136 */
            else if (b == 0x7C86) { quadro_ = 1; g = 3; }
            else if (b == 0x7C81 && (q & 0x1FF) == 8 && ((u & 0xFFFF) == 0x5880 || (u & 0xFFFF) == 0x5888 || (u & 0xFFFF) == 0x5890)) {       /* a seta de quem está fora da tela usa a mesma paleta */
                g = 3;
            }
            if (g && n < 160) { s[n].a = a + 4 * k; s[n++].g = g; }
            k += 4;
        }
        if ((t & 0xFFFFFF) == 0xFFFFFF) break;
        ot = t & 0xFFFFFF;
    }
    for (int i = 0; i < n; i++) if (s[i].g == 3 ? quadro_ : placa[s[i].g - 1]) apaga(s[i].a);
    if (temf) { for (int i = 0; i < nfi; i++) apaga(fi[i]); viu_multa = fds_quadro(); }
    if (temt) { for (int i = 0; i < ntr; i++) apaga(tr[i]); if (!viu_troca || fds_quadro() - viu_troca > 60) troca0 = fds_quadro(); viu_troca = fds_quadro(); }
    if (pen.ordem || pen.cobra) {
        for (int i = 0; i < pen.n; i++) apaga(pen.a[i]);
        if (pen.ordem) viu_ordem = fds_quadro(); else viu_cobra = fds_quadro();
        if (pen.cobra && pen.ym >= 0) { memset(marca, 0, sizeof marca); for (int i = 0; i < pen.nm; i++) { const int k = (pen.m[i].x - 129) / 21; if (k >= 0 && k < 5) marca[pen.m[i].y > pen.ym + 7][k] = (uint8_t)pen.m[i].v; } }
    }
    letreiro(la, lt, nl);
    for (int l = 0; l < 2; l++) if (placa[l] == 1) { viu_placa[time_do(l)] = fds_quadro(); if (barra[l]) mede_forca(l, barra[l]); }
    if (quadro_) {
        viu_radar = fds_quadro();
        for (int i = 0; i < 23; i++) {  /* os pontos saem das fichas: quem o treino livre escondeu ou foi expulso não aparece */
            const uint32_t f = fds_jog(i); if (i && !r8(f + 1)) continue;
            radar.p[radar.n].x = .5f + (float)(int16_t)r16(f + J_X) / 26208; radar.p[radar.n].y = .5f - (float)(int16_t)r16(f + J_Z) / 17680; radar.de[radar.n++] = i ? r8(f + J_TIME) & 1 : 2;
        }
    }
}

/* ---- cores do uniforme em uso ---- */
static int longe(Cor a, Cor b) { int s = 0; for (int k = 8; k < 32; k += 8) s += abs((int)(a >> k & 255) - (int)(b >> k & 255)); return s; }
static int luz(Cor c) { return (int)((c >> 24) * 3 + (c >> 16 & 255) * 6 + (c >> 8 & 255)) / 10; }
static Cor pano(int l) {                /* a cor que mais aparece no peito e nas costas, na folha do uniforme */
    const uint16_t *v = gpu_get_vram(), *pal = v + (486 + l) * 1024; static int n[512], s[512][3]; int m = 0; float e, c[3];
    memset(n, 0, sizeof n); memset(s, 0, sizeof s);
    for (int y = 268; y < 284; y++) for (int x = 0; x < 64; x++) {
        const uint16_t w = v[y * 1024 + 576 + 64 * l + x / 2], p = pal[x & 1 ? w >> 8 : w & 255]; const int r = p & 31, g = p >> 5 & 31, b = p >> 10 & 31, k = (r >> 2) << 6 | (g >> 2) << 3 | b >> 2;
        n[k]++; s[k][0] += r; s[k][1] += g; s[k][2] += b;
    }
    {   /* listrado de preto ou branco com cor: vale a cor, que é por onde se reconhece o time */
        int viva = 0; uint8_t cor[512];
        for (int k = 0; k < 512; k++) { const int r = s[k][0], g = s[k][1], b = s[k][2], a = r > g ? (r > b ? r : b) : (g > b ? g : b), z = r < g ? (r < b ? r : b) : (g < b ? g : b); cor[k] = n[k] && a - z >= 4 * n[k] && 2 * (a - z) >= a; if (cor[k]) viva += n[k]; }
        if (viva > 1024 / 4) for (int k = 0; k < 512; k++) if (!cor[k]) n[k] = 0;
    }
    for (int k = 1; k < 512; k++) if (n[k] > n[m]) m = k;
    if (!n[m]) return l ? BRANCO : TINTA;
    for (int k = 0, a = m; k < 512; k++) if (n[k] > n[a] / 5) {     /* o mesmo pano sem a sombra: igual de cor e mais claro */
        int d = 0; const int ta = s[a][0] + s[a][1] + s[a][2] + 1, tk = s[k][0] + s[k][1] + s[k][2] + 1;
        for (int i = 0; i < 3; i++) d += abs(s[a][i] * 100 / ta - s[k][i] * 100 / tk);
        if (d < 14 && ta / n[a] > 12 && tk / n[k] > (s[m][0] + s[m][1] + s[m][2]) / n[m]) m = k;
    }
    for (int k = 0; k < 3; k++) c[k] = (float)s[m][k] / (float)n[m] * 8;
    e = fmaxf(c[0], fmaxf(c[1], c[2])); { const float z = fminf(c[0], fminf(c[1], c[2])); e = e > 20 && 2 * (e - z) >= e && e < 150 ? 150 / e : e < 60 ? 1 : fminf(1.4f, 245 / e); }       /* a folha já vem com a sombra do pano */
    return (Cor)(c[0] * e) << 24 | (Cor)(c[1] * e) << 16 | (Cor)(c[2] * e) << 8 | 255;
}
static void cores(void) {
    if (kit_q && fds_quadro() - kit_q < 120) return;
    kit_q = fds_quadro(); kit[0] = pano(0); kit[1] = pano(1);
    if (longe(kit[0], kit[1]) < 110) kit[1] = luz(kit[0]) > 128 ? 0x2A2F36FF : 0xF4F5F1FF;
}

/* ---- quem aparece em cada placa ---- */
static int do_lado(int id, int l) { return id >= 1 && id <= 22 && r8(fds_jog(id) + J_TIME) == l && r8(fds_jog(id) + J_ID) == id; }
static int do_computador(int l) {       /* quem tem a bola; sem ela, o mais perto, sem ficar trocando */
    const int d = r8(DONO); const uint32_t b = fds_jog(0); int m = 0, atual = cpu_id[l]; double md = 1e18, da = 1e18;
    if (do_lado(d, l)) { cpu_q[l] = fds_quadro(); return cpu_id[l] = d; }
    for (int i = 1; i < 23; i++) if (do_lado(i, l) && r8(fds_jog(i) + 1)) {
        const double x = r16(fds_jog(i) + J_X) - r16(b + J_X), z = r16(fds_jog(i) + J_Z) - r16(b + J_Z), q = x * x + z * z;
        if (q < md) { md = q; m = i; } if (i == atual) da = q;
    }
    if (m && m != atual && (da > 1e17 || (md < da * .7 && fds_quadro() - cpu_q[l] > 40))) { cpu_id[l] = m; cpu_q[l] = fds_quadro(); }
    return cpu_id[l];
}

/* ---- nome, número e posição ---- */
static int sem_acento(const char *s, char *o, int cap) {
    static const char base[] = "AAAAAAACEEEEIIIIDNOOOOO/OUUUUYPSAAAAAAACEEEEIIIIDNOOOOO/OUUUUYPY"; int n = 0;
    for (const uint8_t *p = (const uint8_t *)s; *p && n < cap - 1; p++) { int c = *p == 0xC3 && p[1] ? base[*++p & 63] : *p >= 'a' && *p <= 'z' ? *p - 32 : *p; if (c >= 'A' && c <= 'Z') o[n++] = (char)c; }
    o[n] = 0; return n;
}
static void pedaco(const char *s, int n, char *o, int cap) {
    size_t k; o[0] = 0;
    while (n-- && s) { s = strchr(s, '\t'); if (s) s++; }
    if (!s) return;
    k = strcspn(s, "\t"); if (k > (size_t)cap - 1) k = (size_t)cap - 1;
    memcpy(o, s, k); o[k] = 0;
}
static void quem_vaga(int l, int v, char *nome, char *pos, int *num) {
    const int t = r8(TIMES + (uint32_t)l); const FdsClube *c = fds_clube(t); char jogo[16], a[64], b[16]; int n = 0, i = v;
    for (; n < 10; n++) { const int x = r8(0x80055FF8u + (uint32_t)(t * 23 + v) * 10 + (uint32_t)n); if (!x) break; jogo[n] = x < 32 || x > 126 ? ' ' : (char)(n && jogo[n - 1] != ' ' && jogo[n - 1] != '.' && x >= 'A' && x <= 'Z' ? x + 32 : x); }
    jogo[n] = 0; nome[0] = pos[0] = 0;
    if (c->sec) for (int k = 0; k < c->sec->n; k++) if (!strcmp(c->sec->par[k].chave, "jogador") && !i--) { pedaco(c->sec->par[k].valor, 2, nome, 64); pedaco(c->sec->par[k].valor, 1, pos, 8); break; }
    /* na carreira o elenco muda e a linha do pacote pode ser de outro: aí vale o nome que está na memória */
    if (nome[0] && sem_acento(jogo, b, sizeof b) >= 3) { sem_acento(nome, a, sizeof a); b[4] = 0; if (!strstr(a, b)) nome[0] = pos[0] = 0; }
    if (!nome[0]) snprintf(nome, 64, "%s", jogo);
    if (!pos[0]) for (int p = 0; p < 11; p++) if (fds_escala(l, p) == v) { const int q = fds_escala_papel(l, p); snprintf(pos, 8, "%s", q < 2 ? "GOL" : q < 7 ? "ZAG" : q < 9 ? "LAT" : q < 12 ? "VOL" : q < 17 ? "MEI" : q < 18 ? "PON" : "ATA"); break; }
    *num = r8(0x80064970u + (uint32_t)(l * 23 + v)) + 1;
}
static void quem(int id, char *nome, char *pos, int *num) { const uint32_t f = fds_jog(id); quem_vaga(r8(f + J_TIME) & 1, r8(f + J_VAGA), nome, pos, num); }
static Cor cor_pos(const char *p) { return !strcmp(p, "GOL") ? 0xB98524FF : !strcmp(p, "ZAG") || !strcmp(p, "LAT") ? 0x2F6FB8FF : !strcmp(p, "ATA") || !strcmp(p, "PON") ? 0xB33A3AFF : 0x2F8357FF; }
static void cx(float x, float y, float w, float h, Cor c) { tela_ret(x, y, w, h, c, c, 0, 0, 0); }
static void meio(int f, float t, float x, float y, Cor c, const char *s) { tela_texto(f, t, x - tela_largura(f, t, s) / 2, y, c, s); }

/* ---- força ---- */
static int forca(int c, int id, const char **rotulo) {
    static const char *const nome[5] = { "Passe", "Em profundidade", "Chute", "Cruzamento", "For\xC3\xA7" "a" }; int de = 0, f = c < 4 ? fds_passe_forca(c, &de) : 0;
    if (f > 0 && de == id) { carga[c].pct = f; carga[c].tipo = fds_passe_botao(c) & B_TRI ? 1 : 0; carga[c].id = id; carga[c].q = fds_quadro(); }
    if (c > 3 || !carga[c].q || carga[c].id != id || fds_quadro() - carga[c].q > SEGUROU) return 0;
    *rotulo = nome[carga[c].tipo]; return carga[c].pct;
}
/* ---- desenho ---- */
static void placa(int l, int id, int c, float y) {
    const float L = 312, A = 48, x = l ? 1232 - L : 48; const uint32_t f = fds_jog(id); char nome[64], pos[8], n[8], b[72]; const char *r = NULL; int num, pc, max; float tam = 23, nx, livre;
    const float xn = l ? x + L - 58 : x + 6, xb = l ? x : x + 58;
    quem(id, nome, pos, &num); snprintf(n, sizeof n, "%d", num);
    cx(l ? x + L - 6 : x, y, 6, A, kit[l]);
    cx(xn, y, 52, A, TINTA); meio(1, 26, xn + 26, y + 10, BRANCO, n);
    cx(xb, y, L - 58, A, 0xFFFFFFF2u);
    if (*pos) { const float px = l ? x + 12 : x + L - 54; cx(px, y + 11, 42, 21, cor_pos(pos)); meio(1, 15, px + 21, y + 14, BRANCO, pos); }
    livre = L - 58 - 54 - 26; snprintf(b, sizeof b, "%s", nome);
    while (tam > 18 && tela_largura(1, tam, b) > livre) tam -= 1;
    for (int k = (int)strlen(nome); k > 1 && tela_largura(1, tam, b) > livre;) { do k--; while (k > 1 && ((uint8_t)nome[k] & 0xC0) == 0x80); snprintf(b, sizeof b, "%.*s...", k, nome); }
    nx = l ? xn - 14 - tela_largura(1, tam, b) : xb + 14; tela_texto(1, tam, nx, y + 10 + (23 - tam) / 2, TINTA, b);
    max = r32(0x800625E8u + (uint32_t)((r8(f + J_TIME) & 1) * 23 + r8(f + J_VAGA)) * 4); pc = max > 0 ? (int)((int64_t)r32(f + J_FOLEGO) * 100 / max) : 100; if (pc > 100) pc = 100; if (pc < 0) pc = 0;
    { const float t = L - 58, w = t * (float)pc / 100; const Cor k = pc > 55 ? 0x1C7A45FF : pc > 28 ? 0xD18B12FF : 0xC2372EFF; cx(xb, y + A - 5, t, 5, 0xCDD1C9FFu); cx(l ? xb + t - w : xb, y + A - 5, w, 5, k); }
    pc = c >= 0 ? forca(c, id, &r) : 0;
    if (r) {                            /* a força, colada em cima da placa */
        const float t = L - 136, w = t * (float)pc / 100, bx = x + 126, by = y - 19; const Cor k = pc > 85 ? 0xFF6A4DFF : pc > 60 ? 0xFFD23FFF : 0x3DDC84FF;
        cx(x, y - 28, L, 28, 0x15181CF0u); tela_texto(1, 15, x + 12, y - 22, BRANCO, r); cx(bx, by, t, 10, 0xFFFFFF30u); cx(bx, by, w, 10, k);
    }
}
static void d_radar(void) {
    const float L = 220, A = 124, x = 640 - L / 2, y = 684 - A; const Cor f = 0xFFFFFF70u;
    tela_ret(x - 8, y - 8, L + 16, A + 16, 0x15181C99u, 0x15181C99u, 0, 0, 0);
    tela_ret(x, y, L, A, 0, 0, 0, 1.5f, f); cx(x + L / 2 - .75f, y, 1.5f, A, f); tela_ret(x + L / 2 - 17, y + A / 2 - 17, 34, 34, 0, 0, 17, 1.5f, f);
    for (int l = 0; l < 2; l++) { tela_ret(l ? x + L - 34 : x, y + A * .2f, 34, A * .6f, 0, 0, 0, 1.5f, f); tela_ret(l ? x + L - 12 : x, y + A * .36f, 12, A * .28f, 0, 0, 0, 1.5f, f); }
    for (int v = 0; v < 2; v++) for (int i = 0; i < radar.n; i++) {
        const int d = radar.de[i]; const float r = d == 2 ? 4 : 5; float a = x + L * radar.p[i].x, b = y + A * radar.p[i].y;
        if ((d == 2) != v) continue;
        a = fminf(fmaxf(a, x - 4), x + L + 4); b = fminf(fmaxf(b, y - 4), y + A + 4);
        if (v) tela_ret(a - r, b - r, 2 * r, 2 * r, 0xFFD23FFF, 0xFFD23FFF, r, 1.5f, TINTA);
        else tela_ret(a - r, b - r, 2 * r, 2 * r, kit[d], kit[d], r, 1.5f, luz(kit[d]) > 110 ? TINTA : BRANCO);
    }
}
/* a falta: o jogo só mostra a cena, sem dizer de quem foi; o aviso fica embaixo, no lugar das placas, que saem nessa hora */
static struct { char nome[64]; int cartao, penalti, time, mostra; uint32_t q; } aviso; static float av;
void fds_faixa_falta(int id, int cartao, int penalti) {
    char pos[8]; int num;
    if (!ligada || id < 1 || id > 22) return;
    quem(id, aviso.nome, pos, &num); aviso.cartao = cartao; aviso.mostra = 0; aviso.penalti = penalti; aviso.time = r8(fds_jog(id) + J_TIME) & 1; aviso.q = fds_quadro();
}
static void d_aviso(void) {
    static const char *const c[4] = { "", "Cart\xC3\xA3o amarelo", "Cart\xC3\xA3o vermelho", "Segundo amarelo, expulso" };
    char t[96]; const char *n = aviso.mostra ? c[aviso.cartao] : aviso.penalti ? "P\xC3\xAAnalti" : "Falta"; float w, x, e = aviso.mostra ? 56.f : 24.f; const float y = 592;
    snprintf(t, sizeof t, "%s%s", aviso.nome[0] && !aviso.mostra ? "de " : "", aviso.nome);
    w = fmaxf(tela_largura(1, 30, n), tela_largura(0, 21, t)) + e + 34; x = 640 - w / 2;
    cx(x, y, w, 84, TINTA); cx(x, y, 8, 84, luz(kit[aviso.time]) < 60 ? BRANCO : kit[aviso.time]);
    if (aviso.mostra) { if (aviso.cartao == 3) tela_ret(x + 21, y + 19, 24, 34, 0xFFD23FFF, 0xFFD23FFF, 3, 0, 0); tela_ret(x + (aviso.cartao == 3 ? 27 : 24), y + 25, 24, 34, aviso.cartao == 1 ? 0xFFD23FFF : 0xD8322BFF, aviso.cartao == 1 ? 0xFFD23FFF : 0xD8322BFF, 3, 0, 0); }
    tela_texto(1, 30, x + e + 8, y + 10, BRANCO, n); tela_texto(0, 21, x + e + 8, y + 48, 0xC9CEC6FF, t);
}
/* a substituição: quem está em campo muda na bola parada; o aviso entra quando o jogo mostraria a ficha dele */
#define TROCA_DURA 260u
static uint32_t campo_[2]; static uint8_t vaga_[23]; static struct { int l, entra, sai; uint32_t q; } troca[6]; static int ntroca; static float at;
static void ve_trocas(void) {
    for (int l = 0; l < 2; l++) {
        uint32_t m = 0, e, s; int n = 0;
        for (int i = 1; i < 23; i++) { const uint32_t f = fds_jog(i); const int v = r8(f + J_VAGA); if ((r8(f + J_TIME) & 1) == l && v < 23 && !(m >> v & 1)) { m |= 1u << v; n++; } }
        if (n != 11) continue;
        e = campo_[l] ? m & ~campo_[l] : 0; s = campo_[l] & ~m; campo_[l] = m;
        for (int a, b; e && s; e &= ~(1u << a), s &= ~(1u << b)) {
            for (a = 0; !(e >> a & 1); a++) {}
            for (b = 0; !(s >> b & 1); b++) {}
            for (int i = 1; i < 23; i++) if ((r8(fds_jog(i) + J_TIME) & 1) == l && r8(fds_jog(i) + J_VAGA) == a && s >> vaga_[i] & 1) b = vaga_[i];      /* quem entra fica com a ficha de quem saiu */
            if (ntroca && fds_quadro() - troca[ntroca - 1].q > 600) ntroca = 0;
            if (ntroca == 6) { memmove(troca, troca + 1, 5 * sizeof *troca); ntroca--; }
            troca[ntroca].l = l; troca[ntroca].entra = a; troca[ntroca].sai = b; troca[ntroca++].q = fds_quadro();
        }
        for (int i = 1; i < 23; i++) if ((r8(fds_jog(i) + J_TIME) & 1) == l) vaga_[i] = (uint8_t)(r8(fds_jog(i) + J_VAGA) % 23);
    }
}
static int tem_troca(void) { return ntroca && viu_troca && fds_quadro() - troca0 < TROCA_DURA && fds_quadro() - troca[ntroca - 1].q < 600 + TROCA_DURA; }
static void d_trocas(void) {
    float y[2] = { 104, 104 };
    for (int i = 0; i < ntroca; i++) {
        char n[2][64], p[8]; int num[2]; const int l = troca[i].l; float w = 200, x;
        quem_vaga(l, troca[i].entra, n[0], p, &num[0]); quem_vaga(l, troca[i].sai, n[1], p, &num[1]);
        for (int k = 0; k < 2; k++) w = fmaxf(w, tela_largura(1, 24, n[k]) + 154);
        x = l ? 1232 - w : 48;
        cx(x, y[l], w, 88, TINTA); cx(l ? x + w - 8 : x, y[l], 8, 88, luz(kit[l]) < 60 ? BRANCO : kit[l]);
        for (int k = 0; k < 2; k++) {
            char t[8]; const float x0 = x + (l ? 16 : 24), yy = y[l] + 12 + 36 * (float)k;
            snprintf(t, sizeof t, "%d", num[k]);
            tela_texto(1, 20, x0, yy + 3, k ? 0xFF9C8FFF : 0x8BE0A8FF, k ? "Sai" : "Entra"); meio(1, 24, x0 + 80, yy, 0xC9CEC6FF, t); tela_texto(1, 24, x0 + 104, yy, BRANCO, n[k]);
        }
        y[l] += 96;
    }
}
/* quem bate os pênaltis: o jogo guarda a ordem e o cursor de cada controle; aqui só muda o desenho */
#define ORDEM 0x8007B868u               /* 23 bytes por lado: os 11 primeiros são a ordem, de 1 a 11 dentro do próprio time */
#define ESCOLHA 0x8014D558u             /* 7 bytes por lado: cursor, marcou, -, marcado, primeira linha, última, pronto */
static float ao, ac;
static const char *sigla(int l) {
    static char b[2][8]; const int t = r8(TIMES + (uint32_t)l); const FdsClube *c = fds_clube(t); char n[64] = "";
    if (c->sec && c->sigla[0]) snprintf(b[l], 8, "%s", c->sigla);
    else { fds_nome_time(t, n, sizeof n); sem_acento(n, b[l], 4); }
    return b[l];
}
static void d_ordem(void) {
    const float X = 180, Y = 84, L = 920, A = 568, C = 430;
    tela_ret(X, Y, L, A, 0xF4F5F1FFu, 0xF4F5F1FFu, 0, 0, 0); cx(X, Y, L, 56, TINTA); tela_texto(1, 28, X + 24, Y + 13, BRANCO, "P\xC3\xAAnaltis: ordem das cobran\xC3\xA7" "as");
    for (int l = 0; l < 2; l++) {
        const float x = X + 20 + (C + 20) * (float)l; char nome[64], pos[8], t[8]; int num, cur = -1, mar = -1, pronto = 0, meu = 0;
        for (int c = 0; c < 4; c++) if (r8(0x800758DDu + (uint32_t)c) == l) {
            const uint32_t e = ESCOLHA + 7u * (uint32_t)l; meu = 1; cur = r8(e); if (r8(e + 1)) mar = r8(e + 3); if (r8(e + 6)) pronto = 1;
        }
        fds_nome_time(r8(TIMES + (uint32_t)l), nome, sizeof nome); tela_ret(x, Y + 68, 8, 28, kit[l], kit[l], 0, 1, 0x15181C50u); tela_texto(1, 23, x + 16, Y + 71, TINTA, nome);
        { const char *s = pronto ? "Pronto" : meu ? "Voc\xC3\xAA" : ""; tela_texto(1, 18, x + C - 8 - tela_largura(1, 18, s), Y + 74, pronto ? 0x1C7A45FF : CINZA, s); }
        for (int r = 0; r < 11; r++) {
            const float y = Y + 104 + 36 * (float)r + (r > 4 ? 10 : 0); const int id = r8(ORDEM + 23u * (uint32_t)l + (uint32_t)r) + 11 * l, s = r == cur && !pronto; const Cor k = s ? BRANCO : TINTA;
            cx(x, y, C, 33, s ? TINTA : r == mar ? 0xFFD23FFFu : r < 5 ? BRANCO : 0xFFFFFF80u);
            snprintf(t, sizeof t, "%d", r + 1); meio(1, 18, x + 20, y + 7, s ? 0xFFD23FFF : CINZA, t);
            if (id < 1 || id > 22) continue;
            quem(id, nome, pos, &num); snprintf(t, sizeof t, "%d", num); meio(1, 20, x + 62, y + 6, k, t); tela_texto(1, 20, x + 90, y + 6, k, nome);
            if (r == mar && s) cx(x, y, 6, 33, 0xFFD23FFF);
            if (*pos) { cx(x + C - 50, y + 6, 42, 21, cor_pos(pos)); meio(1, 15, x + C - 29, y + 9, BRANCO, pos); }
        }
    }
    {
        const float y = Y + A - 36; float x = X + 24;
        tela_ret(x, y + 2, 18, 18, 0, 0, 9, 3, 0xC2372EFF); tela_texto(0, 20, x + 28, y, TINTA, "Marca um jogador e depois o outro para trocar"); x += 28 + tela_largura(0, 20, "Marca um jogador e depois o outro para trocar") + 36;
        tela_ret(x, y + 2, 18, 18, 0, 0, 0, 3, 0xB0469AFF); tela_texto(0, 20, x + 28, y, TINTA, "Concluir");
    }
}
static void d_cobra(void) {
    const int id = r8(0x8007B844u); const float L = 340, x = 640 - L / 2, y = 592;
    if (id >= 1 && id <= 22) { const int l = r8(fds_jog(id) + J_TIME) & 1; placa(l, id, -1, 636); }
    cx(x, y, L, 92, TINTA);
    for (int l = 0; l < 2; l++) {
        const float yy = y + 46 * (float)l; char t[8];
        cx(x, yy + 4, 6, 38, kit[l]); tela_texto(1, 24, x + 20, yy + 11, BRANCO, sigla(l));
        for (int k = 0; k < 5; k++) { const int v = marca[l][k]; const float cx_ = x + 104 + 36 * (float)k; const Cor c = v == 1 ? 0x3DDC84FF : v == 2 ? 0xE2473CFF : 0; tela_ret(cx_, yy + 11, 24, 24, c, c, 12, v ? 0 : 2, 0xFFFFFF60u); if (v == 2) cx(cx_ + 6, yy + 21, 12, 4, BRANCO); }
        snprintf(t, sizeof t, "%d", r8(0x8007570Cu + (uint32_t)l)); meio(1, 28, x + L - 28, yy + 9, 0xFFD23FFF, t);
    }
    cx(x + 14, y + 45.5f, L - 28, 1, 0xFFFFFF30u);
}
static float anda(float v, int alvo) { return alvo ? fminf(1, v + .125f) : fmaxf(0, v - .2f); }
static int viu_agora(uint32_t q) { return q - aviso.q > 30 && ((viu_placa[0] && q - viu_placa[0] < 6) || (viu_placa[1] && q - viu_placa[1] < 6)); }       /* as placas voltaram: é a cobrança */
int fds_faixa_ativa(void) {             /* menus.c pergunta uma vez por quadro, antes de montar a lista */
    const uint32_t q = fds_quadro(); const int pode = ligada && tela_viva() && fds_partida() && r8(FASE) == 6 && !fds_menu_aberto() && !fds_nativo_cobre();
    if (!pode) { ap[0] = ap[1] = ar = af = al = av = at = ao = ac = 0; return 0; }
    ao = anda(ao, viu_ordem && q - viu_ordem < 4); ac = anda(ac, viu_cobra && q - viu_cobra < 6);
    ve_trocas(); at = anda(at, tem_troca());
    for (int l = 0; l < 2; l++) ap[l] = anda(ap[l], viu_placa[l] && q - viu_placa[l] < 6);
    ar = anda(ar, viu_radar && q - viu_radar < 6);
    af = anda(af, viu_ficha && q - viu_ficha < 6 && q - ficha0 > 130);      /* depois da tarja do gol */
    al = anda(al, let_qual >= 0 && q - let_q < 4);
    if (aviso.cartao && !aviso.mostra && viu_multa && q - viu_multa < 6) {      /* o juiz mostra o cartão: sai a falta, entra ele */
        if (av > 0) av = fmaxf(0, av - .2f); else { aviso.mostra = 1; aviso.q = q; }
    } else av = anda(av, aviso.q && (q - aviso.q < (aviso.mostra ? 100u : 160u) || (aviso.mostra && q - viu_multa < 6)) && !viu_agora(q) && (av > 0 || (ap[0] <= 0 && ap[1] <= 0 && ar <= 0)));
    return ao > 0 || ac > 0 || av > 0 || at > 0 || ap[0] > 0 || ap[1] > 0 || ar > 0 || af > 0 || al > 0;
}
void fds_faixa_desenha(void) {
    cores();
    for (int l = 0; l < 2; l++) if (ap[l] > 0) {
        int gente = 0; const float r = (1 - ap[l]) * (1 - ap[l]);
        tela_muda(0, 60 * r, 1, ap[l]);
        for (int c = 0; c < 4; c++) { const int id = r8(0x800758EBu + (uint32_t)c); if (do_lado(id, l)) { placa(l, id, c, 636 - 84.f * (float)gente); gente++; } }
        if (!gente) { const int id = do_computador(l); if (id) placa(l, id, -1, 636); }
    }
    if (ar > 0) { tela_muda(0, 60 * (1 - ar) * (1 - ar), 1, ar); d_radar(); }
    if (al > 0 && let_qual >= 0) {
        const char *t = LETREIRO[let_qual].pt; const float w = tela_largura(1, 40, t) + 72, x = 640 - w / 2, y = 236;
        tela_muda(-40 * (1 - al) * (1 - al), 0, 1, al);
        cx(x, y, w, 66, TINTA); cx(x, y, 8, 66, 0xFFD23FFF); tela_texto(1, 40, x + 40, y + 11, BRANCO, t);
    }
    if (ao > 0) { tela_muda(0, 0, 1, ao); d_ordem(); }
    else if (ac > 0) { tela_muda(0, 60 * (1 - ac) * (1 - ac), 1, ac); d_cobra(); }
    if (at > 0) { tela_muda(0, -40 * (1 - at) * (1 - at), 1, at); d_trocas(); }
    if (av > 0) { tela_muda(0, 60 * (1 - av) * (1 - av), 1, av); d_aviso(); }
    if (af > 0) {                       /* quem marcou, no lugar da ficha antiga */
        const int id = r8(0x8007B844u);
        if (id >= 1 && id <= 22) { tela_muda(0, 60 * (1 - af) * (1 - af), 1, af); placa(r8(fds_jog(id) + J_TIME) & 1, id, -1, 636); }
    }
    tela_muda(0, 0, 1, 1);
}
static void quadro(void) { if (kit_q && !fds_partida()) { kit_q = 0; cpu_id[0] = cpu_id[1] = 0; campo_[0] = campo_[1] = 0; ntroca = 0; memset(carga, 0, sizeof carga); } }
static void zera(void) { ao = ac = 0; viu_ordem = viu_cobra = 0; memset(marca, 0, sizeof marca); ap[0] = ap[1] = ar = af = al = av = at = 0; campo_[0] = campo_[1] = 0; ntroca = 0; viu_troca = troca0 = 0; aviso.q = viu_multa = 0; let_qual = -1; let_q = 0; viu_ficha = 0; viu_placa[0] = viu_placa[1] = viu_radar = kit_q = 0; cpu_id[0] = cpu_id[1] = 0; memset(carga, 0, sizeof carga); radar.n = 0; }
static void carrega(void) { ligada = fds_ligado && fds_num(fds_acha("telas", 0), "faixa", 0); if (ligada) tela_liga(); zera(); }
static int comando(const char *a, char *r, int cap) {
    if (!strcmp(a, "faixa 0") || !strcmp(a, "faixa 1")) ligada = a[6] == '1';    /* compara com o desenho original */
    else if (!strcmp(a, "faixa figuras 1")) { conta = 1; vistos = 0; }
    else if (!strncmp(a, "faixa figuras ", 14)) {     /* a partir de N: paleta, tamanho, folha, onde entrou, onde saiu, quantas */
        int k = 0; conta = 0; k = snprintf(r, (size_t)cap, "{\"total\":%d,\"figuras\":[", vistos);
        for (int i = atoi(a + 14), v = 0; i < vistos && k < cap - 120; i++) k += snprintf(r + k, (size_t)(cap - k), "%s[\"%04X\",%d,%d,\"%04X\",%d,%d,%d,%d,%d]", v++ ? "," : "", visto[i].b, visto[i].q & 0xFFFF, visto[i].q >> 16, visto[i].u, visto[i].x, visto[i].y, visto[i].x1, visto[i].y1, visto[i].n);
        return snprintf(r + k, (size_t)(cap - k), "]}") + k;
    }
    else if (strcmp(a, "faixa")) return 0;
    return snprintf(r, (size_t)cap, "{\"ligada\":%d,\"placas\":[%.2f,%.2f],\"radar\":%.2f,\"pontos\":%d,\"kit\":[\"%08X\",\"%08X\"],\"cpu\":[%d,%d],\"forca\":[%d,%d],\"letreiro\":[\"%s\",\"%s\"]}", ligada, (double)ap[0], (double)ap[1], (double)ar, radar.n, kit[0], kit[1], cpu_id[0], cpu_id[1], carga[0].pct, carga[0].tipo, let_txt, let_qual < 0 ? "" : LETREIRO[let_qual].pt);
}
const FdsModulo fds_faixa = { "faixa", carrega, quadro, zera, comando };
