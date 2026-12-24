/* Simula carreiras inteiras fora do jogo e confere o que nunca pode acontecer.
 *   cl /utf-8 /std:c11 /O2 /I<psxrecomp>/runtime/include /Itools/fds/plugin tools/fds/teste/carreira_teste.c tools/fds/plugin/carreira_mundo.c tools/fds/plugin/carreira_regras.c
 *   carreira_teste <pasta do pacote> [temporadas] [semente] [clube, -1 = sem usuário] [0 = o técnico não mexe no elenco] */
#include "carreira_mundo.h"
#include "fds.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

FdsSec *fds_sec; int fds_nsec; static char pasta[512];
static uint8_t *le(const char *nome, uint32_t *tam) {
    char c[700]; FILE *f; long n; uint8_t *b; snprintf(c, sizeof c, "%s/%s", pasta, nome); f = fopen(c, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); n = ftell(f); rewind(f); b = malloc((size_t)n + 1); n = (long)fread(b, 1, (size_t)n, f); b[n] = 0; fclose(f); if (tam) *tam = (uint32_t)n; return b;
}
static char *apara(char *s) { char *f; while (isspace((unsigned char)*s)) s++; for (f = s + strlen(s); f > s && isspace((unsigned char)f[-1]);) *--f = 0; return s; }
static void abre(char *l) {
    fds_sec = calloc(4096, sizeof *fds_sec);
    for (char *p; l && *l; l = p) { char *ig; if ((p = strchr(l, '\n'))) *p++ = 0; l = apara(l);
        if (*l == '[') { l[strlen(l) - 1] = 0; fds_sec[fds_nsec++].nome = l + 1; }
        else if (fds_nsec && (ig = strchr(l, '='))) { FdsSec *s = &fds_sec[fds_nsec - 1]; *ig = 0; s->par = realloc(s->par, (size_t)(s->n + 1) * sizeof *s->par); s->par[s->n++] = (FdsPar){ apara(l), apara(ig + 1) }; } }
}
const FdsSec *fds_acha(const char *n, int i) { for (int k = 0; k < fds_nsec; k++) if (!strcmp(fds_sec[k].nome, n) && !i--) return &fds_sec[k]; return NULL; }
const char *fds_txt(const FdsSec *s, const char *c, const char *p) { for (int i = 0; s && i < s->n; i++) if (!strcmp(s->par[i].chave, c)) return s->par[i].valor; return p; }
int fds_num(const FdsSec *s, const char *c, int p) { const char *t = fds_txt(s, c, NULL); char *f; long v; if (!t || !*t) return p; v = strtol(t, &f, 0); return f == t ? p : (int)v; }
int fds_lista(const char *t, int *o, int max) { int n = 0; char *f; while (t && *t && n < max) { long v = strtol(t, &f, 0); if (f == t) { t++; continue; } o[n++] = (int)v; t = f; } return n; }

static int falhas;
#define CONFERE(x, ...) do { if (!(x)) { if (falhas++ < 20) { printf("FALHA (%s) ", #x); printf(__VA_ARGS__); puts(""); } } } while (0)
static Mundo m, copia;
static void confere(void) {
    for (int c = 0; c < m.nc; c++) { int16_t e[120]; int n = cm_elenco(&m, c, e), g = 0; uint8_t u[40] = { 0 };
        for (int i = 0; i < n; i++) { Jogador *j = &m.j[e[i]]; g += j->pos == 0; if (j->numero < 1 || j->numero > 32 || (n <= 32 && u[j->numero])) CONFERE(n > 32, "camisa %d repetida ou fora no %s (%d no elenco)", j->numero, m.c[c].nome, n); u[j->numero % 40] = 1; }
       
        CONFERE(n >= (c == m.usuario ? CV(elenco_minimo) : 20) && n <= 60, "%s tem %d jogadores no dia %d", m.c[c].nome, n, m.dia); if (c != m.usuario) CONFERE(g >= 1, "%s sem goleiro", m.c[c].nome);
        CONFERE(m.c[c].saldo > -40000000 && m.c[c].saldo < 40000000, "%s com saldo %d", m.c[c].nome, m.c[c].saldo); }
    for (int i = 0; i < m.nj; i++) if (m.j[i].vive) { Jogador *j = &m.j[i]; CONFERE(j->nivel >= 80 && j->nivel <= 990 && j->pot <= 990, "%s nivel %d pot %d", j->nome, j->nivel, j->pot); CONFERE(j->nome[0] && j->curto[0], "jogador %d sem nome", i); }
}
static int cmp(const void *a, const void *b) { return *(const int *)b - *(const int *)a; }
static void resumo(void) {
    int s[MAXC], l[MAXJ], n = 0, id = 0, gols = 0, casa = 0, emp = 0, tj = 0, lesao = 0; long long sal = 0, fol = 0, val = 0;
    for (int c = 0; c < m.nc; c++) { s[c] = m.c[c].saldo; sal += s[c]; fol += cm_folha(&m, c); }
    for (int i = 0; i < m.nj; i++) if (m.j[i].vive && m.j[i].clube >= 0) { l[n++] = m.j[i].nivel; id += cm_idade(&m, &m.j[i]); val += cm_valor(&m, &m.j[i]); lesao += m.j[i].lesao > 0; }
    for (int g = 0; g < m.ng; g++) if (m.g[g].feito) { gols += m.g[g].g[0] + m.g[g].g[1]; casa += m.g[g].g[0] > m.g[g].g[1]; emp += m.g[g].g[0] == m.g[g].g[1]; tj++; }
    qsort(s, m.nc, sizeof *s, cmp); qsort(l, n, sizeof *l, cmp);
    printf("%d d%d | jog %d vagas %d idade %.1f | nivel top %d med %d fim %d | valor %.0f mi | folha med %.1f mi | caixa max %.0f med %.0f min %.1f mi | %d jogos %.2f gols casa %.0f%% emp %.0f%% | art %s %d\n", m.ano, m.dia, n, m.nj, (double)id / n, l[20], l[n / 2], l[n - 20], val / 1000.0, fol / 1000.0 / m.nc, s[0] / 1000.0, s[m.nc / 2] / 1000.0, s[m.nc - 1] / 1000.0, tj, (double)gols / tj, 100.0 * casa / tj, 100.0 * emp / tj, m.hist[(m.nh - 1) % MAXH].artilheiro, m.hist[(m.nh - 1) % MAXH].artilheiro_gols);
    for (int k = 0; k < cfg.ncomp; k++) { EComp *e = &m.ec[k]; printf("   %-12s campeao %-22s vice %-22s ultimo %s\n", cfg.comp[k].curto, e->campeao >= 0 ? m.c[e->campeao].nome : "-", e->vice >= 0 ? m.c[e->vice].nome : "-", m.c[e->ordem[e->n - 1]].nome); }
}
int main(int n, char **a) {
    uint32_t tam = 0; uint8_t *d; int anos, usu, mexe, demissoes = 0, titulos = 0, compras = 0, dias = 0; char r[200];
    if (n < 2) return 2;
    snprintf(pasta, sizeof pasta, "%s", a[1]); anos = n > 2 ? atoi(a[2]) : 20; usu = n > 4 ? atoi(a[4]) : 0; mexe = n > 5 ? atoi(a[5]) : 1;
    { char *t = (char *)le("projeto.fds", NULL); if (!t) return puts("sem pacote"), 2; abre(t); }
    if (!cm_regras()) return puts("pacote sem carreira"), 2;
    d = le(fds_txt(fds_acha("carreira", 0), "dados", "carreira.bin"), &tam);
    if (!cm_novo(&m, d, tam, usu, n > 3 ? (uint32_t)atoi(a[3]) : 7)) return puts("dados inválidos"), 2;
    printf("mundo de %.1f MB, %d clubes, %d jogadores, %d competicoes, %d regras, %d formas\n", sizeof m / 1048576.0, m.nc, m.nj, cfg.ncomp, cfg.nregra, cfg.nforma);
    for (int c = 0; c < m.nc; c += 6) printf("  %-24s forca %d rep %d saldo %d receita %d folha %d\n", m.c[c].nome, cm_forca(&m, c), m.c[c].rep, m.c[c].saldo, m.c[c].receita, cm_folha(&m, c));
    confere();
    for (int t = 0; t < anos; t++) {
        int volta = 0; memcpy(&copia, &m, 0);
        for (;;) {
            int era = m.usuario, conf = m.confianca, cx = era >= 0 ? m.c[era].saldo : 0, q = cm_dia(&m); dias++; if (era >= 0 && m.usuario < 0) printf("   %s: confianca %d, caixa %d, folha %d, forca %d\n", m.c[era].nome, conf, cx, cm_folha(&m, era), cm_forca(&m, era));
            if (q == TEM_JOGO) { int g = m.pend, antes = m.np; cm_simula(&m, g); CONFERE(m.g[g].feito && m.np == antes + 1, "jogo do usuário não registrado"); }
            if (q == ACABOU_TEMPORADA) break;
            if (m.usuario < 0 && m.nconv) { int c = m.convite[0]; if (cm_assume(&m, 0, r, sizeof r)) { demissoes++; printf("   demitido no dia %d de %d; agora no %s\n", m.dia, m.ano, m.c[c].nome); CONFERE(m.usuario == c, "assumiu errado"); } }
            if (mexe && m.usuario >= 0 && m.dia % 9 == 0) {      /* um técnico que mexe no elenco */
                int16_t e[120]; int k = cm_elenco(&m, m.usuario, e), sv = m.c[m.usuario].saldo, pior = -1, bom = -1, livre = sv - cm_folha(&m, m.usuario) * 3, janela = cm_janela(&m, m.dia);
                cm_escala(&m, m.usuario, 1); for (int p = 0; p < 11; p++) { int x = m.c[m.usuario].esc[p]; if (x >= 0 && (pior < 0 || m.j[x].nivel < m.j[pior].nivel)) pior = x; }
                for (int i = 0; pior >= 0 && i < m.nj; i++) { const Jogador *j = &m.j[i]; if (j->vive && j->clube != m.usuario && j->pos == m.j[pior].pos && j->nivel > m.j[pior].nivel + 30 && (j->clube < 0 || janela) && cm_pedido(&m, i) < livre && cm_salario(&m, j) * 5 / 4 < m.c[m.usuario].receita / 6 && (bom < 0 || j->nivel > m.j[bom].nivel) && (i * 7 + m.dia) % 5) bom = i; }
                if (bom >= 0) { int gratis = m.j[bom].clube < 0, pd = gratis ? 0 : cm_pedido(&m, bom), ok = cm_compra(&m, bom, pd, cm_salario(&m, &m.j[bom]) * 5 / 4, 3, r, sizeof r); compras += ok; if (ok) CONFERE(m.c[m.usuario].saldo <= sv - pd && m.j[bom].clube == m.usuario, "compra mal feita: %d - %d = %d", sv, pd, m.c[m.usuario].saldo); CONFERE(r[0], "sem resposta"); if (!ok && dias % 40 == 0) printf("      %s\n", r); }
                for (int q2 = 0; q2 < k; q2++) if (m.j[e[q2]].fim == m.ano) cm_renova(&m, e[q2], m.j[e[q2]].salario * 12 / 10, 2, r, sizeof r);
                for (int p = 0; p < MAXO; p++) if (m.prop[p].vale) cm_responde(&m, p, (m.dia + p) % 4 == 0, r, sizeof r);
            }
            if (m.dia % 30 == 0) confere();
            CONFERE(++volta < 2000, "temporada sem fim"); if (volta >= 2000) return 1;
        }
        for (int k = 0; k < cfg.ncomp; k++) { EComp *e = &m.ec[k]; uint8_t v[MAXC] = { 0 }; int j[MAXC] = { 0 }; if (e->n < 2) continue;
            CONFERE(e->campeao >= 0, "%s sem campeão", cfg.comp[k].nome); titulos += e->campeao == m.usuario;
            for (int i = 0; i < e->n; i++) { CONFERE(e->ordem[i] >= 0 && e->ordem[i] < m.nc && !v[e->ordem[i]], "%s: classificação final com repetido na posição %d (%d)", cfg.comp[k].nome, i, e->ordem[i]); v[e->ordem[i] & 63] = 1; }
            CONFERE(e->n == cfg.comp[k].nclube || cfg.comp[k].tipo != LIGA, "%s com %d clubes", cfg.comp[k].nome, e->n);
            if (cfg.comp[k].tipo == LIGA) { for (int g = 0; g < m.ng; g++) if (m.g[g].comp == k) { j[m.g[g].casa]++; j[m.g[g].fora]++; } for (int i = 0; i < e->n; i++) CONFERE(j[e->clube[i]] == (e->n - 1) * cfg.comp[k].turnos, "%s jogou %d", m.c[e->clube[i]].nome, j[e->clube[i]]); } }
        for (int c = 0; c < m.nc; c++) { int ult = -9; for (int dia = 0; dia < 420; dia++) for (int g = 0; g < m.ng; g++) if (m.g[g].dia == dia && (m.g[g].casa == c || m.g[g].fora == c)) { CONFERE(dia - ult >= 2, "%s joga nos dias %d e %d", m.c[c].nome, ult, dia); ult = dia; } }
        if (t < 3 || t % 5 == 4 || t == anos - 1) resumo();
        confere(); cm_proxima(&m); confere();
    }
    printf("%d temporadas, %d dias, demissoes %d, titulos %d, compras %d, noticias %d, falhas %d\n", anos, dias, demissoes, titulos, compras, m.nn, falhas);
    return falhas != 0;
}
