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
/* fôlego cheio do jogador, calculado no começo da partida; 0x800625E8 parece isso, mas é o fôlego da última parada */
#define fds_folego_max(t, vaga) r32(0x80063208u + (uint32_t)(t) * 0x1CC + (uint32_t)(vaga) * 20)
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
extern const FdsModulo fds_gameplay, fds_remendos, fds_imagens, fds_blocos, fds_rostos, fds_dribles, fds_cameras, fds_menus, fds_audio, fds_carreira, fds_estadios, fds_movimento, fds_clubes, fds_atributos, fds_efeitos, fds_frente, fds_comandos, fds_taticas, fds_nativo_mod, fds_faixa, fds_estatisticas, fds_historico, fds_motor_mod, fds_motor_ia_mod;
void fds_faixa_lista(uint32_t ot);     /* faixa.c: esconde as placas e o radar do jogo nesta lista de desenho */
int fds_faixa_ativa(void);
void fds_faixa_falta(int id, int cartao, int penalti);      /* aviso da falta: 0 = sem cartão, 1 = amarelo, 2 = vermelho, 3 = segundo amarelo */
void fds_faixa_desenha(void);

/* ---- animações (blocos.c) ---- 0 a 203 do jogo; 204 em diante, as novas do projeto */
uint32_t fds_anim(int id);              /* lista de quadros, ou 0 se não existe */
int fds_anim_quadros(int id);
int fds_bola_rola(void);
int fds_ficha_viva(uint32_t ficha);      /* a ficha tem um corpo montado */
void fds_corpo(uint32_t ficha);          /* refaz as peças da ficha com as do jogo e as de blocos.bin */
void fds_manda(int x, int y, int w, int h, const uint16_t *p);           /* imagens.c: escreve na memória de vídeo */
void fds_joga(int time_a, int time_b, int cpu);   /* do menu principal até a partida, sozinho */
int fds_pilotando(void);
int fds_piloto_no_controle(void);      /* o piloto está usando o controle 1 */
void fds_piloto_pede(int *a, int *b, int *cpu);        /* os times e o controle que o piloto quer */
void fds_piloto_para(void);
int fds_no_menu(void);                  /* no menu principal, com a lista aberta */
uint32_t fds_quadro(void);               /* quadros desde que o jogo abriu */
int fds_audio_volume(const char *grupo, int v);        /* audio.c: v < 0 só pergunta; -1 = grupo que não existe */
int fds_camera_atual(void);              /* cameras.c: 0 = a do jogo */
int fds_camera_quantas(void);
const char *fds_camera_nome(int n);
const char *fds_camera_id(int n);
void fds_camera_medidas(int *dist, int *altura, int *lente);
int fds_camera_giro(void);
int fds_camera_de_fora(void);              /* cameras.c: quanto a vista está girada, em 1/256 de volta */
int fds_dribla(CPUState *cpu, uint32_t ficha);   /* dribles.c: 1 = o passo deste jogador já foi feito */
int fds_fifa(void);                     /* comandos.c: os botões do projeto são os novos */
int fds_driblando(int id);
int fds_fino(int c, int volta);
void fds_cedo_volta(void);             /* depois do passo: desfaz a direção do botão adiantado */
int fds_cedo_vem(uint32_t p);          /* a bola está vindo para este jogador, ou solta para o time dele */
int fds_drible_pedido(int c);          /* dribles.c: há um gesto esperando a bola chegar */
int fds_pressa(uint32_t p, int c, int n);
float fds_pressa_fase(int id);          /* comandos.c: fração do próximo passo que o gesto apressado já andou */
int fds_camera_cru(int c);
void fds_passe_carrega(uint32_t ficha, int controle);  /* X segurado: guarda o passe até soltar; mexe nos botões, quem chama devolve */
int fds_passe_pct(uint32_t p);
void fds_orienta(uint32_t p);
int fds_passe_botao(int controle);      /* B_X ou B_TRI: o que está segurado, ou foi por último */
int fds_passe_forca(int controle, int *ficha);  /* 0 a 100 enquanto carrega */
int fds_comanda(CPUState *cpu, uint32_t ficha);  /* o mesmo de fds_dribla, para proteger, cercar e bote */
int fds_comando_segura(uint32_t ficha); /* 1 = a bola está protegida e ele não a toma */

/* ---- notas de 1 a 99 (atributos.c) ---- na ordem do pacote (attribute-types.ts) */
enum { N_VELOCIDADE, N_ACELERA, N_AGILIDADE, N_EQUILIBRIO, N_FORCA, N_IMPULSAO, N_RESISTENCIA, N_RECUPERA, N_MOBILIDADE, N_DURABILIDADE,
       N_DOMINIO, N_CONDUCAO, N_COND_VEL, N_DRIBLE, N_FINTA_CORPO, N_SOB_CONTATO, N_PROTECAO, N_PE_RUIM, N_AEREO, N_FINTAS,
       N_PASSE, N_PASSE_LONGO, N_ENFIADA, N_CRUZA, N_PASSE_1A, N_DOSAGEM, N_EFEITO,
       N_FINALIZA, N_CHUTE_LONGE, N_POTENCIA, N_FINALIZA_1A, N_VOLEIO, N_CABECEIO, N_FALTA, N_PENALTI,
       N_DESARME, N_CARRINHO, N_INTERCEPTA, N_BLOQUEIO, N_MARCACAO, N_CONTENCAO, N_DESARME_AR, N_DISCIPLINA,
       N_POS_OF, N_POS_DEF, N_MOVIMENTA, N_VISAO, N_ANTECIPA, N_DECISAO, N_COORDENA, N_ADAPTA,
       N_REACAO, N_COMPOSTURA, N_CONCENTRA, N_CONSISTENCIA, N_RESILIENCIA, N_LIDERANCA,
       N_REFLEXOS, N_GOL_POS, N_ALCANCE, N_ENCAIXE, N_REBOTE, N_GOL_CRUZA, N_UM_CONTRA_UM, N_GOL_MAOS, N_GOL_PES,
       N_POTENCIAL, N_APRENDE, N_PROFISSIONAL, N_RECUPERA_JOGO, N_TOTAL };
int fds_nota(uint32_t ficha, int nota);        /* 0 = as notas estão desligadas, ou não é nota dele */
double fds_nota_hoje(uint32_t ficha, int nota);        /* com a forma e a confiança do momento */
/* Atributo do jogo que vale outra nota durante um lance. Vários por vez, e um lance dentro do outro: cada um desfaz o seu. */
typedef struct { uint32_t a, era[2], m[2]; } FdsEmp;
void fds_nota_troca(FdsEmp *e, uint32_t ficha, int no_lugar_de, double nota);
void fds_nota_volta(FdsEmp *e);
const uint8_t *fds_notas_linha(int time, int i);        /* as do pacote para o i-ésimo do elenco, ou NULL */
int fds_nota_cansa(uint32_t ficha, int gasto); /* centésimos do fôlego que este passo gasta */
void fds_moral(uint32_t ficha, double quanto); /* mexe na confiança; a resiliência decide quanto */

/* ---- o que as notas mudam (efeitos.c) ---- */
void fds_efeito_lance(FdsEmp *e, uint32_t ficha, int acao);    /* antes do passo do jogador; desfazer com fds_nota_volta */
void fds_efeito_passo(CPUState *cpu, uint32_t ficha, int gasto);        /* depois dele */
void fds_efeito_toque(uint32_t ficha, int acao, int passe, int chute, int *direcao, int *forca);        /* a bola vai sair do pé */
void fds_efeito_pensa(FdsEmp *e, uint32_t ficha);              /* antes de a IA decidir */
void fds_efeito_posto(uint32_t ficha, int *x, int *z);         /* lugar na formação */
double fds_efeito_tranco(uint32_t ficha);      /* quantas vezes o desequilíbrio de sempre */
double fds_efeito_corpo(uint32_t ficha);       /* força na disputa de corpo; 0 = sem notas */
double fds_efeito_falta(uint32_t ficha);       /* quantas vezes a chance de falta de sempre */
int fds_efeito_cruzamento(void);        /* a bola no ar é de cruzamento */
void fds_efeito_conduz(uint32_t ficha, int acao, int *direcao, int *forca);
void fds_efeito_marca(uint32_t ficha);
int fds_efeito_atraso(uint32_t ficha);         /* 1 = o computador não decide neste quadro */
int fds_efeito_larga(CPUState *cpu);            /* sorteio do goleiro que pode largar a bola na mão */
int fds_efeito_interno(void);                  /* este toque foi pedido pelo próprio módulo */

int fds_ritmo(uint32_t ficha);          /* movimento.c: quantas vezes o passo deste jogador roda agora */
void fds_momentos(CPUState *cpu, uint32_t ficha, int animacao, int quadro);  /* depois do passo; o que era antes dele */
void fds_anim_toque(uint32_t p);         /* a bola saiu do pé dele, ou chegou nele, no quadro de agora */
void fds_acao(const char *a);           /* menus.c: "som 5 ; abrir placar" */
int fds_menus_controle(int c, uint32_t ficha);
void fds_menus_sons(CPUState *cpu);
void fds_menus_apito(int fim);          /* acabou um tempo (0) ou a partida (1) */
void fds_som(int n);                     /* som do jogo, na próxima leitura do controle */
void fds_aperta(int botao);             /* aperta um botão por alguns quadros (0 a 15, na ordem do controle do PS1) */
int fds_menus_espera(void);            /* a tela do apito espera os jogadores deixarem o campo */
void fds_menus_cena_acabou(void);
void fds_conta_toque(uint32_t ficha, int que);  /* estatisticas.c: 1 = passe, 2 = chute */
int fds_estatistica(const char *nome, size_t tam, int *v);
void fds_conta_bloqueio(int id);        /* efeitos.c avisa: o defensor travou o chute que está no ar */
int fds_minuto(void);                   /* minutos completos de jogo, com a prorrogação */
int fds_gol_contra(int lado, int n);    /* o gol n deste lado foi contra? */
void fds_hist_comeca(void);             /* historico.c: partida nova */
int fds_hist_linhas(int lado);          /* tabela "numeros_a" e "numeros_b": quem jogou */
int fds_hist_lugar(int lado, int linha);
void fds_hist_celula(int lado, int linha, int coluna, char *o, int cap);
void fds_segue(void);                   /* passa sozinho pelas telas do jogo até a bola rolar ou o menu principal */
int fds_seguindo(void);
int fds_nome_time(int t, char *o, int cap);     /* o do projeto ou o do jogo; devolve o tamanho */
int *fds_menus_variavel(const char *nome);      /* cria se faltar */
void fds_frente_escolha(const char *depois);    /* frente.c: escolha dos dois times; depois abre esta tela */
void fds_frente_elenco(int a, int b);   /* elenco e ficha dos jogadores; b = o outro time, ou -1 */
int fds_frente_ocupa(void);
int fds_frente_controle(uint16_t v, uint16_t novo, int porta);
int fds_menu_aberto(void);
int fds_menus_tem_antes(void);          /* há uma tela `quando = antes` */
int fds_menus_abre_fim(void);
int fds_menus_no_fim(void);            /* o último apito foi o do fim, e não o do intervalo */
void fds_frente_escala(void);           /* escalação e formação dos dois times */

/* ---- amistoso sem os menus do jogo (nativo.c) ---- */
int fds_nativo(void);                   /* o pacote tem menu principal e as telas aparecem */
int fds_nativo_menu(void);              /* o menu do jogo está parado e escondido, e o nosso no lugar dele */
int fds_nativo_nossa(void);             /* a partida saiu do nosso menu */
int fds_nativo_antes(void);             /* carregou e espera a tela `quando = antes` */
int fds_nativo_cobre(void);             /* 1 indo para a partida, 2 indo para o menu */
int fds_nativo_ocupa(void);
void fds_nativo_joga(int a, int b, int cpu, int antes);        /* cpu: 0 você em casa, 1 só o computador, 2 você fora, 3 um de cada lado, 4 os dois em casa */
int fds_nativo_original(int k);         /* abre a linha k da lista principal do jogo */
void fds_nativo_entra(void);
void fds_nativo_sai(void);
void fds_nativo_segue(int decisao);     /* fim: 1 jogar de novo, 2 menu */
int fds_nativo_pausa(CPUState *cpu);
int fds_escala(int lado, int pos);      /* quem do elenco está nesta posição da lista: 0 goleiro, 1 a 10 em campo, 11 em diante no banco */
const char *fds_elenco(int time, int i, int campo);    /* frente.c: 0 camisa, 1 posição, 2 nome do i-ésimo do elenco */
int fds_escala_papel(int lado, int pos);
void fds_escala_lugar(int lado, int pos, int *x, int *y);      /* x do gol para a frente, y de 0 a 104 */
int fds_escala_pedida(int lado, int pos);
int fds_escala_restam(int lado);
int fds_escala_fora(int lado, int pos);
int fds_escala_troca(int lado, int a, int b);
int fds_forma_pronta(int lado);
int fds_forma_papel(int n, int pos);
int fds_forma_quantas(void);
void fds_forma_usa(int lado, int n);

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
typedef struct { const char *sigla; uint32_t cor1, cor2; int forca, img;       /* cores 0xRRGGBBAA; img de tela_imagem ou -1 */
    const char *curto, *pais, *liga; int ata, mei, def, vaga; const FdsSec *sec; } FdsClube;        /* vaga = a principal; sec = [clube], NULL no time original */
const FdsClube *fds_clube(int vaga);    /* o que as telas mostram do time; nunca NULL */
void fds_audio_ouve(const char *tipo, const char *campos);
void fds_audio_no_jogo(CPUState *cpu);
void fds_no_jogo(CPUState *cpu);        /* uma vez por leitura de controle, com o jogo em ponto de chamar funções dele */

/* função do jogo trocada; w = 4 primeiras instruções, para nunca agir sobre outro código no mesmo lugar */
#define FDS_TROCA(rotulo, end, fn, ...) do { static const uint32_t w_[] = { __VA_ARGS__ }; \
    psx_mod_register_function_override(FDS ":" rotulo, end, fn, w_, 4, FO_CREDIT_SELF); } while (0)
#endif
