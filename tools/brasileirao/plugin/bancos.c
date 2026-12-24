/* Dois bancos de times na mesma sessão: o do mod (overlays do pacote) e o original.
 *
 * O jogo lê tudo do disco por posição fixa (LBA). Na ativação, cada arquivo mexido pelo mod ganha
 * uma cópia original num trecho extra do disco virtual. Com o banco original ligado, a rotina que
 * converte LBA em minuto/segundo/quadro (0x8004381C) recebe a posição da cópia.
 * O que já foi carregado é trocado na hora: executável, SELECT.BIN e SELECT2.BIN na RAM, e as paletas
 * das bandeiras (DAT2D.BIN) na VRAM. Por isso a troca só vale no menu principal (botão triângulo).
 *
 * O banco atual não fica em variável do C: é lido da própria RAM do jogo (tabela de paletas das
 * bandeiras), por isso save state e rewind continuam certos.
 */
#include "mod_plugins.h"
#include "cpu_state.h"
#include "gpu.h"
#include "host_osd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PLUGIN "br.brasileirao.bancos"
#define CD_INT_TO_POS 0x8004381Cu
#define MAX_ARQ 160
#define BOTOES 0x8007583Cu              /* botões do controle 1, 1 = apertado */
#define TRIANGULO 0x10u
/* Menu principal ativo (SELECT2.BIN): o primeiro item usa a cor viva (num submenu ele fica apagado) e a
   lista aberta é a principal. Não depende do idioma: antes se olhava um ponteiro de texto na pilha. */
#define ITEM_MENU 0x801026A0u
#define COR_VIVA 0x80102678u
#define LISTA_MENU 0x800F1924u
#define LISTA_PRINCIPAL 0xCu
#define PALETAS_DAT2D 0x11024u          /* 256 cores por linha, vai para a VRAM em (0,498) */
#define PALETAS_FIM (PALETAS_DAT2D + 14 * 512)

typedef struct { uint32_t off, len; const uint8_t *orig; } Trecho;
typedef struct {
    char nome[25];
    uint32_t lba, setores, tam, copia;       /* copia = LBA dos dados originais (0 = só RAM) */
    uint32_t base;                      /* endereço na RAM, ou 0 */
    uint8_t *mod;                       /* bytes do mod */
    int vram;
    Trecho *tr; uint32_t ntr;
} Arquivo;

static uint8_t *banco;
static Arquivo arq[MAX_ARQ];
static uint32_t narq;
static uint32_t test_end; static uint8_t test_mod;   /* testemunha do banco atual */
static FILE *diario;

static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static int original_ligado(void) { return test_end && psx_mod_read_byte(test_end) != test_mod; }

/* Para o FDS: diz se os times originais estão ligados e põe em `b` o arquivo como o jogo o vê agora.
 * Depois da ativação, ler o arquivo pelo nome devolve sempre a cópia original. */
int brasileirao_arquivo(const char *nome, uint8_t *b, uint32_t tam) {
    const int orig = original_ligado();
    for (uint32_t i = 0; b && i < narq; i++) {
        if (strcmp(arq[i].nome, nome)) continue;
        memcpy(b, arq[i].mod, tam < arq[i].tam ? tam : arq[i].tam);
        if (!orig) return 0;
        for (uint32_t k = 0; k < arq[i].ntr; k++)
            if (arq[i].tr[k].off + arq[i].tr[k].len <= tam) memcpy(b + arq[i].tr[k].off, arq[i].tr[k].orig, arq[i].tr[k].len);
    }
    return orig;
}

static void limpa(void) {
    for (uint32_t i = 0; i < narq; i++) { free(arq[i].mod); free(arq[i].tr); }
    memset(arq, 0, sizeof arq); narq = 0; test_end = 0;
    free(banco); banco = NULL;
}

/* Arquivo: "WEBK", testemunha (endereço), n; depois n x { nome[24], base, ntr, ntr x { off, len, bytes } } */
static int carrega(const char *caminho) {
    FILE *f = fopen(caminho, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long tam = ftell(f); fseek(f, 0, SEEK_SET);
    banco = tam > 12 ? malloc((size_t)tam) : NULL;
    int ok = banco && fread(banco, 1, (size_t)tam, f) == (size_t)tam && !memcmp(banco, "WEBK", 4);
    fclose(f);
    if (!ok) return 0;
    const uint8_t *p = banco + 12, *fim = banco + tam;
    uint32_t testemunha = u32(banco + 4), n = u32(banco + 8);
    if (n > MAX_ARQ) return 0;
    for (uint32_t i = 0; i < n; i++) {
        if (fim - p < 32) return 0;
        Arquivo *a = &arq[narq++];
        char *nome = a->nome; memcpy(nome, p, 24);
        a->base = u32(p + 24); a->ntr = u32(p + 28); p += 32;
        uint32_t t = 0;
        if (!psx_mod_disc_file_extent(nome, &a->lba, &t) || !t) return 0;
        a->tam = t; a->setores = (t + 2047) / 2048;
        a->vram = !strcmp(nome, "BIN/DAT2D.BIN");
        a->mod = malloc(t); a->tr = calloc(a->ntr ? a->ntr : 1, sizeof *a->tr);
        uint8_t *orig = malloc(t);
        uint32_t lido = 0;
        ok = a->mod && a->tr && orig && psx_mod_read_disc_file(nome, a->mod, t, &lido);
        if (ok) memcpy(orig, a->mod, t);
        for (uint32_t k = 0; ok && k < a->ntr; k++) {
            ok = fim - p >= 8;
            if (!ok) break;
            Trecho *r = &a->tr[k];
            r->off = u32(p); r->len = u32(p + 4); r->orig = p + 8; p += 8;
            ok = r->len <= (uint32_t)(fim - p) && r->off <= t && r->len <= t - r->off;
            if (ok) { memcpy(orig + r->off, r->orig, r->len); p += r->len; }
        }
        if (ok && a->base && testemunha - a->base < t && a->mod[testemunha - a->base] != orig[testemunha - a->base]) {
            test_end = testemunha; test_mod = a->mod[testemunha - a->base];
        }
        /* O executável não muda de lugar: a BIOS o procura pelo diretório do disco. */
        if (ok && strncmp(nome, "SLPM", 4)) ok = psx_mod_replace_disc_file(nome, orig, t, &a->copia);
        free(orig);
        if (!ok) return 0;
    }
    return test_end != 0;
}

static void ativa(void) {
    char caminho[1024] = "";
    limpa();
    const char *d = getenv("WE_BANCOS_LOG");
    if (d && !diario) diario = fopen(d, "w");
    if (!psx_mod_current_resource_path("originais", caminho, sizeof caminho) || !carrega(caminho)) {
        fprintf(stderr, "brasileirao: banco original indisponivel (%s)\n", caminho);
        if (diario) { fprintf(diario, "indisponivel em %u: %s\n", narq, caminho); fflush(diario); }
        limpa();
    } else fprintf(stderr, "brasileirao: banco original pronto, %u arquivos\n", narq);
}

static int posicao(CPUState *cpu) {
    const uint32_t lba = cpu->gpr[4];
    if (diario) { fprintf(diario, "%u ra=%08x\n", lba, cpu->gpr[31]); fflush(diario); }
    if (original_ligado())
        for (uint32_t i = 0; i < narq; i++)
            if (arq[i].copia && lba - arq[i].lba < arq[i].setores) { cpu->gpr[4] = lba - arq[i].lba + arq[i].copia; break; }
    return 0;                           /* a rotina original termina a conta */
}

static uint32_t le(uint32_t a, int n) { uint32_t v = 0; while (n--) v = v << 8 | psx_mod_read_byte(a + n); return v; }

/* Um pixel de paleta por vez: são poucas dezenas de cores. */
static void paletas(const Arquivo *a, int para_original) {
    for (uint32_t k = 0; k < a->ntr; k++) {
        const Trecho *r = &a->tr[k];
        for (uint32_t o = r->off & ~1u; o < r->off + r->len; o += 2) {
            uint8_t c[2] = { a->mod[o], a->mod[o + 1] };
            if (o < PALETAS_DAT2D || o >= PALETAS_FIM) continue;
            for (int b = 0; para_original && b < 2; b++)
                if (o + b - r->off < r->len) c[b] = r->orig[o + b - r->off];
            const uint32_t p = (o - PALETAS_DAT2D) / 2;
            gpu_write_gp0(0xA0000000u);
            gpu_write_gp0((498 + p / 256) << 16 | p % 256);
            gpu_write_gp0(1u << 16 | 1u);
            gpu_write_gp0(c[0] | (uint32_t)c[1] << 8);
        }
    }
}

static void troca(void) {
    const int para_original = !original_ligado();
    for (uint32_t i = 0; i < narq; i++) {
        const Arquivo *a = &arq[i];
        if (a->vram) paletas(a, para_original);
        if (!a->base) continue;
        for (uint32_t k = 0; k < a->ntr; k++) {
            const uint8_t *s = para_original ? a->tr[k].orig : a->mod + a->tr[k].off;
            for (uint32_t b = 0; b < a->tr[k].len; b++) psx_mod_write_byte(a->base + a->tr[k].off + b, s[b]);
        }
    }
    if (diario) { fprintf(diario, "troca: %s\n", para_original ? "originais" : "mod"); fflush(diario); }
    host_osd_push(para_original ? "Times: originais" : "Times: Brasileirao", 2500);
}

int fds_menu_aberto(void);              /* menus.c: uma tela do projeto cobre o menu do jogo */
static void quadro(void) {
    static uint32_t antes;
    static int avisou, calmo;           /* o aviso espera 1 s de menu à vista: a tela do projeto abre logo depois dele */
    if (!narq || !psx_mod_game_started()) return;
    const uint32_t b = le(BOTOES, 2);
    if (le(ITEM_MENU, 4) == COR_VIVA && le(LISTA_MENU, 4) == LISTA_PRINCIPAL && !fds_menu_aberto()) {
        if (!avisou && ++calmo > 60) { avisou = 1; host_osd_push("Triangulo: trocar entre Brasileirao e times originais", 6000); }
        if (b & ~antes & TRIANGULO) troca();
    }
    antes = b;
}

/* O runtime aceita uma ativação por plugin; a tela de escolha (escolha.c) entra junto. */
void escolha_ativa(void);
void escolha_limpa(void);
void larga_ativa(void);
static void ativa_tudo(void) {
    ativa(); escolha_ativa(); larga_ativa();
}
static void limpa_tudo(void) { limpa(); escolha_limpa(); }

PSX_MOD_CONSTRUCTOR(brasileirao_bancos) {
    psx_mod_register_activation_plugin(PLUGIN, ativa_tudo);
    psx_mod_register_session_reset_plugin(PLUGIN, limpa_tudo);
    psx_mod_register_vblank_plugin(PLUGIN, quadro);
    psx_mod_register_function_override(PLUGIN, CD_INT_TO_POS, posicao, NULL, 0, 0);
}
