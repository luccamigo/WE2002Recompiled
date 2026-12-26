/* Histórico de partida. estatisticas.c, dribles.c, gameplay.c e efeitos.c avisam cada lance; aqui ele ganha minuto e lugar do campo.
 * Os números por jogador saem todos da lista de lances, menos gols e cartões, que são os da súmula do jogo.
 * Amistoso também conta, para as telas do intervalo e do fim, mas nada vai para o disco: quem grava é a carreira. */
#include "fds.h"
#include "historico.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { MAXL = 6000, MAXP = 3000 };
static Lance L[MAXL]; static int nl;
static struct { uint8_t entrou, saiu, visto, goleiro; } em[2][23];
static struct { uint8_t gols, assist, amar, verm; } sum_[2][23];
static uint8_t sofreu_[2], fim_; static int imped_, vistos_[2];

static int limpo(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int quem(int id) { uint32_t p; int v; if (id < 1 || id > 22) return 255; p = fds_jog(id); v = r8(p + J_VAGA); return v > 22 ? 255 : v | (r8(p + J_TIME) & 1) << 7; }
static int nx(int lado, int v) { return (int16_t)(lado ? -v : v); }
static int sentido_[2]; static uint32_t na_frente[23], passou[23];
int fds_lance(int tipo, int de, int para, int res, int extra) {
    const int q = quem(de); Lance *l; int s;
    if (q == 255 || nl >= MAXL || r8(0x8007B83Bu)) return -1;
    l = &L[nl]; s = r8(fds_jog(de) + J_LADO) != 0; sentido_[q >> 7] = s;
    l->tipo = (uint8_t)tipo; l->de = (uint8_t)q; l->para = (uint8_t)quem(para); l->res = (uint8_t)res; l->min = (uint8_t)limpo(fds_minuto() + 1, 1, 120); l->extra = (uint8_t)limpo(extra, 0, 255);
    { const uint32_t p = tipo == L_PASSE || tipo == L_CHUTE ? JOG : fds_jog(de); l->x = l->x2 = (int16_t)nx(s, (int16_t)r16(p + J_X)); l->z = l->z2 = (int16_t)nx(s, (int16_t)r16(p + J_Z)); }
    if (tipo == L_PASSE || tipo == L_CHUTE) memset(na_frente, 0, sizeof na_frente);        /* soltou a bola: quem a pegar cortou, não desarmou o drible */
    return nl++;
}
void fds_lance_fim(int i, int res, int para) {
    if (i < 0 || i >= nl) return;
    { const int s = sentido_[L[i].de >> 7]; L[i].res = (uint8_t)res; if (para) L[i].para = (uint8_t)quem(para); L[i].x2 = (int16_t)nx(s, (int16_t)r16(JOG + J_X)); L[i].z2 = (int16_t)nx(s, (int16_t)r16(JOG + J_Z)); }
}
void fds_lance_serviu(int i, int para) { if (i >= 0 && i < nl) L[i].para = (uint8_t)quem(para); }
const Lance *fds_hist_lances(int *n) { *n = nl; return L; }

/* gol novo: marca o chute que o fez; sem chute contado, ou contra, vira um lance próprio */
static void gol(int s, int v) {
    if (fds_gol_contra(s, vistos_[s])) { const int u = r8(0x8007B840u); if (u > 0 && u < 23) fds_lance(L_GOL, u, 0, 1, 0); return; }
    if (v > 22) return;
    for (int i = nl - 1; i >= 0 && i > nl - 12; i--) if (L[i].tipo == L_CHUTE && L[i].de == (v | s << 7)) { L[i].res = CHUTE_GOL; return; }
    for (int i = 1; i < 23; i++) if (quem(i) == (v | s << 7)) fds_lance(L_GOL, i, 0, 0, 0);
}
/* gols, passes para gol e cartões da súmula do jogo; gol contra não é de ninguém */
static void sumula(void) {
    for (uint32_t s = 0; s < 2; s++) { const int g = r8(GOLS + s); if (vistos_[s] > g) vistos_[s] = g; while (vistos_[s] < g && vistos_[s] < 32) { gol((int)s, r8(0x800755C4u + s * 0x80 + (uint32_t)vistos_[s] * 4)); vistos_[s]++; } }
    memset(sum_, 0, sizeof sum_);
    for (uint32_t s = 0; s < 2; s++) {
        const int g = r8(GOLS + s); sofreu_[!s] = (uint8_t)g;
        for (int n = 0; n < g && n < 32; n++) { const uint32_t e = 0x800755C4u + s * 0x80 + (uint32_t)n * 4; const int v = r8(e), a = r8(e + 1); if (fds_gol_contra((int)s, n)) continue; if (v < 23) sum_[s][v].gols++; if (a < 23 && a != v) sum_[s][a].assist++; }
        for (uint32_t v = 0; v < 23; v++) { const int c = r8(0x80075568u + s * 0x17 + v) & 15; sum_[s][v].amar = c == 1; sum_[s][v].verm = c > 1; }
    }
}
void fds_hist_fecha(int fim) { if (fds_partida() && !fim_) { sumula(); fim_ = (uint8_t)(fim != 0); } }

void fds_hist_numeros(int lado, int vaga, uint16_t n[NNUM]) {
    const int eu = vaga | lado << 7; int nota; memset(n, 0, NNUM * sizeof *n);
    if (vaga < 0 || vaga > 22) return;
    for (int i = 0; i < nl; i++) {
        const Lance *l = &L[i];
        if (l->de == eu) switch (l->tipo) {
        case L_PASSE: n[N_PASSES]++; n[N_CERTOS] += l->res == 1; n[N_PERDAS] += l->res == 0 && l->para != 255; break;
        case L_CHUTE: n[N_CHUTES]++; n[N_XG] = (uint16_t)(n[N_XG] + l->extra); n[N_NOGOL] += l->res == CHUTE_NO_GOL || l->res == CHUTE_GOL; break;
        case L_DRIBLE: n[N_DRIBLES]++; n[N_DRIB_OK] += l->res; break;
        case L_FINTA: n[N_FINT_T]++; n[N_FINTA_OK] += l->res; break;
        case L_DESARME: n[N_DESARMES]++; break;
        case L_CORTE: n[N_CORTES]++; break;
        case L_BLOQUEIO: n[N_BLOQUEIOS]++; break;
        case L_DEFESA: n[N_DEFESAS]++; break;
        case L_FALTA: n[N_FALTAS]++; break;
        case L_IMPEDIMENTO: n[N_IMPED]++; break;
        } else if (l->para == eu) switch (l->tipo) {
        case L_CHUTE: n[N_CHAVE]++; break;
        case L_DESARME: n[N_PERDAS]++; break;
        case L_FALTA: n[N_SOFRIDAS]++; break;
        }
    }
    if (em[lado][vaga].visto) n[N_MIN] = (uint16_t)limpo(em[lado][vaga].saiu - em[lado][vaga].entrou, 1, 120);
    n[N_GOLS] = sum_[lado][vaga].gols; n[N_ASSIST] = sum_[lado][vaga].assist; if (n[N_CHAVE] < n[N_ASSIST]) n[N_CHAVE] = n[N_ASSIST]; n[N_AMAR] = sum_[lado][vaga].amar; n[N_VERM] = sum_[lado][vaga].verm;
    if (em[lado][vaga].goleiro) n[N_SOFRIDOS] = sofreu_[lado];
    if (n[N_MIN] < 10) return;
    /* nota: 6,0 mais o que ele fez, de 3,0 a 10. Pesos próprios do projeto */
    nota = 60 + 10 * n[N_GOLS] + 6 * n[N_ASSIST] + 2 * (n[N_CHAVE] - n[N_ASSIST]) + 2 * limpo(n[N_NOGOL] - n[N_GOLS], 0, 5) + (3 * n[N_DRIB_OK] + n[N_FINTA_OK]) / 2 + 2 * n[N_DESARMES] + 3 * n[N_CORTES] / 2 + n[N_BLOQUEIOS] + 3 * n[N_DEFESAS]
        - n[N_PERDAS] - 2 * n[N_FALTAS] - 5 * n[N_AMAR] - 20 * n[N_VERM] + limpo(sofreu_[!lado] - sofreu_[lado], -3, 3);
    if (n[N_PASSES] >= 5) nota += limpo((n[N_CERTOS] * 100 / n[N_PASSES] - 75) * limpo(n[N_PASSES], 0, 20) / 100, -6, 5);
    if (em[lado][vaga].goleiro) nota += sofreu_[lado] ? -3 * (sofreu_[lado] - 1) : 6;
    n[N_NOTA] = (uint16_t)limpo(nota, 30, 100);
}

/* drible: passou com a bola por um adversário que estava na frente, ou perdeu a bola para ele */
static int dr_id, dr_x, dr_z; static uint32_t dr_q;
static int sub(uint32_t p, int c) { return (int16_t)r16(p + (uint32_t)c); }
static void dribla(void) {
    const uint32_t q = fds_quadro(), JANELA = 90; const int d = r8(DONO); uint32_t p; double vx, vz, v;
    if (d < 1 || d > 22) return;
    p = fds_jog(d);
    if (d != dr_id) {
        if (dr_id && (r8(p + J_TIME) & 1) != (r8(fds_jog(dr_id) + J_TIME) & 1) && na_frente[d] && q - na_frente[d] < 45 && q - dr_q < 45) fds_lance(L_DRIBLE, dr_id, d, 0, 0);
        dr_id = d; dr_x = sub(p, J_X); dr_z = sub(p, J_Z); dr_q = q; memset(na_frente, 0, sizeof na_frente); memset(passou, 0, sizeof passou); return;
    }
    if (q - dr_q < 8) return;
    vx = sub(p, J_X) - dr_x; vz = sub(p, J_Z) - dr_z; v = hypot(vx, vz); dr_x += (int)vx; dr_z += (int)vz; dr_q = q;
    if (d == 1 || d == 12) return;
    for (int i = 1; i < 23; i++) {
        const uint32_t o = fds_jog(i); double x, z, l, f;
        if (!r8(o + 1) || (r8(o + J_TIME) & 1) == (r8(p + J_TIME) & 1)) continue;
        x = sub(o, J_X) - sub(p, J_X); z = sub(o, J_Z) - sub(p, J_Z); l = hypot(x, z); if (l > 1400) { na_frente[i] = 0; continue; }
        if (v < 60) continue;           /* parado não passa por ninguém */
        f = l > 1 ? (x * vx + z * vz) / (l * v) : 0;
        if (l < 620 && f > .5) na_frente[i] = q;
        else if (f < -.2 && na_frente[i] && q - na_frente[i] < JANELA) { na_frente[i] = 0; if (!passou[i] || q - passou[i] > 180) { passou[i] = q; fds_lance(L_DRIBLE, d, i, 1, 0); } }
    }
}
static void limpa(void) { nl = 0; fim_ = 0; imped_ = 0; dr_id = 0; memset(em, 0, sizeof em); memset(sum_, 0, sizeof sum_); sofreu_[0] = sofreu_[1] = 0; vistos_[0] = vistos_[1] = 0; }
static void quadro(void) {
    const int s = r8(SUBFASE);
    if (!fds_partida() || r8(FASE) != 6 || r8(0x8007B83Bu)) return;
    { const int q = r8(0x800756F4u) + r8(0x800756F5u);       /* a parada pode aparecer duas vezes; quem conta é o jogo */
      if (s == 12 && q > imped_) fds_lance(L_IMPEDIMENTO, r8(0x8007B844u), 0, 0, 0);
      if (s == 12 || q < imped_) imped_ = q; }
    if (s != 1) dr_id = 0; else if (r8(PARADA) != 1) dribla();
    if (fim_ || fds_quadro() % 30) return;
    sumula();
    if (s == 1) { const int m = limpo(fds_minuto(), 0, 120); for (int i = 1; i < 23; i++) { const uint32_t p = fds_jog(i); const int t = r8(p + J_TIME) & 1, v = r8(p + J_VAGA); if (!r8(p + 1) || v > 22) continue; if (!em[t][v].visto) { em[t][v].visto = 1; em[t][v].entrou = (uint8_t)(m < 3 ? 0 : m); } em[t][v].saiu = (uint8_t)m; em[t][v].goleiro |= i == 1 || i == 12; } }
}

/* ---- tabela das telas do intervalo e do fim: "numeros_a" e "numeros_b" ---- */
static int fila(int lado, int linha) { for (int v = 0; v < 23; v++) if (em[lado][v].visto && !linha--) return v; return -1; }
int fds_hist_linhas(int lado) { int n = 0; for (int v = 0; v < 23; v++) n += em[lado][v].visto; return n; }
int fds_hist_lugar(int lado, int linha) { return fila(lado, linha); }
void fds_hist_celula(int lado, int linha, int c, char *o, int cap) {
    static int l0 = -1, q0; static uint16_t n[NNUM]; const int v = fila(lado, linha); const size_t t = (size_t)cap; o[0] = 0;
    if (v < 0) return;
    if (l0 != (v | lado << 7) || q0 != (int)fds_quadro()) { l0 = v | lado << 7; q0 = (int)fds_quadro(); fds_hist_numeros(lado, v, n); }
    switch (c) {
    case 1: snprintf(o, t, "%d'", n[N_MIN]); break;
    case 2: snprintf(o, t, "%d", n[N_GOLS]); break;
    case 3: snprintf(o, t, "%d", n[N_ASSIST]); break;
    case 4: snprintf(o, t, "%d", n[N_CHUTES]); break;
    case 5: snprintf(o, t, "%d,%02d", n[N_XG] / 100, n[N_XG] % 100); break;
    case 6: snprintf(o, t, "%d/%d", n[N_CERTOS], n[N_PASSES]); break;
    case 7: snprintf(o, t, "%d/%d", n[N_DRIB_OK], n[N_DRIBLES]); break;
    case 8: snprintf(o, t, "%d", n[N_DESARMES]); break;
    case 9: snprintf(o, t, "%d", n[N_CORTES]); break;
    case 10: snprintf(o, t, "%d", n[N_FALTAS]); break;
    case 11: if (n[N_NOTA]) snprintf(o, t, "%d,%d", n[N_NOTA] / 10, n[N_NOTA] % 10); else snprintf(o, t, "-"); break;
    }
}

/* ---- arquivo ---- "historico-<carreira>.dat" e "lances-<carreira>-<ano>-<dia>.dat", os dois com a mesma cabeça */
typedef struct { char magica[8]; uint32_t tam, n, soma; } Cabeca;
static uint32_t soma_(const void *p, size_t n) { const uint8_t *b = p; uint32_t h = 2166136261u; while (n--) h = (h ^ *b++) * 16777619u; return h; }
static int grava_(const char *nome, const char *magica, const void *d, uint32_t tam, int n) {
    const size_t t = (size_t)tam * (size_t)n; uint8_t *b = malloc(sizeof(Cabeca) + t); Cabeca c; int ok; if (!b) return 0;
    memset(&c, 0, sizeof c); memcpy(c.magica, magica, 8); c.tam = tam; c.n = (uint32_t)n; c.soma = soma_(d, t); memcpy(b, &c, sizeof c); if (t) memcpy(b + sizeof c, d, t);
    ok = fds_guardado_grava(nome, b, (uint32_t)(sizeof c + t)); free(b); return ok;
}
static void *le_(const char *nome, const char *magica, uint32_t tam, int max, int *n) {
    uint32_t t; uint8_t *b = fds_guardado_le(nome, &t); Cabeca c; *n = 0; if (!b) return NULL;
    if (t < sizeof c || (memcpy(&c, b, sizeof c), memcmp(c.magica, magica, 8)) || c.tam != tam || c.n > (uint32_t)max || t != sizeof c + (size_t)tam * c.n || c.soma != soma_(b + sizeof c, t - sizeof c)) { free(b); fds_erro("historico: %s nao abre", nome); return NULL; }
    memmove(b, b + sizeof c, t - sizeof c); *n = (int)c.n; return b;
}
static const char *nome_h(const char *base) { static char b[80]; snprintf(b, sizeof b, "historico-%s.dat", base); return b; }
static const char *nome_l(const char *base, const HPartida *p) { static char b[96]; snprintf(b, sizeof b, "lances-%s-%d-%d.dat", base, p->ano, p->dia); return b; }
void hist_abre(Historico *h, const char *base) {
    free(h->p); snprintf(h->base, sizeof h->base, "%s", base); h->p = le_(nome_h(base), "FDSHIS1", sizeof(HPartida), MAXP, &h->n);
}
int hist_grava(const Historico *h) { return !h->n || grava_(nome_h(h->base), "FDSHIS1", h->p, sizeof(HPartida), h->n); }
int hist_poe(Historico *h, const HPartida *p, const Lance *l, int grava) {
    HPartida *n;
    if (h->n && h->p[h->n - 1].ano == p->ano && h->p[h->n - 1].dia == p->dia) h->n--;      /* a mesma partida jogada de novo */
    if (h->n >= MAXP) { memmove(h->p, h->p + 1, (size_t)(h->n - 1) * sizeof *n); h->n--; }
    if (!(n = realloc(h->p, (size_t)(h->n + 1) * sizeof *n))) return 0;
    h->p = n; h->p[h->n++] = *p;
    return !grava || (grava_(nome_l(h->base, p), "FDSLAN1", l, sizeof *l, p->nlance) && hist_grava(h));
}
void hist_apaga(const char *base) {
    Historico h; memset(&h, 0, sizeof h); hist_abre(&h, base);
    for (int i = 0; i < h.n; i++) fds_guardado_apaga(nome_l(base, &h.p[i]));
    free(h.p); fds_guardado_apaga(nome_h(base));
}
Lance *hist_lances(const Historico *h, int i, int *n) { *n = 0; return i >= 0 && i < h->n ? le_(nome_l(h->base, &h->p[i]), "FDSLAN1", sizeof(Lance), MAXL, n) : NULL; }

/* "historico" = totais por time; "historico N" = um jogador (0 a 22 do primeiro time, 128 em diante do segundo); "lances N" = doze lances a partir do N */
static int comando(const char *a, char *r, int cap) {
    int k = 0; const size_t c = (size_t)cap; uint16_t n[NNUM];
#define P(...) (k += k < cap ? snprintf(r + k, c - (size_t)k, __VA_ARGS__) : 0)
    if (!strcmp(a, "historico")) {
        P("{\"lances\":%d,\"minuto\":%d,\"times\":[", nl, fds_minuto());
        for (int s = 0; s < 2; s++) { int t[NNUM] = { 0 }; for (int v = 0; v < 23; v++) { fds_hist_numeros(s, v, n); for (int i = 0; i < NNUM; i++) t[i] += n[i]; } P("%s[", s ? "," : ""); for (int i = 0; i < NNUM; i++) P("%s%d", i ? "," : "", t[i]); P("]"); }
        P("]}"); return k;
    }
    if (!strncmp(a, "historico ", 10)) { const int v = atoi(a + 10); fds_hist_numeros(v >> 7 & 1, v & 127, n); P("["); for (int i = 0; i < NNUM; i++) P("%s%d", i ? "," : "", n[i]); P("]"); return k; }
    if (!strncmp(a, "lances ", 7)) { P("["); for (int i = atoi(a + 7), f = i + 12; i >= 0 && i < nl && i < f; i++) P("%s[%d,%d,%d,%d,%d,%d,%d,%d,%d,%d]", k > 1 ? "," : "", L[i].tipo, L[i].de, L[i].para, L[i].res, L[i].min, L[i].extra, L[i].x, L[i].z, L[i].x2, L[i].z2); P("]"); return k; }
#undef P
    return 0;
}
const FdsModulo fds_historico = { "historico", NULL, quadro, limpa, comando };
void fds_hist_comeca(void) { limpa(); }
