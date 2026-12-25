/* Clubes do projeto: o nome de cada um para as telas do Studio, e o aviso ao pacote de texturas quando um
 * escudo muda. O escudo em si é uma imagem do pacote de texturas em alta resolução: o Studio dá a cada clube
 * uma paleta de bandeira só dele (remendos.bin e imagens.bin) e grava a imagem com o nome que essa paleta gera.
 *
 * Os nomes grandes da abertura da partida e do gol são imagens (BIN/T_NAME.BIN, quatro times ou cinco estádios por
 * imagem). O jogo manda só as da partida para a memória de vídeo; aqui as do projeto vão logo depois, por cima.
 *
 * [clube] vagas = 0, 63 ; nome = ... ; escudo = <nome do arquivo no projeto> ; camisas = 1, 0 (desenho da camisa
 * pequena titular e reserva na tela de opções da partida, -1 = a que está) */
#include "fds.h"
#include "tela.h"
#include <stdlib.h>
#include <string.h>

enum { TIMES_N = 95 };
static const char *nome_[TIMES_N];
static int8_t camisa_[TIMES_N][2];     /* desenho + 1, 0 = não mexe */
static uint32_t escudos_; static int leu;

static FdsClube cara_[TIMES_N];
const FdsClube *fds_clube(int t) { static const FdsClube nada = { "", 0x334155FFu, 0x94A3B8FFu, 0, -1, NULL, NULL, NULL, 0, 0, 0, -1, NULL }; return t >= 0 && t < TIMES_N && cara_[t].sigla ? &cara_[t] : &nada; }
static uint32_t cor_(const char *s) { return s && *s == '#' ? (uint32_t)strtoul(s + 1, NULL, 16) << 8 | 255 : 0x334155FFu; }
const char *fds_nome_clube(int t) { return t >= 0 && t < TIMES_N ? nome_[t] : NULL; }

static void mede(void);
static void carrega(void) {
    const FdsSec *s; uint32_t h = 2166136261u;
    memset((void *)nome_, 0, sizeof nome_); memset(camisa_, 0, sizeof camisa_); memset(cara_, 0, sizeof cara_);
    for (int i = 0; (s = fds_acha("clube", i)) != NULL; i++) {
        int v[8], c[2]; const int n = fds_lista(fds_txt(s, "vagas", ""), v, 8), nc = fds_lista(fds_txt(s, "camisas", ""), c, 2);
        for (int k = 0; k < n; k++) if (v[k] >= 0 && v[k] < TIMES_N) {
            nome_[v[k]] = fds_txt(s, "nome", NULL);
            if (fds_txt(s, "sigla", NULL)) { const char *f = fds_txt(s, "tela", NULL); cara_[v[k]] = (FdsClube){ fds_txt(s, "sigla", ""), cor_(fds_txt(s, "cor1", NULL)), cor_(fds_txt(s, "cor2", NULL)), fds_num(s, "forca", 0), f ? tela_imagem(f) : -1,
                fds_txt(s, "curto", nome_[v[k]]), fds_txt(s, "pais", NULL), fds_txt(s, "liga", "Times"), fds_num(s, "ata", 0), fds_num(s, "mei", 0), fds_num(s, "def", 0), v[0], s }; }
            for (int j = 0; j < nc; j++) if (c[j] >= 0 && c[j] < 6) camisa_[v[k]][j] = (int8_t)(c[j] + 1);
        }
        for (const char *p = fds_txt(s, "escudo", NULL); p && *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
        h = (h ^ (uint32_t)i) * 16777619u;
    }
    /* na primeira vez o motor ainda vai ler o pacote de texturas, ou acabou de ler */
    if (leu && h != escudos_) psx_mod_reload_hd_texture_pack();
    escudos_ = h; leu = 1; mede();
}

/* ---- nomes grandes ---- */
enum { LETRA = 10, NW = 216, NH = 16, EW = 256, EH = 12 };
#define RASCUNHO (r8(0x1F8000ACu) ? 0x8015DF00u : 0x8016A700u)      /* onde o jogo acabou de abrir a imagem original: já foi usada; o outro lado está em uso */
#define X_VISITANTE 0x8008AF7Cu         /* ENTER.BIN + 0xC444: s16 por time, x do nome da direita = 216 - largura */
static uint8_t larg_[TIMES_N]; static int16_t xdisco_[TIMES_N]; static int xtem_;

static void maiusculas(const char *s, char *o, size_t n) {
    size_t i = 0;
    for (; *s && i + 1 < n; s++, i++) { uint8_t c = (uint8_t)*s; if ((c >= 'a' && c <= 'z') || (i && (uint8_t)s[-1] == 0xC3 && c >= 0xA0 && c != 0xB7 && c != 0xBF)) c -= 32; o[i] = (char)c; }
    o[i] = 0;
}
/* cores da paleta do jogo: 15 = letra, 6 = borda suave, 13 = sombra */
static int pinta(const char *nome, float px, float inclina, int base, uint8_t *cor, int w, int h, int max) {
    static uint8_t a[EW * NH]; char m[96]; int n;
    maiusculas(nome, m, sizeof m); n = tela_alfa(LETRA, px, m, inclina, max, a, w, h, base);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const int v = a[y * w + x], s = x && y ? a[(y - 1) * w + x - 1] : 0;
        cor[y * w + x] = (uint8_t)(v > 150 ? 15 : v > 70 ? 6 : s > 100 ? 13 : 0);
    }
    return n;
}
static void manda(CPUState *cpu, const uint8_t *cor, int larg, int x, int y, int w, int h) {
    const uint32_t ret = RASCUNHO, dados = RASCUNHO + 8;
    w16(ret, (uint16_t)x); w16(ret + 2, (uint16_t)y); w16(ret + 4, (uint16_t)(w / 4)); w16(ret + 6, (uint16_t)h);
    for (int j = 0; j < h; j++) for (int i = 0; i < w / 2; i++) w8(dados + (uint32_t)(j * (w / 2) + i), (uint8_t)(cor[j * larg + i * 2] | cor[j * larg + i * 2 + 1] << 4));
    psx_mod_call_guest(cpu, 0x80039264u, cpu->gpr[31], ret, dados, 0, 0);
    psx_mod_call_guest(cpu, 0x80038FB8u, cpu->gpr[31], 0, 0, 0, 0);
}
/* a0 = lista de T_NAME, a1 = mandante, a2 = visitante, a3 = estádio */
static int nomes(CPUState *cpu) {
    static uint8_t c[EW * NH]; const uint32_t ra = cpu->gpr[31];
    const int t[2] = { (int)(cpu->gpr[5] & 0xFF), (int)(cpu->gpr[6] & 0xFF) }, est = (int)(cpu->gpr[7] & 0xFF);
    const char *e = fds_nome_estadio(est);
    func_override_call_original(cpu);
    cpu->gpr[31] = ra;
    if ((!e && !fds_nome_clube(t[0]) && !fds_nome_clube(t[1])) || !tela_fonte(LETRA, "fontes/forte.ttf")) return 1;
    for (int i = 0; i < 2; i++) {
        if (!fds_nome_clube(t[i])) continue;
        pinta(fds_nome_clube(t[i]), 18, .22f, 13, c, NW, NH, 190);
        manda(cpu, c, NW, 0x2E0, i ? 0x48 : 0x28, 128, NH); manda(cpu, c + 128, NW, 0x2E0, i ? 0x60 : 0x38, 88, NH);
    }
    if (e) {                            /* centralizado em 256 x 12: a metade da esquerda na linha de cima, a outra na de baixo */
        static uint8_t d[128 * 24]; const int n = pinta(e, 14, .2f, 10, c, EW, EH, 236), dx = (EW - n) / 2;
        memset(d, 0, sizeof d);
        for (int y = 0; y < EH; y++) for (int x = 0; x < EW - dx; x++) { const int q = x + dx; d[(q < 128 ? y : y + EH) * 128 + (q & 127)] = c[y * EW + x]; }
        manda(cpu, d, 128, 0x2C0, 0x28, 128, 24);
    }
    cpu->gpr[31] = ra;
    return 1;
}
static void mede(void) {
    static uint8_t c[EW * NH]; const int tem = tela_fonte(LETRA, "fontes/forte.ttf");
    memset(larg_, 0, sizeof larg_);
    if (tem) for (int t = 0; t < TIMES_N; t++) if (nome_[t]) larg_[t] = (uint8_t)(pinta(nome_[t], 18, .22f, 13, c, NW, NH, 190) + 1);
}
/* camisa pequena: o mod do Brasileirão deixa em cada uniforme uma peça de 24 x 33 com o desenho, escolhida pelo u.
 * Sem o mod as peças são as do jogo, e só as cores mudam (remendos.bin). */
static void camisas(void) {
    enum { LISTA = 0x80102210 };        /* SELECT2.BIN + 0x37210: um endereço por uniforme */
    for (uint32_t t = 0; t < TIMES_N; t++) for (uint32_t j = 0; j < 2; j++) {
        const uint32_t k = t * 2 + j; uint32_t p;
        if (!camisa_[t][j]) continue;
        p = r32((uint32_t)LISTA + 4 * k);
        if (p < 0x800CB000u || p > 0x80120000u) return;     /* outra tela na memória */
        for (int i = 0; i < 16; i++, p += 10) {
            if (r8(p + 9) != k) return;
            if (r8(p) == 24 && r8(p + 1) == 33 && r8(p + 3) == 200) { w8(p + 2, (uint8_t)((camisa_[t][j] - 1) * 24)); break; }
            if (r8(p + 8) == 255) break;
        }
    }
}
/* a tela de abertura guarda a largura de cada nome num quadro dela: troca assim que ela entra na memória */
static void quadro(void) {
    camisas();
    if (!xtem_) {
        uint32_t n = 0; uint8_t *b; xtem_ = -1;
        if (psx_mod_read_disc_file("ENTER.BIN", NULL, 0, &n) && n > 0xC444 + sizeof xdisco_ && (b = malloc(n)) != NULL) {
            if (psx_mod_read_disc_file("ENTER.BIN", b, n, &n)) { memcpy(xdisco_, b + 0xC444, sizeof xdisco_); xtem_ = 1; }
            free(b);
        }
    }
    if (xtem_ < 0 || (int16_t)r16(X_VISITANTE) != xdisco_[0]) return;
    for (int t = 1; t < TIMES_N; t++) if ((int16_t)r16(X_VISITANTE + 2u * (uint32_t)t) != xdisco_[t]) return;
    for (int t = 0; t < TIMES_N; t++) if (larg_[t]) w16(X_VISITANTE + 2u * (uint32_t)t, (uint16_t)(216 - larg_[t]));
}
PSX_MOD_CONSTRUCTOR(fds_clubes_registra) { FDS_TROCA("nomes", 0x80092178u, nomes, 0x27BDFFC8u, 0xAFB00018u, 0x00E08021u, 0x320300FFu); }

const FdsModulo fds_clubes = { "clubes", carrega, quadro, NULL, NULL };
