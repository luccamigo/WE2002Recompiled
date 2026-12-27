/* Motor tático: o que se decide. Quatro camadas, da mais lenta para a mais rápida:
 *
 *   1. máquina de estados: em qual das seis fases cada time está, com confirmação para não ficar indo e voltando;
 *   2. coordenação: o que é do time e não pode ser decidido por cada um (quem pressiona, quem marca quem, quem cobre
 *      a casa vazia, quem infiltra, quem troca de posição), com vagas limitadas;
 *   3. árvore de comportamento: qual objetivo cada jogador pode ter agora, na ordem de prioridade;
 *   4. utilidade: entre as ações possíveis daquele objetivo, a que rende mais, com histerese.
 *
 * Nada aqui é jogada ensaiada: não existe sequência de movimentos guardada, só vagas, lugares candidatos e notas. */
#include "motor.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const motor_ob_nome[OB_N] = { "nada", "bola", "receber", "refer\xC3\xAAncia", "apoiar", "entre linhas", "infiltrar", "ultrapassar", "abrir", "equilibrar", "trocar",
    "pressionar", "conter", "dobrar", "fechar linha", "marcar", "cobrir", "recompor", "proteger", "atrair", "voc\xC3\xAA" };
const char *const motor_jb_nome[JB_N] = { "nada", "passe", "longo", "enfiada", "cruzamento", "chute", "conduz", "dribla", "protege", "afasta" };

typedef struct { float x, y, vx, vy; } P4;
typedef struct {            /* o campo visto por um time */
    const MotorCampo *c; int t; P4 a[11], b[11]; float bx, by, bvx, bvy; const MotorFase *f; const float *k; MotorTime *m;
    int temos; float qual;
} Vis;

static float cabe(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float dist(float ax, float ay, float bx, float by) { ax -= bx; ay -= by; return sqrtf(ax * ax + ay * ay); }
static float mist(float a, float b, float k) { return a + (b - a) * k; }
static uint32_t sorteia(Motor *m) { uint32_t s = m->semente; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return m->semente = s; }
static float acaso(Motor *m) { return (float)(sorteia(m) & 0xFFFF) / 32767.5f - 1; }    /* -1 a 1 */
static int com_bola(int f) { return f == MF_SAIDA || f == MF_PROGRIDE || f == MF_ATAQUE || f == MF_GANHOU; }
static float ord(const MotorFase *f, int i, int o) { static const float N[4] = { 0, .35f, .7f, 1 }; const int v = i ? f->ordem[i - 1][o] : 0; return v < 0 ? -N[-v] : N[v]; }
static const uint8_t *papel(const MotorTime *m, const MotorFase *f, int i) { return motor_papeis[f->papel[i ? m->casa[i] : 0]].v; }     /* quem trocou de casa assume a função dela */
static float ordc(const Vis *v, int i, int o) { return ord(v->f, i ? v->m->casa[i] : 0, o); }
static float pp(const Vis *v, int i, int k) { return papel(v->m, v->f, i)[k] / 100.f; }
static float nota(const Vis *v, int i, int n) { return v->c->j[v->t][i].n[n]; }
static const MotorJog *jog(const Vis *v, int i) { return &v->c->j[v->t][i]; }

/* ---- atalhos ---- a ordem de quem manda, da mais forte para a mais fraca: atalho apertado agora, instrução obrigatória do
 * plano, regra da partida (a de maior prioridade), instrução do plano. */
const MotorFase *motor_fase(Motor *m, int t, int f) {
    const MotorPlano *p = m->plano[t]; const int l = m->ajuste[t].liberdade; MotorFase *o = &m->fase_livre[t];
    if (!l) return &p->f[f];
    *o = p->f[f];
    for (int i = 0; i < 10; i++) { const int x = p->casa[com_bola(f)][i * 2], y = p->casa[com_bola(f)][i * 2 + 1]; o->livre[i] = (uint8_t)(l == 3 ? x > 13 || abs(y - 52) > 24 : l == 2 ? com_bola(f) && x > 25 : 0); }
    return o;
}
int motor_atalho(Motor *m, int t, const MotorAtalho *a, char *diz, size_t cap) {
    MotorAjuste *j = &m->ajuste[t & 1]; int k = -1, vago = -1;
    if (!motor_atalho_ok(a) || a->tipo == MT_PLANO) { snprintf(diz, cap, "%s", ""); return 0; }
    if (a->tipo == MT_MENTAL) {         /* repetir o mesmo atalho volta ao plano */
        const int x = m->plano[t & 1] ? m->plano[t & 1]->mentalidade : 2; int v = x + a->b; v = v < 0 ? 0 : v > 4 ? 4 : v;
        if (j->mental == v - x) { j->mental = 0; snprintf(diz, cap, "Mentalidade do plano"); return 0; }
        j->mental = (int8_t)(v - x); snprintf(diz, cap, "%s", motor_mental_nome[v]); return j->mental != 0;
    }
    if (a->tipo == MT_PRESSAO) {
        const int v = a->b; if (j->pressao == v) { j->pressao = 0; snprintf(diz, cap, "Press\xC3\xA3o do plano"); return 0; }
        j->pressao = (int8_t)v; snprintf(diz, cap, "Press\xC3\xA3o %+d", v); return 1;
    }
    if (a->tipo == MT_POSICIONA) { const int l = a->a + 1; j->liberdade = (uint8_t)(j->liberdade == l ? 0 : l); snprintf(diz, cap, j->liberdade ? "Time %s" : "Posicionamento do plano", motor_liberdade_nome[a->a]); return j->liberdade != 0; }
    for (int i = 0; i < 4; i++) { if (j->r[i].qual == a->a + 1) k = i; else if (!j->r[i].qual && vago < 0) vago = i; }
    if (k >= 0) { j->r[k].qual = 0; snprintf(diz, cap, "Acabou: %s", motor_rapidas[a->a].nome); return 0; }
    if (vago < 0) { memmove(j->r, j->r + 1, sizeof j->r - sizeof *j->r); vago = 3; }      /* já são quatro: sai a mais antiga */
    j->r[vago].qual = (uint8_t)(a->a + 1); j->r[vago].ate = a->tipo == MT_TEMPORARIA ? m->agora + a->seg * 5.f : 0;
    if (a->tipo == MT_TEMPORARIA) snprintf(diz, cap, "%s (%d s)", motor_rapidas[a->a].nome, a->seg * 5); else snprintf(diz, cap, "%s", motor_rapidas[a->a].nome);
    return 1;
}

static void olha(Vis *v, Motor *m, MotorTime *mt, const MotorCampo *c, int t) {
    const float f = c->frente[t];
    v->c = c; v->t = t; v->m = mt; v->f = motor_fase(m, t, mt->fase); v->k = mt->c; v->temos = m->posse == t; v->qual = c->qualidade[t];
    for (int i = 0; i < 11; i++) {
        const MotorJog *a = &c->j[t][i], *b = &c->j[!t][i];
        v->a[i].x = f * a->x; v->a[i].y = f * a->y; v->a[i].vx = f * a->vx; v->a[i].vy = f * a->vy;
        v->b[i].x = f * b->x; v->b[i].y = f * b->y; v->b[i].vx = f * b->vx; v->b[i].vy = f * b->vy;
    }
    v->bx = f * c->bx; v->by = f * c->by; v->bvx = f * c->bvx; v->bvy = f * c->bvy;
}

void motor_zera(Motor *m, uint32_t semente) {
    const MotorPlano *a = m->plano[0], *b = m->plano[1]; const MotorRegra *ra = m->regras[0], *rb = m->regras[1];
    memset(m, 0, sizeof *m); m->plano[0] = a; m->plano[1] = b; m->regras[0] = ra; m->regras[1] = rb; m->semente = semente ? semente : 1; m->posse = m->posse_vem = -1;
    for (int t = 0; t < 2; t++) {
        MotorTime *k = &m->t[t]; k->fase = k->antes = k->vem = MF_DEFESA; k->pede_plano = -1; k->press_fim = -99; k->dono_antes = -1; k->ultrapassa = -1; k->press_por = k->press_acabou = "";
        for (int i = 0; i < 11; i++) { k->casa[i] = (int8_t)i; k->marca[i] = k->cobre[i] = k->fecha[i] = k->corredor[i] = -1; k->troca_t[i] = -99; }
        for (int i = 0; i < 4; i++) k->ult_alvo[i] = -1;
    }
}
static void anota(Motor *m, int t, int i, int ob, float u, int ob2, float u2, float x, float y, const char *por) {
    MotorNota *n = &m->log[m->log_n++ % MOTOR_LOG];
    n->t = m->agora; n->time = (int8_t)t; n->jog = (int8_t)i; n->ob = (int8_t)ob; n->ob2 = (int8_t)ob2; n->fase = (int8_t)m->t[t].fase; n->u = u; n->u2 = u2; n->x = x; n->y = y; n->por = por;
}

/* ---- 1. fases ---- */
static int organizada(int tem, float bx, int de) {
    if (!tem) return MF_DEFESA;
    if (bx < (de == MF_SAIDA ? -16 : -21)) return MF_SAIDA;
    if (bx > (de == MF_ATAQUE ? 14 : 19)) return MF_ATAQUE;
    return MF_PROGRIDE;
}
/* quem está na casa de outro só continua se a fase de agora deixa; senão a roda inteira se desfaz */
static void desfaz(MotorTime *k, const MotorFase *n) {
    for (int volta = 0; volta < 10; volta++) {
        int ruim = 0;
        for (int i = 1; i < 11; i++) if (k->casa[i] != i && (!n->livre[i - 1] || !motor_pode_trocar(n, i - 1, k->casa[i] - 1))) {
            int j = i; do { const int p = k->casa[j]; k->casa[j] = (int8_t)j; j = p; } while (j != i && k->casa[j] != j);
            ruim = 1;
        }
        if (!ruim) break;
    }
}
static void entra(Motor *m, int t, int f) {
    MotorTime *k = &m->t[t]; const MotorFase *n = motor_fase(m, t, f);
    if (k->fase == f) return;
    k->antes = k->fase; k->fase = f; k->fase_t = 0; k->vem = f; k->vem_t = 0; k->m.desloca = 0; k->pressiona = 0; k->recuou = 0;
    for (int i = 0; i < 11; i++) { k->pensa[i] = 0; k->infiltra[i] = 0; k->marca[i] = com_bola(f) ? -1 : k->marca[i]; k->cobre[i] = k->fecha[i] = -1; }
    desfaz(k, n);
}
static void fases(Motor *m, const MotorCampo *c, float dt) {
    int tem = c->dono_t;
    if (!c->viva) { m->posse_vem = tem; m->posse_t = 0; if (tem >= 0) m->posse = tem; }
    else if (tem >= 0) {
        if (tem != m->posse_vem) { m->posse_vem = tem; m->posse_t = 0; }
        m->posse_t += dt;
        if (tem != m->posse && (m->posse_t > .3f || m->posse < 0)) {
            const int era = m->posse; MotorTime *k = &m->t[tem]; m->posse = tem;
            if (era >= 0) { k->m.roubadas++; if (k->pressiona || m->agora - k->press_fim < 1) k->m.venceu++; entra(m, tem, MF_GANHOU); entra(m, !tem, MF_PERDEU); }
        }
    }
    for (int t = 0; t < 2; t++) {
        MotorTime *k = &m->t[t]; const MotorFase *f = &m->plano[t]->f[k->fase]; const float bx = c->frente[t] * c->bx; int vai;
        k->fase_t += dt; k->m.fase[k->fase] += dt;
        if (m->posse < 0) continue;
        vai = organizada(m->posse == t, bx, k->fase);
        if (!c->viva) { if (vai != k->fase) entra(m, t, vai); continue; }
        if (k->fase == MF_GANHOU || k->fase == MF_PERDEU) {
            int arrumados = 0, fim = k->fase_t > k->c[MC_TDURA];
            if (k->fase_t > 1.2f) {
                for (int i = 1; i < 11; i++) if (c->j[t][i].ativo && dist(c->frente[t] * c->j[t][i].x, c->frente[t] * c->j[t][i].y, k->ref[i][0], k->ref[i][1]) < 7) arrumados++;
                if (f->fim_t & ME_ARRUMOU && arrumados >= 8) fim = 1;
                if (f->fim_t & ME_CAMPO && (k->fase == MF_GANHOU ? bx > 22 : bx < -26)) fim = 1;
                if (k->fase == MF_GANHOU) { if (bx > k->m.desloca) k->m.desloca = bx; if (f->fim_t & ME_RECUOU && k->fase_t > 2 && bx < k->m.desloca - 12) fim = 1; }
                else { if (bx < k->m.desloca) k->m.desloca = bx; if (f->fim_t & ME_RECUOU && k->fase_t > 2 && bx > k->m.desloca + 12) fim = 1; }     /* eles é que recuaram */
            } else if (k->fase_t <= dt * 1.5f) k->m.desloca = bx;
            if (fim) entra(m, t, vai);
            continue;
        }
        if (vai == k->fase) { k->vem = vai; k->vem_t = 0; continue; }
        if (vai != k->vem) { k->vem = vai; k->vem_t = 0; }
        if ((k->vem_t += dt) > .4f) entra(m, t, vai);
    }
}

/* ---- regras ---- a de maior prioridade manda em cada assunto; empate, a que vem antes. Uma condição precisa durar 2 s
 * para ligar e 2 s para desligar. Instrução obrigatória não é mudada por regra nenhuma. */
static int vale_cond(const Motor *m, const MotorCampo *c, int t, int k, int v) {
    const MotorTime *a = &m->t[t], *o = &m->t[!t]; const int saldo = c->placar[t] - c->placar[!t]; int n = 0, r = 0; float g = 0;
    for (int i = 0; i < 11; i++) { n += !c->j[t][i].ativo; r += !c->j[!t][i].ativo; g += c->j[t][i].ativo ? c->j[t][i].gas : 0; }
    switch (k) {
    case MR_NADA: return 1;
    case MR_PERDENDO: return saldo <= -(v ? v : 1);
    case MR_GANHANDO: return saldo >= (v ? v : 1);
    case MR_EMPATE: return !saldo;
    case MR_MINUTO: return c->minuto >= v;
    case MR_ANTES: return c->minuto < v;
    case MR_MENOS: return n >= (v ? v : 1);
    case MR_MAIS: return r >= (v ? v : 1);
    case MR_FASE: return a->fase == v;
    case MR_PRESSIONADO: return o->m.quadros > 60 && o->superior > .35f;       /* quanto eles têm pressionado, na média recente */
    case MR_LINHA_ALTA: return a->linha_deles < 22;
    case MR_RETRANCA: return a->linha_deles > 34;
    case MR_CANSADO: return g / (float)(11 - n ? 11 - n : 1) * 100 < v;
    }
    return 0;
}
static void instrucoes(Motor *m, const MotorCampo *c, int t, float dt) {
    MotorTime *k = &m->t[t]; const MotorPlano *p = m->plano[t]; const MotorFase *f = &p->f[k->fase]; float alvo[MC_N]; int feito_m = -1, feito_e = -1, feito_p = -1, feito_c[MC_N], mental = 0, estilo = -1;
    uint8_t outro[MF_N][MC_N]; float soma[MC_N] = { 0 }, mais[MC_N] = { 0 };
    for (int i = 0; i < MC_N; i++) feito_c[i] = -1;
    for (int i = 0; i < MOTOR_REGRAS; i++) {
        const MotorRegra *r = m->regras[t] ? &m->regras[t][i] : &p->r[i]; int on = r->c[0] && r->acao && vale_cond(m, c, t, r->c[0], r->v[0]) && vale_cond(m, c, t, r->c[1], r->v[1]), P = r->prioridade;
        if (on != k->regra_on[i]) { if ((k->regra_ha[i] += dt) > 2) { k->regra_on[i] = (uint8_t)on; k->regra_ha[i] = 0; if (on) anota(m, t, -1, OB_NADA, (float)P, OB_NADA, (float)i + 1, 0, 0, "regra ligou"); } } else k->regra_ha[i] = 0;
        if (!k->regra_on[i]) continue;
        if (r->acao == MA_MENTALIDADE && P > feito_m) { feito_m = P; mental = r->quanto; }
        else if (r->acao == MA_ESTILO && P > feito_e) { feito_e = P; estilo = r->alvo; }
        else if (r->acao == MA_PLANO && P > feito_p) { feito_p = P; k->pede_plano = r->alvo; }
        else if (r->acao == MA_COLETIVA && P > feito_c[r->alvo]) { feito_c[r->alvo] = P; soma[r->alvo] = (float)r->quanto; }
    }
    {   /* os atalhos valem por cima de tudo, até da obrigatória */
        MotorAjuste *j = &m->ajuste[t];
        for (int i = 0; i < 4; i++) if (j->r[i].qual) {
            if (j->r[i].ate > 0 && m->agora > j->r[i].ate) { j->r[i].qual = 0; anota(m, t, -1, OB_NADA, 0, OB_NADA, 0, 0, 0, "o tempo do atalho acabou"); continue; }
            for (int w = 0; w < 4; w++) { const int q = motor_rapidas[j->r[i].qual - 1].m[w].k; if (q < MC_N) mais[q] += motor_rapidas[j->r[i].qual - 1].m[w].d; }
        }
        mais[MC_PRESSAO] += j->pressao; if (j->pressao) mais[MC_QUANTOS] += (float)(j->pressao / 25);
        mais[MC_LINHA] += j->mental * 8; mais[MC_PARTICIPA] += j->mental * 14; mais[MC_RISCO] += j->mental * 6; mais[MC_VERTICAL] += j->mental * 5; mais[MC_PROTEGE] -= j->mental * 8;
    }
    if (feito_p < 0) k->pede_plano = -1;
    if (estilo >= 0) motor_plano_estilo((MotorPlano *)p, estilo, outro);
    k->mentalidade = mental + m->ajuste[t].mental;
    for (int i = 0; i < MC_N; i++) {
        const int trava = f->nivel[i] == MI_OBRIGA, escolha = motor_mc[i].diz != NULL || motor_mc[i].max != 100; float x = estilo >= 0 && !trava ? (float)outro[k->fase][i] : (float)f->c[i];
        if (!trava) {
            if (!escolha && f->nivel[i] == MI_LIVRE) x = 50 + (x - 50) * .5f;       /* livre: o time segue pela metade */
            x += soma[i];
            if (i == MC_LINHA) x += (float)mental * 7; else if (i == MC_PARTICIPA) x += (float)mental * 12; else if (i == MC_RISCO || i == MC_VERTICAL) x += (float)mental * 6;
            else if (i == MC_PROTEGE) x -= (float)mental * 7; else if (i == MC_PRESSAO) x += (float)mental * 6;
        }
        x += mais[i];
        alvo[i] = cabe(x, motor_mc[i].min, motor_mc[i].max);
        k->c[i] = escolha || !k->pronto ? alvo[i] : k->c[i] + (alvo[i] - k->c[i]) * cabe(dt / .6f, 0, 1);
    }
}

/* ---- referências ---- a casa do plano é onde o jogador fica com a bola no centro da fase; daí ela anda com a bola,
 * com a compactação, com a linha e com o papel */
static const float CENTRO[MF_N] = { -30, -2, 31, -6, -14, -8 }, SEGUE[MF_N] = { .5f, .75f, .5f, .75f, .72f, .7f };
static int apos(const Vis *v) { return v->m->fase == MF_PERDEU ? (int)v->k[MC_APOS] : -1; }     /* a ordem de depois da perda, só enquanto ela vale */
static void referencias(Vis *v, float dt) {
    MotorTime *m = v->m; const float *k = v->k; const int f = m->fase, com = com_bola(f), ap = apos(v); float cx = 0, r[11][2], tras = 99, l1 = -99, l2 = -99; int n = 0, solto = 1;
    for (int i = 0; i < 11; i++) if (v->c->j[!v->t][i].ativo) { const float x = v->b[i].x; if (x > l1) { l2 = l1; l1 = x; } else if (x > l2) l2 = x; }
    if (l2 < -40) l2 = 40;
    m->linha_deles = m->pronto ? m->linha_deles + (l2 - m->linha_deles) * cabe(dt * 4, 0, 1) : l2;
    for (int i = 1; i < 11; i++) if (dist(v->a[i].x, v->a[i].y, v->bx, v->by) < 4.5f) solto = 0;
    for (int i = 1; i < 11; i++) {
        const uint8_t *p = motor_papeis[v->f->papel[i]].v; float x = v->f->x[i - 1] - 50.f, y = (v->f->y[i - 1] - 52.f) * .615f; const float av = (p[MP_AVANCA] - 50) / 50.f, ab = (p[MP_ABRE] - 50) / 50.f, lado = y < 0 ? -1.f : 1.f, gente = (k[MC_PARTICIPA] - 50) / 50;
        x += (cabe(v->bx, -48, 48) - CENTRO[f]) * SEGUE[f];
        if (com) {
            x += av * 4 + (v->f->x[i - 1] > 40 ? gente * 5 : gente * 2.5f) + ord(v->f, i, MO_AVANCAR) * 9;
            y *= .62f + .0076f * k[MC_AMPLITUDE]; y += v->by * .10f;
            if (fabsf(y) > 6 || ab > .6f) y = ab > 0 ? mist(y, lado * 29, ab * .55f) : mist(y, lado * 7, -ab * .45f);
            y = mist(y, lado * 30, cabe(ord(v->f, i, MO_ABRIR), 0, 1) * .85f); y = mist(y, lado * 4, cabe(-ord(v->f, i, MO_ABRIR), 0, 1) * .85f);
        } else {
            x += av * 1.5f + ord(v->f, i, MO_AVANCAR) * 7;
            if (p[MP_RECOMPOE] < 40 && f == MF_DEFESA) x += (40 - p[MP_RECOMPOE]) * .25f;       /* fica esperando a bola lá na frente */
            y *= .62f + .0076f * k[MC_AMPLITUDE] - .0022f * (k[MC_COMPACTA] - 50); if (ap == PERDEU_FECHA) y *= .78f; y += v->by * .34f;
        }
        r[i][0] = x + (k[MC_LINHA] - 50) * (com ? .10f : .20f); r[i][1] = y; cx += r[i][0]; n++;
    }
    cx /= (float)n;
    for (int i = 1; i < 11; i++) { r[i][0] = cx + (r[i][0] - cx) * (1.35f - .007f * k[MC_COMPACTA]) * (ap == PERDEU_FECHA ? .85f : 1); if (r[i][0] < tras) tras = r[i][0]; }
    if (!com) {
        /* última linha: um número só para todos, e ela recua quando ninguém aperta quem tem a bola */
        float linha = tras + 1, piso = v->bx - 3; if (solto && !v->temos) linha -= .06f * k[MC_PROTEGE] * cabe((v->bx - linha) / 25, 0, 1);
        if (ap == PERDEU_PROTEGE) linha -= 5;
        if (linha > piso) linha = piso;
        linha = cabe(linha, -45, 8); m->linha_nossa = linha;
        for (int i = 1; i < 11; i++) if (r[i][0] < tras + 5) r[i][0] = linha + (fabsf(r[i][1]) > 13 ? 1.f : 0); else if (r[i][0] < linha + 3) r[i][0] = linha + 3;
    } else {
        const float teto = (m->linha_deles > v->bx ? m->linha_deles : v->bx) - .7f; m->linha_nossa = tras;
        for (int i = 1; i < 11; i++) if (r[i][0] > teto && teto > 0) r[i][0] = teto;
    }
    for (int i = 1; i < 11; i++) {
        const float q = m->pronto ? cabe(dt / .7f, 0, 1) : 1; float x = cabe(r[i][0], -47, 47), y = cabe(r[i][1], -30.5f, 30.5f);
        m->ref[i][0] += (x - m->ref[i][0]) * q; m->ref[i][1] += (y - m->ref[i][1]) * q;
    }
    {   /* goleiro: na linha do gol para a bola; o líbero se adianta com o time */
        const float adi = cabe((papel(m, v->f, 0)[MP_CACA] + papel(m, v->f, 0)[MP_AVANCA]) / 120.f, 0, 1), lon = cabe((v->bx + 20) / 60, 0, 1); float x = -48.5f + 3 * lon + 15 * adi * lon * (com ? 1 : .7f);
        m->ref[0][0] = x; m->ref[0][1] = cabe(v->by * .12f, -4, 4);
    }
}
static const float *casa(const Vis *v, int i) { return v->m->ref[i ? v->m->casa[i] : 0]; }

/* ---- contas de espaço ---- */
float motor_passe_p(const MotorCampo *c, int t, float ax, float ay, float bx, float by, float n, int alto) {
    const float dx = bx - ax, dy = by - ay, q = dx * dx + dy * dy, d = sqrtf(q), vel = alto ? 15.f : 16.f; float p;
    if (d < 1) return 1;
    p = 1 - (alto ? .010f : .0085f) * d * (1.35f - n) - cabe(d - 32, 0, 40) * .012f;
    for (int i = 0; i < 11; i++) {
        const MotorJog *o = &c->j[!t][i]; float k, l, falta;
        if (!o->ativo) continue;
        k = cabe(((o->x + o->vx * .25f - ax) * dx + (o->y + o->vy * .25f - ay) * dy) / q, 0, 1);
        if (k * d < 1.5f || (alto && k < .82f)) continue;
        l = dist(ax + dx * k, ay + dy * k, o->x + o->vx * .25f, o->y + o->vy * .25f);
        falta = .25f + (l - .9f) / (4.6f + 1.6f * o->n[MN_INTERCEPTA]) - k * d / vel;      /* sobra de tempo até ele chegar na linha da bola */
        if (k > .85f) falta += .45f;        /* em cima de quem recebe: disputa, não corta */
        if (falta < .4f) p *= 1 - .85f * cabe(.5f - falta * 1.2f, 0, 1);
    }
    return cabe(p, .02f, .99f);
}
static float livre(const Vis *v, float x, float y) {     /* metros até o adversário mais perto, até 14 */
    float m = 14; for (int i = 1; i < 11; i++) if (v->c->j[!v->t][i].ativo) { const float d = dist(x, y, v->b[i].x + v->b[i].vx * .4f, v->b[i].y + v->b[i].vy * .4f); if (d < m) m = d; } return m;
}
static float vale(float x, float y) {   /* quanto rende ter a bola aqui */
    const float a = cabe((x + 50) / 100, 0, 1), d2 = (50 - x) * (50 - x) + y * y * 1.7f; return .02f + .22f * a * a + .42f * expf(-d2 / 380);
}
static float ps(const Vis *v, float x, float y, float n) { const float f = v->c->frente[v->t]; return motor_passe_p(v->c, v->t, f * v->bx, f * v->by, f * x, f * y, n, 0); }

/* ---- 2. coordenação ---- */
static int pode(const Vis *v, int i) { const MotorJog *j = jog(v, i); return i > 0 && j->ativo && !j->humano; }

static const char *gatilho(const Vis *v, int *qual) {   /* o que eles fizeram que pede pressão */
    MotorTime *m = v->m; const int g = v->f->gatilhos, d = v->c->dono_t == !v->t ? v->c->dono_i : -1; int perto = 0;
    *qual = 0;
    if (g & MG_PERDA && m->fase == MF_PERDEU && m->fase_t < 1.5f) { *qual = MG_PERDA; return "perda da bola"; }
    if (d < 0) return NULL;
    if (g & MG_GOLEIRO && !d && v->bx > 30) { *qual = MG_GOLEIRO; return "bola no goleiro"; }
    if (g & MG_RECUO && m->recuou) { *qual = MG_RECUO; return "passe para tr\xC3\xA1s"; }
    if (g & MG_COSTAS && m->bola_t < .7f && v->b[d].vx > 1.2f && d) { *qual = MG_COSTAS; return "recebeu de costas"; }
    if (g & MG_DOMINIO && dist(v->bx, v->by, v->b[d].x, v->b[d].y) > 1.7f) { *qual = MG_DOMINIO; return "dom\xC3\xADnio ruim"; }
    if (g & MG_LATERAL && fabsf(v->by) > 24.5f) { *qual = MG_LATERAL; return "perto da lateral"; }
    if (g & MG_ISOLADO && d) {
        for (int i = 1; i < 11; i++) if (i != d && v->c->j[!v->t][i].ativo && dist(v->b[i].x, v->b[i].y, v->bx, v->by) < 15) perto++;
        if (perto < 2) { *qual = MG_ISOLADO; return "sem apoio"; }
    }
    return NULL;
}
static void pressao(Motor *mo, Vis *v, int *usado) {
    MotorTime *m = v->m; const float *k = v->k; const int terco = v->bx < -17 ? 0 : v->bx < 17 ? 1 : 2, faixa = v->by < -11 ? 0 : v->by < 11 ? 1 : 2, zona = 1 << (terco * 3 + faixa), mais = mo->ajuste[v->t].pressao, onde = mais >= 20 ? 0x1FF : mais <= -20 ? 7 : v->f->zonas[0] | v->f->zonas[1] << 8;
    const int ap = apos(v); const float fecha = cabe(k[MC_FECHA] + (ap == PERDEU_FECHA ? 30 : 0), 0, 100); const int linhas = fecha < 15 ? 0 : 1 + (int)(fecha / 34);
    float t[11], gas = 0, perto = 99; int n = 0, fechados = 0, q, quantos = (int)k[MC_QUANTOS], ordem[11]; const char *por;
    for (int i = 1; i < 11; i++) {
        const MotorJog *j = jog(v, i); const float d = dist(v->a[i].x, v->a[i].y, v->bx + v->bvx * .5f, v->by + v->bvy * .5f), foge = dist(casa(v, i)[0], casa(v, i)[1], v->bx, v->by);
        t[i] = 99; if (!j->ativo) continue;
        if (d < perto) perto = d;
        if (!pode(v, i) || j->ocupado) continue;
        if (ordc(v, i, MO_PRESSIONAR) <= -1) continue;
        gas += j->gas; n++;
        t[i] = (v->f->alvo[m->casa[i] - 1] < 11 && !com_bola(m->fase) ? 1.5f : 0) + d / (5.2f + 2.4f * nota(v, i, MN_VEL)) - (pp(v, i, MP_PRESSIONA) - .5f) * .8f - ordc(v, i, MO_PRESSIONAR) * 1.4f - (ordc(v, i, MO_PRESSIONAR) >= 1 ? 1.2f : 0) + (j->gas < .3f ? .8f : 0) - (nota(v, i, MN_CONTEM) - .6f) * .6f;
        if (foge > k[MC_PERSEGUE] + pp(v, i, MP_CACA) * 10) t[i] += (foge - k[MC_PERSEGUE]) * .12f;
        if (m->ob[i] == OB_PRESSIONAR || m->ob[i] == OB_CONTER) t[i] -= .35f;           /* quem já vai continua indo */
    }
    por = gatilho(v, &q);
    if (!m->pressiona) {
        const float alcance = 5 + k[MC_PRESSAO] * .16f;
        const int contra = m->fase == MF_PERDEU && (int)k[MC_APOS] == PERDEU_CONTRAPRESSIONA && m->fase_t < 1;
        const int zona_ok = (onde & zona || contra) && ap != PERDEU_RETARDA, direto = k[MC_PRESSAO] >= 80 && perto < 12;
        if (contra) por = "contrapress\xC3\xA3o";
        if (zona_ok && k[MC_PRESSAO] >= 15 && perto < alcance && (por || direto) && mo->agora - m->press_fim > (contra ? 0 : 2.5f - k[MC_PRESSAO] * .015f)) {
            m->pressiona = 1; m->press_t = 0; m->press_x = v->bx; m->press_y = v->by; m->press_por = por ? por : "press\xC3\xA3o constante"; m->press_acabou = ""; m->m.pressa++;
            anota(mo, v->t, -1, OB_PRESSIONAR, k[MC_PRESSAO] / 100, OB_CONTER, 0, v->bx, v->by, m->press_por);
        }
    } else {
        int passou = 0; const char *fim = NULL;
        for (int i = 1; i < 11; i++) if ((m->ob[i] == OB_PRESSIONAR || m->ob[i] == OB_FECHAR || m->ob[i] == OB_DOBRAR) && v->bx < v->a[i].x - 6) passou++;
        if (m->press_t > k[MC_TEMPO]) fim = "o tempo acabou";
        else if (v->f->fim & ME_ESCAPOU && dist(v->bx, v->by, m->press_x, m->press_y) > 24) fim = "a bola escapou";
        else if (v->f->fim & ME_LINHAS && m->press_t > 1 && passou >= (m->press_n > 2 ? 2 : 1) && passou * 2 >= m->press_n) fim = "a bola passou das linhas";
        else if (v->f->fim & ME_CANSOU && n && gas / (float)n < .25f) fim = "o time cansou";
        else if (v->f->fim & ME_CAMPO && (v->bx < 0) != (m->press_x < 0)) fim = "a bola mudou de campo";
        if (fim) { m->pressiona = 0; m->press_fim = mo->agora; m->press_acabou = fim; anota(mo, v->t, -1, OB_RECOMPOR, m->press_t, OB_PRESSIONAR, 0, v->bx, v->by, fim); }
    }
    for (int i = 0; i < 11; i++) { ordem[i] = -1; m->fecha[i] = -1; }
    if (!m->pressiona) quantos = ap == PERDEU_FECHA ? 2 : 1;
    else if (m->fase == MF_PERDEU) quantos = quantos > (int)k[MC_TQUANTOS] ? (int)k[MC_TQUANTOS] : quantos;
    /* o seu jogador na bola vale por um dos que pressionam */
    for (int i = 1; i < 11; i++) if (jog(v, i)->ativo && jog(v, i)->humano && dist(v->a[i].x, v->a[i].y, v->bx, v->by) < 5) quantos--;
    for (int a = 0; a < quantos; a++) {
        int b = -1; for (int i = 1; i < 11; i++) if (!usado[i] && t[i] < 90 && (b < 0 || t[i] < t[b])) b = i;
        if (b < 0 || t[b] > (a ? 3.2f + k[MC_PRESSAO] * .02f : 9)) break;
        usado[b] = 1; ordem[a] = b;
    }
    m->press_n = 0;
    for (int a = 0; a < 11 && ordem[a] > 0; a++) {
        const int i = ordem[a]; const float gx = -50 - v->bx, gy = -v->by, gd = sqrtf(gx * gx + gy * gy) + .01f, lado = v->by < 0 ? -1.f : 1.f; float *o = m->alvo[i], x, y;
        m->press_n++;
        if (!a) {       /* o primeiro: chega pelo lado que fecha o caminho que o time não quer dar */
            const float fora = (k[MC_ORIENTA] - 50) / 50, ag = cabe(k[MC_AGRESSIVA] / 100 + ordc(v, i, MO_PRESSIONAR) * .3f - (jog(v, i)->gas < .3f ? .25f : 0), 0, 1), d = m->pressiona ? .5f : ap == PERDEU_RETARDA ? 4 : 1.2f + 3.2f * (1 - ag);
            x = v->bx + v->bvx * .35f + gx / gd * d; y = v->by + v->bvy * .35f + gy / gd * d - lado * fora * 1.1f; m->ob[i] = (uint8_t)(m->pressiona ? OB_PRESSIONAR : OB_CONTER);
        } else if (a == 1 && (k[MC_DOBRA] > 65 || (k[MC_DOBRA] > 35 && terco == 0) || (int)k[MC_ARMADILHA] == ARMA_LADO ? fabsf(v->by) > 20 : 0)) {
            x = v->bx + gx / gd * .8f; y = v->by - lado * 2.2f; m->ob[i] = OB_DOBRAR;
        } else {        /* os outros tiram as opções de passe mais perigosas e mais próximas */
            float melhor = -9; int e = -1; const int arma = (int)k[MC_ARMADILHA];
            for (int j = 0; j < 11; j++) {
                float d, u; int ja = 0; if (!v->c->j[!v->t][j].ativo || j == v->c->dono_i) continue;
                for (int w = 1; w < 11; w++) if (w != i && m->fecha[w] == j) ja = 1;
                d = dist(v->b[j].x, v->b[j].y, v->bx, v->by); if (ja || d > 18 + .24f * fecha || d < 3) continue;
                u = 1 - d / 34 + (v->bx - v->b[j].x) / 60 - dist(v->a[i].x, v->a[i].y, mist(v->b[j].x, v->bx, .35f), mist(v->b[j].y, v->by, .35f)) / 16;
                if (ap == PERDEU_FECHA) u += (fabsf(v->b[j].y) < 11) * .5f;
                if (arma == ARMA_LADO) u += (fabsf(v->b[j].y) < fabsf(v->by) - 4) * .5f;       /* deixa só a lateral */
                if (arma == ARMA_CENTRO) u += (fabsf(v->b[j].y) > fabsf(v->by) + 4) * .5f;
                if (u > melhor) { melhor = u; e = j; }
            }
            if (e < 0 || fechados >= linhas) { m->ob[i] = OB_NADA; usado[i] = 0; continue; }
            fechados++; m->fecha[i] = (int8_t)e; x = mist(v->b[e].x, v->bx, .30f); y = mist(v->b[e].y, v->by, .30f); m->ob[i] = OB_FECHAR;
        }
        m->util[i] = cabe(1 - t[i] / 10, .05f, 1);      /* quanto mais cedo ele chega, mais vale mandar esse */
        o[0] = x; o[1] = y; m->corre[i] = (uint8_t)(m->pressiona || dist(x, y, v->a[i].x, v->a[i].y) > 6);
    }
    if (m->pressiona) m->press_t += .2f;
    m->superior += ((float)m->pressiona - m->superior) * .02f;
}
static void marcacao(Vis *v, int *usado) {
    MotorTime *m = v->m; const float *k = v->k; const int tipo = (int)k[MC_MARCACAO]; int feito[11] = { 0 }; int8_t era[11];
    memcpy(era, m->marca, sizeof era); for (int i = 0; i < 11; i++) m->marca[i] = -1;
    if (v->c->dono_t == !v->t && v->c->dono_i >= 0) feito[v->c->dono_i] = 1;
    for (int i = 1; i < 11; i++) if (!usado[i] && pode(v, i) && v->f->alvo[m->casa[i] - 1] < 11 && v->c->j[!v->t][v->f->alvo[m->casa[i] - 1]].ativo) { const int e = v->f->alvo[m->casa[i] - 1]; if (feito[e]) continue; m->marca[i] = (int8_t)e; feito[e] = 1; }
    for (int volta = 0; volta < 10; volta++) {
        int bi = -1, be = -1; float melhor = 99;
        for (int e = 1; e < 11; e++) {
            const float ex = v->b[e].x, ey = v->b[e].y, perigo = cabe((10 - ex) / 60, 0, 1); if (feito[e] || !v->c->j[!v->t][e].ativo) continue;
            for (int i = 1; i < 11; i++) {
                float c, lim; if (usado[i] || m->marca[i] >= 0 || !pode(v, i) || ordc(v, i, MO_PERSEGUIR) <= -1) continue;
                lim = tipo == MARCA_ZONA ? 9 : tipo == MARCA_MISTA ? ex < -25 ? 14 : 11 : k[MC_PERSEGUE];
                if (ex > v->bx + (era[i] == e ? 18 : 12)) continue;
                lim += (pp(v, i, MP_CACA) - .5f) * 6 + ordc(v, i, MO_PERSEGUIR) * 8 + (era[i] == e ? 4 : 0);
                c = dist(casa(v, i)[0], casa(v, i)[1], ex, ey); if (c > lim) continue;
                c += dist(v->a[i].x, v->a[i].y, ex, ey) * .5f - perigo * 5 - (pp(v, i, MP_MARCA) - .5f) * 4;
                if (era[i] == e) c -= k[MC_TRANSFERE] > 0 ? 3 : tipo == MARCA_HOMEM ? 14 : 8;
                if (c < melhor) { melhor = c; bi = i; be = e; }
            }
        }
        if (bi < 0) break;
        m->marca[bi] = (int8_t)be; feito[be] = 1;
    }
}
static void coberturas(Vis *v, int *usado, float dt) {  /* a casa que alguém largou: para pressionar, porque é você, ou por expulsão */
    MotorTime *m = v->m; const float *k = v->k; int8_t era[11]; int defende = !com_bola(m->fase), vagas = (int)(k[MC_COBERTURA] / 34);
    memcpy(era, m->cobre, sizeof era); for (int i = 0; i < 11; i++) m->cobre[i] = -1;
    for (int h = 1; h < 11; h++) {
        int q = -1, b = -1; float melhor = 99, fundo = m->ref[h][0]; int ja = 0; for (int i = 1; i < 11; i++) { if (m->casa[i] == h) q = i; ja |= era[i] == h; }
        const int fora = q < 0 || !jog(v, q)->ativo || dist(v->a[q].x, v->a[q].y, m->ref[h][0], m->ref[h][1]) > (jog(v, q)->humano ? 7.f : 9.f) - (ja ? 3 : 0);
        m->buraco[h] = fora ? m->buraco[h] + dt : 0;
        if (fora) m->m.buraco += dt;
        if (m->buraco[h] < .6f || vagas <= 0 || fundo > (defende ? 5 : m->linha_nossa + 12)) continue;      /* só as que protegem o gol */
        if (q > 0 && jog(v, q)->ativo && fundo < v->a[q].x && !defende && !jog(v, q)->humano && m->ob[q] == OB_RECOMPOR) continue;
        for (int i = 1; i < 11; i++) {
            float c; if (i == q || usado[i] || !pode(v, i) || (defende && v->f->alvo[m->casa[i] - 1] < 11) || m->casa[i] == h || casa(v, i)[0] < fundo - 1 || ordc(v, i, MO_COBRIR) <= -1) continue;
            c = dist(v->a[i].x, v->a[i].y, m->ref[h][0], m->ref[h][1]) - pp(v, i, MP_COBRE) * 6 - ordc(v, i, MO_COBRIR) * 6 - (era[i] == h ? 5 : 0) + (m->marca[i] >= 0 && defende ? 4 : 0);
            if (c < melhor && c < 17) { melhor = c; b = i; }      /* quem já cobre leva vantagem */
        }
        if (b > 0) { m->cobre[b] = (int8_t)h; m->marca[b] = -1; usado[b] = 1; vagas--; }
    }
}
static void trocas(Motor *mo, Vis *v) {
    MotorTime *m = v->m; if (!v->c->viva) return;
    desfaz(m, v->f);        /* um atalho ou outro plano pode ter tirado a permissão */
    for (int i = 1; i < 11; i++) for (int j = i + 1; j < 11; j++) {
        const int a = m->casa[i], b = m->casa[j]; float hoje, depois;
        if (!jog(v, i)->ativo || !jog(v, j)->ativo || !motor_pode_trocar(v->f, i - 1, j - 1) || !motor_pode_trocar(v->f, a - 1, b - 1)) continue;
        if ((a != j && !motor_pode_trocar(v->f, i - 1, b - 1)) || (b != i && !motor_pode_trocar(v->f, j - 1, a - 1))) continue;
        if (mo->agora - m->troca_t[i] < 5 || mo->agora - m->troca_t[j] < 5) continue;
        hoje = dist(v->a[i].x, v->a[i].y, m->ref[a][0], m->ref[a][1]) + dist(v->a[j].x, v->a[j].y, m->ref[b][0], m->ref[b][1]);
        depois = dist(v->a[i].x, v->a[i].y, m->ref[b][0], m->ref[b][1]) + dist(v->a[j].x, v->a[j].y, m->ref[a][0], m->ref[a][1]);
        if (hoje - depois < 9 - .03f * v->k[MC_CRIA]) continue;
        m->casa[i] = (int8_t)b; m->casa[j] = (int8_t)a; m->troca_t[i] = m->troca_t[j] = mo->agora; m->m.trocas++; m->pensa[i] = m->pensa[j] = 0;
        anota(mo, v->t, i, OB_TROCAR, hoje, OB_REFERENCIA, depois, m->ref[b][0], m->ref[b][1], "assumiu a casa mais perto");
        anota(mo, v->t, j, OB_TROCAR, hoje, OB_REFERENCIA, depois, m->ref[a][0], m->ref[a][1], "assumiu a casa mais perto");
    }
    for (int i = 1; i < 11; i++) if (m->casa[i] != i && !v->f->livre[i - 1]) m->m.trocas_ruins++;
}
static float brecha(const Vis *v, int i, float *yy) {   /* na última linha deles, o vão mais largo perto do corredor dele */
    float y[14], melhor = -99; int n = 0; const float L = v->m->linha_deles;
    y[n++] = -31; for (int e = 1; e < 11; e++) if (v->c->j[!v->t][e].ativo && v->b[e].x > L - 6) y[n++] = v->b[e].y;
    y[n++] = 31;
    for (int a = 1; a < n; a++) for (int b = a; b > 0 && y[b] < y[b - 1]; b--) { const float w = y[b]; y[b] = y[b - 1]; y[b - 1] = w; }
    for (int a = 0; a + 1 < n; a++) {
        const float meio = (y[a] + y[a + 1]) / 2, vao = y[a + 1] - y[a], u = cabe(vao, 0, 18) / 18 - fabsf(meio - v->a[i].y) / 26 - fabsf(meio) / 90; int ja = 0;
        for (int w = 1; w < 11; w++) if (w != i && v->m->infiltra[w] && fabsf(v->m->alvo[w][1] - meio) < 6) ja = 1;
        if (!ja && u > melhor) { melhor = u; *yy = meio; }
    }
    return melhor;
}
static void corridas(Motor *mo, Vis *v, int *usado) {  /* vagas para infiltrar e ultrapassar: quem tem a bola precisa poder passar */
    MotorTime *m = v->m; const float *k = v->k; const int d = v->c->dono_t == v->t ? v->c->dono_i : -1; int vagas = 1 + (int)(k[MC_PARTICIPA] / 45), n = 0, tras = 0; float aperto, y = 0;
    if ((int)k[MC_APOS] == GANHOU_CONTRA && m->fase == MF_GANHOU) vagas += 1;
    if (m->fase == MF_SAIDA && k[MC_DIRETA] < 60) vagas = k[MC_PROFUNDA] > 60;
    if (m->fase == MF_GANHOU) vagas = (int)cabe((float)(vagas + ((int)k[MC_TQUANTOS] - 6) / 2), 1, k[MC_TQUANTOS]);
    for (int i = 1; i < 11; i++) if (m->infiltra[i]) {
        const int fim = d == i || !pode(v, i) || mo->agora - m->infiltra_t[i] > 2.6f || d < 0 ? (v->c->passe_i != i || d == i) : 0;
        if (fim) { m->infiltra[i] = 0; m->infiltra_t[i] = mo->agora; if (m->ultrapassa == i) m->ultrapassa = -1; } else { usado[i] = 1; n++; }
    }
    if (d < 0) return;
    aperto = livre(v, v->bx, v->by);
    for (int i = 1; i < 11; i++) if (jog(v, i)->ativo && casa(v, i)[0] < m->linha_nossa + 9 && v->a[i].x < v->bx + 5) tras++;
    if (aperto < 1.8f) return;
    for (; n < vagas; n++) {
        float melhor = .62f - .0035f * (k[MC_PROFUNDA] - 50) - .002f * (k[MC_CRIA] - 50) - .002f * (k[MC_RITMO] - 50), my = 0; int b = -1, ult = 0;
        for (int i = 1; i < 11; i++) {
            float u, g, o; const float nm = nota(v, i, MN_MOVE), costas = 47 - m->linha_deles; if (usado[i] || i == d || !pode(v, i) || jog(v, i)->ocupado || mo->agora - m->infiltra_t[i] < 7 - 4.3f * nm - .02f * k[MC_RITMO] + (1 - jog(v, i)->gas) * 3) continue;
            if ((o = ordc(v, i, MO_INFILTRAR)) <= -1 || ordc(v, i, MO_AVANCAR) <= -1) continue;
            if (jog(v, i)->gas < .25f || (tras <= 3 && casa(v, i)[0] < m->linha_nossa + 9)) continue;    /* sobra gente atrás, ou não vai */
            /* ultrapassagem: por fora de quem conduz pelo lado */
            if (m->ultrapassa < 0 && fabsf(v->by) > 13 && v->a[i].y * v->by > 0 && v->a[i].x < v->bx && v->a[i].x > v->bx - 16 && fabsf(v->a[i].y - v->by) < 16) {
                u = pp(v, i, MP_ULTRAPASSA) * .7f + (k[MC_LADOS] - 50) / 160 + nm * .45f - .2f + jog(v, i)->gas * .1f + o * .3f;
                if (u > melhor) { melhor = u; b = i; ult = 1; my = (v->by < 0 ? -1.f : 1.f) * cabe(fabsf(v->by) + 7, 20, 30); }
            }
            if (v->a[i].x < m->linha_deles - 17 || v->bx < m->linha_deles - 42 || costas < 5) continue;
            g = brecha(v, i, &y);
            u = pp(v, i, MP_INFILTRA) * .55f + cabe(costas / 40, 0, .3f) + g * .22f + nm * .45f - .2f + (jog(v, i)->gas - .5f) * .15f + o * .45f;
            if (u > melhor) { melhor = u; b = i; ult = 0; my = y; }
        }
        if (b < 0) break;
        usado[b] = 1; m->infiltra[b] = (int8_t)(1 + ult); m->infiltra_t[b] = mo->agora; if (ult) m->ultrapassa = b;
        m->alvo[b][0] = ult ? cabe(v->bx + 12, -40, 46) : cabe(m->linha_deles + 11, -20, 45); m->alvo[b][1] = my; m->util[b] = melhor; m->ob[b] = (uint8_t)(ult ? OB_ULTRAPASSAR : OB_INFILTRAR); m->corre[b] = 1; m->desde[b] = mo->agora; m->pensa[b] = .5f;
        anota(mo, v->t, b, m->ob[b], melhor, OB_REFERENCIA, 0, m->alvo[b][0], my, ult ? "corredor aberto por fora" : "v\xC3\xA3o na \xC3\xBAltima linha");
    }
}

/* ---- 3. árvore de comportamento ---- */
typedef struct No No; typedef struct { Motor *mo; Vis *v; int i; const int *usado; const char *por; int ob; } Ctx;
typedef int (*Folha)(Ctx *);
struct No { enum { SEQ, SEL, FOL } tipo; Folha f; const No *filho[8]; };
static int anda(const No *n, Ctx *c) {
    if (n->tipo == FOL) return n->f(c);
    for (int i = 0; i < 8 && n->filho[i]; i++) { const int r = anda(n->filho[i], c); if (n->tipo == SEL ? r : !r) return n->tipo == SEL; }
    return n->tipo == SEQ;
}
static void vai(Ctx *c, int ob, float x, float y, int corre, float u, int ob2, float u2, const char *por) {
    MotorTime *m = c->v->m; const int i = c->i, era = m->ob[i];
    if (era != ob) { if (c->mo->agora - m->desde[i] < 1 && ob == m->ob_era[i] && ob >= OB_REFERENCIA && era >= OB_REFERENCIA) { m->m.vaivem++; } m->ob_era[i] = (uint8_t)era; m->desde[i] = c->mo->agora; anota(c->mo, c->v->t, i, ob, u, ob2, u2, x, y, por); m->m.decisoes++; }
    m->ob[i] = (uint8_t)ob; m->alvo[i][0] = cabe(x, -48, 48); m->alvo[i][1] = cabe(y, -31, 31); m->corre[i] = (uint8_t)corre; m->util[i] = u;
}
static float ate(Ctx *c, float x, float y) { return dist(c->v->a[c->i].x, c->v->a[c->i].y, x, y); }
static int eh_humano(Ctx *c) { return jog(c->v, c->i)->humano || !jog(c->v, c->i)->ativo; }
static int faz_humano(Ctx *c) { vai(c, OB_HUMANO, c->v->a[c->i].x, c->v->a[c->i].y, 0, 0, 0, 0, "voc\xC3\xAA manda"); return 1; }
static int tem_a_bola(Ctx *c) { return c->v->c->dono_t == c->v->t && c->v->c->dono_i == c->i; }
static int faz_bola(Ctx *c) { vai(c, OB_BOLA, c->v->bx, c->v->by, 0, 1, 0, 0, "est\xC3\xA1 com a bola"); return 1; }
static int espera_passe(Ctx *c) { return c->v->temos && c->v->c->dono_t < 0 && c->v->c->ult_t == c->v->t && c->v->c->passe_i == c->i; }
static int faz_recebe(Ctx *c) { vai(c, OB_RECEBER, c->v->bx + c->v->bvx * .6f, c->v->by + c->v->bvy * .6f, 1, 1, 0, 0, "o passe \xC3\xA9 para ele"); return 1; }
static int na_bola(Ctx *c) { const int o = c->v->m->ob[c->i]; return c->usado[c->i] == 1 && (o == OB_PRESSIONAR || o == OB_CONTER || o == OB_DOBRAR || o == OB_FECHAR); }
static int faz_nada(Ctx *c) { (void)c; return 1; }       /* a coordenação já deu o destino */
static int cobrindo(Ctx *c) { return c->v->m->cobre[c->i] > 0; }
static int faz_cobre(Ctx *c) {
    const float *h = c->v->m->ref[c->v->m->cobre[c->i]], *r = casa(c->v, c->i); const int solto = c->v->f->livre[c->v->m->casa[c->i] - 1]; const float q = solto || pp(c->v, c->i, MP_COBRE) > .65f ? .9f : .45f;       /* o posicional só fecha o vão */
    const float x = mist(r[0], h[0], q), y = mist(r[1], h[1], q); vai(c, OB_COBRIR, x, y, ate(c, x, y) > 6, .8f, OB_REFERENCIA, .4f, "casa vazia de um companheiro"); return 1;
}
static int longe_atras(Ctx *c) {        /* passou da linha da bola: primeiro volta */
    const float *r = casa(c->v, c->i); return c->v->a[c->i].x > r[0] + (c->v->m->ob[c->i] == OB_RECOMPOR || apos(c->v) == PERDEU_RECOMPOE ? 3.f : 7.f) && (c->v->a[c->i].x > c->v->bx - 4 || apos(c->v) == PERDEU_RECOMPOE);
}
static int faz_recompoe(Ctx *c) {
    static const float PRESSA[5] = { .25f, .55f, .3f, -.1f, 0 }; const int ap = apos(c->v);     /* na ordem de PERDEU_ */
    const float *r = casa(c->v, c->i), q = pp(c->v, c->i, MP_RECOMPOE), g = jog(c->v, c->i)->gas;
    const int corre = q * .7f + g * .5f + (ap >= 0 && ap < 5 ? PRESSA[ap] : 0) > .75f; vai(c, OB_RECOMPOR, r[0], r[1], corre, q, OB_MARCAR, 0, "atr\xC3\xA1s da linha da bola primeiro"); return 1;
}
static int tem_marca(Ctx *c) { return c->v->m->marca[c->i] > 0; }
static int faz_marca(Ctx *c) {
    const Vis *v = c->v; MotorTime *m = v->m; const int i = c->i, e = m->marca[i], tipo = v->f->alvo[m->casa[i] - 1] == e ? MARCA_HOMEM : (int)v->k[MC_MARCACAO]; const P4 *o = &v->b[e]; const float *r = casa(v, i);
    float ex = o->x + o->vx * (.15f + .35f * nota(v, i, MN_ANTECIPA)), ey = o->y + o->vy * (.15f + .35f * nota(v, i, MN_ANTECIPA)), gx = -50 - ex, gy = -ey, gd = sqrtf(gx * gx + gy * gy) + .01f, px = v->bx - ex, py = v->by - ey, pd = sqrtf(px * px + py * py) + .01f, d, x, y, k, f;
    d = v->k[MC_DISTANCIA] / 10 * (1.35f - .5f * nota(v, i, MN_MARCA)) * (ex < -30 ? .55f : 1) * (1.2f - .4f * pp(v, i, MP_MARCA));
    x = ex + (gx / gd * .72f + px / pd * .28f) * d; y = ey + (gy / gd * .72f + py / pd * .28f) * d;
    if (x < m->linha_nossa - 1 && m->fase == MF_DEFESA && ex > m->linha_nossa - 2 && v->bx > -25 && tipo != MARCA_HOMEM) x = m->linha_nossa - 1;       /* não quebra a linha atrás dele */
    k = tipo == MARCA_ZONA ? .5f : tipo == MARCA_MISTA ? ex < -25 ? .92f : .74f : 1; x = mist(r[0], x, k); y = mist(r[1], y, k);
    f = dist(x, y, r[0], r[1]); { const float lim = v->k[MC_PERSEGUE] + ordc(v, i, MO_PERSEGUIR) * 10; if (f > lim) { x = mist(r[0], x, lim / f); y = mist(r[1], y, lim / f); } }
    vai(c, OB_MARCAR, x, y, ate(c, x, y) > 4 || (o->vx < -4 && ex < 10), .7f, OB_REFERENCIA, .5f, tipo == MARCA_ZONA ? "entrou na zona dele" : tipo == MARCA_HOMEM ? "\xC3\xA9 o homem dele" : "o mais perigoso por perto"); return 1;
}
static int perigo_nas_costas(Ctx *c) {
    const Vis *v = c->v; int n = 0; const int ja = v->m->ob[c->i] == OB_PROTEGER; if (ja && c->mo->agora - v->m->desde[c->i] < .8f) return 1; if (casa(v, c->i)[0] > v->m->linha_nossa + 3 || v->bx < -20 || v->k[MC_PROTEGE] < 30) return 0;
    for (int e = 1; e < 11; e++) if (v->c->j[!v->t][e].ativo && v->b[e].vx < (ja ? -3.f : -4.5f) && v->b[e].x < v->m->linha_nossa + 8 && v->b[e].x > v->m->linha_nossa - 14 && fabsf(v->b[e].y - v->a[c->i].y) < 12) n++;
    return n > 0;
}
static int faz_protege(Ctx *c) { const float *r = casa(c->v, c->i); const float x = r[0] - 2 - .05f * c->v->k[MC_PROTEGE]; vai(c, OB_PROTEGER, x, r[1] * .85f, 1, .75f, OB_REFERENCIA, .5f, "corrida nas costas da linha"); return 1; }
static int faz_volta(Ctx *c) { const float *r = casa(c->v, c->i); vai(c, OB_REFERENCIA, r[0], r[1], ate(c, r[0], r[1]) > 9, .5f, 0, 0, "volta para a refer\xC3\xAAncia"); return 1; }
static int correndo(Ctx *c) { return c->v->m->infiltra[c->i] > 0; }
static int faz_corre(Ctx *c) {  /* na linha do impedimento até a hora de ir */
    Vis *v = c->v; MotorTime *m = v->m; const int i = c->i, ult = m->infiltra[i] == 2; const float L = m->linha_deles > v->bx ? m->linha_deles : v->bx; const int solta = v->c->dono_t < 0 && v->c->passe_i == i;
    if (ult) m->alvo[i][0] = cabe(v->bx + 12, -40, solta ? 46 : cabe(L - .4f, -40, 46));
    else m->alvo[i][0] = solta || v->a[i].x < L - 1.2f - .25f * v->a[i].vx ? cabe(L + 11, -20, 45) : L - .6f;      /* o passo a mais é o impedimento */
    m->corre[i] = 1; return 1;
}
static int segura_atras(Ctx *c) {       /* quem fica para o contra-ataque deles */
    const Vis *v = c->v; int mais = 0; const float x = casa(v, c->i)[0]; const int ficam = 2 + (int)((100 - v->k[MC_PARTICIPA]) / 34);
    if (ordc(v, c->i, MO_AVANCAR) >= 1) return 0;
    for (int j = 1; j < 11; j++) if (j != c->i && jog(v, j)->ativo && casa(v, j)[0] < x) mais++;
    return mais < ficam && v->bx > -15;
}
static int faz_segura(Ctx *c) {
    const Vis *v = c->v; const float *r = casa(v, c->i); float x = r[0], y = r[1] * .9f; int e = -1; float m = 14;      /* de olho em quem eles deixaram na frente */
    for (int j = 1; j < 11; j++) if (v->c->j[!v->t][j].ativo && v->b[j].x < x + 14) { const float d = dist(v->b[j].x, v->b[j].y, x, y); if (d < m) { m = d; e = j; } }
    if (e > 0) { x = mist(x, v->b[e].x - 3, .5f); y = mist(y, v->b[e].y, .5f); }
    vai(c, OB_EQUILIBRAR, x, y, ate(c, x, y) > 9, .6f, OB_APOIAR, .3f, "o time n\xC3\xA3o pode ficar aberto atr\xC3\xA1s"); return 1;
}

/* ---- 4. utilidade sem a bola ---- */
typedef struct { float x, y; int ob; float mais; const char *por; } Cand;
static float valor(const Vis *v, int i, const Cand *q, int ap, int dono) {
    const float *k = v->k, *r = casa(v, i); const int pos = !v->f->livre[v->m->casa[i] - 1]; const float solto = (pos ? 4.5f : 10) + .06f * k[MC_CRIA] + pp(v, i, MP_CACA) * 3, fora = dist(q->x, q->y, r[0], r[1]), db = dist(q->x, q->y, v->bx, v->by);
    float u = q->mais, l = livre(v, q->x, q->y), irmao = 14, linha = 0; int tri = 0;
    u -= cabe(fora / solto, 0, 3) * (pos ? .42f : .26f); u -= dist(q->x, q->y, v->a[i].x, v->a[i].y) * .006f;
    u += cabe(l, 0, 10) / 10 * .30f;
    if (dono >= 0 && db > 3) { linha = ps(v, q->x, q->y, nota(v, dono, MN_PASSE)); u += linha * (.26f + .16f * (float)ap); }
    for (int j = 1; j < 11; j++) if (j != i && jog(v, j)->ativo) {
        const float x = v->m->pronto && !jog(v, j)->humano ? v->m->alvo[j][0] : v->a[j].x, y = v->m->pronto && !jog(v, j)->humano ? v->m->alvo[j][1] : v->a[j].y, d = dist(q->x, q->y, x, y);
        if (d < irmao) irmao = d;
        if (j != dono && d > 7 && d < 19 && dist(x, y, v->bx, v->by) < 20 && db < 20 && fabsf((q->x - v->bx) * (y - v->by) - (q->y - v->by) * (x - v->bx)) > 60) tri++;       /* triângulo com quem tem a bola e mais um */
    }
    if (irmao < 8) u -= (8 - irmao) * .055f;
    u += (tri > 2 ? 2 : tri) * .045f;
    u += (vale(q->x, q->y) - .1f) * (.25f + .004f * k[MC_VERTICAL]);
    if (q->x > v->m->linha_deles - .3f && q->x > v->bx) u -= .5f;        /* impedido não recebe */
    return u;
}
static int faz_ataque(Ctx *c) {
    static const float D[8][2] = { { 1, 0 }, { .7f, .7f }, { 0, 1 }, { -.7f, .7f }, { -1, 0 }, { -.7f, -.7f }, { 0, -1 }, { .7f, -.7f } };
    Vis *v = c->v; MotorTime *m = v->m; const float *k = v->k, *r = casa(v, c->i); const int i = c->i, dono = v->c->dono_t == v->t ? v->c->dono_i : -1, pos = !v->f->livre[m->casa[i] - 1]; int n = 0, ap = 0, b = 0, s = 0; Cand q[26]; float u[26], ruido, passo = pos ? 3.2f : 6.5f, mais_perto = 0, raio;
    const float db = dist(v->a[i].x, v->a[i].y, v->bx, v->by), quer = pp(v, i, MP_APOIA) + ordc(v, i, MO_APROXIMAR) * .6f + (nota(v, i, MN_MOVE) - .6f) * .3f;
#define PC(X, Y, O, M, W) (q[n].x = cabe(X, -46, 46), q[n].y = cabe(Y, -30.5f, 30.5f), q[n].ob = (O), q[n].mais = (M), q[n].por = (W), n++)
    for (int j = 1; j < 11; j++) if (j != i && j != dono && jog(v, j)->ativo && dist(v->a[j].x, v->a[j].y, v->bx, v->by) < db - pp(v, j, MP_APOIA) * 4 + quer * 4) mais_perto++;
    ap = mais_perto < (m->fase == MF_SAIDA ? 3 : 2) + (k[MC_CURTA] > 60) && ordc(v, i, MO_APROXIMAR) > -1;
    PC(r[0], r[1], OB_REFERENCIA, .12f + (pos ? .10f : 0), "a refer\xC3\xAAncia dele");
    for (int d = 0; d < 8; d++) PC(r[0] + D[d][0] * passo, r[1] + D[d][1] * passo, OB_REFERENCIA, 0, "espa\xC3\xA7o livre perto da refer\xC3\xAAncia");
    if (m->ob[i] >= OB_REFERENCIA && m->ob[i] <= OB_ABRIR && m->desde[i] > 0) PC(m->alvo[i][0], m->alvo[i][1], m->ob[i], .11f, "continua onde estava indo");        /* histerese */
    if (ap && dono >= 0) {
        raio = 9 + .05f * (100 - k[MC_CURTA]); for (int d = 0; d < 8; d++) if (n < 22) PC(v->bx + v->bvx * .4f + D[d][0] * raio, v->by + v->bvy * .4f + D[d][1] * raio, OB_APOIAR, .08f + (quer - .5f) * .32f + (k[MC_CURTA] - 50) / 420 - (D[d][0] < -.5f && m->fase == MF_ATAQUE ? .08f : 0), "linha de passe para quem tem a bola");
    }
    if (pp(v, i, MP_ENTRELINHA) > .4f || k[MC_ENTRELINHAS] > 70) {      /* entre os zagueiros e os volantes deles */
        float s2 = 0; int w = 0; for (int e = 1; e < 11; e++) if (v->c->j[!v->t][e].ativo && v->b[e].x < m->linha_deles - 6 && v->b[e].x > m->linha_deles - 24) { s2 += v->b[e].x; w++; }
        { const float x = w ? (s2 / (float)w + m->linha_deles) / 2 : m->linha_deles - 9; if (x > v->bx - 4) PC(x, cabe(r[1], -14, 14), OB_ENTRELINHAS, pp(v, i, MP_ENTRELINHA) * .22f + (k[MC_ENTRELINHAS] - 50) / 300, "o v\xC3\xA3o entre as linhas deles"); }
    }
    if (ordc(v, i, MO_ABRIR) > -1 && (fabsf(r[1]) > 10 || pp(v, i, MP_ABRE) > .7f)) PC(r[0], (r[1] < 0 ? -1.f : 1.f) * 29, OB_ABRIR, (pp(v, i, MP_ABRE) - .5f) * .30f + (k[MC_AMPLITUDE] - 50) / 260 + ordc(v, i, MO_ABRIR) * .4f, "estica a defesa deles");
    if (ordc(v, i, MO_APROXIMAR) > -.5f && dono >= 0 && pp(v, i, MP_APOIA) > .6f && !pos) PC(r[0] - 7, r[1] * .7f, OB_ATRAIR, (pp(v, i, MP_APOIA) - .6f) * .3f, "puxa o marcador e abre o espa\xC3\xA7o atr\xC3\xA1s dele");
    if (v->bx > 22 && fabsf(v->by) > 12 && dono >= 0 && pp(v, i, MP_INFILTRA) > .35f && ordc(v, i, MO_INFILTRAR) > -1 && ordc(v, i, MO_AVANCAR) > -1 && r[0] > m->linha_nossa + 12) {      /* a bola está aberta lá na frente: alguém tem de estar na área */
        const float x = (m->linha_deles > v->bx ? m->linha_deles : v->bx) - .6f, w = v->by < 0 ? -1.f : 1.f, g = .10f + pp(v, i, MP_INFILTRA) * .30f + (k[MC_LADOS] - 50) / 400 + (k[MC_PARTICIPA] - 50) / 400;
        PC(cabe(x, 31, 44), w * 4, OB_INFILTRAR, g, "a \xC3\xA1rea precisa de gente"); PC(cabe(x, 31, 43), -w * 6, OB_INFILTRAR, g, "segunda trave livre"); PC(cabe(x, 31, 38), 0, OB_INFILTRAR, g - .04f, "a \xC3\xA1rea precisa de gente");
    }
#undef PC
    ruido = (1 - (nota(v, i, MN_VISAO) + nota(v, i, MN_DECIDE)) / 2) * .10f + (1 - v->qual) * .16f;
    for (int a = 0; a < n; a++) { if (q[a].ob == m->ob[i]) q[a].mais += c->mo->agora - m->desde[i] < 1.2f ? .20f : .06f; u[a] = valor(v, i, &q[a], ap && q[a].ob == OB_APOIAR, dono) + acaso(c->mo) * ruido; if (a && u[a] > u[b]) { s = b; b = a; } else if (a && (s == b || u[a] > u[s])) s = a; }
    { const float x = q[b].x, y = q[b].y, d = ate(c, x, y); vai(c, q[b].ob, x, y, d > (jog(v, i)->gas > .35f ? 8.f : 13.f) - (k[MC_RITMO] - 50) * .05f, u[b], q[s].ob, u[s], q[b].por); }
    return 1;
}
static int defendendo(Ctx *c) { return !com_bola(c->v->m->fase); }
#define F_(nome) static const No N_##nome = { FOL, nome, { 0 } }
F_(eh_humano); F_(faz_humano); F_(tem_a_bola); F_(faz_bola); F_(espera_passe); F_(faz_recebe); F_(na_bola); F_(faz_nada); F_(cobrindo); F_(faz_cobre); F_(longe_atras); F_(faz_recompoe); F_(tem_marca); F_(faz_marca);
F_(perigo_nas_costas); F_(faz_protege); F_(faz_volta); F_(correndo); F_(faz_corre); F_(segura_atras); F_(faz_segura); F_(faz_ataque); F_(defendendo);
#define SE(nome, a, b) static const No nome = { SEQ, NULL, { &N_##a, &N_##b } }
SE(S_humano, eh_humano, faz_humano); SE(S_bola, tem_a_bola, faz_bola); SE(S_recebe, espera_passe, faz_recebe); SE(S_press, na_bola, faz_nada); SE(S_cobre, cobrindo, faz_cobre); SE(S_volta, longe_atras, faz_recompoe);
SE(S_protege, perigo_nas_costas, faz_protege); SE(S_marca, tem_marca, faz_marca); SE(S_corre, correndo, faz_corre); SE(S_segura, segura_atras, faz_segura);
static const No DEFENDE = { SEL, NULL, { &S_press, &S_protege, &S_cobre, &S_volta, &S_marca, &N_faz_volta } };
static const No ATACA = { SEL, NULL, { &S_corre, &S_cobre, &S_segura, &N_faz_ataque } };
static const No S_defende = { SEQ, NULL, { &N_defendendo, &DEFENDE } };
static const No RAIZ = { SEL, NULL, { &S_humano, &S_bola, &S_recebe, &S_defende, &ATACA } };

/* ---- o passo ---- */
static void mede(Vis *v, float dt) {
    MotorTime *m = v->m; float x0 = 99, x1 = -99, y0 = 99, y1 = -99, d = 0, a = 0, b = 0, g = 0; int ng = 0, na = 0, nb = 0, l = 0;
    for (int i = 1; i < 11; i++) if (jog(v, i)->ativo) { const float x = v->a[i].x, y = v->a[i].y, r = dist(x, y, casa(v, i)[0], casa(v, i)[1]); if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; d += r; g += jog(v, i)->gas; ng++; m->m.ob[m->ob[i]] += dt; m->m.zonas[(x < -17 ? 0 : x < 17 ? 1 : 2) * 3 + (y < -11 ? 0 : y < 11 ? 1 : 2)] += dt; m->m.corre += m->corre[i] * dt; if (casa(v, i)[0] < m->linha_nossa + 5) { a += x; na++; } else { b += x; nb++; } }
    m->m.quadros++; m->m.tempo += dt; m->m.compacta += x1 - x0; m->m.largura += y1 - y0; m->m.perto += d / 10; m->m.gas += g / (float)(ng ? ng : 1); if (na && nb) m->m.linhas += b / (float)nb - a / (float)na;
    if (v->c->dono_t == v->t) { for (int i = 1; i < 11; i++) if (i != v->c->dono_i && jog(v, i)->ativo && dist(v->a[i].x, v->a[i].y, v->bx, v->by) < 30 && ps(v, v->a[i].x, v->a[i].y, .7f) > .7f) l++; }
    m->m.linhas_passe += (float)l;
}
void motor_passo(Motor *m, const MotorCampo *c, float dt) {
    if (!m->plano[0] || !m->plano[1] || dt <= 0) return;
    m->agora += dt; fases(m, c, dt);
    for (int t = 0; t < 2; t++) {
        MotorTime *k = &m->t[t]; Vis v; int usado[11] = { 0 }, dono = c->dono_t >= 0 ? c->dono_t * 11 + c->dono_i : -1;
        olha(&v, m, k, c, t); instrucoes(m, c, t, dt); referencias(&v, dt);
        if (!k->pronto) for (int i = 0; i < 11; i++) { k->alvo[i][0] = k->ref[i][0]; k->alvo[i][1] = k->ref[i][1]; }
        k->bola_t += dt;
        if (dono >= 0 && dono != k->dono_antes) {       /* a bola chegou em outro: foi para trás? */
            const int deles = c->dono_t != t; k->recuou = deles && k->dono_antes >= 0 && k->dono_antes / 11 == c->dono_t && v.bx > k->veio_x + 6; k->bola_t = 0; k->dono_antes = dono; k->veio_x = v.bx; k->veio_y = v.by;
        } else if (dono >= 0) { if (k->bola_t > 1.4f) k->recuou = 0; if (dono == k->dono_antes) { k->veio_x = v.bx; k->veio_y = v.by; } }
        if ((k->coord_t -= dt) <= 0) {
            k->coord_t = k->coord_t < -.2f ? .2f : k->coord_t + .2f;
            {
                uint8_t era[11]; memcpy(era, k->ob, 11);
                if (com_bola(k->fase)) { for (int i = 0; i < 11; i++) k->marca[i] = k->fecha[i] = -1; corridas(m, &v, usado); trocas(m, &v); coberturas(&v, usado, .2f); }
                else { for (int i = 0; i < 11; i++) k->infiltra[i] = 0; k->ultrapassa = -1; if (c->viva) pressao(m, &v, usado); trocas(m, &v); marcacao(&v, usado); coberturas(&v, usado, .2f); }
                for (int i = 1; i < 11; i++) {
                    const int na = k->ob[i] == OB_PRESSIONAR || k->ob[i] == OB_CONTER || k->ob[i] == OB_DOBRAR || k->ob[i] == OB_FECHAR;
                    if (na && !usado[i]) { k->ob[i] = OB_NADA; k->pensa[i] = 0; }   /* saiu da pressão */
                    else if (na && era[i] != k->ob[i]) { anota(m, t, i, k->ob[i], k->util[i], era[i], 0, k->alvo[i][0], k->alvo[i][1], k->pressiona ? k->press_por : "o mais perto de quem tem a bola"); k->desde[i] = m->agora; k->m.decisoes++; }
                    if (k->cobre[i] > 0) k->pensa[i] = 0;
                }
            }
        }
        for (int i = 1; i < 11; i++) {
            Ctx x = { m, &v, i, usado, "", 0 }; const int na = k->ob[i] == OB_PRESSIONAR || k->ob[i] == OB_CONTER || k->ob[i] == OB_DOBRAR || k->ob[i] == OB_FECHAR; int u[11];
            const int mudou = jog(&v, i)->humano ? k->ob[i] != OB_HUMANO : k->ob[i] == OB_HUMANO, bola = tem_a_bola(&x) ? k->ob[i] != OB_BOLA : k->ob[i] == OB_BOLA || espera_passe(&x);
            if ((k->pensa[i] -= dt) > 0 && !mudou && !bola && !k->infiltra[i]) continue;
            memcpy(u, usado, sizeof u); u[i] = na; x.usado = u;
            anda(&RAIZ, &x);
            /* de quanto em quanto tempo ele repensa: antecipação, e a qualidade da CPU */
            k->pensa[i] = k->ob[i] == OB_MARCAR || k->ob[i] == OB_PROTEGER ? .12f + .12f * (1 - v.qual) : .28f + .30f * (1 - nota(&v, i, MN_ANTECIPA)) + .45f * (1 - v.qual) + .05f * acaso(m);
        }
        k->alvo[0][0] = k->ref[0][0]; k->alvo[0][1] = k->ref[0][1]; k->ob[0] = OB_REFERENCIA; k->pronto = 1;
        if (c->viva) mede(&v, dt);
    }
}

/* ---- 5. a escolha com a bola ---- */
static float gosto(const MotorTime *k, int tipo, int alvo) {      /* o que ele acabou de fazer perde um pouco da graça */
    float u = 0; for (int i = 0; i < 4; i++) { if (k->ult_tipo[i] == tipo && tipo != JB_CONDUZ) u += .012f; if (alvo >= 0 && k->ult_alvo[i] == alvo) u += .022f; } return u;
}
void motor_com_bola(Motor *m, const MotorCampo *c, int t, int i, MotorJogada *o) {
    MotorTime *k = &m->t[t]; Vis v; float melhor = -9, seg = -9, aperto, ruido, perda, nd; const float *q; int tipo2 = JB_NADA; const uint8_t *p; const float ritmo = k->c[MC_RITMO];
    memset(o, 0, sizeof *o); o->alvo = -1; o->por = ""; if (!m->plano[t]) return;
    olha(&v, m, k, c, t); q = k->c; p = papel(k, v.f, i); aperto = livre(&v, v.bx, v.by); nd = nota(&v, i, MN_DECIDE);
    const int contra = k->fase == MF_GANHOU ? (int)q[MC_APOS] : -1; const float conserva = contra == GANHOU_CONSERVA ? 1.f : contra == GANHOU_REORGANIZA ? .7f : 0, vert = (q[MC_VERTICAL] - 50) / 50 + (contra == GANHOU_CONTRA ? .5f : contra == GANHOU_ACELERA ? .3f : 0) - conserva * .6f;
    const float risco = (q[MC_RISCO] - 50) / 50 + (p[MP_ARRISCA] - 50) / 80.f + ordc(&v, i, MO_ARRISCAR) * .6f, aqui = vale(v.bx, v.by), medo = ordc(&v, i, MO_ARRISCAR) <= -1 ? .3f : 0;
    perda = (.20f + .10f * cabe(-v.bx / 50, 0, 1)) * cabe(1 - .45f * risco, .3f, 1.8f);
    ruido = (1 - nd) * .035f + (1 - nota(&v, i, MN_VISAO)) * .02f + (1 - v.qual) * .16f;
#define VALE(T, A, X, Y, U, C, W) do { const float u_ = (U) - gosto(k, T, A) + acaso(m) * ruido; if (u_ > melhor) { if (o->tipo != (T)) { seg = melhor; tipo2 = o->tipo; } melhor = u_; o->tipo = (T); o->alvo = (A); o->x = (X); o->y = (Y); o->p = (C); o->por = (W); } else if (u_ > seg && (T) != o->tipo) { seg = u_; tipo2 = (T); } } while (0)
    for (int j = 0; j < 11; j++) {
        float x, y, d, s, pr, u, l, rec; const float F = c->frente[t]; const int corre = k->infiltra[j]; if (j == i || !jog(&v, j)->ativo) continue;
        if (acaso(m) * .5f + .5f > .60f + .32f * nota(&v, i, MN_VISAO) + .10f * nd - .42f * (1 - v.qual)) continue;        /* não viu essa opção */
        x = v.a[j].x + v.a[j].vx * .5f; y = v.a[j].y + v.a[j].vy * .5f; d = dist(x, y, v.bx, v.by); if (d < 4 || d > 58) continue;
        if (v.a[j].x > k->linha_deles + .2f && v.a[j].x > v.bx && v.a[j].x > 0) continue;     /* impedido */
        l = livre(&v, x, y); s = fabsf(y) < 11 ? 1.f : 0; rec = cabe((l - 1) / 4, .35f, 1);     /* marcado de perto, domina menos */
        if (!j && v.bx > 0) continue;
        /* no pé */
        if (d < 34) {
            pr = motor_passe_p(c, t, F * v.bx, F * v.by, F * x, F * y, nota(&v, i, d > 25 ? MN_LONGO : MN_PASSE), 0) * mist(rec, 1, .45f);
            u = pr * (vale(x, y) + .10f + vert * cabe((x - v.bx) / 30, -1, 1) * .07f) - (1 - pr) * perda;
            u += pr * ((q[MC_CURTA] - 50) / 50 * (d < 17 ? .035f : -.01f) + (s > 0 ? q[MC_CENTRO] - 50 : q[MC_LADOS] - 50) / 50 * .030f + conserva * (d < 20 ? .05f : 0));
            if (k->ob[j] == OB_ENTRELINHAS || (x > v.bx + 5 && x < k->linha_deles - 4 && x > k->linha_deles - 16 && s > 0)) u += pr * (.02f + (q[MC_ENTRELINHAS] - 50) / 50 * .035f);
            u += cabe((l - 5) / 9, 0, 1) * .02f - (x < v.bx - 8 && k->fase == MF_ATAQUE ? .02f : 0) - (!j ? .05f : 0) + (aperto < 2.5f ? .03f : 0);
            VALE(JB_PASSE, j, x, y, u - (pr < .6f ? medo : 0), pr, k->ob[j] == OB_APOIAR ? "apoio livre" : s > 0 ? "companheiro livre no meio" : "companheiro livre no lado");
        }
        /* pelo alto: inversão e ligação direta */
        if (d > 24) {
            const float inv = fabsf(y - v.by) > 26 ? 1.f : 0, dir = x > v.bx + 20 ? 1.f : 0;
            pr = motor_passe_p(c, t, F * v.bx, F * v.by, F * x, F * y, nota(&v, i, MN_LONGO), 1) * mist(rec, 1, .4f) * .92f;
            u = pr * (vale(x, y) + .06f + inv * ((q[MC_INVERTE] - 50) / 50 * .06f + cabe(l / 14, 0, 1) * .05f) + dir * (q[MC_DIRETA] - 50) / 50 * .09f) - (1 - pr) * perda + (p[MP_LONGO] - 50) / 50.f * .03f + (aperto < 3 && v.f && k->bola_t > .8f ? .012f : 0) + .008f;
            VALE(JB_LONGO, j, x, y, u - (pr < .6f ? medo : 0), pr, inv > 0 ? "o outro lado est\xC3\xA1 vazio" : "liga\xC3\xA7\xC3\xA3o direta");
        }
        /* na frente de quem corre */
        if (j && (corre || v.a[j].vx > 3.2f) && x > k->linha_deles - 9 && v.a[j].x < k->linha_deles + .2f) {
            const float fx = cabe(k->linha_deles + 7, v.bx, 44), fy = mist(v.a[j].y, corre ? k->alvo[j][1] : v.a[j].y, .7f), dd = dist(fx, fy, v.bx, v.by); if (dd < 42) {
                float chega = 9, nos = dist(fx, fy, v.a[j].x, v.a[j].y); for (int e = 0; e < 11; e++) if (c->j[!t][e].ativo) { const float w = dist(fx, fy, v.b[e].x, v.b[e].y) + (e ? 0 : 5); if (w < chega) chega = w; }
                pr = motor_passe_p(c, t, F * v.bx, F * v.by, F * fx, F * fy, nota(&v, i, MN_ENFIA), dd > 30) * cabe(.55f + (chega - nos * .55f) * .09f, .1f, .95f);
                u = pr * (vale(fx, fy) + .16f + (q[MC_PROFUNDA] - 50) / 50 * .08f + vert * .05f) - (1 - pr) * perda * .85f; VALE(JB_ENFIADA, j, fx, fy, u - (pr < .6f ? medo : 0), pr, corre == 2 ? "a ultrapassagem saiu" : "a corrida saiu nas costas");
            }
        }
        if (v.bx > 24 && fabsf(v.by) > 12 && x > 30 && fabsf(y) < 13) {        /* perto da linha de fundo é a hora de cruzar */
            pr = (.24f + .36f * nota(&v, i, MN_CRUZA)) * mist(rec, 1, .5f); u = .02f + cabe((v.bx - 28) / 14, 0, 1) * .07f + pr * (vale(x, y) + .16f + (q[MC_LADOS] - 50) / 50 * .08f) - (1 - pr) * .05f + (p[MP_CRUZA] - 50) / 50.f * .045f; VALE(JB_CRUZA, j, x, y, u, pr, "gente na \xC3\xA1rea");
        }
    }
    {   /* chute */
        const float d = dist(v.bx, v.by, 50, 0), ang = cabe((50 - v.bx) / (d + .01f), 0, 1); if (d < 32 && v.bx > 14 && ordc(&v, i, MO_CHUTAR) > -1) {
            const float n = nota(&v, i, d > 18 ? MN_LONGE : MN_FINALIZA), pr = cabe(1.25f * expf(-d / 9.5f) * (.45f + .75f * n) * (.35f + .65f * ang), 0, .8f) * (aperto < 1.6f ? .7f : 1); int na = 0;
            for (int e = 1; e < 11; e++) if (c->j[!t][e].ativo && v.b[e].x > v.bx) { const float w = cabe((v.b[e].x - v.bx) / (50 - v.bx + .01f), 0, 1); if (fabsf(v.b[e].y - v.by * (1 - w)) < 1.1f) na++; }
            VALE(JB_CHUTE, -1, 50, 0, pr * 1.15f * (na ? .6f : 1) + (d < 24 ? .10f : .03f) * (.6f + n) + (p[MP_CHUTA] - 50) / 50.f * .05f + ordc(&v, i, MO_CHUTAR) * .12f + (ordc(&v, i, MO_CHUTAR) >= 1 && d < 26 && !na ? .5f : 0) - (d > 24 ? .06f : 0), pr, na ? "chute com gente na frente" : "caminho do gol aberto");
        }
    }
    {   /* conduzir: a direção com mais campo; com um marcador em cima, é drible */
        float mu = -9, mx = 0, my = 0, ml = 0; const float vontade = (q[MC_CONDUZ] - 50) / 50 * .03f + (p[MP_DRIBLA] - 50) / 50.f * .02f + ordc(&v, i, MO_DRIBLAR) * .06f, espera = k->bola_t < 1.5f - .011f * ritmo ? .035f : cabe((k->bola_t - 2.1f + .012f * ritmo) * -.05f, -.16f, 0); int dr = 0;
        for (int d = -3; d <= 3; d++) {
            const float a = (float)d * .5f, ux = cosf(a), uy = sinf(a), x = v.bx + ux * 7, y = v.by + uy * 7; float l = 9, u;
            if (fabsf(y) > 31 || x > 49) continue;
            for (int e = 0; e < 11; e++) if (c->j[!t][e].ativo) { const float w = cabe((v.b[e].x - v.bx) * ux + (v.b[e].y - v.by) * uy, 0, 8), z = dist(v.bx + ux * w, v.by + uy * w, v.b[e].x, v.b[e].y); if (w > 0 && z < 4 && w + z < l) l = w + z; }
            if (l < 4.5f && ordc(&v, i, MO_DRIBLAR) <= -1) continue;
            u = (vale(x, y) - aqui) * .9f + cabe(l / 9, 0, 1) * .055f; if (u > mu) { mu = u; mx = x; my = y; ml = l; dr = l < 4.5f; }
        }
        if (mu > -8) {
            const float hab = nota(&v, i, dr ? MN_DRIBLA : MN_CONDUZ), pr = dr ? cabe(.25f + .6f * hab, 0, .9f) : cabe(.55f + ml * .05f, 0, .97f); const int perto = aperto < 2.2f;
            VALE(dr ? JB_DRIBLA : JB_CONDUZ, -1, mx, my, pr * (aqui * (v.bx > 32 ? .7f : 1) + .10f + mu) - (1 - pr) * perda * (dr ? .9f : .6f) + vontade + espera + (dr && k->bola_t < 3 && ordc(&v, i, MO_DRIBLAR) >= 1 ? .25f : 0) - (perto && !dr ? .03f : 0) - conserva * .02f, pr, dr ? "d\xC3\xA1 para passar do marcador" : "campo livre na frente");
        }
        if (aperto < 2.4f && k->bola_t < 3.5f) VALE(JB_PROTEGE, -1, v.bx, v.by, aqui * .8f + .02f - k->bola_t * .02f + (nota(&v, i, MN_CALMA) - .6f) * .04f, .7f, "segura at\xC3\xA9 algu\xC3\xA9m aparecer");
    }
    if (v.bx < -28 && aperto < 2.6f && melhor < .02f) VALE(JB_AFASTA, -1, v.bx + 30, v.by, .025f - .02f * nota(&v, i, MN_CALMA), .5f, "sem sa\xC3\xAD" "da, tira da\xC3\xAD");
    if (o->tipo == JB_NADA) VALE(JB_PROTEGE, -1, v.bx, v.by, 0, .5f, "nada do que ele pode fazer est\xC3\xA1 livre");
#undef VALE
    o->u = melhor; o->segundo = tipo2; o->u2 = seg;
}
void motor_fez(Motor *m, int t, const MotorJogada *o) {
    MotorTime *k = &m->t[t]; k->ult_tipo[k->ult_n % 4] = o->tipo; k->ult_alvo[k->ult_n % 4] = o->alvo; k->ult_n++; k->m.jogada[o->tipo]++;
    anota(m, t, m->t[t].dono_antes >= 0 ? m->t[t].dono_antes % 11 : 0, OB_BOLA, o->u, o->segundo, o->u2, o->x, o->y, o->por);
}
