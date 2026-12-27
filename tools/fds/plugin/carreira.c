/* Carreira dentro do jogo: as telas, a partida de verdade e o arquivo salvo.
 *
 * As regras moram em carreira_mundo.c. Aqui: abre do menu principal, desenha com tela.h, lê o controle,
 * e no dia do jogo empresta aos dois times do Amistoso os elencos, números e formações da carreira,
 * joga, lê gols, cartões e quem entrou, e devolve tudo ao mundo. docs/runtime/carreira.md */
#include "fds.h"
#include "tela.h"
#include "carreira_mundo.h"
#include "historico.h"
#include "comissao.h"
#include "taticas.h"
#include "motor_jogo.h"
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/* ---- telas e estado ---- */
enum { FECHADA, INICIO, CLUBES, CENTRAL, ELENCO, ESCALA, MERCADO, PROPOSTAS, BASE, TABELAS, JOGOS, FINANCAS, METAS, NUMEROS, NOTICIAS, CONVITES, PLACAR, VIRADA, PARTIDA, COMISSAO, NTELA };
static const char *const TELA_ID[NTELA] = { "", "inicio", "clubes", "central", "elenco", "escalacao", "mercado", "propostas", "base", "tabelas", "jogos", "financas", "objetivos", "estatisticas", "noticias", "convites", "placar", "virada", "partida", "comissao" };
enum { SEM, P_JOG, P_OFERTA, P_MSG, P_SIM, P_JOGO, P_NUM };            /* janelas por cima da tela */
enum { Q_DISPENSA, Q_APAGA, Q_VENDE, Q_ASSUME };                 /* o que a pergunta confirma */

static Mundo *M; static uint8_t *dados; static uint32_t ndados; static int tem, bt_abre, T, P, volta_t, sujo, vaga_salva, ensaio, quer_, quer_n;
static struct { int sel, topo; } L[NTELA];
static int aba[NTELA], sub[NTELA];                              /* abas e subdivisões de cada tela */
static volatile uint32_t apertou, segura; static int repete;
static int andando; static char aviso[160]; static uint32_t aviso_ate;
static int pj, ac[6], nac, acs;                                  /* janela do jogador */
static int of_v, of_s, of_a, of_nova;                            /* oferta: valor, salário, anos */
static char pm_t[48], pm_x[200], ps_x[200]; static int ps_q, ps_a, pm_volta, pjogo;
static int marcado = -1;                                         /* escalação: primeiro da troca */
static int16_t mk[MAXJ]; static int nmk, mk_ordem, mk_filtro, mk_velho;
static struct { int tem, ano, dia, pos; char clube[32], comp[40]; } slot[3];
#define CL(i) (&M->c[i])
#define EU M->usuario

/* ---- desenho ---- */
#define BRANCO 0xF2F5FAFFu
#define CINZA 0x9AA8BFFFu
#define FRACO 0x66748CFFu
#define PAINEL 0x182235FFu
#define LINHA_ 0x26344DFFu
#define VERDE 0x3DDC84FFu
#define AMARELO 0xFFC857FFu
#define VERMELHO 0xFF6B6BFFu
#define AZUL 0x5AB0FFFFu
#define ESCURO 0x0B1220FFu
static Cor rgb(uint32_t c) { return c << 8 | 255; }
/* Visual retrô: as mesmas telas, com as cores, os cantos retos e as letras dos menus do projeto. */
static int retro, azul_, letra_[2] = { 0, 1 };
/* Visual claro: o mesmo dos menus de frente.c (papel, painéis brancos, linha escolhida em preto, rodapé preto).
 * escuro_ diz que o trecho está sobre preto ou sobre uma cor cheia: ali as letras continuam claras. */
static int claro, escuro_;
#define TAM(normal, no_claro) (claro ? (no_claro) : (normal))
static Cor cor_(Cor c) {
    static const struct { Cor de, para; } t[] = { { PAINEL, 0x0C2252FF }, { LINHA_, 0x2A56A8FF }, { ESCURO, 0x040817FF }, { 0x101A2EFF, 0x0E1A50FF }, { 0x0E1728FF, 0x071235FF }, { 0x141D2EFF, 0x091840FF },
        { 0x121A29FF, 0x061233FF }, { 0x131C2CFF, 0x071538FF }, { 0x131C2EFF, 0x071538FF }, { 0x1B2740FF, 0x0F2B66FF }, { 0x25405FFF, 0x2F7BE6FF }, { 0x1E3450FF, 0x123C93FF }, { 0x1A2E48FF, 0x123C93FF }, { 0x111A2BF0, 0x0C2660F0 }, { CINZA, 0xB9C6E4FF }, { FRACO, 0x7C93C4FF }, { AMARELO, 0xFFD84AFF } };
    static const struct { Cor de, para; } k[] = { { BRANCO, 0x15181CFF }, { CINZA, 0x5F656CFF }, { FRACO, 0x7A8079FF }, { PAINEL, 0xFFFFFFFF }, { LINHA_, 0xD3D6CFFF }, { VERDE, 0x1C7A45FF }, { AMARELO, 0x96650BFF }, { VERMELHO, 0xB33A3AFF }, { AZUL, 0x2F6FB8FF }, { 0xFFD700FF, 0x96650BFF },
        { ESCURO, 0xE9EBE6FF }, { 0x101A2EFF, 0xE9EBE6FF }, { 0x121A29FF, 0xFFFFFFFF }, { 0x131C2CFF, 0xFFFFFFFF }, { 0x131C2EFF, 0xFFFFFFFF }, { 0x1B2740FF, 0xFFFFFFFF }, { 0x141D2EFF, 0xF1F2EEFF }, { 0x5A4A1AFF, 0xFFE9A8FF }, { 0x46526AFF, 0xA3A89FFF }, { 0x060A12C0, 0x0A0D10B0 } };
    static const struct { Cor de, para; } e[] = { { BRANCO, 0xFFFFFFFF }, { CINZA, 0xD3D6CFFF }, { FRACO, 0xA3A89FFF }, { LINHA_, 0x343A42FF }, { ESCURO, 0x15181CFF } };
    if (claro) {
        if (c == 0x25405FFF || c == 0x1E3450FF || c == 0x1A2E48FF) return 0x15181CFFu;
        if (escuro_) { for (int i = 0; i < (int)(sizeof e / sizeof *e); i++) if (e[i].de == c) return e[i].para; }
        else for (int i = 0; i < (int)(sizeof k / sizeof *k); i++) if (k[i].de == c) return k[i].para;
        return c;
    }
    if (retro) for (int i = 0; i < (int)(sizeof t / sizeof *t); i++) if (t[i].de == c) return t[i].para;
    return c;
}
static void ret_(float x, float y, float w, float h, Cor a, Cor b, float r, float bo, Cor cb) {
    if (retro) {
        if (r * 2 != w || w > 24) r = 0;
        if (bo > 0 && cb == VERDE) cb = 0xF4F6FFFFu;
        if ((azul_ = a == VERDE && w >= 100 && h > 24)) { a = 0x25405FFFu; b = 0x1E3450FFu; bo = 2; cb = 0xF4F6FFFFu; }   /* botão em foco: letra branca */
        if (a == PAINEL && bo <= 0 && w > 300 && h >= 100) { bo = 2; cb = 0x2A7BE4FFu; }
    }
    if (claro) { if ((r * 2 != w || w != h) && !(escuro_ && h == 22 && w != 46)) r = 0; if (a == 0x25405FFF) bo = 0; }
    tela_ret(x, y, w, h, cor_(a), cor_(b), r, bo, cor_(cb));
}
static float larg_(int f, float t, const char *s) { return tela_largura(letra_[f & 1], t, s); }
static float texto_(int f, float t, float x, float y, Cor c, const char *s) { return tela_texto(letra_[f & 1], t, x, y, azul_ && c == ESCURO ? BRANCO : claro && !escuro_ && c == ESCURO ? 0xFFFFFFFFu : cor_(c), s); }
#define tela_ret ret_
#define tela_largura larg_
#define tela_texto texto_
/* cor da competição para letra: clareada nos fundos escuros, escurecida no papel */
static Cor cor_comp(uint32_t c) {
    int l = (int)((c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255)) / 10;
    if (!claro) return rgb(c | 0x606060);
    if (l <= 95) return rgb(c & 0xFFFFFF);
    return rgb((uint32_t)((int)(c >> 16 & 255) * 95 / l) << 16 | (uint32_t)((int)(c >> 8 & 255) * 95 / l) << 8 | (uint32_t)((int)(c & 255) * 95 / l));
}
static char *q_(void) { static char b[24][200]; static int i; return b[i = (i + 1) % 24]; }
static const char *f_(const char *f, ...) { char *b = q_(); va_list a; va_start(a, f); vsnprintf(b, 200, f, a); va_end(a); return b; }
static const char *din(int v) { char *b = q_(); return cm_milhares(v, b, 200); }
static const char *cabe(int f, float t, const char *s, float w) {     /* corta com reticências sem partir uma letra */
    char *b; size_t n;
    if (tela_largura(f, t, s) <= w) return s;
    b = q_(); snprintf(b, 196, "%s", s); n = strlen(b);
    while (n) { do n--; while (n && (b[n] & 0xC0) == 0x80); while (n && b[n - 1] == ' ') n--; strcpy(b + n, "\xE2\x80\xA6"); if (tela_largura(f, t, b) <= w) break; }
    return b;
}
static void te(int f, float t, float x, float y, Cor c, const char *s) { tela_texto(f, t, x, y, c, s); }
static void td(int f, float t, float x, float y, Cor c, const char *s) { tela_texto(f, t, x - tela_largura(f, t, s), y, c, s); }
static void tc(int f, float t, float x, float y, Cor c, const char *s) { tela_texto(f, t, x - tela_largura(f, t, s) / 2, y, c, s); }
static void cx(float x, float y, float w, float h, Cor c, float r) { tela_ret(x, y, w, h, c, c, r, 0, 0); }
static void barra(float x, float y, float w, int v, Cor c) { v = v < 0 ? 0 : v > 100 ? 100 : v; cx(x, y, w, 6, LINHA_, 3); if (v > 2) cx(x, y, w * (float)v / 100, 6, c, 3); }
static Cor tom(int v) { return v >= 70 ? VERDE : v >= 45 ? AMARELO : VERMELHO; }
static void tri(float x, float y, float l, int d, Cor c) {     /* setas e o botão triângulo: 0 cima, 1 direita, 2 baixo, 3 esquerda */
    int n = 8; for (int i = 0; i < n; i++) { float a = l / (float)n, p = l * (float)(i + 1) / (float)n; if (d & 1) cx(x + (d == 1 ? l - (float)(i + 1) * a : (float)i * a), y + (l - p) / 2, a + .3f, p, c, 0); else cx(x + (l - p) / 2, y + (d ? l - (float)(i + 1) * a : (float)i * a), p, a + .3f, c, 0); }
}
static float botao_(float x, float y, char b) {                 /* devolve a largura */
    switch (b) {
    case 'O': tela_ret(x, y + 3, 20, 20, 0, 0, 10, 3, 0xFF7A8AFF); return 20;
    case 'X': if (claro) { for (int i = 0; i < 28; i++) { const float a = (float)i * .5f; cx(x + 3 + a, y + 6 + a, 3, 2.4f, 0x8FB6FFFF, 0); cx(x + 16.5f - a, y + 6 + a, 3, 2.4f, 0x8FB6FFFF, 0); } return 20; } tc(1, 30, x + 10, y - 2, 0x8FB6FFFF, "\xC3\x97"); return 20;
    case 'Q': tela_ret(x + 1, y + 4, 18, 18, 0, 0, 2, 3, 0xF29BE0FF); return 20;
    case 'T': tri(x + 1, y + 4, 18, 0, 0x5FE0B5FF); return 20;
    case 'L': case 'S': { const char *s = b == 'L' ? "L1 R1" : "Start"; float w = tela_largura(1, 16, s) + 14; tela_ret(x, y + 2, w, 22, LINHA_, LINHA_, 6, 0, 0); te(1, 16, x + 7, y + 5, BRANCO, s); return w; }
    case 'H': tri(x, y + 6, 13, 3, BRANCO); tri(x + 18, y + 6, 13, 1, BRANCO); return 31;
    default: return 0;
    }
}
static void dicas(const char *s) {                              /* "O Abrir|X Voltar" */
    float x = 48; const float d = TAM(0.f, 2.f), v = TAM(28.f, 30.f);
    if (claro) { escuro_ = 1; cx(-4000, 668, 9280, 3000, 0x15181CFF, 0); } else cx(0, 672, TELA_L, 48, 0x0E1728FF, 0);
    while (s && *s) { const char *f = strchr(s, '|'); char b[64]; int n = f ? (int)(f - s) : (int)strlen(s); snprintf(b, sizeof b, "%.*s", n, s); x += botao_(x, 683 - d, b[0]) + 8; te(0, 20, x, 685 - d, TAM(CINZA, BRANCO), b + 2); x += tela_largura(0, 20, b + 2) + v; s = f ? f + 1 : NULL; }
    escuro_ = 0;
}
/* no visual claro, o canto direito do rodapé explica a opção em foco */
static void explica(const char *s) { if (!claro || !s || !*s) return; escuro_ = 1; td(0, 20, 1232, 683, CINZA, s); escuro_ = 0; }
static int img[MAXC];
static void escudo(int c, float x, float y, float l) {
    const Clube *k; int g; if (c < 0 || c >= M->nc) return;
    k = CL(c); if (img[c] == -2) img[c] = k->escudo[0] ? tela_imagem(k->escudo) : -1;
    if (img[c] >= 0) { int w = 1, h = 1; float e; tela_imagem_tam(img[c], &w, &h); e = l / (float)(w > h ? w : h); tela_img(img[c], x + (l - (float)w * e) / 2, y + (l - (float)h * e) / 2, (float)w * e, (float)h * e, 0xFFFFFFFFu, 0); return; }
    g = (int)((k->cor1 >> 16 & 255) * 3 + (k->cor1 >> 8 & 255) * 6 + (k->cor1 & 255)) / 10;
    tela_ret(x + l * .06f, y, l * .88f, l, rgb(k->cor1), rgb(k->cor1), l * .3f, l * .07f, rgb(k->cor2));
    if (l >= 26) { const int e = escuro_; escuro_ = claro; tc(1, l * .36f, x + l / 2, y + l * .3f, g > 140 ? ESCURO : BRANCO, k->sigla); escuro_ = e; }
}
static const char *const POS[8] = { "GOL", "ZAG", "LAT", "VOL", "MEI", "ARM", "ATA", "PON" };
static void pos_(int p, float x, float y) {
    static const Cor c[2][4] = { { 0xD9A441FF, 0x3F8AE0FF, 0x37A86BFF, 0xD85C5CFF }, { 0xB98524FF, 0x2F6FB8FF, 0x2F8357FF, 0xB33A3AFF } }; const int e = escuro_;
    cx(x, y, 46, 22, c[claro][p == 0 ? 0 : p < 3 ? 1 : p < 6 ? 2 : 3], 5); escuro_ = claro; tc(1, 16, x + 23, y + 3, BRANCO, POS[p & 7]); escuro_ = e;
}
static const char *data_(int dia, int ano) { static const char *const s[7] = { "seg", "ter", "qua", "qui", "sex", "s\xC3\xA1" "b", "dom" }; int d, m, a, w; cm_data(M, dia, &d, &m, &a, &w); return ano ? f_("%s, %02d/%02d/%d", s[w % 7], d, m, a) : f_("%s, %02d/%02d", s[w % 7], d, m); }
static int posicao_em(int k, int c) { static Posicao t[MAXC]; int n = cm_tabela(M, k, -1, t); for (int i = 0; i < n; i++) if (t[i].clube == c) return i + 1; return 0; }
/* o que cada tela faz, em uma linha: em cima da própria tela e no rodapé da central */
static const char *dica_tela(int t) {
    switch (t) {
    case ELENCO: return "Seus jogadores: renove contratos, ponha \xC3\xA0 venda ou dispense.";
    case ESCALA: return "Forma\xC3\xA7\xC3\xA3o, titulares e banco do pr\xC3\xB3ximo jogo.";
    case MERCADO: return "Procure e contrate jogadores de outros clubes.";
    case PROPOSTAS: return "O que outros clubes oferecem pelos seus jogadores.";
    case CONVITES: return "Clubes que querem voc\xC3\xAA como t\xC3\xA9" "cnico.";
    case BASE: return "Seus jogadores de at\xC3\xA9 21 anos, do mais ao menos promissor.";
    case TABELAS: return "Classifica\xC3\xA7\xC3\xA3o, rodadas e mata-mata de cada competi\xC3\xA7\xC3\xA3o.";
    case JOGOS: return "Todos os jogos do seu clube na temporada.";
    case FINANCAS: return "Quanto entra e quanto sai do caixa do clube.";
    case METAS: return "O que a diretoria espera de voc\xC3\xAA nesta temporada.";
    case NUMEROS: return "Seu elenco em n\xC3\xBAmeros, os artilheiros e a sua hist\xC3\xB3ria.";
    case COMISSAO: return "O conselho do auxiliar e os jogadores que o olheiro encontrou.";
    case PARTIDA: return "O que cada jogador fez, e cada lance no lugar do campo.";
    case NOTICIAS: return "Tudo o que aconteceu no clube e nas competi\xC3\xA7\xC3\xB5" "es.";
    default: return NULL;
    }
}
static void cabecalho(const char *t, const char *dir) {
    if (claro) {
        const char *s = EU >= 0 ? f_("%s, temporada %d", CL(EU)->nome, M->ano) : f_("Sem clube, temporada %d", M->ano), *d = dica_tela(T); float x = 48, w = dir ? tela_largura(1, 24, dir) + 30 : 0;
        if (EU >= 0) { escudo(EU, 48, 22, 60); x = 126; }
        te(1, 46, x, 14, BRANCO, cabe(1, 46, t, 1232 - x - w)); te(0, 20, x, 66, CINZA, d ? d : s); if (d) td(0, 19, 1232, 67, CINZA, s); if (dir) td(1, 24, 1232, 28, BRANCO, dir);
        cx(48, 98, 1184, 2, LINHA_, 0); return;
    }
    float x = 48; if (retro) { ret_(0, 16, 1280, 76, 0x25405FFFu, 0x1E3450FFu, 0, 0, 0); cx(0, 13, 1280, 3, 0x0E8A45FFu, 0); }
    if (EU >= 0) { escudo(EU, 48, 26, 52); x = 116; }
    te(1, 38, x, 26, BRANCO, t);
    te(0, 19, x, 64, CINZA, EU >= 0 ? f_("%s, temporada %d", CL(EU)->nome, M->ano) : f_("Sem clube, temporada %d", M->ano));
    if (dir) td(1, 22, 1232, 34, BRANCO, dir);
    cx(48, 96, 1184, 2, LINHA_, 0);
}
static void abas_(const char *const *n, int q, int s) {
    if (claro) {    /* a escolhida em preto; se não couberem todas, a lista anda até mostrar a escolhida */
        float x = 48, a = 0; int k = 0;
        for (int i = 0; i <= s && i < q; i++) a += tela_largura(1, 20, n[i]) + 36;
        while (k < s && a > 1184) a -= tela_largura(1, 20, n[k++]) + 36;
        for (int i = k; i < q; i++) { float w = tela_largura(1, 20, n[i]) + 30; if (x + w > 1233) break; escuro_ = i == s; cx(x, 108, w, 34, escuro_ ? 0x25405FFFu : PAINEL, 0); te(1, 20, x + 15, 115, escuro_ ? BRANCO : CINZA, n[i]); escuro_ = 0; x += w + 6; }
        return;
    }
    float x = 48; for (int i = 0; i < q; i++) { float w = tela_largura(1, 19, n[i]) + 28; cx(x, 108, w, 34, i == s ? retro ? 0x25405FFFu : VERDE : PAINEL, 8); te(1, 19, x + 14, 116, i == s ? retro ? BRANCO : ESCURO : CINZA, n[i]); x += w + 8; }
}

typedef void (*Linha)(int i, float x, float y, float w, float h);
static void rol(int n, float x, float y, float w, float h, int vis, const char *nada, Linha f) {
    int *s = &L[T].sel, *t = &L[T].topo;
    if (*s >= n) *s = n ? n - 1 : 0;
    if (*s < 0) *s = 0;
    if (*s < *t) *t = *s;
    if (*s >= *t + vis) *t = *s - vis + 1;
    if (*t > n - vis) *t = n > vis ? n - vis : 0;
    if (!n) { tc(0, 22, x + w / 2, y + 60, CINZA, nada); return; }
    for (int i = *t; i < n && i < *t + vis; i++) { float yy = y + (float)(i - *t) * h; if (claro) { escuro_ = i == *s; cx(x, yy, w, h - 1, escuro_ ? 0x25405FFFu : PAINEL, 0); f(i, x, yy, w, h - 3); escuro_ = 0; continue; } if (i == *s) tela_ret(x, yy, w, h - 3, 0x25405FFF, 0x1E3450FF, 8, 2, VERDE); else if ((i & 1) == 0) cx(x, yy, w, h - 3, 0x141D2EFF, 8); f(i, x, yy, w, h - 3); }
    if (n > vis) { float a = h * (float)vis, b = a * (float)vis / (float)n; cx(x + w + 8, y, 5, a, PAINEL, 2); cx(x + w + 8, y + (a - b) * (float)*t / (float)(n - vis), 5, b, FRACO, 2); }
}

/* ---- listas de cada tela ---- */
static int16_t el[160]; static int nel;
static const char *situacao(const Jogador *j, Cor *c) {
    if (j->lesao > 0) { *c = VERMELHO; return f_("Machucado, %d d", j->lesao); }
    if (j->suspenso) { *c = VERMELHO; return f_("Suspenso, %d", j->suspenso); }
    if (j->venda) { *c = AZUL; return "\xC3\x80 venda"; }
    if (j->clube == EU && j->fim <= M->ano) { *c = AMARELO; return "Fim de contrato"; }
    if (j->fisico < 60) { *c = AMARELO; return "Cansado"; }
    if (j->moral < 35) { *c = AMARELO; return "Insatisfeito"; }
    *c = VERDE; return "Dispon\xC3\xADvel";
}
static void ln_jog(int i, float x, float y, float w, float h) {
    const Jogador *j = &M->j[el[i]]; Cor c; const char *s = situacao(j, &c); (void)w; (void)h;
    td(1, 20, x + 40, y + 6, CINZA, j->numero ? f_("%d", j->numero) : "-"); pos_(j->pos, x + 54, y + 5); te(1, 21, x + 114, y + 5, BRANCO, cabe(1, 21, j->nome, 250));
    td(0, 20, x + 410, y + 6, CINZA, f_("%d", cm_idade(M, j))); td(1, 22, x + 480, y + 5, tom(j->nivel / 10), f_("%d", j->nivel / 10));
    barra(x + 520, y + 13, 90, j->moral, tom(j->moral)); barra(x + 640, y + 13, 90, j->fisico, tom(j->fisico));
    te(0, 19, x + 756, y + 6, c, s); td(0, 20, x + 960, y + 6, CINZA, f_("%d", j->fim)); td(0, 20, x + 1160, y + 6, BRANCO, din(j->salario));
}
static void cab_jog(float y) { static const struct { float x; const char *s; int d; } c[] = { { 114, "Jogador", 0 }, { 410, "Idade", 1 }, { 480, "N\xC3\xADvel", 1 }, { 520, "Moral", 0 }, { 640, "F\xC3\xADsico", 0 }, { 756, "Situa\xC3\xA7\xC3\xA3o", 0 }, { 960, "Contrato", 1 }, { 1160, "Sal\xC3\xA1rio", 1 } }; for (int i = 0; i < 8; i++) if (c[i].d) td(0, 17, 48 + c[i].x, y, FRACO, c[i].s); else te(0, 17, 48 + c[i].x, y, FRACO, c[i].s); }
static void lista_elenco(void) { nel = EU >= 0 ? cm_elenco(M, EU, el) : 0; if (T == BASE) { int n = 0; for (int i = 0; i < nel; i++) if (cm_idade(M, &M->j[el[i]]) <= 21) el[n++] = el[i]; nel = n; for (int i = 1; i < n; i++) for (int k = i; k && M->j[el[k]].pot > M->j[el[k - 1]].pot; k--) { int16_t t = el[k]; el[k] = el[k - 1]; el[k - 1] = t; } } }

/* mercado: nível, valor, idade; quem posso pagar */
static int nota_mk(int i) { const Jogador *j = &M->j[i]; return mk_ordem == 1 ? cm_valor(M, j) : mk_ordem == 2 ? -cm_idade(M, j) * 1000 + j->nivel : mk_ordem == 3 ? j->pot : j->nivel; }
static int nota_[MAXJ];
static int cmp_mk(const void *a, const void *b) { int x = *(const int16_t *)a, y = *(const int16_t *)b; return nota_[x] != nota_[y] ? nota_[x] < nota_[y] ? 1 : -1 : x - y; }
static void lista_mercado(void) {
    nmk = 0; mk_velho = 0;
    for (int i = 0; i < M->nj; i++) {
        const Jogador *j = &M->j[i]; if (!j->vive || j->clube == EU || j->clube == FORA || (aba[MERCADO] && j->pos != aba[MERCADO] - 1)) continue;
        if ((mk_filtro == 1 && (cm_pedido(M, i) > CL(EU)->saldo)) || (mk_filtro == 2 && j->clube != LIVRE) || (mk_filtro == 3 && !j->venda)) continue;
        nota_[i] = nota_mk(i); mk[nmk++] = (int16_t)i;
    }
    qsort(mk, (size_t)nmk, sizeof *mk, cmp_mk); if (nmk > 400) nmk = 400;
}
static void ln_mk(int i, float x, float y, float w, float h) {
    const Jogador *j = &M->j[mk[i]]; (void)w; (void)h;
    pos_(j->pos, x + 14, y + 5); te(1, 21, x + 74, y + 5, BRANCO, cabe(1, 21, j->nome, 260)); td(0, 20, x + 380, y + 6, CINZA, f_("%d", cm_idade(M, j))); td(1, 22, x + 450, y + 5, tom(j->nivel / 10), f_("%d", j->nivel / 10));
    if (j->clube >= 0) { escudo(j->clube, x + 480, y + 4, 26); te(0, 20, x + 516, y + 6, CINZA, cabe(0, 20, CL(j->clube)->nome, 220)); } else te(0, 20, x + 516, y + 6, AZUL, "Sem contrato");
    if (j->venda) te(0, 18, x + 750, y + 7, AZUL, "\xC3\x80 venda");
    td(0, 20, x + 1000, y + 6, BRANCO, j->clube < 0 ? "Livre" : din(cm_pedido(M, mk[i]))); td(0, 20, x + 1160, y + 6, CINZA, din(j->salario > cm_salario(M, j) ? j->salario : cm_salario(M, j)));
}
static int pr_[MAXO], npr;
static void lista_prop(void) { npr = 0; for (int i = 0; i < MAXO; i++) if (M->prop[i].vale) pr_[npr++] = i; }
static void ln_prop(int i, float x, float y, float w, float h) {
    const Proposta *o = &M->prop[pr_[i]]; const Jogador *j = &M->j[o->jog]; (void)h; int v = cm_valor(M, j);
    pos_(j->pos, x + 14, y + 20); te(1, 23, x + 76, y + 7, BRANCO, j->nome); te(0, 18, x + 76, y + 35, CINZA, f_("%d anos, n\xC3\xADvel %d, vale %s", cm_idade(M, j), j->nivel / 10, din(v)));
    escudo(o->clube, x + 560, y + 11, 40); te(0, 21, x + 614, y + 20, BRANCO, cabe(0, 21, CL(o->clube)->nome, 240));
    td(1, 25, x + w - 24, y + 7, o->valor >= v ? VERDE : AMARELO, din(o->valor)); td(0, 18, x + w - 24, y + 36, CINZA, f_("at\xC3\xA9 %s", data_(o->ate, 0)));
}
static int16_t jg_[200]; static int njg;
static int por_dia(const void *a, const void *b) { const Jogo *x = &M->g[*(const int16_t *)a], *y = &M->g[*(const int16_t *)b]; return x->dia != y->dia ? x->dia - y->dia : *(const int16_t *)a - *(const int16_t *)b; }
static void lista_jogos(void) { njg = 0; for (int i = 0; i < M->ng && njg < 200; i++) if (EU >= 0 && (M->g[i].casa == EU || M->g[i].fora == EU)) jg_[njg++] = (int16_t)i; qsort(jg_, (size_t)njg, sizeof *jg_, por_dia); }
static const char *placar_(const Jogo *g) { return g->p[0] >= 0 && g->p[0] + g->p[1] > 0 ? f_("%d (%d) x (%d) %d", g->g[0], g->p[0], g->p[1], g->g[1]) : f_("%d x %d", g->g[0], g->g[1]); }
static void ln_jogo(int i, float x, float y, float w, float h) {
    const Jogo *g = &M->g[jg_[i]]; int l = g->fora == EU, r = l ? g->casa : g->fora, a = g->g[l], b = g->g[!l]; char fz[60]; (void)w; (void)h;
    te(0, 20, x + 16, y + 7, CINZA, data_(g->dia, 0)); cx(x + 128, y + 9, 5, 20, rgb(cfg.comp[g->comp].cor), 2); te(0, 20, x + 144, y + 7, BRANCO, cabe(0, 20, cfg.comp[g->comp].nome, 220)); te(0, 18, x + 380, y + 8, CINZA, cm_fase(M, g, fz, sizeof fz));
    te(0, 18, x + 640, y + 8, l ? FRACO : AZUL, g->neutro ? "Neutro" : l ? "Fora" : "Em casa"); escudo(r, x + 740, y + 4, 28); te(1, 21, x + 780, y + 6, BRANCO, cabe(1, 21, CL(r)->nome, 240));
    if (g->feito) td(1, 22, x + 1160, y + 6, a > b ? VERDE : a == b ? AMARELO : VERMELHO, placar_(g)); else td(0, 19, x + 1160, y + 8, FRACO, jg_[i] == cm_proximo(M, EU) ? "Pr\xC3\xB3ximo" : "A jogar");
}
static void ln_not(int i, float x, float y, float w, float h) {
    static const Cor c[7] = { CINZA, BRANCO, AZUL, AMARELO, VERDE, 0xFFD700FF, VERMELHO }; const Noticia *n = &M->nt[(M->nn - 1 - i) % MAXN]; char a[142], *q = a; int p = 0; (void)h;
    cx(x + 14, y + 12, 6, 30, c[n->tipo < 7 ? n->tipo : 0], 3); te(0, 18, x + 34, y + 17, FRACO, n->ano == M->ano ? data_(n->dia, 0) : f_("%d", n->ano));
    snprintf(a, sizeof a, "%s", n->txt);
    if (tela_largura(0, 21, a) > w - 190) { for (int k = 0; a[k]; k++) if (a[k] == ' ') { a[k] = 0; if (tela_largura(0, 21, a) <= w - 190) p = k; a[k] = ' '; } a[p] = 0; q = a + p + 1; te(0, 21, x + 160, y + 4, BRANCO, a); te(0, 21, x + 160, y + 28, BRANCO, cabe(0, 21, q, w - 190)); }
    else te(0, 21, x + 160, y + 16, BRANCO, a);
}
static int quantas_not(void) { return M->nn < MAXN ? M->nn : MAXN; }

/* ---- telas ---- */
static void t_inicio(void) {
    if (claro) { te(1, 46, 48, 36, BRANCO, "Carreira"); te(0, 22, 48, 94, CINZA, "Dirija um clube por v\xC3\xA1rias temporadas. Escolha um dos tr\xC3\xAAs lugares para come\xC3\xA7" "ar ou continuar."); }
    else { tc(1, 54, 640, 96, BRANCO, "Carreira"); tc(0, 22, 640, 160, CINZA, "Escolha onde guardar ou continuar a sua carreira."); }
    for (int i = 0; i < 3; i++) {
        float x = claro ? 48 + (float)i * 402 : 100 + (float)i * 370, y = TAM(230.f, 190.f); int s = L[T].sel == i; escuro_ = claro && s; tela_ret(x, y, TAM(340.f, 380.f), 300, s ? 0x25405FFF : PAINEL, s ? 0x1A2E48FF : PAINEL, 16, s ? 3 : 0, VERDE);
        te(1, 20, x + 24, y + 22, s ? VERDE : FRACO, f_("Carreira %d", i + 1));
        if (slot[i].tem == 1) { te(1, 30, x + 24, y + 80, BRANCO, cabe(1, 30, slot[i].clube, 292)); te(0, 21, x + 24, y + 130, CINZA, f_("Temporada %d", slot[i].ano)); if (slot[i].pos) te(0, 21, x + 24, y + 160, CINZA, cabe(0, 21, f_("%d\xC2\xBA na %s", slot[i].pos, slot[i].comp), 292)); te(1, TAM(21.f, 28.f), x + 24, y + TAM(240.f, 236.f), s ? VERDE : CINZA, "Continuar"); }
        else if (slot[i].tem == 2) { te(1, 26, x + 24, y + 80, AMARELO, "N\xC3\xA3o abre"); te(0, 19, x + 24, y + 125, CINZA, "Feita em outra vers\xC3\xA3o."); te(0, 19, x + 24, y + 150, CINZA, "Apague para usar o lugar."); }
        else { te(1, 30, x + 24, y + 80, CINZA, "Vazia"); te(1, TAM(21.f, 28.f), x + 24, y + TAM(240.f, 236.f), s ? VERDE : CINZA, "Come\xC3\xA7" "ar"); }
        escuro_ = 0;
    }
    dicas(slot[L[T].sel].tem ? "O Abrir|Q Apagar|X Sair" : "O Come\xC3\xA7" "ar|X Sair"); explica("O jogo salva sozinho depois de cada partida e ao sair.");
}
static int cl_[MAXC], ncl;
static void lista_clubes(void) { ncl = 0; for (int i = 0; i < M->nc; i++) if (CL(i)->divisao == aba[CLUBES]) cl_[ncl++] = i; for (int i = 1; i < ncl; i++) for (int k = i; k && strcmp(CL(cl_[k])->nome, CL(cl_[k - 1])->nome) < 0; k--) { int t = cl_[k]; cl_[k] = cl_[k - 1]; cl_[k - 1] = t; } }
static void ln_clube(int i, float x, float y, float w, float h) { (void)h; escudo(cl_[i], x + 14, y + 4, 30); te(1, 22, x + 60, y + 7, BRANCO, cabe(1, 22, CL(cl_[i])->nome, w - 150)); td(1, 22, x + w - 16, y + 7, tom(cm_forca(M, cl_[i])), f_("%d", cm_forca(M, cl_[i]))); }
static int ligas(int *o) { int n = 0; for (int i = 0; i < cfg.ncomp; i++) if (cfg.comp[i].tipo == LIGA) o[n++] = i; if (!n) for (int i = 0; i < cfg.ncomp; i++) o[n++] = i; return n; }
static void t_clubes(void) {
    int lg[MAXK], n = ligas(lg), s = 0, c; const char *nm[MAXK]; const Clube *k;
    for (int i = 0; i < n; i++) { nm[i] = cfg.comp[lg[i]].nome; if (lg[i] == aba[T]) s = i; }
    te(1, TAM(38.f, 46.f), 48, TAM(30.f, 14.f), BRANCO, "Qual clube voc\xC3\xAA vai dirigir?"); if (claro) te(0, 20, 48, 66, CINZA, "Clube forte tem mais dinheiro e elenco; clube pequeno \xC3\xA9 um desafio maior."); abas_(nm, n, s); lista_clubes();
    rol(ncl, 48, 156, 520, 42, 12, "Nenhum clube nesta divis\xC3\xA3o.", ln_clube);
    if (ncl) {
        c = cl_[L[T].sel]; k = CL(c); tela_ret(620, 156, 612, 500, PAINEL, 0x121A29FF, 16, 0, 0); escudo(c, 650, 186, 110); te(1, 36, 786, 196, BRANCO, cabe(1, 36, k->nome, 420)); te(0, 21, 786, 246, CINZA, cfg.comp[aba[T]].nome);
        { const struct { const char *a; const char *b; } r[] = { { "For\xC3\xA7" "a do time", f_("%d", cm_forca(M, c)) }, { "Dinheiro em caixa", din(k->saldo) }, { "Receita por m\xC3\xAAs", din(k->receita) }, { "Folha por m\xC3\xAAs", din(cm_folha(M, c)) }, { "Torcida", f_("%d mil pessoas", k->torcida) }, { "Est\xC3\xA1" "dio", k->capacidade > 999 ? f_("%d.%03d lugares", k->capacidade / 1000, k->capacidade % 1000) : f_("%d lugares", k->capacidade) }, { "Reputa\xC3\xA7\xC3\xA3o", f_("%d", k->rep) } };
          for (int i = 0; i < 7; i++) { float y = 326 + (float)i * 44; te(0, 21, 650, y, CINZA, r[i].a); td(1, 22, 1202, y, BRANCO, r[i].b); if (i) cx(650, y - 10, 552, 1, LINHA_, 0); } }
    }
    dicas("O Escolher|L Trocar de divis\xC3\xA3o|X Voltar");
}

/* central: o menu e o resumo */
enum { MN_ANDA, MN_ELENCO, MN_ESCALA, MN_MERCADO, MN_COM, MN_PROP, MN_BASE, MN_TAB, MN_JOGOS, MN_FIN, MN_META, MN_NUM, MN_NOT, MN_SAIR, NMN };
static const int MN_TELA[NMN] = { 0, ELENCO, ESCALA, MERCADO, COMISSAO, PROPOSTAS, BASE, TABELAS, JOGOS, FINANCAS, METAS, NUMEROS, NOTICIAS, 0 };
static const char *mn_nome(int i) {
    static const char *const n[NMN] = { "", "Elenco", "Escala\xC3\xA7\xC3\xA3o", "Mercado", "Comiss\xC3\xA3o t\xC3\xA9" "cnica", "Propostas", "Jovens da base", "Tabelas", "Calend\xC3\xA1rio", "Finan\xC3\xA7" "as", "Objetivos", "Estat\xC3\xADsticas", "Not\xC3\xAD" "cias", "Salvar e sair" };
    if (i == MN_ANDA) return M->fim_temp ? "Fechar a temporada" : andando ? "Avan\xC3\xA7" "ando\xE2\x80\xA6" : M->pend >= 0 ? "Dia de jogo" : claro ? "Avan\xC3\xA7" "ar o tempo" : "Avan\xC3\xA7" "ar";
    if (i == MN_PROP && EU < 0) return "Convites";
    if (claro && i == MN_TAB) return "Tabelas e rodadas";
    if (claro && i == MN_PROP) return "Propostas recebidas";
    return n[i];
}
static const char *mn_dica(int i) {
    if (andando) return "O tempo est\xC3\xA1 passando. Aperte X para parar.";
    if (i == MN_ANDA) return M->fim_temp ? "Encerra a temporada, mostra os campe\xC3\xB5" "es e abre a pr\xC3\xB3xima." : M->pend >= 0 ? "Hoje tem jogo: jogue, assista ou veja s\xC3\xB3 o resultado." : "Passa os dias at\xC3\xA9 o pr\xC3\xB3ximo jogo, proposta ou aviso.";
    if (i == MN_SAIR) return "Guarda a carreira e volta ao menu principal.";
    return dica_tela(i == MN_PROP && EU < 0 ? CONVITES : MN_TELA[i]);
}
static int mn_vale(int i) { if (i == MN_COM && !claro) return 0; return EU >= 0 || i == MN_ANDA || i == MN_PROP || i == MN_TAB || i == MN_NOT || i == MN_NUM || i == MN_SAIR; }
static void ult_(const Clube *k, float x, float y) { static const Cor c[4] = { VERMELHO, AMARELO, VERDE, LINHA_ }; for (int i = 0; i < 5; i++) cx(x + (float)(4 - i) * 22, y, 16, 16, c[k->ult[i] & 3], 8); }
static int jogou_(int comp) { for (int i = 0; i < M->ng; i++) if (M->g[i].feito && M->g[i].comp == comp && (M->g[i].casa == EU || M->g[i].fora == EU)) return 1; return 0; }
static void t_central(void) {
    int px, nv = M->nn - M->lidas; lista_prop();
    cabecalho("Carreira", data_(M->dia, 1));
    for (int i = 0, l = 0; i < NMN; i++) {
        if (i == MN_COM && !claro) continue;
        float y = 112 + (float)l++ * TAM(42.f, 39.f); int s = L[T].sel == i, v = mn_vale(i), q = i == MN_COM ? com_novos() : i == MN_PROP ? (EU < 0 ? M->nconv : npr) : i == MN_NOT ? nv : 0;
        if (claro) {
            const int av = i == MN_ANDA; escuro_ = s; cx(48, y, 320, 37, av && s ? 0x1C7A45FF : s ? 0x25405FFF : PAINEL, 0); if (av && !s) cx(48, y, 6, 37, 0x1C7A45FF, 0);
            te(1, 25, 66, y + 4, !v ? 0x46526AFF : av && !s ? VERDE : BRANCO, mn_nome(i));
            if (q > 0 && v) { const char *b = f_("%d", q > 99 ? 99 : q); float w = tela_largura(1, 19, b) + 16; if (w < 26) w = 26; cx(356 - w, y + 5, w, 26, 0xFFD23FFF, 0); escuro_ = 1; tc(1, 19, 356 - w / 2, y + 8, ESCURO, b); }
            escuro_ = 0; continue;
        }
        if (s) cx(48, y, 320, 38, i == MN_ANDA ? VERDE : 0x25405FFF, 9); else if (i == MN_ANDA) cx(48, y, 320, 38, 0x1F6B45FF, 9);
        te(i == MN_ANDA || s, 22, 66, y + 8, !v ? 0x46526AFF : s && i == MN_ANDA ? ESCURO : BRANCO, mn_nome(i));
        if (q > 0 && v) { const char *b = f_("%d", q > 99 ? 99 : q); float w = tela_largura(1, 17, b) + 16; cx(354 - w, y + 8, w, 22, AMARELO, 11); te(1, 17, 362 - w, y + 11, ESCURO, b); }
    }
    tela_ret(400, 112, 832, 206, PAINEL, 0x131C2CFF, 16, 0, 0);
    px = EU >= 0 ? cm_proximo(M, EU) : -1;
    if (EU < 0) { te(1, 30, 430, 140, AMARELO, "Voc\xC3\xAA est\xC3\xA1 sem clube"); te(0, 21, 430, 186, CINZA, M->nconv ? f_("%d clube%s quer%s conversar. Abra Convites.", M->nconv, M->nconv > 1 ? "s" : "", M->nconv > 1 ? "em" : "") : "Avance o tempo: novos convites chegam a cada m\xC3\xAAs."); }
    else if (px < 0) { te(1, 28, 430, 150, BRANCO, M->fim_temp ? "A temporada acabou" : "Sem jogos marcados"); te(0, 21, 430, 192, CINZA, "Avance para seguir at\xC3\xA9 a pr\xC3\xB3xima data."); }
    else {
        const Jogo *g = &M->g[px]; char fz[60]; te(1, 19, 430, 128, cor_comp(cfg.comp[g->comp].cor), cfg.comp[g->comp].nome); td(0, 19, 1202, 128, CINZA, f_("%s, %s", cm_fase(M, g, fz, sizeof fz), data_(g->dia, 0)));
        escudo(g->casa, 470, 162, 92); escudo(g->fora, 1070, 162, 92); tc(1, 25, 516, 266, BRANCO, cabe(1, 25, CL(g->casa)->nome, 230)); tc(1, 25, 1116, 266, BRANCO, cabe(1, 25, CL(g->fora)->nome, 230));
        tc(1, 40, 816, 176, CINZA, "\xC3\x97"); { int f = g->dia - M->dia; tc(1, 22, 816, 232, f <= 0 ? VERDE : BRANCO, f <= 0 ? "\xC3\x89 hoje" : f == 1 ? "Amanh\xC3\xA3" : f_("Faltam %d dias", f)); }
        ult_(CL(g->casa), 463, 296); ult_(CL(g->fora), 1063, 296);
        if (g->perna == 2) { int s[2]; cm_soma(M, g, s); tc(0, 18, 816, 268, AMARELO, f_("Na soma: %d x %d", s[0], s[1])); }
    }
    if (EU >= 0) {
        const Clube *k = CL(EU); static const char *const t[3] = { "Classifica\xC3\xA7\xC3\xA3o", "Dinheiro em caixa", "Confian\xC3\xA7" "a da diretoria" }; Cor cc = tom(M->confianca + 10);
        for (int i = 0; i < 3; i++) { cx(400 + (float)i * 281, 332, 270, 104, PAINEL, 14); te(0, 18, 420 + (float)i * 281, 346, CINZA, t[i]); }
        if (k->divisao >= 0) { te(1, 36, 420, 372, BRANCO, !jogou_(k->divisao) ? "-" : f_("%d\xC2\xBA", posicao_em(k->divisao, EU))); te(0, 18, 420, 412, FRACO, cabe(0, 18, cfg.comp[k->divisao].nome, 230)); }
        te(1, 30, 701, 374, k->saldo < 0 ? VERMELHO : BRANCO, din(k->saldo)); te(0, 18, 701, 412, FRACO, f_("Folha: %s por m\xC3\xAAs", din(cm_folha(M, EU))));
        te(1, 36, 982, 372, cc, f_("%d%%", M->confianca)); barra(982, 418, 230, M->confianca, cc);
    }
    cx(400, 450, 832, 206, PAINEL, 14); te(1, 19, 420, 462, CINZA, "\xC3\x9Altimas not\xC3\xAD" "cias");
    for (int i = 0; i < 5 && i < quantas_not(); i++) { const Noticia *n = &M->nt[(M->nn - 1 - i) % MAXN]; te(0, 20, 420, 492 + (float)i * 32, i < nv ? BRANCO : CINZA, cabe(0, 20, n->txt, 790)); }
    dicas(andando ? "X Parar" : "O Abrir|X Salvar e sair"); if (!P) explica(mn_dica(L[T].sel));
}
static void t_elenco(void) { lista_elenco(); cabecalho(T == BASE ? "Jovens da base" : "Elenco", T == BASE ? f_("%d jovens", nel) : f_("%d jogadores, folha de %s", nel, din(cm_folha(M, EU)))); cab_jog(108); rol(nel, 48, 134, 1176, 38, 14, T == BASE ? "Nenhum jogador de at\xC3\xA9 21 anos." : "Elenco vazio.", ln_jog); dicas("O Ver jogador|X Voltar"); }

static const Clube *cf(void) { return CL(EU); }
static void papeis(const Clube *k, const int8_t **pp, const int8_t **px, const int8_t **py, const char **nome) { if (k->tatica && k->tatica <= cfg.nforma) { const Forma *f = &cfg.forma[k->tatica - 1]; *pp = f->papel; *px = f->x; *py = f->y; *nome = f->nome; } else { *pp = k->papel; *px = k->fx; *py = k->fy; *nome = "Forma\xC3\xA7\xC3\xA3o do clube"; } }
static int papel_pos(int p) { return p <= 6 ? 1 : p <= 8 ? 2 : p <= 11 ? 3 : p <= 13 ? 4 : p <= 16 ? 5 : p <= 19 ? 6 : 7; }
static int16_t es_[160]; static int nes;
static void lista_escala(void) { int16_t e[160]; int n = cm_elenco(M, EU, e); const Clube *k = cf(); nes = 0; for (int i = 0; i < ESC; i++) es_[nes++] = k->esc[i]; for (int i = 0; i < n; i++) { int ja = 0; for (int q = 0; q < ESC; q++) ja |= k->esc[q] == e[i]; if (!ja) es_[nes++] = e[i]; } }
static void ln_esc(int i, float x, float y, float w, float h) {
    const Jogador *j = es_[i] >= 0 ? &M->j[es_[i]] : NULL; const int8_t *pp, *px, *py; const char *nm; int qr; (void)px; (void)py; (void)nm; papeis(cf(), &pp, &px, &py, &nm); qr = i == 0 ? 0 : i < 11 ? papel_pos(pp[i - 1]) : -1;
    if (i == marcado) tela_ret(x, y, w, h, 0x5A4A1AFF, 0x5A4A1AFF, 8, 2, AMARELO);
    if (qr >= 0) pos_(qr, x + 10, y + 5); else te(0, 17, x + 14, y + 8, FRACO, i < ESC ? "Banco" : "Fora");
    if (!j) { te(0, 20, x + 76, y + 6, FRACO, "Vaga livre"); return; }
    te(1, 20, x + 76, y + 6, cm_pode(j) ? BRANCO : VERMELHO, cabe(1, 20, j->nome, 190)); te(0, 17, x + 274, y + 8, qr >= 0 && cm_encaixe(j->pos, qr) < 85 ? AMARELO : CINZA, POS[j->pos & 7]);
    td(1, 20, x + 356, y + 6, tom(j->nivel / 10), f_("%d", j->nivel / 10)); barra(x + 372, y + 13, 60, j->fisico, tom(j->fisico));
    if (!cm_pode(j)) cx(x + w - 14, y + 8, 6, 16, VERMELHO, 2);
}
static void t_escala(void) {
    const Clube *k = cf(); const int8_t *pp, *px, *py; const char *nm; papeis(k, &pp, &px, &py, &nm); lista_escala();
    cabecalho("Escala\xC3\xA7\xC3\xA3o", f_("For\xC3\xA7" "a %d", cm_forca(M, EU)));
    tela_ret(48, 112, 660, 544, 0x1D7A46FF, 0x155C35FF, 16, 0, 0); tela_ret(68, 132, 620, 504, 0, 0, 0, 2, 0xFFFFFF40); cx(68, 383, 620, 2, 0xFFFFFF40, 0); tela_ret(308, 314, 140, 140, 0, 0, 70, 2, 0xFFFFFF40); tela_ret(228, 536, 300, 100, 0, 0, 0, 2, 0xFFFFFF40); tela_ret(228, 132, 300, 100, 0, 0, 0, 2, 0xFFFFFF40);
    escuro_ = claro;
    for (int i = 0; i < 11; i++) {
        const Jogador *j = k->esc[i] >= 0 ? &M->j[k->esc[i]] : NULL; float x = i ? 68 + 620 * ((float)py[i - 1] - 8) / 88 : 378, y = i ? 590 - 430 * ((float)px[i - 1] - 6) / 40 : 600; int f = L[T].sel == i, mm = marcado == i;
        tela_ret(x - 21, y - 21, 42, 42, rgb(CL(EU)->cor1), rgb(CL(EU)->cor1), 21, f || mm ? 4 : 2, mm ? AMARELO : f ? BRANCO : rgb(CL(EU)->cor2));
        if (j) { const char *n = cabe(1, 17, j->curto, 120); float w = tela_largura(1, 17, n) + 12; tc(1, 20, x, y - 9, (CL(EU)->cor1 >> 8 & 255) > 150 ? ESCURO : BRANCO, f_("%d", j->numero)); cx(x - w / 2, y + 23, w, 20, 0x0B1220C0, 5); tc(1, 17, x, y + 25, cm_pode(j) ? BRANCO : VERMELHO, n); }
    }
    escuro_ = 0; te(1, 22, 740, 114, VERDE, nm); if (cfg.nforma) { tri(1186, 119, 14, 3, CINZA); tri(1206, 119, 14, 1, CINZA); }
    rol(nes, 740, 146, 476, 34, 15, "", ln_esc);
    dicas(marcado >= 0 ? (claro ? "O Trocar com este|X Cancelar  (escolha quem entra no lugar)" : "O Trocar com este|X Cancelar") : "O Trocar jogador|L Forma\xC3\xA7\xC3\xA3o|Q Escalar os melhores|T Ver jogador|X Voltar");
}
static void t_mercado(void) {
    static const char *const o[4] = { "N\xC3\xADvel", "Pre\xC3\xA7o", "Mais novos", "Potencial" }, *const f[4] = { "Todos", "Cabem no caixa", "Sem contrato", "\xC3\x80 venda" }; const char *n[9] = { "Todos" };
    for (int i = 0; i < 8; i++) n[i + 1] = POS[i];
    if (mk_velho) lista_mercado();
    cabecalho("Mercado", f_("Caixa: %s", din(CL(EU)->saldo))); abas_(n, 9, aba[T]); td(1, 20, 1224, 108, cm_janela(M, M->dia) ? VERDE : VERMELHO, cm_janela(M, M->dia) ? "Janela aberta" : "Janela fechada: s\xC3\xB3 jogadores livres"); td(0, 18, 1224, 130, CINZA, f_("Ordem: %s. Mostrando: %s", o[mk_ordem], f[mk_filtro]));
    td(0, 17, 48 + 380, 152, FRACO, "Idade"); td(0, 17, 48 + 450, 152, FRACO, "N\xC3\xADvel"); te(0, 17, 48 + 516, 152, FRACO, "Clube"); td(0, 17, 48 + 1000, 152, FRACO, "Pedem"); td(0, 17, 48 + 1160, 152, FRACO, "Sal\xC3\xA1rio");
    rol(nmk, 48, 176, 1176, 37, 13, "Ningu\xC3\xA9m com esses filtros.", ln_mk); dicas("O Ver jogador|L Posi\xC3\xA7\xC3\xA3o|Q Ordem|T Filtro|X Voltar");
}
static void t_prop(void) { lista_prop(); cabecalho("Propostas", NULL); rol(npr, 48, 116, 1176, 68, 8, "Nenhuma proposta pelos seus jogadores agora.", ln_prop); dicas(npr ? "O Vender|Q Recusar|T Ver jogador|X Voltar" : "X Voltar"); }
static void ln_conv(int i, float x, float y, float w, float h) { int c = M->convite[i]; (void)h; escudo(c, x + 16, y + 11, 46); te(1, 25, x + 84, y + 9, BRANCO, CL(c)->nome); te(0, 19, x + 84, y + 39, CINZA, CL(c)->divisao >= 0 ? cfg.comp[CL(c)->divisao].nome : ""); td(0, 21, x + w - 20, y + 22, CINZA, f_("For\xC3\xA7" "a %d, caixa de %s", cm_forca(M, c), din(CL(c)->saldo))); }
static void t_conv(void) { cabecalho("Convites", NULL); rol(M->nconv, 48, 116, 1176, 72, 7, "Nenhum clube chamou ainda. Avance o tempo.", ln_conv); dicas(M->nconv ? "O Aceitar|X Voltar" : "X Voltar"); }

/* tabelas: classificação e rodada, ou os confrontos de cada fase */
static int fases(int k) { int f = 0; for (int i = 0; i < M->ng; i++) if (M->g[i].comp == k && M->g[i].fase > f) f = M->g[i].fase; return f; }
static int rodada_de(int k) { int r = 0, ult = 0; for (int i = 0; i < M->ng; i++) { const Jogo *g = &M->g[i]; if (g->comp != k || g->fase) continue; if (g->rodada > ult) ult = g->rodada; if (g->feito && g->rodada + 1 > r) r = g->rodada + 1; } return r > ult ? ult : r; }
static int ult_rodada(int k) { int u = 0; for (int i = 0; i < M->ng; i++) if (M->g[i].comp == k && !M->g[i].fase && M->g[i].rodada > u) u = M->g[i].rodada; return u; }
static void confronto(const Jogo *g, float x, float y, float w) {
    int e = g->casa == EU || g->fora == EU; if (e) cx(x, y - 4, w, 34, 0x25405FFF, 6);
    escuro_ = claro && e;
    td(e, 20, x + w / 2 - 82, y + 3, BRANCO, cabe(e, 20, w > 600 ? CL(g->casa)->nome : CL(g->casa)->curto, w / 2 - 90)); escudo(g->casa, x + w / 2 - 74, y, 26); escudo(g->fora, x + w / 2 + 48, y, 26); te(e, 20, x + w / 2 + 82, y + 3, BRANCO, cabe(e, 20, w > 600 ? CL(g->fora)->nome : CL(g->fora)->curto, w / 2 - 90));
    if (g->feito) { tc(1, 20, x + w / 2, y + 3, BRANCO, f_("%d x %d", g->g[0], g->g[1])); if (g->p[0] >= 0 && g->p[0] + g->p[1] > 0) tc(0, 15, x + w / 2, y + 21, AMARELO, f_("%d x %d nos p\xC3\xAAnaltis", g->p[0], g->p[1])); } else tc(0, 17, x + w / 2, y + 5, FRACO, f_("%.5s", strchr(data_(g->dia, 0), ',') + 2));
    escuro_ = 0;
}
static int tab_prep = -1;
static void t_tabelas(void) {
    const char *nm[MAXK]; int k = aba[T], nf = fases(k), lig = cfg.comp[k].tipo != COPA, gr = cfg.comp[k].tipo == GRUPOS ? M->ec[k].grupos : 1, total, s; const Comp *c = &cfg.comp[k];
    for (int i = 0; i < cfg.ncomp; i++) nm[i] = cfg.comp[i].curto;
    if (tab_prep != k) { tab_prep = k; L[T].topo = 0; sub[T] = c->tipo == LIGA ? rodada_de(k) : nf ? (lig ? gr : 0) + nf - 1 : 0; }
    total = c->tipo == LIGA ? ult_rodada(k) + 1 : (lig ? gr : 0) + (nf ? nf : !lig); if (sub[T] >= total) sub[T] = total - 1;
    if (sub[T] < 0) sub[T] = 0;
    s = sub[T];
    cabecalho(c->nome, M->ec[k].campeao >= 0 && M->ec[k].acabou ? f_("Campe\xC3\xA3o: %s", CL(M->ec[k].campeao)->nome) : NULL); abas_(nm, cfg.ncomp, k);
    if (c->tipo == LIGA || (lig && s < gr)) {
        static Posicao p[MAXC]; int n = cm_tabela(M, k, c->tipo == LIGA ? -1 : s, p), vis = 19, r = c->tipo == LIGA ? s : rodada_de(k); float y = 178, hh = 25, yy = 178; static const char *const h[8] = { "Pts", "J", "V", "E", "D", "GP", "GC", "SG" };
        if (n > vis) { if (L[T].topo > n - 20) L[T].topo = n - 20; if (n <= 20) L[T].topo = 0; vis = 20; hh = 24; }
        if (claro) cx(48, 148, 716, 510, PAINEL, 0);
        if (c->tipo != LIGA) te(1, 20, 60, 152, VERDE, f_("Grupo %c", 'A' + s));
        for (int i = 0; i < 8; i++) td(0, 17, 430 + (float)i * 46, 154, FRACO, h[i]);
        for (int i = L[T].topo; i < n && i < L[T].topo + vis; i++, y += hh) {
            const Posicao *q = &p[i]; int v[8] = { q->pts, q->j, q->v, q->e, q->d, q->gp, q->gc, q->gp - q->gc }, e = q->clube == EU; Cor z = c->tipo == GRUPOS ? (i < c->passam ? VERDE : 0) : i < c->sobe && c->sobe_para >= 0 ? VERDE : i >= n - c->desce && c->desce_para >= 0 ? VERMELHO : i == 0 ? 0xFFD700FF : 0;
            if (e) cx(48, y - 1, 716, hh, 0x25405FFF, 5);
            escuro_ = claro && e; if (z) cx(48, y + 1, 4, hh - 4, z, 2);
            td(1, 18, 86, y + 2, CINZA, f_("%d", i + 1)); escudo(q->clube, 96, y, 21); te(e, 19, 126, y + 2, BRANCO, cabe(e, 19, CL(q->clube)->nome, 250));
            for (int t = 0; t < 8; t++) td(t == 0, 19, 430 + (float)t * 46, y + 2, t ? CINZA : BRANCO, f_("%d", v[t]));
            escuro_ = 0;
        }
        cx(784, 152, 448, 506, PAINEL, 14); tc(1, 20, 1008, 164, BRANCO, f_("Rodada %d", r + 1)); if (c->tipo == LIGA) { tri(806, 167, 14, 3, CINZA); tri(1196, 167, 14, 1, CINZA); }
        yy = 200; for (int i = 0; i < M->ng && yy < 640; i++) { const Jogo *g = &M->g[i]; if (g->comp != k || g->fase || g->rodada != r || (c->tipo == GRUPOS && g->grupo != s)) continue; confronto(g, 794, yy, 428); yy += 44; }
        dicas(c->tipo == LIGA ? "L Competi\xC3\xA7\xC3\xA3o|H Rodada|X Voltar" : "L Competi\xC3\xA7\xC3\xA3o|H Grupo ou fase|X Voltar");
        if (claro && c->tipo == LIGA) { const int so = c->sobe > 0 && c->sobe_para >= 0, ca = c->desce > 0 && c->desce_para >= 0; explica(so && ca ? "Faixa verde: sobe. Faixa vermelha: cai." : so ? "Faixa verde: sobe de divis\xC3\xA3o." : ca ? "Faixa vermelha: cai de divis\xC3\xA3o." : NULL); }
    } else {
        int f = s - (lig ? gr : 0) + 1, n = 0, pul = L[T].topo; float y = 200; char fz[60] = "Aguardando o sorteio"; for (int i = 0; i < M->ng; i++) if (M->g[i].comp == k && M->g[i].fase == f) { cm_fase(M, &M->g[i], fz, sizeof fz); break; }
        { char *v = strchr(fz, ','); if (v) *v = 0; } if (claro) cx(220, 186, 840, 472, PAINEL, 0); tc(1, 24, 640, 156, VERDE, fz); tri(330, 160, 16, 3, CINZA); tri(934, 160, 16, 1, CINZA);
        for (int i = 0; i < M->ng; i++) n += M->g[i].comp == k && M->g[i].fase == f;
        if (pul > n - 11) pul = L[T].topo = n > 11 ? n - 11 : 0;
        for (int i = 0; i < M->ng && y < 640; i++) { const Jogo *g = &M->g[i]; if (g->comp != k || g->fase != f || pul-- > 0) continue; confronto(g, 240, y, 800); y += 41; }
        dicas(n > 11 ? "L Competi\xC3\xA7\xC3\xA3o|H Fase|X Voltar  (cima e baixo: mais jogos)" : "L Competi\xC3\xA7\xC3\xA3o|H Fase|X Voltar"); if (claro && !n) tc(0, 22, 640, 320, CINZA, "Os jogos desta fase aparecem depois do sorteio.");
    }
}
static void t_jogos(void) { lista_jogos(); cabecalho("Calend\xC3\xA1rio", data_(M->dia, 1)); rol(njg, 48, 114, 1176, 39, 14, "Nenhum jogo marcado.", ln_jogo); dicas("O Ver a partida|X Voltar"); }
static void t_fin(void) {
    const Clube *k = cf(); static const char *const n[7] = { "Bilheteria", "Cotas e patroc\xC3\xADnio", "Pr\xC3\xAAmios", "Vendas de jogadores", "Sal\xC3\xA1rios", "Compras de jogadores", "Outros" }; const Contas *q[2] = { &M->mes, &M->anoc }; int tt[2] = { 0, 0 };
    cabecalho("Finan\xC3\xA7" "as", NULL); { const struct { const char *a; int v; } c[4] = { { "Em caixa", k->saldo }, { "Receita fixa por m\xC3\xAAs", k->receita }, { "Folha por m\xC3\xAAs", cm_folha(M, EU) }, { "Valor do elenco", 0 } }; int16_t e[160]; int ne = cm_elenco(M, EU, e), ve = 0; for (int i = 0; i < ne; i++) ve += cm_valor(M, &M->j[e[i]]);
      for (int i = 0; i < 4; i++) { float x = 48 + (float)i * 299; cx(x, 116, 287, 104, PAINEL, 14); te(0, 19, x + 20, 132, CINZA, c[i].a); te(1, 32, x + 20, 164, i == 0 && c[i].v < 0 ? VERMELHO : BRANCO, din(i == 3 ? ve : c[i].v)); } }
    cx(48, 240, 1184, 410, PAINEL, 14); td(1, 20, 900, 258, CINZA, "Neste m\xC3\xAAs"); td(1, 20, 1200, 258, CINZA, "Neste ano");
    for (int i = 0; i < 8; i++) { float y = 296 + (float)i * 42; if (i < 7) te(0, 22, 72, y, BRANCO, n[i]); else te(1, 23, 72, y, BRANCO, "Resultado"); cx(72, y - 9, 1136, 1, LINHA_, 0);
        for (int s = 0; s < 2; s++) { int v = i < 7 ? ((const int32_t *)q[s])[i] : tt[s]; if (i < 7) tt[s] += v; td(i == 7, 22, s ? 1200 : 900, y, v < 0 ? VERMELHO : v ? VERDE : FRACO, v ? din(v) : "-"); } }
    dicas("X Voltar");
}
static void t_metas(void) {
    float y = 232; cabecalho("Objetivos", NULL); cx(48, 114, 1184, 92, PAINEL, 14); te(0, 20, 72, 128, CINZA, "Confian\xC3\xA7" "a da diretoria"); te(1, 32, 72, 156, tom(M->confianca + 10), f_("%d%%", M->confianca)); barra(180, 172, 1020, M->confianca, tom(M->confianca + 10));
    if (CV(confianca_minima)) td(0, 18, 1208, 130, FRACO, f_("Abaixo de %d%% voc\xC3\xAA perde o emprego", CV(confianca_minima)));
    for (int i = 0; i < M->nmeta && y < 560; i++, y += 58) { const MetaViva *v = &M->meta[i]; cx(48, y, 1184, 50, PAINEL, 10); cx(66, y + 17, 16, 16, v->estado > 0 ? VERDE : v->estado < 0 ? VERMELHO : AMARELO, 8); te(1, 22, 100, y + 13, BRANCO, v->texto); td(0, 19, 1210, y + 15, CINZA, v->estado > 0 ? "Cumprido" : v->estado < 0 ? "N\xC3\xA3o cumprido" : f_("Vale +%d ou -%d de confian\xC3\xA7" "a", v->premio, v->punicao)); }
    if (!M->nmeta) { te(0, 22, 72, y, CINZA, "A diretoria n\xC3\xA3o pediu nada nesta temporada."); y += 40; }
    for (int i = 0, n = 0; i < cfg.nvar && n < 8; i++) { if (!cfg.var_rotulo[i][0]) continue; te(0, 21, 72 + (float)(n % 2) * 592, y + 14 + (float)(n / 2) * 32, CINZA, cfg.var_rotulo[i]); td(1, 22, 600 + (float)(n % 2) * 592, y + 14 + (float)(n / 2) * 32, BRANCO, f_("%d", M->var[i])); n++; }
    dicas("X Voltar");
}
/* estatísticas */
static int16_t nu_[MAXJ]; static int nnu; static int lista_nj(int16_t *o); static void ln_nj(int i, float x, float y); static void cab_col(const char *primeira, float y); static const char *ordem_nj(void); static int acha_h(int ano, int dia);
static int cmp_gol(const void *a, const void *b) { const Jogador *x = &M->j[*(const int16_t *)a], *y = &M->j[*(const int16_t *)b]; return x->gols != y->gols ? y->gols - x->gols : x->jogos != y->jogos ? x->jogos - y->jogos : *(const int16_t *)a - *(const int16_t *)b; }
static void lista_num(void) {
    nnu = 0;
    switch (aba[NUMEROS]) {
    case 0: case 1: for (int i = 0; i < M->nj; i++) { const Jogador *j = &M->j[i]; if (j->vive && (aba[NUMEROS] ? j->gols > 0 : j->clube == EU && EU >= 0)) nu_[nnu++] = (int16_t)i; } qsort(nu_, (size_t)nnu, sizeof *nu_, cmp_gol); if (aba[NUMEROS] && nnu > 50) nnu = 50; break;
    case 2: nnu = M->nh < MAXH ? M->nh : MAXH; break;
    case 3: nnu = M->np < 400 ? M->np : 400; break;
    case 5: nnu = lista_nj(nu_); break;
    default: nnu = M->nl < 80 ? M->nl : 80; break;
    }
}
static void ln_num(int i, float x, float y, float w, float h) {
    int a = aba[NUMEROS]; (void)w; (void)h; if (a == 5) { ln_nj(nu_[i], x, y + 6); return; }
    if (a < 2) { const Jogador *j = &M->j[nu_[i]]; td(1, 20, x + 40, y + 7, CINZA, f_("%d", i + 1)); pos_(j->pos, x + 54, y + 6); te(1, 21, x + 114, y + 6, BRANCO, cabe(1, 21, j->nome, 280)); if (j->clube >= 0) { escudo(j->clube, x + 410, y + 5, 26); te(0, 20, x + 446, y + 7, CINZA, cabe(0, 20, CL(j->clube)->nome, 200)); }
        { const char *v[5] = { f_("%d", j->jogos), f_("%d", j->gols), f_("%d", j->cama), f_("%d", j->cver), j->jogos ? f_("%d,%d", j->nota / j->jogos / 10, j->nota / j->jogos % 10) : "-" }; for (int k = 0; k < 5; k++) td(k == 1, 21, x + 740 + (float)k * 100, y + 6, k == 1 ? VERDE : BRANCO, v[k]); } }
    else if (a == 2) { const Temporada *t = &M->hist[(M->nh - 1 - i) % MAXH]; int d = t->clube >= 0 ? -1 : -2; for (int k = 0; d == -1 && k < cfg.ncomp; k++) if (cfg.comp[k].tipo == LIGA && t->pos[k]) d = k; te(1, 21, x + 16, y + 6, VERDE, f_("%d", t->ano)); if (t->clube >= 0) { escudo(t->clube, x + 90, y + 5, 26); te(0, 20, x + 126, y + 7, BRANCO, cabe(0, 20, CL(t->clube)->nome, 200)); } else te(0, 20, x + 126, y + 7, FRACO, "Sem clube");
        if (d >= 0) te(0, 20, x + 340, y + 7, CINZA, cabe(0, 20, f_("%d\xC2\xBA na %s", t->pos[d], cfg.comp[d].nome), 210)); te(0, 20, x + 570, y + 7, CINZA, f_("%dV %dE %dD, %d a %d", t->v, t->e, t->d, t->gp, t->gc));
        { char b[160] = ""; int n = 0; for (int k = 0; k < cfg.ncomp && n < 120; k++) if (t->campeao[k] >= 0) n += snprintf(b + n, sizeof b - (size_t)n, "%s%s: %s", n ? ", " : "", cfg.comp[k].curto, CL(t->campeao[k])->curto); te(0, 18, x + 800, y + 8, 0xFFD700FF, cabe(0, 18, b, 366)); } }
    else if (a == 3) { const Partida *p = &M->part[(M->np - 1 - i) % 400]; if (acha_h(p->ano, p->dia) >= 0) cx(x + 74, y + 14, 8, 8, VERDE, 4); te(0, 20, x + 16, y + 7, CINZA, f_("%d", p->ano)); te(0, 20, x + 90, y + 7, BRANCO, cfg.comp[p->comp].nome); te(0, 19, x + 370, y + 7, p->casa ? AZUL : FRACO, p->casa ? "Em casa" : "Fora"); escudo(p->rival, x + 480, y + 5, 26); te(1, 21, x + 520, y + 6, BRANCO, CL(p->rival)->nome); td(1, 22, x + 1160, y + 6, p->g[0] > p->g[1] ? VERDE : p->g[0] < p->g[1] ? VERMELHO : AMARELO, p->p[0] >= 0 && p->p[0] + p->p[1] > 0 ? f_("%d x %d (%d x %d nos p\xC3\xAAnaltis)", p->g[0], p->g[1], p->p[0], p->p[1]) : f_("%d x %d", p->g[0], p->g[1])); }
    else { const Lenda *l = &M->lenda[(M->nl - 1 - i) % 80]; te(1, 21, x + 16, y + 6, BRANCO, l->nome); if (l->clube >= 0) { escudo(l->clube, x + 380, y + 5, 26); te(0, 20, x + 416, y + 7, CINZA, CL(l->clube)->nome); } td(0, 20, x + 800, y + 7, BRANCO, f_("%d jogos", l->jogos)); td(0, 20, x + 960, y + 7, VERDE, f_("%d gols", l->gols)); td(0, 20, x + 1160, y + 7, CINZA, f_("parou em %d", l->ano)); }
}
static void t_num(void) {
    static const char *const n[6] = { "Meu elenco", "Artilheiros", "Temporadas", "Partidas", "Aposentados", "Por jogador" }, *const c[5] = { "Jogos", "Gols", "Amarelos", "Vermelhos", "Nota" }; lista_num(); cabecalho("Estat\xC3\xADsticas", NULL); abas_(n, 6, aba[T]);
    if (aba[T] < 2) for (int i = 0; i < 5; i++) td(0, 17, 788 + (float)i * 100, 150, FRACO, c[i]);
    if (aba[T] == 5) cab_col("Jogos", 150);
    rol(nnu, 48, 174, 1176, 40, 12, aba[T] == 5 ? "Jogue uma partida em campo para ver os n\xC3\xBAmeros de cada jogador." : "Nada por aqui ainda.", ln_num);
    dicas(aba[T] < 2 ? "O Ver jogador|L Trocar|X Voltar" : aba[T] == 5 ? "O Todos os n\xC3\xBAmeros|Q Ordem|L Trocar|X Voltar" : aba[T] == 3 && nnu ? "O Ver a partida|L Trocar|X Voltar" : "L Trocar|X Voltar"); if (aba[T] == 5) explica(ordem_nj()); else if (aba[T] == 3 && nnu) explica("Ponto verde: tem os lances guardados.");
}
static void t_not(void) { cabecalho("Not\xC3\xAD" "cias", NULL); rol(quantas_not(), 48, 112, 1176, 60, 9, "Nenhuma not\xC3\xAD" "cia.", ln_not); dicas("X Voltar"); }

static struct { int g; char aut[2][240]; } R_;
static void t_placar(void) {
    const Jogo *g = &M->g[R_.g]; char fz[60]; const Comp *c = &cfg.comp[g->comp]; int l = g->fora == EU, a = g->g[l], b = g->g[!l], pn = g->p[0] >= 0 && g->p[0] + g->p[1] > 0;
    if (pn) { a = g->p[l]; b = g->p[!l]; }
    tc(1, 22, 640, 60, cor_comp(c->cor), c->nome); tc(0, 20, 640, 92, CINZA, cm_fase(M, g, fz, sizeof fz)); tela_ret(90, 140, 1100, 340, PAINEL, 0x121A29FF, 20, 0, 0);
    escudo(g->casa, 180, 176, 130); escudo(g->fora, 970, 176, 130); tc(1, 28, 245, 324, BRANCO, cabe(1, 28, CL(g->casa)->nome, 290)); tc(1, 28, 1035, 324, BRANCO, cabe(1, 28, CL(g->fora)->nome, 290));
    tc(1, 92, 640, 190, BRANCO, f_("%d  \xC3\x97  %d", g->g[0], g->g[1])); if (pn) tc(1, 24, 640, 296, AMARELO, f_("%d x %d nos p\xC3\xAAnaltis", g->p[0], g->p[1])); if (g->wo) tc(0, 22, 640, 296, AMARELO, "Partida abandonada");
    tc(1, 24, 640, 330, a > b ? VERDE : a < b ? VERMELHO : AMARELO, pn ? a > b ? "Classificado" : "Eliminado" : a > b ? "Vit\xC3\xB3ria" : a < b ? "Derrota" : "Empate");
    for (int s = 0; s < 2; s++) { char q[240], *p = q; float y = 372; snprintf(q, sizeof q, "%s", R_.aut[s]); while (*p && y < 470) { char *f = strchr(p, '\n'); if (f) *f = 0; tc(0, 20, s ? 1035 : 245, y, CINZA, p); y += 25; if (!f) break; p = f + 1; } }
    if (c->tipo == LIGA && EU >= 0) tc(0, 22, 640, 510, BRANCO, f_("%s est\xC3\xA1 em %d\xC2\xBA, com a rodada em andamento.", CL(EU)->nome, posicao_em(g->comp, EU)));
    for (int i = 0; i < 3 && i < quantas_not(); i++) tc(0, 20, 640, 552 + (float)i * 30, CINZA, cabe(0, 20, M->nt[(M->nn - 1 - i) % MAXN].txt, 1000));
    dicas(acha_h(M->ano, g->dia) >= 0 ? claro ? "O Continuar|T Lances e jogadores|Q An\xC3\xA1lise do auxiliar" : "O Continuar|T Lances e jogadores" : "O Continuar");
}
static void t_virada(void) {
    float y = 170; const Temporada *t = M->nh ? &M->hist[(M->nh - 1) % MAXH] : NULL; tc(1, 44, 640, 50, BRANCO, f_("Fim da temporada %d", M->ano)); if (!t) return;
    if (t->clube >= 0) tc(0, 22, 640, 108, CINZA, f_("%s: %d vit\xC3\xB3rias, %d empates e %d derrotas. %d gols feitos, %d sofridos.", CL(t->clube)->nome, t->v, t->e, t->d, t->gp, t->gc));
    for (int k = 0; k < cfg.ncomp && y < 560; k++, y += 58) { cx(140, y, 1000, 50, PAINEL, 10); cx(140, y + 10, 5, 30, rgb(cfg.comp[k].cor), 2); te(1, 21, 164, y + 14, BRANCO, cabe(1, 21, cfg.comp[k].nome, 330)); if (t->campeao[k] >= 0) { escudo(t->campeao[k], 520, y + 8, 34); te(0, 21, 566, y + 14, 0xFFD700FF, f_("Campe\xC3\xA3o: %s", CL(t->campeao[k])->nome)); } if (t->pos[k]) td(1, 21, 1116, y + 14, BRANCO, f_("Voc\xC3\xAA: %d\xC2\xBA", t->pos[k])); }
    if (t->artilheiro[0]) tc(0, 21, 640, y + 10, CINZA, f_("Artilheiro do ano: %s, com %d gols.", t->artilheiro, t->artilheiro_gols));
    dicas("O Come\xC3\xA7" "ar a pr\xC3\xB3xima temporada");
}

/* ---- janelas ---- */
enum { AC_FECHA, AC_RENOVA, AC_VENDE, AC_DISPENSA, AC_OFERTA, AC_NUM };
static const char *ac_nome(int a) { const Jogador *j = &M->j[pj]; return a == AC_RENOVA ? "Renovar contrato" : a == AC_VENDE ? (j->venda ? "Tirar da venda" : "P\xC3\xB4r \xC3\xA0 venda") : a == AC_DISPENSA ? "Dispensar" : a == AC_NUM ? "N\xC3\xBAmeros" : a == AC_OFERTA ? (j->clube < 0 ? "Contratar" : "Fazer oferta") : "Fechar"; }
static void abre_jog(int i) { if (i < 0 || i >= M->nj) return; pj = i; acs = nac = 0; if (EU >= 0 && !M->fim_temp) { if (M->j[i].clube == EU) { ac[nac++] = AC_RENOVA; ac[nac++] = AC_VENDE; ac[nac++] = AC_DISPENSA; } else if (M->j[i].vive) ac[nac++] = AC_OFERTA; } ac[nac++] = AC_NUM; ac[nac++] = AC_FECHA; P = P_JOG; }
static void j_jog(void) {
    static const char *const at[NAT] = { "Rea\xC3\xA7\xC3\xA3o", "Equil\xC3\xAD" "brio", "Resist\xC3\xAAncia", "Drible", "Velocidade", "Acelera\xC3\xA7\xC3\xA3o", "Ataque", "Defesa", "For\xC3\xA7" "a do chute", "Precis\xC3\xA3o do chute", "Passe", "T\xC3\xA9" "cnica", "Cabeceio", "Impuls\xC3\xA3o", "Efeito" };
    const Jogador *j = &M->j[pj]; Cor c; const char *s = situacao(j, &c); int id = cm_idade(M, j);
    tela_ret(140, 60, 1000, 590, 0x1B2740FF, 0x131C2EFF, 20, 2, LINHA_); pos_(j->pos, 172, 96); te(1, 34, 234, 88, BRANCO, cabe(1, 34, j->nome, 560)); if (j->clube >= 0) escudo(j->clube, 1034, 84, 74);
    te(0, 20, 172, 132, CINZA, f_("%d anos, %s, %s", id, j->pais[0] ? j->pais : "-", j->clube >= 0 ? CL(j->clube)->nome : "sem contrato"));
    { const struct { const char *a, *b; Cor c; } r[] = { { "N\xC3\xADvel", f_("%d", j->nivel / 10), tom(j->nivel / 10) }, { id < 23 ? "Pode chegar a" : "Potencial", j->clube == EU || id > 22 ? f_("%d", (j->pot > j->nivel ? j->pot : j->nivel) / 10) : f_("%d a %d", (j->pot > j->nivel ? j->pot : j->nivel) / 10 - 4, (j->pot > j->nivel ? j->pot : j->nivel) / 10 + 4), BRANCO }, { "Valor", din(cm_valor(M, j)), BRANCO }, { "Sal\xC3\xA1rio", din(j->salario), BRANCO }, { "Contrato", j->clube >= 0 ? f_("at\xC3\xA9 %d", j->fim) : "livre", BRANCO }, { "Situa\xC3\xA7\xC3\xA3o", s, c }, { "Moral", f_("%d", j->moral), tom(j->moral) }, { "F\xC3\xADsico", f_("%d%%", j->fisico), tom(j->fisico) }, { "Nesta temporada", f_("%d jogos, %d gols", j->jogos, j->gols), BRANCO }, { "Na carreira", f_("%d jogos, %d gols", j->cjogos, j->cgols), BRANCO } };
      for (int i = 0; i < 10; i++) { float y = 180 + (float)i * 35; te(0, 20, 172, y, CINZA, r[i].a); td(1, 20, 560, y, r[i].c, r[i].b); cx(172, y + 28, 388, 1, LINHA_, 0); } }
    for (int i = 0; i < NAT; i++) { float y = 180 + (float)i * 23.4f; int v = j->at[i] > 99 ? 99 : j->at[i]; te(0, 18, 610, y, CINZA, at[i]); barra(820, y + 8, 230, v, tom(v)); td(1, 18, 1106, y, BRANCO, f_("%d", v)); }
    { float x = 172, w = 936.f / (float)nac; for (int i = 0; i < nac; i++, x += w) { int f = i == acs; tela_ret(x, 576, w - 12, 46, f ? VERDE : LINHA_, f ? VERDE : LINHA_, 10, 0, 0); tc(1, nac > 4 ? 20.f : TAM(20.f, 24.f), x + (w - 12) / 2, nac > 4 ? 589.f : TAM(589.f, 586.f), f ? ESCURO : BRANCO, ac_nome(ac[i])); } }
    dicas("H Escolher|O Confirmar|X Fechar");
}
static int of_campo;
static void j_oferta(void) {
    const Jogador *j = &M->j[pj]; int livre = j->clube < 0 || !of_nova, s; tela_ret(290, 130, 700, 450, 0x1B2740FF, 0x131C2EFF, 20, 2, LINHA_); cm_quer(M, pj, &s);
    te(1, 28, 326, 160, BRANCO, f_("%s %s", of_nova ? "Oferta por" : "Renovar com", cabe(1, 28, j->nome, 420))); te(0, 19, 326, 200, CINZA, f_("Pede %s por m\xC3\xAAs%s", din(s), livre ? "." : f_(". O clube quer %s.", din(cm_pedido(M, pj)))));
    for (int i = 0; i < 4; i++) {
        static const char *const n[3] = { "Valor ao clube", "Sal\xC3\xA1rio por m\xC3\xAAs", "Dura\xC3\xA7\xC3\xA3o" }; float y = 244 + (float)i * 68; int f = of_campo == i; if (i == 0 && livre) continue;
        tela_ret(326, y, 628, 56, i == 3 ? (f ? VERDE : LINHA_) : f ? 0x25405FFF : 0x141D2EFF, i == 3 ? (f ? VERDE : LINHA_) : f ? 0x25405FFF : 0x141D2EFF, 10, 0, 0); escuro_ = claro && f && i < 3;
        if (i == 3) tc(1, TAM(23.f, 28.f), 640, y + TAM(17.f, 13.f), f ? ESCURO : BRANCO, of_nova ? "Enviar oferta" : "Renovar"); else { te(0, 21, 346, y + 18, CINZA, n[i]); tc(1, 24, 800, y + 16, BRANCO, i == 0 ? din(of_v) : i == 1 ? din(of_s) : f_("%d ano%s", of_a, of_a > 1 ? "s" : "")); if (f) { tri(650, y + 21, 15, 3, VERDE); tri(934, y + 21, 15, 1, VERDE); } }
        escuro_ = 0;
    }
    te(0, 18, 326, 528, FRACO, f_("Caixa: %s. Folha: %s por m\xC3\xAAs.", din(CL(EU)->saldo), din(cm_folha(M, EU)))); dicas("H Mudar|L Mudar muito|O Confirmar|X Voltar");
}
static void quebra(const char *t, float x, float y, float w, float tam, Cor c) { char b[220]; snprintf(b, sizeof b, "%s", t); char *p = b; while (*p) { int n = (int)strlen(p), k = n; char g = 0; if (tela_largura(0, tam, p) > w) { k = 0; for (int i = 0; i < n; i++) if (p[i] == ' ') { p[i] = 0; if (tela_largura(0, tam, p) <= w) k = i; p[i] = ' '; } if (!k) k = n; } g = p[k]; p[k] = 0; tc(0, tam, x, y, c, p); y += tam * 1.35f; if (!g) break; p += k + 1; } }
static void j_msg(void) { tela_ret(340, 230, 600, 250, 0x1B2740FF, 0x131C2EFF, 20, 2, LINHA_); if (P == P_MSG) { tc(1, 28, 640, 258, VERDE, pm_t); quebra(pm_x, 640, 314, 520, 22, BRANCO); dicas("O Continuar"); } else { tc(1, 28, 640, 258, AMARELO, "Tem certeza?"); quebra(ps_x, 640, 314, 520, 22, BRANCO); dicas("O Sim|X N\xC3\xA3o"); } }
static void j_jogo(void) {
    static const char *const n[5] = { "Jogar a partida", "Assistir ao computador", "S\xC3\xB3 o resultado", "Mudar a escala\xC3\xA7\xC3\xA3o", "Conselho do auxiliar" }; const Jogo *g = &M->g[M->pend]; char fz[60];
    tela_ret(240, 90, 800, 530, 0x1B2740FF, 0x131C2EFF, 20, 2, LINHA_); tc(1, 22, 640, 116, cor_comp(cfg.comp[g->comp].cor), cfg.comp[g->comp].nome); tc(0, 19, 640, 146, CINZA, cm_fase(M, g, fz, sizeof fz));
    escudo(g->casa, 330, 180, 90); escudo(g->fora, 860, 180, 90); tc(1, 24, 375, 282, BRANCO, cabe(1, 24, CL(g->casa)->nome, 250)); tc(1, 24, 905, 282, BRANCO, cabe(1, 24, CL(g->fora)->nome, 250)); tc(1, 40, 640, 200, CINZA, "\xC3\x97");
    tc(0, 19, 375, 314, CINZA, f_("For\xC3\xA7" "a %d", cm_forca(M, g->casa))); tc(0, 19, 905, 314, CINZA, f_("For\xC3\xA7" "a %d", cm_forca(M, g->fora)));
    if (g->perna == 2) { int s[2]; cm_soma(M, g, s); tc(0, 20, 640, 314, AMARELO, f_("Na soma: %d x %d", s[0], s[1])); }
    for (int i = 0; i < TAM(4, 5); i++) { float y = TAM(356.f, 352.f) + (float)i * TAM(62.f, 52.f); int f = pjogo == i; tela_ret(340, y, 600, TAM(52.f, 45.f), f ? VERDE : LINHA_, f ? VERDE : LINHA_, 10, 0, 0); tc(1, TAM(23.f, 28.f), 640, y + TAM(15.f, 7.f), f ? ESCURO : BRANCO, n[i]); }
    dicas("O Escolher|X Voltar"); { static const char *const d[5] = { "Voc\xC3\xAA controla o seu time em campo.", "O computador joga pelos dois times e voc\xC3\xAA s\xC3\xB3 assiste.", "Simula a partida na hora e mostra o placar.", "Troque forma\xC3\xA7\xC3\xA3o, titulares e banco antes do jogo.", "Como o advers\xC3\xA1rio joga e a escala\xC3\xA7\xC3\xA3o que ele usaria." }; explica(pjogo == 4 && com_pensando() == CR_ANTES ? "O auxiliar est\xC3\xA1 estudando o advers\xC3\xA1rio." : d[pjogo % 5]); }
}

/* ---- arquivo ---- três lugares por projeto, fora do pacote: publicar o projeto de novo não apaga a carreira */
static uint32_t soma_(const void *p, size_t n) { const uint8_t *b = p; uint32_t h = 2166136261u; while (n--) h = (h ^ *b++) * 16777619u; return h; }
static const char *arq(int i) { return f_("carreira-%08x-%d.sav", (unsigned)soma_(cfg.id, strlen(cfg.id)), i + 1); }
static int confere(const Mundo *w) {
    if (memcmp(w->magica, "FDSCAR2", 8) || w->tam != sizeof *w || w->nc < 2 || w->nc > MAXC || w->nj < 0 || w->nj > MAXJ || w->ng < 0 || w->ng > MAXG || w->usuario < -1 || w->usuario >= w->nc || w->pend < -1 || w->pend >= w->ng || w->nmeta < 0 || w->nmeta > 16 || w->nconv < 0 || w->nconv > 4 || w->nh < 0 || w->nn < 0 || w->np < 0 || w->nl < 0 || w->demitido < 0 || w->demitido > w->nc) return 0;
    for (int i = 0; i < w->nj; i++) if (w->j[i].clube < FORA || w->j[i].clube >= w->nc) return 0;
    for (int i = 0; i < w->ng; i++) if (w->g[i].comp >= cfg.ncomp || w->g[i].casa < 0 || w->g[i].casa >= w->nc || w->g[i].fora < 0 || w->g[i].fora >= w->nc) return 0;
    for (int i = 0; i < w->nc; i++) { if (w->c[i].divisao >= cfg.ncomp) return 0; for (int k = 0; k < ESC; k++) if (w->c[i].esc[k] < -1 || w->c[i].esc[k] >= w->nj) return 0; }
    for (int i = 0; i < w->nmeta; i++) if (w->meta[i].comp >= cfg.ncomp) return 0;
    return 1;
}
static int le_salvo(int i, Mundo *w) { uint32_t n, h; uint8_t *b = fds_guardado_le(arq(i), &n); int ok = 0; if (!b) return 0; if (n == sizeof *w + 4) { memcpy(&h, b + sizeof *w, 4); if (h == soma_(b, sizeof *w)) { memcpy(w, b, sizeof *w); ok = confere(w); } } free(b); return ok ? 1 : -1; }
/* carreira de ensaio (Studio): joga igual, mas não ocupa nem apaga um dos três lugares */
static int salva(void) {
    if (ensaio) return 1;
    uint8_t *b = malloc(sizeof *M + 4); uint32_t h; int ok; if (!b) return 0;
    memcpy(b, M, sizeof *M); h = soma_(b, sizeof *M); memcpy(b + sizeof *M, &h, 4); ok = fds_guardado_grava(arq(vaga_salva), b, sizeof *M + 4); free(b);
    fds_evento("carreira_salva", "\"ok\":%d,\"lugar\":%d,\"ano\":%d,\"dia\":%d", ok, vaga_salva + 1, M->ano, M->dia); return ok;
}
static void ve_salvos(void) {
    Mundo *w = malloc(sizeof *w), *velho = M; if (!w) return;
    for (int i = 0; i < 3; i++) { int r = le_salvo(i, w); memset(&slot[i], 0, sizeof slot[i]); if (!r) continue; slot[i].tem = r > 0 ? 1 : 2; if (r < 0) continue; slot[i].ano = w->ano; slot[i].dia = w->dia; snprintf(slot[i].clube, sizeof slot[i].clube, "%s", w->usuario >= 0 ? w->c[w->usuario].nome : "Sem clube");
        if (w->usuario >= 0 && w->c[w->usuario].divisao >= 0) { M = w; slot[i].pos = posicao_em(w->c[w->usuario].divisao, w->usuario); snprintf(slot[i].comp, sizeof slot[i].comp, "%s", cfg.comp[w->c[w->usuario].divisao].nome); M = velho; } }
    M = velho; free(w);
}

/* ---- partida de verdade ---- */
static struct { uint32_t a; int n, sel, tem; uint8_t novo[ESC * 12], velho[ESC * 12]; } B[8]; static int nb;
enum { PARADO, INDO, JOGANDO, SAINDO };
static int pt, pt_g, pt_fim, pt_pen, pt_lado, pt_cpu, pt_v[2], pt_dur, pt_op, pt_dur0, pt_op0, pt_gols[2], pt_contra[2][32], capa_; static uint32_t pt_quando; static Sumula S; static int16_t antes_[2][ESC]; static uint16_t gols0[MAXJ], nota0[MAXJ];
#define OPCOES 0x8007BA91u
static int select_ok(void) { return r32(0x8007EB3Cu) == (int32_t)0x80085924u; }
static void empresta(void) {            /* as tabelas do jogo, enquanto ele leva os times para a partida */
    for (int i = 0; i < nb; i++) { if (B[i].sel && !select_ok()) continue; if (!B[i].tem) { for (int k = 0; k < B[i].n; k++) B[i].velho[k] = r8(B[i].a + (uint32_t)k); B[i].tem = 1; } for (int k = 0; k < B[i].n; k++) if (r8(B[i].a + (uint32_t)k) != B[i].novo[k]) w8(B[i].a + (uint32_t)k, B[i].novo[k]); }
    if (pt_dur >= 0) w8(DURACAO, (uint8_t)pt_dur);
    w8(OPCOES, (uint8_t)pt_op);
}
static void devolve(void) {
    for (int i = 0; i < nb; i++) { int igual = B[i].tem && (!B[i].sel || select_ok()); for (int k = 0; igual && k < B[i].n; k++) igual = r8(B[i].a + (uint32_t)k) == B[i].novo[k]; if (igual) for (int k = 0; k < B[i].n; k++) w8(B[i].a + (uint32_t)k, B[i].velho[k]); }
    nb = 0; w8(OPCOES, (uint8_t)pt_op0); w8(DURACAO, (uint8_t)pt_dur0);
}
static uint8_t *bloco_(uint32_t a, int n, int sel) { B[nb].a = a; B[nb].n = n; B[nb].sel = sel; B[nb].tem = 0; memset(B[nb].novo, 0, sizeof B[nb].novo); return B[nb++].novo; }
/* bits 37 a 41 da ficha: idade menos 15 */
static void poe_idade(uint8_t *f, int idade) { int n = idade < 15 ? 0 : idade > 46 ? 31 : idade - 15; f[4] = (uint8_t)((f[4] & 0x1F) | n << 5); f[5] = (uint8_t)((f[5] & ~3) | n >> 3); }
static void monta_time(int c, int v) {
    const Clube *k = CL(c); uint8_t *n = bloco_(0x80055FF8u + (uint32_t)v * 230, 230, 0), *s = bloco_(0x80059894u + (uint32_t)v * 16, 16, 0), *f = bloco_(0x800A5124u + (uint32_t)v * 276, 276, 1), *t = bloco_(0x800BF764u + (uint32_t)v * 30, 30, 1); const int8_t *pp, *px, *py; const char *nm; uint32_t p[4]; uint8_t usado[33] = { 0 };
    for (int i = 0; i < 4; i++) p[i] = (uint32_t)r32(0x80059894u + (uint32_t)v * 16 + (uint32_t)i * 4);
    for (int i = 0; i < ESC; i++) if (k->esc[i] >= 0) usado[M->j[k->esc[i]].numero & 31] = 1;
    for (int i = 0; i < ESC; i++) {
        int num; if (k->esc[i] >= 0) { const Jogador *j = &M->j[k->esc[i]]; Jogador q = *j; memcpy(n + i * 10, j->curto, strnlen(j->curto, 10)); num = j->numero; if (num < 1 || num > 32) { for (num = 1; num < 32 && usado[num]; num++); usado[num & 31] = 1; q.numero = (uint8_t)num; } cm_ficha(&q, f + i * 12); poe_idade(f + i * 12, cm_idade(M, j)); }
        else { memcpy(n + i * 10, "JUNIOR", 6); for (num = 1; num < 32 && usado[num]; num++); usado[num & 31] = 1; if (i) { Jogador q; memset(&q, 0, sizeof q); q.pos = 4; q.numero = (uint8_t)num; q.moral = 50; q.fisico = 100; memset(q.at, 30, sizeof q.at); memcpy(q.ficha, f, 12); cm_ficha(&q, f + i * 12); } }
        p[i / 6] = (p[i / 6] & ~(31u << i % 6 * 5)) | (uint32_t)(num - 1) << i % 6 * 5;
    }
    memcpy(s, p, 16); papeis(k, &pp, &px, &py, &nm); for (int i = 0; i < 10; i++) { t[i] = (uint8_t)pp[i]; t[10 + i] = (uint8_t)px[i]; t[20 + i] = (uint8_t)py[i]; }
}
static int vaga_livre(int evita) { for (int v = 0; v < 95; v++) { int ja = v == evita; for (int i = 0; i < M->nc; i++) ja |= CL(i)->vaga == v; if (!ja) return v; } return evita ? 0 : 1; }
static int parte(int cpu) {
    const Jogo *g; int a, b; if (M->pend < 0 || pt || !fds_no_menu()) return 0;
    pt_g = M->pend; g = &M->g[pt_g]; a = CL(g->casa)->vaga; b = CL(g->fora)->vaga; if (a < 0) a = vaga_livre(b); if (b < 0 || b == a) b = vaga_livre(a);
    pt_lado = g->fora == EU; pt_cpu = cpu; pt_v[0] = a; pt_v[1] = b; cm_escala(M, g->casa, 0); cm_escala(M, g->fora, 0); nb = 0; monta_time(g->casa, a); monta_time(g->fora, b); memcpy(antes_[0], CL(g->casa)->esc, sizeof antes_[0]); memcpy(antes_[1], CL(g->fora)->esc, sizeof antes_[1]);
    pt_dur0 = r8(DURACAO); pt_op0 = r8(OPCOES); pt_dur = CV(partida_minutos); pt_op = (pt_op0 & ~7) | (cm_mata(M, g) ? 5 : 0); pt_fim = pt_pen = 0; memset(&S, 0, sizeof S); S.p[0] = S.p[1] = -1; memset(pt_contra, 0, sizeof pt_contra); pt_gols[0] = pt_gols[1] = 0;
    salva(); pt = INDO; T = FECHADA; P = SEM; capa_ = 1; fds_joga(a, b, cpu); fds_evento("carreira_jogo", "\"jogo\":%d,\"times\":[%d,%d],\"lado\":%d", pt_g, a, b, pt_lado); return 1;
}
static void anota_gols(int g) { memset(&R_, 0, sizeof R_); R_.g = g; for (int i = 0; i < M->nj; i++) { gols0[i] = M->j[i].gols; nota0[i] = M->j[i].nota; } }
static void autores(void) { const Jogo *g = &M->g[R_.g]; for (int i = 0; i < M->nj; i++) { const Jogador *j = &M->j[i]; int s = j->clube == g->fora, d = j->gols - gols0[i]; size_t n; if (d <= 0 || (j->clube != g->casa && !s)) continue; n = strlen(R_.aut[s]); if (n < 190) snprintf(R_.aut[s] + n, sizeof R_.aut[s] - n, "%s%s%s", n ? "\n" : "", j->nome, d > 1 ? f_(" (%d)", d) : ""); } }
static void le_sumula(void) {
    S.ngol = S.namar = S.nverm = S.nsai = 0;
    for (int s = 0; s < 2; s++) {
        int g = r8(GOLS + (uint32_t)s); S.g[s] = g;
        while (pt_gols[s] < g && pt_gols[s] < 32) pt_contra[s][pt_gols[s]++] = r8(0x8007B839u) == 1;
        for (int n = 0; n < g && n < 32 && S.ngol < 24; n++) { int v = r8(0x800755C4u + (uint32_t)(s * 0x80 + n * 4)); S.gol[S.ngol] = pt_contra[s][n] || v >= ESC ? -1 : antes_[s][v]; S.gol_lado[S.ngol++] = (int8_t)s; }
        for (int v = 0; v < ESC; v++) { int c = r8(0x80075568u + (uint32_t)(s * 0x17 + v)) & 15; if (antes_[s][v] < 0) continue; if (c == 1 && S.namar < 12) S.amar[S.namar++] = antes_[s][v]; if (c > 1 && S.nverm < 6) S.verm[S.nverm++] = antes_[s][v]; }
        for (int k = 0; k < 11; k++) { int v = r8(0x800756C4u + (uint32_t)(s * 23 + k)); if (v > 10 && v < ESC && antes_[s][v] >= 0 && S.nsai < 12) S.sai[S.nsai++] = antes_[s][v]; }
    }
    if (r8(0x8007B83Bu)) for (int s = 0; s < 2; s++) S.p[s] = r8(0x8007570Cu + (uint32_t)s);
}
/* ---- histórico das partidas ---- a tela de uma partida e os números de um jogador. historico.c conta e guarda. */
static Historico H; static int hp = -1, hvolta; static Lance *hl; static int nhl, hl_todos; static int16_t hi_[6000]; static int nhi;
static int nn_j, nn_ano, nn_comp, nn_volta, nn_v; static char nn_nome[28];      /* janela de números: jogador da carreira, ou, com nn_j -1, o lugar nn_v da partida aberta */
static uint32_t ns_[MAXJ][NNUM]; static uint16_t nsj_[MAXJ]; static int nj_ordem;
static const char *hbase(int i) { return f_("%08x-%d", (unsigned)soma_(cfg.id, strlen(cfg.id)), i + 1); }
static int acha_h(int ano, int dia) { for (int i = H.n - 1; i >= 0; i--) if (H.p[i].ano == ano && H.p[i].dia == dia) return i; return -1; }
static int soma_h(int jog, const char *nome, int ano, int comp, uint32_t o[NNUM]) {     /* 0 = todas as temporadas; -1 = todas as competições. A nota vem somada, só dos jogos com nota */
    int n = 0, com = 0; memset(o, 0, NNUM * sizeof *o);
    for (int i = 0; i < H.n; i++) {
        const HPartida *p = &H.p[i]; if ((ano && p->ano != ano) || (comp >= 0 && p->comp != comp)) continue;
        for (int s = 0; s < 2; s++) for (int v = 0; v < 23; v++) { const HJog *h = &p->j[s][v]; if (h->jog != jog || !h->n[N_MIN] || strcmp(h->nome, nome)) continue; for (int k = 0; k < NNUM; k++) o[k] += h->n[k]; n++; com += h->n[N_NOTA] > 0; }
    }
    o[N_NOTA] = com ? (o[N_NOTA] + (uint32_t)com / 2) / (uint32_t)com : 0; return n;
}
static const char *nota__(uint32_t n) { return n ? f_("%u,%u", n / 10, n % 10) : "-"; }
static Cor cor_nota(uint32_t n) { return !n ? CINZA : n >= 70 ? VERDE : n >= 55 ? BRANCO : VERMELHO; }
static const char *const COL_[11] = { "", "Gols", "Assist.", "Chutes", "xG", "Passes", "Dribles", "Desarmes", "Cortes", "Faltas", "Nota" };
static const float COLX[11] = { 420, 480, 556, 640, 706, 806, 896, 984, 1054, 1118, 1166 };
static void colunas(const uint32_t *n, int primeira, float x, float y) {
    const char *v[11] = { f_("%d", primeira), f_("%u", n[N_GOLS]), f_("%u", n[N_ASSIST]), f_("%u", n[N_CHUTES]), f_("%u,%02u", n[N_XG] / 100, n[N_XG] % 100), f_("%u/%u", n[N_CERTOS], n[N_PASSES]), f_("%u/%u", n[N_DRIB_OK], n[N_DRIBLES]), f_("%u", n[N_DESARMES]), f_("%u", n[N_CORTES]), f_("%u", n[N_FALTAS]), nota__(n[N_NOTA]) };
    for (int i = 0; i < 11; i++) td(i == 10, 20, x + COLX[i], y, i == 10 ? cor_nota(n[N_NOTA]) : i == 1 && n[N_GOLS] ? VERDE : BRANCO, v[i]);
}
static void cab_col(const char *primeira, float y) { te(0, 17, 48 + 66, y, FRACO, "Jogador"); for (int i = 0; i < 11; i++) td(0, 17, 48 + COLX[i], y, FRACO, i ? COL_[i] : primeira); }

/* campo com lances: quem fez o lance ataca para a direita */
static void campo_(float x, float y, float w, float h) {
    const Cor g = 0x2B6B3FFFu, r = 0xBFD9C6FFu; const float a = w * 16.5f / 105, l = h * 40.3f / 68, c = h * 18 / 68;
    cx(x, y, w, h, g, 0); tela_ret(x, y, w, h, 0, 0, 0, 2, r); cx(x + w / 2 - 1, y, 2, h, r, 0); tela_ret(x + w / 2 - c / 2, y + h / 2 - c / 2, c, c, 0, 0, c / 2, 2, r);
    tela_ret(x, y + (h - l) / 2, a, l, 0, 0, 0, 2, r); tela_ret(x + w - a, y + (h - l) / 2, a, l, 0, 0, 0, 2, r);
}
static float cpx(int v, float x, float w) { float p = ((float)v + 13088) / 26176; return x + w * (p < 0 ? 0 : p > 1 ? 1 : p); }
static float cpy(int v, float y, float h) { float p = .5f - (float)v / 17680; return y + h * (p < 0 ? 0 : p > 1 ? 1 : p); }
static Cor cor_lance(const Lance *l) { return l->tipo == L_CHUTE || l->tipo == L_GOL ? l->res == CHUTE_GOL || l->tipo == L_GOL ? 0xFFD23FFFu : l->res == CHUTE_NO_GOL ? 0xFFFFFFFFu : 0xFF9C8AFFu : l->tipo == L_FALTA || l->tipo == L_IMPEDIMENTO || !l->res ? 0xFF8080FFu : l->tipo == L_PASSE ? 0xBFE6FFFFu : 0x8CF5B0FFu; }
static void risco(const Lance *l, float x, float y, float w, float h, int grande) {
    float ax = cpx(l->x, x, w), ay = cpy(l->z, y, h), bx = cpx(l->x2, x, w), by = cpy(l->z2, y, h), d = (float)hypot(bx - ax, by - ay); const float t = grande ? 14.f : 9.f; const Cor c = cor_lance(l); int n = (int)(d / (grande ? 5 : 9));
    if (l->tipo == L_PASSE || l->tipo == L_CHUTE) { const float p = grande ? 4.f : 2.f; if (n > 90) n = 90; for (int i = 1; i <= n; i++) { const float f = (float)i / (float)(n + 1); cx(ax + (bx - ax) * f - p / 2, ay + (by - ay) * f - p / 2, p, p, c, 0); } if (grande) tela_ret(bx - 6, by - 6, 12, 12, 0, 0, 6, 3, c); }
    cx(ax - t / 2, ay - t / 2, t, t, c, t / 2);
}
static const HJog *hj(int q) { static const HJog z; return hp < 0 || q == 255 || (q & 127) > 22 ? &z : &H.p[hp].j[q >> 7][q & 127]; }
static const char *lance_txt(const Lance *l) {
    const char *p = l->para == 255 ? "" : hj(l->para)->nome;
    switch (l->tipo) {
    case L_PASSE: return l->res ? f_("passe para %s", p) : *p ? f_("passe cortado por %s", p) : "passe errado";
    case L_CHUTE: return l->res == CHUTE_GOL ? *p ? f_("GOL, passe de %s", p) : "GOL" : l->res == CHUTE_NO_GOL ? "chute defendido" : l->res == CHUTE_TRAVADO ? "chute travado" : "chute para fora";
    case L_DRIBLE: return l->res ? f_("passou por %s", p) : f_("drible parado por %s", p);
    case L_FINTA: return l->res ? "finta" : "perdeu a bola na finta";
    case L_DESARME: return *p ? f_("desarmou %s", p) : "desarme";
    case L_CORTE: return *p ? f_("cortou o passe de %s", p) : "cortou o passe";
    case L_BLOQUEIO: return *p ? f_("travou o chute de %s", p) : "travou o chute";
    case L_DEFESA: return *p ? f_("defendeu o chute de %s", p) : "defesa";
    case L_FALTA: return f_("%s%s%s", l->res == 1 ? "falta com amarelo" : l->res ? "falta com vermelho" : "falta", *p ? " em " : "", p);
    case L_IMPEDIMENTO: return "impedimento";
    case L_GOL: return l->res ? "gol contra" : "GOL";
    }
    return "";
}
static int principal(const Lance *l) { return l->tipo == L_CHUTE || l->tipo == L_GOL || l->tipo == L_IMPEDIMENTO || (l->tipo == L_FALTA && l->res); }
static void lista_hist(void) {
    nhi = 0; if (hp < 0) return;
    if (aba[PARTIDA] == 2) { for (int i = 0; i < nhl; i++) if (hl_todos || principal(&hl[i])) hi_[nhi++] = (int16_t)i; return; }
    for (int v = 0; v < 23; v++) if (H.p[hp].j[aba[PARTIDA]][v].n[N_MIN]) hi_[nhi++] = (int16_t)v;       /* na ordem da escalação: os onze e depois quem entrou */
}
static void ln_hist(int i, float x, float y, float w, float h) {
    (void)w; (void)h;
    if (aba[PARTIDA] == 2) {
        const Lance *l = &hl[hi_[i]]; const HPartida *p = &H.p[hp]; const HJog *a = hj(l->de); float k;
        td(1, 19, x + 46, y + 6, CINZA, f_("%d'", l->min)); escudo(l->de >> 7 ? p->fora : p->casa, x + 58, y + 5, 22); te(1, 20, x + 90, y + 5, BRANCO, cabe(1, 20, a->nome, 200)); k = x + 98 + tela_largura(1, 20, cabe(1, 20, a->nome, 200));
        te(l->tipo == L_CHUTE && l->res == CHUTE_GOL, 19, k, y + 6, l->res == CHUTE_GOL && l->tipo == L_CHUTE ? VERDE : CINZA, cabe(0, 19, lance_txt(l), x + w - k - 10)); return;
    }
    { const HJog *j = &H.p[hp].j[aba[PARTIDA]][hi_[i]]; uint32_t n[NNUM]; for (int k = 0; k < NNUM; k++) n[k] = j->n[k]; pos_(j->pos, x + 12, y + 5); te(1, 20, x + 66, y + 5, BRANCO, cabe(1, 20, j->nome, 290)); if (hi_[i] > 10) tri(x + 368, y + 11, 10, 0, VERDE); colunas(n, j->n[N_MIN], x, y + 5); }
}
static void t_partida(void) {
    const HPartida *p; const char *n[3]; const Comp *c; if (hp < 0 || hp >= H.n) { tc(0, 22, 640, 320, CINZA, "Nenhuma partida guardada ainda."); dicas("X Voltar"); return; }
    p = &H.p[hp]; c = &cfg.comp[p->comp < cfg.ncomp ? p->comp : 0]; lista_hist();
    cabecalho(f_("%s %d x %d %s", CL(p->casa)->curto, p->g[0], p->g[1], CL(p->fora)->curto), f_("%s, %d", c->curto, p->ano)); n[0] = CL(p->casa)->nome; n[1] = CL(p->fora)->nome; n[2] = "Lances"; abas_(n, 3, aba[T]);
    if (aba[T] < 2) { cab_col("Min.", 152); rol(nhi, 48, 176, 1176, 34, 14, "Ningu\xC3\xA9m.", ln_hist); dicas(nhi ? "O N\xC3\xBAmeros e mapa|L Trocar|X Voltar" : "L Trocar|X Voltar"); explica("Seta: entrou durante o jogo."); return; }
    rol(nhi, 48, 156, 560, 36, 14, hl_todos ? "Os lances desta partida n\xC3\xA3o foram guardados." : "Nenhum lance principal.", ln_hist);
    if (nhi) {
        const Lance *l = &hl[hi_[L[T].sel]]; Lance v = *l; const HJog *a = hj(l->de); if (l->de >> 7) { v.x = (int16_t)-v.x; v.z = (int16_t)-v.z; v.x2 = (int16_t)-v.x2; v.z2 = (int16_t)-v.z2; }
        cx(640, 156, 592, 502, PAINEL, 14); campo_(660, 176, 552, 356); risco(&v, 660, 176, 552, 356, 1);
        te(1, 24, 660, 548, BRANCO, cabe(1, 24, f_("%d'  %s", l->min, a->nome), 552)); te(0, 20, 660, 582, CINZA, cabe(0, 20, l->tipo == L_CHUTE ? f_("%s. Chance de gol: %d%%", lance_txt(l), l->extra) : lance_txt(l), 552)); te(0, 18, 660, 616, FRACO, cabe(0, 18, f_("O %s ataca para a direita.", CL(p->casa)->nome), 552));
    }
    dicas(hl_todos ? "Q S\xC3\xB3 os principais|L Trocar|X Voltar" : "Q Todos os lances|L Trocar|X Voltar");
}
static void j_num(void) {
    static const struct { const char *a; int k, de; } r[] = { { "Gols", N_GOLS, -1 }, { "Assist\xC3\xAAncias", N_ASSIST, -1 }, { "Chutes no gol", N_NOGOL, N_CHUTES }, { "Gols esperados", N_XG, -1 }, { "Passes certos", N_CERTOS, N_PASSES }, { "Passes para chute", N_CHAVE, -1 }, { "Dribles certos", N_DRIB_OK, N_DRIBLES }, { "Fintas certas", N_FINTA_OK, N_FINT_T }, { "Desarmes", N_DESARMES, -1 }, { "Cortes", N_CORTES, -1 }, { "Chutes travados", N_BLOQUEIOS, -1 }, { "Bolas perdidas", N_PERDAS, -1 }, { "Faltas feitas", N_FALTAS, -1 }, { "Faltas sofridas", N_SOFRIDAS, -1 }, { "Impedimentos", N_IMPED, -1 }, { "Defesas", N_DEFESAS, -1 }, { "Gols sofridos", N_SOFRIDOS, -1 }, { "Amarelos", N_AMAR, -1 }, { "Vermelhos", N_VERM, -1 } };
    uint32_t n[NNUM]; int jogos = 1, da = nn_j < 0, gol, q = 0; const char *nome, *sub; const HJog *m = da ? hj(nn_v) : NULL;
    if (da) { for (int k = 0; k < NNUM; k++) n[k] = m->n[k]; nome = m->nome; gol = m->pos == 0; sub = f_("%u minutos em %s %d x %d %s", n[N_MIN], CL(H.p[hp].casa)->curto, H.p[hp].g[0], H.p[hp].g[1], CL(H.p[hp].fora)->curto); }
    else { jogos = soma_h(nn_j, nn_nome, nn_ano, nn_comp, n); nome = nn_nome; gol = M->j[nn_j].pos == 0; sub = f_("%s, %s: %d jogo%s, %u minutos", nn_ano ? f_("Temporada %d", nn_ano) : "Toda a carreira", nn_comp >= 0 ? cfg.comp[nn_comp].nome : "todas as competi\xC3\xA7\xC3\xB5" "es", jogos, jogos == 1 ? "" : "s", n[N_MIN]); }
    tela_ret(90, 60, 1100, 590, 0x1B2740FF, 0x131C2EFF, 20, 2, LINHA_); te(1, 34, 122, 80, BRANCO, cabe(1, 34, nome, 800)); te(0, 20, 122, 124, CINZA, cabe(0, 20, sub, 860)); td(0, 18, 1158, 78, CINZA, "Nota"); td(1, 38, 1158, 100, cor_nota(n[N_NOTA]), nota__(n[N_NOTA]));
    for (int i = 0; i < (int)(sizeof r / sizeof *r); i++) {
        float x, y; if ((r[i].k == N_DEFESAS || r[i].k == N_SOFRIDOS) && !gol && !n[r[i].k]) continue;
        x = da ? 122.f : 122.f + (float)(q / 10) * 540; y = 164 + (float)(da ? q : q % 10) * (da ? 25.f : 44.f); q++;
        { const float w = da ? 360.f : 496.f, t = da ? 18.f : 21.f; te(0, t, x, y, CINZA, r[i].a); td(1, t, x + w, y, BRANCO, r[i].k == N_XG ? f_("%u,%02u", n[N_XG] / 100, n[N_XG] % 100) : r[i].de >= 0 ? n[r[i].de] ? f_("%u de %u (%u%%)", n[r[i].k], n[r[i].de], (n[r[i].k] * 100 + n[r[i].de] / 2) / n[r[i].de]) : "0" : f_("%u", n[r[i].k])); if (!da) cx(x, y + 34, w, 1, LINHA_, 0); }
    }
    if (!da) { if (!jogos) tc(0, 20, 640, 614, AMARELO, "Nenhuma partida jogada em campo com este filtro. Jogos simulados n\xC3\xA3o entram."); dicas("L Competi\xC3\xA7\xC3\xA3o|H Temporada ou carreira|X Voltar"); return; }
    campo_(520, 176, 638, 410); for (int i = 0; i < nhl; i++) if (hl[i].de == nn_v) risco(&hl[i], 520, 176, 638, 410, 0);
    te(0, 17, 520, 596, CINZA, nhl ? "Ataca para a direita. Azul: passe certo. Verde: drible, desarme ou corte. Branco: chute no gol." : "Os lances desta partida n\xC3\xA3o foram guardados."); if (nhl) te(0, 17, 520, 618, CINZA, "Amarelo: gol. Vermelho: errou, perdeu ou fez falta.");
    dicas("X Voltar");
}
static int abre_partida(int ano, int dia, int volta) {
    int i = acha_h(ano, dia); if (i < 0) return 0;
    hp = i; hvolta = volta; free(hl); hl = hist_lances(&H, i, &nhl); aba[PARTIDA] = H.p[i].lado; hl_todos = 0; L[PARTIDA].sel = L[PARTIDA].topo = 0; T = PARTIDA; P = SEM; return 1;
}
static void abre_num(int jog, int volta) { nn_j = jog; snprintf(nn_nome, sizeof nn_nome, "%s", M->j[jog].nome); nn_ano = M->ano; nn_comp = -1; nn_volta = volta; P = P_NUM; }
/* "Por jogador": o elenco do usuário na temporada */
static const int NJ_K[7] = { N_NOTA, N_GOLS, N_ASSIST, N_CERTOS, N_DRIB_OK, N_DESARMES, N_CORTES };
static const char *const NJ_N[7] = { "nota", "gols", "assist\xC3\xAAncias", "passes certos", "dribles certos", "desarmes", "cortes" };
static int cmp_nj(const void *a, const void *b) { const int x = *(const int16_t *)a, y = *(const int16_t *)b, k = NJ_K[nj_ordem]; return ns_[x][k] != ns_[y][k] ? ns_[x][k] < ns_[y][k] ? 1 : -1 : ns_[x][N_MIN] != ns_[y][N_MIN] ? ns_[x][N_MIN] < ns_[y][N_MIN] ? 1 : -1 : x - y; }
static int lista_nj(int16_t *o) { int16_t e[160]; int n = EU >= 0 ? cm_elenco(M, EU, e) : 0, q = 0; for (int i = 0; i < n; i++) if ((nsj_[e[i]] = (uint16_t)soma_h(e[i], M->j[e[i]].nome, M->ano, -1, ns_[e[i]]))) o[q++] = e[i]; qsort(o, (size_t)q, sizeof *o, cmp_nj); return q; }
static void hist_troca(int lugar) { free(hl); hl = NULL; nhl = 0; hp = -1; com_abre(lugar >= 0 ? hbase(lugar) : ""); if (lugar >= 0) hist_abre(&H, hbase(lugar)); else { free(H.p); memset(&H, 0, sizeof H); } }
/* fim de uma partida jogada em campo: guarda os lances e põe na carreira a nota que ela mostrou */
static void guarda_partida(const uint16_t *nota0) {
    const Jogo *g = &M->g[pt_g]; HPartida *p = calloc(1, sizeof *p); int n; const Lance *l = fds_hist_lances(&n); if (!p) return;
    p->ano = M->ano; p->dia = g->dia; p->casa = g->casa; p->fora = g->fora; p->comp = g->comp; p->lado = (uint8_t)pt_lado; memcpy(p->g, g->g, 2); memcpy(p->p, g->p, 2); p->nlance = (int16_t)n;
    for (int s = 0; s < 2; s++) for (int v = 0; v < ESC; v++) {
        HJog *h = &p->j[s][v]; const int i = antes_[s][v]; fds_hist_numeros(s, v, h->n); h->jog = (int16_t)i; if (i < 0) { snprintf(h->nome, sizeof h->nome, "J\xC3\xBAnior"); continue; }
        snprintf(h->nome, sizeof h->nome, "%s", M->j[i].nome); h->pos = M->j[i].pos; h->camisa = M->j[i].numero; if (h->n[N_NOTA] && M->j[i].nota != nota0[i]) M->j[i].nota = (uint16_t)(nota0[i] + h->n[N_NOTA]);
    }
    if (!hist_poe(&H, p, l, !ensaio)) fds_erro("carreira: nao deu para guardar o historico da partida");
    free(p);
}
static void ln_nj(int i, float x, float y) { const Jogador *j = &M->j[i]; pos_(j->pos, x + 12, y); te(1, 21, x + 66, y, BRANCO, cabe(1, 21, j->nome, 290)); colunas(ns_[i], nsj_[i], x, y); }
static const char *ordem_nj(void) { return f_("Ordem: %s", NJ_N[nj_ordem]); }
static void mostra(int t) { T = t; P = SEM; sujo = 1; }
static void diz(const char *t, const char *x, int volta) { snprintf(pm_t, sizeof pm_t, "%s", t); snprintf(pm_x, sizeof pm_x, "%s", x); pm_volta = volta; P = P_MSG; sujo = 1; }
static void termina(void) {
    const Jogo *g = &M->g[pt_g]; int ab = !pt_fim; devolve(); pt = PARADO; capa_ = 0; tela_liga(); L[CENTRAL].sel = 0;
    if (ab && CV(abandono) == 1) { mostra(CENTRAL); diz("Partida interrompida", "O jogo n\xC3\xA3o chegou ao fim e pode ser jogado de novo.", SEM); return; }
    if (ab) { memset(&S, 0, sizeof S); S.p[0] = S.p[1] = -1; S.g[!pt_lado] = 3; S.wo = 1; }
    if (cm_mata(M, g) == 1 && S.g[0] == S.g[1] && S.p[0] == S.p[1]) S.p[0] = S.p[1] = -1;
    anota_gols(pt_g); cm_resultado(M, pt_g, &S); autores(); if (!ab) { guarda_partida(nota0); if (claro) com_jogou(M->ano, g->dia); } salva(); mostra(PLACAR);
    fds_evento("carreira_resultado", "\"jogo\":%d,\"placar\":[%d,%d],\"penaltis\":[%d,%d],\"abandono\":%d,\"amarelos\":%d,\"vermelhos\":%d,\"entraram\":%d", pt_g, g->g[0], g->g[1], g->p[0], g->p[1], ab, S.namar, S.nverm, S.nsai);
}
/* jogo de volta: quem diz se acabou é a soma dos dois jogos, e não o placar do dia */
static int volta(void) { return pt >= JOGANDO && cm_mata(M, &M->g[pt_g]) == 2; }
static int acabou(CPUState *cpu) { if (!volta()) return 0; cpu->gpr[2] = !cm_empatado(M, &M->g[pt_g], r8(GOLS), r8(GOLS + 1)); return 1; }
static int no_meio(CPUState *cpu) { if (!volta()) return 0; cpu->gpr[2] = 0; return 1; }       /* a prorrogação vai até o fim */
void fds_carreira_apito(int fim) {
    if (pt != JOGANDO) return;
    if (!fim) { if (pt_cpu) fds_segue(); return; }
    le_sumula(); if ((pt_op & 4) && cm_empatado(M, &M->g[pt_g], S.g[0], S.g[1])) { pt_pen = 1; if (pt_cpu) fds_segue(); return; }
    pt_fim = 1; pt_quando = fds_quadro();
}
static void anda_partida(void) {
    int em = fds_partida() && r8(FASE) == 6;
    if (pt == INDO) {
        if (!fds_partida() || r8(FASE) != 6) empresta();
        if (!fds_pilotando()) { if (em) { pt = JOGANDO; capa_ = 0; } else { devolve(); pt = PARADO; capa_ = 0; mostra(CENTRAL); diz("N\xC3\xA3o deu para abrir a partida", "O jogo parou no caminho. Volte ao menu principal e tente de novo.", SEM); return; } }
    }
    if (pt <= JOGANDO && !pt_cpu && !fds_no_menu()) {         /* o controle 1 fica com o time do usuário, em casa ou fora */
        /* e o outro time fica sem controle nenhum: na fila dele sobraria o 1, e o cursor pularia para o adversário com a bola */
        if (pt == INDO && r8(0x800758D9u) < 4) { w8(0x800758DDu, (uint8_t)pt_lado); w8(0x800758E1u, 0); w8(0x800758E2u, 1); w8(0x800758E9u + (uint32_t)pt_lado, 0); w8(0x800758E9u + (uint32_t)!pt_lado, 1); }
        if (pt == JOGANDO && em) w8(0x800758E9u + (uint32_t)!pt_lado, 0xFF);
    }
    if (pt == JOGANDO) {
        /* ao entrar em campo os nomes e as camisas originais voltam para a tabela: os do elenco da carreira ficam por cima até o fim */
        for (int i = 0; em && i < nb; i++) if (!B[i].sel && B[i].tem) for (int j = 0; j < B[i].n; j++) if (r8(B[i].a + (uint32_t)j) != B[i].novo[j]) w8(B[i].a + (uint32_t)j, B[i].novo[j]);
        if (!pt_cpu && pt_lado && em && r8(0x8007555Fu) == 1) w8(0x8007555Fu, 2);   /* jogador contra a maquina: do lado B, que e quem arruma a lista dos penaltis */
        if (em && !pt_fim) { le_sumula(); w8(OPCOES, (uint8_t)pt_op); }
        /* só assistindo: a lista de cobradores espera o quadrado de quem manda no time, e aqui ninguém manda */
        if (em && pt_cpu && r8(SUBFASE) == 8) { int l = r8(0x80075783u) == 1; w8(0x800758FBu, l ? 0 : 0xFF); if (l && fds_quadro() % 40 == 0) fds_aperta(15); }
        /* e as telas entre um tempo e outro, inclusive a da prorrogação, esperam o start */
        { static uint32_t espera_; if (!(em && pt_cpu && !pt_fim && r8(SUBFASE) == 10)) espera_ = fds_quadro(); else if (fds_quadro() - espera_ > 420 && !fds_seguindo()) { espera_ = fds_quadro(); fds_segue(); } }
        if (em && pt_pen && r8(0x8007B83Bu) && r8(SUBFASE) == 10 && r8(0x8007550Bu) == 0x1E) { pt_fim = 1; pt_pen = 0; pt_quando = fds_quadro() - 120; }
        if (pt_fim && !pt_cpu && (fds_menus_espera() || fds_menu_aberto() || fds_frente_ocupa())) pt_quando = fds_quadro();       /* dá tempo de ver os números da partida */
        if (pt_fim && fds_quadro() - pt_quando > 240) { pt = SAINDO; capa_ = 1; fds_segue(); }
        if (fds_no_menu()) termina();
    } else if (pt == SAINDO) { if (fds_no_menu()) termina(); else if (!fds_seguindo()) fds_segue(); }
}

/* ---- controle ---- */
static void anda_dia(void);
static int bate(int v, int q, int n) { return ((v + q) % n + n) % n; }
static int anda(int n, int pula) { int d = apertou & B_BAIXO ? 1 : apertou & B_CIMA ? -1 : pula && apertou & B_DIR ? pula : pula && apertou & B_ESQ ? -pula : 0, s = L[T].sel; if (!d || n < 1) return 0; s += d; if (d == 1 || d == -1) s = bate(s, 0, n); else s = s < 0 ? 0 : s >= n ? n - 1 : s; if (s != L[T].sel) fds_som(0x50D); L[T].sel = s; return 1; }
static int troca_aba(int n) { int d = apertou & B_R1 ? 1 : apertou & B_L1 ? -1 : 0; if (!d || n < 2) return 0; aba[T] = bate(aba[T], d, n); L[T].sel = L[T].topo = 0; fds_som(0x50D); return 1; }
static void pergunta(int q, int a, const char *t) { ps_q = q; ps_a = a; snprintf(ps_x, sizeof ps_x, "%s", t); P = P_SIM; }
static void vai(int t) { L[t].sel = L[t].topo = 0; T = t; P = SEM; marcado = -1; if (t == MERCADO) mk_velho = 1; if (t == TABELAS) { tab_prep = -1; if (EU >= 0 && CL(EU)->divisao >= 0) aba[t] = CL(EU)->divisao; } if (t == JOGOS) { int p; lista_jogos(); p = EU >= 0 ? cm_proximo(M, EU) : -1; for (int i = 0; i < njg; i++) if (jg_[i] == p) { L[t].sel = i; L[t].topo = i > 6 ? i - 6 : 0; } } if (t == NOTICIAS) M->lidas = M->nn; }
/* clube sem formação própria no projeto usa a do banco do jogo, que está na memória enquanto o menu principal está aberto */
static void completa(void) {
    for (int i = 0; i < MAXC; i++) img[i] = -2;
    for (int i = 0; i < M->nc; i++) {
        Clube *k = CL(i); uint32_t a = 0x800BF764u + (uint32_t)k->vaga * 30; int ok = k->vaga >= 0 && select_ok(); if (k->papel[0]) continue;
        for (int n = 0; ok && n < 10; n++) ok = r8(a + (uint32_t)n) >= 2 && r8(a + (uint32_t)n) <= 21;
        if (ok) for (int n = 0; n < 10; n++) { k->papel[n] = (int8_t)r8(a + (uint32_t)n); k->fx[n] = (int8_t)r8(a + 10 + (uint32_t)n); k->fy[n] = (int8_t)r8(a + 20 + (uint32_t)n); }
        else { static const int8_t p[10] = { 2, 6, 7, 8, 9, 11, 14, 16, 18, 18 }, x[10] = { 12, 12, 15, 15, 23, 23, 31, 31, 41, 41 }, y[10] = { 42, 62, 22, 82, 42, 62, 28, 76, 42, 62 }; memcpy(k->papel, p, 10); memcpy(k->fx, x, 10); memcpy(k->fy, y, 10); }
        for (int n = 0; n < 10; n++) k->pos11[n + 1] = (uint8_t)papel_pos(k->papel[n]);
    }
}
static void novo_mundo(int usuario) { static uint32_t s; if (usuario < 0) s = fds_quadro() * 2654435761u ^ (uint32_t)fds_sorte(1 << 30); if (!cm_novo(M, dados, ndados, usuario, s ? s : 1)) { fds_erro("carreira: carreira.bin invalido"); T = FECHADA; } completa(); }
static void resolve(void) {                                    /* só o resultado */
    int g = M->pend; anota_gols(g); cm_simula(M, g); M->pend = -1; autores(); salva(); mostra(PLACAR); }
static void fecha_tudo(void) { com_para(); T = FECHADA; P = SEM; andando = 0; sujo = 1; }

static void trata_janela(void) {
    char r[200] = ""; int o = (apertou & B_O) != 0, x = (apertou & B_X) != 0;
    if (P == P_MSG) { if (o || x) { P = pm_volta; fds_som(0x504); } return; }
    if (P == P_SIM) {
        if (x) { P = ps_q == Q_DISPENSA ? P_JOG : SEM; fds_som(0x505); return; }
        if (!o) return;
        fds_som(0x504); P = SEM;
        if (ps_q == Q_DISPENSA) { int ok = cm_dispensa(M, ps_a, r, sizeof r); if (ok) cm_escala(M, EU, 0); diz(ok ? "Dispensado" : "N\xC3\xA3o deu", r, SEM); }
        else if (ps_q == Q_APAGA) { fds_guardado_apaga(arq(ps_a)); hist_apaga(hbase(ps_a)); com_apaga(hbase(ps_a)); ve_salvos(); }
        else if (ps_q == Q_VENDE) { int ok = cm_responde(M, ps_a, 1, r, sizeof r); if (ok) cm_escala(M, EU, 0); diz(ok ? "Vendido" : "N\xC3\xA3o deu", r, SEM); }
        else if (ps_q == Q_ASSUME && cm_assume(M, ps_a, r, sizeof r)) { com_troca(); salva(); mostra(CENTRAL); diz("Emprego novo", r, SEM); }
        return;
    }
    if (P == P_JOGO) {
        int d = apertou & B_BAIXO ? 1 : apertou & B_CIMA ? -1 : 0; if (d) { pjogo = bate(pjogo, d, TAM(4, 5)); fds_som(0x50D); }
        if (x) { P = SEM; fds_som(0x505); }
        if (o) { fds_som(0x504); if (pjogo == 3) { volta_t = CENTRAL; vai(ESCALA); } else if (pjogo == 4) { volta_t = CENTRAL; vai(COMISSAO); aba[COMISSAO] = 0; } else if (pjogo == 2) resolve(); else if (!parte(pjogo == 1)) diz("Volte ao menu principal", "A partida s\xC3\xB3 come\xC3\xA7" "a a partir do menu principal do jogo.", SEM); }
        return;
    }
    if (P == P_JOG) {
        int d = apertou & B_DIR ? 1 : apertou & B_ESQ ? -1 : 0; if (d) { acs = bate(acs, d, nac); fds_som(0x50D); }
        if (x || (o && ac[acs] == AC_FECHA)) { P = SEM; fds_som(0x505); return; }
        if (!o) return;
        fds_som(0x504);
        switch (ac[acs]) {
        case AC_NUM: abre_num(pj, P_JOG); break;
        case AC_VENDE: M->j[pj].venda = !M->j[pj].venda; break;
        case AC_DISPENSA: pergunta(Q_DISPENSA, pj, f_("Dispensar %s custa %s de rescis\xC3\xA3o.", M->j[pj].nome, din(cm_multa(M, pj)))); break;
        default: of_nova = ac[acs] == AC_OFERTA; of_v = cm_pedido(M, pj); cm_quer(M, pj, &of_s); of_a = CV(contrato_maximo) < 3 ? CV(contrato_maximo) : 3; of_campo = of_nova && M->j[pj].clube >= 0 ? 0 : 1; P = P_OFERTA; break;
        }
        return;
    }
    if (P == P_NUM) {
        if (x || o) { P = nn_volta; fds_som(0x505); return; }
        if (nn_j < 0) return;
        if (apertou & (B_ESQ | B_DIR)) { nn_ano = nn_ano ? 0 : M->ano; fds_som(0x50D); }
        if (apertou & (B_L1 | B_R1)) { nn_comp = bate(nn_comp + 1, apertou & B_R1 ? 1 : -1, cfg.ncomp + 1) - 1; fds_som(0x50D); }
        return;
    }
    if (P == P_OFERTA) {
        int pri = of_nova && M->j[pj].clube >= 0 ? 0 : 1, d = apertou & B_BAIXO ? 1 : apertou & B_CIMA ? -1 : 0, m = apertou & B_DIR ? 1 : apertou & B_ESQ ? -1 : apertou & B_R1 ? 5 : apertou & B_L1 ? -5 : 0;
        if (d) { of_campo = pri + bate(of_campo - pri, d, 4 - pri); fds_som(0x50D); }
        if (m && of_campo < 2) { int *v = of_campo ? &of_s : &of_v, p = *v / 20; p = p < 1 ? 1 : p > 1000 ? p / 100 * 100 : p > 100 ? p / 10 * 10 : p; *v += m * p; if (*v < 1) *v = 1; fds_som(0x50D); }
        if (m && of_campo == 2) { of_a += m > 0 ? 1 : -1; of_a = of_a < 1 ? 1 : of_a > CV(contrato_maximo) ? CV(contrato_maximo) : of_a; fds_som(0x50D); }
        if (x) { P = P_JOG; fds_som(0x505); }
        else if (o && of_campo < 3) { of_campo++; fds_som(0x50D); }
        else if (o) { int ok = of_nova ? cm_compra(M, pj, of_v, of_s, of_a, r, sizeof r) : cm_renova(M, pj, of_s, of_a, r, sizeof r); fds_som(ok ? 0x504 : 0x512); if (ok) { mk_velho = 1; if (of_nova) cm_escala(M, EU, 0); } diz(ok ? (of_nova ? "Contratado!" : "Renovado!") : "N\xC3\xA3o deu", r, ok ? SEM : P_OFERTA); }
    }
}
#define SO_PLACAR "Esta partida n\xC3\xA3o foi jogada em campo, ent\xC3\xA3o n\xC3\xA3o tem lances guardados."
/* ---- comissão técnica ---- o que o auxiliar e o olheiro escreveram; comissao.c pensa, aqui só desenha e aperta */
static Setor st_[8]; static int sp_[8], nsp;
static void lista_com(void) { com_setores(M, st_); nsp = 0; for (int i = 0; i < 8; i++) if (st_[i].usa) sp_[nsp++] = i; }
static int com_hoje(void) { return EU >= 0 && M->pend >= 0 && com.antes.tem && com.antes.ano == M->ano && com.antes.jogo == M->pend; }
static const Relato *com_ult(void) { if (sub[COMISSAO] >= com.ndepois) sub[COMISSAO] = com.ndepois ? com.ndepois - 1 : 0; return com.ndepois ? &com.depois[com.ndepois - 1 - sub[COMISSAO]] : NULL; }
static const ComLinha *com_nome(const Relato *r, int k) { for (int i = 0; r->tem && i < r->n; i++) if (r->l[i].tipo == LN_JOGADOR && k-- == 0) return &r->l[i]; return NULL; }
static int com_nomes(const Relato *r) { int n = 0; while (com_nome(r, n)) n++; return n; }
/* texto alinhado à esquerda, com quebra; devolve onde a próxima linha começa. pinta 0 só mede */
static float para_(const char *t, float x, float y, float w, int fn, float tam, Cor c, int pinta) {
    char b[320], *p = b; snprintf(b, sizeof b, "%s", t);
    while (*p) { int n = (int)strlen(p), k = n; char g; if (tela_largura(fn, tam, p) > w) { k = 0; for (int i = 0; i < n; i++) if (p[i] == ' ') { int c_; p[i] = 0; c_ = tela_largura(fn, tam, p) <= w; p[i] = ' '; if (!c_) break; k = i; } if (!k) k = n; } g = p[k]; p[k] = 0; if (pinta) te(fn, tam, x, y, c, p); y += tam * 1.3f; if (!g) break; p += k + 1; }
    return y;
}
/* os assuntos pedidos, um embaixo do outro, com a maior letra que couber */
static void assuntos_(const Relato *r, uint32_t quais, float x, float y, float w, float h) {
    static const char *const nome[NLN] = { "Resumo", "O advers\xC3\xA1rio", "O plano", "Atalho de t\xC3\xA1tica", "", "O que deu certo", "O que deu errado", "Destaques", "Para o pr\xC3\xB3ximo jogo", "" };
    for (float t = 23; ; t -= 1) for (int pinta = 0; pinta < 2; pinta++) {
        float yy = y; int ant = -1;
        for (int k = 0; k < NLN; k++) if (quais >> k & 1) for (int i = 0; i < r->n; i++) {
            const ComLinha *l = &r->l[i]; const char *s = l->txt; if (l->tipo != k) continue;
            if (ant >= 0) yy += ant == k ? 4 : 14;
            if (ant != k) { if (pinta) te(1, 20, x, yy, AZUL, nome[k]); yy += 27; }
            if (k == LN_ESTILO) { static char at[9][28]; char q[320]; static int de = -1, vez = -1; if (de != EU || vez != fds_motor_nomes_vez) { de = EU; vez = fds_motor_nomes_vez; fds_tatica_nomes(CL(EU)->vaga, at); } snprintf(q, sizeof q, "L2 + %s (%s): %s", com_seta(l->pos), at[l->pos < 9 ? l->pos : 0], s); yy = para_(q, x, yy, w, 0, t, BRANCO, pinta); }
            else if (k == LN_JOGADOR) { if (pinta) { pos_(l->pos, x, yy); te(1, t, x + 56, yy, BRANCO, l->nome); } yy = para_(s, x + 56, yy + t * 1.25f, w - 56, 0, t - 1, CINZA, pinta); }
            else yy = para_(s, x, yy, w, 0, t, BRANCO, pinta);
            ant = k;
        }
        if (!pinta && yy > y + h && t > 16) break;
        if (pinta) return;
    }
}
static const char *assina(const Relato *r) { return r->fonte ? "" : "S\xC3\xB3 pelos n\xC3\xBAmeros: a IA n\xC3\xA3o respondeu. Quadrado pergunta de novo."; }
static void espera_(float x, float w, float y, const char *s, const char *d) { static const char *const p[4] = { "", ".", "..", "..." }; float l = tela_largura(1, 28, s); te(1, 28, x + (w - l) / 2, y, BRANCO, f_("%s%s", s, p[fds_quadro() / 30 % 4])); tc(0, 21, x + w / 2, y + 44, CINZA, d); }
/* um nome do olheiro: quem é, quanto custa e por quê */
static void ln_nome(const ComLinha *l, float x, float y, float w, float h, int foco) {
    escuro_ = claro && foco; cx(x, y, w, h, foco ? 0x25405FFF : PAINEL, 0); pos_(l->pos, x + 12, y + 8); te(1, 22, x + 68, y + 6, BRANCO, cabe(1, 22, l->nome, 174));
    if (com_vale(M, l)) {
        const Jogador *j = &M->j[l->jog]; td(0, 19, x + 304, y + 8, CINZA, f_("%d anos", cm_idade(M, j))); td(1, 22, x + 342, y + 6, tom(j->nivel / 10), f_("%d", j->nivel / 10));
        if (j->clube == EU) te(1, 19, x + 362, y + 8, VERDE, "J\xC3\xA1 \xC3\xA9 do seu time"); else if (j->clube >= 0) { escudo(j->clube, x + 358, y + 5, 24); te(0, 19, x + 388, y + 8, CINZA, cabe(0, 19, CL(j->clube)->curto, w - 494)); td(1, 20, x + w - 14, y + 7, BRANCO, din(cm_pedido(M, l->jog))); } else td(1, 20, x + w - 14, y + 7, VERDE, "Sem contrato");
    } else td(0, 19, x + w - 14, y + 8, FRACO, "N\xC3\xA3o est\xC3\xA1 mais jogando");
    { float t = 18; while (t > 15 && para_(l->txt, 0, 0, w - 82, 0, t, 0, 0) > h - 34) t -= 1; para_(l->txt, x + 68, y + 34, w - 82, 0, t, CINZA, 1); }
    escuro_ = 0;
}
static void com_proximo(void) {
    const Relato *r = &com.antes; const Clube *k = EU >= 0 ? CL(EU) : NULL; int px; if (!k) return;
    if (!com_hoje()) {
        cx(48, 156, 1184, 500, PAINEL, 0); px = cm_proximo(M, EU);
        if (com_pensando() == CR_ANTES || M->pend >= 0) espera_(48, 1184, 350, "O auxiliar est\xC3\xA1 estudando o advers\xC3\xA1rio", "Pode jogar ou mexer na escala\xC3\xA7\xC3\xA3o enquanto isso.");
        else { tc(1, 28, 640, 340, BRANCO, "O conselho chega no dia do jogo"); if (px >= 0) { const Jogo *g = &M->g[px]; tc(0, 21, 640, 386, CINZA, f_("Pr\xC3\xB3ximo: %s x %s, %s.", CL(g->casa)->nome, CL(g->fora)->nome, data_(g->dia, 0))); } }
        dicas("L Trocar|X Voltar"); return;
    }
    com.antes.novo = 0; cx(48, 156, 640, 500, PAINEL, 0); assuntos_(r, 1u << LN_RESUMO | 1u << LN_RIVAL | 1u << LN_PLANO | 1u << LN_ESTILO, 68, 170, 600, 474);
    cx(704, 156, 528, 500, PAINEL, 0);
    if (r->forma < 0) { tc(1, 24, 968, 360, BRANCO, "Sem sugest\xC3\xA3o de escala\xC3\xA7\xC3\xA3o"); tc(0, 20, 968, 398, CINZA, "Quadrado pergunta de novo."); }
    else {
        Clube c = *k; uint8_t p[11]; int novos = 0, muda, usada = com.velha.tem; float y = 208; c.tatica = (uint8_t)r->forma; cm_posicoes(&c, p);
        for (int i = 0; i < 11; i++) { int ja = 0; for (int q = 0; q < 11; q++) ja |= (usada ? com.velha.minha[q] : k->esc[q]) == r->tit[i]; novos += !ja; }
        muda = novos || r->forma != (usada ? com.velha.tatica : k->tatica);
        te(1, 24, 724, 168, BRANCO, f_("Sugest\xC3\xA3o: %s", r->forma ? cfg.forma[r->forma - 1].nome : "forma\xC3\xA7\xC3\xA3o do clube")); td(1, 19, 1214, 172, usada ? VERDE : muda ? AMARELO : VERDE, usada ? "Em uso" : !muda ? "Igual \xC3\xA0 sua" : novos ? f_("%d troca%s", novos, novos > 1 ? "s" : "") : "Muda a forma\xC3\xA7\xC3\xA3o");
        for (int i = 0; i < 11; i++, y += 27) {
            const int a = r->tit[i]; const Jogador *j; int ja = 0; if (a < 0 || a >= M->nj) continue;
            j = &M->j[a]; for (int q = 0; q < 11; q++) ja |= (usada ? com.velha.minha[q] : k->esc[q]) == a;
            if (!ja) cx(704, y - 2, 6, 25, VERDE, 0); pos_(p[i], 724, y); te(ja ? 0 : 1, 20, 780, y + 1, BRANCO, cabe(1, 20, j->nome, 230)); if (!ja) te(1, 17, 1030, y + 3, VERDE, "entra");
            if (cm_encaixe(j->pos, p[i]) < 85) te(0, 17, 1096, y + 3, AMARELO, f_("\xC3\xA9 %s", POS[j->pos & 7])); td(1, 20, 1214, y + 1, tom(j->nivel / 10), f_("%d", j->nivel / 10));
        }
        cx(724, 510, 490, 2, LINHA_, 0);
        if (!muda) para_("Sua escala\xC3\xA7\xC3\xA3o j\xC3\xA1 \xC3\xA9 a que o auxiliar usaria.", 724, 518, 490, 0, 19, CINZA, 1);
        else for (float t = 19, ok = 0; !ok; t -= 1) for (int pinta = 0; pinta < 2; pinta++) {
            char q[320]; float yy = 518;
            for (int i = 0; i < r->n; i++) if (r->l[i].tipo == LN_MUDANCA) { snprintf(q, sizeof q, "%s%s%s", strstr(r->l[i].txt, r->l[i].nome) ? "" : r->l[i].nome, strstr(r->l[i].txt, r->l[i].nome) ? "" : ": ", r->l[i].txt); yy = para_(q, 724, yy, 490, 0, t, CINZA, pinta) + 3; }
            if (!pinta && yy > 652 && t > 15) break;
            ok = 1;
        }
    }
    dicas(r->forma < 0 ? "Q Perguntar de novo|L Trocar|X Voltar" : com.velha.tem ? "T Voltar \xC3\xA0 minha escala\xC3\xA7\xC3\xA3o|Q Perguntar de novo|L Trocar|X Voltar" : "O Usar esta escala\xC3\xA7\xC3\xA3o|Q Perguntar de novo|L Trocar|X Voltar"); explica(r->fonte ? NULL : "S\xC3\xB3 pelos n\xC3\xBAmeros: a IA n\xC3\xA3o respondeu.");
}
static void com_partida(void) {
    Relato *r = (Relato *)com_ult(); int i;
    if (com_pensando() == CR_DEPOIS || com.falta_ano) { cx(48, 156, 1184, 500, PAINEL, 0); espera_(48, 1184, 350, "O auxiliar est\xC3\xA1 revendo o jogo", "A an\xC3\xA1lise fica guardada aqui."); dicas("L Trocar|X Voltar"); return; }
    if (!r) { cx(48, 156, 1184, 500, PAINEL, 0); tc(1, 28, 640, 340, BRANCO, "Nenhuma partida analisada"); tc(0, 21, 640, 386, CINZA, "Jogue uma partida em campo e o auxiliar explica o que aconteceu."); dicas("L Trocar|X Voltar"); return; }
    r->novo = 0; i = acha_h(r->ano, r->dia); cx(48, 156, 1184, 64, PAINEL, 0);
    if (i >= 0) { const HPartida *z = &H.p[i]; escudo(z->casa, 430, 164, 48); escudo(z->fora, 802, 164, 48); td(1, 26, 416, 173, BRANCO, cabe(1, 26, CL(z->casa)->nome, 340)); te(1, 26, 864, 173, BRANCO, cabe(1, 26, CL(z->fora)->nome, 340)); tc(1, 38, 640, 164, BRANCO, f_("%d  \xC3\x97  %d", z->g[0], z->g[1])); }
    cx(48, 236, 584, 420, PAINEL, 0); cx(648, 236, 584, 420, PAINEL, 0); assuntos_(r, 1u << LN_RESUMO | 1u << LN_BOM | 1u << LN_RUIM, 68, 250, 544, 394); assuntos_(r, 1u << LN_JOGADOR | 1u << LN_PROXIMO, 668, 250, 544, 394);
    dicas(com.ndepois > 1 ? "O Lances da partida|H Outras partidas|L Trocar|X Voltar" : "O Lances da partida|L Trocar|X Voltar"); explica(r->fonte ? com.ndepois > 1 ? f_("%d de %d", sub[COMISSAO] + 1, com.ndepois) : NULL : "S\xC3\xB3 pelos n\xC3\xBAmeros: a IA n\xC3\xA3o respondeu.");
}
static void com_elenco(void) {
    static const char *const sit[3] = { "Bom", "Aten\xC3\xA7\xC3\xA3o", "Fraco" }; Relato *r = &com.elenco; int s = L[T].sel, n = com_nomes(r); float y = 184; lista_com();
    cx(48, 156, 560, 500, PAINEL, 0); te(0, 17, 124, 162, FRACO, "Titulares por posi\xC3\xA7\xC3\xA3o"); td(0, 17, 372, 162, FRACO, "Seu n\xC3\xADvel"); td(0, 17, 462, 162, FRACO, "Divis\xC3\xA3o"); td(0, 17, 592, 162, FRACO, "Situa\xC3\xA7\xC3\xA3o");
    for (int i = 0; i < nsp; i++, y += 33) {
        static const char *const nm[8] = { "Goleiro", "Zagueiros", "Laterais", "Volantes", "Meias", "Armadores", "Atacantes", "Pontas" }; const Setor *q = &st_[sp_[i]]; const int v = com_situacao(q); const Cor c = v == 2 ? VERMELHO : v ? AMARELO : VERDE;
        escuro_ = claro && s == i; if (s == i) cx(48, y, 560, 32, 0x25405FFF, 0); else cx(64, y + 31, 528, 1, LINHA_, 0); pos_(sp_[i], 66, y + 5); te(1, 21, 124, y + 4, BRANCO, f_("%s (%d de %d)", nm[sp_[i]], q->usa, q->opcoes)); td(1, 21, 372, y + 4, BRANCO, f_("%d,%d", q->meu / 10, q->meu % 10)); td(0, 20, 462, y + 5, CINZA, f_("%d,%d", q->liga / 10, q->liga % 10)); td(1, 20, 592, y + 5, c, sit[v]); escuro_ = 0;
    }
    y += 12; if (s < nsp) {
        const Setor *q = &st_[sp_[s]]; const char *t = NULL; for (int i = 0; r->tem && i < r->n; i++) if (r->l[i].tipo == LN_CARENCIA && r->l[i].pos == sp_[s]) t = r->l[i].txt;
        if (!t) t = f_("Idade m\xC3\xA9" "dia %d anos%s%s.", q->idade, q->acaba ? f_(", %d com contrato no fim", q->acaba) : "", q->fora ? f_(", %d fora por les\xC3\xA3o", q->fora) : "");
        y = para_(t, 66, y, 524, 0, 20, BRANCO, 1) + 10;
    }
    if (r->tem) { float t = 20; while (t > 16 && para_(r->l[0].txt, 66, y, 524, 0, t, 0, 0) > 650) t -= 1; if (r->n && r->l[0].tipo == LN_RESUMO) para_(r->l[0].txt, 66, y, 524, 0, t, CINZA, 1); r->novo = 0; }
    if (n) for (int i = 0; i < n; i++) ln_nome(com_nome(r, i), 624, 156 + (float)i * 101, 608, 96, s == nsp + i);
    else { cx(624, 156, 608, 500, PAINEL, 0); if (com_pensando() == CR_ELENCO || !r->tem) espera_(624, 608, 350, "O olheiro est\xC3\xA1 procurando nomes", "Ele olha as posi\xC3\xA7\xC3\xB5" "es mais fracas do elenco."); else { tc(1, 24, 928, 350, BRANCO, "Nenhum nome desta vez"); tc(0, 20, 928, 390, CINZA, cm_janela(M, M->dia) ? "Ningu\xC3\xA9m melhor cabe no caixa agora." : "Janela fechada e ningu\xC3\xA9m sem clube serve."); } }
    dicas(s < nsp ? "O Mandar procurar|Q Atualizar|L Trocar|X Voltar" : "O Ver jogador|Q Atualizar|L Trocar|X Voltar"); explica(com_pensando() == CR_ELENCO ? "Olheiro trabalhando" : r->tem && !r->fonte ? "S\xC3\xB3 pelos n\xC3\xBAmeros: a IA n\xC3\xA3o respondeu." : NULL);
}
static void com_missao(void) {
    static const char *const cp[4] = { "Posi\xC3\xA7\xC3\xA3o", "Idade", "Perfil", "Pre\xC3\xA7o at\xC3\xA9" }, *const id[5] = { "Qualquer", "At\xC3\xA9 21 anos", "At\xC3\xA9 25 anos", "At\xC3\xA9 29 anos", "30 ou mais" }, *const pf[NPF] = { "Qualquer", "Pronto para jogar", "Promessa", "Barato", "Sem contrato" }, *const ps[8] = { "Goleiro", "Zagueiro", "Lateral", "Volante", "Meia", "Armador", "Atacante", "Ponta" };
    Relato *r = &com.alvo; int s = L[T].sel, n = com_nomes(r), fora = com.missao.fora, falta = com.missao.volta - M->base - M->dia; const char *v[4] = { ps[com.missao.pos & 7], id[com.missao.idade], pf[com.missao.perfil], com_teto[com.missao.preco] ? din(com_teto[com.missao.preco]) : "O que houver em caixa" };
    cx(48, 156, 560, 500, PAINEL, 0);
    for (int i = 0; i < 4; i++) { float y = 172 + (float)i * 56; int f = s == i && !fora; escuro_ = claro && f; if (f) cx(48, y, 560, 54, 0x25405FFF, 0); te(0, 21, 68, y + 15, CINZA, cp[i]); tc(1, 23, 420, y + 13, fora ? CINZA : BRANCO, v[i]); if (f) { tri(262, y + 20, 14, 3, VERDE); tri(566, y + 20, 14, 1, VERDE); } escuro_ = 0; }
    { int f = s == 4; tela_ret(68, 408, 520, 52, f ? VERDE : LINHA_, f ? VERDE : LINHA_, 10, 0, 0); tc(1, 26, 328, 419, f ? ESCURO : BRANCO, fora ? "Chamar de volta" : "Mandar o olheiro"); }
    if (fora) para_(falta > 0 ? f_("O olheiro est\xC3\xA1 na estrada. Volta em %d dia%s de carreira.", falta, falta > 1 ? "s" : "") : "O olheiro chegou e est\xC3\xA1 escrevendo o relat\xC3\xB3rio.", 68, 484, 520, 0, 21, BRANCO, 1); else para_(f_("Ele volta em %d dias de carreira com tr\xC3\xAAs a cinco nomes que cabem no pedido. A proposta quem faz \xC3\xA9 voc\xC3\xAA.", COM_PRAZO), 68, 484, 520, 0, 21, CINZA, 1);
    if (r->tem) { r->novo = 0; if (r->n && r->l[0].tipo == LN_RESUMO) para_(r->l[0].txt, 68, 566, 520, 0, 18, CINZA, 1); }
    if (n) for (int i = 0; i < n; i++) ln_nome(com_nome(r, i), 624, 156 + (float)i * 101, 608, 96, s == 5 + i); else { cx(624, 156, 608, 500, PAINEL, 0); tc(1, 24, 928, 350, BRANCO, r->tem ? "Ningu\xC3\xA9m cabe nesse pedido" : "Nenhuma miss\xC3\xA3o ainda"); tc(0, 20, 928, 390, CINZA, r->tem ? "Tente outra idade ou um pre\xC3\xA7o maior." : "Os nomes da \xC3\xBAltima miss\xC3\xA3o aparecem aqui."); }
    dicas(s < 4 && !fora ? "H Mudar|L Trocar|X Voltar" : s < 5 ? "O Confirmar|L Trocar|X Voltar" : "O Ver jogador|L Trocar|X Voltar"); explica(r->tem && !r->fonte && n ? "S\xC3\xB3 pelos n\xC3\xBAmeros: a IA n\xC3\xA3o respondeu." : NULL);
}
static void t_comissao(void) {
    const char *n[4]; int novo[4] = { com.antes.novo && com_hoje(), 0, com.elenco.novo, com.alvo.novo }; static const char *const b[4] = { "Pr\xC3\xB3ximo jogo", "\xC3\x9Altima partida", "Elenco", "Miss\xC3\xA3o do olheiro" }; for (int i = 0; i < com.ndepois; i++) novo[1] |= com.depois[i].novo; for (int i = 0; i < 4; i++) n[i] = novo[i] && aba[T] != i ? f_("%s (novo)", b[i]) : b[i];
    cabecalho("Comiss\xC3\xA3o t\xC3\xA9" "cnica", NULL); abas_(n, 4, aba[T]); if (aba[T] == 0) com_proximo(); else if (aba[T] == 1) com_partida(); else if (aba[T] == 2) com_elenco(); else com_missao();
}
static void trata_com(int o, int q, int t) {
    int d = apertou & B_DIR ? 1 : apertou & B_ESQ ? -1 : 0; const ComLinha *l = NULL; troca_aba(4);
    switch (aba[T]) {
    case 0: if (!com_hoje()) return; if (q && !com_pensando()) { com_refaz(M, CR_ANTES); fds_som(0x504); return; }
        if (com.velha.tem ? t : o && com.antes.forma >= 0) { fds_som(0x504); if (com.velha.tem) com_volta(M); else com_usa(M); } return;
    case 1: if (com_pensando() == CR_DEPOIS || !com.ndepois) return; if (d) { sub[T] = bate(sub[T], d, com.ndepois); fds_som(0x50D); } if (q && !com_pensando() && !sub[T] && !com_ult()->fonte) { com_refaz(M, CR_DEPOIS); fds_som(0x504); return; }
        if (o) { const Relato *r = com_ult(); fds_som(0x504); if (!abre_partida(r->ano, r->dia, COMISSAO)) diz("S\xC3\xB3 o resultado", SO_PLACAR, SEM); } return;
    case 2: lista_com(); { int n = com_nomes(&com.elenco); anda(nsp + n, 0); if (d > 0 && L[T].sel < nsp && n) { L[T].sel = nsp; fds_som(0x50D); } else if (d < 0 && L[T].sel >= nsp) { L[T].sel = 0; fds_som(0x50D); } }
        if (q && !com_pensando()) { com_refaz(M, CR_ELENCO); L[T].sel = 0; fds_som(0x504); return; }
        if (!o) return;
        fds_som(0x504); if (L[T].sel < nsp) { if (!com.missao.fora) com.missao.pos = (uint8_t)sp_[L[T].sel]; aba[T] = 3; L[T].sel = 4; return; }
        l = com_nome(&com.elenco, L[T].sel - nsp); break;
    default: { static const int max[4] = { 8, 5, NPF, 6 }; uint8_t *v[4] = { &com.missao.pos, &com.missao.idade, &com.missao.perfil, &com.missao.preco }; anda(5 + com_nomes(&com.alvo), 0); if (com.missao.fora && L[T].sel < 4) L[T].sel = apertou & B_CIMA && com_nomes(&com.alvo) ? 4 + com_nomes(&com.alvo) : 4;
        if (d && L[T].sel < 4) { *v[L[T].sel] = (uint8_t)bate(*v[L[T].sel], d, max[L[T].sel]); fds_som(0x50D); }
        if (!o) return;
        if (L[T].sel < 4) { L[T].sel++; fds_som(0x50D); return; }
        fds_som(0x504); if (L[T].sel == 4) { if (com.missao.fora) com_chama(); else com_manda(M); return; }
        l = com_nome(&com.alvo, L[T].sel - 5); break; }
    }
    if (l && com_vale(M, l)) abre_jog(l->jog); else fds_som(0x512);
}
/* a cada quadro com a carreira aberta: um relato novo acende o aviso e, na volta da missão, para o calendário */
static void anda_com(void) {
    int k; if (!claro || !M || EU < 0) return;
    k = com_anda(M, &H); if (com_pensando() && T == COMISSAO && fds_quadro() % 30 == 0) sujo = 1;
    if (!k) return;
    sujo = 1; if (k == CR_MISSAO) andando = 0;
    if (T == COMISSAO || (k == CR_ANTES && P == P_JOGO)) return;
    snprintf(aviso, sizeof aviso, "%s", k == CR_ANTES ? "O auxiliar j\xC3\xA1 tem o conselho para o jogo de hoje." : k == CR_DEPOIS ? "A an\xC3\xA1lise da partida est\xC3\xA1 em Comiss\xC3\xA3o t\xC3\xA9" "cnica." : k == CR_MISSAO ? f_("O olheiro voltou com %d nome%s. Veja em Comiss\xC3\xA3o t\xC3\xA9" "cnica.", com_nomes(&com.alvo), com_nomes(&com.alvo) == 1 ? "" : "s") : "O olheiro avaliou o seu elenco. Veja em Comiss\xC3\xA3o t\xC3\xA9" "cnica."); aviso_ate = fds_quadro() + 300;
}
static void trata(void) {
    int o = (apertou & B_O) != 0, x = (apertou & B_X) != 0, q = (apertou & B_QUAD) != 0, t = (apertou & B_TRI) != 0;
    if (P) { trata_janela(); return; }
    switch (T) {
    case INICIO: { int d = apertou & B_DIR ? 1 : apertou & B_ESQ ? -1 : 0, s; if (d) { L[T].sel = bate(L[T].sel, d, 3); fds_som(0x50D); } s = L[T].sel;
        if (x) { fds_som(0x505); fecha_tudo(); return; }
        if (q && slot[s].tem) pergunta(Q_APAGA, s, slot[s].tem == 1 ? f_("A carreira com o %s ser\xC3\xA1 apagada para sempre.", slot[s].clube) : "O arquivo ser\xC3\xA1 apagado para sempre.");
        if (o && slot[s].tem != 2) { fds_som(0x504); vaga_salva = s; ensaio = 0; if (slot[s].tem && le_salvo(s, M) == 1) { hist_troca(s); completa(); vai(CENTRAL); } else if (!slot[s].tem) { int lg[MAXK]; novo_mundo(-1); if (T) { ligas(lg); vai(CLUBES); aba[CLUBES] = lg[0]; } } }
        return; }
    case CLUBES: { int lg[MAXK], n = ligas(lg), s = 0; for (int i = 0; i < n; i++) if (lg[i] == aba[T]) s = i; if (apertou & (B_L1 | B_R1) && n > 1) { aba[T] = lg[bate(s, apertou & B_R1 ? 1 : -1, n)]; L[T].sel = L[T].topo = 0; fds_som(0x50D); } lista_clubes(); anda(ncl, 6);
        if (x) { fds_som(0x505); vai(INICIO); ve_salvos(); }
        if (o && ncl) { fds_som(0x504); novo_mundo(cl_[L[T].sel]); if (T) { hist_apaga(hbase(vaga_salva)); com_apaga(hbase(vaga_salva)); hist_troca(vaga_salva); salva(); vai(CENTRAL); } }
        return; }
    case CENTRAL: {
        if (andando) { if (x || o) { andando = 0; fds_som(0x505); } return; }
        { int d = apertou & B_BAIXO ? 1 : apertou & B_CIMA ? -1 : 0; if (d) { do L[T].sel = bate(L[T].sel, d, NMN); while (!mn_vale(L[T].sel)); fds_som(0x50D); } }
        if (x || (o && L[T].sel == MN_SAIR)) { fds_som(0x505); if (salva()) fecha_tudo(); else diz("N\xC3\xA3o salvou", "O arquivo n\xC3\xA3o p\xC3\xB4" "de ser gravado. Veja se h\xC3\xA1 espa\xC3\xA7o no disco.", SEM); return; }
        if (!o) return;
        fds_som(0x504);
        if (L[T].sel != MN_ANDA) { vai(L[T].sel == MN_PROP && EU < 0 ? CONVITES : MN_TELA[L[T].sel]); if (T == COMISSAO) { int nd = 0; for (int i = 0; i < com.ndepois; i++) nd |= com.depois[i].novo; aba[T] = com.antes.novo && com_hoje() ? 0 : nd ? 1 : com.alvo.novo ? 3 : com.elenco.novo ? 2 : aba[T]; } return; }
        if (M->fim_temp) mostra(VIRADA); else if (M->pend >= 0) { pjogo = 0; P = P_JOGO; } else { andando = 1; anda_dia(); }
        return; }
    case PLACAR: if (q && claro && acha_h(M->ano, M->g[R_.g].dia) >= 0) { fds_som(0x504); vai(COMISSAO); aba[COMISSAO] = 1; sub[COMISSAO] = 0; return; } if (t && abre_partida(M->ano, M->g[R_.g].dia, PLACAR)) { fds_som(0x504); return; } if (o || x) { fds_som(0x504); vai(CENTRAL); } return;
    case VIRADA: if (o) { fds_som(0x504); cm_proxima(M); salva(); vai(CENTRAL); } return;
    default: break;
    }
    if (T == ESCALA && marcado >= 0 && x) { marcado = -1; fds_som(0x505); return; }
    if (T == PARTIDA && x) { fds_som(0x505); T = hvolta ? hvolta : CENTRAL; return; }
    if (x) { int s = L[CENTRAL].sel; fds_som(0x505); if (T == COMISSAO) com_guarda(); if ((T == ESCALA || T == COMISSAO) && M->pend >= 0 && volta_t == CENTRAL) { volta_t = 0; T = CENTRAL; P = P_JOGO; } else vai(CENTRAL); L[CENTRAL].sel = s; return; }
    switch (T) {
    case COMISSAO: trata_com(o, q, t); break;
    case ELENCO: case BASE: lista_elenco(); anda(nel, 10); if (o && nel) { fds_som(0x504); abre_jog(el[L[T].sel]); } break;
    case ESCALA: lista_escala(); anda(nes, 0);
        if (apertou & (B_L1 | B_R1)) { CL(EU)->tatica = (uint8_t)bate(CL(EU)->tatica, apertou & B_R1 ? 1 : -1, cfg.nforma + 1); cm_escala(M, EU, 1); marcado = -1; fds_som(0x50D); }
        if (q) { cm_escala(M, EU, 1); marcado = -1; fds_som(0x504); }
        if (t && es_[L[T].sel] >= 0) { fds_som(0x504); abre_jog(es_[L[T].sel]); }
        if (o) { int a = marcado, b = L[T].sel;
            if (a < 0) { marcado = b; fds_som(0x504); }
            else { int16_t ja = es_[a], jb = es_[b]; marcado = -1;
                if (a != b && ((a < 11 && jb >= 0 && !cm_pode(&M->j[jb])) || (b < 11 && ja >= 0 && !cm_pode(&M->j[ja])))) { fds_som(0x512); diz("N\xC3\xA3o pode jogar", f_("%s est\xC3\xA1 machucado ou suspenso.", M->j[a < 11 && jb >= 0 && !cm_pode(&M->j[jb]) ? jb : ja].nome), SEM); }
                else if (a != b) { for (int i = 0; i < ESC; i++) M->minha[i] = CL(EU)->esc[i]; if (a < ESC) M->minha[a] = jb; if (b < ESC) M->minha[b] = ja; cm_escala(M, EU, 0); fds_som(0x504); } } }
        break;
    case MERCADO: if (troca_aba(9)) mk_velho = 1;
        if (q) { mk_ordem = bate(mk_ordem, 1, 4); mk_velho = 1; L[T].sel = 0; fds_som(0x50D); }
        if (t) { mk_filtro = bate(mk_filtro, 1, 4); mk_velho = 1; L[T].sel = 0; fds_som(0x50D); }
        if (mk_velho) lista_mercado(); anda(nmk, 12); if (o && nmk) { fds_som(0x504); abre_jog(mk[L[T].sel]); } break;
    case PROPOSTAS: lista_prop(); anda(npr, 0); if (!npr) break; { int p = pr_[L[T].sel]; const Proposta *v = &M->prop[p]; if (t) { fds_som(0x504); abre_jog(v->jog); } else if (q) { char r[200]; cm_responde(M, p, 0, r, sizeof r); fds_som(0x505); } else if (o) { fds_som(0x504); pergunta(Q_VENDE, p, f_("Vender %s ao %s por %s?", M->j[v->jog].nome, CL(v->clube)->nome, din(v->valor))); } } break;
    case CONVITES: anda(M->nconv, 0); if (o && M->nconv) { fds_som(0x504); pergunta(Q_ASSUME, L[T].sel, f_("Assumir o %s?", CL(M->convite[L[T].sel])->nome)); } break;
    case TABELAS: if (troca_aba(cfg.ncomp)) tab_prep = -1; if (apertou & B_DIR) { sub[T]++; L[T].topo = 0; fds_som(0x50D); } if (apertou & B_ESQ && sub[T]) { sub[T]--; L[T].topo = 0; fds_som(0x50D); } if (apertou & B_BAIXO) L[T].topo++; if (apertou & B_CIMA && L[T].topo) L[T].topo--; break;
    case JOGOS: lista_jogos(); anda(njg, 10); if (o && njg && M->g[jg_[L[T].sel]].feito) { fds_som(0x504); if (!abre_partida(M->ano, M->g[jg_[L[T].sel]].dia, JOGOS)) diz("S\xC3\xB3 o resultado", SO_PLACAR, SEM); } break;
    case PARTIDA: troca_aba(3); if (q && aba[T] == 2) { hl_todos = !hl_todos; L[T].sel = L[T].topo = 0; fds_som(0x50D); } lista_hist(); anda(nhi, 10); if (o && nhi && aba[T] < 2) { fds_som(0x504); nn_j = -1; nn_v = aba[T] << 7 | hi_[L[T].sel]; nn_volta = SEM; P = P_NUM; } break;
    case NUMEROS: troca_aba(6); if (q && aba[T] == 5) { nj_ordem = bate(nj_ordem, 1, 7); L[T].sel = L[T].topo = 0; fds_som(0x50D); } lista_num(); anda(nnu, 10); if (!o || !nnu) break;
        if (aba[T] < 2) { fds_som(0x504); abre_jog(nu_[L[T].sel]); }
        else if (aba[T] == 5) { fds_som(0x504); abre_num(nu_[L[T].sel], SEM); }
        else if (aba[T] == 3) { const Partida *p = &M->part[(M->np - 1 - L[T].sel) % 400]; fds_som(0x504); if (!abre_partida(p->ano, p->dia, NUMEROS)) diz("S\xC3\xB3 o resultado", SO_PLACAR, SEM); }
        break;
    case NOTICIAS: anda(quantas_not(), 8); break;
    default: break;
    }
}
static void anda_dia(void) {
    switch (cm_dia(M)) {
    case TEM_JOGO: andando = 0; cm_escala(M, EU, 0); P = P_JOGO; pjogo = 0; fds_som(0x504); break;
    case PARE: andando = 0; salva(); if (M->demitido && EU < 0 && M->nconv && M->nt[(M->nn - 1) % MAXN].tipo == 3) diz("Voc\xC3\xAA foi demitido", "A diretoria perdeu a confian\xC3\xA7" "a. Veja os convites de outros clubes.", SEM); else { snprintf(aviso, sizeof aviso, "%s", M->nn ? M->nt[(M->nn - 1) % MAXN].txt : ""); aviso_ate = fds_quadro() + 240; } break;
    case ACABOU_TEMPORADA: andando = 0; salva(); mostra(VIRADA); break;
    default: break;
    }
}

/* ---- ligação com os outros módulos ---- */
int fds_carreira_abre(void) {
    if (!tem || !fds_ligado || T || pt || !fds_no_menu() || !tela_viva()) return 0;
    if (!M && !(M = calloc(1, sizeof *M))) return 0;
    tela_liga(); L[INICIO].sel = vaga_salva; T = INICIO; P = SEM; ve_salvos(); sujo = 1; fds_som(0x504); return 1;
}
int fds_carreira_competicao(void) { return pt == INDO || pt == JOGANDO ? M->g[pt_g].comp : -1; }
int fds_carreira_ocupa(void) { return T || capa_ || sujo; }
int fds_carreira_controle(int c, uint16_t v, uint16_t novo, int livre) {   /* 1 = o botão é da carreira */
    if (T) { apertou |= novo; if (c == 0 || v) segura = v; return 1; }
    return livre && novo & bt_abre && fds_carreira_abre();
}
void fds_carreira_convite(void) {       /* no menu principal, uma etiqueta diz qual botão abre a carreira */
    static const struct { int b; const char *n; } n[] = { { B_SELECT, "Select" }, { B_L1, "L1" }, { B_R1, "R1" }, { B_L2, "L2" }, { B_R2, "R2" }, { B_TRI, "Tri\xC3\xA2ngulo" }, { B_QUAD, "Quadrado" } }; const char *s = ""; float a, w;
    for (int i = 0; i < 7; i++) if (n[i].b == bt_abre) s = n[i].n;
    a = tela_largura(1, 20, s) + 20; w = a + tela_largura(1, 22, "Carreira") + 44;
    if (claro) { escuro_ = 1; cx(1216 - w, 670, w + 16, 46, 0x15181CFF, 0); cx(1244 - w, 679, a, 26, LINHA_, 0); te(1, 20, 1254 - w, 683, BRANCO, s); te(1, 22, 1256 - w + a, 681, BRANCO, "Carreira"); escuro_ = 0; return; }
    tela_ret(1232 - w, 656, w, 46, 0x111A2BF0, 0x111A2BF0, 23, 2, VERDE); cx(1244 - w, 664, a, 30, VERDE, 15); te(1, 20, 1254 - w, 670, ESCURO, s); te(1, 22, 1256 - w + a, 668, BRANCO, "Carreira");
}
int fds_carreira_convida(void) { return tem && bt_abre && !T && !pt && fds_no_menu() && !fds_pilotando(); }

static void desenha(void) {
    static void (*const f[NTELA])(void) = { NULL, t_inicio, t_clubes, t_central, t_elenco, t_escala, t_mercado, t_prop, t_elenco, t_tabelas, t_jogos, t_fin, t_metas, t_num, t_not, t_conv, t_placar, t_virada, t_partida, t_comissao };
    tela_comeca(); escuro_ = 0;
    if (T) {
        tela_ret(-4000, -4000, 9280, 8720, ESCURO, ESCURO, 0, 0, 0); tela_ret(0, 0, TELA_L, TELA_A, retro ? ESCURO : 0x101A2EFF, retro ? 0x101A2EFF : ESCURO, 0, 0, 0);
        if (retro) { cx(22, 0, 3, 720, 0x1B49C455u, 0); cx(1254, 0, 3, 720, 0x1B49C4AAu, 0); cx(0, 664, 1280, 3, 0x0E8A45FFu, 0); }
        f[T]();
        if (P) { tela_ret(-4000, -4000, 9280, 8720, 0x060A12C0, 0x060A12C0, 0, 0, 0); if (P == P_JOG) j_jog(); else if (P == P_OFERTA) j_oferta(); else if (P == P_JOGO) j_jogo(); else if (P == P_NUM) j_num(); else j_msg(); }
        if (aviso[0] && fds_quadro() < aviso_ate) { float w = tela_largura(1, 22, cabe(1, 22, aviso, 900)) + 48; tela_ret(640 - w / 2, 24, w, 46, 0x25405FFF, 0x25405FFF, 23, 2, AMARELO); escuro_ = claro; tc(1, 22, 640, 36, BRANCO, cabe(1, 22, aviso, 900)); escuro_ = 0; }
    } else if (capa_) {
        const Jogo *g = &M->g[pt_g]; char fz[60]; tela_ret(-4000, -4000, 9280, 8720, ESCURO, ESCURO, 0, 0, 0); tc(1, 24, 640, 120, cor_comp(cfg.comp[g->comp].cor), cfg.comp[g->comp].nome); tc(0, 21, 640, 156, CINZA, cm_fase(M, g, fz, sizeof fz));
        escudo(g->casa, 260, 230, 190); escudo(g->fora, 830, 230, 190); tc(1, 34, 355, 446, BRANCO, CL(g->casa)->nome); tc(1, 34, 925, 446, BRANCO, CL(g->fora)->nome); tc(1, pt == SAINDO ? 90.f : 70.f, 640, 280, BRANCO, pt == SAINDO ? f_("%d  \xC3\x97  %d", S.g[0], S.g[1]) : "\xC3\x97");
        tc(0, 22, 640, 590, CINZA, pt == SAINDO ? "Fim de jogo. Voltando para a carreira\xE2\x80\xA6" : "Preparando a partida\xE2\x80\xA6");
    }
    tela_termina();
}
static void ensaia(int clube) { if (T >= CENTRAL) salva(); ensaio = 1; hist_troca(-1); andando = 0; P = SEM; novo_mundo(-1); if (T && clube >= 0 && clube < M->nc) novo_mundo(clube); if (T) vai(CENTRAL); }
/* vai do começo do jogo até o menu principal e abre a carreira de ensaio */
static void procura_menu(void) {
    if (T || fds_carreira_abre()) { ensaia(quer_ - 2); quer_ = 0; return; }
    if (fds_partida() || ++quer_n > 60 * 180) { quer_ = 0; fds_erro("carreira: nao cheguei no menu principal"); return; }
    if (quer_n % 40 == 0) fds_aperta(quer_n / 40 % 4 ? 13 : 3);
}
static void quadro_(void) {
    static uint32_t ult; uint32_t s;
    if (pt) anda_partida();
    if (quer_) procura_menu();
    if (T) {
        s = segura & 0xF000u; if (s && s == ult) { if (++repete > 20 && repete % 5 == 0) apertou |= s; } else { repete = 0; ult = s; }
        if (apertou) { trata(); apertou = 0; sujo = 1; }
        if (andando && T == CENTRAL && !P && fds_quadro() % 4 == 0) { anda_dia(); sujo = 1; }
        if (T >= CENTRAL) anda_com();
    } else { apertou = 0; if (pt) com_para(); }
    if (sujo || ((T || capa_) && fds_quadro() % 30 == 0)) { sujo = 0; desenha(); }
}
static void carrega(void) {
    const FdsSec *s = fds_ligado ? fds_acha("carreira", 0) : NULL; const char *b;
    for (int i = 0; i < MAXC; i++) img[i] = -2;
    if (pt) return;                     /* no meio de uma partida: as regras novas entram quando a tela abrir */
    fecha_tudo(); tem = 0; bt_abre = 0; free(dados); dados = NULL;
    if (!s || !cm_regras()) { sujo = 0; return; }
    dados = fds_le(fds_txt(s, "dados", "carreira.bin"), &ndados); cm_notas(dados, dados ? ndados : 0); if (!dados) { fds_erro("carreira: falta carreira.bin no pacote"); return; }
    retro = !strcmp(fds_txt(s, "visual", ""), "retro"); claro = !strcmp(fds_txt(s, "visual", ""), "claro"); letra_[0] = fds_num(s, "letra", 0); letra_[1] = fds_num(s, "letra_titulo", 1);
    b = fds_txt(s, "botao", ""); { static const struct { const char *n; int b; } n[] = { { "select", B_SELECT }, { "l1", B_L1 }, { "r1", B_R1 }, { "l2", B_L2 }, { "r2", B_R2 }, { "triangulo", B_TRI }, { "quadrado", B_QUAD } }; for (int i = 0; i < 7; i++) if (!strcmp(n[i].n, b)) bt_abre = n[i].b; }
    if (!tela_fonte(0, "fontes/normal.ttf") | !tela_fonte(1, "fontes/forte.ttf")) { fds_erro("carreira: falta a letra no pacote"); return; }
    tem = 1; tela_liga();
}
static void zera(void) { if (pt) devolve(); pt = PARADO; capa_ = 0; if (T) fecha_tudo(); if (tem) tela_liga(); }
static int comando(const char *a, char *r, int cap) {
    char resp[200] = ""; int n;
    if (strncmp(a, "carreira", 8) || (a[8] && a[8] != ' ')) return 0;
    if (!tem) return snprintf(r, (size_t)cap, "{\"erro\":\"o projeto nao tem carreira\"}");
    a += a[8] ? 9 : 8;
    if (!strcmp(a, "abre")) { if (!fds_carreira_abre()) return snprintf(r, (size_t)cap, "{\"erro\":\"abra o menu principal do jogo\"}"); }
    else if (!strncmp(a, "nova ", 5)) { if (!T) return snprintf(r, (size_t)cap, "{\"erro\":\"abra a carreira antes\"}"); ensaia(atoi(a + 5)); }
    else if (!strncmp(a, "teste ", 6)) { if (fds_partida() || pt) return snprintf(r, (size_t)cap, "{\"erro\":\"termine a partida antes\"}"); quer_ = atoi(a + 6) + 2; quer_n = 0; }
    else if (!strncmp(a, "avanca ", 7)) { if (T < CENTRAL) return snprintf(r, (size_t)cap, "{\"erro\":\"sem carreira aberta\"}"); for (n = atoi(a + 7); n > 0; n--) { int q = cm_dia(M); if (q == TEM_JOGO) { cm_escala(M, EU, 0); cm_simula(M, M->pend); M->pend = -1; } else if (q == ACABOU_TEMPORADA) cm_proxima(M); } mostra(CENTRAL); }
    else if (!strncmp(a, "ate_jogo", 8)) { int k = atoi(a + 8); if (T < CENTRAL) return snprintf(r, (size_t)cap, "{\"erro\":\"sem carreira aberta\"}"); mostra(CENTRAL); for (n = 0; n < 500; n++) { int q = cm_dia(M); if (q == ACABOU_TEMPORADA) break; if (q == TEM_JOGO) { const Jogo *g = &M->g[M->pend]; if (k == 0 || (k == 1 && g->fora == EU) || (k == 2 && cm_mata(M, g) == 1) || (k == 3 && cm_mata(M, g) == 2)) break; cm_escala(M, EU, 0); cm_simula(M, M->pend); M->pend = -1; } } }
    else if (!strncmp(a, "joga", 4)) { if (T < CENTRAL || !parte(atoi(a + 4))) return snprintf(r, (size_t)cap, "{\"erro\":\"sem jogo hoje ou fora do menu principal\"}"); }
    else if (!strncmp(a, "tela ", 5)) { int q = -1; for (int i = 1; i < NTELA; i++) if (!strcmp(TELA_ID[i], a + 5)) q = i; if (q < 0 || T < CENTRAL || (EU < 0 && q > CENTRAL && q != TABELAS && q != NUMEROS && q != NOTICIAS && q != CONVITES) || q == PLACAR || q == VIRADA || (q == PARTIDA && !H.n)) return snprintf(r, (size_t)cap, "{\"erro\":\"nao da para abrir essa tela agora\"}"); vai(q); if (q == INICIO) ve_salvos(); if (q == PARTIDA) abre_partida(H.p[H.n - 1].ano, H.p[H.n - 1].dia, CENTRAL); }
    else if (!strncmp(a, "aperta ", 7)) { if (T) apertou |= (uint32_t)strtoul(a + 7, NULL, 0); }
    else if (!strcmp(a, "ia")) { const char *g = com_pergunta(); fds_guardado_grava("pergunta.txt", g, (uint32_t)strlen(g)); return snprintf(r, (size_t)cap, "{\"pensando\":%d,\"antes\":[%d,%d,%d,%d],\"elenco\":[%d,%d,%d],\"missao\":[%d,%d],\"alvo\":[%d,%d,%d],\"depois\":%d,\"em_uso\":%d,\"dia\":%d}", com_pensando(), com.antes.tem, com.antes.fonte, com.antes.n, com.antes.forma, com.elenco.tem, com.elenco.fonte, com.elenco.n, com.missao.fora, com.missao.volta, com.alvo.tem, com.alvo.fonte, com.alvo.n, com.ndepois, com.velha.tem, M ? M->base + M->dia : 0); }
    else if (!strcmp(a, "salva")) { if (T >= CENTRAL || pt) { if (ensaio) { hist_apaga(hbase(vaga_salva)); snprintf(H.base, sizeof H.base, "%s", hbase(vaga_salva)); hist_grava(&H); com_muda(hbase(vaga_salva)); } ensaio = 0; salva(); } }
    else if (*a) return snprintf(r, (size_t)cap, "{\"erro\":\"pedido desconhecido\"}");
    sujo = T || capa_; (void)resp;
    if (!M || !M->nc) return snprintf(r, (size_t)cap, "{\"tela\":\"%s\",\"partida\":%d}", TELA_ID[T], pt);
    int soma[2] = { 0, 0 }; if (M->pend >= 0 || pt) cm_soma(M, &M->g[pt ? pt_g : M->pend], soma);
    return snprintf(r, (size_t)cap, "{\"tela\":\"%s\",\"janela\":%d,\"partida\":%d,\"ano\":%d,\"dia\":%d,\"clube\":%d,\"nome\":\"%s\",\"saldo\":%d,\"confianca\":%d,\"jogo\":%d,\"lado\":%d,\"jogadores\":%d,\"noticias\":%d,\"times\":[%d,%d],\"fim\":%d,\"penaltis\":%d,\"soma\":[%d,%d]}",
        TELA_ID[T], P, pt, M->ano, M->dia, EU, EU >= 0 ? CL(EU)->nome : "", EU >= 0 ? CL(EU)->saldo : 0, M->confianca, M->pend, !pt && M->pend >= 0 ? M->g[M->pend].fora == EU : pt_lado, M->nj, M->nn, pt_v[0], pt_v[1], pt_fim, pt_pen, soma[0], soma[1]);
}
const FdsModulo fds_carreira = { "carreira", carrega, quadro_, zera, comando };

PSX_MOD_CONSTRUCTOR(registra_fds_carreira) {
    FDS_TROCA("acabou", 0x80108C24u, acabou, 0x3C048008u, 0x2484BA90u, 0x3C088007u, 0x250854E0u);
    FDS_TROCA("acabou_meio", 0x80108DACu, no_meio, 0x3C058008u, 0x24A5BA90u, 0x3C038007u, 0x9063555Eu);
    FDS_TROCA("acabou_prorrogacao", 0x80108E50u, acabou, 0x3C058008u, 0x24A5BA90u, 0x3C038007u, 0x9063555Eu);
}
