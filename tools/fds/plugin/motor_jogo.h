/* O que as telas, os atalhos e os outros módulos usam do motor tático (motor_jogo.c). t = 0 ou 1, k = 0 a 8 (0 = inicial) */
#ifndef FDS_MOTOR_JOGO_H
#define FDS_MOTOR_JOGO_H
#include "motor.h"
#define MOTOR_ATALHOS 9
#define MOTOR_COLECAO 12
int fds_motor_versao(void);             /* este jogo usa o motor novo */
int fds_motor_on(void);                 /* e ele está mandando agora, com a partida em campo */
const Motor *fds_motor(void);
int fds_motor_numero(int t, int i);     /* número em campo (1 a 22) do jogador i do motor */
int fds_motor_posto(uint32_t ficha, int *x, int *z);
void fds_motor_pensa(uint32_t ficha);
MotorPlano *fds_motor_plano(int t, int k);
int fds_motor_mexido(int t, int k);
void fds_motor_nomes(int vaga, char nome[9][28]);   /* dos atalhos de um clube, com ou sem partida */
extern int fds_motor_nomes_vez;         /* muda quando algum foi guardado */
void fds_motor_guarda(int t, int k);
void fds_motor_original(int t, int k);
void fds_motor_formacao(int t);
MotorPlano *fds_motor_colecao(int i);   /* nome vazio = vago */
int fds_motor_guarda_colecao(void);
int fds_motor_guarda_papeis(void);
void fds_motor_apaga_papel(int i);      /* e devolve o do gerador a quem o usava */
MotorAtalho *fds_motor_seta(int t, int k);      /* o que a seta k faz; mudou: fds_motor_guarda(t, -1) */
int fds_motor_atalho(int t, int k);     /* 0 = é um plano: quem põe em campo é taticas.c */
int fds_motor_modo(int novo);           /* qual das três telas de tática: 0 simples, 1 avançada, 2 auxiliar; -1 só lê */
void fds_motor_ajuda(int v);            /* muda fds_motor_companheiros e guarda */
int fds_motor_dificuldade(uint32_t p); /* ela vista por este jogador; -1 = a da partida */
extern int fds_motor_companheiros;      /* 0 a 100: ajuda da IA aos companheiros de quem joga */
#endif
