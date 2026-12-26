/* Movimento: o que acontece em volta das animações. Transições (uma pose vira a outra em alguns quadros), ritmo de
 * cada animação, estados (outra animação no lugar, conforme a situação) e momentos (ação num quadro certo).
 *
 * Transições e estados mudam só a pose desenhada: a ficha do jogador continua com a animação do jogo, porque as regras
 * dele olham o número da animação. O ritmo muda o passo inteiro do jogador, e assim toque, chute e corrida acompanham. */
#include "fds.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { MTRA = 256, MRIT = 255, MEST = 64, MMOM = 128, MANI = 24, PARTES = 12, QUADRO96 = 96, ATORES = 24 };
typedef struct { float q[4], t[3]; } Peca;
typedef struct { int de, para, n; } Transicao;
typedef struct { const char *nome; int ani[MANI], na, usa, livre, time, vaga, quem, bola, placar, fol0, fol1, vel0, vel1, min0, min1, chance, quadro; uint32_t vezes; } Estado;
typedef struct { int ani, quadro, time, vaga, chance; const char *acao; uint32_t vezes; } Momento;
static Transicao tra[MTRA]; static int ntra, padrao;
static int ritmo[256], nrit;
static Estado est[MEST]; static int nest;
static Momento mom[MMOM]; static int nmom;
static uint32_t rascunho, misturas;     /* um quadro de animação por ator, na memória própria */
static struct { int id, esp, t, n, resto, orig, q0, sorte, olha; uint32_t visto, relogio; Peca agora[PARTES], de[PARTES]; } ator[ATORES];

/* ---- pose ---- 8 bytes por peça: três giros de 10 bits (volta = 256) e a posição */
static float com_sinal(uint32_t v, int bits) { return (float)((int32_t)(v << (32 - bits)) >> (32 - bits)); }
static void le_peca(uint32_t a, Peca *p) {
    uint32_t g = (uint32_t)r32(a), m = (uint32_t)r32(a + 4); float s[3], c[3]; int y = (int)((m >> 6 & 0x3E0) | (m >> 16 & 31));
    for (int e = 0; e < 3; e++) { float r = com_sinal(g >> (10 * e) & 1023, 10) * 3.14159265f / 256; s[e] = sinf(r); c[e] = cosf(r); }
    p->q[0] = c[2] * c[1] * c[0] + s[2] * s[1] * s[0];      /* Rz · Ry · Rx */
    p->q[1] = c[2] * c[1] * s[0] - s[2] * s[1] * c[0];
    p->q[2] = c[2] * s[1] * c[0] + s[2] * c[1] * s[0];
    p->q[3] = s[2] * c[1] * c[0] - c[2] * s[1] * s[0];
    p->t[0] = com_sinal(m & 2047, 11); p->t[1] = (float)(g >> 31 ? -y : y); p->t[2] = com_sinal(m >> 21, 11);
}
static void grava_peca(uint32_t a, const Peca *p) {
    float w = p->q[0], x = p->q[1], y = p->q[2], z = p->q[3], sb = 2 * (w * y - z * x), k = 128 / 3.14159265f; uint32_t g[3]; int t[3];
    sb = sb > 1 ? 1 : sb < -1 ? -1 : sb;
    g[0] = (uint32_t)lroundf(atan2f(2 * (w * x + y * z), 1 - 2 * (x * x + y * y)) * k) & 1023;
    g[1] = (uint32_t)lroundf(asinf(sb) * k) & 1023;
    g[2] = (uint32_t)lroundf(atan2f(2 * (w * z + x * y), 1 - 2 * (y * y + z * z)) * k) & 1023;
    for (int e = 0; e < 3; e++) t[e] = (int)lroundf(p->t[e] < -1023 ? -1023 : p->t[e] > 1023 ? 1023 : p->t[e]);
    { uint32_t ay = (uint32_t)(t[1] < 0 ? -t[1] : t[1]);
      w32(a, g[0] | g[1] << 10 | g[2] << 20 | (t[1] < 0 ? 0x80000000u : 0));
      w32(a + 4, ((uint32_t)t[0] & 2047) | (ay & 0x3E0) << 6 | (ay & 31) << 16 | ((uint32_t)t[2] & 2047) << 21); }
}
/* O mesmo que o desenho do jogo faz com o jogador espelhado: troca os lados e inverte os giros. */
static void espelha(Peca *p) {
    static const uint8_t par[PARTES] = { 0, 1, 4, 5, 2, 3, 9, 10, 11, 6, 7, 8 }; Peca o[PARTES];
    memcpy(o, p, sizeof o);
    for (int i = 0; i < PARTES; i++) {
        const Peca *s = &o[par[i]]; Peca *d = &p[i]; float w = s->q[0], x = s->q[1], y = s->q[2], z = s->q[3];
        if (i < 2) { d->q[0] = w; d->q[1] = x; d->q[2] = -y; d->q[3] = -z; }
        else { d->q[0] = y; d->q[1] = z; d->q[2] = w; d->q[3] = x; }        /* (128 - a, b, 128 - c) */
        d->t[0] = -s->t[0]; d->t[1] = s->t[1]; d->t[2] = s->t[2];
    }
}
/* Muita animação já traz o corpo virado, e o jogo acerta a frente do jogador na troca. A pose antiga gira junto, para o corpo continuar apontando para onde estava. */
static void gira_pose(Peca *p, float a) {
    float c = cosf(a / 2), s = sinf(a / 2), cc = cosf(a), ss = sinf(a);
    if (a != 0) for (int i = 0; i < PARTES; i++) {
        float *q = p[i].q, *t = p[i].t, w = q[0], x = q[1], y = q[2], z = q[3], tx = t[0], tz = t[2];
        q[0] = c * w - s * y; q[1] = c * x + s * z; q[2] = c * y + s * w; q[3] = c * z - s * x;
        t[0] = cc * tx + ss * tz; t[2] = cc * tz - ss * tx;
    }
}
static void mistura(Peca *r, const Peca *a, const Peca *b, float k) {
    float d = 0, m = 0; for (int e = 0; e < 4; e++) d += a->q[e] * b->q[e];
    for (int e = 0; e < 4; e++) { r->q[e] = a->q[e] * (1 - k) + (d < 0 ? -b->q[e] : b->q[e]) * k; m += r->q[e] * r->q[e]; }
    m = m > 1e-9f ? 1 / sqrtf(m) : 1; for (int e = 0; e < 4; e++) r->q[e] *= m;
    for (int e = 0; e < 3; e++) r->t[e] = a->t[e] + (b->t[e] - a->t[e]) * k;
}

/* ---- estados ---- */
static int fora(int v, int a, int b) { return v < a || v > b; }
static int minuto(void) {
    int t = r8(TEMPO), tot = 9000 * (r8(DURACAO) + 1), r = r32(RELOGIO);
    if (t > 1) return 90;
    return 45 * t + (tot ? 45 * (tot - r) / tot : 0);
}
static int vale(const Estado *e, uint32_t p, int a, int *sorte) {
    int id = r8(p + J_ID), time = r8(p + J_TIME) & 1, vaga = r8(p + J_VAGA), ok = 0, d;
    for (int i = 0; i < e->na && !ok; i++) ok = e->ani[i] == a;
    if (!ok || id > 22) return 0;
    if (e->time >= 0 && r8(TIMES + time) != e->time) return 0;
    if (e->vaga >= 0 && vaga != e->vaga) return 0;
    if (e->quem && (id == 1 || id == 12) != (e->quem == 1)) return 0;
    if (e->bola && (r8(DONO) == id) != (e->bola == 1)) return 0;
    if (e->placar) { d = r8(GOLS + time) - r8(GOLS + (time ^ 1)); if (e->placar != (d > 0 ? 1 : d ? 3 : 2)) return 0; }
    if (e->fol0 > 0 || e->fol1 < 100) { int m = r32(0x800625E8u + (uint32_t)(time * 23 + vaga) * 4); if (id > 22 || fora(m > 0 ? (int)((int64_t)r32(p + J_FOLEGO) * 100 / m) : 100, e->fol0, e->fol1)) return 0; }
    if (e->vel0 > 0 || e->vel1 < 200) { int m = r8(p + 0x34D); if (fora(m ? r32(p + J_VEL) * 100 / m : 0, e->vel0, e->vel1)) return 0; }
    if (fora(minuto(), e->min0, e->min1)) return 0;
    if (e->chance < 100 && (*sorte -= e->chance) >= 0) return 0;      /* um sorteio por animação: chances 30 e 30 somam 60 */
    return 1;
}

/* No jogo original uma animação corta para a outra num quadro só (há pernas que giram 170 graus). Nos comandos novos, todas se emendam. */
enum { LISO = 3 }; static int sem_liso;
static int quadros_de(int de, int para) {   /* a regra mais específica vence */
    int n = padrao >= 0 ? padrao : fds_fifa() && !sem_liso ? LISO : 0, peso = 0;
    for (int i = 0; i < ntra; i++) {
        int k = (tra[i].para >= 0 ? 2 : 0) + (tra[i].de >= 0) + 1;
        if ((tra[i].de < 0 || tra[i].de == de) && (tra[i].para < 0 || tra[i].para == para) && k > peso) { peso = k; n = tra[i].n; }
    }
    return n;
}

/* ---- quem some ---- ensaio: desenha um por vez e anota os triângulos de cada um, onde ele cai na tela e o uso da memória de desenho */
static int olha; static struct { uint32_t quadro; int16_t i, tri, x, y; uint8_t m1, m338, lod, c344; int16_t gx, gy; int gz; uint8_t sub; } some[64]; static uint32_t nsome, usa_max, npinta; static int tri_de[ATORES];
static int traco; static void grava_traco(void);
static void pinta(CPUState *cpu) {
    uint8_t era1[ATORES]; float e[3], d[3], h, n; uint32_t p0 = (uint32_t)r32(0x8007578Cu), u;
    if (traco) grava_traco();
    if (!olha) { func_override_call_original(cpu); return; }
    npinta++;
    for (int k = 0; k < 3; k++) { e[k] = (float)r32(0x1F800000u + 4u * (uint32_t)k); d[k] = (float)r32(0x1F80000Cu + 4u * (uint32_t)k) - e[k]; }
    h = sqrtf(d[0] * d[0] + d[2] * d[2]); n = sqrtf(h * h + d[1] * d[1]);
    for (int i = 0; i < ATORES; i++) { era1[i] = r8(fds_jog(i) + 1); w8(fds_jog(i) + 1, 0); }
    for (int i = 0; i < ATORES; i++) {
        uint32_t p = fds_jog(i), a = (uint32_t)r32(0x8007578Cu); float v[3], fz, rx, z, y, L = (float)r32(0x800757F4u); int sx, sy, t;
        w8(p + 1, era1[i]); if (era1[i]) func_override_call_original(cpu); w8(p + 1, 0);
        t = tri_de[i] = (int)((uint32_t)r32(0x8007578Cu) - a) / 40;
        v[0] = (float)(int16_t)r16(p + 2) - e[0]; v[1] = (float)(int16_t)r16(p + 4) - 240 - e[1]; v[2] = (float)(int16_t)r16(p + 6) - e[2];
        fz = (v[0] * d[0] + v[2] * d[2]) / h; rx = (v[0] * d[2] - v[2] * d[0]) / h; z = (fz * h + v[1] * d[1]) / n; y = (v[1] * h - fz * d[1]) / n;
        if (z < 200) continue;
        sx = (int)(L * rx / z); sy = (int)(L * y / z);
        if (i && (i < 23 || era1[i]) && t < 25 && sx > -210 && sx < 210 && sy > -115 && sy < 115) {
            some[nsome % 64].quadro = npinta; some[nsome % 64].i = (int16_t)i; some[nsome % 64].tri = (int16_t)t; some[nsome % 64].x = (int16_t)sx; some[nsome % 64].y = (int16_t)sy;
            some[nsome % 64].m1 = era1[i]; some[nsome % 64].m338 = r8(p + 0x338); some[nsome % 64].lod = r8(p + 0x357); some[nsome % 64].c344 = r8(p + 0x344); some[nsome % 64].gx = (int16_t)r16(p + 0x14); some[nsome % 64].gy = (int16_t)r16(p + 0x16); some[nsome % 64].gz = r32(p + 0x19C); some[nsome % 64].sub = r8(SUBFASE); nsome++;
        }
    }
    for (int i = 0; i < ATORES; i++) w8(fds_jog(i) + 1, era1[i]);
    u = (uint32_t)r32(0x8007578Cu) - p0; if (u > usa_max) usa_max = u;
}

/* ---- traço ---- ensaio: grava, a cada quadro desenhado, onde e como um jogador e a bola aparecem */

static int guina(const Peca *p) { const float *q = p->q; return (int)lroundf(atan2f(2 * (q[1] * q[3] + q[0] * q[2]), 1 - 2 * (q[1] * q[1] + q[2] * q[2])) * 57.2958f); }     /* para onde a peça aponta, em graus */
static void grava_traco(void) {
    static Peca era[PARTES]; Peca a[PARTES]; uint32_t p = fds_jog(traco), pose = (uint32_t)r32(p + 0x1C); float maior = 0, m = 0; int qual = 0;
    if (r8(PARADA) || !pose) return;
    for (int j = 0; j < PARTES; j++) le_peca(pose + 8u * (uint32_t)j, &a[j]);
    if (r8(p + J_ESPELHO)) espelha(a);
    for (int j = 0; j < PARTES; j++) {
        float d = 0;
        for (int e = 0; e < 4; e++) d += a[j].q[e] * era[j].q[e];
        d = fabsf(d); d = d >= 1 ? 0 : 2 * acosf(d) * 57.2958f; m += d / PARTES; if (d > maior) { maior = d; qual = j; }
    }
    memcpy(era, a, sizeof era);
    fds_evento("traco", "\"v\":[%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d]", (int16_t)r16(p + J_X), (int16_t)r16(p + J_Z), r8(p + J_FRENTE), r8(p + J_RUMO), r32(p + J_VEL), r16(p + J_ANIM), r8(p + J_QUADRO), r8(p + J_ACAO), r8(p + J_PASSO),
        (int16_t)r16(JOG + J_X), (int16_t)r16(JOG + J_Z), (int)maior, qual, (int)m, guina(&a[0]), guina(&a[1]), ator[traco].n * 100 + ator[traco].t, r8(DONO), r8(p + 0x344), r8(p + J_ESPELHO));
}

/* ---- desenho dos jogadores ---- a rotina lê a pose pelo ponteiro da ficha: ele muda só enquanto ela roda */
static int desenha(CPUState *cpu) {
    uint32_t era[ATORES] = { 0 }; uint8_t olhava[ATORES]; int anda = !r8(PARADA); static uint32_t passada; int liso = fds_fifa() && !sem_liso, suave = padrao > 0 || ntra || liso;
    if (!fds_ligado || !(suave || nest) || !fds_partida() || r8(FASE) != 6) return 0;
    if (!rascunho && !(rascunho = psx_mod_alloc_guest_memory(ATORES * QUADRO96, 16))) return 0;
    passada++;
    for (int i = 1; i < ATORES; i++) olhava[i] = r8(fds_jog(i) + J_FRENTE);
    for (int i = 1; i < ATORES; i++) {
        uint32_t p = fds_jog(i), lista, pose, meu = rascunho + (uint32_t)i * QUADRO96; int a, ef, esp, q, k = -1, troca, nq, sorte;
        if (!r8(p + 1) || r8(p + 0x338)) { ator[i].visto = 0; continue; }
        a = ef = r16(p + J_ANIM); esp = r8(p + J_ESPELHO) != 0; q = r8(p + J_QUADRO);
        if (!ator[i].visto || ator[i].visto + 1 != passada || ator[i].orig != a || (q < ator[i].q0 && q < 3)) ator[i].sorte = fds_sorte(100);
        ator[i].orig = a; ator[i].q0 = q; sorte = ator[i].sorte;
        for (int e = 0; e < nest && k < 0; e++) if (vale(&est[e], p, a, &sorte)) k = e;
        if (k >= 0 && fds_anim(est[k].usa)) ef = est[k].usa; else k = -1;
        pose = (uint32_t)r32(p + 0x1C);
        troca = !ator[i].visto || ator[i].visto + 1 != passada || ator[i].id != ef;
        if (k >= 0) {
            int n0 = fds_anim_quadros(a); nq = fds_anim_quadros(ef); lista = fds_anim(ef);
            if (troca) { ator[i].relogio = 0; est[k].vezes++; }
            q = est[k].livre ? (int)((ator[i].relogio += (uint32_t)anda) / 2 % (uint32_t)(nq ? nq : 1)) : n0 > 1 && nq > 1 ? q * nq / n0 : 0;
            est[k].quadro = q; pose = (uint32_t)r32(lista + 4u * (uint32_t)(q < nq ? q : nq - 1));
        }
        if (suave) {
            Peca nova[PARTES]; int cont = ator[i].visto && ator[i].visto + 1 == passada, muda = cont && (ator[i].id != ef || ator[i].esp != esp), virou = (int8_t)(olhava[i] - ator[i].olha);
            for (int j = 0; j < PARTES; j++) le_peca(pose + 8u * (uint32_t)j, &nova[j]);
            if (liso && k < 0) {
                float f = fds_pressa_fase(i); uint32_t l = (uint32_t)r32(p + 0x18), pr; int d = (int8_t)(olhava[i] - ator[i].olha), m = abs(d) * 6 / 10;
                /* o gesto apressado anda 1,5 passo por quadro: a pose fica no meio do caminho até a próxima, em vez de pular uma sim, uma não */
                if (f > 0 && q + 1 < fds_anim_quadros(a) && l == fds_anim(a) && (pr = (uint32_t)r32(l + 4u * (uint32_t)(q + 1)))) {
                    Peca x; for (int j = 0; j < PARTES; j++) { Peca y; le_peca(pr + 8u * (uint32_t)j, &x); mistura(&y, &nova[j], &x, f); nova[j] = y; grava_peca(meu + 8u * (uint32_t)j, &y); }
                    pose = meu;
                }
                /* giro brusco no meio de uma animação se espalha por dois ou três quadros; na troca, quem cuida é gira_pose */
                if (m < 12) m = 12;
                if (cont && !muda && abs(d) > m) { w8(p + J_FRENTE, (uint8_t)(ator[i].olha + (d > 0 ? m : -m))); w8(p + 0x374, 0); }
            }
            ator[i].olha = r8(p + J_FRENTE);
            if (muda) {
                ator[i].n = quadros_de(ator[i].id, ef); ator[i].t = 0;
                memcpy(ator[i].de, ator[i].agora, sizeof ator[i].de);
                if (ator[i].esp != esp) espelha(ator[i].de);
                if (liso) gira_pose(ator[i].de, (esp ? -virou : virou) * 3.14159265f / 128);
                if (ator[i].n) misturas++;
            } else if (!cont) ator[i].n = 0;
            if (ator[i].t < ator[i].n) {
                float x = (float)(ator[i].t += anda) / (float)(ator[i].n + 1); x = x * x * (3 - 2 * x);
                for (int j = 0; j < PARTES; j++) { mistura(&ator[i].agora[j], &ator[i].de[j], &nova[j], x); grava_peca(meu + 8u * (uint32_t)j, &ator[i].agora[j]); }
                pose = meu;
            } else memcpy(ator[i].agora, nova, sizeof nova);
        }
        ator[i].id = ef; ator[i].esp = esp; ator[i].visto = passada;
        if (troca) w8(p + 0x374, 0);
        if (pose != (uint32_t)r32(p + 0x1C)) { era[i] = (uint32_t)r32(p + 0x1C); w32(p + 0x1C, pose); w8(p + 0x374, 0); if (r8(p + 0x344) == 2) w8(p + 0x344, 0); }
    }
    pinta(cpu);
    for (int i = 1; i < ATORES; i++) { if (era[i]) w32(fds_jog(i) + 0x1C, era[i]); w8(fds_jog(i) + J_FRENTE, olhava[i]); }
    return 1;
}
/* De longe o jogo pula os triângulos menores que 2 pontos (deixa 1 a cada N): some a cabeça. De câmera do projeto, desenha todos. */
/* Os triângulos dos jogadores vão para uma área só deles: na do jogo, que divide com campo e estádio, não cabia todo mundo de
   câmera aberta, e larga.c voltava por 2 segundos ao corte da tela 4:3 (jogadores inteiros sumiam). */
#define PACOTE 0x8007578Cu
#define AREA 0x48000u                   /* 23 jogadores de perto, com folga; três quadros em rodízio */
static uint32_t area, area_max;
static int atores(CPUState *cpu) {
    static uint32_t vez; uint8_t n = r8(0x800649C4u); uint32_t era = (uint32_t)r32(PACOTE), usa; int fora_ = fds_camera_de_fora();
    if (!fds_ligado || !(fora_ || fds_fifa())) return desenha(cpu);
    if (!area) area = psx_mod_alloc_gpu_dma_memory(3 * AREA, 256);
    if (area) w32(PACOTE, area + vez++ % 3 * AREA);
    if (fora_) w8(0x800649C4u, 0);
    if (!desenha(cpu)) func_override_call_original(cpu);
    if (fora_) w8(0x800649C4u, n);
    if (area) { usa = ((uint32_t)r32(PACOTE) - area) % AREA; if (usa > area_max) area_max = usa; w32(PACOTE, era); }
    return 1;
}
PSX_MOD_CONSTRUCTOR(registra_fds_movimento) { FDS_TROCA("atores", 0x800115E0u, atores, 0x27BDFF00u, 0x3C188007u, 0x271854E0u, 0x271807D4u); }

/* ---- ritmo ---- quantas vezes o passo deste jogador roda agora: 0 (espera), 1 ou mais */
int fds_ritmo(uint32_t p) {
    int id = r8(p + J_ID), a = r16(p + J_ANIM) & 255, n;
    if (!nrit || id >= ATORES || !ritmo[a]) return 1;
    n = ator[id].resto + ritmo[a]; ator[id].resto = n % 100;
    return n / 100;
}

/* ---- momentos ---- chamado depois do passo; a0 e f0 = animação e quadro de antes dele */
static void faz(CPUState *cpu, uint32_t p, const char *a) {
    while (*a) {
        const char *f = strstr(a, " ; "); size_t n = f ? (size_t)(f - a) : strlen(a); char b[200]; int v[2] = { 0, 0 };
        if (n > 199) n = 199;
        memcpy(b, a, n); b[n] = 0; a = f ? f + 3 : a + strlen(a);
        if (!strncmp(b, "impulso ", 8)) {       /* % da corrida máxima, para onde ele olha */
            fds_lista(b + 8, v, 1); w32(p + J_VEL, r8(p + 0x34D) * v[0] / 100); w8(p + J_RUMO, r8(p + J_FRENTE));
        } else if (!strncmp(b, "chute ", 6)) {  /* força e altura; só quem está com a bola */
            fds_lista(b + 6, v, 2);
            if (r8(DONO) == r8(p + J_ID)) { psx_mod_call_guest(cpu, 0x800C26F4u, cpu->gpr[31], p, r8(p + J_FRENTE), (uint32_t)v[0], (uint32_t)v[1]); w8(DONO, 0); }
        } else fds_acao(b);
    }
}
/* ---- uso ---- quantas vezes cada animação começou, em que ações, e em que quadro a bola foi tocada: "animacoes" no ensaio */
static struct { uint32_t vezes, toques, soma; uint8_t acao[4], q0, q1; } uso[256]; static int dono_era;
void fds_anim_toque(uint32_t p) {
    int a = r16(p + J_ANIM) & 255, q = r8(p + J_QUADRO);
    if (!uso[a].toques++ || q < uso[a].q0) uso[a].q0 = (uint8_t)q;
    if (q > uso[a].q1) uso[a].q1 = (uint8_t)q;
    uso[a].soma += (uint32_t)q;
}
static void anota(uint32_t p, int a, int a0) {
    int d = r8(DONO), ac = r8(p + J_ACAO), i = 0;
    if (d != dono_era && (!d || d == r8(p + J_ID))) { if (d) fds_anim_toque(p); dono_era = d; }
    if (a == a0) return;
    a &= 255; uso[a].vezes++;
    while (i < 3 && uso[a].acao[i] && uso[a].acao[i] != ac) i++;
    uso[a].acao[i] = (uint8_t)ac;
}
void fds_momentos(CPUState *cpu, uint32_t p, int a0, int f0) {
    int a = r16(p + J_ANIM), f = r8(p + J_QUADRO), time = r8(p + J_TIME) & 1;
    anota(p, a, a0);
    if (!nmom || (a == a0 && f == f0) || r8(FASE) != 6) return;
    for (int i = 0; i < nmom; i++) {
        Momento *m = &mom[i];
        if (m->ani != a || f < m->quadro || (a == a0 && f0 >= m->quadro && f >= f0) || (a != a0 && f > m->quadro + 4)) continue;
        if ((m->time >= 0 && r8(TIMES + time) != m->time) || (m->vaga >= 0 && r8(p + J_VAGA) != m->vaga)) continue;
        if (m->chance < 100 && fds_sorte(100) >= m->chance) continue;
        m->vezes++; faz(cpu, p, m->acao);
    }
}

static void carrega(void) {
    const FdsSec *s;
    padrao = fds_num(fds_acha("movimento", 0), "transicao", -1); ntra = nest = nmom = nrit = 0; memset(ritmo, 0, sizeof ritmo);
    for (int i = 0; ntra < MTRA && (s = fds_acha("transicao", i)); i++) tra[ntra++] = (Transicao){ fds_num(s, "de", -1), fds_num(s, "para", -1), fds_num(s, "quadros", 0) };
    for (int i = 0; nrit < MRIT && (s = fds_acha("ritmo", i)); i++) { int a = fds_num(s, "animacao", -1), v = fds_num(s, "velocidade", 100); if (a >= 0 && a < 256 && v >= 20 && v <= 300 && v != 100) { ritmo[a] = v; nrit++; } }
    for (int i = 0; nest < MEST && (s = fds_acha("estado", i)); i++) {
        Estado *e = &est[nest];
        *e = (Estado){ .nome = fds_txt(s, "nome", ""), .usa = fds_num(s, "usa", -1), .livre = fds_num(s, "livre", 0), .time = fds_num(s, "time", -1), .vaga = fds_num(s, "vaga", -1),
            .quem = fds_num(s, "quem", 0), .bola = fds_num(s, "bola", 0), .placar = fds_num(s, "placar", 0), .fol0 = fds_num(s, "folego_min", 0), .fol1 = fds_num(s, "folego_max", 100),
            .vel0 = fds_num(s, "velocidade_min", 0), .vel1 = fds_num(s, "velocidade_max", 200), .min0 = fds_num(s, "minuto_min", 0), .min1 = fds_num(s, "minuto_max", 200), .chance = fds_num(s, "chance", 100) };
        e->na = fds_lista(fds_txt(s, "animacoes", ""), e->ani, MANI);
        if (e->na > 0 && e->usa >= 0) nest++;
    }
    for (int i = 0; nmom < MMOM && (s = fds_acha("momento", i)); i++) {
        mom[nmom] = (Momento){ fds_num(s, "animacao", -1), fds_num(s, "quadro", 0), fds_num(s, "time", -1), fds_num(s, "vaga", -1), fds_num(s, "chance", 100), fds_txt(s, "acao", ""), 0 };
        if (mom[nmom].ani >= 0 && *mom[nmom].acao) nmom++;
    }
}
static void zera(void) { rascunho = area = 0; memset(ator, 0, sizeof ator); }

static int comando(const char *a, char *r, int cap) {
    int n;
    if (!strncmp(a, "animacoes ", 10)) {        /* [animação, quadros, vezes, toques, primeiro, médio, último quadro do toque, ações] */
        n = snprintf(r, cap, "[");
        for (int i = atoi(a + 10); i < 256 && n < cap - 80; i++) if (uso[i].vezes) n += snprintf(r + n, cap - n, "%s[%d,%d,%u,%u,%d,%u,%d,%d,%d,%d,%d]", n > 1 ? "," : "", i, fds_anim_quadros(i), (unsigned)uso[i].vezes, (unsigned)uso[i].toques,
            uso[i].q0, (unsigned)(uso[i].toques ? uso[i].soma / uso[i].toques : 0), uso[i].q1, uso[i].acao[0], uso[i].acao[1], uso[i].acao[2], uso[i].acao[3]);
        return n + snprintf(r + n, cap - n, "]");
    }
    if (!strncmp(a, "liso ", 5)) { sem_liso = a[5] == '0'; return snprintf(r, cap, "{\"liso\":%d}", !sem_liso); }     /* teste: 0 desliga */
    if (!strncmp(a, "traco ", 6)) { traco = atoi(a + 6); if (traco < 0 || traco >= ATORES) traco = 0; return snprintf(r, cap, "{\"traco\":%d}", traco); }
    if (!strncmp(a, "quem_some", 9)) {          /* "quem_some 1|0" liga ou desliga; sem número, o que foi visto */
        if (a[9] == ' ') { olha = atoi(a + 10); nsome = usa_max = npinta = 0; }
        n = snprintf(r, cap, "{\"quadros\":%u,\"total\":%u,\"usa\":%u,\"tri\":[", (unsigned)npinta, (unsigned)nsome, (unsigned)usa_max);
        for (int i = 0; i < ATORES; i++) n += snprintf(r + n, cap - n, "%s%d", i ? "," : "", tri_de[i]);
        n += snprintf(r + n, cap - n, "],\"some\":[");
        for (uint32_t i = nsome > 64 ? nsome - 64 : 0, i0 = i; i < nsome && n < cap - 80; i++) n += snprintf(r + n, cap - n, "%s[%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d]", i > i0 ? "," : "", (unsigned)some[i % 64].quadro, some[i % 64].i, some[i % 64].tri, some[i % 64].x, some[i % 64].y, some[i % 64].m1, some[i % 64].m338, some[i % 64].lod, some[i % 64].c344, some[i % 64].gx, some[i % 64].gy, some[i % 64].gz, some[i % 64].sub);
        return n + snprintf(r + n, cap - n, "]}");
    }
    if (strncmp(a, "movimento", 9) || (a[9] && a[9] != ' ')) return 0;      /* "movimento N": estados a partir do N */
    n = snprintf(r, cap, "{\"transicao\":%d,\"regras\":%d,\"misturas\":%u,\"ritmos\":%d,\"estados\":[", padrao, ntra, (unsigned)misturas, nrit);
    for (int i0 = atoi(a + 9), i = i0; i < nest && n < cap - 110; i++) { int usa = 0; for (int j = 1; j < ATORES; j++) usa += ator[j].visto && ator[j].id == est[i].usa; n += snprintf(r + n, cap - n, "%s{\"usa\":%d,\"vezes\":%u,\"agora\":%d,\"quadro\":%d}", i > i0 ? "," : "", est[i].usa, (unsigned)est[i].vezes, usa, est[i].quadro); }
    n += snprintf(r + n, cap - n, "],\"momentos\":[");
    for (int i = 0; i < nmom && n < cap - 20; i++) n += snprintf(r + n, cap - n, "%s%u", i ? "," : "", (unsigned)mom[i].vezes);
    return n + snprintf(r + n, cap - n, "]}");
}

const FdsModulo fds_movimento = { "movimento", carrega, NULL, zera, comando };
