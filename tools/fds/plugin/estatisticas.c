/* Estatísticas da partida, para as telas do intervalo e do fim.
 *
 * O jogo já conta, por time, finalizações, faltas, impedimentos e cartões; esses números são lidos dele.
 * Passes, posse, desarmes e cortes são contados aqui, olhando quem toca na bola. "No gol" e gols esperados (xG) são estimativas:
 * a primeira segue a última reta da bola até a linha do gol; a segunda usa distância, ângulo e quem está no caminho na hora do chute.
 * O módulo só lê a partida: nada do jogo muda. */
#include "fds.h"
#include "historico.h"
#include <math.h>
#include <string.h>

#define C_CHUTE  0x800756F2u            /* [2] cada um, contados pelo jogo */
#define C_IMPED  0x800756F4u
#define C_FALTA  0x800756F6u
#define C_VERM   0x800756F8u
#define C_AMAR   0x800756FAu
#define ULTIMO   0x8007B840u            /* quem tocou na bola por último */
#define GOL_X    13088
#define TRAVE    951
#define TRAVESSAO 634
#define VALE_CHUTE 600                  /* quadros entre receber e finalizar para o passe contar como importante */

typedef struct { int posse, passes, certos, importantes, assist, gol, desarmes, cortes, xg; } Conta;
static Conta k[2];
static struct { int id, t, l; uint32_t quando; } passe;            /* passe a caminho */
static struct { int de, para, t; uint32_t quando; } serviu;     /* o último passe certo, enquanto quem recebeu não perde a bola */
static struct { int id, t, xg; uint32_t quando; } batida;       /* o último chute, até o jogo contar */
static struct { int vale, id, t, x, y, z, dx, dy, dz, gols, serviu, l, travou; uint32_t quando; } voo;     /* o chute no ar, até alguém tocar nele */
static int dono_t, dono_id, ultimo_, vistos[2];

static int time_(int id) { return r8(fds_jog(id) + J_TIME) & 1; }
static int gente(int id) { return id > 0 && id < 23; }
static int x_(uint32_t p) { return (int16_t)r16(p + J_X); }
static int y_(uint32_t p) { return (int16_t)r16(p + J_Y); }
static int z_(uint32_t p) { return (int16_t)r16(p + J_Z); }

/* Gols esperados, em centésimos. Curva ajustada a olho a números conhecidos de futebol de verdade: pênalti 0,76; 11 m de frente, uns 0,35; 25 m, uns 0,03. */
static int espera_gol(int id) {
    const uint32_t p = fds_jog(id); const int gx = r8(p + J_LADO) ? -GOL_X : GOL_X, bx = x_(JOG), bz = z_(JOG), alto = y_(JOG) < -340;
    double x = fabs((double)gx - bx), d = hypot(x, bz), a = fabs(atan2(TRAVE - bz, x) - atan2(-TRAVE - bz, x)), l; int goleiro = 0, na_frente = 0;
    if (r8(SUBFASE) == 8 || (r8(SUBFASE) != 1 && d > 2700 && d < 3050 && abs(bz) < 200)) return 76;
    for (int i = 1; i < 23; i++) {      /* dentro do triângulo entre a bola e as traves */
        const uint32_t q = fds_jog(i); double f, m;
        if (!r8(q + 1) || r8(q + J_LADO) == r8(p + J_LADO)) continue;
        f = x > 1 ? (double)(x_(q) - bx) / (gx - bx) : 2; if (f <= 0 || f > 1.03) continue;
        m = bz + (0 - bz) * f; if (fabs(z_(q) - m) > TRAVE * f + 100) continue;
        if (i == 1 || i == 12) goleiro = 1; else na_frente++;
    }
    l = -1.704 + 1.6 * a - .0897 * d / 260 - (alto ? .9 : 0) - .35 * na_frente + (goleiro ? 0 : 1);
    { int v = (int)floor(100 / (1 + exp(-l)) + .5); return v < 1 ? 1 : v; }
}

static void cortou(int id) { k[time_(id)].cortes++; fds_lance_fim(passe.l, 0, id); fds_lance(L_CORTE, id, passe.id, 1, 0); passe.id = 0; }
static void morreu(void) { if (passe.id) fds_lance_fim(passe.l, 0, 0); passe.id = 0; }        /* saiu, ou ninguém pegou */
static void certo(int id) {
    k[passe.t].certos++; fds_lance_fim(passe.l, 1, id); serviu.de = passe.id; serviu.para = id; serviu.t = passe.t; serviu.quando = fds_quadro(); passe.id = 0;
}
static int chutou[2];                   /* o último de cada time que tocou na bola de propósito */
/* gameplay.c, na hora em que a bola sai do pé: 1 = passe, 2 = chute */
void fds_conta_toque(uint32_t p, int que) {
    const int id = r8(p + J_ID), t = r8(p + J_TIME) & 1;
    if (!gente(id) || r8(0x8007B83Bu)) return;         /* a disputa de pênaltis não conta */
    chutou[t] = id;
    if (passe.id && passe.id != id) { if (passe.t == t) certo(id); else cortou(id); }      /* de primeira */
    if (que == 1) { if (passe.id != id) { k[t].passes++; passe.l = fds_lance(L_PASSE, id, 0, 0, 0); } passe.id = id; passe.t = t; passe.quando = fds_quadro(); }
    else { batida.id = id; batida.t = t; batida.xg = espera_gol(id); batida.quando = fds_quadro(); morreu(); }
}
static void finalizou(int t) {          /* o jogo contou mais uma finalização deste time */
    const uint32_t q = fds_quadro(); int id = batida.id && batida.t == t && q - batida.quando < 90 ? batida.id : gente(r8(ULTIMO)) && time_(r8(ULTIMO)) == t ? r8(ULTIMO) : chutou[t], xg;
    if (!id) return;
    xg = batida.id == id ? batida.xg : espera_gol(id); batida.id = 0;
    k[t].xg += xg;
    voo.vale = 1; voo.id = id; voo.t = t; voo.quando = q; voo.gols = r8(GOLS + (uint32_t)t); voo.serviu = voo.travou = 0; voo.l = fds_lance(L_CHUTE, id, 0, CHUTE_FORA, xg);
    voo.x = x_(JOG); voo.y = y_(JOG); voo.z = z_(JOG); voo.dx = voo.dy = voo.dz = 0;
    if (serviu.para == id && serviu.t == t && q - serviu.quando < VALE_CHUTE) { k[t].importantes++; voo.serviu = 1; fds_lance_serviu(voo.l, serviu.de); serviu.para = 0; }
    if (fds_fifa()) fds_evento("finalizacao", "\"jogador\":%d,\"xg\":%d,\"servido\":%d", id, xg, voo.serviu);
}
static void segue_chute(void) {
    const int x = x_(JOG), y = y_(JOG), z = z_(JOG), u = r8(ULTIMO), gx = r8(fds_jog(voo.id) + J_LADO) ? -GOL_X : GOL_X; int no_gol = 0, fim = 0, entrou = 0;
    if (r8(GOLS + (uint32_t)voo.t) > voo.gols) { no_gol = fim = entrou = 1; k[voo.t].assist += voo.serviu; }
    else if ((gente(u) && u != voo.id) || (r8(DONO) && r8(DONO) != voo.id)) {      /* alguém tocou: se foi o goleiro, ia para o gol? */
        const int quem = gente(u) && u != voo.id ? u : r8(DONO); fim = 1;
        if ((quem == 1 || quem == 12) && time_(quem) != voo.t && voo.dx && (voo.dx > 0) == (gx > 0)) {
            double n = (double)(gx - voo.x) / voo.dx, zz = voo.z + voo.dz * n, yy = voo.y + voo.dy * n + 1.39 * n * n;      /* 2,79 por passo de peso */
            no_gol = n < 0 || (n < 90 && fabs(zz) < TRAVE + 40 && -yy < TRAVESSAO + 40);
        }
        if (no_gol) fds_lance(L_DEFESA, quem, voo.id, 1, 0); else if (quem != 1 && quem != 12 && time_(quem) != voo.t && !voo.travou) { voo.travou = 1; fds_lance(L_BLOQUEIO, quem, voo.id, 1, 0); }
    } else if (fds_quadro() - voo.quando > 300 || (r8(SUBFASE) != 1 && r8(SUBFASE) != 7 && fds_quadro() - voo.quando > 20)) fim = 1;
    if (x != voo.x || z != voo.z) { if (!fim) { voo.dx = x - voo.x; voo.dy = y - voo.y; voo.dz = z - voo.z; voo.x = x; voo.y = y; voo.z = z; } }
    if (!fim) return;
    fds_lance_fim(voo.l, entrou ? CHUTE_GOL : no_gol ? CHUTE_NO_GOL : voo.travou ? CHUTE_TRAVADO : CHUTE_FORA, 0);
    voo.vale = 0; k[voo.t].gol += no_gol; if (fds_fifa()) fds_evento("chute_fim", "\"jogador\":%d,\"no_gol\":%d", voo.id, no_gol);
}
void fds_conta_bloqueio(int id) { if (!gente(id) || (voo.vale && voo.travou)) return; fds_lance(L_BLOQUEIO, id, voo.vale ? voo.id : 0, 1, 0); if (voo.vale) voo.travou = 1; }
static void limpa(void) { memset(k, 0, sizeof k); passe.id = batida.id = voo.vale = serviu.para = 0; dono_t = -1; vistos[0] = vistos[1] = chutou[0] = chutou[1] = 0; }
static void quadro(void) {
    int d, u, i, t;
    if (!fds_partida() || r8(FASE) != 6 || r8(0x8007B83Bu)) return;
    for (t = 0; t < 2; t++) { const int n = r8(C_CHUTE + (uint32_t)t); if (n == vistos[t] + 1) finalizou(t); vistos[t] = n; }
    if (voo.vale) segue_chute();
    if (r8(SUBFASE) != 1) { morreu(); serviu.para = 0; dono_t = -1; return; }          /* saiu, falta ou impedimento: o passe não chegou */
    if (r8(PARADA) == 1) return;
    d = r8(DONO); u = r8(ULTIMO); i = gente(d) ? d : gente(u) && u != ultimo_ ? u : 0; ultimo_ = u;
    if (i && passe.id && i != passe.id) {
        if (time_(i) == passe.t) certo(i); else { cortou(i); dono_t = time_(i); }
    } else if (gente(d) && d == passe.id && fds_quadro() - passe.quando > 30) morreu();         /* ele mesmo pegou de volta */
    if (gente(d)) {
        t = time_(d); if (dono_t >= 0 && dono_t != t && !voo.vale) { k[t].desarmes++; fds_lance(L_DESARME, d, dono_id, 1, 0); }
        dono_t = t; dono_id = d; if (serviu.para && serviu.t != t) serviu.para = 0; else if (serviu.para && d != serviu.para && d != serviu.de) serviu.para = 0;
    } else if (voo.vale) dono_t = -1;
    if (gente(d)) k[time_(d)].posse++; else if (gente(u)) k[time_(u)].posse++;
}
/* telas: nome sem o "est_" e sem o "_a" ou "_b" */
int fds_estatistica(const char *n, size_t tam, int *v) {
    static const char *const nome[] = { "posse", "chutes", "gol", "xg", "passes", "certos", "acerto", "importantes", "assistencias", "desarmes", "cortes", "faltas", "impedimentos", "amarelos", "vermelhos" };
    int q = -1, t; const Conta *c;
    if (tam < 3 || n[tam - 2] != '_' || (n[tam - 1] != 'a' && n[tam - 1] != 'b')) return 0;
    t = n[tam - 1] == 'b'; tam -= 2; c = &k[t];
    for (int i = 0; i < (int)(sizeof nome / sizeof *nome); i++) if (strlen(nome[i]) == tam && !memcmp(nome[i], n, tam)) q = i;
    switch (q) {
    case 0: { const int s = k[0].posse + k[1].posse, a = s ? (int)(((int64_t)k[0].posse * 100 + s / 2) / s) : 50; *v = t ? 100 - a : a; return 1; }
    case 1: *v = r8(C_CHUTE + (uint32_t)t); return 1;
    case 2: *v = c->gol; return 1;
    case 3: *v = c->xg; return 1;
    case 4: *v = c->passes; return 1;
    case 5: *v = c->certos; return 1;
    case 6: *v = c->passes ? (c->certos * 100 + c->passes / 2) / c->passes : 0; return 1;
    case 7: *v = c->importantes; return 1;
    case 8: *v = c->assist; return 1;
    case 9: *v = c->desarmes; return 1;
    case 10: *v = c->cortes; return 1;
    case 11: *v = r8(C_FALTA + (uint32_t)t); return 1;
    case 12: *v = r8(C_IMPED + (uint32_t)t); return 1;
    case 13: *v = r8(C_AMAR + (uint32_t)t); return 1;
    case 14: *v = r8(C_VERM + (uint32_t)t); return 1;
    }
    return 0;
}
static int comando(const char *a, char *r, int cap) {
    int n = 0;
    if (strcmp(a, "estatisticas")) return 0;
    for (uint32_t t = 0; t < 2; t++) n += snprintf(r + n, (size_t)(cap - n), "%s{\"posse\":%d,\"chutes\":%d,\"no_gol\":%d,\"xg\":%d,\"passes\":%d,\"certos\":%d,\"importantes\":%d,\"assist\":%d,\"desarmes\":%d,\"cortes\":%d,\"faltas\":%d,\"imped\":%d,\"am\":%d,\"ver\":%d,\"gols\":%d}", t ? "," : "[",
        k[t].posse, r8(C_CHUTE + t), k[t].gol, k[t].xg, k[t].passes, k[t].certos, k[t].importantes, k[t].assist, k[t].desarmes, k[t].cortes, r8(C_FALTA + t), r8(C_IMPED + t), r8(C_AMAR + t), r8(C_VERM + t), r8(GOLS + t));
    return n + snprintf(r + n, (size_t)(cap - n), "]");
}
const FdsModulo fds_estatisticas = { "estatisticas", NULL, quadro, limpa, comando };
static int comeca(CPUState *cpu) { (void)cpu; limpa(); fds_hist_comeca(); return 0; }      /* 80084180: o jogo zera os contadores da partida */
PSX_MOD_CONSTRUCTOR(registra_fds_estatisticas) { FDS_TROCA("comeca a partida", 0x80084180u, comeca, 0x27BDFFE0u, 0xAFBF0018u, 0xAFB10014u, 0x0C049F2Du); }
