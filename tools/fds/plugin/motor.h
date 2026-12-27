/* Motor tático: o plano de um time e as decisões que saem dele.
 *
 *   motor_plano.c   o que se configura: papéis, instruções, estilos, regras, texto e comparação
 *   motor_decide.c  o que se decide: fase do jogo, coordenação do time, objetivo de cada jogador, escolha com a bola
 *   motor_jogo.c    a ligação com o jogo: lê o campo, entrega destinos e jogadas, atalhos, arquivos, técnico da CPU
 *
 * Os dois primeiros não conhecem o jogo: recebem um MotorCampo e devolvem decisões, e por isso são testados fora dele
 * (tools/fds/teste/motor_teste.c). Medidas em metros, no referencial do time: X para o gol deles (-50 a 50), Y para a
 * direita (-32 a 32). Os jogadores vão de 0 (goleiro) a 10. */
#ifndef FDS_MOTOR_H
#define FDS_MOTOR_H
#include <stdint.h>
#include <stddef.h>

/* ---- plano ---- */
enum { MF_SAIDA, MF_PROGRIDE, MF_ATAQUE, MF_PERDEU, MF_DEFESA, MF_GANHOU, MF_N };
/* papel: 0 a 100, 50 = nem mais nem menos que o normal */
enum { MP_AVANCA, MP_INFILTRA, MP_ABRE, MP_APOIA, MP_ENTRELINHA, MP_ULTRAPASSA, MP_ARRISCA, MP_LONGO, MP_DRIBLA, MP_CHUTA, MP_CRUZA,
       MP_PRESSIONA, MP_COBRE, MP_MARCA, MP_RECOMPOE, MP_CACA, MP_N };
/* ordem de um jogador: 0 nada, 1 livre, 2 preferencial, 3 obrigatória; negativo = o contrário */
enum { MO_AVANCAR, MO_ABRIR, MO_INFILTRAR, MO_APROXIMAR, MO_PRESSIONAR, MO_COBRIR, MO_DRIBLAR, MO_CHUTAR, MO_ARRISCAR, MO_PERSEGUIR, MO_N };
enum { MC_AMPLITUDE, MC_COMPACTA, MC_LINHA, MC_PRESSAO, MC_RITMO, MC_VERTICAL, MC_RISCO, MC_CRIA, MC_PARTICIPA, MC_PROTEGE,
       MC_CURTA, MC_DIRETA, MC_CENTRO, MC_LADOS, MC_INVERTE, MC_PROFUNDA, MC_ENTRELINHAS, MC_CONDUZ,
       MC_MARCACAO, MC_TRANSFERE, MC_COBERTURA, MC_DOBRA, MC_PERSEGUE, MC_DISTANCIA, MC_AGRESSIVA, MC_ORIENTA,
       MC_QUANTOS, MC_TEMPO, MC_ARMADILHA, MC_FECHA,
       MC_APOS, MC_TDURA, MC_TQUANTOS, MC_N };
enum { MARCA_ZONA, MARCA_MISTA, MARCA_HOMEM };
enum { ARMA_NAO, ARMA_LADO, ARMA_CENTRO };
enum { GANHOU_CONTRA, GANHOU_ACELERA, GANHOU_CONSERVA, GANHOU_SOBRA, GANHOU_REORGANIZA };
enum { PERDEU_CONTRAPRESSIONA, PERDEU_RECOMPOE, PERDEU_PROTEGE, PERDEU_FECHA, PERDEU_RETARDA };
/* o que dispara a pressão */
enum { MG_RECUO = 1, MG_GOLEIRO = 2, MG_COSTAS = 4, MG_DOMINIO = 8, MG_ISOLADO = 16, MG_LATERAL = 32, MG_PERDA = 64 };
/* o que encerra a pressão (a duração sempre encerra) e a transição */
enum { ME_ESCAPOU = 1, ME_LINHAS = 2, ME_CANSOU = 4, ME_CAMPO = 8, ME_ARRUMOU = 16, ME_RECUOU = 32 };
enum { MI_LIVRE, MI_PREFERE, MI_OBRIGA };
typedef struct { const char *chave, *nome; uint8_t min, max, passo; const char *const *diz; } MotorCampoTxt;
extern const MotorCampoTxt motor_mc[MC_N], motor_mp[MP_N], motor_mo[MO_N];
extern const char *const motor_fase_nome[MF_N], *const motor_fase_chave[MF_N], *const motor_nivel_nome[3];
extern const char *const motor_gatilho_nome[7], *const motor_fim_nome[6];

/* tudo em bytes: o arquivo guardado é a própria estrutura */
typedef struct { char nome[28]; uint8_t v[MP_N]; } MotorPapel;
typedef struct {
    uint8_t x[10], y[10];               /* x 0 a 100 do nosso gol ao deles; y 0 (esquerda) a 104 (direita): com a bola no centro da fase */
    uint8_t papel[11];                  /* [0] = goleiro */
    uint8_t livre[10];                  /* 1 = aposicional */
    uint8_t grupo[10];                  /* grupos de rotação A a D, um bit cada; 0 = com qualquer aposicional */
    uint8_t troca[10][2];               /* com quem pode trocar, um bit por jogador de linha; 0 = segue os grupos */
    int8_t ordem[10][MO_N];
    uint8_t alvo[10];                   /* marca este adversário (0 a 10), ou 255 */
    uint8_t c[MC_N], nivel[MC_N];
    uint8_t zonas[2];                   /* onde pressiona: bit = terço do campo (0 = nosso) * 3 + faixa (0 = esquerda) */
    uint8_t gatilhos, fim, fim_t;       /* fim = da pressão; fim_t = da transição */
} MotorFase;
enum { MR_NADA, MR_PERDENDO, MR_GANHANDO, MR_EMPATE, MR_MINUTO, MR_MENOS, MR_MAIS, MR_FASE, MR_PRESSIONADO, MR_LINHA_ALTA, MR_RETRANCA, MR_CANSADO, MR_ANTES, MR_N };
enum { MA_NADA, MA_MENTALIDADE, MA_ESTILO, MA_PLANO, MA_COLETIVA, MA_N };
typedef struct { uint8_t c[2], v[2], acao, alvo; int8_t quanto; uint8_t prioridade; } MotorRegra;      /* as duas condições juntas */
#define MOTOR_REGRAS 8
#define MOTOR_VERSAO 0x324F544Du
enum { MM_SIMPLES, MM_AVANCADO };
typedef struct {
    uint8_t versao[4]; char nome[28];
    uint8_t modo, forma, estilo, mentalidade, pressao, liberdade, mexida, avancada;    /* forma 255 = as casas abaixo; mentalidade 0 a 4 */
    uint8_t casa[2][20];                /* de onde sai o desenho: [0] sem a bola, [1] com ela, como na escalação do jogo (x 0 a 48) */
    MotorFase f[MF_N]; MotorRegra r[MOTOR_REGRAS];
    uint8_t feito[(sizeof(MotorFase) * MF_N + 7) / 8];      /* o que foi mexido à mão, um bit por byte de f */
} MotorPlano;

/* o que um atalho faz: um plano inteiro, ou um ajuste por cima do plano que está em campo */
enum { MT_PLANO, MT_MENTAL, MT_PRESSAO, MT_POSICIONA, MT_RAPIDA, MT_TEMPORARIA, MT_N };
typedef struct { uint8_t tipo, a; int8_t b; uint8_t seg; } MotorAtalho;        /* a = liberdade ou instrução rápida; b = quanto; seg = de 5 em 5 segundos */
typedef struct { const char *nome; struct { uint8_t k; int8_t d; } m[4]; } MotorRapida;
#define MOTOR_RAPIDAS 10
extern const MotorRapida motor_rapidas[MOTOR_RAPIDAS];
extern const char *const motor_atalho_nome[MT_N];
int motor_atalho_ok(const MotorAtalho *a);
#define MOTOR_PAPEIS_PRONTOS 16
#define MOTOR_PAPEIS 40                 /* os prontos e 24 do usuário (nome vazio = vago) */
extern MotorPapel motor_papeis[MOTOR_PAPEIS];
void motor_papeis_prontos(void);
int motor_papel_ok(const MotorPapel *p);
int motor_formas(void);
const char *motor_forma_nome(int i);
const uint8_t *motor_forma_casas(int i);
void motor_forma_encaixa(const uint8_t *hoje, int forma, uint8_t *o);     /* cada um vai para a casa mais perto da de agora */
int motor_forma_de(const uint8_t *casa);        /* que formação pronta é esta, ou -1 */
int motor_estilos(void);
const char *motor_estilo_nome(int i);
extern const char *const motor_mental_nome[5], *const motor_liberdade_nome[3];
void motor_plano_novo(MotorPlano *p, const char *nome, int forma, const uint8_t *casas, int estilo, int mentalidade, int pressao, int liberdade);
void motor_plano_gera(MotorPlano *p);   /* das escolhas simples para a configuração completa, por cima de tudo */
void motor_plano_simples(MotorPlano *p, const MotorPlano *novo);        /* muda as escolhas simples sem perder o que foi mexido à mão */
void motor_plano_estilo(MotorPlano *p, int estilo, uint8_t c[MF_N][MC_N]);    /* as instruções coletivas de outro estilo */
void motor_fase_lugares(MotorFase *f, int fase, const uint8_t *casa);     /* os lugares desta fase, a partir de um desenho pronto */
int motor_plano_ok(const MotorPlano *p);        /* arquivo do disco: nada fora da faixa entra */
int motor_pode_trocar(const MotorFase *f, int i, int j);     /* 0 a 9 */
/* uma mudança em texto ("coletiva defesa linha 70"); 1 = aplicada, 0 = recusada com o motivo em erro */
int motor_plano_linha(MotorPlano *p, const char *linha, char *erro, size_t cap);
typedef void (*MotorDiz)(void *u, const char *linha);
int motor_plano_difere(const MotorPlano *a, const MotorPlano *b, MotorDiz diz, void *u);     /* devolve quantas diferenças */
/* uma linha aceita, em palavras: "Defesa: Altura da linha, de 50 para 70". nome(time, i): 0 = nosso, 1 = deles; i de 1 a 10 */
void motor_linha_diz(const MotorPlano *p, const char *linha, const char *(*nome)(int time, int i), char *o, size_t cap);
void motor_plano_texto(const MotorPlano *p, MotorDiz diz, void *u);     /* nas mesmas linhas que motor_plano_linha entende */
const char *motor_regra_texto(const MotorRegra *r, char *o, size_t cap);

/* ---- campo ---- */
enum { MN_VEL, MN_POSOF, MN_POSDEF, MN_MOVE, MN_VISAO, MN_DECIDE, MN_ANTECIPA, MN_COORDENA, MN_MARCA, MN_CONTEM, MN_INTERCEPTA, MN_PASSE, MN_LONGO,
       MN_ENFIA, MN_CRUZA, MN_DRIBLA, MN_CONDUZ, MN_FINALIZA, MN_LONGE, MN_CALMA, MN_N };
typedef struct {
    uint8_t ativo, humano, ocupado;     /* ocupado = caído, no meio de um lance: não recebe destino novo */
    float x, y, vx, vy, gas, n[MN_N];   /* x, y do campo (não do time); gas e notas de 0 a 1 */
} MotorJog;
typedef struct {
    MotorJog j[2][11]; float frente[2]; /* 1 ataca para +x, -1 para -x */
    float bx, by, bh, bvx, bvy; int dono_t, dono_i, ult_t, passe_i;      /* -1 = ninguém; passe_i = quem do ult_t espera o passe */
    float t; int viva, placar[2], minuto; float qualidade[2];           /* 0 a 1: só muda a qualidade da decisão */
} MotorCampo;

/* ---- decisões ---- */
enum { OB_NADA, OB_BOLA, OB_RECEBER, OB_REFERENCIA, OB_APOIAR, OB_ENTRELINHAS, OB_INFILTRAR, OB_ULTRAPASSAR, OB_ABRIR, OB_EQUILIBRAR, OB_TROCAR,
       OB_PRESSIONAR, OB_CONTER, OB_DOBRAR, OB_FECHAR, OB_MARCAR, OB_COBRIR, OB_RECOMPOR, OB_PROTEGER, OB_ATRAIR, OB_HUMANO, OB_N };
extern const char *const motor_ob_nome[OB_N];
enum { JB_NADA, JB_PASSE, JB_LONGO, JB_ENFIADA, JB_CRUZA, JB_CHUTE, JB_CONDUZ, JB_DRIBLA, JB_PROTEGE, JB_AFASTA, JB_N };
extern const char *const motor_jb_nome[JB_N];
typedef struct { float t; int8_t time, jog, ob, ob2, fase; float u, u2, x, y; const char *por; } MotorNota;    /* uma decisão, para inspecionar */
typedef struct { int tipo, alvo; float x, y, u, p; int segundo; float u2; const char *por; } MotorJogada;
typedef struct {
    float quadros, tempo, compacta, linhas, largura, desloca, pressa, venceu, roubadas, trocas, trocas_ruins, vaivem, decisoes, linhas_passe, zonas[9],
        fase[MF_N], ob[OB_N], jogada[JB_N], perto, corre, buraco, gas;
} MotorMedida;
typedef struct {
    int fase, antes; float fase_t, vem_t; int vem;     /* vem = fase candidata, à espera de se confirmar */
    float mistura;                      /* 0 a 1: quanto da fase nova já vale */
    float c[MC_N]; int plano, pede_plano, mentalidade; float regra_t; uint8_t regra_on[MOTOR_REGRAS]; float regra_ha[MOTOR_REGRAS];
    float ref[11][2], alvo[11][2], util[11], desde[11], pensa[11]; uint8_t ob[11], pronto, corre[11], ob_era[11];
    int8_t casa[11], marca[11], cobre[11], fecha[11]; float troca_t[11];
    float buraco[11];                   /* desde quando a casa está vazia */
    int pressiona; float press_t, press_fim, press_x, press_y; const char *press_por, *press_acabou; int press_n;
    int8_t corredor[11], infiltra[11]; float infiltra_t[11], coord_t; int ultrapassa;
    float linha_deles, linha_nossa, superior;
    int ult_tipo[4], ult_alvo[4], ult_n; float bola_t; int dono_antes;    /* para não repetir a mesma jogada */
    float veio_x, veio_y; int recuou;   /* de onde veio o último passe deles */
    MotorMedida m;
} MotorTime;
typedef struct { int8_t mental, pressao; uint8_t liberdade; struct { uint8_t qual; float ate; } r[4]; } MotorAjuste;    /* liberdade e qual: 0 = nada, n + 1; ate 0 = até o fim */
#define MOTOR_LOG 512
typedef struct {
    MotorTime t[2]; const MotorPlano *plano[2]; const MotorRegra *regras[2];      /* regras: as do plano inicial, mesmo com outro em campo; NULL = as do plano */
    MotorAjuste ajuste[2]; MotorFase fase_livre[2];     /* o que veio dos atalhos, por cima de qualquer plano */
    uint32_t semente; float agora; int posse; float posse_t; int posse_vem;
    int log_n; MotorNota log[MOTOR_LOG];
} Motor;
void motor_zera(Motor *m, uint32_t semente);
void motor_passo(Motor *m, const MotorCampo *c, float dt);
/* aplica um atalho que não é plano; diz o que ficou valendo. 1 = ligou ou mudou, 0 = desligou */
int motor_atalho(Motor *m, int t, const MotorAtalho *a, char *diz, size_t cap);
const MotorFase *motor_fase(Motor *m, int t, int f);       /* a fase do plano com a liberdade do atalho */
void motor_com_bola(Motor *m, const MotorCampo *c, int t, int i, MotorJogada *o);
void motor_fez(Motor *m, int t, const MotorJogada *o);           /* a jogada saiu mesmo */
float motor_passe_p(const MotorCampo *c, int t, float ax, float ay, float bx, float by, float nota, int alto);     /* chance de a bola chegar */
#endif
