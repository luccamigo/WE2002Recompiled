/* Comissão técnica: o que ela sabe, o que ela pergunta e o que ela aceita como resposta.
 *
 * Os números saem sempre do mundo da carreira e do histórico. A IA só escolhe e explica: todo jogador, formação e atalho
 * que ela cita é conferido, e sem resposta o relato sai só dos números (fonte 0). Nada aqui espera: com_anda() é chamada
 * a cada quadro e uma pergunta por vez fica em andamento. */
#include "fds.h"
#include "comissao.h"
#include "assistente.h"
#include "taticas.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

Comissao com;
const int com_teto[6] = { 0, 2000, 5000, 10000, 20000, 50000 };
static char base_[64]; static int aberta;
static const char *const SIGLA[8] = { "GOL", "ZAG", "LAT", "VOL", "MEI", "ARM", "ATA", "PON" };
static const char *const POSN[8] = { "goleiro", "zagueiro", "lateral", "volante", "meia", "armador", "atacante", "ponta" };
#define VERSAO_ 0x31434F43u
#define EU m->usuario
#define HOJE (m->base + m->dia)
#define CAND 36
static int calma;                                                        /* quadros esperando antes de perguntar */
static struct { int tipo, jogo, ano, dia, n; int16_t c[CAND]; } pd;       /* a pergunta em andamento */

/* ---- arquivo ---- um por carreira, ao lado do histórico */
static const char *arq(const char *b) { static char o[96]; snprintf(o, sizeof o, "equipe-%s.dat", b); return o; }
static int certo(const Relato *r) { if (r->n > COM_LINHAS) return 0; for (int i = 0; i < r->n; i++) if (r->l[i].tipo >= NLN || !memchr(r->l[i].nome, 0, 28) || !memchr(r->l[i].txt, 0, 240)) return 0; return 1; }
void com_abre(const char *b) {
    uint32_t n = 0; uint8_t *d; ia_cancela(); pd.tipo = 0; memset(&com, 0, sizeof com); aberta = b != NULL; snprintf(base_, sizeof base_, "%s", b ? b : "");
    if (!base_[0] || !(d = fds_guardado_le(arq(base_), &n))) return;
    if (n == sizeof com) memcpy(&com, d, n);
    free(d);
    { int ok = com.versao == VERSAO_ && com.tam == sizeof com && com.ndepois >= 0 && com.ndepois <= COM_DEPOIS && certo(&com.antes) && certo(&com.elenco) && certo(&com.alvo) && com.missao.pos < 8 && com.missao.idade < 5 && com.missao.perfil < NPF && com.missao.preco < 6; for (int i = 0; ok && i < com.ndepois; i++) ok = certo(&com.depois[i]); if (!ok) memset(&com, 0, sizeof com); }
}
void com_apaga(const char *b) { fds_guardado_apaga(arq(b)); }
void com_guarda(void) { if (!base_[0]) return; com.versao = VERSAO_; com.tam = sizeof com; if (!fds_guardado_grava(arq(base_), &com, sizeof com)) fds_erro("carreira: nao deu para guardar a comissao tecnica"); }

/* ---- o elenco em números ---- */
static int ate99(int v) { return v > 99 ? 99 : v; }
static int cmp_desc(const void *a, const void *b) { return *(const int *)b - *(const int *)a; }
/* média dos `usa` melhores do clube nesta posição; quem é de outra conta com o que rende nela */
static int nivel_pos(const Mundo *m, const int16_t *e, int n, int p, int usa) { int v[120], s = 0; for (int i = 0; i < n; i++) v[i] = m->j[e[i]].nivel * cm_encaixe(m->j[e[i]].pos, p) / 100; qsort(v, (size_t)n, sizeof *v, cmp_desc); for (int i = 0; i < usa && i < n; i++) s += v[i]; return usa ? s / usa : 0; }
void com_setores(const Mundo *m, Setor s[8]) {
    int soma[8] = { 0 }, cl[8] = { 0 }, eu = 0, dv; memset(s, 0, 8 * sizeof *s); if (EU < 0) return; dv = m->c[EU].divisao;
    for (int k = 0; k < m->nc; k++) {
        int16_t e[120]; uint8_t p[11]; int q[8] = { 0 }, n; if (k != EU && dv >= 0 && m->c[k].divisao != dv) continue;
        n = cm_elenco(m, k, e); cm_posicoes(&m->c[k], p); for (int i = 0; i < 11; i++) q[p[i] & 7]++;
        for (int i = 0; i < 8; i++) if (q[i] && k != EU) { soma[i] += nivel_pos(m, e, n, i, q[i]); cl[i]++; }
        if (k != EU) continue;
        for (int i = 0; i < 8; i++) {
            int id = 0, t = 0; s[i].usa = q[i]; if (q[i]) s[i].meu = nivel_pos(m, e, n, i, q[i]);
            for (int v = 0; v < n; v++) { const Jogador *j = &m->j[e[v]]; if (j->pos != i) continue; s[i].opcoes++; if (t < q[i]) { t++; id += cm_idade(m, j); s[i].acaba += j->fim <= m->ano; s[i].fora += j->lesao > 14; } }
            s[i].idade = t ? id / t : 0;
        }
    }
    for (int i = 0; i < 8; i++) eu += s[i].meu * s[i].usa / 11;
    for (int i = 0; i < 8; i++) if (s[i].usa) {
        int reservas = s[i].usa + 1 - s[i].opcoes; s[i].liga = cl[i] ? soma[i] / cl[i] : s[i].meu;
        s[i].falta = s[i].liga - s[i].meu + (reservas > 0 ? reservas * 40 : 0) + (s[i].idade >= 33 ? 20 : 0) + s[i].acaba * 8 + s[i].fora * 12;
        if (eu - s[i].meu > 40) s[i].falta += (eu - s[i].meu - 40) / 2; /* destoa do próprio time, mesmo que sirva para a divisão */
    }
}
int com_situacao(const Setor *s) { return !s->usa || s->falta < 15 ? 0 : s->falta < 45 ? 1 : 2; }
int com_vale(const Mundo *m, const ComLinha *l) { return l->jog >= 0 && l->jog < m->nj && m->j[l->jog].vive && !strcmp(m->j[l->jog].nome, l->nome); }
int com_novos(void) { int n = com.antes.novo + com.elenco.novo + com.alvo.novo; for (int i = 0; i < com.ndepois; i++) n += com.depois[i].novo; return n; }

/* quem serve: posição, idade, preço, e quer vir. Os melhores primeiro, pelo que a busca pede */
static int na_faixa(int idade, int f) { return f == 0 || (f == 1 && idade <= 21) || (f == 2 && idade <= 25) || (f == 3 && idade <= 29) || (f == 4 && idade >= 30); }
static int procura(const Mundo *m, int pos, int faixa, int perfil, int teto, int barra, int16_t *o, int max) {
    static int nota[CAND]; int n = 0, caixa = m->c[EU].saldo; if (max > CAND) max = CAND; if (!teto || teto > caixa) teto = caixa;
    for (int i = 0; i < m->nj; i++) {
        const Jogador *j = &m->j[i]; int id, ped, sal, v, k;
        if (!j->vive || j->clube == EU || j->clube == FORA || j->pos != pos || (perfil == PF_LIVRE && j->clube != LIVRE)) continue;
        id = cm_idade(m, j); if (!na_faixa(id, faixa) || (perfil == PF_PROMESSA && id > 23)) continue;
        if (barra && j->nivel < barra && !(id <= 22 && j->pot > barra + 30)) continue;
        ped = cm_pedido(m, i); if (ped > teto && ped > 0) continue;
        v = perfil == PF_PROMESSA ? j->pot - (id - 17) * 6 : j->nivel + (perfil != PF_PRONTO && id <= 23 && j->pot > j->nivel ? (j->pot - j->nivel) / 2 : 0) - (id > 31 ? (id - 31) * (perfil == PF_PRONTO ? 5 : 14) : 0);
        if (caixa > 0) v -= (int)((int64_t)ped * (perfil == PF_BARATO ? 160 : 40) / caixa);
        if (n == max && v <= nota[n - 1]) continue;
        if (!cm_quer(m, i, &sal) || !cm_vende(m, i)) continue;
        if (n < max) n++;
        for (k = n - 1; k > 0 && nota[k - 1] < v; k--) { nota[k] = nota[k - 1]; o[k] = o[k - 1]; }
        nota[k] = v; o[k] = (int16_t)i;
    }
    return n;
}

/* ---- escalação ---- põe os nomes nos lugares da formação, completa quem falta e troca de lugar enquanto melhorar */
static double arruma(const Mundo *m, int forma, int16_t t[11]) {
    Clube c = m->c[EU]; uint8_t p[11]; int16_t e[120]; int n = cm_elenco(m, EU, e), gol = -1; double s = 0;
    c.tatica = (uint8_t)forma; cm_posicoes(&c, p);
    for (int i = 0; i < 11; i++) { int ok = 0; for (int k = 0; k < n; k++) ok |= e[k] == t[i] && cm_pode(&m->j[e[k]]); for (int k = 0; k < i; k++) if (t[k] == t[i]) ok = 0; if (ok && m->j[t[i]].pos == 0) { if (gol >= 0) ok = 0; else gol = i; } if (!ok) t[i] = -1; }
    if (gol > 0) { int16_t x = t[0]; t[0] = t[gol]; t[gol] = x; }
    else if (gol < 0) for (int i = 1; i < 11 && t[0] >= 0; i++) if (t[i] < 0) { t[i] = t[0]; t[0] = -1; }     /* faltou o goleiro: abre o lugar dele */
    if (gol < 0) t[0] = -1;
    for (int i = 0; i < 11; i++) if (t[i] < 0) { double bv = -1; for (int k = 0; k < n; k++) { int ja = !cm_pode(&m->j[e[k]]); double v; for (int q = 0; q < 11; q++) ja |= t[q] == e[k]; v = cm_rende(&m->j[e[k]], p[i]); if (!ja && v > bv) { bv = v; t[i] = e[k]; } } }
#define RD(a, b) (t[a] < 0 ? 0 : cm_rende(&m->j[t[a]], p[b]))
    for (int mudou = 1, v = 0; mudou && v < 30; v++) { mudou = 0; for (int a = 1; a < 11; a++) for (int b = a + 1; b < 11; b++) if (RD(a, b) + RD(b, a) > RD(a, a) + RD(b, b) + .01) { int16_t x = t[a]; t[a] = t[b]; t[b] = x; mudou = 1; } }
    for (int i = 0; i < 11; i++) s += RD(i, i);
    return s;
}
void com_usa(Mundo *m) {
    const Relato *r = &com.antes; if (EU < 0 || !r->tem || r->forma < 0 || r->forma > cfg.nforma) return;
    if (!com.velha.tem) { com.velha.tem = 1; com.velha.tatica = m->c[EU].tatica; for (int i = 0; i < ESC; i++) com.velha.minha[i] = m->c[EU].esc[i]; }
    m->c[EU].tatica = (uint8_t)r->forma; for (int i = 0; i < ESC; i++) m->minha[i] = i < 11 ? r->tit[i] : m->c[EU].esc[i];
    cm_escala(m, EU, 0); com_guarda();
}
void com_volta(Mundo *m) {
    if (EU < 0 || !com.velha.tem) return;
    m->c[EU].tatica = com.velha.tatica <= cfg.nforma ? com.velha.tatica : 0; memcpy(m->minha, com.velha.minha, sizeof m->minha); com.velha.tem = 0; cm_escala(m, EU, 0); com_guarda();
}

/* ---- perguntas ---- */
static char *pg; static size_t pn; enum { PMAX = 48000 };
static void p_(const char *f, ...) { va_list a; int n; if (pn >= PMAX - 1) return; va_start(a, f); n = vsnprintf(pg + pn, PMAX - pn, f, a); va_end(a); if (n > 0) pn += (size_t)n; if (pn > PMAX - 1) pn = PMAX - 1; }
static const char *din(int v) { static char b[6][32]; static int i; return cm_milhares(v, b[i = (i + 1) % 6], 32); }
static const char *pote(const Mundo *m, const Jogador *j) { static char b[4][16]; static int i; char *o = b[i = (i + 1) & 3]; int x = (j->pot > j->nivel ? j->pot : j->nivel) / 10; if (j->clube == EU || cm_idade(m, j) > 22) snprintf(o, 16, "%d", x); else snprintf(o, 16, "%d a %d", x - 4, x + 4); return o; }
static void regras_(const char *quem) {
    p_("Voc\xC3\xAA \xC3\xA9 %s de um clube em um jogo de futebol, no modo carreira. Fale com o t\xC3\xA9" "cnico em portugu\xC3\xAAs do Brasil, como numa conversa de vesti\xC3\xA1rio: direto, concreto e f\xC3\xA1" "cil de ler.\n"
       "Use s\xC3\xB3 os dados abaixo. N\xC3\xA3o invente fatos, nomes nem n\xC3\xBAmeros, e n\xC3\xA3o use o que souber dos jogadores de verdade. N\xC3\xADveis e atributos v\xC3\xA3o de 0 a 99. N\xC3\xA3o use travess\xC3\xA3o, listas, aspas nem negrito.\n"
       "N\xC3\xA3o use ferramentas. Responda somente com as linhas pedidas no fim, cada uma come\xC3\xA7" "ando pela palavra em mai\xC3\xBAsculas e dois pontos.\n\n", quem);
}
static void ficha_(const Mundo *m, int i, int lugar) {       /* uma linha por jogador */
    const Jogador *j = &m->j[i]; p_("%d; %s; %s; %d anos; n\xC3\xADvel %d; ", i, j->nome, SIGLA[(lugar < 0 ? j->pos : lugar) & 7], cm_idade(m, j), j->nivel / 10);
    p_("veloc %d, drible %d, passe %d, chute %d, defesa %d, cabe\xC3\xA7" "a %d, resist %d", ate99(j->at[4]), ate99(j->at[3]), ate99(j->at[10]), ate99(j->at[9]), ate99(j->at[7]), ate99(j->at[12]), ate99(j->at[2]));
}
static void fase_(const Mundo *m, int k) { static const char *const u[4] = { "D", "E", "V", "-" }; p_("\xC3\xBAltimos jogos (do mais novo ao mais velho): "); for (int i = 0; i < 5; i++) p_("%s ", u[m->c[k].ult[i] & 3]); p_("\n"); }
static int lugar_(const Mundo *m, int c, const Posicao **o) { static Posicao t[MAXC]; int dv = m->c[c].divisao, n = dv < 0 ? 0 : cm_tabela(m, dv, -1, t); for (int i = 0; i < n; i++) if (t[i].clube == c) { *o = &t[i]; return i + 1; } return 0; }
static void clube_(const Mundo *m, int c) {
    const Posicao *t = NULL; int l = lugar_(m, c, &t); p_("%s: for\xC3\xA7" "a %d", m->c[c].nome, cm_forca(m, c)); if (l && t->j) p_(", %d\xC2\xBA em %s com %d pontos em %d jogos, %d gols feitos e %d sofridos", l, cfg.comp[m->c[c].divisao].nome, t->pts, t->j, t->gp, t->gc); p_("; "); fase_(m, c);
}
static void totais_(const HPartida *p, int s) {
    int n[NNUM] = { 0 }; for (int v = 0; v < 23; v++) for (int k = 0; k < NNUM; k++) n[k] += p->j[s][v].n[k];
    p_("%d chutes (%d no gol), %d,%02d gols esperados, %d de %d passes certos, %d de %d dribles certos, %d desarmes, %d cortes, %d bolas perdidas, %d faltas, %d impedimentos", n[N_CHUTES], n[N_NOGOL], n[N_XG] / 100, n[N_XG] % 100, n[N_CERTOS], n[N_PASSES], n[N_DRIB_OK], n[N_DRIBLES], n[N_DESARMES], n[N_CORTES], n[N_PERDAS], n[N_FALTAS], n[N_IMPED]);
}
static void setor_medio(const Mundo *m, const Clube *c, int o[3]) { uint8_t p[11]; double s[3] = { 0 }; int n[3] = { 0 }; cm_posicoes(c, p); for (int i = 0; i < 11; i++) { int k = p[i] < 3 ? 0 : p[i] < 6 ? 1 : 2; if (c->esc[i] < 0) continue; s[k] += cm_rende(&m->j[c->esc[i]], p[i]); n[k]++; } for (int k = 0; k < 3; k++) o[k] = n[k] ? (int)(s[k] / n[k] + .5) : 0; }
static void formas_(const Mundo *m) {
    p_("Forma\xC3\xA7\xC3\xB5" "es dispon\xC3\xADveis (n\xC3\xBAmero, nome, posi\xC3\xA7\xC3\xB5" "es dos dez de linha):\n");
    for (int f = 0; f <= cfg.nforma; f++) { Clube c = m->c[EU]; uint8_t p[11]; c.tatica = (uint8_t)f; cm_posicoes(&c, p); p_("%d; %s;", f, f ? cfg.forma[f - 1].nome : "forma\xC3\xA7\xC3\xA3o do clube"); for (int i = 1; i < 11; i++) p_(" %s", SIGLA[p[i] & 7]); p_("%s\n", f == m->c[EU].tatica ? " (em uso)" : ""); }
}
static const char *const SETA[9] = { "", "cima", "cima e direita", "direita", "baixo e direita", "baixo", "baixo e esquerda", "esquerda", "cima e esquerda" };
static void pede_antes(Mundo *m, const Historico *h, int g) {
    const Jogo *x = &m->g[g]; int r = x->casa == EU ? x->fora : x->casa, a[3], b[3], q = 0; char fz[60], nome[9][28]; int16_t e[120]; int n = cm_elenco(m, EU, e); uint8_t p[11];
    cm_escala(m, r, 1); regras_("o auxiliar t\xC3\xA9" "cnico"); fds_tatica_nomes(m->c[EU].vaga, nome);
    p_("JOGO DE HOJE: %s x %s, %s, %s. Seu clube \xC3\xA9 o %s e joga %s.%s\n", m->c[x->casa].nome, m->c[x->fora].nome, cfg.comp[x->comp].nome, cm_fase(m, x, fz, sizeof fz), m->c[EU].nome, x->neutro ? "em campo neutro" : x->casa == EU ? "em casa" : "fora", cm_mata(m, x) ? " O jogo decide a vaga." : "");
    if (x->perna == 2) { int s[2]; cm_soma(m, x, s); p_("Na soma at\xC3\xA9 aqui: %s %d x %d %s.\n", m->c[x->casa].curto, s[0], s[1], m->c[x->fora].curto); }
    clube_(m, EU); clube_(m, r); setor_medio(m, &m->c[EU], a); setor_medio(m, &m->c[r], b);
    p_("N\xC3\xADvel m\xC3\xA9" "dio dos titulares, seu time contra o deles: defesa %d x %d, meio %d x %d, ataque %d x %d.\n", a[0], b[0], a[1], b[1], a[2], b[2]);
    for (int i = h->n - 1; i >= 0 && q < 3; i--) if (h->p[i].casa == EU || h->p[i].fora == EU) { const HPartida *z = &h->p[i]; int s = z->fora == EU; if (z->ano != m->ano) break; q++; p_("Jogo anterior, %s %d x %d %s. Seu time: ", m->c[z->casa].curto, z->g[0], z->g[1], m->c[z->fora].curto); totais_(z, s); p_(". Advers\xC3\xA1rio: "); totais_(z, !s); p_(".\n"); }
    cm_posicoes(&m->c[r], p); p_("\nPROV\xC3\x81VEL TIME DO %s:\n", m->c[r].nome); for (int i = 0; i < 11; i++) if (m->c[r].esc[i] >= 0) { ficha_(m, m->c[r].esc[i], p[i]); p_("\n"); }
    p_("\nSEU ELENCO (n\xC3\xBAmero do jogador; nome; posi\xC3\xA7\xC3\xA3o; idade; n\xC3\xADvel; atributos; estado):\n");
    for (int i = 0; i < n; i++) { const Jogador *j = &m->j[e[i]]; int t = 0; for (int k = 0; k < 11; k++) t |= m->c[EU].esc[k] == e[i]; ficha_(m, e[i], -1); p_("; f\xC3\xADsico %d, moral %d%s%s\n", j->fisico, j->moral, !cm_pode(j) ? "; N\xC3\x83O PODE JOGAR" : "", t ? "; titular hoje" : ""); }
    p_("\n"); formas_(m); p_("\nAtalhos de t\xC3\xA1tica que o t\xC3\xA9" "cnico pode acionar durante o jogo:\n"); for (int k = 1; k < 9; k++) p_("%d; %s\n", k, nome[k]);
    p_("\nMexa na escala\xC3\xA7\xC3\xA3o s\xC3\xB3 se houver motivo (cansa\xC3\xA7o, moral, advers\xC3\xA1rio, algu\xC3\xA9m melhor no banco). Quem joga fora da posi\xC3\xA7\xC3\xA3o rende menos.\nResponda com estas linhas:\n"
       "RESUMO: o mais importante do jogo, at\xC3\xA9 170 letras\nRIVAL: como eles podem machucar e quem vigiar, at\xC3\xA9 200 letras\nPLANO: o que fazer com a bola, at\xC3\xA9 170 letras\nPLANO: o que fazer sem a bola, at\xC3\xA9 170 letras\n"
       "ESTILO: n\xC3\xBAmero do atalho | quando usar, at\xC3\xA9 90 letras (uma ou duas linhas destas)\nFORMACAO: n\xC3\xBAmero\nTITULARES: os onze n\xC3\xBAmeros de jogador, separados por v\xC3\xADrgula, com um goleiro\n"
       "MUDANCA: n\xC3\xBAmero do jogador que entra | por qu\xC3\xAA, at\xC3\xA9 90 letras (uma linha para cada mudan\xC3\xA7" "a, no m\xC3\xA1ximo tr\xC3\xAAs; nenhuma se nada mudar)\n");
}
static int acha_h(const Historico *h, int ano, int dia) { for (int i = h->n - 1; i >= 0; i--) if (h->p[i].ano == ano && h->p[i].dia == dia) return i; return -1; }
static void pede_depois(const Mundo *m, const Historico *h, int i) {
    const HPartida *z = &h->p[i]; int s = z->lado, n = 0; Lance *l = hist_lances(h, i, &n);
    regras_("o auxiliar t\xC3\xA9" "cnico"); p_("JOGO QUE ACABOU: %s %d x %d %s, %s. Seu clube \xC3\xA9 o %s.\n", m->c[z->casa].nome, z->g[0], z->g[1], m->c[z->fora].nome, cfg.comp[z->comp < cfg.ncomp ? z->comp : 0].nome, m->c[s ? z->fora : z->casa].nome);
    p_("Seu time: "); totais_(z, s); p_(".\nAdvers\xC3\xA1rio: "); totais_(z, !s); p_(".\n");
    for (int k = 0; k < n; k++) if ((l[k].tipo == L_CHUTE && l[k].res == CHUTE_GOL) || l[k].tipo == L_GOL) { int q = l[k].de >> 7, v = l[k].de & 127; if (v < 23) p_("Gol aos %d min: %s, do %s%s, chance de %d%%.\n", l[k].min, z->j[q][v].nome, q == s ? "seu time" : "advers\xC3\xA1rio", l[k].tipo == L_GOL ? ", contra" : "", l[k].extra); }
    free(l);
    if (com.antes.tem && com.antes.ano == z->ano && com.antes.dia == z->dia) { p_("O que voc\xC3\xAA tinha aconselhado antes: "); for (int k = 0; k < com.antes.n; k++) if (com.antes.l[k].tipo == LN_PLANO) p_("%s ", com.antes.l[k].txt); p_("\n"); }
    for (int q = 0; q < 2; q++) {
        p_(q ? "\nDESTAQUES DO ADVERS\xC3\x81RIO:\n" : "\nSEU TIME (n\xC3\xBAmero; nome; posi\xC3\xA7\xC3\xA3o; minutos; nota de 0 a 10; n\xC3\xBAmeros):\n");
        for (int v = 0; v < 23; v++) {
            const HJog *j = &z->j[q ? !s : s][v]; const uint16_t *k = j->n; if (!k[N_MIN] || (q && k[N_NOTA] < 68 && !k[N_GOLS])) continue;
            p_("%d; %s; %s; %d min; nota %d,%d; %d gols, %d assist, %d de %d chutes no gol, %d,%02d gols esperados, %d de %d passes certos, %d passes para chute, %d de %d dribles, %d desarmes, %d cortes, %d bolas perdidas, %d faltas", j->jog, j->nome, SIGLA[j->pos & 7], k[N_MIN], k[N_NOTA] / 10, k[N_NOTA] % 10, k[N_GOLS], k[N_ASSIST], k[N_NOGOL], k[N_CHUTES], k[N_XG] / 100, k[N_XG] % 100, k[N_CERTOS], k[N_PASSES], k[N_CHAVE], k[N_DRIB_OK], k[N_DRIBLES], k[N_DESARMES], k[N_CORTES], k[N_PERDAS], k[N_FALTAS]);
            if (!j->pos) p_(", %d defesas", k[N_DEFESAS]);
            p_("\n");
        }
    }
    p_("\nResponda com estas linhas:\nRESUMO: por que o placar foi esse, at\xC3\xA9 170 letras\nBOM: o que funcionou, com o n\xC3\xBAmero que prova, at\xC3\xA9 160 letras (uma ou duas linhas)\nRUIM: o que n\xC3\xA3o funcionou, com o n\xC3\xBAmero que prova, at\xC3\xA9 160 letras (uma ou duas linhas)\n"
       "JOGADOR: n\xC3\xBAmero do jogador do seu time | o que ele fez de bom ou de ruim, at\xC3\xA9 110 letras (duas ou tr\xC3\xAAs linhas)\nPROXIMO: o que treinar ou mudar para o pr\xC3\xB3ximo jogo, at\xC3\xA9 170 letras\n");
}
static void cand_(const Mundo *m) {
    p_("\nCANDIDATOS (n\xC3\xBAmero; nome; posi\xC3\xA7\xC3\xA3o; idade; n\xC3\xADvel; atributos; pode chegar a; clube; pre\xC3\xA7o; sal\xC3\xA1rio que pede; contrato):\n");
    for (int i = 0; i < pd.n; i++) { const Jogador *j = &m->j[pd.c[i]]; int sal = 0; cm_quer(m, pd.c[i], &sal); ficha_(m, pd.c[i], -1); p_("; pode chegar a %s; %s; %s; %s por m\xC3\xAAs", pote(m, j), j->clube >= 0 ? m->c[j->clube].nome : "sem clube", j->clube >= 0 ? din(cm_pedido(m, pd.c[i])) : "de gra\xC3\xA7" "a", din(sal)); if (j->clube >= 0) p_("; at\xC3\xA9 %d", j->fim); p_("%s%s\n", j->venda ? "; \xC3\xA0 venda" : "", j->lesao > 0 ? "; machucado" : ""); }
}
static void dinheiro_(const Mundo *m) { p_("Caixa: %s. Folha: %s por m\xC3\xAAs. Elenco com %d jogadores, o limite \xC3\xA9 %d. Janela de transfer\xC3\xAAncias %s.\n", din(m->c[EU].saldo), din(cm_folha(m, EU)), cm_elenco(m, EU, NULL), CV(elenco_maximo), cm_janela(m, m->dia) ? "aberta" : "fechada: agora s\xC3\xB3 d\xC3\xA1 para contratar quem est\xC3\xA1 sem clube"); }
static int piores(const Setor *s, int o[3]) { int n = 0; for (int k = 0; k < 3; k++) { int b = -1; for (int i = 0; i < 8; i++) { int ja = !s[i].usa; for (int q = 0; q < n; q++) ja |= o[q] == i; if (!ja && (b < 0 || s[i].falta > s[b].falta)) b = i; } if (b >= 0 && (!n || com_situacao(&s[b]))) o[n++] = b; } return n; }
static void busca_elenco(const Mundo *m) {
    Setor s[8]; int o[3], n; com_setores(m, s); n = piores(s, o); pd.n = 0;
    for (int i = 0; i < n; i++) { const int curto = s[o[i]].opcoes <= s[o[i]].usa; pd.n += procura(m, o[i], 0, PF_QUALQUER, 0, s[o[i]].meu - (curto ? 50 : 0), pd.c + pd.n, 10); }
}
static void pede_elenco(const Mundo *m) {
    Setor s[8]; int o[3], n; int16_t e[120]; int ne = cm_elenco(m, EU, e); com_setores(m, s); n = piores(s, o); busca_elenco(m);
    regras_("o olheiro"); clube_(m, EU); dinheiro_(m); p_("\nPOSI\xC3\x87\xC3\x95" "ES DO TIME, comparadas com os titulares dos outros clubes da divis\xC3\xA3o:\n");
    for (int i = 0; i < 8; i++) if (s[i].usa) p_("%s (%s): seu n\xC3\xADvel %d,%d, m\xC3\xA9" "dia da divis\xC3\xA3o %d,%d; %d titular(es), %d no elenco; idade m\xC3\xA9" "dia dos titulares %d; %d com contrato no fim; %d machucado(s) por muito tempo\n", SIGLA[i], POSN[i], s[i].meu / 10, s[i].meu % 10, s[i].liga / 10, s[i].liga % 10, s[i].usa, s[i].opcoes, s[i].idade, s[i].acaba, s[i].fora);
    p_("Pelos n\xC3\xBAmeros, as mais fracas s\xC3\xA3o:"); for (int i = 0; i < n; i++) p_(" %s", SIGLA[o[i]]);
    p_("\n\nSEU ELENCO NESSAS POSI\xC3\x87\xC3\x95" "ES:\n"); for (int i = 0; i < ne; i++) for (int k = 0; k < n; k++) if (m->j[e[i]].pos == o[k]) { ficha_(m, e[i], -1); p_("; contrato at\xC3\xA9 %d\n", m->j[e[i]].fim); }
    cand_(m); p_("\nResponda com estas linhas:\nRESUMO: onde o elenco est\xC3\xA1 mais fraco e o que fazer primeiro, at\xC3\xA9 170 letras\nCARENCIA: sigla da posi\xC3\xA7\xC3\xA3o | por que ela \xC3\xA9 fraca, at\xC3\xA9 150 letras (uma linha para cada posi\xC3\xA7\xC3\xA3o mais fraca)\n"
              "JOGADOR: n\xC3\xBAmero do candidato | por que ele serve, at\xC3\xA9 100 letras (no m\xC3\xA1ximo dois por posi\xC3\xA7\xC3\xA3o e cinco no total; pense no pre\xC3\xA7o de todos juntos)\n");
}
static const char *const IDADE_[5] = { "qualquer idade", "at\xC3\xA9 21 anos", "at\xC3\xA9 25 anos", "at\xC3\xA9 29 anos", "30 anos ou mais" }, *const PERFIL_[NPF] = { "qualquer perfil", "pronto para jogar agora", "promessa que ainda vai crescer", "barato", "sem contrato" };
static void busca_missao(const Mundo *m) { pd.n = procura(m, com.missao.pos, com.missao.idade, com.missao.perfil, com_teto[com.missao.preco], 0, pd.c, 24); }
static void pede_missao(const Mundo *m) {
    Setor s[8]; int16_t e[120]; int n = cm_elenco(m, EU, e), p = com.missao.pos; com_setores(m, s); busca_missao(m);
    regras_("o olheiro"); clube_(m, EU); dinheiro_(m); p_("O t\xC3\xA9" "cnico pediu: %s, %s, %s, pre\xC3\xA7o at\xC3\xA9 %s.\n", POSN[p], IDADE_[com.missao.idade], PERFIL_[com.missao.perfil], com_teto[com.missao.preco] ? din(com_teto[com.missao.preco]) : "o que houver em caixa");
    if (s[p].usa) p_("Hoje o seu n\xC3\xADvel ali \xC3\xA9 %d e a m\xC3\xA9" "dia da divis\xC3\xA3o \xC3\xA9 %d.\n", s[p].meu / 10, s[p].liga / 10);
    p_("SEUS JOGADORES DA POSI\xC3\x87\xC3\x83O:\n"); for (int i = 0; i < n; i++) if (m->j[e[i]].pos == p) { ficha_(m, e[i], -1); p_("; contrato at\xC3\xA9 %d\n", m->j[e[i]].fim); }
    cand_(m); p_("\nResponda com estas linhas:\nRESUMO: o que voc\xC3\xAA encontrou e quem tentar primeiro, at\xC3\xA9 170 letras\nJOGADOR: n\xC3\xBAmero do candidato | por que ele atende ao pedido e qual \xC3\xA9 o risco, at\xC3\xA9 110 letras (de tr\xC3\xAAs a cinco linhas, do melhor para o pior)\n");
}

/* ---- resposta ---- */
static ComLinha *nova(Relato *r, int tipo) { ComLinha *l; if (r->n >= COM_LINHAS) return NULL; l = &r->l[r->n++]; memset(l, 0, sizeof *l); l->tipo = (uint8_t)tipo; l->jog = -1; return l; }
/* só o que as letras do jogo têm, sem marcas de texto formatado, e sem partir uma letra ao cortar */
static void limpa(const char *s, char *o, size_t cap) {
    size_t k = 0; while (*s == ' ' || *s == '|' || *s == '-') s++;
    while (*s && k + 3 < cap) {
        const uint8_t c = (uint8_t)*s;
        if (c < 0x80) { if (c >= 32 && c != '*' && c != '`' && c != '#' && c != '"' && !(c == ' ' && k && o[k - 1] == ' ')) o[k++] = (char)c; s++; }
        else if ((c == 0xC2 || c == 0xC3) && s[1]) { if (c == 0xC2 && (uint8_t)s[1] < 0xA1) { if (k && o[k - 1] != ' ') o[k++] = ' '; } else { o[k++] = s[0]; o[k++] = s[1]; } s += 2; }
        else if (c == 0xE2 && (uint8_t)s[1] == 0x80 && s[2]) { const uint8_t d = (uint8_t)s[2]; if (d == 0x98 || d == 0x99) o[k++] = '\''; else if (d == 0x93 || d == 0x94) { while (k && o[k - 1] == ' ') k--; if (s[3] == ' ') o[k++] = ','; else o[k++] = '-'; } else if (d == 0xA6) { o[k++] = '.'; } s += 3; }
        else { s++; while (((uint8_t)*s & 0xC0) == 0x80) s++; }
    }
    if (*s) while (k && o[k - 1] != ' ' && o[k - 1] != '.') k--;      /* cortou: termina na última palavra inteira */
    while (k && o[k - 1] == ' ') k--;
    o[k] = 0;
}
static int sigla_(const char *s) { while (*s == ' ') s++; for (int i = 0; i < 8; i++) if (!strncmp(s, SIGLA[i], 3)) return i; return -1; }
static int no_elenco(const Mundo *m, int i) { return i >= 0 && i < m->nj && m->j[i].vive && m->j[i].clube == EU; }
static int entende(Mundo *m, const Historico *h, char *t, Relato *r) {
    static const struct { const char *n; int t; } K[] = { { "RESUMO", LN_RESUMO }, { "RIVAL", LN_RIVAL }, { "PLANO", LN_PLANO }, { "ESTILO", LN_ESTILO }, { "MUDANCA", LN_MUDANCA }, { "MUDAN\xC3\x87" "A", LN_MUDANCA }, { "BOM", LN_BOM }, { "RUIM", LN_RUIM }, { "JOGADOR", LN_JOGADOR }, { "PROXIMO", LN_PROXIMO }, { "PR\xC3\x93XIMO", LN_PROXIMO }, { "CARENCIA", LN_CARENCIA }, { "CAR\xC3\x8ANCIA", LN_CARENCIA }, { "FORMACAO", 100 }, { "FORMA\xC3\x87\xC3\x83O", 100 }, { "TITULARES", 101 } };
    static const uint8_t max[NLN] = { 1, 1, 2, 2, 3, 2, 2, 5, 1, 3 }; int q[NLN] = { 0 }, forma = -1, nt = 0, ruins = 0; int16_t tit[11]; const HPartida *z = NULL;
    if (pd.tipo == CR_DEPOIS) { int i = acha_h(h, pd.ano, pd.dia); if (i < 0) return 0; z = &h->p[i]; }
    for (char *l = t, *f; l; l = f) {
        char *d; int k = -1; size_t c; ComLinha *x; f = strchr(l, '\n'); if (f) *f++ = 0;
        while (*l == ' ' || *l == '*' || *l == '-' || *l == '#') l++;
        for (int i = 0; i < (int)(sizeof K / sizeof *K); i++) { c = strlen(K[i].n); if (!strncmp(l, K[i].n, c)) { d = l + c; while (*d == '*' || *d == ' ') d++; if (*d == ':') { k = K[i].t; l = d + 1; } break; } }
        if (k < 0) continue;
        while (*l == '*' || *l == ' ') l++;
        if (k == 100) { char *g; long v = strtol(l, &g, 10); if (g != l && v >= 0 && v <= cfg.nforma) forma = (int)v; continue; }
        if (k == 101) { while (*l && nt < 11) { if (*l >= '0' && *l <= '9') { long v = strtol(l, &l, 10); if (no_elenco(m, (int)v) && cm_pode(&m->j[v])) tit[nt++] = (int16_t)v; else ruins++; } else l++; } continue; }
        if (q[k] >= max[k]) continue;
        d = strchr(l, '|');
        if (k == LN_JOGADOR || k == LN_MUDANCA) {
            char *g; long v = strtol(l, &g, 10); int ok = 0; const char *nome = NULL; if (!d || g == l || v < 0 || v >= m->nj) continue;
            if (pd.tipo == CR_ANTES) ok = no_elenco(m, (int)v) && cm_pode(&m->j[v]); else if (z) { for (int i = 0; i < 23; i++) if (z->j[z->lado][i].jog == v && z->j[z->lado][i].n[N_MIN]) { ok = 1; nome = z->j[z->lado][i].nome; } } else for (int i = 0; i < pd.n; i++) ok |= pd.c[i] == v;
            for (int i = 0; i < r->n; i++) ok &= r->l[i].jog != v;
            if (!ok || !(x = nova(r, k))) continue;
            x->jog = (int16_t)v; x->pos = m->j[v].pos; snprintf(x->nome, sizeof x->nome, "%s", nome ? nome : m->j[v].nome); limpa(d + 1, x->txt, sizeof x->txt); q[k]++; continue;
        }
        if (k == LN_CARENCIA || k == LN_ESTILO) { int v = k == LN_ESTILO ? atoi(l) : sigla_(l); if (!d || v < (k == LN_ESTILO) || v > 8 || (k == LN_CARENCIA && v > 7) || !(x = nova(r, k))) continue; x->pos = (uint8_t)v; limpa(d + 1, x->txt, sizeof x->txt); q[k]++; continue; }
        if (!(x = nova(r, k))) continue;
        limpa(l, x->txt, sizeof x->txt); if (x->txt[0]) q[k]++; else r->n--;
    }
    r->forma = -1;
    if (pd.tipo == CR_ANTES) { if (nt >= 8 && ruins <= 3) { for (int i = nt; i < 11; i++) tit[i] = -1; if (forma < 0) forma = m->c[EU].tatica; arruma(m, forma, tit); memcpy(r->tit, tit, sizeof tit); r->forma = (int8_t)forma; } return q[LN_RESUMO] && (q[LN_PLANO] || q[LN_RIVAL]); }
    if (pd.tipo == CR_DEPOIS) return q[LN_RESUMO] && r->n >= 3;
    return q[LN_RESUMO] && (q[LN_JOGADOR] || !pd.n);
}

/* ---- sem IA: o que dá para dizer só com os números ---- */
#define PF_(x, ...) snprintf((x)->txt, sizeof (x)->txt, __VA_ARGS__)
static void so_antes(Mundo *m, Relato *r, int g) {
    const Jogo *x = &m->g[g]; int v = x->casa == EU ? x->fora : x->casa, a[3], b[3], pior = 0, melhor = 0, atual = m->c[EU].tatica, bf = atual, craque = -1; double bs = -1; int16_t t[11]; ComLinha *l; static const char *const S[3] = { "a defesa", "o meio", "o ataque" };
    cm_escala(m, v, 1); setor_medio(m, &m->c[EU], a); setor_medio(m, &m->c[v], b); for (int i = 1; i < 3; i++) { if (a[i] - b[i] < a[pior] - b[pior]) pior = i; if (a[i] - b[i] > a[melhor] - b[melhor]) melhor = i; }
    for (int f = 0; f <= cfg.nforma; f++) { double s; for (int i = 0; i < 11; i++) t[i] = -1; s = arruma(m, f, t) + (f == atual ? 3 : 0); if (s > bs) { bs = s; bf = f; memcpy(r->tit, t, sizeof t); } }
    r->forma = (int8_t)bf; for (int i = 0; i < 11; i++) { int k = m->c[v].esc[i]; if (k >= 0 && (craque < 0 || m->j[k].nivel > m->j[craque].nivel)) craque = k; }
    if ((l = nova(r, LN_RESUMO))) PF_(l, "Sua for\xC3\xA7" "a \xC3\xA9 %d e a do %s \xC3\xA9 %d.", cm_forca(m, EU), m->c[v].nome, cm_forca(m, v));
    if (craque >= 0 && (l = nova(r, LN_RIVAL))) PF_(l, "O jogador mais forte deles \xC3\xA9 o %s, n\xC3\xADvel %d.", m->j[craque].nome, m->j[craque].nivel / 10);
    if ((l = nova(r, LN_PLANO))) { if (a[melhor] >= b[melhor]) PF_(l, "Sua melhor vantagem \xC3\xA9 %s: %d contra %d.", S[melhor], a[melhor], b[melhor]); else PF_(l, "Eles s\xC3\xA3o melhores em todos os setores. O mais equilibrado \xC3\xA9 %s: %d contra %d.", S[melhor], a[melhor], b[melhor]); }
    if (a[pior] < b[pior] && (l = nova(r, LN_PLANO))) PF_(l, "Cuidado com %s: %d contra %d.", S[pior], a[pior], b[pior]);
}
static void so_depois(const Mundo *m, const Historico *h, Relato *r) {
    int i = acha_h(h, pd.ano, pd.dia), n[2][NNUM] = { { 0 } }, b = -1, w = -1; const HPartida *z; ComLinha *l; if (i < 0) return; z = &h->p[i];
    for (int s = 0; s < 2; s++) for (int v = 0; v < 23; v++) for (int k = 0; k < NNUM; k++) n[s][k] += z->j[s ? !z->lado : z->lado][v].n[k];
    for (int v = 0; v < 23; v++) { const int x = z->j[z->lado][v].n[N_NOTA]; if (!x) continue; if (b < 0 || x > z->j[z->lado][b].n[N_NOTA]) b = v; if (w < 0 || x < z->j[z->lado][w].n[N_NOTA]) w = v; }
    if ((l = nova(r, LN_RESUMO))) PF_(l, "Voc\xC3\xAA chutou %d vezes e eles %d. Gols esperados: %d,%02d contra %d,%02d.", n[0][N_CHUTES], n[1][N_CHUTES], n[0][N_XG] / 100, n[0][N_XG] % 100, n[1][N_XG] / 100, n[1][N_XG] % 100);
    if (n[0][N_PASSES] && (l = nova(r, n[0][N_CERTOS] * 100 / n[0][N_PASSES] >= 75 ? LN_BOM : LN_RUIM))) PF_(l, "Passes certos: %d de %d.", n[0][N_CERTOS], n[0][N_PASSES]);
    for (int k = 0; k < 2; k++) { int v = k ? w : b; const HJog *j; if (v < 0 || (k && w == b) || !(l = nova(r, LN_JOGADOR))) continue; j = &z->j[z->lado][v]; l->jog = j->jog; l->pos = j->pos; snprintf(l->nome, sizeof l->nome, "%s", j->nome); PF_(l, "%s nota do time: %d,%d.", k ? "Pior" : "Melhor", j->n[N_NOTA] / 10, j->n[N_NOTA] % 10); }
    (void)m;
}
static void so_nomes(const Mundo *m, Relato *r, int geral) {
    Setor s[8]; int o[3], n, por[8] = { 0 }; ComLinha *l; com_setores(m, s); n = piores(s, o);
    if ((l = nova(r, LN_RESUMO))) { if (geral) PF_(l, "Pelos n\xC3\xBAmeros, a posi\xC3\xA7\xC3\xA3o que mais precisa de refor\xC3\xA7o \xC3\xA9 %s.", n ? POSN[o[0]] : "nenhuma"); else if (pd.n) PF_(l, "Estes s\xC3\xA3o os melhores que cabem no seu pedido."); else PF_(l, "Ningu\xC3\xA9m cabe nesse pedido agora. Tente outra idade ou um pre\xC3\xA7o maior."); }
    for (int i = 0; geral && i < n; i++) if ((l = nova(r, LN_CARENCIA))) { l->pos = (uint8_t)o[i]; PF_(l, "Seu n\xC3\xADvel \xC3\xA9 %d,%d e a m\xC3\xA9" "dia da divis\xC3\xA3o \xC3\xA9 %d,%d. Op\xC3\xA7\xC3\xB5" "es no elenco: %d.", s[o[i]].meu / 10, s[o[i]].meu % 10, s[o[i]].liga / 10, s[o[i]].liga % 10, s[o[i]].opcoes); }
    for (int i = 0, q = 0; i < pd.n && q < 5; i++) { const Jogador *j = &m->j[pd.c[i]]; if (geral && por[j->pos & 7]++ > 1) continue; if (!(l = nova(r, LN_JOGADOR))) break; q++; l->jog = pd.c[i]; l->pos = j->pos; snprintf(l->nome, sizeof l->nome, "%s", j->nome); PF_(l, "N\xC3\xADvel %d, pode chegar a %s.", j->nivel / 10, pote(m, j)); }
}

/* ---- a fila ---- antes do jogo, depois do jogo, missão, conta própria */
static Relato *lugar_do(int tipo) {
    if (tipo == CR_ANTES) return &com.antes; if (tipo == CR_ELENCO) return &com.elenco; if (tipo == CR_MISSAO) return &com.alvo;
    if (com.ndepois == COM_DEPOIS) { memmove(com.depois, com.depois + 1, (COM_DEPOIS - 1) * sizeof *com.depois); com.ndepois--; }
    return &com.depois[com.ndepois++];
}
static int chega(Mundo *m, const Historico *h) {       /* a resposta, ou a falta dela, vira relato */
    static Relato r; char *t; int ok = 0, fonte = ia_fonte(), tipo = pd.tipo; memset(&r, 0, sizeof r); r.forma = -1; pd.tipo = tipo;
    if (ia_estado() == IA_PRONTA && (t = ia_resposta()) != NULL) { ok = entende(m, h, t, &r); free(t); } else free(ia_resposta());
    if (!ok) { memset(&r, 0, sizeof r); r.forma = -1; fonte = 0; if (tipo == CR_ANTES) so_antes(m, &r, pd.jogo); else if (tipo == CR_DEPOIS) so_depois(m, h, &r); else so_nomes(m, &r, tipo == CR_ELENCO); }
    r.tem = 1; r.novo = 1; r.fonte = (uint8_t)fonte; r.ano = pd.ano; r.dia = pd.dia; r.jogo = (int16_t)pd.jogo; r.quando = HOJE; *lugar_do(tipo) = r; pd.tipo = 0;
    if (tipo == CR_MISSAO) com.missao.fora = 0;
    if (tipo == CR_DEPOIS) com.falta_ano = 0;
    if (tipo == CR_ANTES) com.velha.tem = 0;
    com_guarda(); fds_evento("comissao", "\"tipo\":%d,\"fonte\":%d,\"linhas\":%d,\"formacao\":%d", tipo, fonte, r.n, r.forma); return tipo;
}
int com_pensando(void) { return pd.tipo; }
int com_anda(Mundo *m, const Historico *h) {
    int quer = 0, cada, est; if (!aberta || EU < 0) return 0;
    if (m->pend >= 0 && !(com.antes.tem && com.antes.ano == m->ano && com.antes.jogo == m->pend && com.antes.dia == m->g[m->pend].dia)) quer = CR_ANTES;
    if (pd.tipo) {
        est = ia_estado();
        if (pd.tipo == CR_ANTES && (m->pend != pd.jogo || m->ano != pd.ano)) { ia_cancela(); pd.tipo = 0; return 0; }      /* o jogo já foi */
        if (pd.tipo > CR_DEPOIS && quer == CR_ANTES && est == IA_PENSANDO) { ia_cancela(); pd.tipo = 0; }                 /* o olheiro cede a vez e recomeça depois */
        else return est == IA_PENSANDO ? 0 : chega(m, h);
    }
    if (!quer && com.falta_ano) { if (acha_h(h, com.falta_ano, com.falta_dia) >= 0) quer = CR_DEPOIS; else com.falta_ano = 0; }
    if (!quer && com.missao.fora && HOJE >= com.missao.volta) quer = CR_MISSAO;
    cada = cm_janela(m, m->dia) ? 14 : 30;
    if (!quer && !m->fim_temp && (!com.elenco.tem || HOJE - com.elenco.quando >= cada || HOJE < com.elenco.quando)) quer = CR_ELENCO;
    if (!quer) { calma = 0; return 0; }
    if (++calma < 60) return 0;                                                 /* quem passa direto pelo jogo não gasta uma pergunta */
    calma = 0; if ((!pg && !(pg = malloc(PMAX)))) return 0;
    pn = 0; pg[0] = 0; memset(&pd, 0, sizeof pd); pd.tipo = quer; pd.jogo = quer == CR_ANTES ? m->pend : -1; pd.ano = quer == CR_DEPOIS ? com.falta_ano : m->ano; pd.dia = quer == CR_DEPOIS ? com.falta_dia : quer == CR_ANTES ? m->g[m->pend].dia : m->dia;
    if (quer == CR_ANTES) pede_antes(m, h, m->pend); else if (quer == CR_DEPOIS) pede_depois(m, h, acha_h(h, pd.ano, pd.dia)); else if (quer == CR_ELENCO) pede_elenco(m); else pede_missao(m);
    if (quer >= CR_ELENCO && !pd.n && quer == CR_MISSAO) return chega(m, h);       /* não há o que perguntar */
    if (!ia_pede(pg)) pd.tipo = 0;
    return 0;
}
void com_jogou(int ano, int dia) { com.falta_ano = ano; com.falta_dia = dia; com.velha.tem = 0; com_guarda(); }
void com_refaz(Mundo *m, int tipo) { (void)m; if (pd.tipo) return; if (tipo == CR_ANTES) com.antes.tem = 0; else if (tipo == CR_ELENCO) com.elenco.tem = 0; else if (tipo == CR_DEPOIS && com.ndepois) { const Relato *r = &com.depois[com.ndepois - 1]; com.falta_ano = r->ano; com.falta_dia = r->dia; com.ndepois--; } }
void com_para(void) { if (pd.tipo) { ia_cancela(); pd.tipo = 0; } calma = 0; }
void com_chama(void) { com.missao.fora = 0; if (pd.tipo == CR_MISSAO) com_para(); com_guarda(); }
void com_muda(const char *b) { snprintf(base_, sizeof base_, "%s", b); com_guarda(); }
void com_troca(void) { com_para(); com.antes.tem = com.elenco.tem = com.alvo.tem = com.missao.fora = com.velha.tem = 0; com.antes.novo = com.elenco.novo = com.alvo.novo = 0; com.alvo.n = 0; com.falta_ano = 0; com_guarda(); }
int com_manda(Mundo *m) { if (EU < 0 || com.missao.fora) return 0; com.missao.fora = 1; com.missao.volta = HOJE + COM_PRAZO; com_guarda(); return 1; }
const char *com_seta(int k) { return SETA[k > 0 && k < 9 ? k : 0]; }
const char *com_pergunta(void) { return pg ? pg : ""; }
