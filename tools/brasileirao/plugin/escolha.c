/* Telas de escolha de time: primeiro a liga, depois o time, com escudo grande e barras de força.
 * Amistoso e Pênaltis usam o objeto 11 (casa e visitante). Liga, Copa e Master League usam o 18: times à
 * direita e as vagas do campeonato à esquerda.
 *
 * A lógica do jogo continua dona da tela (vez de cada lado, confirmar, voltar, dois controles). Aqui só:
 *   - a rotina de comando (0x800D21EC, objeto 11 do SELECT2.BIN) recebe os botões já filtrados: o direcional
 *     e o quadrado são nossos, e o círculo só passa quando há um time escolhido;
 *   - a de desenho (0x800D1E78) é trocada pelos dois painéis.
 * O que o painel lembra fica na RAM do jogo, por isso save state e rewind continuam certos.
 * As ligas saem dos nomes de time que estão na RAM: vaga com nome de clube é clube. Assim vale para
 * o Brasileirão, para uma só série e para os times originais.
 */
#include "mod_plugins.h"
#include "cpu_state.h"

#include <stdio.h>
#include <string.h>

#include "../../traducao/plugin/fonte.h"

#define PLUGIN "br.brasileirao.bancos"
#define OBJETO 0x800F1948u              /* 27 objetos de menu, 52 bytes cada */
#define TELA (OBJETO + 52u * 11u)       /* +4/+6 célula de cada lado, +16 vez, +18/+1A já escolheu */
#define BOTOES_MENU 0x800F1930u         /* apertados neste quadro, um u16 por controle */
#define CELULAS 0x8010B950u             /* 5 bytes: time, escolhido, liberado, ... */
#define MODO 0x8007555Eu                /* 0 Amistoso, 1 Liga, 2 Copa, 3 Master League, 6 Pênaltis */
#define LISTA (OBJETO + 52u * 18u)      /* +8 times já postos, +16 etapa */
#define VAGAS 0x8010B768u               /* 2 bytes por vaga: time (FF vazia), jogador (0 ou FF = computador) */
#define NVAGAS 0x8010B4C8u
#define CURSOR 0x8010B7F0u              /* onde (0 times, 1 vagas), célula, vaga, time */
#define PRIMEIRO 0x8010B7C8u            /* o mesmo, do que foi marcado antes */
#define SEM_VAGAS 0x8010BC20u           /* Master League: 1 = falta escolher o seu clube */
#define TIMES 0x80075564u               /* time da casa, visitante */
#define NOMES 0x800BF0E8u
#define FORCAS 0x800C4B28u              /* 5 bytes por time, 0 a 9 */
#define RECURSO 0x8001B4F0u
#define NUMERO_TIME 0x800894FCu
#define SOM 0x80037000u
enum { SOM_OK = 0x504, SOM_VOLTA = 0x505, SOM_ANDA = 0x50D, SOM_NAO = 0x512 };
enum { SELECT_ = 0, TRI = 0x10, CIRC = 0x20, XIS = 0x40, QUAD = 0x80, CIMA = 0x1000, DIR = 0x2000, BAIXO = 0x4000, ESQ = 0x8000 };
enum { CASA = 10, FORA = 20, JUNTOS = 30 };
enum { AMISTOSO = 0, LIGA = 1, COPA = 2, MESTRE = 3, PENALTIS = 6 };

#define NCEL 95
#define COLUNAS 6
#define ARENA (128u * 1024u)

typedef struct { const char *nome; int n; uint8_t cel[40]; } Grupo;
static Grupo grupos[8];
static int ngrupos;
static char rotulo[NCEL][24];
static uint32_t arena, pos, mem;        /* mem: nível e grupo de cada lado; FF = ainda não se sabe */

/* ---------- times e ligas ---------- */

static const struct { const char *en, *pt; } paises[54] = {
    {"IRELAND","Irlanda"}, {"SCOTLAND","Esc\xF3""cia"}, {"WALES","Pa\xEDs de Gales"}, {"ENGLAND","Inglaterra"}, {"PORTUGAL","Portugal"},
    {"SPAIN","Espanha"}, {"FRANCE","Fran\xE7""a"}, {"BELGIUM","B\xE9lgica"}, {"NETHERLANDS","Holanda"}, {"SWITZERLAND","Su\xED\xE7""a"},
    {"ITALY","It\xE1lia"}, {"CZECHO","Rep. Tcheca"}, {"GERMANY","Alemanha"}, {"DENMARK","Dinamarca"}, {"NORWAY","Noruega"},
    {"SWEDEN","Su\xE9""cia"}, {"FINLAND","Finl\xE2ndia"}, {"POLAND","Pol\xF4nia"}, {"SLOVAKIA","Eslov\xE1quia"}, {"AUSTRIA","\xC1ustria"},
    {"HUNGARY","Hungria"}, {"SLOVENIA","Eslov\xEAnia"}, {"CROATIA","Cro\xE1""cia"}, {"YUGOSLAVIA","Iugosl\xE1via"}, {"ROMANIA","Rom\xEAnia"},
    {"BULGARIA","Bulg\xE1ria"}, {"GREECE","Gr\xE9""cia"}, {"TURKEY","Turquia"}, {"UKRAINE","Ucr\xE2nia"}, {"RUSSIA","R\xFAssia"},
    {"MOROCCO","Marrocos"}, {"TUNISIA","Tun\xEDsia"}, {"EGYPT","Egito"}, {"NIGERIA","Nig\xE9ria"}, {"CAMEROON","Camar\xF5""es"},
    {"SOUTH AFRICA","\xC1""frica do Sul"}, {"SENEGAL","Senegal"}, {"U_STATES","Estados Unidos"}, {"MEXICO","M\xE9xico"}, {"COSTA RICA","Costa Rica"},
    {"COLOMBIA","Col\xF4mbia"}, {"BRAZIL","Brasil"}, {"PERU","Peru"}, {"CHILE","Chile"}, {"PARAGUAY","Paraguai"}, {"URUGUAY","Uruguai"},
    {"ARGENTINA","Argentina"}, {"ECUADOR","Equador"}, {"JAPAN","Jap\xE3o"}, {"KOREA","Coreia do Sul"}, {"CHINA","China"}, {"IRAN","Ir\xE3"},
    {"SOUDI ARABIA","Ar\xE1""bia Saudita"}, {"AUSTRALIA","Austr\xE1lia"} };

/* palavras dos nomes de clube que ganham acento ou ficam como estão */
static const struct { const char *de, *para; } palavras[] = {
    {"SAO","S\xE3o"}, {"GREMIO","Gr\xEAmio"}, {"GOIAS","Goi\xE1s"}, {"CEARA","Cear\xE1"}, {"CUIABA","Cuiab\xE1"}, {"VITORIA","Vit\xF3ria"},
    {"ATLETICO","Atl\xE9tico"}, {"OPERARIO","Oper\xE1rio"}, {"AVAI","Ava\xED"}, {"AMERICA","Am\xE9rica"}, {"NAUTICO","N\xE1utico"},
    {"CRICIUMA","Crici\xFAma"}, {"NOVORIZONT.","Novorizontino"}, {"INTER","Internacional"}, {"CLASSIC","Cl\xE1ssico"}, {"ALLSTARS","All-Stars"},
    {"WORLD","Mundo"}, {"EURO","Europa"}, {"CRB","CRB"}, {"PR","PR"}, {"MG","MG"}, {"GO","GO"}, {"SP","SP"} };

static uint8_t bandeira[NCEL];                /* seleção: a bandeira ocupa 20 dos 24 pontos da ficha */

static int serie_a(int t) {             /* a mesma ordem de slots() em build_mod.py */
    static const uint8_t ficam[] = { 3, 4, 5, 6, 7, 8, 10, 12, 22 };
    return t < 29 && !memchr(ficam, t, sizeof ficam);
}

static void le_nome(int t, char *s, int max) {
    const uint32_t p = psx_mod_read_word(NOMES + 4u * (uint32_t)t);
    int i = 0;
    if ((p >= 0x80000000u && p < 0x80200000u) || p >> 20 == 0x9F0u) for (; i < max - 1; i++) if (!(s[i] = (char)psx_mod_read_byte(p + (uint32_t)i))) break;
    s[i] = 0;
}

extern const char *fds_nome_clube(int vaga);    /* nome no projeto do Studio, em UTF-8, ou NULL */

static void arruma_nome(int t, const char *ram) {
    char *o = rotulo[t], w[24];
    int n = 0;
    const char *proj = fds_nome_clube(t);
    if (proj) {                                     /* passa para latin-1, que é o que a letra desta tela tem */
        while (*proj && n < 23) {
            const int c = *proj++ & 255;
            if (c < 0x80) o[n++] = (char)c;
            else if (c == 0xC2 || c == 0xC3) { if (*proj) o[n++] = (char)((c & 3) << 6 | (*proj++ & 63)); }
            else if (c >= 0xC0) o[n++] = '?';
        }
        o[n] = 0;
        return;
    }
    *o = 0;
    while (*ram) {
        int k = 0;
        while (*ram && *ram != ' ' && k < 23) w[k++] = *ram++;
        w[k] = 0;
        while (*ram == ' ') ram++;
        const char *p = NULL;
        for (size_t i = 0; i < sizeof palavras / sizeof *palavras; i++) if (!strcmp(w, palavras[i].de)) p = palavras[i].para;
        for (int i = 0; !p && i < 54; i++) if (!strcmp(w, paises[i].en)) p = paises[i].pt;
        if (!p) { for (int i = 1; i < k; i++) if (w[i] >= 'A' && w[i] <= 'Z') w[i] += 32; p = w; }
        n += snprintf(o + n, (size_t)(24 - n), "%s%s", n ? " " : "", p);
        if (n > 23) break;
    }
}

static int sem_acento(int c) {
    c &= 255;
    if (c == 0xC1) return 'A';
    if (c >= 'a' && c <= 'z') return c - 32;
    return c >= 0xE0 && c < 0xE6 ? 'A' : c >= 0xE8 && c < 0xEC ? 'E' : c >= 0xEC && c < 0xF0 ? 'I' : c >= 0xF2 && c < 0xF7 ? 'O' : c == 0xE7 ? 'C' : c == 0xFA ? 'U' : c;
}

static int antes(int a, int b) {
    const char *x = rotulo[a], *y = rotulo[b];
    while (*x && sem_acento(*x) == sem_acento(*y)) x++, y++;
    return sem_acento(*x) < sem_acento(*y);
}

static void poe(const char *nome, int cel) {
    Grupo *g = NULL;
    for (int i = 0; i < ngrupos; i++) if (!strcmp(grupos[i].nome, nome)) g = &grupos[i];
    if (!g) { if (ngrupos == 8) return; g = &grupos[ngrupos++]; g->nome = nome; g->n = 0; }
    if (g->n == 40) return;
    int k = g->n++;
    for (; k && antes(numero(cel), numero(g->cel[k - 1])); k--) g->cel[k] = g->cel[k - 1];
    g->cel[k] = (uint8_t)cel;
}

static int numero(int cel) {            /* célula -> time nas tabelas de nome e força */
    const int t = psx_mod_read_byte(CELULAS + 5u * (uint32_t)cel);
    return t == 0xF0 ? 54 : t == 0xF1 ? 55 : t;
}

static int liberada(int cel) { return psx_mod_read_byte(CELULAS + 5u * (uint32_t)cel + 2) != 0; }

static void monta_grupos(void) {
    int clube[54], paises_n = 0;
    char s[24];
    ngrupos = 0;
    for (int t = 0; t < NCEL; t++) {
        le_nome(t, s, sizeof s);
        const int pais = t < 54 && !strcmp(s, paises[t].en);
        if (t < 54) { clube[t] = !pais; paises_n += pais; }
        bandeira[t] = (uint8_t)pais;
        if (pais) strcpy(rotulo[t], paises[t].pt); else arruma_nome(t, s);
    }
    if (psx_mod_read_byte(MODO) == MESTRE) {        /* células 0 a 31 são os clubes 63 a 94; a série é a do clube de mesmo nome */
        for (int c = 0; c < 32; c++) if (liberada(c)) {
            const char *g = "Clubes";
            for (int t = 0; t < 54; t++) if (clube[t] && !strcmp(rotulo[t], rotulo[numero(c)])) g = serie_a(t) ? "S\xE9rie A" : "S\xE9rie B";
            poe(g, c);
        }
        return;
    }
    for (int c = 0; c < 54; c++) if (liberada(c) && clube[c] && serie_a(c)) poe("S\xE9rie A", c);
    for (int c = 0; c < 54; c++) if (liberada(c) && clube[c] && !serie_a(c)) poe("S\xE9rie B", c);
    for (int c = 0; c < 54; c++) if (liberada(c) && !clube[c]) poe(paises_n <= 32 ? "Sele\xE7\xF5""es" : c < 30 ? "Europa" : "Resto do mundo", c);
    for (int c = 54; c < NCEL; c++) if (liberada(c)) poe(numero(c) < 63 ? "Cl\xE1ssicos" : "Master League", c);
}

static int onde(const Grupo *g, int cel) { for (int i = 0; i < g->n; i++) if (g->cel[i] == cel) return i; return -1; }

/* ---------- comando ---------- */

static uint32_t chama(CPUState *cpu, uint32_t f, uint32_t a0) { return psx_mod_call_guest(cpu, f, cpu->gpr[31], a0, 0, 0, 0); }

static int nossa_tela(void) { const int m = psx_mod_read_byte(MODO); return mem && (m == AMISTOSO || m == PENALTIS); }
static int nossa_lista(void) { const int m = psx_mod_read_byte(MODO); return mem && m >= LIGA && m <= MESTRE; }

static int sorteio(int n) {
    static uint32_t x = 2463534242u;
    x ^= psx_mod_read_word(0x1F800040u) * 2654435761u;      /* relógio do jogo */
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return (int)(x % (uint32_t)n);
}

/* Navegação entre ligas e times. Muda nível, grupo e célula; tira de *pb o que o jogo não deve ver e devolve o som. */
static int navega(int *pn, int *pg, int *pc, uint16_t *pb) {
    int nivel = *pn, g = *pg, c = *pc, som = 0;
    const uint16_t b = *pb;
    if (!nivel) {
        if (b & (CIMA | BAIXO)) { g = (g + (b & BAIXO ? 1 : ngrupos - 1)) % ngrupos; som = SOM_ANDA; }
        else if (b == CIRC) { nivel = 1; if (onde(&grupos[g], c) < 0) c = grupos[g].cel[0]; som = SOM_OK; }
        if (b != XIS) *pb = 0;
    } else if (b == XIS) { nivel = 0; som = SOM_VOLTA; *pb = 0; }
    else if (b & (CIMA | BAIXO | ESQ | DIR)) {
        const int n = grupos[g].n, linhas = (n + COLUNAS - 1) / COLUNAS;
        int i = onde(&grupos[g], c), l, k;
        if (i < 0) i = 0;
        l = i / COLUNAS; k = i % COLUNAS;
        if (b & ESQ) i = (i + n - 1) % n;
        else if (b & DIR) i = (i + 1) % n;
        else {
            l = (l + (b & BAIXO ? 1 : linhas - 1)) % linhas;
            i = l * COLUNAS + k;
            if (i >= n) i = b & BAIXO ? k : i - COLUNAS;
        }
        c = grupos[g].cel[i]; som = SOM_ANDA;
    }
    *pn = nivel; *pg = g; *pc = c;
    return som;
}

static int grupo_de(int c) { int g = ngrupos - 1; while (g > 0 && onde(&grupos[g], c) < 0) g--; return g; }

/* Trata os botões de um lado e devolve os que a rotina do jogo pode ver. */
static uint16_t comanda(CPUState *cpu, int lado, uint16_t b) {
    const uint32_t cel = TELA + 4u + 2u * (uint32_t)lado, m = mem + 2u * (uint32_t)lado;
    if (psx_mod_read_half(TELA + 0x18u + 2u * (uint32_t)lado)) return b & (uint16_t)~(QUAD | CIMA | BAIXO | ESQ | DIR);
    int nivel = psx_mod_read_byte(m), g = psx_mod_read_byte(m + 1), c = psx_mod_read_half(cel), som;
    if (g >= ngrupos) { nivel = 0; g = grupo_de(c); }
    if (b == QUAD) {                    /* aleatório: na lista de ligas vale qualquer time; dentro de uma, só os dela */
        if (!nivel) g = sorteio(ngrupos);
        const int n = grupos[g].n, i = onde(&grupos[g], c);     /* nunca repete o time que já está na tela */
        c = grupos[g].cel[i < 0 || n < 2 ? sorteio(n) : (i + 1 + sorteio(n - 1)) % n]; nivel = 1; som = SOM_OK;
    } else som = navega(&nivel, &g, &c, &b);
    psx_mod_write_byte(m, (uint8_t)nivel); psx_mod_write_byte(m + 1, (uint8_t)g);
    psx_mod_write_half(cel, (uint16_t)c);
    psx_mod_write_byte(TIMES + (uint32_t)lado, psx_mod_read_byte(CELULAS + 5u * (uint32_t)c));
    if (som) chama(cpu, SOM, (uint32_t)som);
    return b & (uint16_t)~(QUAD | CIMA | BAIXO | ESQ | DIR);
}

static int comando(CPUState *cpu) {
    if (cpu->gpr[4] != 11 || !nossa_tela()) return 0;
    monta_grupos();
    if (!ngrupos) return 0;
    const int vez = psx_mod_read_half(TELA + 0x16u);
    if (vez == CASA || vez == JUNTOS) psx_mod_write_half(BOTOES_MENU, comanda(cpu, 0, psx_mod_read_half(BOTOES_MENU)));
    if (vez == FORA) psx_mod_write_half(BOTOES_MENU, comanda(cpu, 1, psx_mod_read_half(BOTOES_MENU)));
    if (vez == JUNTOS) psx_mod_write_half(BOTOES_MENU + 2, comanda(cpu, 1, psx_mod_read_half(BOTOES_MENU + 2)));
    return 0;                           /* o jogo confirma, volta e passa a vez */
}

static int escolhida(int cel) { return psx_mod_read_byte(CELULAS + 5u * (uint32_t)cel + 1) == 1; }
static int vaga(int v) { return psx_mod_read_byte(VAGAS + 2u * (uint32_t)v); }
static int postos(void) { return psx_mod_read_half(LISTA + 8u); }
static int celula_de(int time) { for (int c = 0; c < 126; c++) if (psx_mod_read_byte(CELULAS + 5u * (uint32_t)c) == time) return c; return 0; }

/* Liga, Copa e Master League. O jogo põe, troca, tira e sorteia; o direcional é todo nosso. */
static int comando_lista(CPUState *cpu) {
    if (cpu->gpr[4] != 18 || !nossa_lista()) return 0;
    monta_grupos();
    const int etapa = psx_mod_read_half(LISTA + 0x16u), nv = psx_mod_read_byte(NVAGAS);
    if (!ngrupos || nv < 4 || (etapa != 0 && etapa != 10)) return 0;
    const uint32_t m = mem + 4u;
    int nas_vagas = psx_mod_read_byte(CURSOR), c = psx_mod_read_byte(CURSOR + 1), v = psx_mod_read_byte(CURSOR + 2);
    int nivel = psx_mod_read_byte(m), g = psx_mod_read_byte(m + 1), som = 0;
    uint16_t b = psx_mod_read_half(BOTOES_MENU);
    const int mestre = psx_mod_read_byte(MODO) == MESTRE, marcou_vaga = psx_mod_read_byte(PRIMEIRO);
    const int minha = mestre && !postos() ? 16 : 0;     /* o seu clube da Master League começa na Divisão 2 */
    if (g >= ngrupos) { nivel = 0; g = grupo_de(c); }
    if (nas_vagas) {
        const int k = v % 4;
        if (v < minha) { v = minha; }
        if (b & (CIMA | BAIXO)) { const int n = nv - minha; v = minha + (v - minha + (b & BAIXO ? 4 : n - 4)) % n; som = SOM_ANDA; }
        else if (b & DIR && k == 3 && (etapa == 0 || marcou_vaga)) { nas_vagas = 0; som = SOM_ANDA; }
        else if (b & (ESQ | DIR)) { v = v - k + (k + (b & DIR ? 1 : 3)) % 4; som = SOM_ANDA; }
    } else if (b & ESQ && (!nivel || onde(&grupos[g], c) % COLUNAS == 0) && (etapa == 10 || postos())
               && !(mestre && psx_mod_read_word(SEM_VAGAS) == 1)) { nas_vagas = 1; som = SOM_ANDA; }
    else if (b == XIS && !nivel && etapa == 0 && postos()) {    /* tira o último que entrou na tabela */
        for (int i = nv - 1; i >= 0; i--) if (vaga(i) != 0xFF) { c = celula_de(vaga(i)); break; }
    } else if (b == CIRC && nivel && escolhida(c)) { b = 0; som = SOM_NAO; }
    else if (b != QUAD && !(b == XIS && etapa == 10)) som = navega(&nivel, &g, &c, &b);
    psx_mod_write_byte(m, (uint8_t)nivel); psx_mod_write_byte(m + 1, (uint8_t)g);
    psx_mod_write_byte(CURSOR, (uint8_t)nas_vagas); psx_mod_write_byte(CURSOR + 1, (uint8_t)c); psx_mod_write_byte(CURSOR + 2, (uint8_t)v);
    psx_mod_write_byte(CURSOR + 3, nas_vagas ? (uint8_t)vaga(v) : psx_mod_read_byte(CELULAS + 5u * (uint32_t)c));
    psx_mod_write_half(BOTOES_MENU, b & (uint16_t)~(CIMA | BAIXO | ESQ | DIR));
    if (som) chama(cpu, SOM, (uint32_t)som);
    return 0;
}

/* Sorteio da Liga e da Copa: primeiro os times da liga aberta, depois os outros clubes, por fim qualquer um. */
static int sorteia(CPUState *cpu) {
    if (!nossa_lista() || psx_mod_read_byte(MODO) == MESTRE) return 0;
    monta_grupos();
    const int g = psx_mod_read_byte(mem + 5u);
    uint8_t pode[126];
    for (int fase = 0; fase < 3; fase++) {
        int n = 0;
        for (int i = 0; i < ngrupos; i++) {
            const int serve = fase == 0 ? i == g : fase == 1 ? !strncmp(grupos[i].nome, "S\xE9rie", 5) : 1;
            for (int k = 0; serve && k < grupos[i].n; k++) if (!escolhida(grupos[i].cel[k])) pode[n++] = grupos[i].cel[k];
        }
        if (n) { cpu->gpr[2] = pode[sorteio(n)]; return 1; }
    }
    return 0;
}

static int abertura(CPUState *cpu) {
    if (cpu->gpr[4] == 11 && mem) { psx_mod_write_word(mem, 0xFF00FF00u); }
    if (cpu->gpr[4] == 18 && mem) { psx_mod_write_half(mem + 4u, 0xFF00u); }
    return 0;
}

/* ---------- desenho ---------- */

static uint32_t cmd[12000];
static int ncmd;

static uint32_t *espaco(int n) {        /* um comando nunca fica dividido entre dois nós de 240 palavras */
    while (ncmd % 240 + n > 240) cmd[ncmd++] = 0;
    if (ncmd + n > (int)(sizeof cmd / sizeof *cmd) - 240) ncmd = 0;
    ncmd += n;
    return cmd + ncmd - n;
}

/* esta tela tem 368 x 480 pontos, com a origem no centro */
static uint32_t xy(int x, int y) { return (uint32_t)((y - 240) & 0xFFFF) << 16 | (uint32_t)((x - 184) & 0xFFFF); }

static void ret(int x, int y, int w, int h, uint32_t cor) {
    uint32_t *c = espaco(3);
    c[0] = 0x60000000u | cor; c[1] = xy(x, y); c[2] = (uint32_t)h << 16 | (uint32_t)w;
}

static void moldura(int x, int y, int w, int h, int e, uint32_t cor) {
    ret(x, y, w, e, cor); ret(x, y + h - e, w, e, cor);
    ret(x, y, 2 * e, h, cor); ret(x + w - 2 * e, y, 2 * e, h, cor);
}

/* degradê: quatro cantos, esquerda e direita */
static void faixa(int x, int y, int w, int h, uint32_t a, uint32_t b) {
    uint32_t *c = espaco(8);
    c[0] = 0x38000000u | a; c[1] = xy(x, y); c[2] = b; c[3] = xy(x + w, y);
    c[4] = a; c[5] = xy(x, y + h); c[6] = b; c[7] = xy(x + w, y + h);
}

static int largura(int f, const char *t) {
    int w = 0;
    for (; *t; t++) w += *t == ' ' ? fontes[f].esp : glifos[fontes[f].g + (unsigned char)*t].w;
    return w;
}

static int escreve(int f, const char *t, int x, int y, uint32_t cor) {
    static const int peso[4] = { 0, 90, 170, 256 };
    for (; *t; t++) {
        if (*t == ' ') { x += fontes[f].esp; continue; }
        const Glifo *g = &glifos[fontes[f].g + (unsigned char)*t];
        for (int i = 0; i < g->n; i++) {
            const Ret *r = &rets[g->r + i];
            uint32_t c = 0;
            for (int k = 0; k < 24; k += 8) c |= ((cor >> k & 255) * (uint32_t)peso[r->v] >> 8) << k;
            ret(x + r->x, y + r->y, r->w, r->h, c);
        }
        x += g->w;
    }
    return x;
}

/* A bandeirinha da tela original, em qualquer tamanho. Ficha de 10 bytes: +2 u, +3 v, +9 paleta. */
static void escudo(uint32_t fichas, int cel, int x, int y, int w, int h, uint32_t luz) {
    const uint32_t f = fichas + 10u * (uint32_t)cel;
    const uint32_t u = psx_mod_read_byte(f + 2), v = psx_mod_read_byte(f + 3), p = psx_mod_read_byte(f + 9);
    const uint32_t pal = 0x7C00u + (p >> 4) * 64u + (p & 15u), pag = v < 0xB0 ? 7u : 0x1Cu;
    const uint32_t larg = bandeira[numero(cel)] ? 20u : 24u;
    x += w * (int)(24u - larg) / 48; w = w * (int)larg / 24;
    if (h == 16) {
        uint32_t *c = espaco(5);
        c[0] = 0xE1000200u | pag; c[1] = 0x64000000u | luz; c[2] = xy(x, y); c[3] = pal << 16 | v << 8 | u; c[4] = 16u << 16 | larg;
        return;
    }
    const uint32_t u2 = u + larg > 255 ? 255 : u + larg, v2 = v + 16 > 255 ? 255 : v + 16;   /* 256 não cabe na coordenada */
    uint32_t *c = espaco(9);
    c[0] = 0x2C000000u | luz;
    c[1] = xy(x, y); c[2] = pal << 16 | v << 8 | u;
    c[3] = xy(x + w, y); c[4] = pag << 16 | v << 8 | u2;
    c[5] = xy(x, y + h); c[6] = v2 << 8 | u;
    c[7] = xy(x + w, y + h); c[8] = v2 << 8 | u2;
}

static void envia(uint32_t ot, int pri) {
    const uint32_t entrada = psx_mod_read_word(ot + 4) + 4u * (uint32_t)pri - 4u * psx_mod_read_word(ot + 8);
    uint32_t prox = psx_mod_read_word(entrada) & 0xFFFFFFu;
    static uint32_t no[241];
    for (int i = (ncmd - 1) / 240 * 240; i >= 0; i -= 240) {
        const int n = ncmd - i > 240 ? 240 : ncmd - i;
        const uint32_t bytes = 4u * (uint32_t)(n + 1);
        if (pos + bytes > ARENA) pos = 0;
        no[0] = (uint32_t)n << 24 | prox;
        memcpy(no + 1, cmd + i, 4u * (uint32_t)n);
        if (!psx_mod_write_gpu_draw_memory(arena + pos, no, bytes)) return;
        prox = (arena + pos) & 0xFFFFFFu;
        pos += bytes;
    }
    psx_mod_write_word(entrada, (psx_mod_read_word(entrada) & 0xFF000000u) | prox);
}

#define PX 166                          /* painel: largura, alto e altura */
#define PY 90
#define PH 344
#define BRANCO 0xF0F0F0u
#define CINZA 0x908C88u

static void centro(int f, const char *t, int x, int y, uint32_t cor) {
    x += (PX - largura(f, t)) / 2;
    escreve(f, t, x + 1, y + 2, 0);
    escreve(f, t, x, y, cor);
}

typedef struct { const char *titulo, *canto; int lado, espera, pronto, nivel, g, c, lista, apagado; } Painel;

static void painel(uint32_t fichas, const Painel *p, int pulso) {
    const int lado = p->lado, x = lado ? 190 : 12, espera = p->espera, pronto = p->pronto, nivel = p->nivel, c = p->c;
    int g = p->g;
    static const uint32_t claro[2] = { 0xE07828u, 0x3838E0u }, escuro[2] = { 0x602808u, 0x181868u };
    static const char *forca[5] = { "Ataque", "Defesa", "For\xE7""a", "Velocidade", "T\xE9""cnica" };
    if (g >= ngrupos) { g = 0; for (int i = 0; i < ngrupos; i++) if (onde(&grupos[i], c) >= 0) g = i; }

    faixa(x, PY, PX, PH, 0x301008u, 0x180804u);
    faixa(x, PY, PX, 22, espera ? 0x282420u : claro[lado], espera ? 0x181410u : escuro[lado]);
    moldura(x, PY, PX, PH, 2, espera ? 0x382C28u : claro[lado]);
    escreve(F_N, p->titulo, x + 7, PY + 3, espera ? CINZA : BRANCO);
    if (espera) { centro(F_B, "Aguardando", x, PY + 164, 0x807870u); return; }

    if (!pronto && !nivel) {            /* lista de ligas, com alguns escudos de cada uma */
        int h = (PH - 34) / ngrupos, y = PY + 30;
        if (h > 90) h = 90;
        for (int i = 0; i < ngrupos; i++, y += h) {
            const int eu = i == g && !p->apagado, fileiras = h >= 80 ? 2 : h >= 58 ? 1 : 0;
            faixa(x + 5, y, PX - 10, h - 6, eu ? claro[lado] : 0x482010u, eu ? escuro[lado] : 0x281008u);
            if (eu) moldura(x + 5, y, PX - 10, h - 6, 2, pulso | pulso << 8 | pulso << 16);
            escreve(F_B, grupos[i].nome, x + 13, y + 8, eu ? BRANCO : 0xB0A8A0u);
            char q[12]; snprintf(q, sizeof q, "%d", grupos[i].n);
            escreve(F_N, q, x + PX - 13 - largura(F_N, q), y + 9, eu ? BRANCO : CINZA);
            for (int k = 0; k < 6 * fileiras && k < grupos[i].n; k++)
                escudo(fichas, grupos[i].cel[k], x + 10 + 24 * (k % 6), y + 34 + 21 * (k / 6), 24, 16, eu ? 0x808080u : 0x606060u);
        }
        return;
    }
    const char *t = p->canto ? p->canto : pronto ? "Pronto" : grupos[g].nome;
    escreve(F_N, t, x + PX - 7 - largura(F_N, t), PY + 3, BRANCO);
    const int time = numero(c);
    escudo(fichas, c, x + (PX - 120) / 2, PY + 28, 120, 80, 0x808080u);
    centro(largura(F_G, rotulo[time]) <= PX - 12 ? F_G : largura(F_B, rotulo[time]) <= PX - 12 ? F_B : F_S, rotulo[time], x, PY + 112, BRANCO);
    for (int i = 0; i < 5; i++) {
        const int y = PY + 142 + 15 * i, v = psx_mod_read_byte(FORCAS + 5u * (uint32_t)time + (uint32_t)i) + 1;
        escreve(F_S, forca[i], x + 10, y, BRANCO);
        ret(x + 74, y + 3, 82, 9, 0x140A04u);
        faixa(x + 75, y + 4, v > 10 ? 80 : 8 * v, 7, 0x1060F0u, 0x20D8F8u);
    }
    if (pronto) return;
    for (int i = 0; i < grupos[g].n; i++) {
        const int ex = x + 6 + 26 * (i % COLUNAS), ey = PY + 224 + 19 * (i / COLUNAS), eu = grupos[g].cel[i] == c && !p->apagado;
        if (eu) { ret(ex - 1, ey - 2, 26, 20, (uint32_t)pulso << 8 | (uint32_t)pulso / 4); ret(ex, ey, 24, 16, 0x301008u); }
        escudo(fichas, grupos[g].cel[i], ex, ey, 24, 16, p->lista && escolhida(grupos[g].cel[i]) ? 0x282828u : eu ? 0x808080u : 0x707070u);
    }
}

static void painel_lado(uint32_t fichas, int lado, int vez, int pulso) {
    const uint32_t m = mem + 2u * (uint32_t)lado;
    Painel p = { lado ? "Visitante" : "Casa", NULL, lado };
    p.pronto = psx_mod_read_half(TELA + 0x18u + 2u * (uint32_t)lado) != 0 || vez == 50;
    p.espera = !p.pronto && vez != JUNTOS && vez != (lado ? FORA : CASA);
    p.nivel = psx_mod_read_byte(m); p.g = psx_mod_read_byte(m + 1); p.c = psx_mod_read_half(TELA + 4u + 2u * (uint32_t)lado);
    painel(fichas, &p, pulso);
}

/* as vagas do campeonato: quatro por linha; na Copa cada linha é um grupo, na Master League são duas divisões */
static void vagas(uint32_t fichas, int modo, int etapa, int pulso) {
    const int x = 12, n = psx_mod_read_byte(NVAGAS), linhas = n / 4, nas_vagas = psx_mod_read_byte(CURSOR), v = psx_mod_read_byte(CURSOR + 2);
    const int marcada = etapa == 10 && psx_mod_read_byte(PRIMEIRO) ? psx_mod_read_byte(PRIMEIRO + 2) : -1;
    const int margem = modo == COPA ? 25 : 9, larg = (PX - margem - 7) / 4, topo = modo == MESTRE ? 20 : 0;
    int h = (PH - 30 - 2 * topo) / (linhas ? linhas : 1);
    if (h > 62) h = 62;
    char q[12];
    faixa(x, PY, PX, PH, 0x301008u, 0x180804u);
    faixa(x, PY, PX, 22, 0xE07828u, 0x602808u);
    moldura(x, PY, PX, PH, 2, 0xE07828u);
    escreve(F_N, modo == COPA ? "Grupos" : modo == MESTRE ? "Divis\xF5""es" : "Participantes", x + 7, PY + 3, BRANCO);
    snprintf(q, sizeof q, "%d/%d", postos(), n);
    escreve(F_N, q, x + PX - 7 - largura(F_N, q), PY + 3, BRANCO);
    for (int i = 0; i < n; i++) {
        const int l = i / 4, ex = x + margem + larg * (i % 4), meio = modo == MESTRE && l >= linhas / 2;
        const int ey = PY + 26 + l * h + topo * (1 + meio), eu = nas_vagas && i == v && etapa <= 10, t = vaga(i);
        const int jog = psx_mod_read_byte(VAGAS + 2u * (uint32_t)i + 1);
        if (modo == MESTRE && i % (n / 2) == 0) escreve(F_N, i ? "Divis\xE3o 2" : "Divis\xE3o 1", x + 9, ey - 19, i ? 0xF0C080u : 0x60D0F8u);
        if (modo == COPA && i % 4 == 0) { snprintf(q, sizeof q, "%d", l + 1); escreve(F_B, q, x + 9, ey + (h - 22) / 2, 0xF0C080u); }
        const uint32_t borda = eu ? (uint32_t)pulso << 8 | (uint32_t)pulso / 4 : i == marcada ? 0x20D8F8u : jog > 0 && jog < 9 ? 0x3030E0u : 0x502818u;
        moldura(ex, ey, larg - 1, h - 3, eu || i == marcada ? 2 : 1, borda);
        ret(ex + 2, ey + 2, larg - 5, h - 7, 0x140A04u);
        if (t != 0xFF) escudo(fichas, celula_de(t), ex + (larg - 1 - 30) / 2, ey + (h - 3 - 20) / 2, 30, 20, 0x808080u);
        if (jog > 0 && jog < 9) { snprintf(q, sizeof q, "J%d", jog); escreve(F_M, q, ex + 4, ey + 2, 0x40F8F8u); }
    }
}

static void ajuda(const char *xis) {               /* quadrado, círculo e xis; o ponto da tela é mais largo que alto */
    int x = 74; const int y = 442;
    ret(x, y + 2, 9, 14, 0xC080E0u); ret(x + 2, y + 4, 5, 10, 0x100804u);
    x = escreve(F_N, "Aleat\xF3rio", x + 14, y, BRANCO) + 18;
    static const uint8_t bola[7][2] = { {3,3}, {1,7}, {0,3}, {0,3}, {0,3}, {1,7}, {3,3} };
    for (int i = 0; i < 7; i++) { ret(x + bola[i][0], y + 2 + 2 * i, bola[i][1], 2, 0x4848F0u); if (i > 1 && i < 5) ret(x + 6, y + 2 + 2 * i, 3, 2, 0x4848F0u); }
    x = escreve(F_N, "OK", x + 14, y, BRANCO) + 18;
    for (int i = 0; i < 7; i++) { ret(x + i, y + 2 + 2 * i, 2, 2, 0xF0A060u); ret(x + 6 - i, y + 2 + 2 * i, 2, 2, 0xF0A060u); }
    escreve(F_N, xis, x + 13, y, BRANCO);
}

static int desenho(CPUState *cpu) {
    if (cpu->gpr[4] != 11 || !nossa_tela() || !arena) return 0;
    monta_grupos();
    if (!ngrupos) return 0;
    const uint32_t fichas = chama(cpu, RECURSO, 0x301Bu);
    const int fase = (int)(psx_mod_read_word(0x1F800040u) & 31), pulso = 160 + 6 * (fase < 16 ? fase : 31 - fase);
    /* nome do time e barras antigas, e os dois cursores */
    psx_mod_write_word(OBJETO + 52u * 9u + 0x1Cu, 0);
    psx_mod_write_word(OBJETO + 52u * 10u + 0x1Cu, 0);
    const uint32_t cursor = psx_mod_read_word(TELA + 0x20u);
    psx_mod_write_half(cursor + 0xEu, 0x300); psx_mod_write_half(cursor + 0x32u, 0x300);   /* para fora da tela */
    ncmd = 0;
    for (int l = 0; l < 2; l++) painel_lado(fichas, l, psx_mod_read_half(TELA + 0x16u), pulso);
    ajuda("Voltar");
    envia(psx_mod_read_word(0x1F8000A0u), 4);
    return 1;
}

static int desenho_lista(CPUState *cpu) {
    if (cpu->gpr[4] != 18 || !nossa_lista() || !arena) return 0;
    monta_grupos();
    if (!ngrupos) return 0;
    const uint32_t fichas = chama(cpu, RECURSO, 0x301Bu);
    const int fase = (int)(psx_mod_read_word(0x1F800040u) & 31), pulso = 160 + 6 * (fase < 16 ? fase : 31 - fase);
    const int modo = psx_mod_read_byte(MODO), etapa = psx_mod_read_half(LISTA + 0x16u), nas_vagas = psx_mod_read_byte(CURSOR);
    const int seu = modo == MESTRE && etapa == 0 && (!postos() || psx_mod_read_word(SEM_VAGAS) == 1);
    psx_mod_write_word(OBJETO + 52u * 16u + 0x1Cu, 0);
    psx_mod_write_word(OBJETO + 52u * 17u + 0x1Cu, 0);
    const uint32_t cursor = psx_mod_read_word(LISTA + 0x20u);
    psx_mod_write_half(cursor + 0xEu, 0x300); psx_mod_write_half(cursor + 0x32u, 0x300);
    Painel p = { seu ? "Seu clube" : nas_vagas ? "Vaga" : "Times", NULL, 1 };
    const int time = psx_mod_read_byte(CURSOR + 3);
    p.lista = 1; p.apagado = nas_vagas;
    p.nivel = psx_mod_read_byte(mem + 4u); p.g = psx_mod_read_byte(mem + 5u); p.c = psx_mod_read_byte(CURSOR + 1);
    if (etapa == 10 && nas_vagas) { p.canto = "Escolha a vaga"; p.titulo = ""; if (!psx_mod_read_byte(PRIMEIRO)) { p.c = psx_mod_read_byte(PRIMEIRO + 1); p.nivel = 1; } }
    else if (nas_vagas && time != 0xFF) { p.c = celula_de(time); p.pronto = 1; p.canto = ""; }
    if (etapa >= 20) { p.pronto = 1; p.titulo = etapa == 20 ? "Tudo pronto" : "Sorteando"; p.canto = ""; for (int i = 0; i < psx_mod_read_byte(NVAGAS); i++) { const int j = psx_mod_read_byte(VAGAS + 2u * (uint32_t)i + 1); if (j == 1) p.c = celula_de(vaga(i)); } }
    ncmd = 0;
    vagas(fichas, modo, etapa, pulso);
    painel(fichas, &p, pulso);
    ajuda(etapa == 0 && postos() && (nas_vagas ? time != 0xFF : !p.nivel) ? "Tirar" : "Voltar");
    envia(psx_mod_read_word(0x1F8000A0u), 4);
    return 1;
}

/* chamadas por bancos.c */
void escolha_limpa(void) { arena = pos = mem = 0; }

void escolha_ativa(void) {
    arena = psx_mod_alloc_gpu_dma_memory(ARENA, 16); pos = 0;
    mem = psx_mod_alloc_guest_memory(16, 16);
    if (!arena || !mem) fprintf(stderr, "brasileirao: sem memoria para a tela de escolha, fica a original\n");
}

PSX_MOD_CONSTRUCTOR(brasileirao_escolha) {
    /* as mesmas primeiras instruções do SELECT2.BIN: em outra tela, outro código ocupa estes endereços */
    static const uint32_t ini[] = { 0x27BDFFD8u, 0x24020002u, 0xAFA20010u, 0x00041040u };
    static const uint32_t des[] = { 0x27BDFFD8u, 0x00041040u, 0x00441021u, 0x00021080u };
    static const uint32_t com[] = { 0x27BDFFD8u, 0xAFB3001Cu, 0x00809821u, 0xAFB40020u };
    static const uint32_t des_l[] = { 0x27BDFFE0u, 0xAFBF001Cu, 0x0C03479Eu, 0xAFB00018u };
    static const uint32_t com_l[] = { 0x27BDFF60u, 0xAFB60090u, 0x0080B021u, 0x00161040u };
    static const uint32_t sor[] = { 0x27BDFFE8u, 0xAFB00010u, 0x00008021u, 0xAFBF0014u };
    psx_mod_register_function_override(PLUGIN ":desenha_l", 0x800D2D24u, desenho_lista, des_l, 4, 2000);
    psx_mod_register_function_override(PLUGIN ":comanda_l", 0x800D2DD8u, comando_lista, com_l, 4, 0);
    psx_mod_register_function_override(PLUGIN ":sorteia", 0x800E3E4Cu, sorteia, sor, 4, 0);
    psx_mod_register_function_override(PLUGIN ":abre", 0x800D1B9Cu, abertura, ini, 4, 0);
    psx_mod_register_function_override(PLUGIN ":desenha", 0x800D1E78u, desenho, des, 4, 2000);
    psx_mod_register_function_override(PLUGIN ":comanda", 0x800D21ECu, comando, com, 4, 0);
}
