/* Carreira: lê do pacote as competições, os ajustes e as regras do projeto (seções [carreira...]). */
#include "carreira_mundo.h"
#include "fds.h"
#include <stdlib.h>
#include <string.h>

static int entre(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static void copia(char *o, size_t cap, const char *s) {                 /* sem partir letra acentuada */
    size_t n = strlen(s); if (n >= cap) { n = cap - 1; while (n && ((uint8_t)s[n] & 0xC0) == 0x80) n--; }
    memcpy(o, s, n); o[n] = 0;
}
#define TXT(campo, chave) copia(campo, sizeof campo, fds_txt(s, chave, ""))
static uint32_t cor(const char *t) { return t && *t == '#' ? (uint32_t)strtoul(t + 1, NULL, 16) : 0x1F6F4A; }
static int conta_chave(const FdsSec *s, const char *k) { int n = 0; for (int i = 0; i < s->n; i++) n += !strcmp(s->par[i].chave, k); return n; }

static void competicao(const FdsSec *s, Comp *c) {
    int v[120], n;
    TXT(c->id, "id"); TXT(c->nome, "nome"); TXT(c->curto, "curto"); c->cor = cor(fds_txt(s, "cor", NULL));
    c->tipo = entre(fds_num(s, "tipo", LIGA), LIGA, GRUPOS); c->turnos = entre(fds_num(s, "turnos", 2), 1, 4); c->grupos = entre(fds_num(s, "grupos", 4), 1, 16); c->passam = entre(fds_num(s, "passam", 2), 1, 8);
    c->pernas = entre(fds_num(s, "pernas", 1), 1, 2); c->final_unica = fds_num(s, "final_unica", 1); c->gol_fora = fds_num(s, "gol_fora", 0);
    c->pv = 3; c->pe = 1; if (fds_lista(fds_txt(s, "pontos", NULL), v, 3) == 3) { c->pv = v[0]; c->pe = v[1]; c->pd = v[2]; }
    c->ncrit = fds_lista(fds_txt(s, "criterios", "0, 1, 2"), c->crit, 5);
    c->sobe = entre(fds_num(s, "sobe", 0), 0, 20); c->sobe_para = fds_num(s, "sobe_para", -1); c->desce = entre(fds_num(s, "desce", 0), 0, 20); c->desce_para = fds_num(s, "desce_para", -1);
    c->npremio = fds_lista(fds_txt(s, "premios", NULL), c->premio, 24); c->cota = fds_num(s, "cota", 0); c->todos = fds_num(s, "todos", 0);
    c->ndata = fds_lista(fds_txt(s, "datas", NULL), c->data, 120);
    n = fds_lista(fds_txt(s, "clubes", NULL), v, MAXC); for (int i = 0; i < n; i++) if (v[i] >= 0 && v[i] < MAXC) c->clube[c->nclube++] = (int16_t)v[i];
    for (int i = 0; i < s->n && c->nmelhores < 4; i++) if (!strcmp(s->par[i].chave, "melhores") && fds_lista(s->par[i].valor, v, 2) == 2) { c->melhores_de[c->nmelhores] = v[0]; c->melhores_n[c->nmelhores++] = v[1]; }
}

int cm_regras(void) {
    static const char *const Q[NQUANDO] = { "vitoria", "empate", "derrota", "jogo", "semana", "mes", "temporada", "titulo", "queda", "acesso", "compra", "venda", "lesao", "inicio" };
#define A(n, p) #n,
    static const char *const K[NCFG] = { CARREIRA_AJUSTES(A) };
#undef A
    const FdsSec *s = fds_acha("carreira", 0); int v[10];
    cm_padrao();
    if (!s) return 0;
    TXT(cfg.id, "id"); if (*fds_txt(s, "moeda", "")) TXT(cfg.moeda, "moeda");
    for (int i = 0; i < NCFG; i++) cfg.v[i] = fds_num(s, K[i], cfg.v[i]);
    if (cfg.v[C_elenco_maximo] > 80) cfg.v[C_elenco_maximo] = 80;       /* cm_elenco lista até 120 */
    cfg.inicio_dia = entre(fds_num(s, "inicio_dia", 12), 1, 31); cfg.inicio_mes = entre(fds_num(s, "inicio_mes", 1), 1, 12); cfg.duracao = entre(fds_num(s, "duracao", 340), 30, 360);
    for (int i = 0; i < s->n && cfg.njanela < 4; i++) if (!strcmp(s->par[i].chave, "janela") && fds_lista(s->par[i].valor, v, 2) == 2) { cfg.janela[cfg.njanela][0] = v[0]; cfg.janela[cfg.njanela++][1] = v[1]; }
    while (cfg.ncomp < MAXK && (s = fds_acha("carreira_comp", cfg.ncomp))) competicao(s, &cfg.comp[cfg.ncomp++]);
    for (int i = 0; i < 16 && (s = fds_acha("carreira_objetivo", i)); i++) { Meta *t = &cfg.meta[cfg.nmeta]; t->tipo = entre(fds_num(s, "tipo", 0), 0, 3); t->comp = fds_num(s, "comp", -1); if (t->tipo != 3 && (t->comp < 0 || t->comp >= cfg.ncomp)) continue; t->valor = fds_num(s, "valor", 0); t->premio = fds_num(s, "premio", 15); t->punicao = fds_num(s, "punicao", 20); TXT(t->texto, "texto"); cfg.nmeta++; }
    while (cfg.nvar < MAXV && (s = fds_acha("carreira_variavel", cfg.nvar))) { TXT(cfg.variavel[cfg.nvar], "id"); TXT(cfg.var_rotulo[cfg.nvar], "nome"); cfg.var_valor[cfg.nvar++] = fds_num(s, "valor", 0); }
    for (int i = 0; i < 64 && (s = fds_acha("carreira_regra", i)); i++) {
        Regra *r = &cfg.regra[cfg.nregra++]; const char *q = fds_txt(s, "quando", ""); r->quando = -1; for (int k = 0; k < NQUANDO; k++) if (!strcmp(q, Q[k])) r->quando = k;
        r->chance = fds_num(s, "chance", 100); r->uma_vez = fds_num(s, "uma_vez", 0); TXT(r->se, "se"); TXT(r->faz, "faz"); TXT(r->noticia, "noticia");
    }
    for (int i = 0; i < 16 && (s = fds_acha("carreira_formacao", i)); i++) {
        Forma *f = &cfg.forma[cfg.nforma]; int x[10], y[10];
        if (fds_lista(fds_txt(s, "papeis", NULL), v, 10) != 10 || fds_lista(fds_txt(s, "x", NULL), x, 10) != 10 || fds_lista(fds_txt(s, "y", NULL), y, 10) != 10) continue;
        TXT(f->nome, "nome"); for (int k = 0; k < 10; k++) { f->papel[k] = (int8_t)entre(v[k], 2, 21); f->x[k] = (int8_t)entre(x[k], 9, 45); f->y[k] = (int8_t)entre(y[k], 17, 87); } cfg.nforma++;
    }
    if ((s = fds_acha("carreira_nomes", 0))) {
        int a = conta_chave(s, "nome"), b = conta_chave(s, "sobrenome");
        cfg.nome = a ? calloc((size_t)a, sizeof *cfg.nome) : NULL; cfg.sobrenome = b ? calloc((size_t)b, sizeof *cfg.sobrenome) : NULL;
        for (int i = 0; i < s->n; i++) { if (cfg.nome && !strcmp(s->par[i].chave, "nome")) copia(cfg.nome[cfg.nnome++], sizeof *cfg.nome, s->par[i].valor); else if (cfg.sobrenome && !strcmp(s->par[i].chave, "sobrenome")) copia(cfg.sobrenome[cfg.nsobrenome++], sizeof *cfg.sobrenome, s->par[i].valor); }
    }
    return cfg.ncomp > 0;
}
