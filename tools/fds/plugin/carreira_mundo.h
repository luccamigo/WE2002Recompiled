/* Carreira: o mundo (clubes, jogadores, competições, dinheiro) e as regras dele.
 *
 * Nada aqui conhece o jogo nem a tela: carreira.c desenha, joga a partida de verdade e guarda o arquivo.
 * Por isso dá para simular dezenas de temporadas fora do jogo (tools/fds/teste/carreira_teste.c).
 * Dinheiro sempre em milhares. Dias contam a partir do começo da temporada (dia 0 = uma segunda-feira). */
#ifndef FDS_CARREIRA_MUNDO_H
#define FDS_CARREIRA_MUNDO_H
#include <stdint.h>

enum { MAXC = 64, MAXJ = 3400, MAXK = 12, MAXG = 5000, MAXN = 160, MAXO = 24, NAT = 15, ESC = 23, MAXV = 16, MAXH = 60 };
enum { LIVRE = -1, FORA = -2 };         /* clube de quem está sem contrato / de quem parou */

/* ---- ajustes ---- chave do pacote, valor padrão. Os mesmos nomes e limites estão em career-types.ts */
#define CARREIRA_AJUSTES(A) \
    A(ano_inicial, 2026) A(elenco_minimo, 20) A(elenco_maximo, 38) \
    A(ingresso, 45) A(publico, 45) A(salarios, 100) A(receita, 100) A(caixa_inicial, 100) A(premios, 100) \
    A(crescimento, 100) A(queda, 100) A(auge_inicio, 26) A(auge_fim, 30) A(acaso_evolucao, 100) A(peso_minutos, 100) \
    A(juvenis, 4) A(idade_juvenil, 17) A(nivel_juvenil, 100) \
    A(idade_parada, 35) A(chance_parada, 35) \
    A(mercado, 100) A(preco_pedido, 120) A(contrato_maximo, 5) \
    A(moral_vitoria, 4) A(moral_derrota, 5) A(moral_reserva, 1) A(efeito_moral, 100) \
    A(confianca_inicial, 60) A(confianca_minima, 15) A(rigor_diretoria, 100) \
    A(lesoes, 100) A(amarelos_suspensao, 3) A(cansaco, 100) A(gols, 100) A(mando, 100) A(abandono, 0) A(partida_minutos, -1)
#define A(n, p) C_##n,
enum { CARREIRA_AJUSTES(A) NCFG };
#undef A

enum { LIGA, COPA, GRUPOS };
typedef struct {
    char id[24], nome[40], curto[16];
    int tipo, turnos, grupos, passam, pernas, final_unica, gol_fora, pv, pe, pd;
    int crit[5], ncrit;                 /* 0 vitórias, 1 saldo, 2 gols pró, 3 confronto direto, 4 menos derrotas */
    int sobe, sobe_para, desce, desce_para;
    int premio[24], npremio, cota;      /* por colocação; receita mensal a mais de quem está nela */
    int data[120], ndata;               /* dia de cada rodada, contado do começo da temporada */
    int16_t clube[MAXC]; int nclube;    /* quem começa nela */
    int melhores_de[4], melhores_n[4], nmelhores, todos;
    uint32_t cor;
} Comp;
typedef struct { int comp, tipo, valor, premio, punicao; char texto[80]; } Meta;       /* tipo: 0 colocação, 1 título, 2 não cair, 3 caixa positivo; valor 0 = pela força do elenco */
typedef struct { int quando, chance, uma_vez; char se[120], faz[160], noticia[140]; } Regra;
enum { R_VITORIA, R_EMPATE, R_DERROTA, R_JOGO, R_SEMANA, R_MES, R_TEMPORADA, R_TITULO, R_QUEDA, R_ACESSO, R_COMPRA, R_VENDA, R_LESAO, R_INICIO, NQUANDO };
typedef struct { char nome[24]; int8_t papel[10], x[10], y[10]; } Forma;
typedef struct {
    char id[32], moeda[8]; int v[NCFG];
    int inicio_dia, inicio_mes, duracao; int janela[4][2], njanela;
    Comp comp[MAXK]; int ncomp;
    Meta meta[16]; int nmeta;
    Regra regra[64]; int nregra;
    Forma forma[16]; int nforma;
    char variavel[MAXV][24], var_rotulo[MAXV][32]; int var_valor[MAXV], nvar;
    char (*nome)[16]; int nnome; char (*sobrenome)[20]; int nsobrenome;
} Config;

/* ---- estado ---- tudo com tamanho fixo: o arquivo salvo é esta estrutura */
typedef struct {
    char nome[28], curto[12], pais[16]; uint8_t ficha[12];
    uint8_t pos, nmes, ndia, numero; uint16_t nano;
    int16_t clube, formado; uint16_t nivel, pot;       /* nível em décimos: 10 a 990 */
    uint8_t at[NAT], moral, fisico, suspenso, amarelos, venda; int16_t lesao;
    int32_t salario; uint16_t fim;                     /* contrato até o fim desta temporada */
    uint16_t jogos, gols, cama, cver, nota, cjogos, cgols, titulos;    /* da temporada; c... = da carreira. nota em décimos somados */
    uint8_t gcomp[MAXK], vive, visto; uint16_t chegou;     /* temporada da última troca de clube */
} Jogador;
typedef struct {
    char id[24], nome[32], curto[12], sigla[6], escudo[40]; uint32_t cor1, cor2; int32_t vaga;
    int32_t saldo, receita, torcida, capacidade; uint8_t rep, moral, forma, posforma;     /* torcida em milhares de pessoas */
    int8_t papel[10], fx[10], fy[10]; uint8_t pos11[11];
    int16_t esc[ESC]; uint8_t tatica;                                   /* 0 = a formação do banco, 1.. = da lista */
    uint8_t ult[5]; int16_t divisao;
} Clube;
typedef struct { uint8_t comp, fase, rodada, grupo, perna, neutro, feito, wo; int16_t casa, fora, dia, chave; int8_t g[2], p[2]; } Jogo;
typedef struct { int16_t clube[MAXC]; uint8_t grupo[MAXC]; int32_t n, fase, acabou, campeao, vice, rodadas, grupos; int16_t vivos[MAXC]; int32_t nvivos; int16_t ordem[MAXC]; } EComp;
typedef struct { int32_t ano, dia; int16_t tipo; char txt[142]; } Noticia;
typedef struct { int16_t jog, clube; int32_t valor, ate; uint8_t vale; } Proposta;
typedef struct { int32_t ano; int16_t clube; int16_t campeao[MAXK]; int8_t pos[MAXK]; int16_t v, e, d, gp, gc, artilheiro_gols; char artilheiro[28]; } Temporada;
typedef struct { int32_t ano, dia; uint8_t comp, casa; int16_t rival; int8_t g[2], p[2]; } Partida;
typedef struct { char nome[28]; int16_t clube; uint16_t jogos, gols; int32_t ano; } Lenda;
typedef struct { int16_t comp; int32_t tipo, valor, premio, punicao; int8_t estado; char texto[80]; } MetaViva;
typedef struct { int32_t bilheteria, cotas, premio, vendas, salarios, compras, outros; } Contas;
typedef struct {
    char magica[8]; uint32_t tam, sorte; char projeto[32];
    int32_t nc, nj, ano, dia, base, usuario, pend, fim_temp, temporada, demitido;    /* base = dia 0 em dias corridos; pend = jogo do usuário hoje */
    int32_t confianca, seq_v, seq_sv; int32_t var[MAXV]; uint8_t regra_feita[64];
    Clube c[MAXC]; Jogador j[MAXJ];
    EComp ec[MAXK]; Jogo g[MAXG]; int32_t ng;
    Noticia nt[MAXN]; int32_t nn, lidas;
    Proposta prop[MAXO]; int16_t convite[4]; int32_t nconv;
    Temporada hist[MAXH]; int32_t nh; Partida part[400]; int32_t np; Lenda lenda[80]; int32_t nl;
    MetaViva meta[16]; int32_t nmeta; Contas mes, anoc;
    int32_t minha[ESC];                                                 /* quem o usuário quer em campo */
} Mundo;

extern Config cfg;
#define CV(n) cfg.v[C_##n]

typedef struct { int16_t clube, pos, pts, j, v, e, d, gp, gc; } Posicao;

int cm_regras(void);                                                    /* carreira_regras.c: lê cfg do pacote; 0 = o projeto não tem carreira */
void cm_padrao(void);                                                   /* zera cfg e põe os valores padrão */
int cm_novo(Mundo *m, const uint8_t *dados, uint32_t tam, int usuario, uint32_t semente);     /* 0 = arquivo inválido */
void cm_notas(const uint8_t *dados, uint32_t tam);     /* notas de carreira do cadastro; `dados` fica em uso */
int cm_clubes(const uint8_t *dados, uint32_t tam, Clube *c, int max);  /* só a lista, para a tela de escolha */
enum { PASSOU, TEM_JOGO, PARE, ACABOU_TEMPORADA };
int cm_dia(Mundo *m);                                                   /* vive um dia */
void cm_simula(Mundo *m, int g);                                        /* sorteia o placar deste jogo */
typedef struct { int g[2], p[2]; int16_t gol[24]; int8_t gol_lado[24], ngol; int16_t amar[12], verm[6], sai[12]; int8_t namar, nverm, nsai; int wo; } Sumula;
void cm_resultado(Mundo *m, int g, const Sumula *s);                    /* jogo jogado de verdade */
void cm_proxima(Mundo *m);                                              /* vira a temporada */
int cm_empatado(const Mundo *m, const Jogo *g, int casa, int fora);     /* com este placar o confronto fica empatado (soma e gol fora contam) */
int cm_mata(const Mundo *m, const Jogo *g);                             /* 0 = pode empatar, 1 = decide hoje, 2 = decide hoje na soma */
void cm_soma(const Mundo *m, const Jogo *g, int s[2]);                  /* placar somado até aqui, sem este jogo */

int cm_tabela(const Mundo *m, int comp, int grupo, Posicao *out);
int cm_idade(const Mundo *m, const Jogador *j);
int cm_valor(const Mundo *m, const Jogador *j);
int cm_salario(const Mundo *m, const Jogador *j);                       /* o que ele aceita ganhar hoje */
int cm_folha(const Mundo *m, int clube);
int cm_elenco(const Mundo *m, int clube, int16_t *out);                 /* por posição e nível */
int cm_pode(const Jogador *j);
int cm_forca(const Mundo *m, int clube);                                /* média dos titulares, 0..99 */
void cm_escala(Mundo *m, int clube, int auto_);                         /* preenche esc[]; auto_ 0 respeita a escolha do usuário */
int cm_encaixe(int pos, int quer);                                      /* quanto rende fora da posição, em % */
void cm_posicoes(const Clube *c, uint8_t p[11]);                        /* posição de cada um dos onze lugares da formação dele */
double cm_rende(const Jogador *j, int quer);                             /* nível de hoje nesse lugar, com cansaço e moral */
int cm_vende(const Mundo *m, int jog);                                  /* 0 = o clube ficaria sem ninguém para a posição */
int cm_janela(const Mundo *m, int dia);
int cm_proximo(const Mundo *m, int clube);                              /* próximo jogo deste clube, ou -1 */
void cm_data(const Mundo *m, int dia, int *d, int *mes, int *ano, int *semana);
const char *cm_fase(const Mundo *m, const Jogo *g, char *o, int cap);
void cm_noticia(Mundo *m, int tipo, const char *fmt, ...);
void cm_ficha(const Jogador *j, uint8_t out[12]);                       /* registro do jogo, com moral e número */

/* mercado: devolvem 1 se deu certo e sempre escrevem a resposta */
const char *cm_milhares(int v, char *o, int cap);                      /* "R$ 1,2 mi" */
int cm_quer(const Mundo *m, int jog, int *salario);                     /* 0 = não quer vir; salario = o mínimo que pede */
int cm_pedido(const Mundo *m, int jog);                                 /* quanto o clube quer */
int cm_compra(Mundo *m, int jog, int valor, int salario, int anos, char *resp, int cap);
int cm_renova(Mundo *m, int jog, int salario, int anos, char *resp, int cap);
int cm_dispensa(Mundo *m, int jog, char *resp, int cap);
int cm_multa(const Mundo *m, int jog);
int cm_responde(Mundo *m, int prop, int aceita, char *resp, int cap);
int cm_assume(Mundo *m, int convite, char *resp, int cap);              /* novo emprego */
int cm_conta(const Mundo *m, const char *expr);                         /* "saldo > 1000 & posicao <= 4" */
void cm_faz(Mundo *m, const char *acoes);                               /* "saldo + 500 ; moral_elenco - 5" */
#endif
