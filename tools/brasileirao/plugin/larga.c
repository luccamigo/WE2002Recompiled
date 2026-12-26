/* Tela larga (16:9) e jogadores com vértice preciso.
 *
 * O runtime já abre o campo de visão; falta o que o jogo desenha só até a borda da tela antiga.
 * Antes de cada lista de desenho ir para a GPU, a rotina percorre os pacotes e:
 *   - leva até a borda nova o que é liso e encosta na borda antiga (céu, faixas, linhas, escurecimento);
 *   - estica em torno do centro a figura que cobre a tela inteira.
 * A mudança é no próprio pacote e é idempotente: a coordenada nova já não encosta na borda antiga. */
#include "mod_plugins.h"
#include "cpu_state.h"
#include "func_override.h"
#include "gpu.h"
#include "pgxp.h"
#include "pgxp_session.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PLUGIN "br.brasileirao.bancos"
#define DRAW_OTAG 0x800395ACu
#define PUT_DRAW_ENV 0x8003961Cu
#define CLEAR_IMAGE 0x8003913Cu
#define DRAW_SYNC 0x80038FB8u
#define LARGURA_CAMPO 0x80061CE8u
#define BONECOS 0x80010AA4u
#define JOGADORES 0x80075928u
#define CORTE_DISTANCIA 0x8007B8B4u
#define BORDA_BONECO 365                /* metade da tela larga (341) e meio corpo */
#define ARENA 2048u                     /* cópias da chuva (256) e da chapa de metal (o resto) */
#define FOLGA 2                         /* sobra além da borda nova */

void gpu_ws_tag_background_prim(uint32_t prim);

static int larga;
static uint32_t arena;
static int esq, dir, topo, base;        /* bordas da tela antiga, em coordenada de desenho; dir = 0: não mexe */

static int sempre(void) { return 1; }
/* de 0x800000 para cima mora a memória extra das listas (texto traduzido, escudos); abaixo, a RAM do console */
static uint32_t le(uint32_t a) { return psx_mod_read_word(0x80000000u | (a & (a & 0x800000u ? 0xFFFFFCu : 0x1FFFFCu))); }
static int px(uint32_t w) { return (int16_t)w; }
static int py(uint32_t w) { return (int16_t)(w >> 16); }
static void grava_x(uint32_t a, int x) { psx_mod_write_half(0x80000000u | (a & 0x1FFFFCu), (uint16_t)x); }

static int desvio;                      /* menus da Liga: a tela inteira é desenhada 16 pontos para a esquerda */

/* x que encosta na borda antiga (ou passa um pouco dela) vai para a borda nova */
static int leva(int x) {
    int extra = (dir - esq + 5) / 6 + FOLGA;
    if (desvio && x >= dir + desvio - 1 && x < dir + extra) return dir + extra;
    if (x <= esq + 1 && x > esq - extra) return esq - extra;
    if (x >= dir - 1 && x < dir + extra) return dir + extra;
    return x;
}

/* As duas pontas de uma peça deitada. Fundo que tem a largura da tela mas está fora de centro
 * (menus da Liga: -208 a 176) também vai até as duas bordas. */
static void pontas(int *a, int *b) {
    int extra = (dir - esq + 5) / 6 + FOLGA;
    if (*b - *a >= dir - esq - 1 && *a <= esq + 1 && *a > esq - extra && *b >= dir - 24 && *b < dir + extra) { if (*b < dir - 1) desvio = *b - dir; *a = esq - extra; *b = dir + extra; }
    else { *a = leva(*a); *b = leva(*b); }
}

static void poligono(uint32_t a, uint32_t cor, uint32_t n) {
    int q = cor >> 27 & 1 ? 4 : 3, t = cor >> 26 & 1, g = cor >> 28 & 1, passo = 1 + t + g;
    uint32_t v[4]; int x[4], y[4];
    if (n < (uint32_t)(q * passo + 1 - g) || q != 4) return;
    for (int i = 0; i < 4; i++) { v[i] = a + 4 + 4 * i * passo; uint32_t w = le(v[i]); x[i] = px(w); y[i] = py(w); }
    /* só retângulo reto: peça do campo e dos bonecos nunca é */
    if (x[0] != x[2] || x[1] != x[3] || y[0] != y[1] || y[2] != y[3] || x[0] >= x[1]) return;
    if (t) {
        if (x[0] <= esq + 1 && x[1] >= dir - 1 && x[0] > esq - 8 && x[1] < dir + 8) gpu_ws_tag_background_prim(a - 4);
        return;
    }
    int p = x[0], q2 = x[1];
    pontas(&p, &q2);
    for (int i = 0; i < 4; i++) { int k = i & 1 ? q2 : p; if (k != x[i]) grava_x(v[i], k); }
}

static void linha(uint32_t a, uint32_t cor, uint32_t n) {
    int g = cor >> 28 & 1; uint32_t b = a + 8 + 4 * g;
    if (cor >> 27 & 1 || n < (uint32_t)(3 + g)) return;
    uint32_t p = le(a + 4), q = le(b);
    if (py(p) != py(q)) return;
    uint32_t e = a + 4, d = b;                      /* a linha pode vir da direita para a esquerda */
    if (px(p) > px(q)) { uint32_t t = p; p = q; q = t; e = b; d = a + 4; }
    int x = px(p), f = px(q);
    pontas(&x, &f);
    if (x != px(p)) grava_x(e, x);
    if (f != px(q)) grava_x(d, f);
}

static void retangulo(uint32_t a, uint32_t cor, uint32_t n) {
    if (cor >> 24 & 0x1C || n < 3) return;              /* só o liso de tamanho livre */
    uint32_t p = le(a + 4), t = le(a + 8);
    int x = px(p), w = t & 0x3FF, f = x + w, x2 = x, f2 = f;
    pontas(&x2, &f2);
    if (x2 == x && f2 == f) return;
    if (f2 - x2 > 1023) return;
    grava_x(a + 4, x2); grava_x(a + 8, f2 - x2);
}

/* Quantas palavras o comando ocupa; 0 = não sei, para de ler o pacote. */
static uint32_t tamanho(uint32_t a, uint32_t cor, uint32_t resta) {
    uint32_t o = cor >> 24;
    if (o >= 0x20 && o < 0x40) { uint32_t q = o & 8 ? 4 : 3; return 1 + q + (o & 4 ? q : 0) + (o & 16 ? q - 1 : 0); }
    if (o >= 0x40 && o < 0x60) {
        if (!(o & 8)) return o & 16 ? 4 : 3;
        for (uint32_t i = 3; i < resta; i++) if ((le(a + 4 * i) & 0xF000F000u) == 0x50005000u) return i + 1;
        return 0;
    }
    if (o >= 0x60 && o < 0x80) return 2 + (o >> 2 & 1) + !(o >> 3 & 3);
    if (o == 2) return 3;
    return o <= 1 || o >= 0xE0 ? 1 : 0;
}

/* Placar, relógio e barras de nome: coladas nos cantos da tela larga. O radar fica no meio. */
static int canto(int x, int y, int x2, int y2) {
    if (y >= -104 && y2 <= -88) return x >= -218 && x2 <= -118 ? -1 : x >= 114 && x2 <= 206 ? 1 : 0;
    if (y >= 68 && y2 <= 108) return x >= -242 && x2 <= -78 ? -1 : x >= 70 && x2 <= 240 ? 1 : 0;
    return 0;
}

static int com_placar, com_barra;       /* o placar e as barras de nome apareceram nas últimas listas */

/* O "1ºT" e o "Acréscimos" traduzidos são feitos de quadradinhos lisos, na memória extra: anda junto com o relógio. */
static void periodo(uint32_t a) {
    uint32_t p = le(a + 4), t = le(a + 8);
    int x = px(p), y = py(p);
    if (com_placar && x >= 110 && x + (int)(t & 0x3FF) <= 250 && y >= -104 && y + (int)(t >> 16 & 0x1FF) <= -88) psx_mod_anchor_hud_primitive(a - 4, 1);
}

static void placar(uint32_t a, uint32_t cor) {
    uint32_t p = le(a + 4), c = le(a + 8) >> 16, t = le(a + 12);
    int x = px(p), y = py(p), k;
    if ((cor >> 24 & 0xFC) != 0x64) return;
    if (c == 0x7C40 && t == 0x000A0060u) com_placar = 4;
    if ((c & 0xFFFF) == 0x7C4B && t == 0x00080088u) com_barra = 4;     /* a lista de cobradores usa as mesmas letras, sem a barra */
    if (c != 0x7C00 && (c & 0xFFF0) != 0x7C40 && (c & 0xFFF0) != 0x7E40 && !((c & 0xFE00) == 0x7E00 && t == 0x00080018u)) return;   /* 24 x 8: escudo, com a paleta da vaga */
    k = canto(x, y, x + (int)(t & 0x3FF), y + (int)(t >> 16 & 0x1FF));
    if (k && (y < 0 || com_barra)) psx_mod_anchor_hud_primitive(a - 4, k);
}

/* A chuva são azulejos de 128 que param na borda antiga: repete o da ponta para o lado de fora. */
static void chuva(uint32_t ot, uint32_t tag) {
    static uint32_t vez;
    uint32_t n = tag >> 24, no[6], a, x;
    if (!arena || (tag & 0xFFFFFF) >> 8 == (arena & 0xFFFFFF) >> 8 || n < 4 || n > 5) return;
    for (uint32_t i = 0; i < n; i++) no[i + 1] = le(ot + 4 + 4 * i);
    a = n - 3;                                      /* a figura fecha o pacote; antes dela só o modo de textura */
    if ((no[a] >> 24 & 0xFC) != 0x64 || no[a + 3] != 0x00800080u) return;
    x = no[a + 1] & 0xFFFF;
    if ((int16_t)x == esq) x -= 128; else if ((int16_t)x == dir - 128) x += 128; else return;
    no[a + 1] = (no[a + 1] & 0xFFFF0000u) | (x & 0xFFFF);
    no[0] = tag;
    a = arena + (vez++ & 7) * 32;
    if (psx_mod_write_gpu_draw_memory(a, no, 4 * (n + 1))) psx_mod_write_word(0x80000000u | (ot & 0x1FFFFC), (n << 24) | (a & 0xFFFFFF));
}

/* Memory Card e Replay: a chapa de metal é feita de azulejos de 64. O da borda esquerda se repete nos dois lados. */
static void metal(uint32_t ot, uint32_t tag) {
    static uint32_t vez;
    uint32_t no[10], prox = tag & 0xFFFFFF, a = arena & 0xFFFFFF, w;
    if (!arena || dir != 192 || tag >> 24 != 5 || (prox >= a && prox < a + ARENA)) return;
    for (uint32_t i = 0; i < 5; i++) no[i + 1] = le(ot + 4 + 4 * i);
    w = no[5] & 0xFFFF;
    if (no[1] != 0xE1000217u || no[2] >> 24 != 0x64 || no[4] != 0x7C0AC000u || px(no[3]) != esq || w < 64) return;
    no[0] = 9u << 24 | prox;
    memcpy(no + 6, no + 2, 16);
    no[7] = (no[7] & 0xFFFF0000u) | (uint16_t)dir;
    no[3] = (no[3] & 0xFFFF0000u) | (uint16_t)(esq - (int)w);
    a = arena + 256 + (vez++ % ((ARENA - 256) / 40)) * 40;
    if (psx_mod_write_gpu_draw_memory(a, no, sizeof no)) psx_mod_write_word(0x80000000u | (ot & 0x1FFFFC), 5u << 24 | (a & 0xFFFFFF));
}

static void ajusta(uint32_t ot) {
    if (!dir) return;
    desvio = 0;
    if (com_placar) com_placar--;
    if (com_barra) com_barra--;
    for (int i = 0; i < 20000; i++) {
        uint32_t t = le(ot), n = t >> 24, a = ot + 4;
        int do_jogo = !(ot & 0x800000u);
        while (n && (do_jogo || com_placar)) {
            uint32_t c = le(a), o = c >> 24, k = tamanho(a, c, n);
            if (!k || k > n) break;
            if (!do_jogo) { if (o >> 2 == 0x60 >> 2 && k == 3) periodo(a); }
            else if (o >= 0x20 && o < 0x40) poligono(a, c, k);
            else if (o >= 0x40 && o < 0x60) linha(a, c, k);
            else if (o >= 0x60 && o < 0x80) { retangulo(a, c, k); if (dir == 256) placar(a, c); }
            a += 4 * k; n -= k;
        }
        if ((t & 0xFFFFFF) == 0xFFFFFF) break;
        if (t >> 24 && do_jogo) { chuva(ot, t); metal(ot, t); }
        ot = t & 0xFFFFFF;
    }
}

/* Diário de teste: com WE_OT_LOG=arquivo, criar "arquivo.pede" grava as próximas listas. */
static void diario(uint32_t ot, uint32_t quem) {
    static const char *p; static int visto, n;
    char c[300];
    if (!visto) { visto = 1; p = getenv("WE_OT_LOG"); }
    if (!p) return;
    snprintf(c, sizeof c, "%s.pede", p);
    FILE *f = fopen(c, "r");
    if (!f && n <= 0) return;
    if (f) { fclose(f); remove(c); n = 6; }
    n--;
    f = fopen(p, "a"); if (!f) return;
    fprintf(f, "# lista %08X de %08X bordas %d %d %d %d largura %u\n", ot, quem, esq, dir, topo, base, psx_mod_display_width());
    for (int i = 0; i < 20000; i++) {
        uint32_t t = le(ot), k = t >> 24;
        if (k) {
            fprintf(f, "%06X", ot);
            for (uint32_t j = 0; j < k && j < 64; j++) fprintf(f, " %08X", le(ot + 4 + 4 * j));
            fputc('\n', f);
        }
        if ((t & 0xFFFFFF) == 0xFFFFFF) break;
        ot = t & 0xFFFFFF;
    }
    fclose(f);
}

/* Mais bonecos = mais pacotes, e a área deles tem fim (depois dela vem o estádio ou código do replay). Cada tipo de
 * cena tem dois começos, um por quadro; se o último quadro passou de 92%, por dois segundos vale o corte antigo. */
static const uint32_t PACOTES[8][2] = {
    {0x80153800u, 0x80162000u}, {0x8013B000u, 0x8014E800u}, {0x8011D400u, 0x8013DC00u}, {0x8012D400u, 0x80145C00u},
    {0x8011C000u, 0x8013F000u}, {0x8013DC00u, 0x80150000u}, {0x8013B000u, 0x8014BA00u}, {0x8013B000u, 0x80142B00u}};
static int apertado;

static void mede_pacotes(void) {
    const uint32_t *b = PACOTES[psx_mod_read_byte(0x1F8000ACu) & 7], fim = psx_mod_read_word(0x8007578Cu), cabe = b[1] - b[0];
    uint32_t usado = fim - (fim > b[1] ? b[1] : b[0]);
    if (apertado) apertado--;
    if (fim > b[0] && usado > cabe / 100 * 92) apertado = 60;
}

static int lista(struct CPUState *cpu) {
    if (!larga) return 0;
    diario(cpu->gpr[4], cpu->gpr[31]);
    ajusta(cpu->gpr[4]);
    mede_pacotes();
    return 0;
}

/* O jogo descarta placa de campo além da metade de uma largura (522 e altura 250, menos a folga da câmera)
 * que ele grava antes de montar o campo. Quem lê é quem recebe o valor já na medida da tela larga. */
static int campo(struct CPUState *cpu) {
    (void)cpu;
    if (larga) { uint32_t w = psx_mod_read_half(LARGURA_CAMPO); if (w && w <= 522) psx_mod_write_half(LARGURA_CAMPO, (uint16_t)((w * 4 + 2) / 3)); }
    return 0;
}

/* Quem aparece: a cada quadro o jogo projeta os 23 bonecos e esconde quem sai da tela antiga (x de -272 a 264).
 * Durante a partida há ainda um corte mais grosso, pela distância até o alvo da câmera, também na medida antiga.
 * Aqui o corte grosso fica desligado; quem o jogo escondeu mas cai na tela larga ganha a marca "nunca esconder"
 * e a conta roda de novo, para o jogo mesmo escolher o modelo (perto ou longe) e o nível de detalhe. */
int fds_fifa(void);
static int bonecos(struct CPUState *cpu) {
    uint32_t volta = 0, corte;
    if (!larga || apertado) return 0;
    corte = psx_mod_read_word(CORTE_DISTANCIA);
    psx_mod_write_word(CORTE_DISTANCIA, 0);
    func_override_call_original(cpu);
    for (uint32_t i = 1; i < 24; i++) {
        uint32_t j = JOGADORES + i * 0x38C;
        int x = (int16_t)psx_mod_read_half(j + 0x14), y = (int16_t)psx_mod_read_half(j + 0x16);
        if (!psx_mod_read_byte(j + 1) || psx_mod_read_byte(j) || psx_mod_read_byte(j + 0x338) != 1) continue;
        int z = (int)psx_mod_read_word(j + 0x19C), baixo = 104;     /* y é o do peito: com ele abaixo da borda, a cabeça ainda aparece */
        if (z > 0x200 && fds_fifa()) baixo += 520 * (int)psx_mod_read_word(0x800757F4u) / z;
        if (x < -BORDA_BONECO || x > BORDA_BONECO || y < -152 || y > baixo) continue;
        psx_mod_write_byte(j, 1); volta |= 1u << i;
    }
    if (volta) {
        func_override_call_original(cpu);
        for (uint32_t i = 1; i < 24; i++) if (volta >> i & 1) psx_mod_write_byte(JOGADORES + i * 0x38C, 0);
    }
    psx_mod_write_word(CORTE_DISTANCIA, corte);
    return 1;
}

/* DRAWENV: recorte {x, y, w, h} e origem {x, y}. Alvo que não tem a largura da tela é textura: não mexe. */
static int ambiente(struct CPUState *cpu) {
    uint32_t e = cpu->gpr[4], c = psx_mod_read_word(e), t = psx_mod_read_word(e + 4), o = psx_mod_read_word(e + 8);
    int w = px(t);
    dir = 0;
    if (!larga || w != (int)psx_mod_display_width()) return 0;
    esq = px(c) - px(o); dir = esq + w; topo = py(c) - py(o); base = topo + py(t);
    return 0;
}

/* ClearImage(área, r, g, b). Área que não é múltipla de 64 o jogo limpa com um retângulo comum, e o runtime
 * trata o que encosta na direita da tela como peça do placar: empurra 64 pontos e apaga o cabelo e as chuteiras,
 * que sobem para x = 512 uma única vez, na abertura. O preenchimento da GPU faz o mesmo sem passar por lá. */
static int limpa_area(struct CPUState *cpu) {
    uint32_t p = psx_mod_read_word(cpu->gpr[4]), t = psx_mod_read_word(cpu->gpr[4] + 4);
    int x = px(p), y = py(p), w = px(t), h = py(t);
    if (!larga || !((x | w) & 63) || (x | w) & 15 || x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > 1008 || y + h > 511) return 0;
    uint32_t cor = (cpu->gpr[5] & 0xFF) | (cpu->gpr[6] & 0xFF) << 8 | (cpu->gpr[7] & 0xFF) << 16;
    psx_mod_call_guest(cpu, DRAW_SYNC, cpu->gpr[31], 0, 0, 0, 0);
    gpu_write_gp0(0x02000000u | cor); gpu_write_gp0(p); gpu_write_gp0(t);
    cpu->gpr[2] = 0;
    return 1;
}

void larga_ativa(void) {
    char v[16]; const char *w = getenv("WE_TELA_LARGA");
    larga = w ? *w == '1' : psx_mod_current_option_value("tela", v, sizeof v) && !strcmp(v, "larga");
    dir = 0; arena = 0; apertado = 0;
    if (larga) {
        arena = psx_mod_alloc_gpu_dma_memory(ARENA, 256);
        psx_mod_set_fixed_display_aspect(16, 9);
        psx_mod_set_world_scene_predicate(sempre);
    }
    /* Vértice preciso também na conta que descarta faces: sem isso somem pedaços do cabelo e do corpo. */
    if (psx_mod_current_option_value("preciso", v, sizeof v) && !strcmp(v, "true")) {
        pgxp_mod_request(1, 1, 1);
        psx_pgxp_session_request_corrections(1, 1);
    }
}

/* O runtime só aceita ganchos registrados antes da ativação. */
PSX_MOD_CONSTRUCTOR(brasileirao_larga) {
    psx_mod_register_function_override(PLUGIN ":larga", DRAW_OTAG, lista, NULL, 0, 0);
    psx_mod_register_function_override(PLUGIN ":ambiente", PUT_DRAW_ENV, ambiente, NULL, 0, 0);
    psx_mod_register_function_override(PLUGIN ":limpa", CLEAR_IMAGE, limpa_area, NULL, 0, 0);
    psx_mod_register_function_override(PLUGIN ":campo1", 0x80014A20u, campo, NULL, 0, 0);
    psx_mod_register_function_override(PLUGIN ":campo2", 0x800155E8u, campo, NULL, 0, 0);
    psx_mod_register_function_override(PLUGIN ":campo3", 0x80015AB8u, campo, NULL, 0, 0);
    psx_mod_register_function_override(PLUGIN ":campo4", 0x8001733Cu, campo, NULL, 0, 0);
    psx_mod_register_function_override(PLUGIN ":bonecos", BONECOS, bonecos, NULL, 0, 0);
}
