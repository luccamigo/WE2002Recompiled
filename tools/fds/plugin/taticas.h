/* taticas.c: a tática inicial e os oito atalhos de cada time em campo (t = 0 ou 1, k = 0 a 8) */
#ifndef FDS_TATICAS_H
#define FDS_TATICAS_H
#include <stdint.h>
#define TA_CASAS 0x80061E18u            /* formação em campo: 20 bytes por time, dez x e dez y */
#define TA_CAMPOS 7                     /* na ordem dos ajustes de gameplay.c, de mentalidade a pressão */
#define TA_GERAL (-999)                 /* segue o ajuste geral do projeto */
enum { TA_FICA = 1, TA_AREA, TA_ABRE, TA_BUSCA };       /* com a bola */
enum { TA_VOLTA = 1, TA_FRENTE, TA_PRESSIONA, TA_MARCA };       /* sem a bola */
typedef struct { const char *nome; int16_t min, max, passo; } FdsTaticaCampo;
typedef struct {
    char nome[28]; int16_t e[TA_CAMPOS];
    int8_t forma;                       /* formação pronta, ou -1 */
    uint8_t mexida;                     /* mudada na tela do jogo: fica guardada */
    uint8_t tem, d[2][20];              /* bit 0 e [0] sem a bola, bit 1 e [1] com ela: x, y de cada um dos dez */
    uint8_t ordem[2][10], marca[10];    /* [0] sem a bola, [1] com ela; marca = qual dos dez deles */
} FdsTatica;
typedef struct { int vale, time, qual; uint32_t quando; char texto[48]; } FdsTaticaAviso;     /* texto vazio = o nome do plano */
extern const FdsTaticaCampo fds_tatica_campo[TA_CAMPOS];
extern const uint8_t fds_tatica_seta[9];        /* 1 cima, 2 direita, 4 baixo, 8 esquerda */
FdsTatica *fds_tatica(int t, int k);
void fds_tatica_nomes(int vaga, char nome[9][28]);
int fds_tatica_ativa(int t);
void fds_tatica_atalho(int t, int setas);
void fds_tatica_poe(int t, int k, int avisa);
void fds_tatica_diz(int t, int k, const char *texto);  /* o mesmo aviso, com outro texto */
void fds_tatica_guarda(int t);
void fds_tatica_original(int t, int k); /* desfaz o que foi mudado no jogo */
void fds_tatica_solta(int t);
int fds_frente_aviso(void);             /* desenha o aviso da tática que entrou (taticas_tela.h) */
void fds_frente_taticas(void);
void fds_tatica_encaixa(int t, int forma, uint8_t *o);
int fds_tatica_prontas(void);
const char *fds_tatica_pronta(int i);
const FdsTaticaAviso *fds_tatica_aviso(void);
void fds_tatica_posto(int t, int i, int frente, double c, int *x, int *z);
int fds_tatica_ordem(uint32_t ficha, int com);
int fds_gameplay_geral(int i);           /* o ajuste do projeto, do campo i (gameplay.c) */
#endif
