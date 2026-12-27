/* O motor tático dentro do jogo. Ele lê o campo, entrega ao motor (motor_decide.c) e devolve as decisões onde a IA do jogo
 * já escreve as dela: o destino da corrida sem bola (0x35A, 0x35C, 0x34B) e os botões de quem conduz. Assim a física, as
 * animações, os desarmes e o cansaço continuam sendo os do jogo. A IA original roda sempre antes: dela ficam os papéis de
 * quem disputa a bola solta, o bote, o goleiro e a bola parada.
 *
 * Planos: um por atalho (0 = inicial, 1 a 8 = L2 + seta) de cada time. Os que ninguém mudou saem da tática do projeto
 * (taticas.c); os mudados ficam em motor-<clube>.dat, os papéis do usuário em motor-papeis.dat e a coleção em motor-planos.dat. */
#include "fds.h"
#include "motor_jogo.h"
#include "taticas.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static double ms(void) { static double f; LARGE_INTEGER c; if (f == 0) { QueryPerformanceFrequency(&c); f = 1000.0 / (double)c.QuadPart; } QueryPerformanceCounter(&c); return (double)c.QuadPart * f; }
#else
#include <time.h>
static double ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
#endif

static int versao = 1;                  /* 0 = o motor antigo, para comparar */
static Motor mt; static MotorCampo mc;
static uint32_t passo_q; static int rodando;
static uint8_t quem[2][11];             /* número em campo de cada jogador do motor */
static struct { float x, y; int tem; } antes_[23];
static struct { double soma, max; uint32_t n; } custo;
static struct { uint32_t decide, original, passe, longo, enfiada, cruza, chute, conduz, afasta, destino; } conta;
int fds_motor_companheiros = 85;        /* qualidade das decisões dos companheiros de quem joga; a do computador vem da dificuldade */

static float entre(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static int cpu_manda(int t) { return r8(0x800758E9u + (uint32_t)t) == 0xFF; }

/* ---- planos ---- */
typedef struct { uint32_t versao; uint16_t mexidos, tam; MotorAtalho a[MOTOR_ATALHOS]; MotorPlano p[MOTOR_ATALHOS]; } Guardado;
static MotorAtalho seta_[2][MOTOR_ATALHOS];
static MotorPlano plano[2][MOTOR_ATALHOS]; static uint16_t mexido[2]; static int de[2] = { -1, -1 }, relido = 1, por_regra[2], posto[2], mudo[2] = { -1, -1 };
static MotorPlano colecao[MOTOR_COLECAO]; static int lida;
#define V_TIME 0x32324F4Du
#define V_COLECAO 0x31434F4Du
#define V_PAPEIS 0x31504F4Du
static const char *arquivo_de(int vaga) {
    static char b[32]; const char *n = fds_nome_clube(vaga); uint32_t h = 2166136261u;
    if (!n) { snprintf(b, sizeof b, "motor-vaga%d.dat", vaga); return b; }
    while (*n) h = (h ^ (uint8_t)*n++) * 16777619u;
    snprintf(b, sizeof b, "motor-%08x.dat", h); return b;
}
static const char *arquivo(int t) { return arquivo_de(r8(TIMES + t)); }
static void papel_vago(MotorPlano *p) {  /* o papel que ele usava foi apagado: volta o do gerador */
    MotorPlano g = *p; int ruim = 0;
    for (int f = 0; f < MF_N; f++) for (int i = 0; i < 11; i++) ruim |= !motor_papeis[p->f[f].papel[i]].nome[0];
    if (!ruim) return;
    motor_plano_gera(&g);
    for (int f = 0; f < MF_N; f++) for (int i = 0; i < 11; i++) if (!motor_papeis[p->f[f].papel[i]].nome[0]) p->f[f].papel[i] = g.f[f].papel[i];
}
static void le_papeis(void) {
    typedef struct { uint32_t versao; MotorPapel p[MOTOR_PAPEIS - MOTOR_PAPEIS_PRONTOS]; } Arq; uint32_t n = 0; Arq *a;
    motor_papeis_prontos(); a = (Arq *)fds_guardado_le("motor-papeis.dat", &n);
    if (a && n == sizeof *a && a->versao == V_PAPEIS) for (int i = 0; i < MOTOR_PAPEIS - MOTOR_PAPEIS_PRONTOS; i++) if (a->p[i].nome[0] && motor_papel_ok(&a->p[i])) motor_papeis[MOTOR_PAPEIS_PRONTOS + i] = a->p[i];
    free(a);
}
int fds_motor_guarda_papeis(void) {
    struct { uint32_t versao; MotorPapel p[MOTOR_PAPEIS - MOTOR_PAPEIS_PRONTOS]; } a = { V_PAPEIS };
    memcpy(a.p, motor_papeis + MOTOR_PAPEIS_PRONTOS, sizeof a.p); return fds_guardado_grava("motor-papeis.dat", &a, sizeof a);
}
static void casas_do_jogo(int t, uint8_t *o) {
    for (int i = 0; i < 10; i++) { const int x = r8(TA_CASAS + (uint32_t)(t * 20 + i)), y = r8(TA_CASAS + (uint32_t)(t * 20 + 10 + i)); o[i * 2] = (uint8_t)(x > 48 ? 48 : x); o[i * 2 + 1] = (uint8_t)(y > 104 ? 104 : y); }
}
/* O estilo de cada clube do computador: quem é mais forte propõe o jogo, quem é mais fraco espera. */
static int estilo_do_clube(int t) {
    const FdsClube *a = fds_clube(r8(TIMES + t)), *b = fds_clube(r8(TIMES + !t)); const int d = a->forca - b->forca, i = r8(TIMES + t) % 3;
    if (d >= 4) return i == 0 ? 1 : i == 1 ? 3 : 7;
    if (d <= -4) return i == 0 ? 6 : i == 1 ? 2 : 4;
    return a->ata > a->def + 3 ? 7 : a->mei > a->ata + 2 ? 1 : i == 0 ? 0 : i == 1 ? 5 : 3;
}
/* da tática do projeto (ou da guardada pela versão anterior) para o plano do motor */
static void converte(int t, int k, MotorPlano *o) {
    static const int8_t ESTILO[MOTOR_ATALHOS] = { 0, 7, 3, 2, 1, 6, 2, 1, 5 };
    static const uint8_t PRESSAO[MOTOR_ATALHOS] = { 50, 65, 80, 40, 35, 20, 35, 55, 55 };
    const FdsTatica *x = fds_tatica(t, k); uint8_t casa[20]; int est = ESTILO[k], pr = PRESSAO[k], men, lib = k == 1 || k == 7 ? 2 : k == 4 || k == 5 ? 0 : 1; const int cpu = cpu_manda(t) && !k && !x->mexida;
    casas_do_jogo(t, casa);
    if (cpu) { est = estilo_do_clube(t); pr = est == 3 ? 75 : est == 6 ? 25 : 50; }
    if (x->mexida || (!k && x->e[6] != TA_GERAL)) { if (x->e[6] != TA_GERAL) pr = 45 + x->e[6] * 10; if (x->e[1] != TA_GERAL && x->e[1] <= -10) est = 6; else if (x->e[6] != TA_GERAL && x->e[6] >= 3) est = 3; }
    men = x->e[0] == TA_GERAL || !x->e[0] ? r8(0x800758FFu + (uint32_t)t) % 5 : x->e[0] - 1;
    motor_plano_novo(o, x->nome, -1, x->tem & 1 ? x->d[0] : casa, est, men, pr, lib);
    { const int f = motor_forma_de(o->casa[0]); if (f >= 0) o->forma = (uint8_t)f; }
    if (x->tem & 2) { memcpy(o->casa[1], x->d[1], 20); motor_plano_gera(o); }
    if (x->mexida) for (int f = 0; f < MF_N; f++) {
        MotorFase *q = &o->f[f]; const int com = f == MF_SAIDA || f == MF_PROGRIDE || f == MF_ATAQUE || f == MF_GANHOU;
#define PCT(v) (uint8_t)((v) < 0 ? 0 : (v) > 100 ? 100 : (v))
        if (x->e[1] != TA_GERAL) q->c[MC_LINHA] = PCT(50 + x->e[1] * 2);
        if (x->e[2] != TA_GERAL && com) q->c[MC_PARTICIPA] = PCT(55 + x->e[2] * 2);
        if (x->e[3] != TA_GERAL) q->c[MC_AMPLITUDE] = PCT((com ? 60 : 35) + (x->e[3] - 100) * 6 / 10);
        if (x->e[4] != TA_GERAL) q->c[MC_COMPACTA] = PCT(50 + (x->e[4] - 100) / 2);
        for (int i = 0; i < 10; i++) {
            const int a = x->ordem[1][i], b = x->ordem[0][i];
            if (com) { if (a == TA_FICA) q->ordem[i][MO_AVANCAR] = -3; else if (a == TA_AREA) q->ordem[i][MO_INFILTRAR] = 2; else if (a == TA_ABRE) q->ordem[i][MO_ABRIR] = 3; else if (a == TA_BUSCA) q->ordem[i][MO_APROXIMAR] = 3; }
            else if (b == TA_VOLTA) q->ordem[i][MO_COBRIR] = 2; else if (b == TA_FRENTE) q->ordem[i][MO_AVANCAR] = 3; else if (b == TA_PRESSIONA) q->ordem[i][MO_PRESSIONAR] = 3; else if (b == TA_MARCA) q->alvo[i] = (uint8_t)(x->marca[i] + 1);
        }
        o->avancada = 1;
    }
    o->mexida = 0;
}
/* o técnico do computador: condições simples, na mesma língua das regras que o jogador escreve */
static const MotorRegra TECNICO[MOTOR_REGRAS] = {
    { { MR_PERDENDO, MR_MINUTO }, { 1, 70 }, MA_PLANO, 1, 0, 60 },
    { { MR_GANHANDO, MR_MINUTO }, { 1, 80 }, MA_PLANO, 4, 0, 60 },
    { { MR_MENOS, MR_NADA }, { 1, 0 }, MA_MENTALIDADE, 0, -1, 70 },
    { { MR_PERDENDO, MR_MINUTO }, { 2, 45 }, MA_MENTALIDADE, 0, 1, 40 },
    { { MR_CANSADO, MR_MINUTO }, { 45, 60 }, MA_COLETIVA, MC_PRESSAO, -25, 40 },
    { { MR_PRESSIONADO, MR_NADA }, { 0, 0 }, MA_COLETIVA, MC_DIRETA, 25, 30 },
    { { MR_LINHA_ALTA, MR_NADA }, { 0, 0 }, MA_COLETIVA, MC_PROFUNDA, 25, 30 },
    { { MR_RETRANCA, MR_NADA }, { 0, 0 }, MA_COLETIVA, MC_LADOS, 25, 30 },
};
static void sem_regra(void) { por_regra[0] = por_regra[1] = 0; mudo[0] = mudo[1] = -1; }
static int tem_regra(const MotorPlano *p) { for (int i = 0; i < MOTOR_REGRAS; i++) if (p->r[i].acao) return 1; return 0; }
static void carrega_time(int t) {
    uint32_t n = 0; Guardado *g;
    mexido[t] = 0; for (int k = 0; k < MOTOR_ATALHOS; k++) converte(t, k, &plano[t][k]);
    g = (Guardado *)fds_guardado_le(arquivo(t), &n);
    if (g && n == sizeof *g && g->versao == V_TIME && g->tam == sizeof(MotorPlano))
        for (int k = 0; k < MOTOR_ATALHOS; k++) if (g->mexidos >> k & 1 && motor_plano_ok(&g->p[k])) { plano[t][k] = g->p[k]; papel_vago(&plano[t][k]); mexido[t] |= (uint16_t)(1 << k); }
    memset(seta_[t], 0, sizeof seta_[t]); if (g && n == sizeof *g && g->versao == V_TIME && g->tam == sizeof(MotorPlano)) for (int k = 1; k < MOTOR_ATALHOS; k++) if (motor_atalho_ok(&g->a[k])) seta_[t][k] = g->a[k];
    free(g); if (de[t] != r8(TIMES + t)) { por_regra[t] = 0; mudo[t] = -1; } de[t] = r8(TIMES + t);
    if (cpu_manda(t) && !tem_regra(&plano[t][0])) memcpy(plano[t][0].r, TECNICO, sizeof TECNICO);
}
static void confere(void) {
    if (!motor_papeis[0].nome[0]) le_papeis();
    for (int t = 0; t < 2; t++) if (relido || de[t] != r8(TIMES + t)) carrega_time(t);
    relido = 0;
}
MotorPlano *fds_motor_plano(int t, int k) { confere(); return &plano[t & 1][k < 0 || k >= MOTOR_ATALHOS ? 0 : k]; }
int fds_motor_mexido(int t, int k) { confere(); return (mexido[t & 1] >> k & 1) || seta_[t & 1][k].tipo; }
void fds_motor_guarda(int t, int k) {   /* depois de mudar o plano k */
    static Guardado g; int algum = 0; confere(); fds_motor_nomes_vez++; g.versao = V_TIME; g.tam = sizeof(MotorPlano); t &= 1;
    if (k >= 0) { mexido[t] |= (uint16_t)(1 << k); plano[t][k].mexida = 1; }
    if (de[0] == de[1] && cpu_manda(t) && !cpu_manda(!t)) return;      /* clube contra ele mesmo: o arquivo é o de quem joga */
    g.mexidos = mexido[t]; memcpy(g.p, plano[t], sizeof g.p); if (cpu_manda(t) && !memcmp(g.p[0].r, TECNICO, sizeof TECNICO)) memset(g.p[0].r, 0, sizeof TECNICO); memcpy(g.a, seta_[t], sizeof g.a); for (int i = 0; i < MOTOR_ATALHOS; i++) algum |= seta_[t][i].tipo;
    if (!mexido[t] && !algum) fds_guardado_apaga(arquivo(t));
    else if (!fds_guardado_grava(arquivo(t), &g, sizeof g)) fds_erro("n\xC3\xA3o deu para guardar as t\xC3\xA1ticas");
    if (de[0] == de[1] && cpu_manda(0) == cpu_manda(1)) { memcpy(plano[!t], plano[t], sizeof plano[0]); mexido[!t] = mexido[t]; memcpy(seta_[!t], seta_[t], sizeof seta_[0]); }
}
/* sem partida (carreira, auxiliar): como se chama cada atalho deste clube, por cima dos nomes que já vieram do projeto */
int fds_motor_nomes_vez;
void fds_motor_nomes(int vaga, char nome[MOTOR_ATALHOS][28]) {
    uint32_t n = 0; Guardado *g = (Guardado *)fds_guardado_le(arquivo_de(vaga), &n);
    if (g && n == sizeof *g && g->versao == V_TIME && g->tam == sizeof(MotorPlano)) for (int k = 0; k < MOTOR_ATALHOS; k++) {
        const MotorAtalho *a = &g->a[k];
        if (k && a->tipo && motor_atalho_ok(a)) {
            if (a->tipo == MT_MENTAL) snprintf(nome[k], 28, "Mentalidade %+d", a->b); else if (a->tipo == MT_PRESSAO) snprintf(nome[k], 28, "Press\xC3\xA3o %+d", a->b);
            else snprintf(nome[k], 28, "%s", a->tipo == MT_POSICIONA ? motor_liberdade_nome[a->a] : motor_rapidas[a->a].nome);
        } else if (g->mexidos >> k & 1 && motor_plano_ok(&g->p[k])) snprintf(nome[k], 28, "%s", g->p[k].nome);
    }
    free(g);
}
MotorAtalho *fds_motor_seta(int t, int k) { confere(); return &seta_[t & 1][k < 0 || k >= MOTOR_ATALHOS ? 0 : k]; }
int fds_motor_atalho(int t, int k) {
    const MotorAtalho *a = fds_motor_seta(t, k); char s[48];
    if (a->tipo == MT_PLANO) return 0;
    if (!fds_motor_on()) return 1;
    { const int on = motor_atalho(&mt, t & 1, a, s, sizeof s); fds_tatica_diz(t, k, s); fds_evento("tatica_ajuste", "\"time\":%d,\"atalho\":%d,\"tipo\":%d,\"liga\":%d", t & 1, k, a->tipo, on); }
    return 1;
}
/* o que é de quem joga, não do time */
static struct { uint32_t versao; uint8_t companheiros, modo, x[2]; } meu = { 0x31414F4Du, 85, 0, { 0 } }; static int meu_lido;
static void meus(void) { uint32_t n = 0; void *a; if (meu_lido) return; meu_lido = 1; a = fds_guardado_le("motor-ajustes.dat", &n); if (a && n == sizeof meu && !memcmp(a, &meu, 4) && ((uint8_t *)a)[4] <= 100 && ((uint8_t *)a)[5] < 3) memcpy(&meu, a, sizeof meu); free(a); fds_motor_companheiros = meu.companheiros; }
int fds_motor_modo(int novo) { meus(); if (novo >= 0 && novo < 3 && novo != meu.modo) { meu.modo = (uint8_t)novo; fds_guardado_grava("motor-ajustes.dat", &meu, sizeof meu); } return meu.modo; }
void fds_motor_ajuda(int v) { meus(); fds_motor_companheiros = v < 0 ? 0 : v > 100 ? 100 : v; meu.companheiros = (uint8_t)fds_motor_companheiros; fds_guardado_grava("motor-ajustes.dat", &meu, sizeof meu); }
void fds_motor_original(int t, int k) { confere(); t &= 1; converte(t, k, &plano[t][k]); mexido[t] &= (uint16_t)~(1 << k); memset(&seta_[t][k], 0, sizeof seta_[t][k]); fds_motor_guarda(t, -1); }
void fds_motor_formacao(int t) {        /* trocou a formação na escalação: só o desenho do plano inicial acompanha */
    MotorPlano n; confere(); t &= 1; n = plano[t][0]; casas_do_jogo(t, n.casa[0]); { const int f = motor_forma_de(n.casa[0]); n.forma = (uint8_t)(f < 0 ? 255 : f); } memcpy(n.casa[1], n.casa[0], 20);
    motor_plano_simples(&plano[t][0], &n);
}
/* ---- a coleção ---- planos salvos com nome, para usar em qualquer time */
MotorPlano *fds_motor_colecao(int i) {
    if (!lida) {
        typedef struct { uint32_t versao; MotorPlano p[MOTOR_COLECAO]; } Arq; uint32_t n = 0; Arq *a; lida = 1; confere();
        a = (Arq *)fds_guardado_le("motor-planos.dat", &n);
        if (a && n == sizeof *a && a->versao == V_COLECAO) for (int k = 0; k < MOTOR_COLECAO; k++) if (a->p[k].nome[0] && motor_plano_ok(&a->p[k])) { colecao[k] = a->p[k]; papel_vago(&colecao[k]); }
        free(a);
    }
    return i < 0 || i >= MOTOR_COLECAO ? NULL : &colecao[i];
}
int fds_motor_guarda_colecao(void) {
    typedef struct { uint32_t versao; MotorPlano p[MOTOR_COLECAO]; } Arq; Arq *a = (Arq *)calloc(1, sizeof *a); int ok;
    if (!a) return 0;
    a->versao = V_COLECAO; memcpy(a->p, colecao, sizeof colecao); ok = fds_guardado_grava("motor-planos.dat", a, sizeof *a); free(a); return ok;
}

void fds_motor_apaga_papel(int i) {
    if (i < MOTOR_PAPEIS_PRONTOS || i >= MOTOR_PAPEIS) return;
    fds_motor_colecao(-1); memset(&motor_papeis[i], 0, sizeof motor_papeis[i]);
    for (int t = 0; t < 2; t++) for (int k = 0; k < MOTOR_ATALHOS; k++) papel_vago(&plano[t][k]);
    for (int k = 0; k < MOTOR_COLECAO; k++) if (colecao[k].nome[0]) papel_vago(&colecao[k]);
    fds_motor_guarda_papeis(); fds_motor_guarda_colecao(); fds_motor_guarda(0, -1); fds_motor_guarda(1, -1);
}

/* ---- o campo ---- */
int fds_motor_on(void) { return versao && rodando; }
int fds_motor_versao(void) { return versao && fds_fifa(); }
const Motor *fds_motor(void) { return &mt; }
int fds_motor_numero(int t, int i) { return quem[t & 1][i]; }
static void le_campo(float dt) {
    static const uint8_t NOTA[MN_N] = { N_VELOCIDADE, N_POS_OF, N_POS_DEF, N_MOVIMENTA, N_VISAO, N_DECISAO, N_ANTECIPA, N_COORDENA, N_MARCACAO, N_CONTENCAO, N_INTERCEPTA, N_PASSE, N_PASSE_LONGO,
        N_ENFIADA, N_CRUZA, N_DRIBLE, N_CONDUCAO, N_FINALIZA, N_CHUTE_LONGE, N_COMPOSTURA };
    static int vez; const int dono = r8(DONO), ult = r8(0x8007B843u); const float dif = r8(0x8007B8A5u) == 0 ? .35f : r8(0x8007B8A5u) == 1 ? .7f : 1.f;
    vez = vez % 22 + 1;
    for (int id = 0; id < 23; id++) {   /* a velocidade sai do que ele andou: vale para qualquer lance */
        const uint32_t p = fds_jog(id); const float x = (float)r16(p + J_X) / 260, y = -(float)r16(p + J_Z) / 260, lim = id ? 12.f : 45.f; float vx = 0, vy = 0;
        if (antes_[id].tem) { vx = (x - antes_[id].x) / dt; vy = (y - antes_[id].y) / dt; if (vx * vx + vy * vy > lim * lim) vx = vy = 0; }
        antes_[id].x = x; antes_[id].y = y; antes_[id].tem = 1;
        if (!id) { mc.bx = x; mc.by = y; mc.bh = -(float)r16(p + J_Y) / 260; if (mc.bh < 0) mc.bh = -mc.bh; mc.bvx += (vx - mc.bvx) * .6f; mc.bvy += (vy - mc.bvy) * .6f; continue; }
        {
            const int t = r8(p + J_TIME) & 1, i = (id - 1) % 11, a = r8(p + J_ACAO); MotorJog *j = &mc.j[t][i]; int m = fds_folego_max(t, r8(p + J_VAGA));
            quem[t][i] = (uint8_t)id; mc.frente[t] = r8(p + J_LADO) ? -1.f : 1.f;
            j->ativo = r8(p + 1) != 0; j->humano = r8(p + J_CTRL) < 4 && r8(p + 0x334) != 1; j->ocupado = a > 3 && a != 7;
            j->x = x; j->y = y; j->vx += (vx - j->vx) * .5f; j->vy += (vy - j->vy) * .5f; j->gas = m > 0 ? entre((float)r32(p + J_FOLEGO) / (float)m, 0, 1) : 1;
            if (id == vez || mt.agora < .2f) for (int k = 0; k < MN_N; k++) { const float n = fds_nota(p, NOTA[k]) ? (float)fds_nota_hoje(p, NOTA[k]) : 70.f; j->n[k] = entre((n - 30) / 69, 0, 1); }
        }
    }
    mc.dono_t = mc.dono_i = mc.passe_i = -1;
    if (dono > 0 && dono < 23) { mc.dono_t = r8(fds_jog(dono) + J_TIME) & 1; mc.dono_i = (dono - 1) % 11; mc.ult_t = mc.dono_t; }
    else if (ult > 0 && ult < 23) {     /* a bola viaja: para quem? */
        const uint32_t p = fds_jog(ult); const int r = r8(p + 0x346); mc.ult_t = r8(p + J_TIME) & 1;
        if (r8(p + J_CTRL) >= 4 && r > 0 && r < 23 && (r8(fds_jog(r) + J_TIME) & 1) == mc.ult_t) mc.passe_i = (r - 1) % 11;
        else if (r8(p + J_CTRL) < 4) {
            const float x = (float)r16(0x80075778u) / 260, y = -(float)r16(0x8007577Au) / 260; float m = 8;
            for (int i = 1; i < 11; i++) { const MotorJog *j = &mc.j[mc.ult_t][i]; const float d = hypotf(j->x - x, j->y - y); if (j->ativo && (ult - 1) % 11 != i && d < m) { m = d; mc.passe_i = i; } }
        }
    }
    mc.t = mt.agora; mc.viva = r8(SUBFASE) == 1; mc.placar[0] = r8(GOLS); mc.placar[1] = r8(GOLS + 1); mc.minuto = fds_minuto();
    for (int t = 0; t < 2; t++) mc.qualidade[t] = cpu_manda(t) ? dif : (float)fds_motor_companheiros / 100;
}
/* a dificuldade que vale para este jogador, ou -1 = a da partida */
int fds_motor_dificuldade(uint32_t p) {
    if (!fds_motor_versao() || cpu_manda(r8(p + J_TIME) & 1)) return -1;
    return fds_motor_companheiros < 40 ? 0 : fds_motor_companheiros < 75 ? 1 : 2;
}
void fds_motor_pensa(uint32_t p);
static void quadro(void) {
    uint32_t q; int n; double a;
    if (!versao || !fds_fifa() || !fds_partida() || r8(FASE) != 6) { rodando = 0; if (!fds_partida()) sem_regra(); return; }
    if (!rodando) { meus(); rodando = 1; relido = 1; motor_zera(&mt, (uint32_t)fds_sorte(1 << 30) + 1); memset(antes_, 0, sizeof antes_); memset(&mc, 0, sizeof mc); passo_q = (uint32_t)r32(QUADRO) - 2; }
    q = (uint32_t)r32(QUADRO); n = (int)(q - passo_q);
    if (n < 0 || n > 60) { passo_q = q; memset(antes_, 0, sizeof antes_); return; }       /* estado carregado, ou o jogo ficou parado */
    if (n < 2 || r8(PARADA)) { if (r8(PARADA)) passo_q = q; return; }
    a = ms(); confere(); passo_q = q;
    for (int t = 0; t < 2; t++) {
        const int pede = mt.t[t].pede_plano, ativa = fds_tatica_ativa(t);
        if (por_regra[t] && ativa != posto[t]) { por_regra[t] = 0; mudo[t] = posto[t]; }       /* ele escolheu outro: vale a escolha até a regra mudar de ideia */
        if (pede != mudo[t]) mudo[t] = -1;
        if (!por_regra[t] && ativa) ;      /* escolheu na mão: a regra espera ele voltar ao plano inicial */
        else if (pede >= 0 && pede < MOTOR_ATALHOS && pede != mudo[t]) {
            por_regra[t] = 1;
            if (ativa != pede) fds_tatica_poe(t, pede, !cpu_manda(t));
            posto[t] = pede;
        } else if (pede < 0 && por_regra[t]) { if (ativa) fds_tatica_poe(t, 0, !cpu_manda(t)); por_regra[t] = 0; }
        mt.plano[t] = &plano[t][fds_tatica_ativa(t)]; mt.regras[t] = plano[t][0].r;
    }
    le_campo((float)n / 30); motor_passo(&mt, &mc, (float)n / 30);
    for (int id = 2; id < 23; id++) if (id != 12) fds_motor_pensa(fds_jog(id));       /* o jogo pensa por um jogador de cada vez; o destino novo não espera a vez dele */
    a = ms() - a; custo.soma += a; custo.n++; if (a > custo.max) custo.max = a;
}

/* ---- entregas ---- */
static void ao_jogo(int t, float x, float y, int *ox, int *oz) {
    *ox = (int)entre(mc.frente[t] * x * 260, -0x2E08, 0x2E08); *oz = (int)entre(-mc.frente[t] * y * 260, -0x1EF0, 0x1EF0);
}
int fds_motor_posto(uint32_t p, int *x, int *z) {       /* o lugar dele no time; 0 = fica o do jogo */
    const int id = r8(p + J_ID), t = r8(p + J_TIME) & 1, i = (id - 1) % 11;
    if (!fds_motor_on() || r8(SUBFASE) != 1 || id < 1 || id > 22 || !i || !mt.t[t].pronto) return 0;
    ao_jogo(t, mt.t[t].ref[i][0], mt.t[t].ref[i][1], x, z); return 1;
}
static uint32_t porque_[5], fora_[8], acao_[64];
void fds_motor_pensa(uint32_t p) {      /* depois da IA do jogo */
    const int id = r8(p + J_ID), t = r8(p + J_TIME) & 1, i = (id - 1) % 11, dono = r8(DONO); int x, z, ob; float dx, dy, d, db; const MotorTime *k = &mt.t[t]; const MotorJog *j = &mc.j[t][i];
    porque_[0]++;
    if (!fds_motor_on() || r8(SUBFASE) != 1 || id < 1 || id > 22 || !i || id == dono || r8(p + 0x334) != 1 || r8(p + J_ACAO) != 7 || !k->pronto) { porque_[1]++; return; }
    ob = k->ob[i]; if (ob == OB_NADA || ob == OB_BOLA || ob == OB_HUMANO || ob == OB_RECEBER) { porque_[2]++; return; }
    dx = (float)r16(p + J_X) - (float)r16(JOG + J_X); dy = (float)r16(p + J_Z) - (float)r16(JOG + J_Z); db = sqrtf(dx * dx + dy * dy) / 260;
    if (!dono && (id == r8(0x8007B846u + 2u * (r8(p + J_LADO) & 1)) || i == mc.passe_i || db < 4)) { porque_[3]++; return; }      /* bola solta ou no ar: quem vai nela é com o jogo */
    if (dono && (r8(fds_jog(dono) + J_TIME) & 1) != t && db < 3 && (ob == OB_PRESSIONAR || ob == OB_CONTER || ob == OB_DOBRAR)) { porque_[4]++; return; }     /* o bote também */
    ao_jogo(t, k->alvo[i][0], k->alvo[i][1], &x, &z); conta.destino++;
    dx = k->alvo[i][0] - mc.frente[t] * j->x; dy = k->alvo[i][1] - mc.frente[t] * j->y; d = sqrtf(dx * dx + dy * dy);
    w16(p + 0x35A, x); w16(p + 0x35C, z);
    if (db > 3) w16(p + J_APERTA, 0);
    {
        const uint16_t corre = (uint16_t)r16(0x80075888u + 2u * r8(p + J_CTRL)); const int vai = k->corre[i] && d > 1.5f;
        w8(p + 0x34B, vai ? 0x30 : d > 4 ? 0x2B : d > 1.5f ? 0x28 : 0x20);
        w16(p + 0x36E, vai ? (uint16_t)r16(p + 0x36E) | corre : (uint16_t)r16(p + 0x36E) & ~corre);
        w16(p + J_SEGURA, vai ? (uint16_t)r16(p + J_SEGURA) | corre : (uint16_t)r16(p + J_SEGURA) & ~corre);
    }
}

/* ---- com a bola ---- */
static struct { uint32_t ate, visto; int dir, corre, tipo; } posse_[23];
static int rumo(uint32_t p, int t, float x, float y) {
    const float f = mc.frente[t], dx = f * x * 260 - (float)r16(p + J_X), dz = -f * y * 260 - (float)r16(p + J_Z); return (int)lroundf(atan2f(dz, dx) * 128 / 3.14159265f) & 255;
}
static uint16_t botao(uint32_t linha, uint32_t p) { return (uint16_t)r16(linha + 2u * r8(p + J_CTRL)); }
static void chama(CPUState *cpu, uint32_t f, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { psx_mod_call_guest(cpu, f, cpu->gpr[31], a, b, c, d); }
static int com_bola(CPUState *cpu) {    /* a decisão do jogo para quem tem a bola (jogador) */
    const uint32_t p = cpu->gpr[4], agora = (uint32_t)r32(QUADRO); const int id = r8(p + J_ID), t = r8(p + J_TIME) & 1, i = (id - 1) % 11, a = r8(p + J_ACAO); MotorJogada o; float nd;
    if (!fds_motor_on() || r8(SUBFASE) != 1 || id < 1 || id > 22 || !i || id != r8(DONO) || r8(p + 0x334) != 1 || r8(p + 0x348) != 0xFF || a > 3 || mc.dono_t != t || mc.dono_i != i) {
        conta.original++; if (fds_motor_on()) { fora_[r8(SUBFASE) != 1 ? 0 : !i ? 1 : id != r8(DONO) ? 2 : r8(p + 0x334) != 1 ? 3 : r8(p + 0x348) != 0xFF ? 4 : a > 3 ? 5 : 6]++; if (a > 3) acao_[a & 63]++; } return 0;
    }
    nd = mc.j[t][i].n[MN_DECIDE] * .6f + mc.qualidade[t] * .4f;
    if (agora - posse_[id].visto > 8) { posse_[id].ate = agora + (uint32_t)(9 - 8 * nd); posse_[id].tipo = JB_CONDUZ; posse_[id].dir = r8(p + J_FRENTE); posse_[id].corre = 0; }     /* acabou de receber */
    posse_[id].visto = agora;
    if ((int32_t)(agora - posse_[id].ate) < 0) { chama(cpu, 0x800D7668u, p, (uint32_t)posse_[id].dir, (uint32_t)posse_[id].corre, 0); return 1; }
    motor_com_bola(&mt, &mc, t, i, &o); conta.decide++; posse_[id].ate = agora + (uint32_t)(5 + 9 * (1 - nd)); posse_[id].tipo = o.tipo;
    motor_fez(&mt, t, &o);
    switch (o.tipo) {
    case JB_PASSE: conta.passe++; chama(cpu, 0x800DF9E0u, p, quem[t][o.alvo], 0, botao(0x8007586Au, p)); return 1;
    case JB_LONGO: conta.longo++; chama(cpu, 0x800DF9E0u, p, quem[t][o.alvo], 0xFF, botao(0x80075860u, p)); return 1;
    case JB_CRUZA: conta.cruza++; chama(cpu, 0x800DF9E0u, p, quem[t][o.alvo], 0xFF, botao(0x80075860u, p)); return 1;
    case JB_ENFIADA: conta.enfiada++; chama(cpu, 0x800DF9E0u, p, quem[t][o.alvo], 1, botao(0x8007587Eu, p)); return 1;
    case JB_CHUTE: conta.chute++; chama(cpu, 0x800DFBC8u, p, 0, 0, 0); return 1;
    case JB_AFASTA: conta.afasta++; chama(cpu, 0x800E3C9Cu, p, 0, 0, 0); return 1;
    case JB_PROTEGE: {                  /* de costas para quem chega */
        float m = 9, x = 0, y = 0; for (int e = 1; e < 11; e++) { const MotorJog *q = &mc.j[!t][e]; const float d = hypotf(q->x - mc.bx, q->y - mc.by); if (q->ativo && d < m) { m = d; x = q->x; y = q->y; } }
        posse_[id].corre = 0; posse_[id].dir = m < 9 ? (int)lroundf(atan2f(y - mc.by, mc.bx - x) * 128 / 3.14159265f) & 255 : r8(p + J_FRENTE); break;
    }
    case JB_CONDUZ: case JB_DRIBLA: conta.conduz++; posse_[id].dir = rumo(p, t, o.x, o.y); posse_[id].corre = o.tipo == JB_DRIBLA || o.p > .8f || mt.t[t].c[MC_RITMO] > 60; break;
    default: conta.original++; return 0;
    }
    chama(cpu, 0x800D7668u, p, (uint32_t)posse_[id].dir, (uint32_t)posse_[id].corre, 0); return 1;
}

/* ---- pedidos de fora ---- o que ele decidiu, por quê, quanto custou */
typedef struct { char *r; int cap, n, i, de; } Sai;
static void linha_(void *u, const char *l) { Sai *s = (Sai *)u; if (s->i++ >= s->de && s->n < s->cap - (int)strlen(l) - 24) { s->n += snprintf(s->r + s->n, (size_t)(s->cap - s->n), "%s\"%s\"", s->i - 1 > s->de ? "," : "", l); } }
static int comando(const char *a, char *r, int cap) {
    int t = 0, k = 0, n = 0, x = 0;
    if (strncmp(a, "motor", 5) || (a[5] && a[5] != ' ')) return 0;
    a += a[5] ? 6 : 5;
    if (sscanf(a, "versao %d", &x) == 1) { versao = x != 0; if (!versao) rodando = 0; return snprintf(r, (size_t)cap, "{\"versao\":%d}", versao); }
    if (sscanf(a, "companheiros %d", &x) == 1) { fds_motor_companheiros = x < 0 ? 0 : x > 100 ? 100 : x; return snprintf(r, (size_t)cap, "{\"companheiros\":%d}", fds_motor_companheiros); }
    if (sscanf(a, "nomes %d", &x) == 1) { char q[MOTOR_ATALHOS][28]; fds_tatica_nomes(x & 255, q); n = snprintf(r, (size_t)cap, "{\"nomes\":["); for (; k < MOTOR_ATALHOS; k++) n += snprintf(r + n, (size_t)(cap - n), "%s\"%s\"", k ? "," : "", q[k]); return n + snprintf(r + n, (size_t)(cap - n), "]}"); }
    if (sscanf(a, "campo %d", &t) == 1) {       /* cada um: objetivo, onde está, para onde vai, casa, utilidade */
        const MotorTime *m = &mt.t[t & 1]; n = snprintf(r, (size_t)cap, "{\"fase\":\"%s\",\"j\":[", motor_fase_chave[m->fase]);
        for (int i = 0; i < 11; i++) { const MotorJog *j = &mc.j[t & 1][i]; const float f = mc.frente[t & 1]; n += snprintf(r + n, (size_t)(cap - n), "%s[\"%s\",%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%d,%.2f,%d]", i ? "," : "", j->ativo ? motor_ob_nome[m->ob[i]] : "fora", f * j->x, f * j->y, m->alvo[i][0], m->alvo[i][1], m->ref[i][0], m->ref[i][1], m->casa[i], m->util[i], m->corre[i]); }
        return n + snprintf(r + n, (size_t)(cap - n), "],\"bola\":[%.1f,%.1f],\"dono\":[%d,%d]}", mc.frente[t & 1] * mc.bx, mc.frente[t & 1] * mc.by, mc.dono_t, mc.dono_i);
    }
    if (!strncmp(a, "log", 3)) {        /* log <a partir de>: as decisões, da mais antiga para a mais nova */
        int d = atoi(a + 3); if (d < mt.log_n - MOTOR_LOG) d = mt.log_n - MOTOR_LOG; if (d < 0) d = 0;
        n = snprintf(r, (size_t)cap, "{\"log\":[");
        for (x = 0; d < mt.log_n && n < cap - 200; d++) { const MotorNota *q = &mt.log[d % MOTOR_LOG]; n += snprintf(r + n, (size_t)(cap - n), "%s[%.1f,%d,%d,%d,\"%s\",%.2f,%.2f,\"%s\"]", x++ ? "," : "", q->t, q->time, q->jog, q->fase, motor_ob_nome[q->ob], q->u, q->u2, q->por ? q->por : ""); }
        return n + snprintf(r + n, (size_t)(cap - n), "],\"vai\":%d}", d);
    }
    if (sscanf(a, "medidas %d", &t) == 1) {
        MotorMedida *m = &mt.t[t & 1].m; const float q = m->quadros > 0 ? m->quadros : 1, s = m->tempo > 0 ? m->tempo : 1;
        n = snprintf(r, (size_t)cap, "{\"tempo\":%.1f,\"comprimento\":%.1f,\"entre_linhas\":%.1f,\"largura\":%.1f,\"longe_da_casa\":%.1f,\"linhas_passe\":%.2f,\"pressoes\":%.0f,\"pressoes_certas\":%.0f,\"roubadas\":%.0f,\"trocas\":%.0f,\"trocas_ruins\":%.0f,\"vaivem\":%.0f,\"decisoes\":%.0f,\"corre\":%.2f,\"gas\":%.3f,\"fases\":[",
            m->tempo, m->compacta / q, m->linhas / q, m->largura / q, m->perto / q, m->linhas_passe / q, m->pressa, m->venceu, m->roubadas, m->trocas, m->trocas_ruins, m->vaivem, m->decisoes, m->corre / s / 10, m->gas / q);
        for (int i = 0; i < MF_N; i++) n += snprintf(r + n, (size_t)(cap - n), "%s%.1f", i ? "," : "", m->fase[i]);
        n += snprintf(r + n, (size_t)(cap - n), "],\"jogadas\":[");
        for (int i = 0; i < JB_N; i++) n += snprintf(r + n, (size_t)(cap - n), "%s%.0f", i ? "," : "", m->jogada[i]);
        n += snprintf(r + n, (size_t)(cap - n), "],\"zonas\":[");
        for (int i = 0; i < 9; i++) n += snprintf(r + n, (size_t)(cap - n), "%s%.0f", i ? "," : "", m->zonas[i] / s * 10);
        n += snprintf(r + n, (size_t)(cap - n), "],\"objetivos\":{");
        x = 0; for (int i = 0; i < OB_N; i++) if (m->ob[i] > 0 && n < cap - 48) n += snprintf(r + n, (size_t)(cap - n), "%s\"%s\":%.1f", x++ ? "," : "", motor_ob_nome[i], m->ob[i] / s * 10);
        if (strstr(a, "zera")) memset(m, 0, sizeof *m);
        return n + snprintf(r + n, (size_t)(cap - n), "}}");
    }
    if (sscanf(a, "texto %d %d %d", &t, &k, &x) == 3 && k >= 0 && k < MOTOR_ATALHOS) {
        Sai s = { r, cap, 0, 0, x }; s.n = snprintf(r, (size_t)cap, "{\"linhas\":["); motor_plano_texto(fds_motor_plano(t, k), linha_, &s); return s.n + snprintf(r + s.n, (size_t)(cap - s.n), "]}");
    }
    if (sscanf(a, "muda %d %d %n", &t, &k, &n) >= 2 && n && k >= 0 && k < MOTOR_ATALHOS) {      /* só nesta partida; quem guarda é a tela */
        char e[160] = ""; const int ok = motor_plano_linha(fds_motor_plano(t, k), a + n, e, sizeof e); return snprintf(r, (size_t)cap, "{\"ok\":%d,\"erro\":\"%s\"}", ok, e);
    }
    {   /* simples <time> <atalho> <forma ou -1> <estilo> <mentalidade> <pressão> <liberdade> */
        int f, e, m, p, l; if (sscanf(a, "simples %d %d %d %d %d %d %d", &t, &k, &f, &e, &m, &p, &l) == 7 && k >= 0 && k < MOTOR_ATALHOS && f < motor_formas() && e >= 0 && e < motor_estilos() && m >= 0 && m < 5 && l >= 0 && l < 3) {
            MotorPlano *o = fds_motor_plano(t, k), q = *o; if (f >= 0) { q.forma = (uint8_t)f; motor_forma_encaixa(o->casa[0], f, q.casa[0]); memcpy(q.casa[1], q.casa[0], 20); }
            q.estilo = (uint8_t)e; q.mentalidade = (uint8_t)m; q.pressao = (uint8_t)entre((float)p, 0, 100); q.liberdade = (uint8_t)l; motor_plano_simples(o, &q); return snprintf(r, (size_t)cap, "{\"ok\":%d}", motor_plano_ok(o)); }
    }
    if (sscanf(a, "guarda %d %d", &t, &k) == 2 && k >= 0 && k < MOTOR_ATALHOS) { fds_motor_guarda(t, k); return snprintf(r, (size_t)cap, "{\"guardado\":%d}", k); }
    if (sscanf(a, "original %d %d", &t, &k) == 2 && k >= 0 && k < MOTOR_ATALHOS) { fds_motor_original(t, k); return snprintf(r, (size_t)cap, "{\"original\":%d}", k); }
    {   /* atalho <time> <seta 1 a 8> <tipo> <a> <b> <seg/5> ; aperta <time> <seta> ; ajuste <time> */
        int p, q, s; if (sscanf(a, "atalho %d %d %d %d %d %d", &t, &k, &x, &p, &q, &s) == 6 && k > 0 && k < MOTOR_ATALHOS) { const MotorAtalho m = { (uint8_t)x, (uint8_t)p, (int8_t)q, (uint8_t)s }; const int ok = motor_atalho_ok(&m); if (ok) *fds_motor_seta(t, k) = m; return snprintf(r, (size_t)cap, "{\"ok\":%d}", ok); }
    }
    if (sscanf(a, "aperta %d %d", &t, &k) == 2 && k > 0 && k < MOTOR_ATALHOS) { fds_tatica_atalho(t, fds_tatica_seta[k]); a = "ajuste"; x = 1; }
    if (x == 1 && !strcmp(a, "ajuste")) a = t & 1 ? "ajuste 1" : "ajuste 0";
    if (sscanf(a, "ajuste %d", &t) == 1) {
        const MotorAjuste *j = &mt.ajuste[t & 1]; const float *c = mt.t[t & 1].c; const FdsTaticaAviso *v = fds_tatica_aviso();
        return snprintf(r, (size_t)cap, "{\"mental\":%d,\"pressao\":%d,\"liberdade\":%d,\"rapidas\":[%d,%d,%d,%d],\"ativa\":%d,\"aviso\":\"%s\",\"linha\":%.0f,\"c_pressao\":%.0f,\"participa\":%.0f,\"direta\":%.0f}", j->mental, j->pressao, j->liberdade, j->r[0].qual, j->r[1].qual, j->r[2].qual, j->r[3].qual, fds_tatica_ativa(t & 1), v ? v->texto : "", c[MC_LINHA], c[MC_PRESSAO], c[MC_PARTICIPA], c[MC_DIRETA]);
    }
    if (!strcmp(a, "porque")) return snprintf(r, (size_t)cap, "{\"pensa\":%u,\"nao7\":%u,\"ob\":%u,\"solta\":%u,\"bote\":%u,\"fora\":[%u,%u,%u,%u,%u,%u,%u],\"b\":%u,\"1b\":%u,\"e\":%u}", porque_[0], porque_[1], porque_[2], porque_[3], porque_[4], fora_[0], fora_[1], fora_[2], fora_[3], fora_[4], fora_[5], fora_[6], acao_[0xB], acao_[0x1B], acao_[0xE]);
    if (*a && strcmp(a, "zera")) return 0;
    n = snprintf(r, (size_t)cap, "{\"versao\":%d,\"rodando\":%d,\"agora\":%.1f,\"passos\":%u,\"ms_medio\":%.4f,\"ms_max\":%.4f,\"times\":[", versao, rodando, mt.agora, custo.n, custo.n ? custo.soma / custo.n : 0, custo.max);
    for (t = 0; t < 2; t++) { const MotorTime *m = &mt.t[t]; const MotorPlano *p = &plano[t][fds_tatica_ativa(t)];
        n += snprintf(r + n, (size_t)(cap - n), "%s{\"cpu\":%d,\"plano\":\"%s\",\"atalho\":%d,\"estilo\":\"%s\",\"mentalidade\":%d,\"regra\":%d,\"fase\":\"%s\",\"qualidade\":%.2f,\"linha\":%.1f}", t ? "," : "", cpu_manda(t), p->nome, fds_tatica_ativa(t), motor_estilo_nome(p->estilo), p->mentalidade, m->mentalidade, motor_fase_chave[m->fase], mc.qualidade[t], m->linha_nossa); }
    n += snprintf(r + n, (size_t)(cap - n), "],\"conta\":{\"decide\":%u,\"original\":%u,\"passe\":%u,\"longo\":%u,\"enfiada\":%u,\"cruza\":%u,\"chute\":%u,\"conduz\":%u,\"afasta\":%u,\"destino\":%u}}",
        conta.decide, conta.original, conta.passe, conta.longo, conta.enfiada, conta.cruza, conta.chute, conta.conduz, conta.afasta, conta.destino);
    if (!strcmp(a, "zera")) { memset(&custo, 0, sizeof custo); memset(&conta, 0, sizeof conta); }
    return n;
}
static void carrega(void) { relido = 1; sem_regra(); }
static void zera(void) { rodando = 0; relido = 1; lida = 0; sem_regra(); }
const FdsModulo fds_motor_mod = { "motor", carrega, quadro, zera, comando };

PSX_MOD_CONSTRUCTOR(registra_fds_motor) {
    FDS_TROCA("com_bola", 0x800D8E84u, com_bola, 0x27BDFFD8u, 0xAFB00010u, 0x00808021u, 0xAFB20018u);
}
