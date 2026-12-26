/* Menus: telas do projeto, com botões, listas, tabelas e imagens, desenhadas por cima do jogo (tela.c).
 *
 * Seções do pacote, nesta ordem: [telas], depois cada [tela] seguida dos seus [item]. As chaves estão em
 * docs/runtime/plugin.md, no football-dev-studio. Uma tela que captura entra numa pilha: só a de cima recebe
 * o controle, e o jogo não vê os botões. Uma tela que não captura é um painel (placar, aviso de gol). */
#include "fds.h"
#include "tela.h"
#include "taticas.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { CAIXA, TEXTO, IMAGEM, BOTAO, LISTA, TABELA, BARRA, OPCAO, ESCUDO };
static const char *const TIPO[] = { "caixa", "texto", "imagem", "botao", "lista", "tabela", "barra", "opcao", "escudo" };
enum { NUNCA, MENU, PARTIDA, INTERVALO, FIM, GOL, PAUSA, BOTAO_Q, SEMPRE, CARREGANDO, ANTES };
static const char *const QUANDO[] = { "nunca", "menu", "partida", "intervalo", "fim", "gol", "pausa", "botao", "sempre", "carregando", "antes" };
enum { CORTA, ESMAECE, ESQUERDA, DIREITA, CIMA, BAIXO, CRESCE };
static const char *const TRANS[] = { "nenhuma", "esmaece", "esquerda", "direita", "cima", "baixo", "cresce" };
static const struct { const char *nome; int jogo, porta; } BOTOES[] = {
    { "l2", B_L2, 8 }, { "r2", B_R2, 9 }, { "l1", B_L1, 10 }, { "r1", B_R1, 11 }, { "triangulo", B_TRI, 12 }, { "circulo", B_O, 13 }, { "x", B_X, 14 }, { "quadrado", B_QUAD, 15 },
    { "select", B_SELECT, 0 }, { "l3", B_L3, 1 }, { "r3", B_R3, 2 }, { "start", B_START, 3 }, { "cima", B_CIMA, 4 }, { "direita", B_DIR, 5 }, { "baixo", B_BAIXO, 6 }, { "esquerda", B_ESQ, 7 } };
static int botao_de(const char *n, int porta) {
    for (int i = 0; n && i < 16; i++) if (!strcmp(BOTOES[i].nome, n)) return porta ? BOTOES[i].porta : BOTOES[i].jogo;
    return porta ? -1 : 0;
}

typedef struct { const char *texto, *acao; } Linha;            /* tabela: texto = células separadas por tabulação */
typedef struct { char titulo[40]; float larg; int alinha; } Coluna;
typedef struct {
    int tipo, fonte, alinha, vertical, quebra, img, ajusta, parado; const char *id, *texto, *se, *acao, *muda, *valor, *dados, *viz[4];
    float x, y, w, h, tam, raio, borda, alt;
    Cor cor, fundo, fundo2, cborda, fcor, ffundo, ffundo2, fborda, cheio, listra;
    int min, max, passo;
    Linha *lin; int nlin; Coluna col[12]; int ncol;
    int sel, topo; float aceso, rola;                          /* estado */
} Item;
typedef struct {
    const char *id, *nome, *volta; int quando, qbotao, captura, pausa, sobre, semplacar, trans, dur, some, bvolta, bok; Cor fundo;
    Item *it; int n, foco0;
    int foco, aberta, ordem; float ani; uint32_t desde;        /* estado */
} Tela;
static Tela *tela; static int ntela;
static Tela *pilha[16]; static int npilha, ordem;
static int som_anda, som_ok, som_volta;
static char *dup;                                               /* textos cortados em pedaços moram aqui */
static size_t ndup;

/* ---- variáveis ---- */
static struct { char nome[24]; int v; } var[128]; static int nvar;
static int *var_de(const char *n, size_t t, int cria) {
    if (!t || t > 23) return NULL;
    for (int i = 0; i < nvar; i++) if (strlen(var[i].nome) == t && !memcmp(var[i].nome, n, t)) return &var[i].v;
    if (!cria || nvar == 128) return NULL;
    memcpy(var[nvar].nome, n, t); var[nvar].nome[t] = 0; var[nvar].v = 0;
    return &var[nvar++].v;
}
int *fds_menus_variavel(const char *n) { return var_de(n, strlen(n), 1); }
int fds_minuto(void) {
    int t = 9000 * (r8(DURACAO) + 1), q = r8(TEMPO), et = q > 1; if (et) t /= 3;
    int m = t ? (int)((int64_t)(t - r32(RELOGIO)) * (et ? 15 : 45) / t) : 0;
    return m + (q == 0 ? 0 : q == 1 ? 45 : q == 2 ? 90 : 105);
}
static int ajuste(const char *n, size_t t, int *v) {            /* valor atual de um ajuste de gameplay, ou "volume_<grupo>" */
    char r[1024], k[48]; const char *p;
    if (t > 7 && t < 40 && !memcmp(n, "volume_", 7)) { snprintf(k, sizeof k, "%.*s", (int)t - 7, n + 7); return *v = fds_audio_volume(k, -1), *v >= 0; }
    if (t > 40 || !fds_gameplay.comando("gameplay", r, sizeof r)) return 0;
    snprintf(k, sizeof k, "\"%.*s\":", (int)t, n); p = strstr(r, k);
    return p ? (*v = atoi(p + strlen(k)), 1) : 0;
}
static int numero(const char *n, size_t t, int *v) {
#define E(s) (t == sizeof s - 1 && !memcmp(n, s, t))
    int *p, jogo = fds_partida();
    if (t && *n >= '0' && *n <= '9') return *v = atoi(n), 1;
    if (t > 7 && !memcmp(n, "ajuste:", 7)) return ajuste(n + 7, t - 7, v);
    if (E("gols_a")) return *v = jogo ? r8(GOLS) : 0, 1;
    if (E("gols_b")) return *v = jogo ? r8(GOLS + 1) : 0, 1;
    if (E("pen_a")) return *v = jogo && r8(0x8007B83Bu) ? r8(0x8007570Cu) : 0, 1;   /* disputa de pênaltis */
    if (E("pen_b")) return *v = jogo && r8(0x8007B83Bu) ? r8(0x8007570Du) : 0, 1;
    if (E("minuto")) return *v = jogo ? fds_minuto() : 0, 1;
    if (E("tempo")) return *v = r8(TEMPO) + 1, 1;
    if (E("num_time_a")) return *v = r8(TIMES), 1;
    if (E("num_time_b")) return *v = r8(TIMES + 1), 1;
    if (E("em_carreira")) return *v = fds_carreira_competicao() >= 0, 1;
    if (E("nativo")) return *v = fds_nativo_nossa(), 1;
    if (t > 4 && !memcmp(n, "est_", 4) && jogo && fds_estatistica(n + 4, t - 4, v)) return 1;
    if (E("repeticao")) return *v = jogo && r8(FASE) == 6 && r8(SUBFASE) == 11, 1;
    if (E("em_partida")) return *v = jogo && r8(FASE) == 6, 1;
    if (E("camera_atual")) return *v = fds_camera_atual(), 1;
    if (E("camera_distancia") || E("camera_altura") || E("camera_lente")) { int m[3]; fds_camera_medidas(&m[0], &m[1], &m[2]); return *v = m[n[7] == 'd' ? 0 : n[7] == 'a' ? 1 : 2], 1; }
#undef E
    if ((p = var_de(n, t, 0))) return *v = *p, 1;
    return *v = 0, 0;
}
static int termo(const char **p) {
    const char *s = *p; int v = 0;
    while (*s == ' ') s++;
    if ((*s >= '0' && *s <= '9') || *s == '-') { char *f; v = (int)strtol(s, &f, 0); s = f == s ? s + 1 : f; }
    else { const char *i = s; while (*s && !strchr(" <>=!+-&|", *s)) s++; numero(i, (size_t)(s - i), &v); }
    while (*s == ' ') s++;
    *p = s;
    return v;
}
static int conta(const char *s) {                               /* a + b - c */
    int v = termo(&s);
    while (*s == '+' || *s == '-') { int m = *s++ == '-'; int w = termo(&s); v = m ? v - w : v + w; }
    return v;
}
static int vale(const char *s) {                                /* "gols_a > gols_b & minuto >= 45" */
    if (!s) return 1;
    for (;;) {
        int a = termo(&s), b, r;
        if (*s == '<' || *s == '>' || *s == '=' || *s == '!') {
            char o = *s++, ig = *s == '='; if (ig) s++;
            b = termo(&s); r = o == '<' ? (ig ? a <= b : a < b) : o == '>' ? (ig ? a >= b : a > b) : o == '!' ? a != b : a == b;
        } else r = a != 0;
        if (!r) return 0;
        if (*s != '&') return 1;
        s++;
    }
}

/* ---- textos ---- {time_a}, {gols_a}, {minha variavel} */
static int texto_jogo(uint32_t p, char *o, int cap, int max) {
    int n = 0;
    for (; n < max && n < cap - 1; n++) { int c = r8(p + (uint32_t)n); if (!c) break; o[n] = c < 32 || c > 126 ? ' ' : (char)c; }
    while (n && o[n - 1] == ' ') n--;
    o[n] = 0;
    return n;
}
static char times_[95][24];              /* o jogo só tem os nomes na memória nos menus: guarda quando passa por lá */
static void guarda_times(void) {
    if (r8(FASE) != 4 || fds_quadro() % 60) return;
    for (int t = 0; t < 95; t++) {
        uint32_t p = (uint32_t)r32(0x800BF0E8u + 4u * (uint32_t)t);
        if (p < 0x8007E000u || p >= 0x80200000u || r8(p) < 33 || r8(p) > 126) return;
        texto_jogo(p, times_[t], sizeof times_[t], 23);
    }
}
static int nome_time(int t, char *o, int cap) {
    const char *n = fds_clube(t)->curto; if (!n) n = fds_nome_clube(t);
    if (n) { int k = snprintf(o, (size_t)cap, "%s", n); return k < cap ? k : cap - 1; }
    return snprintf(o, (size_t)cap, "%s", t >= 0 && t < 95 ? times_[t] : "");
}
int fds_nome_time(int t, char *o, int cap) { return nome_time(t, o, cap); }
static const char *monta(const char *s, char *o, int cap) {
    if (r8(TEMPO) && r8(TEMPO) < 4 && !strcmp(s, "Intervalo") && fds_nativo()) s = r8(TEMPO) == 2 ? "Intervalo da prorroga\xC3\xA7\xC3\xA3o" : r8(TEMPO) == 1 ? "Fim do tempo normal" : "Fim da prorroga\xC3\xA7\xC3\xA3o";
    int n = 0;
    while (*s && n < cap - 1) {
        const char *f;
        if (*s == '\\' && s[1] == 'n') { o[n++] = '\n'; s += 2; continue; }
        if (*s == '{' && (f = strchr(s, '}'))) {
            size_t t = (size_t)(f - s - 1); int v; char c[24]; const char *h = s + 1;
            if (t == 6 && !memcmp(h, "time_a", 6)) n += nome_time(r8(TIMES), o + n, cap - n);
            else if (t == 6 && !memcmp(h, "time_b", 6)) n += nome_time(r8(TIMES + 1), o + n, cap - n);
            else if (t == 11 && !memcmp(h, "nome_camera", 11)) n += snprintf(o + n, (size_t)(cap - n), "%.*s", cap - n - 1, fds_camera_nome(fds_camera_atual()));
            else if ((t > 5 && !memcmp(h, "time:", 5)) || (t > 6 && (!memcmp(h, "sigla:", 6) || !memcmp(h, "forca:", 6)))) {   /* dados do time cujo número está na variável */
                int k = *h == 't' ? 5 : 6; char d[64]; numero(h + k, t - (size_t)k, &v);
                if (*h == 't') nome_time(v, d, sizeof d); else if (*h == 's') snprintf(d, sizeof d, "%s", fds_clube(v)->sigla); else snprintf(d, sizeof d, "%d", fds_clube(v)->forca);
                for (int i = 0; d[i] && n < cap - 1; i++) o[n++] = d[i];
            }
            else if (t == 4 && !memcmp(h, "xg_", 3)) { numero(h[3] == 'a' ? "est_xg_a" : "est_xg_b", 8, &v); snprintf(c, sizeof c, "%d,%02d", v / 100, v % 100); for (int i = 0; c[i] && n < cap - 1; i++) o[n++] = c[i]; }
            else { numero(h, t, &v); snprintf(c, sizeof c, "%d", v); for (int i = 0; c[i] && n < cap - 1; i++) o[n++] = c[i]; }
            s = f + 1; continue;
        }
        o[n++] = *s++;
    }
    o[n] = 0;
    return o;
}

/* ---- leitura do pacote ---- */
static int qual(const char *t, const char *const *l, int n, int padrao) { for (int i = 0; t && i < n; i++) if (!strcmp(t, l[i])) return i; return padrao; }
#define QUAL(t, l, p) qual(t, l, (int)(sizeof l / sizeof *l), p)
static Cor cor_de(const char *t, Cor padrao) {
    unsigned long v; char *f;
    if (!t || *t != '#') return padrao;
    v = strtoul(t + 1, &f, 16);
    return f - t == 7 ? (Cor)(v << 8 | 255) : f - t == 9 ? (Cor)v : padrao;
}
static float real(const FdsSec *s, const char *k, float p) { const char *t = fds_txt(s, k, NULL); return t && *t ? (float)atof(t) : p; }
static char *guarda(const char *s) { size_t n = strlen(s) + 1; char *p = dup + ndup; memcpy(p, s, n); ndup += n; return p; }
static char *corta_tab(char *s) { char *t = strchr(s, '\t'); if (t) *t++ = 0; return t; }

static void le_item(Item *i, const FdsSec *s) {
    static const char *const ve[] = { "topo", "meio", "base" }, *const al[] = { "esquerda", "centro", "direita" }, *const vz[] = { "cima", "direita", "baixo", "esquerda" };
    memset(i, 0, sizeof *i);
    i->tipo = QUAL(fds_txt(s, "tipo", ""), TIPO, CAIXA); i->id = fds_txt(s, "id", ""); i->texto = fds_txt(s, "texto", "");
    i->x = real(s, "x", 0); i->y = real(s, "y", 0); i->w = real(s, "largura", 100); i->h = real(s, "altura", 40);
    i->fonte = fds_num(s, "fonte", 0); i->tam = real(s, "tamanho", 28); i->alinha = QUAL(fds_txt(s, "alinha", ""), al, i->tipo == BOTAO ? 1 : 0); i->quebra = fds_num(s, "quebra", 0);
    i->vertical = QUAL(fds_txt(s, "vertical", ""), ve, 0);
    i->cor = cor_de(fds_txt(s, "cor", NULL), 0xFFFFFFFFu); i->fundo = cor_de(fds_txt(s, "fundo", NULL), 0); i->fundo2 = cor_de(fds_txt(s, "fundo2", NULL), i->fundo);
    i->cborda = cor_de(fds_txt(s, "cor_borda", NULL), 0xFFFFFFFFu); i->borda = real(s, "borda", 0); i->raio = real(s, "raio", 0);
    i->fcor = cor_de(fds_txt(s, "foco_cor", NULL), i->cor); i->ffundo = cor_de(fds_txt(s, "foco_fundo", NULL), i->fundo); i->ffundo2 = cor_de(fds_txt(s, "foco_fundo2", NULL), fds_txt(s, "foco_fundo", NULL) ? i->ffundo : i->fundo2);
    i->fborda = cor_de(fds_txt(s, "foco_borda", NULL), i->cborda); i->cheio = cor_de(fds_txt(s, "cheio", NULL), 0x2E9E5BFFu); i->listra = cor_de(fds_txt(s, "listra", NULL), 0);
    i->alt = real(s, "linha_altura", i->tam * 1.6f); if (i->alt < 8) i->alt = 8;
    i->se = fds_txt(s, "se", NULL); i->acao = fds_txt(s, "acao", NULL); i->muda = fds_txt(s, "ao_mudar", NULL); i->valor = fds_txt(s, "valor", NULL); i->dados = fds_txt(s, "dados", NULL);
    i->min = fds_num(s, "minimo", 0); i->max = fds_num(s, "maximo", 100); i->passo = fds_num(s, "passo", 1); i->ajusta = fds_num(s, "ajusta", 0); i->parado = fds_num(s, "parado", 0);
    for (int k = 0; k < 4; k++) i->viz[k] = fds_txt(s, vz[k], NULL);
    i->img = i->tipo == IMAGEM ? tela_imagem(fds_txt(s, "arquivo", "")) : -1;
    if (i->tipo == IMAGEM && i->img < 0) fds_erro("tela: imagem %s nao abriu", fds_txt(s, "arquivo", ""));
    for (int k = 0; k < s->n; k++) i->nlin += !strcmp(s->par[k].chave, "linha");
    if (i->nlin) i->lin = calloc((size_t)i->nlin, sizeof *i->lin);
    if (!i->lin) i->nlin = 0;
    for (int k = 0, n = 0; k < s->n; k++) {
        char *t;
        if (!strcmp(s->par[k].chave, "linha") && n < i->nlin) {
            i->lin[n].texto = t = guarda(s->par[k].valor);
            if (i->tipo != TABELA) i->lin[n].acao = corta_tab(t);     /* lista e opção: texto <tab> ação */
            n++;
        }
        if (!strcmp(s->par[k].chave, "coluna") && i->ncol < 12) {
            Coluna *c = &i->col[i->ncol++]; char *l, *a;
            t = guarda(s->par[k].valor); l = corta_tab(t); a = l ? corta_tab(l) : NULL;
            snprintf(c->titulo, sizeof c->titulo, "%s", t); c->larg = l ? (float)atof(l) : 100; c->alinha = QUAL(a, al, 0);
        }
    }
}
static int focavel(const Item *i) { return (i->tipo == BOTAO || i->tipo == OPCAO || i->tipo == LISTA || i->tipo == TABELA) && !i->parado && vale(i->se); }
static Tela *acha_tela(const char *id) { for (int i = 0; i < ntela; i++) if (!strcmp(tela[i].id, id)) return &tela[i]; return NULL; }

static int cameras_(const Item *i) { return i->dados && !strcmp(i->dados, "cameras"); }      /* lista com as câmeras do projeto; a primeira é a do jogo */
static void prefere_carrega(const FdsSec *s);
static int segurei, passou, refeito;
static void solta_tudo(void) {
    for (int i = 0; i < ntela; i++) { for (int k = 0; k < tela[i].n; k++) free(tela[i].it[k].lin); free(tela[i].it); }
    free(tela); free(dup); tela = NULL; dup = NULL; ndup = 0; ntela = npilha = 0;
}
static void abre(Tela *t);
static void carrega(void) {
    char volta[8][40]; int nv = 0, i = 0; size_t tot = 1; const FdsSec *s = fds_acha("telas", 0);
    for (int k = 0; k < npilha && nv < 8; k++) snprintf(volta[nv++], 40, "%s", pilha[k]->id);   /* editar no Studio não fecha a tela */
    refeito = 1;
    solta_tudo();
    if (!s) return;
    som_anda = fds_num(s, "som_anda", 0x50D); som_ok = fds_num(s, "som_confirma", 0x504); som_volta = fds_num(s, "som_volta", 0x505);
    if (!tela_fonte(0, fds_txt(s, "fonte", "fontes/normal.ttf")) | !tela_fonte(1, fds_txt(s, "fonte_forte", "fontes/forte.ttf"))) fds_erro("telas: falta a letra no pacote");
    for (int k = 0; (s = fds_acha("fonte", k)) && k < 8; k++) if (!tela_fonte(k + 2, fds_txt(s, "arquivo", ""))) fds_erro("telas: a letra %d nao abriu", k + 3);
    for (int k = 0; k < fds_nsec; k++) { ntela += !strcmp(fds_sec[k].nome, "tela"); if (!strcmp(fds_sec[k].nome, "item")) for (int j = 0; j < fds_sec[k].n; j++) tot += strlen(fds_sec[k].par[j].valor) + 1; }
    tela = calloc((size_t)ntela + 1, sizeof *tela); dup = malloc(tot);
    if (!tela || !dup) { solta_tudo(); return; }
    for (int k = 0; k < fds_nsec; k++) if (!strcmp(fds_sec[k].nome, "tela")) {
        Tela *t = &tela[i++]; int fim = k + 1; s = &fds_sec[k];
        t->id = fds_txt(s, "id", ""); t->nome = fds_txt(s, "nome", ""); t->volta = fds_txt(s, "ao_voltar", "voltar");
        t->quando = QUAL(fds_txt(s, "quando", ""), QUANDO, NUNCA); t->qbotao = botao_de(fds_txt(s, "botao", ""), 0);
        t->captura = fds_num(s, "captura", 1); t->pausa = fds_num(s, "pausa", 1) && t->captura; t->sobre = fds_num(s, "sobre", 0);
        t->fundo = cor_de(fds_txt(s, "fundo", NULL), 0); t->trans = QUAL(fds_txt(s, "transicao", ""), TRANS, ESMAECE); t->dur = fds_num(s, "duracao", 200); t->some = fds_num(s, "some_em", 0); t->semplacar = fds_num(s, "sem_placar", -1);
        t->bok = botao_de(fds_txt(s, "botao_confirma", "circulo"), 0); t->bvolta = botao_de(fds_txt(s, "botao_volta", "x"), 0);
        while (fim < fds_nsec && !strcmp(fds_sec[fim].nome, "item")) fim++;
        t->n = fim - k - 1; t->it = calloc((size_t)t->n + 1, sizeof *t->it); if (!t->it) t->n = 0;
        t->foco = -1;
        for (int j = 0; j < t->n; j++) { le_item(&t->it[j], &fds_sec[k + 1 + j]); if (!strcmp(t->it[j].id, fds_txt(s, "foco", "\1"))) t->foco = j; }
        t->foco0 = t->foco;
        /* painel com os gols dos dois lados é o placar do projeto: o do jogo sai, a não ser que o pacote diga outra coisa */
        if (t->semplacar < 0) {
            int a = 0, b = 0;
            for (int j = 0; j < t->n; j++) if (t->it[j].texto) { a |= strstr(t->it[j].texto, "{gols_a}") != NULL; b |= strstr(t->it[j].texto, "{gols_b}") != NULL; }
            t->semplacar = a && b && !t->captura && !t->some;
        }
    }
    for (int k = 0; (s = fds_acha("variavel", k)); k++) { const char *n = fds_txt(s, "nome", ""); if (!var_de(n, strlen(n), 0)) { int *p = var_de(n, strlen(n), 1); if (p) *p = fds_num(s, "valor", 0); } }
    for (int k = 0; k < nv; k++) { Tela *t = acha_tela(volta[k]); if (t) { abre(t); t->ani = 1; } }
    prefere_carrega(fds_acha("telas", 0));
    if (ntela) tela_liga();
}

/* ---- abrir e fechar ---- */
static void faz(const char *a, Tela *de);
static void olha(Tela *t) { if (t->foco >= 0 && t->it[t->foco].tipo == BOTAO && t->it[t->foco].muda) faz(t->it[t->foco].muda, t); }   /* o botão que ganhou o foco faz o "ao mudar" dele */
static int sons[8], nsom;
static void som(int n) { if (n > 0 && nsom < 8) sons[nsom++] = n; }
static void abre(Tela *t) {
    if (!t) return;
    if (t->aberta) { if (!t->captura) { t->desde = fds_quadro(); return; }
        while (npilha && pilha[npilha - 1] != t) pilha[--npilha]->aberta = 0;                    /* já está embaixo: volta até ela */
        return; }
    if (t->captura) { if (npilha == 16) return; pilha[npilha++] = t; }
    t->aberta = 1; t->ordem = ++ordem; t->desde = fds_quadro(); t->ani = 0;
    t->foco = t->foco0;
    for (int i = 0; i < t->n; i++) { t->it[i].aceso = 0; if (cameras_(&t->it[i])) t->it[i].sel = fds_camera_atual(); }
    if (t->foco < 0 || !focavel(&t->it[t->foco])) { t->foco = -1; for (int i = 0; i < t->n && t->foco < 0; i++) if (focavel(&t->it[i])) t->foco = i; }
    fds_evento("tela", "\"id\":\"%s\",\"aberta\":1", t->id);
    olha(t);
}
static void fecha(Tela *t) {
    if (!t || !t->aberta) return;
    t->aberta = 0;
    for (int i = 0; i < npilha; i++) if (pilha[i] == t) { memmove(pilha + i, pilha + i + 1, (size_t)(--npilha - i) * sizeof *pilha); break; }
    fds_evento("tela", "\"id\":\"%s\",\"aberta\":0", t->id);
}
static void faz(const char *a, Tela *de);
void fds_acao(const char *a) { faz(a, NULL); }
static void fecha_pilha(void) { while (npilha) fecha(pilha[npilha - 1]); }
static int vista(const Tela *t) {       /* aparece? a de cima da pilha, e a que está atrás de uma janela "sobre" */
    if (!t->aberta) return 0;
    if (!t->captura) return 1;
    for (int i = npilha - 1; i >= 0; i--) { if (pilha[i] == t) return 1; if (!pilha[i]->sobre) return 0; }
    return 0;
}

/* ---- ações ---- "abrir opcoes ; som 0x504" */
static int aperta_b = -1, aperta_n, segue;    /* segue: quadros que ainda tenta passar das telas do jogo entre os tempos e depois do fim */
static void manda(const char *c) { char r[1024]; const FdsModulo *const m[] = { &fds_gameplay, &fds_dribles, &fds_cameras }; for (int i = 0; i < 3; i++) if (m[i]->comando(c, r, sizeof r)) return; }

/* ---- o que a pessoa escolheu fica para a próxima vez ---- só com `lembra = 1` em [telas]; arquivo na pasta das carreiras
 * Cada linha guarda também o valor que o projeto tinha: quando o projeto muda esse valor, o do projeto volta a mandar. */
static struct { char t, n[42]; int v, base; } pref[96]; static int npref, lembra, lidas, aplicar, suja, cam_era; static uint32_t suja_q;
static int prefere_base(char t, const char *n) {
    const FdsSec *s; int v = 0;
    if (t == 'c') return fds_num(fds_acha("cameras", 0), "inicial", 0);
    if (t == 'a') { ajuste(n, strlen(n), &v); return v; }
    for (int k = 0; (s = fds_acha("variavel", k)); k++) if (!strcmp(fds_txt(s, "nome", ""), n)) return fds_num(s, "valor", 0);
    return 0;
}
static void prefere(char t, const char *n, int v) {         /* chamar antes de mudar o valor */
    int k = 0;
    if (!lembra) return;
    while (k < npref && (pref[k].t != t || (t != 'c' && strcmp(pref[k].n, n)))) k++;
    if (k == npref) { if (npref == 96) return; pref[k].t = t; pref[k].base = prefere_base(t, n); npref++; }
    snprintf(pref[k].n, sizeof pref[k].n, "%s", n); pref[k].v = v; suja = 1; suja_q = fds_quadro();
}
static void muda_ajuste(const char *n, int v) {
    char c[96]; prefere('a', n, v);
    if (!strncmp(n, "volume_", 7)) { fds_audio_volume(n + 7, v < 0 ? 0 : v); return; }
    snprintf(c, sizeof c, "set %.60s=%d", n, v); manda(c);
}
static void prefere_carrega(const FdsSec *s) {
    lembra = fds_num(s, "lembra", 0); aplicar = lembra;
    if (!lembra || lidas) return;
    lidas = 1; npref = 0;
    { uint32_t n; char *d = (char *)fds_guardado_le("preferencias.txt", &n), *p, *f, *l;
      if (!d) return;
      if ((p = realloc(d, n + 1))) { d = p; d[n] = 0; for (l = d; l && *l && npref < 96; l = f) { f = strchr(l, '\n'); if (f) *f++ = 0; if (sscanf(l, "%c %41s %d %d", &pref[npref].t, pref[npref].n, &pref[npref].v, &pref[npref].base) == 4 && strchr("avc", pref[npref].t)) npref++; } }
      free(d); }
}
static void prefere_quadro(void) {
    if (aplicar) {
        aplicar = 0;
        for (int k = 0; k < npref; k++) {
            int usa = prefere_base(pref[k].t, pref[k].n) == pref[k].base;
            if (usa && pref[k].t == 'c') { int c = -1; for (int i = 0; i <= fds_camera_quantas(); i++) if (!strcmp(pref[k].n, i ? fds_camera_id(i) : "-")) c = i; usa = c >= 0; if (usa && c != fds_camera_atual()) { char b[24]; snprintf(b, sizeof b, "camera %d", c); manda(b); } }
            else if (usa && pref[k].t == 'v') { int *p = var_de(pref[k].n, strlen(pref[k].n), 0); usa = p != NULL; if (p) *p = pref[k].v; }
            else if (usa) { char b[96]; if (!strncmp(pref[k].n, "volume_", 7)) fds_audio_volume(pref[k].n + 7, pref[k].v); else { snprintf(b, sizeof b, "set %.60s=%d", pref[k].n, pref[k].v); manda(b); } }
            if (!usa) { pref[k--] = pref[--npref]; suja = 1; }
        }
        cam_era = fds_camera_atual();
    }
    if (!lembra) return;
    if (cam_era != fds_camera_atual()) { cam_era = fds_camera_atual(); prefere('c', cam_era ? fds_camera_id(cam_era) : "-", 0); }
    if (suja && fds_quadro() - suja_q > 30) {
        static char b[96 * 70]; int n = 0; suja = 0;
        for (int k = 0; k < npref; k++) n += snprintf(b + n, sizeof b - (size_t)n, "%c %s %d %d\n", pref[k].t, pref[k].n, pref[k].v, pref[k].base);
        if (!fds_guardado_grava("preferencias.txt", b, (uint32_t)n)) fds_erro("as escolhas do menu nao foram guardadas");
    }
}
static void esquece(void) {             /* volta ao que o projeto manda */
    for (int k = 0; k < npref; k++) {
        const int b = pref[k].base; char c[96];
        if (pref[k].t == 'c') { snprintf(c, sizeof c, "camera %d", b); manda(c); cam_era = fds_camera_atual(); }
        else if (pref[k].t == 'v') { int *p = var_de(pref[k].n, strlen(pref[k].n), 0); if (p) *p = b; }
        else if (!strncmp(pref[k].n, "volume_", 7)) fds_audio_volume(pref[k].n + 7, b);
        else { snprintf(c, sizeof c, "set %.60s=%d", pref[k].n, b); manda(c); }
    }
    npref = 0; suja = 1; suja_q = fds_quadro();
}
static void faz(const char *a, Tela *de) {
    char b[256];
    while (a && *a) {
        const char *f = strstr(a, " ; "); size_t n = f ? (size_t)(f - a) : strlen(a); char *arg;
        if (n > 255) n = 255;
        memcpy(b, a, n); b[n] = 0; a = f ? f + 3 : NULL;
        for (arg = b; *arg == ' ';) arg++;
        memmove(b, arg, strlen(arg) + 1); arg = strchr(b, ' '); if (arg) *arg++ = 0; else arg = b + strlen(b);
        if (!strcmp(b, "abrir")) { Tela *t = acha_tela(arg); if (t) abre(t); else fds_erro("tela %s nao existe", arg); }
        else if (!strcmp(b, "trocar")) { Tela *t = acha_tela(arg); if (t) { fecha(de); abre(t); } }
        else if (!strcmp(b, "voltar")) fecha(de);
        else if (!strcmp(b, "fechar")) fecha_pilha();
        else if (!strcmp(b, "esconder")) fecha(acha_tela(arg));
        else if (!strcmp(b, "pausa")) { passou = 1; fecha_pilha(); }
        else if (!strcmp(b, "jogar")) { int t[3] = { -1, -1, 0 }, k = 0; for (char *c = arg; k < 3 && *arg && c; k++) { char *g = strchr(c, ','); if (g) *g++ = 0; t[k] = conta(c); c = g; } for (k = 0; k < 2; k++) { const char *const lado = k ? "fora" : "casa"; const int *p = var_de(lado, 4, 0); if (p) prefere('v', lado, *p); } fecha_pilha(); fds_joga(t[0], t[1], t[2]); if (fds_nativo_menu()) fds_nativo_joga(t[0], t[1], t[2], 1); }
        else if (!strcmp(b, "original")) { if (fds_nativo_original(conta(arg))) fecha_pilha(); }
        else if (!strcmp(b, "entrar")) { fecha_pilha(); fds_nativo_entra(); }
        else if (!strcmp(b, "sair")) { if (fds_nativo_nossa()) { fecha_pilha(); fds_nativo_sai(); } }
        else if (!strcmp(b, "escalacao")) fds_frente_escala();
        else if (!strcmp(b, "taticas")) fds_frente_taticas();
        else if (!strcmp(b, "repetir")) { fecha_pilha(); fds_nativo_segue(1); }
        else if (!strcmp(b, "som")) som((int)strtol(arg, NULL, 0));
        else if (!strcmp(b, "aperta")) { aperta_b = botao_de(arg, 1); aperta_n = 6; }
        else if (!strcmp(b, "carreira")) { fecha_pilha(); fds_carreira_abre(); }
        else if (!strcmp(b, "selecao")) fds_frente_escolha(arg);
        else if (!strcmp(b, "elencos")) { char *v = strchr(arg, ','); if (v) *v++ = 0; fds_frente_elenco(conta(arg), v ? conta(v) : -1); }
        else if (!strcmp(b, "seguir")) fds_segue();
        else if (!strcmp(b, "camera")) { char c[32]; snprintf(c, sizeof c, "camera %d", conta(arg)); manda(c); }
        else if (!strcmp(b, "ajuste")) { char *ig = strchr(arg, '='), c[48]; if (ig) { *ig = 0; snprintf(c, sizeof c, "%.40s", arg); muda_ajuste(c, conta(ig + 1)); } }
        else if (!strcmp(b, "padrao")) esquece();
        else if (!strcmp(b, "variavel")) { char *ig = strchr(arg, '='); if (ig) { size_t t = (size_t)(ig - arg); int *p; while (t && arg[t - 1] == ' ') t--; int v = conta(ig + 1); if ((p = var_de(arg, t, 1))) *p = v; } }
        else if (!strcmp(b, "se")) { if (!vale(arg)) return; }
        else if (!strcmp(b, "evento")) { char c[64]; int k = 0; for (; arg[k] && k < 60; k++) c[k] = arg[k] == '"' || arg[k] == '\\' ? '\'' : arg[k]; c[k] = 0; fds_evento("menu", "\"nome\":\"%s\"", c); }
        else if (*b) fds_erro("acao desconhecida: %s", b);
    }
}

/* ---- dados das listas ---- */
static int numeros_(const Item *i) { return i->dados && (!strcmp(i->dados, "numeros_a") || !strcmp(i->dados, "numeros_b")); }
static int linhas(const Item *i) { if (cameras_(i)) return fds_camera_quantas() + 1; if (i->dados && fds_partida()) return !strcmp(i->dados, "elenco_a") || !strcmp(i->dados, "elenco_b") ? 23 : numeros_(i) ? fds_hist_linhas(i->dados[8] == 'b') : 0; return i->nlin; }
static const char *celula(const Item *i, int l, int c, char *o, int cap) {
    const char *s; o[0] = 0;
    if (i->dados && fds_partida()) {    /* número, nome, situação */
        int lado = i->dados[numeros_(i) ? 8 : 7] == 'b', vaga = numeros_(i) ? fds_hist_lugar(lado, l) : l, t = r8(TIMES + (uint32_t)lado);
        if (numeros_(i) && c) { fds_hist_celula(lado, l, c, o, cap); return o; }
        if (numeros_(i)) { if (vaga >= 0) texto_jogo(0x80055FF8u + (uint32_t)(t * 23 + vaga) * 10u, o, cap, 10); return o; }
        if (c == 0) snprintf(o, (size_t)cap, "%d", r8(0x80064970u + (uint32_t)(lado * 23 + vaga)) + 1);
        else if (c == 1) texto_jogo(0x80055FF8u + (uint32_t)(t * 23 + vaga) * 10u, o, cap, 10);
        else if (c == 2) for (int k = 1; k < 23; k++) { uint32_t p = fds_jog(k); if (r8(p + J_TIME) == lado && r8(p + J_VAGA) == vaga) { int m = r32(0x800625E8u + (uint32_t)(lado * 23 + vaga) * 4u); snprintf(o, (size_t)cap, "%d%%", m > 0 ? (int)((int64_t)r32(p + J_FOLEGO) * 100 / m) : 0); break; } }
        return o;
    }
    if (l < 0 || l >= i->nlin) return o;
    for (s = i->lin[l].texto; c && s; c--) { s = strchr(s, '\t'); if (s) s++; }
    if (s) { char b[256]; size_t n = strcspn(s, "\t"); if (n > 255) n = 255; memcpy(b, s, n); b[n] = 0; monta(b, o, cap); }
    return o;
}
static int valor_item(const Item *i) { int v = 0; if (i->valor) numero(i->valor, strlen(i->valor), &v); return v; }
static float topo_lista(const Item *i) { return i->tipo == TABELA && i->ncol && i->col[0].titulo[0] ? i->alt : 0; }
static int cabem(const Item *i) { int n = (int)((i->h - topo_lista(i)) / i->alt); return n < 1 ? 1 : n; }

/* ---- controle ---- */
static uint16_t cru[4], preso[4]; static volatile uint32_t apertou, segura;    /* preso: botões que o jogo não vê até serem soltos */
static int repete;
/* cameras.c chama logo depois de o jogo ler um controle: h = ficha dele (segurados, antes, apertados, soltos). 1 = a tela ficou com algum botão */
int fds_menus_controle(int c, uint32_t h) {
    uint16_t v = (uint16_t)r16(h), novo = v & (uint16_t)~cru[c]; int pode = tela_viva() && !fds_pilotando();
    cru[c] = v;
    if (pode && fds_carreira_controle(c, v, novo, !npilha)) { preso[c] = v; w16(h, 0); w16(h + 4, 0); w16(h + 6, 0); return 1; }
    if (pode && fds_frente_controle(v, novo, c)) { segura = 0; preso[c] = v; w16(h, 0); w16(h + 4, 0); w16(h + 6, 0); return 1; }
    if (!npilha && pode && novo) for (int i = 0; i < ntela; i++) if (tela[i].quando == BOTAO_Q && novo & tela[i].qbotao) {
        if (!tela[i].captura && tela[i].aberta) fecha(&tela[i]); else abre(&tela[i]);
        preso[c] |= novo & tela[i].qbotao; novo = 0; break; }
    if (npilha && pode) { apertou |= novo; if (c == 0 || v) segura = v; preso[c] = v; w16(h, 0); w16(h + 4, 0); w16(h + 6, 0); return 1; }
    if (!(preso[c] &= v)) return 0;
    w16(h, v & ~preso[c]); w16(h + 4, r16(h + 4) & ~preso[c]);
    return 1;
}
static void dispara(int q);
static int no_fim;
int fds_menus_no_fim(void) { return no_fim; }
/* Na partida que saiu do nosso menu, a tela do apito espera a cena do jogo: os jogadores deixam o campo e a imagem escurece.
 * nativo.c avisa quando ela acaba. */
static int pendente; static uint32_t pende_q;
int fds_menus_espera(void) { return pendente > 0; }
void fds_menus_cena_acabou(void) { const int q = pendente; pendente = 0; if (q) dispara(q == 2 ? FIM : INTERVALO); }
void fds_menus_apito(int fim) { no_fim = fim; pendente = 1 + (fim != 0); pende_q = fds_quadro(); if (!fds_nativo_nossa()) fds_menus_cena_acabou(); }
void fds_menus_sons(CPUState *cpu) {
    while (nsom) psx_mod_call_guest(cpu, 0x80037000u, cpu->gpr[31], (uint32_t)sons[--nsom], 0, 0, 0); }

static int vizinho(const Tela *t, int d) {                      /* 0 cima, 1 direita, 2 baixo, 3 esquerda */
    const Item *a = &t->it[t->foco]; int melhor = -1, volta_ = -1; float mc = 1e9f, vc = -1e9f;
    if (a->viz[d]) for (int i = 0; i < t->n; i++) if (!strcmp(t->it[i].id, a->viz[d]) && focavel(&t->it[i])) return i;
    float ax = a->x + a->w / 2, ay = a->y + a->h / 2;
    for (int i = 0; i < t->n; i++) {
        const Item *b = &t->it[i]; float dx, dy, p, q, c;
        if (i == t->foco || !focavel(b)) continue;
        dx = b->x + b->w / 2 - ax; dy = b->y + b->h / 2 - ay;
        p = d == 0 ? -dy : d == 1 ? dx : d == 2 ? dy : -dx; q = fabsf(d & 1 ? dy : dx);
        /* sobreposição no outro eixo conta como estar na mesma fila */
        { float s = d & 1 ? (a->h + b->h) / 2 : (a->w + b->w) / 2; q = q < s * .98f ? q * .1f : q; }
        c = p + 3 * q;
        if (p > 1) { if (c < mc) { mc = c; melhor = i; } }
        else if (p < -1 && q < 60 && -p - 3 * q > vc) { vc = -p - 3 * q; volta_ = i; }     /* nada adiante: dá a volta */
    }
    return melhor >= 0 ? melhor : volta_;
}
static void muda_opcao(Item *i, int d, Tela *t) {
    int v = valor_item(i), n = i->nlin;
    if (n) { v = (v - i->min + d + n) % n + i->min; } else { v += d * (i->passo ? i->passo : 1); if (v < i->min) v = i->min; if (v > i->max) v = i->max; }
    if (!i->valor) return;
    if (!strncmp(i->valor, "ajuste:", 7)) muda_ajuste(i->valor + 7, v);
    else { prefere('v', i->valor, v); int *p = var_de(i->valor, strlen(i->valor), 1); if (p) *p = v; }
    som(som_anda); faz(i->muda, t);
    if (n && v - i->min < n) faz(i->lin[v - i->min].acao, t);
}
static void escolheu(Item *i, Tela *t) { int *p = var_de("linha", 5, 1); if (p) *p = i->sel; faz(i->muda, t); }        /* a linha marcada de uma lista vai para a variável "linha" */
static void responde(void) {
    Tela *t = npilha ? pilha[npilha - 1] : NULL; uint32_t b = apertou, s = segura; int d = -1; Item *i;
    apertou = 0;
    if (!t) { repete = 0; return; }
    if (s & 0xF000) { if (++repete >= 20 && (repete - 20) % 5 == 0) b |= s & 0xF000; } else repete = 0;
    if (!b) return;
    if (t->foco >= 0 && !focavel(&t->it[t->foco])) t->foco = -1;
    if (t->foco < 0) for (int k = 0; k < t->n && t->foco < 0; k++) if (focavel(&t->it[k])) t->foco = k;
    if (b & t->bvolta) { som(som_volta); faz(t->volta, t); return; }
    if (t->foco < 0) { if (b & t->bok) faz(t->volta, t); return; }
    i = &t->it[t->foco];
    if (b & B_CIMA) d = 0; else if (b & B_DIR) d = 1; else if (b & B_BAIXO) d = 2; else if (b & B_ESQ) d = 3;
    if (b & t->bok) {
        const char *a = i->acao;
        if (i->tipo == OPCAO) { if (a) { som(som_ok); faz(a, t); } else muda_opcao(i, 1, t); return; }
        if (i->tipo == LISTA && i->sel < i->nlin && i->lin[i->sel].acao && *i->lin[i->sel].acao) a = i->lin[i->sel].acao;
        if (a) { som(som_ok); faz(a, t); }
        return;
    }
    if (d < 0) return;
    if (i->tipo == OPCAO && d & 1) { muda_opcao(i, d == 1 ? 1 : -1, t); return; }
    if ((i->tipo == LISTA || i->tipo == TABELA) && !(d & 1)) {
        int n = linhas(i), k = i->sel + (d ? 1 : -1);
        if (k >= 0 && k < n) { i->sel = k; som(som_anda); escolheu(i, t); return; }
        if (n > 1 && vizinho(t, d) < 0) { i->sel = k < 0 ? n - 1 : 0; som(som_anda); escolheu(i, t); return; }
    }
    { int k = vizinho(t, d); if (k >= 0 && k != t->foco) { t->foco = k; som(som_anda); olha(t); } }
}

/* ---- desenho ---- */
static Cor mistura(Cor a, Cor b, float t) {
    Cor o = 0; for (int s = 0; s < 32; s += 8) { float x = (float)(a >> s & 255), y = (float)(b >> s & 255); o |= (Cor)(x + (y - x) * t + .5f) << s; }
    return o;
}
static void linha_txt(const Item *i, const char *s, float x, float y, float w, int alinha, Cor cor) {
    float l = alinha ? tela_largura(i->fonte, i->tam, s) : 0;
    tela_texto(i->fonte, i->tam, alinha == 1 ? x + (w - l) / 2 : alinha == 2 ? x + w - l : x, y, cor, s);
}
static float paragrafo(const Item *i, const char *txt, Cor cor, float y) {     /* devolve onde acabou */
    char b[600]; const char *s = txt;
    while (s) {
        const char *f = strchr(s, '\n'); size_t n = f ? (size_t)(f - s) : strlen(s);
        if (n > 599) n = 599;
        memcpy(b, s, n); b[n] = 0;
        if (i->quebra) for (char *p = b; ; ) {                  /* corta no último espaço que ainda cabe */
            char *c = NULL, *e = p, g;
            if (tela_largura(i->fonte, i->tam, p) <= i->w) { linha_txt(i, p, i->x, y, i->w, i->alinha, cor); break; }
            while ((e = strchr(e, ' '))) { float l; *e = 0; l = tela_largura(i->fonte, i->tam, p); *e = ' '; if (l > i->w) break; c = e++; }
            if (!c) c = strchr(p, ' ');
            if (!c) { linha_txt(i, p, i->x, y, i->w, i->alinha, cor); break; }
            g = *c; *c = 0; linha_txt(i, p, i->x, y, i->w, i->alinha, cor); *c = g; p = c + 1; y += i->tam * 1.2f;
        } else linha_txt(i, b, i->x, y, i->w, i->alinha, cor);
        y += i->tam * 1.2f; s = f ? f + 1 : NULL;
    }
    return y;
}
static void escudo_(int time, float x, float y, float l) {      /* a imagem do clube, ou um escudo simples com as cores dele */
    const FdsClube *c = fds_clube(time); int w = 1, h = 1; float e;
    if (c->img >= 0 && tela_imagem_tam(c->img, &w, &h) && w && h) { e = l / (float)(w > h ? w : h); tela_img(c->img, x + (l - (float)w * e) / 2, y + (l - (float)h * e) / 2, (float)w * e, (float)h * e, 0xFFFFFFFFu, 0); return; }
    tela_ret(x + l * .06f, y, l * .88f, l, c->cor1, c->cor1, l * .3f, l * .07f, c->cor2);
    e = l * .3f; if (l >= 26) tela_texto(1, e, x + (l - tela_largura(1, e, c->sigla)) / 2, y + (l - e) / 2, c->cor2, c->sigla);
}
static void desenha_item(Item *i, int foco) {
    char b[600]; Cor cor, f1, f2, cb; float ty = i->y + (i->h - i->tam) / 2;
    i->aceso += ((foco ? 1.f : 0.f) - i->aceso) * .35f; if (fabsf(i->aceso - (float)foco) < .01f) i->aceso = (float)foco;
    cor = mistura(i->cor, i->fcor, i->aceso); f1 = mistura(i->fundo, i->ffundo, i->aceso); f2 = mistura(i->fundo2, i->ffundo2, i->aceso); cb = mistura(i->cborda, i->fborda, i->aceso);
    if (i->tipo == LISTA || i->tipo == TABELA) { f1 = i->fundo; f2 = i->fundo2; cb = i->cborda; }
    if (i->tipo != IMAGEM && i->tipo != ESCUDO) tela_ret(i->x, i->y, i->w, i->h, f1, f2, i->raio, i->borda, cb);
    switch (i->tipo) {
    case TEXTO: { float s = 0; monta(i->texto, b, sizeof b); if (i->vertical) s = (i->h - (paragrafo(i, b, 0, i->y) - i->y)) * (i->vertical == 1 ? .5f : 1); paragrafo(i, b, cor, i->y + s); break; }
    case BOTAO: linha_txt(i, monta(i->texto, b, sizeof b), i->x + 16, ty, i->w - 32, i->alinha, cor); break;
    case IMAGEM: {
        int w, h; float x = i->x, y = i->y, lw = i->w, lh = i->h;
        if (!i->ajusta && tela_imagem_tam(i->img, &w, &h) && w && h) {   /* inteira, sem esticar */
            float e = lw / w < lh / h ? lw / w : lh / h; x += (lw - w * e) / 2; y += (lh - h * e) / 2; lw = w * e; lh = h * e;
        }
        tela_img(i->img, x, y, lw, lh, i->cor, i->raio);
        break; }
    case ESCUDO: { const float l = i->w < i->h ? i->w : i->h; escudo_(valor_item(i), i->x + (i->w - l) / 2, i->y + (i->h - l) / 2, l); break; }
    case BARRA: {
        float p = i->max > i->min ? (float)(valor_item(i) - i->min) / (float)(i->max - i->min) : 0;
        p = p < 0 ? 0 : p > 1 ? 1 : p;
        tela_corta(i->x + i->borda, i->y + i->borda, (i->w - 2 * i->borda) * p, i->h - 2 * i->borda);
        tela_ret(i->x + i->borda, i->y + i->borda, i->w - 2 * i->borda, i->h - 2 * i->borda, i->cheio, i->cheio, i->raio - i->borda > 0 ? i->raio - i->borda : 0, 0, 0); tela_solta();
        if (*i->texto) linha_txt(i, monta(i->texto, b, sizeof b), i->x, ty, i->w, 1, cor);
        break; }
    case OPCAO: {
        int v = valor_item(i), k = v - i->min; char n[24];
        linha_txt(i, monta(i->texto, b, sizeof b), i->x + 16, ty, i->w, 0, cor);
        if (i->nlin) monta(k >= 0 && k < i->nlin ? i->lin[k].texto : "", b, sizeof b); else { snprintf(n, sizeof n, "%d", v); snprintf(b, sizeof b, "%s", n); }
        linha_txt(i, b, i->x + i->w * .55f, ty, i->w * .45f - 16, 1, cor);
        if (i->aceso > 0) { Cor s = (cor & ~255u) | (Cor)((cor & 255) * i->aceso); linha_txt(i, "\xE2\x80\xB9", i->x + i->w * .55f, ty, 40, 0, s); linha_txt(i, "\xE2\x80\xBA", i->x + i->w - 56, ty, 40, 2, s); }
        break; }
    case LISTA: case TABELA: {
        int n = linhas(i), c = cabem(i); float y0 = i->y + topo_lista(i), dy = (i->alt - i->tam) / 2;
        if (i->sel >= n) i->sel = n ? n - 1 : 0;
        if (i->sel < i->topo) i->topo = i->sel;
        if (i->sel >= i->topo + c) i->topo = i->sel - c + 1;
        if (i->topo > n - c) i->topo = n > c ? n - c : 0;
        i->rola += ((float)i->topo - i->rola) * .35f; if (fabsf(i->rola - (float)i->topo) < .01f) i->rola = (float)i->topo;
        if (topo_lista(i) > 0) { float x = i->x + 12; for (int k = 0; k < i->ncol; k++) { linha_txt(i, i->col[k].titulo, x, i->y + dy, i->col[k].larg - 12, i->col[k].alinha, mistura(i->cor, i->cor & ~255u, .35f)); x += i->col[k].larg; } }
        tela_corta(i->x, y0, i->w, i->alt * (float)c);
        for (int l = (int)i->rola; l < n && l <= (int)i->rola + c; l++) {
            float y = y0 + ((float)l - i->rola) * i->alt; int s = l == i->sel; Cor k = s ? mistura(i->cor, i->fcor, i->aceso) : i->cor;
            if (l & 1 && i->listra) tela_ret(i->x, y, i->w, i->alt, i->listra, i->listra, 0, 0, 0);
            if (s && i->aceso > 0) { Cor q = mistura(i->ffundo & ~255u, i->ffundo, i->aceso), r = mistura(i->ffundo2 & ~255u, i->ffundo2, i->aceso); tela_ret(i->x, y, i->w, i->alt, q, r, i->raio, 0, 0); }
            if (i->tipo == LISTA) linha_txt(i, cameras_(i) ? fds_camera_nome(l) : monta(i->lin[l].texto, b, sizeof b), i->x + 16, y + dy, i->w - 32, i->alinha, k);
            else { float x = i->x + 12; for (int m = 0; m < i->ncol; m++) { linha_txt(i, celula(i, l, m, b, sizeof b), x, y + dy, i->col[m].larg - 12, i->col[m].alinha, k); x += i->col[m].larg; } }
        }
        tela_solta();
        if (n > c) { float a = i->alt * (float)c, t = a * (float)c / (float)n; tela_ret(i->x + i->w - 5, y0 + a * i->rola / (float)n, 4, t, 0xFFFFFF66u, 0xFFFFFF66u, 2, 0, 0); }
        break; }
    default: break;
    }
}
static void desenha(void) {
    static int vazia = 1; int alguma = 0, conv, av; Tela *t;
    int ntempo = 0; const int capa = fds_nativo_cobre(); int forca[4], de[4], algum_f = 0; const int faixa = fds_faixa_ativa();
    if (fds_carreira_ocupa() || fds_frente_ocupa()) { vazia = 0; return; }
    conv = !npilha && fds_carreira_convida(); av = fds_tatica_aviso() && fds_partida();
    for (int i = 0; i < ntela; i++) { float alvo = (float)vista(&tela[i]), p = tela[i].dur > 0 && tela[i].trans ? 1000.f / 60 / (float)tela[i].dur : 1; t = &tela[i];
        t->ani = t->ani < alvo ? (t->ani + p > 1 ? 1 : t->ani + p) : t->ani > alvo ? (t->ani - p < 0 ? 0 : t->ani - p) : t->ani; alguma |= t->ani > 0; }
    if (fds_nativo_nossa()) for (int i = 0; i < npilha; i++) ntempo |= pilha[i]->quando == INTERVALO || pilha[i]->quando == FIM;
    for (int c = 0; c < 4; c++) algum_f |= forca[c] = fds_partida() && !faixa ? fds_passe_forca(c, &de[c]) : 0;
    algum_f |= faixa;
    if (!alguma && !conv && !capa && !av && !algum_f && vazia) return;
    if (vazia) tela_liga();
    vazia = !alguma && !conv && !capa && !av && !algum_f;
    tela_comeca(); if (faixa) fds_faixa_desenha(); if (av) fds_frente_aviso();
    for (int c = 0; c < 4; c++) if (forca[c] > 0) {     /* força do passe: barra em cima do nome de quem está com a bola */
        float x = de[c] < 12 ? 78.f : 936.f; tela_ret(x, 600, 252, 12, 0x15181CE0u, 0x15181CE0u, 6, 0, 0);
        tela_ret(x + 2, 602, 8 + 240 * forca[c] / 100.f, 8, 0xFFFFFFFFu, 0xFFFFFFFFu, 4, 0, 0);
    }
    if (capa) { tela_muda(0, 0, 1, 1); tela_ret(-4000, -4000, 9280, 8720, 0x15181CFFu, 0x15181CFFu, 0, 0, 0); tela_texto(0, 26, 640 - tela_largura(0, 26, "Carregando") / 2, 628, 0xFFFFFFB0u, "Carregando"); }
    for (int feita = 0;;) {             /* da mais antiga para a mais nova; os painéis ficam embaixo */
        Tela *m = NULL; float e, r, dx = 0, dy = 0, z = 1, a = 1;
        for (int i = 0; i < ntela; i++) { int o = tela[i].ordem + (tela[i].captura ? 1 << 24 : 0); if (tela[i].ani > 0 && o > feita && (!m || o < m->ordem + (m->captura ? 1 << 24 : 0))) m = &tela[i]; }
        if (!m) break;
        feita = m->ordem + (m->captura ? 1 << 24 : 0);
        if (m->quando == PARTIDA && ntempo) continue;      /* a tela do intervalo e a do fim já trazem o placar */
        if (capa && m->quando == PARTIDA) continue;        /* saindo: o placar não fica por cima da capa */
        e = m->ani; r = (1 - e) * (1 - e) * (1 - e);            /* chega rápido e assenta */
        switch (m->trans) {
        case ESMAECE: a = e; break;
        case ESQUERDA: dx = -r * TELA_L; a = e * 3; break;
        case DIREITA: dx = r * TELA_L; a = e * 3; break;
        case CIMA: dy = -r * TELA_A; a = e * 3; break;
        case BAIXO: dy = r * TELA_A; a = e * 3; break;
        case CRESCE: z = 1 - .12f * r; a = e; break;
        default: break;
        }
        tela_muda(0, 0, 1, a); tela_ret(-4000, -4000, 9280, 8720, m->fundo, m->fundo, 0, 0, 0);    /* cobre a janela toda, até fora do 16:9 */
        tela_muda(dx, dy, z, a);
        for (int i = 0; i < m->n; i++) if (vale(m->it[i].se)) desenha_item(&m->it[i], npilha && pilha[npilha - 1] == m && m->foco == i);
    }
    tela_muda(0, 0, 1, 1); if (conv) fds_carreira_convite();
    tela_termina();
}

/* ---- quando abrir ---- */
int fds_menus_tem_antes(void) { for (int i = 0; i < ntela; i++) if (tela[i].quando == ANTES) return 1; return 0; }
int fds_menus_abre_fim(void) { no_fim = 1; pendente = 0; dispara(FIM); return npilha > 0; }
static void dispara(int q) { for (int i = 0; i < ntela; i++) if (tela[i].quando == q) abre(&tela[i]); }
static int aperta(const PSXModPadFrame *e, PSXModPadOutput *s) { (void)e; if (aperta_n < 1 || aperta_b < 0) return 0; s->buttons &= (uint16_t)~(1u << aperta_b); return 1; }
static void anda_botao(void) {           /* aperta por quem joga: ações "aperta" e "seguir", e a volta da carreira ao menu */
    static int ligado; static const PSXModPadTransform pt = { sizeof pt, 0xF, PSX_MOD_PAD_DUALSHOCK, aperta };
    if (segue && fds_nativo_nossa()) segue = 0;
    if (segue && !npilha) {
        if (!--segue || fds_no_menu() || (r8(FASE) == 6 && fds_partida() && r8(SUBFASE) != 10)) segue = 0;
        else if (segue % 40 == 0) {
            aperta_b = 3; aperta_n = 5;
            /* a pergunta do fim do amistoso ("jogar mais uma"): escolhe a segunda linha, que volta ao menu */
            if (r8(FASE) == 6 && r8(SUBFASE) == 10 && r8(0x8007550B) == 0x1E && r8(0x80075509) == 1) { w8(0x8007550A, 1); aperta_b = 13; }
        }
    }
    if (aperta_n > 0 && !npilha) { if (!ligado) { psx_mod_set_pad_transform(0, &pt); ligado = 1; } aperta_n--; }
    else if (ligado) { psx_mod_set_pad_transform(0, NULL); ligado = 0; }
}
static void quadro(void) {
    static int menu, part, gols, leva, meio;
    int m, p, g, trava_ = 0;
    anda_botao();
    if (pendente && fds_quadro() - pende_q > 30) {      /* a cena foi embora sem avisar: nada fica para trás */
        if (r8(FASE) != 6 || r8(SUBFASE) != 10) pendente = 0; else if (fds_quadro() - pende_q > 60 * 40) fds_menus_cena_acabou();
    }
    if (!ntela) { desenha(); return; }
    m = fds_no_menu() && !fds_pilotando(); p = fds_partida() && r8(FASE) == 6 && r32(RELOGIO) > 0; g = p ? r8(GOLS) + r8(GOLS + 1) : 0;
    { static int antes; const int a = fds_nativo_antes(); if (a && !npilha && !fds_frente_ocupa()) dispara(ANTES); if (!a && antes) for (int i = 0; i < ntela; i++) if (tela[i].quando == ANTES) fecha(&tela[i]); antes = a; }
    if (leva != (fds_pilotando() || fds_nativo_cobre() == 1)) { leva = !leva; if (leva) dispara(CARREGANDO); else for (int i = 0; i < ntela; i++) if (tela[i].quando == CARREGANDO) fecha(&tela[i]); }
    if (m && (!menu || (fds_nativo() && !npilha && !fds_frente_ocupa() && !fds_carreira_ocupa()))) dispara(MENU);
    if (!m && menu) for (int i = 0; i < ntela; i++) if (tela[i].quando == MENU) fecha(&tela[i]);
    if (p && !part) { dispara(PARTIDA); }
    else if (p && refeito) for (int i = 0; i < ntela; i++) if (tela[i].quando == PARTIDA && !tela[i].captura) abre(&tela[i]);   /* o placar volta depois de editar no Studio */
    if (p) refeito = 0;
    if (!p && part && !fds_partida()) for (int i = 0; i < ntela; i++) if (tela[i].quando == PARTIDA && !tela[i].captura) fecha(&tela[i]);
    if (p && g > gols && r8(TEMPO) == meio) dispara(GOL);   /* na troca de lado o jogo soma o placar de novo */
    menu = m; if (p || !fds_partida()) part = p; if (p) { gols = g; meio = r8(TEMPO); }
    for (int i = 0; i < ntela; i++) {
        Tela *t = &tela[i];
        if (t->quando == SEMPRE && !t->aberta) abre(t);
        if (t->aberta && t->some && fds_quadro() - t->desde > (uint32_t)t->some * 60 / 1000) fecha(t);
    }
    if (m && npilha) w16(0x80075914u, 0);   /* o jogo conta 90 s sem botão e vai para a demonstração, e não vê os botões das nossas telas */
    guarda_times();
    prefere_quadro();
    responde();
    /* a partida para enquanto a tela de cima pedir: o jogo fica no estado de pausa dele, sem o menu de pausa */
    for (int i = 0; i < npilha; i++) trava_ |= pilha[i]->pausa;
    trava_ |= fds_nativo_ocupa();
    if (fds_nativo_ocupa() == 2) segurei = passou = 0;
    else if (fds_partida() && r8(FASE) == 6) {
        if (trava_ && !r8(PARADA) && tela_viva()) { w8(PARADA, 1); segurei = 1; }
        if (!trava_ && segurei) { segurei = 0; if (!passou) w8(PARADA, 0); }
        if (!r8(PARADA)) passou = 0;
    } else segurei = passou = 0;
    desenha();
}
void fds_som(int n) { som(n); }
void fds_segue(void) { pendente = 0; fecha_pilha(); if (fds_nativo_nossa()) fds_nativo_segue(2); else segue = 60 * 40; }
void fds_aperta(int botao) { aperta_b = botao; aperta_n = 5; }
int fds_seguindo(void) { return segue > 0; }
int fds_menu_aberto(void) { return npilha > 0; }
static int menu_pausa(CPUState *cpu) {  /* menu de pausa do jogo: some enquanto uma tela do projeto estiver no lugar dele */
    if (!ntela) return 0;
    if (fds_nativo_pausa(cpu)) return 1;
    if (!fds_partida() || r8(FASE) != 6) return 0;                /* o mesmo menu serve à tela antes da partida */
    if (!segurei && !passou && !npilha && r8(PARADA) && r8(0x80075787u) == 0 && tela_viva())
        for (int i = 0; i < ntela; i++) if (tela[i].quando == PAUSA) { abre(&tela[i]); tela[i].pausa = 1; segurei = 1; break; }
    return segurei;
}

/* ---- placar original ---- */
/* O jogo monta o placar e o relógio de novo a cada quadro, nesta ordem: a chapa (96 x 10) e depois os números, os escudos
 * e o tempo, na faixa do alto. Com o placar do projeto na tela, essas figuras viram "nada" antes de ir para a GPU. */
static uint32_t le_ot(uint32_t a) { return psx_mod_read_word(0x80000000u | (a & (a & 0x800000u ? 0xFFFFFCu : 0x1FFFFCu))); }
static void apaga_ot(uint32_t a, int n) {
    static const uint32_t nada[4];
    if (a & 0x800000u) psx_mod_write_gpu_draw_memory(0x80000000u | (a & 0xFFFFFC), nada, 4 * (uint32_t)n);
    else for (int i = 0; i < n; i++) w32(0x80000000u | ((a + 4 * i) & 0x1FFFFC), 0);
}
static int lista_desenho(CPUState *cpu) {   /* GsDrawOt */
    int some = 0, achou = 0; uint32_t ot; fds_faixa_lista(r32(cpu->gpr[4] + 16));
    for (int i = 0; i < ntela; i++) some |= tela[i].semplacar && (tela[i].aberta || tela[i].ani > 0);
    if (!some || !fds_partida() || r8(FASE) != 6) return 0;
    ot = r32(cpu->gpr[4] + 16);
    for (int i = 0; i < 20000; i++) {
        uint32_t t = le_ot(ot), n = t >> 24, a = ot + 4;
        if (n) for (uint32_t k = 0; k + 3 <= n;) {
            uint32_t c = le_ot(a + 4 * k), o = c >> 26, p, q; int liso = o == 0x60 >> 2, x, y, l, h;
            if (c >> 24 == 0xE1 || !c) { k++; continue; }
            if ((!liso && o != 0x64 >> 2) || k + (liso ? 3 : 4) > n) break;
            p = le_ot(a + 4 * k + 4); q = le_ot(a + 4 * k + (liso ? 8 : 12)); x = (int16_t)p; y = (int16_t)(p >> 16); l = q & 0x3FF; h = q >> 16 & 0x1FF;
            if (!liso && le_ot(a + 4 * k + 8) >> 16 == 0x7C40 && q == 0x000A0060u) achou = 1;
            if (achou && y >= -104 && y + h <= -88 && ((x >= -218 && x + l <= -118) || (x >= 110 && x + l <= (liso ? 250 : 206)))) apaga_ot(a + 4 * k, liso ? 3 : 4);
            k += liso ? 3 : 4;
        }
        if ((t & 0xFFFFFF) == 0xFFFFFF) break;
        ot = t & 0xFFFFFF;
    }
    return 0;
}
static void zera(void) { for (int i = 0; i < ntela; i++) tela[i].aberta = 0; npilha = 0; segurei = passou = segue = pendente = 0; nsom = 0; memset(cru, 0, sizeof cru); memset(preso, 0, sizeof preso); if (ntela) tela_liga(); }

static int comando(const char *a, char *r, int cap) {
    if (!strcmp(a, "telas")) {
        const Tela *t = npilha ? pilha[npilha - 1] : NULL;
        int n = snprintf(r, cap, "{\"viva\":%d,\"foco\":\"%s\",\"pilha\":[", tela_viva(), t && t->foco >= 0 ? t->it[t->foco].id : "");
        for (int i = 0; i < npilha; i++) n += snprintf(r + n, cap - n, "%s\"%s\"", i ? "," : "", pilha[i]->id);
        n += snprintf(r + n, cap - n, "],\"telas\":[");
        for (int i = 0; i < ntela && n < cap - 60; i++) n += snprintf(r + n, cap - n, "%s\"%s\"", i ? "," : "", tela[i].id);
        return n + snprintf(r + n, cap - n, "]}");
    }
    if (!strncmp(a, "tela ", 5)) {
        Tela *t = acha_tela(a + 5);
        if (!strcmp(a + 5, "fechar")) { fecha_pilha(); for (int i = 0; i < ntela; i++) fecha(&tela[i]); return snprintf(r, cap, "{\"tela\":\"\"}"); }
        if (!t) return snprintf(r, cap, "{\"erro\":\"nao existe\"}");
        fecha_pilha(); abre(t);
        return snprintf(r, cap, "{\"tela\":\"%s\",\"viva\":%d}", t->id, tela_viva());
    }
    if (!strncmp(a, "acao ", 5)) { faz(a + 5, npilha ? pilha[npilha - 1] : NULL); return snprintf(r, cap, "{\"acao\":1}"); }
    if (!strncmp(a, "valor ", 6)) return snprintf(r, cap, "{\"valor\":%d}", conta(a + 6));
    return 0;
}

PSX_MOD_CONSTRUCTOR(registra_fds_menus) {
    FDS_TROCA("menu de pausa", 0x8002CDC0u, menu_pausa, 0x27BDFFA8u, 0xAFB20040u, 0xAFB40048u, 0x3C148007u);
    FDS_TROCA("placar original", 0x8003FD6Cu, lista_desenho, 0x27BDFFE8u, 0xAFBF0010u, 0x8C840010u, 0x0C00E56Bu);
}
const FdsModulo fds_menus = { "menus", carrega, quadro, zera, comando };
