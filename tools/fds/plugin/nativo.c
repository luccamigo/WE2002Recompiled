/* Amistoso sem os menus do jogo: as telas do projeto escolhem tudo, e este módulo escreve nos dados do jogo e chama as
 * rotinas dele que carregam, pausam, trocam e encerram a partida. Nenhum botão é apertado no lugar de quem joga.
 *
 * Só age quando o pacote tem uma tela com `quando = menu` e as telas aparecem de verdade (tela_viva). Copas, ligas,
 * Master League, treino, opções e memória continuam sendo os do jogo: fds_nativo_original() abre um deles, e o nosso
 * menu volta quando o dele voltaria para a lista principal.
 *
 * O menu principal do jogo é uma função chamada a cada quadro (800D6670), com o passo em 800F1924: 0 a 0xB montam a
 * lista, 0xC é a lista parada, 0x14 em diante é o que a pessoa escolheu. Ela devolve 2 quando a partida está escolhida. */
#include "fds.h"
#include "tela.h"
#include <string.h>

#define PASSO    0x800F1924u
#define CURSOR   0x800F1A80u
#define CURSOR2  0x800F1AB4u
#define OPC      0x8010D450u            /* opções da partida, uma por palavra: estação, clima, tempo, nível, prorrogação, gol de ouro, pênaltis, estádio */
#define SUB1     0x80075781u
#define SUB3     0x80075783u
#define SUB4     0x80075784u
#define ITEM     0x80075788u            /* passo do item do menu de pausa */
#define ESCOLHIDO 0x80075500u           /* linha do menu de antes da partida; 4 é "sair", e 8001AB10 olha isso para saber aonde ir */
#define HUMANOS  0x8007555Fu
#define LISTA    0x800756C4u            /* [2][23] ordem do elenco: 11 titulares e o banco */
#define PEDE_N   0x8007B84Fu            /* [2] trocas pedidas; pares em ..51 (banco) e ..57 (titular) */
#define PEDE_B   0x8007B851u
#define PEDE_T   0x8007B857u
#define FEZ      0x80063204u            /* 5 palavras por jogador: 2 já saiu ou entrou, 4 vai trocar */
#define PAPEIS   0x800530ACu
#define LUGARES  0x800532ECu
#define P_PAPEL  0x800530C4u            /* formações prontas; 0x30 e 0x31 são as dos dois times */
#define P_LUGAR  0x80053314u

static int ligado, orig, orig_k, quer, cpu_, antes_, entrou, sai, decide, indo, espera_fim, aplica_;       /* orig: 1 abrindo um modo do jogo, 2 dentro dele */
static uint32_t segura_q, antes_q, orig_q;
static int treina, relogio0; static uint32_t fora_;     /* treino livre: 1 só o goleiro do outro lado, 2 o time completo; o relógio não anda */
static int g(CPUState *cpu, uint32_t f, uint32_t a, uint32_t b, uint32_t c) { return (int)psx_mod_call_guest(cpu, f, cpu->gpr[31], a, b, c, 0); }
static int recente(uint32_t q) { return q && fds_quadro() - q < 10; }

int fds_nativo(void) { return ligado && tela_viva(); }
int fds_nativo_menu(void) { return recente(segura_q) && !quer && !orig; }
int fds_nativo_nossa(void) { return fds_nativo() && !orig && r8(MODO) == 0 && r8(FASE) >= 4 && r8(FASE) <= 7; }
int fds_nativo_antes(void) { return recente(antes_q); }
/* 1 segura a pausa; 2 a rotina de saída do jogo está soltando a pausa, e ninguém mexe nela */
int fds_nativo_ocupa(void) { return sai == 2 && r8(ITEM) >= 0x15 ? 2 : sai || aplica_; }
/* 0 nada, 1 a caminho da partida, 2 a caminho do menu: a tela do jogo fica coberta */
int fds_nativo_cobre(void) {
    const int f = r8(FASE), s1 = r8(SUB1), s = r8(SUBFASE);
    if (!fds_nativo()) return 0;
    if (orig == 1 && f == 4) return 2;
    if (orig || r8(MODO)) return 0;
    if (f == 4) return s1 || s == 0xF2 || quer ? 1 : fds_no_menu() ? 0 : s <= 1 ? 2 : 0;
    if (f == 5) return !fds_nativo_antes() && (s1 == 2 || (s1 != 1 && s <= 5));
    if (f == 7) return 2;
    if (f == 6 && indo) return indo;
    return f == 6 && sai && r8(ITEM) >= 0x15 ? 2 : 0;
}

/* ---- do menu para a partida ---- */
static int var(const char *n) { const int *p = fds_menus_variavel(n); return p ? *p : 0; }
void fds_nativo_joga(int a, int b, int cpu, int antes) {
    if (a >= 0) w8(TIMES, (uint8_t)a);
    if (b >= 0) w8(TIMES + 1, (uint8_t)b);
    cpu_ = cpu; antes_ = antes; quer = 1; entrou = sai = decide = 0;
    treina = var("treino"); relogio0 = 0; fora_ = 0;
}
int fds_nativo_original(int k) { if (!fds_nativo_menu()) return 0; orig = 1; orig_k = k; orig_q = fds_quadro(); return 1; }
static void lados(CPUState *cpu) {      /* quem controla cada time: 0 você em casa, 1 ninguém, 2 você fora, 3 um de cada lado, 4 os dois em casa */
    static const int8_t q[5][2] = { { -1, 0 }, { 0, 0 }, { 1, 0 }, { -1, 1 }, { -1, -1 } }; const uint32_t p = 0x8010B7D0u; const int m = cpu_ >= 0 && cpu_ < 5 ? cpu_ : 0;
    w8(p, (uint8_t)q[m][0]); w8(p + 1, (uint8_t)q[m][1]); w8(p + 2, 0); w8(p + 3, 0);
    w8(HUMANOS, (uint8_t)g(cpu, 0x8008C9A8u, p, 0, 0));
}
/* as duas cores da camisa e quanto a segunda ocupa: a peça de 24 x 33 e as 16 cores que o mod do Brasileirão deixa em SELECT2.BIN; 0 se o time é o do jogo */
typedef struct { int c[2][3], m[2]; } Camisa;
static int camisa(uint32_t k, Camisa *s) {
    static const uint8_t outra[6] = { 0, 50, 50, 25, 18, 50 };     /* liso, listras, aros, faixa, peito, metade */
    const uint32_t cores = 0x800F5040u + 32 * k; uint32_t p = (uint32_t)r32(0x80102210u + 4 * k);
    if (p < 0x800CB000u || p > 0x80120000u) return 0;
    for (int i = 0; i < 16; i++, p += 10) {
        if (r8(p + 9) != k) return 0;
        if (r8(p) == 24 && r8(p + 1) == 33 && r8(p + 3) == 200 && r8(p + 2) < 144) {
            const int v[2] = { r16(cores + 30), r16(cores + 12) };
            s->m[1] = outra[r8(p + 2) / 24]; s->m[0] = 100 - s->m[1];
            for (int n = 0; n < 6; n++) s->c[n / 3][n % 3] = (v[n / 3] >> n % 3 * 5 & 31) * 255 / 31;
            return 1;
        }
        if (r8(p + 8) == 255) return 0;
    }
    return 0;
}
static int longe(const int *a, const int *b) {      /* o tom pesa mais que o claro e escuro */
    const int r = a[0] - b[0], v = a[1] - b[1], z = a[2] - b[2], luz = (30 * r + 59 * v + 11 * z) / 100;
    return luz * luz + 9 * ((r - luz) * (r - luz) + (z - luz) * (z - luz)) / 4;
}
/* o que ficou no automático: titular dos dois; se confunde, muda o visitante, e só depois o da casa. Confunde quando a cor
   média é próxima ou quando mais de 30% das duas camisas têm a mesma cor (listrado de preto contra preto liso) */
static int combina(int ta, int tb, int a, int b, int *ka, int *kb) {
    static const uint8_t ordem[4][2] = { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 } }; Camisa c[2][2]; int melhor = -1;
    for (int j = 0; j < 2; j++) if (!camisa((uint32_t)(ta * 2 + j), &c[0][j]) || !camisa((uint32_t)(tb * 2 + j), &c[1][j])) return 0;
    for (int i = 0; i < 4; i++) {
        const int x = ordem[i][0], y = ordem[i][1]; const Camisa *p = &c[0][x], *q = &c[1][y]; int v[2][3], d, igual = 0, nota;
        if ((a && x != (a > 1)) || (b && y != (b > 1))) continue;
        for (int n = 0; n < 3; n++) { v[0][n] = (p->c[0][n] * p->m[0] + p->c[1][n] * p->m[1]) / 100; v[1][n] = (q->c[0][n] * q->m[0] + q->c[1][n] * q->m[1]) / 100; }
        for (int n = 0; n < 4; n++) if (longe(p->c[n / 2], q->c[n % 2]) < 80 * 80) igual += p->m[n / 2] < q->m[n % 2] ? p->m[n / 2] : q->m[n % 2];
        d = longe(v[0], v[1]); if (igual > 100) igual = 100;
        nota = d / 100 * (101 - igual);
        if (nota > melhor) { melhor = nota; *ka = x; *kb = y; }
        if (d >= 90 * 90 && igual <= 30) { *ka = x; *kb = y; break; }
    }
    return 1;
}
static void uniformes(CPUState *cpu) {
    const int a = var("uniforme_a"), b = var("uniforme_b"), ta = g(cpu, 0x800894FCu, r8(TIMES), 0, 0), tb = g(cpu, 0x800894FCu, r8(TIMES + 1), 0, 0);
    int ka = a > 1, kb = b > 1;
    if (!combina(r8(TIMES), r8(TIMES + 1), a, b, &ka, &kb) && !b) kb = g(cpu, 0x8008C058u, (uint32_t)ta, (uint32_t)ka, (uint32_t)tb) & 1;         /* time do jogo: a regra dele */
    w8(0x80075557u, (uint8_t)ka); w8(0x80075558u, (uint8_t)kb);
    if (!b) g(cpu, 0x8008D270u, 0, 0, 0);
}
static void opcoes(void) {
    static const char *const nome[3] = { "prorrogacao", "gol_de_ouro", "penaltis" };
    const int noite = var("periodo"), chuva = var("clima"), est = var("estadio"), salvo = r8(0x80072B30u); int k = est > 0 && est <= 16 ? est - 1 : fds_sorte(16);
    while (r8(0x80102C84u + 4u * (uint32_t)k) == 13) k = fds_sorte(16);
    w32(OPC, r8(0x8007BA92u) & 1);
    w32(OPC + 4, (uint32_t)((noite ? noite == 2 : fds_sorte(2)) | (chuva ? chuva == 2 : !fds_sorte(6)) << 1));
    w32(OPC + 8, r8(0x80072B2Eu)); w32(OPC + 12, r8(0x80072B2Fu));
    for (int i = 0; i < 3; i++) { const int v = var(nome[i]); w32(OPC + 16 + 4u * (uint32_t)i, v ? v == 2 : salvo >> i & 1); }
    w32(OPC + 28, (uint32_t)k); w32(OPC + 32, r8(0x80072B31u));
}
static int menu(CPUState *cpu) {        /* 800D6670: a lista principal do jogo e o que sai dela */
    const uint32_t p = (uint32_t)r32(PASSO);
    if (!fds_nativo()) return 0;
    if (!orig && fds_pilotando() && !quer) { int a, b, c; fds_piloto_pede(&a, &b, &c); fds_nativo_joga(a, b, c, 0); }
    if (quer && !orig) {
        quer = 0; segura_q = 0; w8(MODO, 0);
        opcoes(); uniformes(cpu); lados(cpu);
        cpu->gpr[2] = 2; return 1;
    }
    if (orig == 1) {
        if (p == 0xC) {
            w8(CURSOR, (uint8_t)(orig_k & 15));
            if (orig_k == 7) { w8(MODO, 9); w32(PASSO, 0x5A); }
            else if (orig_k == 5) { w8(MODO, 10); w8(CURSOR2, 5); w32(PASSO, 0x32); }
            else w32(PASSO, 0x14);
        }
        if (p >= 0x14) orig = 2;
        return 0;
    }
    if (orig == 2) { if (p >= 0x14) return 0; orig = 0; }
    w16(0x80075914u, 0);                /* o jogo conta 90 s sem botão e vai para a demonstração */
    segura_q = fds_quadro(); cpu->gpr[2] = 0;
    return 1;
}

/* ---- entre o carregamento e a bola rolar ---- */
static int apertou(CPUState *cpu) {     /* 8001CFEC: alguém apertou Start ou O? As faixas de apresentação do jogo passam direto */
    if (!fds_nativo_nossa()) return 0;
    if (r8(FASE) == 6 && r8(SUBFASE) == 10 && r8(SUB3) == 3 && decide) { cpu->gpr[2] = 1; return 1; }        /* a volta dos gols: quem já escolheu não espera */
    if (r8(FASE) != 5) return 0;
    if (r8(SUB1) == 1 ? !fds_pilotando() : r8(SUBFASE) == 5 || (r8(SUBFASE) == 3 && !fds_pilotando()) ? 0 : !fds_pilotando()) return 0;
    cpu->gpr[2] = 1; return 1;
}
static void entra(CPUState *cpu) {      /* o que o item "começar" do menu de antes da partida faz no fim */
    g(cpu, 0x8002660Cu, 0, 0, 0); w8(ITEM, 2); g(cpu, 0x8002DF38u, 0, 0, 0);
    w8(PARADA, 0); w8(ITEM, 0); w8(ESCOLHIDO, 0); entrou = antes_ = 0; antes_q = 0;
}

/* ---- escalação e formação ---- a tela é de frente.c; aqui ficam os dados do jogo */
int fds_escala(int l, int pos) { return r8(LISTA + (uint32_t)(l * 23 + pos)); }
int fds_escala_papel(int l, int pos) { return r8(PAPEIS + (uint32_t)(l * 11 + pos)); }
void fds_escala_lugar(int l, int pos, int *x, int *y) { const uint32_t a = LUGARES + (uint32_t)(l * 20 + pos - 1); *x = pos ? r8(a) : 0; *y = pos ? r8(a + 10) : 52; }
static uint32_t fez(int l, int vaga) { return FEZ + (uint32_t)(l * 0x73 + vaga * 5) * 4; }
int fds_escala_pedida(int l, int pos) {        /* com quem este lugar da lista vai trocar, ou -1 */
    for (uint32_t k = 0; k < 3 && k < r8(PEDE_N + (uint32_t)l); k++) { const int t = r8(PEDE_T + (uint32_t)l * 3 + k), b = r8(PEDE_B + (uint32_t)l * 3 + k); if (t == pos) return b; if (b == pos) return t; }
    return -1;
}
int fds_escala_restam(int l) {          /* o jogo permite 3 trocas */
    int n = 3; if (r8(FASE) != 6) return 99;
    for (int p = 11; p < 23; p++) n -= r8(fez(l, fds_escala(l, p))) >> 1 & 1;
    return n - r8(PEDE_N + (uint32_t)l);
}
/* 0 livre, 1 já saiu, 2 expulso, 3 suspenso ou machucado */
int fds_escala_fora(int l, int pos) {
    const int v = fds_escala(l, pos); const uint32_t c = (uint32_t)r32(0x8007BB48u + 4u * (uint32_t)l);
    if (r8(FASE) == 6 && (r8(0x80075568u + (uint32_t)(l * 23 + v)) & 15) > 1) return 2;
    if (pos > 10 && r8(FASE) == 6 && r8(fez(l, v)) & 2) return 1;
    if (c >= 0x80000000u && c < 0x80200000u) { const int s = r8(c + (uint32_t)v); if (s >> 4 >= 2 || s & 0xE) return 3; }
    return 0;
}
static void troca_na_lista(int l, int a, int b) {
    static const uint32_t cobra[7] = { 0x80072BB6u, 0x80072BD6u, 0x80072B56u, 0x80072B76u, 0x80072B96u, 0x8007E9B0u, 0x80072FFEu };        /* faltas, escanteios, pênalti e capitão: quem sai entrega a vez */
    const uint32_t p = LISTA + (uint32_t)l * 23; const int va = r8(p + (uint32_t)a), vb = r8(p + (uint32_t)b);
    w8(p + (uint32_t)a, (uint8_t)vb); w8(p + (uint32_t)b, (uint8_t)va);
    if ((a > 10) != (b > 10)) for (int i = 0; i < 7; i++) if (r8(cobra[i] + (uint32_t)l) == (a > 10 ? vb : va)) w8(cobra[i] + (uint32_t)l, (uint8_t)(a > 10 ? va : vb));
}
/* 0 feito; 1 sem trocas; 2 não pode; 3 pedido, vale na próxima bola parada; 4 pedido desfeito */
int fds_escala_troca(int l, int a, int b) {
    const uint32_t n = PEDE_N + (uint32_t)l, t = PEDE_T + (uint32_t)l * 3, r = PEDE_B + (uint32_t)l * 3; const int jogo = r8(FASE) == 6;
    if (a > b) { const int x = a; a = b; b = x; }
    if (a == b) return 2;
    if (jogo) for (uint32_t k = 0; k < r8(n) && k < 3; k++) if (r8(t + k) == a || r8(r + k) == b || r8(t + k) == b) {
        if (r8(t + k) != a || r8(r + k) != b) return 2;
        for (; k < 2; k++) { w8(t + k, r8(t + k + 1)); w8(r + k, r8(r + k + 1)); }
        w8(t + 2, 0xFF); w8(r + 2, 0xFF); w8(n, r8(n) - 1); w8(fez(l, fds_escala(l, a)), r8(fez(l, fds_escala(l, a))) & ~4); w8(fez(l, fds_escala(l, b)), r8(fez(l, fds_escala(l, b))) & ~4); aplica_ = 1; return 4;
    }
    if (fds_escala_fora(l, a) || fds_escala_fora(l, b)) return 2;
    if (!jogo || b < 11) { if (jogo && !a) return 2; troca_na_lista(l, a, b); aplica_ = 1; return jogo ? 3 : 0; }
    if (a > 10) return 2;
    if (fds_escala_restam(l) < 1) return 1;
    { const uint32_t k = r8(n); w8(t + k, (uint8_t)a); w8(r + k, (uint8_t)b); w8(n, (uint8_t)(k + 1)); }
    aplica_ = 1; return 3;
}
int fds_forma_pronta(int l) { return r8(0x800758FDu + (uint32_t)l); }
int fds_forma_papel(int n, int pos) { return r8(P_PAPEL + (uint32_t)(n * 11 + pos)); }
int fds_forma_quantas(void) {           /* as prontas do jogo vêm primeiro; o resto da tabela repete a mesma */
    int n = 1; for (; n < 0x30; n++) { int igual = 0; for (int k = 0; k < n && !igual; k++) { igual = 1; for (uint32_t i = 0; i < 20 && igual; i++) igual = r8(P_LUGAR + (uint32_t)n * 20 + i) == r8(P_LUGAR + (uint32_t)k * 20 + i) && (i > 10 || r8(P_PAPEL + (uint32_t)n * 11 + i) == r8(P_PAPEL + (uint32_t)k * 11 + i)); } if (igual) break; }
    return n;
}
void fds_forma_usa(int l, int n) {      /* 0x30 e 0x31: a do time */
    for (uint32_t i = 0; i < 11; i++) w8(PAPEIS + (uint32_t)l * 11 + i, r8(P_PAPEL + (uint32_t)n * 11 + i));
    for (uint32_t i = 0; i < 20; i++) w8(LUGARES + (uint32_t)l * 20 + i, r8(P_LUGAR + (uint32_t)n * 20 + i));
    w8(0x800758FDu + (uint32_t)l, (uint8_t)n); aplica_ = 1;
}
static void desarma(int n) { for (uint32_t i = 0; i < 23; i++) w8(JOG + i * JOG_TAM + (uint32_t)n, 0); }
static void aplica(CPUState *cpu) {     /* o passo 0x2B da tela de formação do jogo (8002E4D4), por situação da partida */
    const int s = r8(SUBFASE); aplica_ = 0;
    g(cpu, 0x80030BF8u, 0, 0, 0); g(cpu, 0x8002660Cu, 0, 0, 0);
    if (r8(FASE) == 5) { g(cpu, 0x80030770u, 0, 0, 0); desarma(1); return; }
    if (r8(SUB4) != 5) return;
    if (s == 2) {
        w8(0x8007E1AAu, 1); g(cpu, 0x80030770u, 1, 0, 0);
        if (r8(SUB3) < 2) { w8(SUB3, 0); for (int i = 0; i < 3; i++) g(cpu, 0x800F8040u, 0, 0, 0); } else { w8(SUB3, 2); g(cpu, 0x800FB850u, 0, 0, 0); }
        g(cpu, 0x8002E4A0u, 0, 0, 0);
    } else if (s == 3) { w16(0x80075914u, 0); if (r8(SUB3)) { w8(SUB3, 1); g(cpu, 0x800FC42Cu, 0, 0, 0); g(cpu, 0x8002E4A0u, 0, 0, 0); g(cpu, 0x800C1178u, 0, 0, 0); } }
    else if (s == 4) { if (r8(SUB3)) { w8(SUB3, 1); g(cpu, 0x800FD210u, 0, 0, 0); g(cpu, 0x8002E4A0u, 0, 0, 0); } }
    else if (s == 9) w16(0x80075914u, 0);
    else if (s == 10) { g(cpu, 0x80030770u, 3, 0, 0); desarma(1); }
}

/* ---- pausa ---- menus.c chama no lugar do menu de pausa do jogo; 1 = o do jogo não aparece neste quadro */
int fds_nativo_pausa(CPUState *cpu) {
    if (!fds_nativo_nossa()) return 0;
    if (aplica_) aplica(cpu);
    if (r8(FASE) == 5) {
        const int tem = !sai && !entrou && (antes_ || !fds_pilotando()) && fds_menus_tem_antes();
        if (sai) goto fora;
        if (tem) { antes_q = fds_quadro(); fds_piloto_para(); return 1; }
        entra(cpu); return 1;
    }
    if (!sai) return 0;
fora:
    if (sai == 1) { sai = 2; w8(ITEM, 0x14); if (r8(FASE) == 5) w8(ESCOLHIDO, 4); }
    { uint32_t p = 0x80054E00u; while (p < 0x80054F80u && (uint32_t)r32(p + 4) != 0x8002E0F8u) p += 4; g(cpu, 0x8002E0F8u, p, 0, 0); }
    if (!r8(PARADA)) { sai = 0; antes_ = entrou = 0; antes_q = 0; }
    return 1;
}
void fds_nativo_entra(void) { entrou = 1; }
void fds_nativo_sai(void) { if (fds_nativo_nossa() && (r8(FASE) == 6 || fds_nativo_antes())) sai = 1; }

/* ---- intervalo e fim ---- */
void fds_nativo_segue(int d) { decide = d; espera_fim = 0; indo = fds_menus_no_fim() ? d : 0; }        /* 1 jogar de novo, 2 menu; a cena de fim do jogo segue por baixo da capa */
static int estatistica(CPUState *cpu) { /* 8014CFC0: o quadro de estatísticas entre os tempos; faz só o que vem depois dele */
    const int b = r8(0x80139B78u);
    if (!fds_nativo_nossa()) return 0;
    w8(0x80075790u, 1);
    if (!(g(cpu, 0x800345D8u, 0x20, 0, 0) & 0xff)) return 1;
    if (fds_menus_espera()) fds_menus_cena_acabou();   /* o campo esvaziou: agora entra a nossa tela */
    if (fds_menu_aberto() || fds_frente_ocupa()) return 1;
    if (b <= 2) { w8(0x80139B77u, 3); w8(0x80139B79u, 0); w16(0x80075914u, 0); g(cpu, 0x8001B2BCu, 0, 0, 0); return 1; }
    if (r8(PARADA) == 1) return 1;
    w8(0x80139BA4u, 0);
    g(cpu, 0x800317BCu, 1, 0, 0); g(cpu, 0x8001D840u, 0, 0, 0); g(cpu, 0x800316C0u, 0, 0, 0); g(cpu, 0x80031724u, 0, 0, 0);
    if (b == 3) { g(cpu, 0x8001B31Cu, 4, 0, 0); w8(0x8007B834u, 1); g(cpu, 0x8001B2A4u, 8, 0, 0); }
    else { g(cpu, 0x8001B31Cu, r8(TEMPO) + 1u, 0, 0); g(cpu, 0x8001B30Cu, 2, 0, 0); }
    w16(0x80075914u, 0);
    return 1;
}
static int pergunta(CPUState *cpu) {    /* 8014A7DC: "jogar mais uma?"; 0 esperando, 1 sim, 2 menu */
    if (!fds_nativo_nossa()) return 0;
    if (!decide && !fds_menu_aberto() && fds_carreira_competicao() < 0) { if (!espera_fim && fds_menus_abre_fim()) espera_fim = 1; else decide = 2; }
    cpu->gpr[2] = (uint32_t)decide; if (decide) { decide = 0; espera_fim = 0; }
    return 1;
}

/* 8014A550, passos 3 a 6 de "jogar mais uma": o jogo põe a lista de desenho (1F8000AC = 2, base 8011D400) por cima do código
 * da câmera e ainda chama a câmera por três quadros. Com a tela já apagada, os mesmos passos sem ela. */
static int recomeca(CPUState *cpu) {
    const int p = r8(0x80139B79u);
    if (p < 3 || p > 6 || !fds_nativo_nossa()) return 0;
    if (p < 6) { w8(0x1F8000ACu, 2); w8(0x80139B79u, (uint8_t)(p + 1)); }
    else { g(cpu, 0x8001B258u, 5, 0, 0); w8(SUB1, 2); }
    return 1;
}

/* 800924A8: a lista de objetos 3D do estádio, montada antes de estadios.c trocar o número do jogo pelo da base do projeto.
 * Com um número e o modelo de outro, o jogo lê um objeto que não existe e estraga a memória: aqui ela já nasce da base. */
static int objetos(CPUState *cpu) {
    static int dentro; const int o = r8(0x80075560u); const char *n; const FdsSec *s;
    if (dentro || !ligado || !(n = fds_nome_estadio(o))) return 0;
    for (int i = 0; (s = fds_acha("estadio", i)); i++) if (!strcmp(fds_txt(s, "nome", ""), n)) {
        const int b = fds_num(s, "base", 14);
        if (b < 0 || b > 16 || b == o) return 0;
        w8(0x80075560u, (uint8_t)b); dentro = 1; g(cpu, 0x800924A8u, 0, 0, 0); dentro = 0; w8(0x80075560u, (uint8_t)o);
        return 1;
    }
    return 0;
}

static void carrega(void) {
    ligado = 0;
    for (int i = 0; i < fds_nsec; i++) if (!strcmp(fds_sec[i].nome, "tela") && !strcmp(fds_txt(&fds_sec[i], "quando", ""), "menu")) ligado = 1;
}
int fds_nativo_treino(void) { return treina && fds_nativo_nossa() && fds_carreira_competicao() < 0; }
/* Treino livre: o relógio fica parado e, se pedido, os dez de linha do outro time saem com a bola rolando. Eles voltam
 * nas bolas paradas, porque o jogo espera alguém para bater a saída, o lateral e o escanteio. */
static void treino(void) {
    const int rola = r8(SUBFASE) == 1; const int cpu = cpu_ == 2 ? 0 : 1;
    if (!fds_nativo_treino() || r8(FASE) != 6) return;
    if (r32(RELOGIO) > 0) { if (relogio0) w32(RELOGIO, relogio0); else if (rola) relogio0 = r32(RELOGIO); }
    if (treina != 1) return;
    for (int i = 1; i < 23; i++) {
        const uint32_t p = fds_jog(i);
        if (i == 1 || i == 12 || r8(p + J_TIME) != cpu) continue;
        if (rola && r8(DONO) != i && r8(p + 1)) { w8(p + 1, 0); w8(p + 0x338, 1); fora_ |= 1u << i; }
        else if (!rola && fora_ >> i & 1) { w8(p + 1, 1); w8(p + 0x338, 0); fora_ &= ~(1u << i); }
    }
}
static void quadro(void) {
    treino();
    if (r8(FASE) == 6 && r8(SUBFASE) != 10) decide = 0;
    if (r8(FASE) != 6 || r8(SUBFASE) != 10) indo = 0;
    if (orig == 1 && fds_quadro() - orig_q > 600) { orig = 2; fds_erro("o menu do jogo demorou para abrir"); }
}
static void zera(void) { treina = 0; fora_ = 0; orig = quer = antes_ = entrou = sai = decide = indo = espera_fim = aplica_ = 0; segura_q = antes_q = 0; }
static int comando(const char *a, char *r, int cap) {
    if (strcmp(a, "nativo")) return 0;
    return snprintf(r, (size_t)cap, "{\"ligado\":%d,\"menu\":%d,\"nossa\":%d,\"original\":%d,\"antes\":%d,\"cobre\":%d,\"decide\":%d,\"sai\":%d,\"aplica\":%d,\"piloto\":%d}", fds_nativo(), fds_nativo_menu(), fds_nativo_nossa(), orig, fds_nativo_antes(), fds_nativo_cobre(), decide, sai, aplica_, fds_pilotando());
}
PSX_MOD_CONSTRUCTOR(registra_fds_nativo) {
    FDS_TROCA("menu principal", 0x800D6670u, menu, 0x27BDFFC0u, 0xAFB00020u, 0x24100001u, 0x3C04800Fu);
    FDS_TROCA("apresentacao", 0x8001CFECu, apertou, 0x27BDFFE0u, 0xAFB10014u, 0x3C118007u, 0x263154E0u);
    FDS_TROCA("estatistica", 0x8014CFC0u, estatistica, 0x27BDFFD8u, 0x24020001u, 0x24040020u, 0xAFB20018u);
    FDS_TROCA("objetos do estadio", 0x800924A8u, objetos, 0x27BDFFD8u, 0xAFB00020u, 0x3C108007u, 0x261054E0u);
    FDS_TROCA("recomeco", 0x8014A550u, recomeca, 0x27BDFFD0u, 0xAFB20018u, 0x3C128014u, 0x92529B78u);
    FDS_TROCA("jogar de novo", 0x8014A7DCu, pergunta, 0x3C038007u, 0x90635789u, 0x27BDFFE8u, 0x10600006u);
}
const FdsModulo fds_nativo_mod = { "nativo", carrega, quadro, zera, comando };
