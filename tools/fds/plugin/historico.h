/* Histórico de partida: cada lance e os números de cada jogador. historico.c grava, carreira.c mostra. docs/runtime/historico.md */
#ifndef FDS_HISTORICO_H
#define FDS_HISTORICO_H
#include <stdint.h>

enum { L_PASSE = 1, L_CHUTE, L_DRIBLE, L_FINTA, L_DESARME, L_CORTE, L_BLOQUEIO, L_DEFESA, L_FALTA, L_IMPEDIMENTO, L_GOL, NLANCE };
enum { CHUTE_FORA, CHUTE_NO_GOL, CHUTE_GOL, CHUTE_TRAVADO };
/* 14 bytes. Jogador = lugar no elenco (0 a 22), mais 128 no segundo time; 255 = ninguém.
 * O campo é sempre de quem fez o lance: ele ataca para x positivo. 260 = 1 metro; gol em x 13088.
 * res: passe, drible e finta 1 = deu certo; chute = CHUTE_...; falta 0 sem cartão, 1 amarelo, 2 vermelho, 3 segundo amarelo; gol 1 = contra.
 * para: quem recebeu ou cortou o passe, quem serviu o chute ou o gol, quem perdeu a bola, quem sofreu. extra: xG do chute, em centésimos. */
typedef struct { uint8_t tipo, de, para, res, min, extra; int16_t x, z, x2, z2; } Lance;

enum { N_MIN, N_GOLS, N_ASSIST, N_CHUTES, N_NOGOL, N_XG, N_PASSES, N_CERTOS, N_CHAVE, N_DRIBLES, N_DRIB_OK, N_FINT_T, N_FINTA_OK, N_DESARMES, N_CORTES, N_BLOQUEIOS, N_PERDAS, N_FALTAS, N_SOFRIDAS, N_IMPED, N_DEFESAS, N_SOFRIDOS, N_AMAR, N_VERM, N_NOTA, NNUM };
typedef struct { char nome[28]; int16_t jog; uint8_t pos, camisa; uint16_t n[NNUM]; } HJog;      /* nota em décimos, 0 = jogou pouco para ter nota */
typedef struct { int32_t ano, dia; int16_t casa, fora; uint8_t comp, lado; int8_t g[2], p[2]; int16_t nlance; HJog j[2][23]; } HPartida;     /* lado: onde jogou o time do usuário */

/* partida em andamento, ou a última */
int fds_lance(int tipo, int de, int para, int res, int extra);          /* de e para: 1 a 22, 0 = ninguém. Devolve o número do lance, ou -1 */
void fds_lance_fim(int lance, int res, int para);                       /* o passe ou o chute terminou aqui */
void fds_lance_serviu(int lance, int para);
const Lance *fds_hist_lances(int *n);
void fds_hist_numeros(int lado, int vaga, uint16_t n[NNUM]);
void fds_hist_fecha(int fim);                                            /* no apito: placar e cartões, antes de a memória da partida sumir */

/* arquivo: um por carreira com os números de todas as partidas, e um pequeno por partida com os lances */
typedef struct { HPartida *p; int n; char base[40]; } Historico;
void hist_abre(Historico *h, const char *base);
int hist_poe(Historico *h, const HPartida *p, const Lance *l, int grava);
int hist_grava(const Historico *h);
void hist_apaga(const char *base);
Lance *hist_lances(const Historico *h, int i, int *n);                  /* free() depois */
#endif
