/* Auxiliar técnico na tela de tática: pergunta à IA do usuário (assistente.h) e transforma a resposta em mudanças que ele
 * aprova ou recusa uma a uma. Cada mudança é uma linha de motor_plano_linha, testada numa cópia do plano antes de aparecer;
 * nada muda no time fora de motor_ia_aplica. docs/runtime/motor-tatico.md */
#ifndef FDS_MOTOR_IA_H
#define FDS_MOTOR_IA_H
#include <stdint.h>
enum { MIA_NADA, MIA_PENSA, MIA_PRONTA, MIA_FALHOU };
#define MIA_ITENS 14
#define MIA_PEDIDOS 6
typedef struct { uint8_t usa, sai, entra, vsai, ventra; char linha[120], texto[200], motivo[180]; } MiaItem;    /* entra > 0: é uma troca de jogador */
typedef struct { int estado, t, k, pedido, n, nprob, fora; char resumo[280], prob[3][180]; MiaItem i[MIA_ITENS]; } Mia;       /* fora = linhas que o jogo não aceitou */
extern const struct MiaPedido { const char *nome, *diz; } motor_ia_pedido[MIA_PEDIDOS];
const Mia *motor_ia(void);
int motor_ia_pede(int t, int k, int pedido);    /* 0 = a IA está ocupada com outra pergunta */
void motor_ia_recusa(void);                     /* e também cancela */
void motor_ia_liga(int i);                      /* tira ou põe uma mudança */
enum { MIA_PLANO = 1, MIA_REGRA = 2, MIA_TROCA = 4 };
int motor_ia_aplica(char *diz, int cap, int *oque);     /* devolve quantas entraram e, em oque, o que mudou (MIA_*); quem guarda o plano é a tela */
int motor_ia_mudou(void);                       /* 1 uma vez, a cada mudança de estado */
#endif
