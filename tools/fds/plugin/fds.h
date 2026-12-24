/* Football Development Studio: base comum dos módulos que rodam dentro do jogo.
 *
 * O Studio grava um pacote (pasta "fds" ao lado do executável, ou FDS_PACOTE) com projeto.fds e os
 * arquivos que ele cita. O núcleo lê o pacote, avisa cada módulo quando ele muda e cuida dos eventos,
 * dos comandos e do modo de teste. Sem pacote, nada é alterado: o jogo roda igual ao original.
 *
 * Endereços: docs/runtime no repositório football-dev-studio. Cada um foi conferido no jogo rodando. */
#ifndef FDS_H
#define FDS_H
#include "mod_plugins.h"
#include "cpu_state.h"
#include "func_override.h"
#include <stdint.h>
#include <stdio.h>

#define FDS "br.fds.projeto"

/* ---- memória do jogo ---- */
#define ESTADO   0x800754E0u            /* bloco de estado da partida */
#define MODO     0x8007555Eu            /* 0 Amistoso, 1 Liga, 2 Copa, 3 Master League, 4 treino, 6 Pênaltis */
#define TIMES    0x80075564u            /* [2] número do time */
#define DURACAO  0x80075567u            /* 0..5: 5, 10, 15, 20, 25 e 30 minutos */
#define GOLS     0x80075702u            /* [2] total; por tempo em 0x80075704 + 4 * lado + tempo */
#define TEMPO    0x8007570Eu            /* 0 primeiro, 1 segundo, 2 e 3 prorrogação */
#define FASE     0x80075780u
#define SUBFASE  0x80075782u            /* 1 bola rolando, 6 falta, 7 gol... */
#define RELOGIO  0x8007591Cu            /* conta de cima para baixo até 0 */
#define POSSE    0x8007B8ACu            /* [2] 0 = este time tem a bola */
#define JOG      0x80075928u            /* 23 fichas: bola, 11 do lado A, 11 do lado B */
#define JOG_TAM  0x38Cu
#define DONO     0x1F8000AEu            /* número do jogador com a bola (0 = ninguém) */
#define QUADRO   0x1F800040u
#define PARADA   0x1F8000AFu            /* 1 = partida pausada */
#define ATRIB    0x8007DF60u            /* 12 bytes por jogador, 0x120 por time */

/* campos da ficha */
#define J_X 0x02
#define J_Y 0x04
#define J_Z 0x06
#define J_VY 0x0C
#define J_ANIM 0x320
#define J_ID 0x324
#define J_VAGA 0x326
#define J_ACAO 0x327
#define J_PASSO 0x328
#define J_QUADRO 0x329
#define J_TIME 0x32A
#define J_LADO 0x32B
#define J_FOLEGO 0x32C
#define J_VEL 0x330
#define J_ESPELHO 0x337
#define J_RUMO 0x33A
#define J_FRENTE 0x33D
#define J_CTRL 0x345                    /* 0..3 controle, 4 = computador */
#define J_SEGURA 0x36A
#define J_APERTA 0x36C

#define r8 psx_mod_read_byte
#define r16(a) ((int16_t)psx_mod_read_half(a))
#define r32(a) ((int32_t)psx_mod_read_word(a))
#define w8 psx_mod_write_byte
#define w16(a, v) psx_mod_write_half(a, (uint16_t)(v))
#define w32(a, v) psx_mod_write_word(a, (uint32_t)(v))
static inline uint32_t fds_jog(int id) { return JOG + (uint32_t)id * JOG_TAM; }

/* bits do controle na memória do jogo */
#define B_L2 1
#define B_R2 2
#define B_L1 4
#define B_R1 8
#define B_TRI 0x10
#define B_O 0x20
#define B_X 0x40
#define B_QUAD 0x80
#define B_SELECT 0x100
#define B_L3 0x200
#define B_R3 0x400
#define B_START 0x800
#define B_CIMA 0x1000
#define B_DIR 0x2000
#define B_BAIXO 0x4000
#define B_ESQ 0x8000

/* ---- pacote ---- */
typedef struct { char *chave, *valor; } FdsPar;
typedef struct { char *nome; FdsPar *par; int n; } FdsSec;
extern FdsSec *fds_sec; extern int fds_nsec;
extern int fds_ligado;                  /* há pacote válido */
const FdsSec *fds_acha(const char *nome, int i);               /* i-ésima seção com esse nome */
const char *fds_txt(const FdsSec *s, const char *chave, const char *padrao);
int fds_num(const FdsSec *s, const char *chave, int padrao);
int fds_lista(const char *txt, int *out, int max);             /* "1, 2, 3" */
FILE *fds_abre(const char *nome, const char *modo);            /* arquivo do pacote, nome em UTF-8 */
uint8_t *fds_le(const char *nome, uint32_t *tam);              /* arquivo inteiro; free() depois */

/* arquivos do jogador (carreira salva): pasta irmã do pacote, "<pacote>-carreiras" */
int fds_guardado_grava(const char *nome, const void *d, uint32_t n);     /* inteiro ou nada */
uint8_t *fds_guardado_le(const char *nome, uint32_t *n);
void fds_guardado_apaga(const char *nome);

/* ---- serviços ---- */
void fds_evento(const char *tipo, const char *fmt, ...);       /* fmt = campos JSON extras, ou NULL */
void fds_erro(const char *fmt, ...);
int fds_partida(void);                  /* o código da partida está na memória */
int fds_sorte(int n);                   /* 0..n-1, sem mexer no sorteio do jogo */
static inline int fds_pct(int v, int pct) { return pct == 100 ? v : (int)((int64_t)v * pct / 100); }

/* ---- módulos ---- */
typedef struct {
    const char *nome;
    void (*carrega)(void);              /* pacote novo ou alterado (também quando some) */
    void (*quadro)(void);               /* uma vez por quadro, com pacote ligado */
    void (*zera)(void);                 /* jogo reiniciado */
    int (*comando)(const char *arg, char *resp, int cap);      /* pedido do Studio; 0 = não é dele */
} FdsModulo;
extern const FdsModulo fds_gameplay, fds_remendos, fds_imagens, fds_blocos, fds_rostos, fds_dribles, fds_cameras, fds_menus, fds_audio, fds_carreira, fds_estadios, fds_movimento, fds_clubes;

/* ---- animações (blocos.c) ---- 0 a 203 do jogo; 204 em diante, as novas do projeto */
uint32_t fds_anim(int id);              /* lista de quadros, ou 0 se não existe */
int fds_anim_quadros(int id);
int fds_bola_rola(void);
int fds_ficha_viva(uint32_t ficha);      /* a ficha tem um corpo montado */
void fds_corpo(uint32_t ficha);          /* refaz as peças da ficha com as do jogo e as de blocos.bin */
void fds_manda(int x, int y, int w, int h, const uint16_t *p);           /* imagens.c: escreve na memória de vídeo */
void fds_joga(int time_a, int time_b, int cpu);   /* do menu principal até a partida, sozinho */
int fds_pilotando(void);
int fds_no_menu(void);                  /* no menu principal, com a lista aberta */
uint32_t fds_quadro(void);               /* quadros desde que o jogo abriu */
int fds_camera_giro(void);              /* cameras.c: quanto a vista está girada, em 1/256 de volta */
int fds_dribla(CPUState *cpu, uint32_t ficha);   /* dribles.c: 1 = o passo deste jogador já foi feito */

int fds_ritmo(uint32_t ficha);          /* movimento.c: quantas vezes o passo deste jogador roda agora */
void fds_momentos(CPUState *cpu, uint32_t ficha, int animacao, int quadro);  /* depois do passo; o que era antes dele */
void fds_acao(const char *a);           /* menus.c: "som 5 ; abrir placar" */
int fds_menus_controle(int c, uint32_t ficha);
void fds_menus_sons(CPUState *cpu);
void fds_menus_apito(int fim);          /* acabou um tempo (0) ou a partida (1) */
void fds_som(int n);                     /* som do jogo, na próxima leitura do controle */
void fds_aperta(int botao);             /* aperta um botão por alguns quadros (0 a 15, na ordem do controle do PS1) */
void fds_segue(void);                   /* passa sozinho pelas telas do jogo até a bola rolar ou o menu principal */
int fds_seguindo(void);
int fds_carreira_abre(void);
int fds_carreira_ocupa(void);           /* a tela é da carreira: menus.c não desenha */
int fds_carreira_controle(int c, uint16_t v, uint16_t novo, int livre);
int fds_carreira_convida(void);         /* menu principal com carreira no projeto */
void fds_carreira_convite(void);        /* desenha a etiqueta */
void fds_carreira_apito(int fim);
int fds_carreira_competicao(void);      /* competição da partida que a carreira abriu, ou -1 */
void fds_estadio_carrega(CPUState *cpu, int comeca);         /* imagens.c: o jogo vai ler um arquivo */
void fds_estadio_textura(int x, int y, int w, int h);        /* imagens.c: o jogo escreveu na memória de vídeo */
const char *fds_nome_estadio(int original);     /* estadios.c: o do projeto que vai no lugar deste, ou NULL */
const char *fds_nome_clube(int vaga);   /* clubes.c: nome no projeto, ou NULL */
typedef struct { const char *sigla; uint32_t cor1, cor2; int forca, img; } FdsClube;   /* cores 0xRRGGBBAA; img de tela_imagem ou -1 */
const FdsClube *fds_clube(int vaga);    /* o que as telas mostram do time; nunca NULL */
void fds_audio_ouve(const char *tipo, const char *campos);
void fds_audio_no_jogo(CPUState *cpu);
void fds_no_jogo(CPUState *cpu);        /* uma vez por leitura de controle, com o jogo em ponto de chamar funções dele */

/* função do jogo trocada; w = 4 primeiras instruções, para nunca agir sobre outro código no mesmo lugar */
#define FDS_TROCA(rotulo, end, fn, ...) do { static const uint32_t w_[] = { __VA_ARGS__ }; \
    psx_mod_register_function_override(FDS ":" rotulo, end, fn, w_, 4, FO_CREDIT_SELF); } while (0)
#endif
