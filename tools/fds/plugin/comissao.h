/* Comissão técnica da carreira: o auxiliar (antes e depois do jogo) e o olheiro (por conta própria e em missão).
 * comissao.c junta os números, pergunta à IA (assistente.h), confere a resposta e guarda; carreira.c desenha. docs/runtime/comissao.md */
#ifndef FDS_COMISSAO_H
#define FDS_COMISSAO_H
#include "carreira_mundo.h"
#include "historico.h"

enum { CR_ANTES = 1, CR_DEPOIS, CR_ELENCO, CR_MISSAO };
enum { LN_RESUMO, LN_RIVAL, LN_PLANO, LN_ESTILO, LN_MUDANCA, LN_BOM, LN_RUIM, LN_JOGADOR, LN_PROXIMO, LN_CARENCIA, NLN };
enum { COM_LINHAS = 14, COM_DEPOIS = 30, COM_PRAZO = 7 };
enum { PF_QUALQUER, PF_PRONTO, PF_PROMESSA, PF_BARATO, PF_LIVRE, NPF };
typedef struct { uint8_t tipo, pos; int16_t jog; char nome[28], txt[240]; } ComLinha;       /* pos: a posição da carência ou o número do atalho */
typedef struct {
    int32_t ano, dia, quando; int16_t jogo, tit[11]; int8_t forma;      /* quando = dia corrido; forma -1 = sem escalação sugerida */
    uint8_t tem, fonte, novo, n; ComLinha l[COM_LINHAS];                /* fonte: 0 só os números, 1 ChatGPT, 2 Claude */
} Relato;
typedef struct {
    uint32_t versao, tam;
    Relato antes, elenco, alvo, depois[COM_DEPOIS]; int32_t ndepois, falta_ano, falta_dia;
    struct { uint8_t pos, idade, perfil, preco, fora, pad[3]; int32_t volta; } missao;
    struct { uint8_t tem, tatica, pad[2]; int32_t minha[ESC]; } velha;  /* a escalação de antes da sugestão */
} Comissao;
typedef struct { int usa, meu, liga, opcoes, idade, acaba, fora, falta; } Setor;     /* níveis em décimos; falta = o quanto precisa de reforço */

extern Comissao com;
extern const int com_teto[6];                                            /* preço máximo da missão, em milhares; 0 = o que houver em caixa */
void com_abre(const char *base);                                         /* NULL = nada aberto; "" = carreira de ensaio, sem arquivo */
void com_apaga(const char *base);
void com_guarda(void);
int com_anda(Mundo *m, const Historico *h);                              /* a cada quadro; devolve CR_... quando um relato chega */
int com_pensando(void);                                                  /* CR_... do relato em andamento */
void com_jogou(int ano, int dia);
void com_refaz(Mundo *m, int tipo);
void com_para(void);                                                      /* larga a pergunta em andamento; ela volta depois */
void com_chama(void);                                                    /* desiste da missão */
void com_muda(const char *base);                                         /* a carreira de ensaio virou uma salva */
void com_troca(void);                                                    /* o usuário mudou de clube */
int com_manda(Mundo *m);                                                 /* começa a missão com o que está em com.missao */
void com_setores(const Mundo *m, Setor s[8]);
int com_situacao(const Setor *s);                                        /* 0 bom, 1 atenção, 2 fraco */
void com_usa(Mundo *m);
void com_volta(Mundo *m);
int com_vale(const Mundo *m, const ComLinha *l);                         /* o jogador da linha ainda é o mesmo */
int com_novos(void);
const char *com_seta(int atalho);                                        /* "cima e direita" */
const char *com_pergunta(void);                                          /* a última, para conferir */
#endif
