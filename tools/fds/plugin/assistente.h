/* Conversa com a IA do próprio usuário (ChatGPT pelo codex, Claude de reserva), sem travar o jogo. Uma pergunta por vez.
 * Só texto entra e só texto sai: os programas rodam escondidos, numa pasta vazia e sem ferramentas. docs/runtime/comissao.md */
#ifndef FDS_ASSISTENTE_H
#define FDS_ASSISTENTE_H
enum { IA_LIVRE, IA_PENSANDO, IA_PRONTA, IA_FALHOU };
int ia_pede(const char *pergunta);      /* 0 = já há uma em andamento */
int ia_estado(void);
int ia_fonte(void);                     /* quem respondeu: 1 ChatGPT, 2 Claude */
char *ia_resposta(void);                /* UTF-8, free() depois; volta para IA_LIVRE */
int ia_vez(void);                       /* muda a cada pergunta e a cada cancelamento: diz se a resposta que vem ainda é a sua */
void ia_cancela(void);
#endif
