/* Motor tático: o que se configura. Papéis, instruções, estilos prontos, o caminho das escolhas simples para a
 * configuração completa, e o plano em texto (a mesma forma para o técnico auxiliar, os testes e os comandos). */
#include "motor.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const D_MARCA[] = { "Por zona", "Mista", "Individual" }, *const D_SIM[] = { "N\xC3\xA3o", "Sim" }, *const D_ARMA[] = { "Nenhuma", "Na lateral", "No centro" },
    *const D_APOS[] = { "Primeira", "Segunda", "Terceira", "Quarta", "Quinta" };
const MotorCampoTxt motor_mc[MC_N] = {
    { "amplitude", "Largura", 0, 100, 10, NULL }, { "compactacao", "Compacta\xC3\xA7\xC3\xA3o", 0, 100, 10, NULL }, { "linha", "Altura da linha", 0, 100, 10, NULL },
    { "pressao", "Intensidade da press\xC3\xA3o", 0, 100, 10, NULL }, { "ritmo", "Ritmo", 0, 100, 10, NULL }, { "verticalidade", "Verticalidade", 0, 100, 10, NULL },
    { "risco", "Risco dos passes", 0, 100, 10, NULL }, { "liberdade", "Liberdade criativa", 0, 100, 10, NULL }, { "participacao", "Gente no ataque", 0, 100, 10, NULL },
    { "protecao", "Prote\xC3\xA7\xC3\xA3o da profundidade", 0, 100, 10, NULL },
    { "curta", "Sa\xC3\xAD" "da curta", 0, 100, 10, NULL }, { "direta", "Liga\xC3\xA7\xC3\xA3o direta", 0, 100, 10, NULL }, { "centro", "Pelo centro", 0, 100, 10, NULL },
    { "lados", "Pelos lados", 0, 100, 10, NULL }, { "inversoes", "Invers\xC3\xB5" "es de lado", 0, 100, 10, NULL }, { "profundidade", "Bola nas costas", 0, 100, 10, NULL },
    { "entrelinhas", "Entre as linhas", 0, 100, 10, NULL }, { "conducao", "Condu\xC3\xA7\xC3\xA3o e drible", 0, 100, 10, NULL },
    { "marcacao", "Marca\xC3\xA7\xC3\xA3o", 0, 2, 1, D_MARCA }, { "transfere", "Passa a marca\xC3\xA7\xC3\xA3o adiante", 0, 1, 1, D_SIM }, { "cobertura", "Cobertura", 0, 100, 10, NULL },
    { "dobra", "Dobra a marca\xC3\xA7\xC3\xA3o", 0, 100, 10, NULL }, { "perseguicao", "Persegue at\xC3\xA9 (m)", 4, 40, 2, NULL }, { "distancia", "Dist\xC3\xA2ncia do marcado (dm)", 8, 60, 2, NULL },
    { "agressividade", "Agressividade", 0, 100, 10, NULL }, { "orienta", "Empurra para fora", 0, 100, 10, NULL },
    { "quantos", "Quantos pressionam", 1, 6, 1, NULL }, { "tempo", "Pressiona por (s)", 2, 20, 1, NULL }, { "armadilha", "Armadilha", 0, 2, 1, D_ARMA },
    { "fecha", "Fecha linhas de passe", 0, 100, 10, NULL },
    { "apos", "Depois da troca de posse", 0, 4, 1, D_APOS }, { "duracao", "Transi\xC3\xA7\xC3\xA3o dura (s)", 2, 15, 1, NULL }, { "participantes", "Quantos participam", 1, 10, 1, NULL },
};
const MotorCampoTxt motor_mp[MP_N] = {
    { "avanca", "Avan\xC3\xA7" "a", 0, 100, 10, NULL }, { "infiltra", "Infiltra", 0, 100, 10, NULL }, { "abre", "Abre no lado", 0, 100, 10, NULL }, { "apoia", "D\xC3\xA1 apoio", 0, 100, 10, NULL },
    { "entrelinha", "Joga entre as linhas", 0, 100, 10, NULL }, { "ultrapassa", "Ultrapassa", 0, 100, 10, NULL }, { "arrisca", "Arrisca o passe", 0, 100, 10, NULL }, { "longo", "Passe longo", 0, 100, 10, NULL },
    { "dribla", "Dribla", 0, 100, 10, NULL }, { "chuta", "Chuta", 0, 100, 10, NULL }, { "cruza", "Cruza", 0, 100, 10, NULL },
    { "pressiona", "Pressiona", 0, 100, 10, NULL }, { "cobre", "Cobre os outros", 0, 100, 10, NULL }, { "marca", "Marca de perto", 0, 100, 10, NULL }, { "recompoe", "Volta para marcar", 0, 100, 10, NULL },
    { "caca", "Sai da posi\xC3\xA7\xC3\xA3o", 0, 100, 10, NULL },
};
const MotorCampoTxt motor_mo[MO_N] = {
    { "avancar", "Avan\xC3\xA7" "ar", 0, 3, 1, NULL }, { "abrir", "Abrir", 0, 3, 1, NULL }, { "infiltrar", "Infiltrar", 0, 3, 1, NULL }, { "aproximar", "Aproximar da bola", 0, 3, 1, NULL },
    { "pressionar", "Pressionar", 0, 3, 1, NULL }, { "cobrir", "Cobrir", 0, 3, 1, NULL }, { "driblar", "Driblar", 0, 3, 1, NULL }, { "chutar", "Chutar", 0, 3, 1, NULL },
    { "arriscar", "Arriscar o passe", 0, 3, 1, NULL }, { "perseguir", "Perseguir", 0, 3, 1, NULL },
};
const char *const motor_fase_nome[MF_N] = { "Sa\xC3\xAD" "da de bola", "Progress\xC3\xA3o", "\xC3\x9Altimo ter\xC3\xA7o", "Perdeu a bola", "Defesa organizada", "Ganhou a bola" };
const char *const motor_fase_chave[MF_N] = { "saida", "progressao", "ataque", "perdeu", "defesa", "ganhou" };
const char *const motor_nivel_nome[3] = { "Livre", "Preferencial", "Obrigat\xC3\xB3ria" };
const char *const motor_gatilho_nome[7] = { "Passe para tr\xC3\xA1s", "Bola no goleiro", "Recebe de costas", "Dom\xC3\xADnio ruim", "Sem apoio", "Perto da lateral", "Perda da bola" };
const char *const motor_fim_nome[6] = { "A bola escapou", "Passou das linhas", "O time cansou", "Mudou de campo", "O time se arrumou", "Bola para tr\xC3\xA1s" };
const char *const motor_mental_nome[5] = { "Muito defensiva", "Defensiva", "Equilibrada", "Ofensiva", "Muito ofensiva" };
const char *const motor_liberdade_nome[3] = { "Posicional", "H\xC3\xAD" "brido", "Aposicional" };
static const char *const mental_chave[5] = { "muito_defensiva", "defensiva", "equilibrada", "ofensiva", "muito_ofensiva" }, *const liberdade_chave[3] = { "posicional", "hibrido", "aposicional" };

const char *const motor_atalho_nome[MT_N] = { "Plano completo", "Mentalidade", "Press\xC3\xA3o", "Posicionamento", "Instru\xC3\xA7\xC3\xA3o r\xC3\xA1pida", "Instru\xC3\xA7\xC3\xA3o por um tempo" };
const MotorRapida motor_rapidas[MOTOR_RAPIDAS] = {
    { "Todos ao ataque", { { MC_PARTICIPA, 40 }, { MC_LINHA, 25 }, { MC_RISCO, 20 }, { MC_VERTICAL, 20 } } },
    { "Segurar a bola", { { MC_RITMO, -35 }, { MC_RISCO, -25 }, { MC_CURTA, 30 }, { MC_VERTICAL, -30 } } },
    { "Bola na frente", { { MC_DIRETA, 50 }, { MC_VERTICAL, 30 }, { MC_PROFUNDA, 30 }, { MC_CURTA, -30 } } },
    { "Fechar atr\xC3\xA1s", { { MC_LINHA, -30 }, { MC_COMPACTA, 25 }, { MC_PROTEGE, 30 }, { MC_PARTICIPA, -30 } } },
    { "Pressionar juntos", { { MC_PRESSAO, 35 }, { MC_QUANTOS, 2 }, { MC_LINHA, 15 }, { MC_TEMPO, 4 } } },
    { "Subir a linha", { { MC_LINHA, 30 }, { MC_COMPACTA, 15 }, { MC_PROTEGE, -15 }, { MC_N, 0 } } },
    { "Jogar pelos lados", { { MC_LADOS, 40 }, { MC_AMPLITUDE, 30 }, { MC_CENTRO, -30 }, { MC_INVERTE, 25 } } },
    { "Jogar pelo meio", { { MC_CENTRO, 40 }, { MC_ENTRELINHAS, 30 }, { MC_LADOS, -30 }, { MC_AMPLITUDE, -20 } } },
    { "Marcar homem a homem", { { MC_MARCACAO, 2 }, { MC_PERSEGUE, 10 }, { MC_TRANSFERE, -1 }, { MC_N, 0 } } },
    { "Acelerar o jogo", { { MC_RITMO, 35 }, { MC_VERTICAL, 25 }, { MC_CONDUZ, 10 }, { MC_N, 0 } } },
};
int motor_atalho_ok(const MotorAtalho *a) {
    if (a->tipo >= MT_N) return 0;
    if (a->tipo == MT_MENTAL) return a->b && a->b >= -2 && a->b <= 2;
    if (a->tipo == MT_PRESSAO) return a->b && a->b >= -60 && a->b <= 60;
    if (a->tipo == MT_POSICIONA) return a->a < 3;
    if (a->tipo == MT_RAPIDA) return a->a < MOTOR_RAPIDAS;
    if (a->tipo == MT_TEMPORARIA) return a->a < MOTOR_RAPIDAS && a->seg >= 2 && a->seg <= 60;
    return 1;
}

MotorPapel motor_papeis[MOTOR_PAPEIS];
/*                                      ava inf abr apo ent ult arr lon dri chu cru pre cob mar rec cac */
static const MotorPapel PAPEIS[MOTOR_PAPEIS_PRONTOS] = {
    { "Goleiro tradicional",          {  0,  0, 50, 10,  0,  0, 10, 60,  0,  0,  0,  0, 20,  0, 50, 10 } },
    { "Goleiro l\xC3\xAD" "bero",               { 60,  0, 50, 60,  0,  0, 40, 60,  0,  0,  0, 20, 80,  0, 50, 60 } },
    { "Zagueiro construtor",          { 45,  5, 50, 40,  5,  5, 60, 70, 20,  5, 10, 35, 60, 55, 70, 35 } },
    { "Zagueiro de cobertura",        { 25,  0, 50, 25,  0,  0, 20, 45,  5,  0,  5, 20, 90, 45, 80, 15 } },
    { "Lateral defensivo",            { 25,  5, 65, 40,  5, 20, 25, 40, 15, 10, 30, 45, 70, 65, 85, 35 } },
    { "Lateral ofensivo",             { 80, 30, 90, 50, 10, 90, 45, 45, 50, 25, 80, 50, 40, 50, 65, 45 } },
    { "Lateral invertido",            { 55, 15, 15, 75, 25, 25, 50, 50, 35, 25, 25, 50, 60, 50, 65, 45 } },
    { "Volante recuperador",          { 35, 10, 45, 50, 15,  5, 25, 30, 15, 20, 10, 85, 75, 70, 85, 75 } },
    { "Organizador recuado",          { 30,  5, 50, 90, 20,  5, 65, 80, 25, 25, 15, 35, 55, 40, 65, 25 } },
    { "Meia infiltrador",             { 75, 85, 45, 50, 55, 35, 50, 35, 50, 60, 35, 60, 35, 40, 60, 50 } },
    { "Ponta invertido",              { 75, 65, 40, 45, 55, 30, 55, 30, 85, 75, 35, 50, 25, 35, 50, 45 } },
    { "Atacante de profundidade",     { 90, 95, 50, 20, 25, 25, 35, 10, 55, 80, 20, 50, 10, 15, 20, 45 } },
    { "Falso nove",                   { 55, 35, 45, 85, 90, 15, 65, 35, 65, 65, 20, 50, 20, 20, 35, 45 } },
    { "Ponta aberto",                 { 75, 50, 95, 40, 25, 50, 45, 30, 80, 50, 90, 50, 30, 40, 55, 45 } },
    { "Centroavante de \xC3\xA1" "rea",   { 85, 55, 45, 45, 35, 10, 30, 15, 35, 90, 10, 40, 10, 15, 15, 25 } },
    { "Meia de liga\xC3\xA7\xC3\xA3o",              { 60, 45, 50, 75, 70, 25, 65, 50, 55, 55, 40, 50, 40, 40, 55, 45 } },
};
void motor_papeis_prontos(void) { memset(motor_papeis, 0, sizeof motor_papeis); memcpy(motor_papeis, PAPEIS, sizeof PAPEIS); }
int motor_papel_ok(const MotorPapel *p) {
    if (!memchr(p->nome, 0, sizeof p->nome)) return 0;
    for (const unsigned char *c = (const unsigned char *)p->nome; *c; c++) if (*c < 32) return 0;
    for (int i = 0; i < MP_N; i++) if (p->v[i] > 100) return 0;
    return 1;
}

/* ---- desenhos prontos ---- dez casas x, y da escalação do jogo */
static const struct { const char *nome; uint8_t d[20]; } FORMAS[] = {
    { "4-4-2", { 10,38, 10,66, 14,18, 14,86, 21,42, 21,62, 28,20, 28,84, 42,42, 42,62 } },
    { "4-3-3", { 10,38, 10,66, 14,18, 14,86, 20,52, 30,38, 30,66, 39,20, 39,84, 43,52 } },
    { "4-2-3-1", { 10,38, 10,66, 14,18, 14,86, 21,42, 21,62, 32,20, 32,84, 32,52, 43,52 } },
    { "3-5-2", { 10,34, 10,52, 10,70, 21,42, 21,62, 26,14, 26,90, 32,52, 42,42, 42,62 } },
    { "5-3-2", { 10,34, 10,52, 10,70, 14,14, 14,90, 21,42, 21,62, 30,52, 42,42, 42,62 } },
    { "4-2-4", { 10,38, 10,66, 14,18, 14,86, 22,42, 22,62, 39,18, 39,86, 42,42, 42,62 } },
    { "5-4-1", { 10,34, 10,52, 10,70, 14,14, 14,90, 21,42, 21,62, 28,20, 28,84, 42,52 } },
    { "4-1-4-1", { 10,38, 10,66, 14,18, 14,86, 19,52, 28,40, 28,64, 30,18, 30,86, 43,52 } },
    { "3-4-3", { 10,34, 10,52, 10,70, 21,42, 21,62, 25,14, 25,90, 39,24, 39,80, 43,52 } },
    { "4-3-1-2", { 10,38, 10,66, 14,18, 14,86, 20,52, 24,34, 24,70, 32,52, 42,42, 42,62 } },
};
#define NFORMAS ((int)(sizeof FORMAS / sizeof *FORMAS))
int motor_formas(void) { return NFORMAS; }
const char *motor_forma_nome(int i) { return i >= 0 && i < NFORMAS ? FORMAS[i].nome : NULL; }
const uint8_t *motor_forma_casas(int i) { return i >= 0 && i < NFORMAS ? FORMAS[i].d : NULL; }
void motor_forma_encaixa(const uint8_t *hoje, int forma, uint8_t *o) {     /* cada um vai para a casa da formação mais perto da de agora */
    const uint8_t *f = motor_forma_casas(forma); int c[10];
    if (!f) { memcpy(o, hoje, 20); return; }
    for (int i = 0; i < 10; i++) c[i] = i;
#define D2(a, b) (((a) - (b)) * ((a) - (b)))
#define CUSTO(i, j) (D2(hoje[(i) * 2], f[(j) * 2]) * 4 + D2(hoje[(i) * 2 + 1], f[(j) * 2 + 1]))
    for (int mudou = 1, voltas = 0; mudou && voltas < 40; voltas++) { mudou = 0;
        for (int i = 0; i < 10; i++) for (int j = i + 1; j < 10; j++) if (CUSTO(i, c[j]) + CUSTO(j, c[i]) < CUSTO(i, c[i]) + CUSTO(j, c[j])) { const int x = c[i]; c[i] = c[j]; c[j] = x; mudou = 1; } }
    for (int i = 0; i < 10; i++) { o[i * 2] = f[c[i] * 2]; o[i * 2 + 1] = f[c[i] * 2 + 1]; }
}
int motor_forma_de(const uint8_t *casa) {    /* que formação pronta é esta, ou -1 */
    for (int n = 0; n < motor_formas(); n++) {
        const uint8_t *f = motor_forma_casas(n); unsigned usado = 0; int certo = 0;
        for (int i = 0; i < 10; i++) for (int j = 0; j < 10; j++) if (!(usado >> j & 1) && casa[i * 2] == f[j * 2] && casa[i * 2 + 1] == f[j * 2 + 1]) { usado |= 1u << j; certo++; break; }
        if (certo == 10) return n;
    }
    return -1;
}


/* ---- estilos ---- o que muda do equilibrado; "fases": bits das seis fases */
#define TODAS 63
#define COM (1 << MF_SAIDA | 1 << MF_PROGRIDE | 1 << MF_ATAQUE)
#define SEM (1 << MF_DEFESA | 1 << MF_PERDEU)
#define P(f) (1 << MF_##f)
typedef struct { uint8_t fases, k; int8_t v; } Mexe;        /* v = novo valor */
static const Mexe POSSE[] = { { COM, MC_RITMO, 35 }, { COM, MC_VERTICAL, 25 }, { COM, MC_RISCO, 30 }, { COM, MC_CURTA, 90 }, { COM, MC_DIRETA, 10 }, { COM, MC_ENTRELINHAS, 65 }, { COM, MC_COMPACTA, 65 }, { COM, MC_AMPLITUDE, 70 },
    { P(ATAQUE), MC_CRIA, 65 }, { SEM, MC_LINHA, 65 }, { P(PERDEU), MC_APOS, PERDEU_CONTRAPRESSIONA }, { P(PERDEU), MC_TDURA, 5 }, { P(PERDEU), MC_QUANTOS, 4 }, { P(GANHOU), MC_APOS, GANHOU_CONSERVA }, { P(GANHOU), MC_VERTICAL, 30 }, { P(DEFESA), MC_PRESSAO, 60 }, { 0 } };
static const Mexe CONTRA[] = { { SEM, MC_LINHA, 30 }, { SEM, MC_COMPACTA, 75 }, { P(DEFESA), MC_PRESSAO, 30 }, { SEM, MC_PROTEGE, 75 }, { P(PERDEU), MC_APOS, PERDEU_RECOMPOE }, { P(GANHOU), MC_APOS, GANHOU_CONTRA }, { P(GANHOU), MC_TDURA, 9 }, { P(GANHOU), MC_TQUANTOS, 5 },
    { COM | P(GANHOU), MC_VERTICAL, 80 }, { COM | P(GANHOU), MC_RITMO, 80 }, { COM | P(GANHOU), MC_PROFUNDA, 85 }, { COM, MC_DIRETA, 55 }, { COM, MC_PARTICIPA, 40 }, { COM | P(GANHOU), MC_RISCO, 60 }, { 0 } };
static const Mexe ALTA[] = { { TODAS, MC_LINHA, 75 }, { SEM, MC_PRESSAO, 85 }, { SEM, MC_QUANTOS, 4 }, { SEM, MC_TEMPO, 9 }, { SEM, MC_ARMADILHA, ARMA_LADO }, { SEM, MC_AGRESSIVA, 70 }, { SEM, MC_FECHA, 75 }, { SEM, MC_COMPACTA, 75 }, { P(PERDEU), MC_APOS, PERDEU_CONTRAPRESSIONA },
    { P(PERDEU), MC_TDURA, 7 }, { P(GANHOU), MC_APOS, GANHOU_ACELERA }, { COM, MC_RITMO, 65 }, { COM, MC_VERTICAL, 60 }, { 0 } };
static const Mexe DIRETO[] = { { COM | P(GANHOU), MC_DIRETA, 90 }, { COM, MC_CURTA, 15 }, { COM | P(GANHOU), MC_VERTICAL, 85 }, { COM, MC_RISCO, 70 }, { COM, MC_PROFUNDA, 75 }, { COM, MC_RITMO, 70 }, { P(DEFESA), MC_LINHA, 40 }, { P(GANHOU), MC_APOS, GANHOU_ACELERA }, { 0 } };
static const Mexe LADOS[] = { { COM, MC_AMPLITUDE, 90 }, { COM, MC_LADOS, 90 }, { COM, MC_CENTRO, 25 }, { COM, MC_INVERTE, 70 }, { P(DEFESA), MC_ORIENTA, 30 }, { COM, MC_CONDUZ, 60 }, { 0 } };
static const Mexe BAIXO[] = { { SEM, MC_LINHA, 15 }, { SEM, MC_COMPACTA, 90 }, { SEM, MC_AMPLITUDE, 30 }, { P(DEFESA), MC_PRESSAO, 10 }, { SEM, MC_PROTEGE, 95 }, { SEM, MC_COBERTURA, 80 }, { COM, MC_PARTICIPA, 25 }, { P(PERDEU), MC_APOS, PERDEU_PROTEGE },
    { P(GANHOU), MC_APOS, GANHOU_SOBRA }, { P(GANHOU), MC_DIRETA, 60 }, { SEM, MC_PERSEGUE, 10 }, { COM, MC_LINHA, 35 }, { 0 } };
static const Mexe VERTICAL[] = { { COM | P(GANHOU), MC_VERTICAL, 75 }, { COM | P(GANHOU), MC_RITMO, 75 }, { COM, MC_ENTRELINHAS, 80 }, { COM, MC_CENTRO, 70 }, { COM, MC_PROFUNDA, 70 }, { COM, MC_PARTICIPA, 65 }, { COM, MC_CURTA, 55 }, { SEM, MC_LINHA, 60 }, { SEM, MC_PRESSAO, 65 }, { P(PERDEU), MC_APOS, PERDEU_CONTRAPRESSIONA }, { 0 } };
static const struct { const char *chave, *nome; const Mexe *m; } ESTILOS[] = {
    { "equilibrado", "Equilibrado", NULL }, { "posse", "Posse de bola", POSSE }, { "contra_ataque", "Contra-ataque", CONTRA }, { "pressao_alta", "Press\xC3\xA3o alta", ALTA },
    { "direto", "Jogo direto", DIRETO }, { "pelos_lados", "Pelos lados", LADOS }, { "bloco_baixo", "Bloco baixo", BAIXO }, { "vertical", "Vertical pelo meio", VERTICAL },
};
#define NESTILOS ((int)(sizeof ESTILOS / sizeof *ESTILOS))
int motor_estilos(void) { return NESTILOS; }
const char *motor_estilo_nome(int i) { return i >= 0 && i < NESTILOS ? ESTILOS[i].nome : NULL; }

static int cabe(int x, int a, int b) { return x < a ? a : x > b ? b : x; }
static uint8_t faixa(int k, int v) { return (uint8_t)cabe(v, motor_mc[k].min, motor_mc[k].max); }
static void coletivas(uint8_t c[MF_N][MC_N], int estilo, int mental, int pressao) {
    static const uint8_t N[MC_N] = { 50,50,50,50,50,50,50,50,50,50, 60,35,50,50,40,50,50,50, MARCA_MISTA,1,60,50,16,24,50,60, 2,6,ARMA_NAO,50, 1,5,6 };
    const int m = mental - 2;
    for (int f = 0; f < MF_N; f++) memcpy(c[f], N, MC_N);
    c[MF_SAIDA][MC_RISCO] = 30; c[MF_SAIDA][MC_AMPLITUDE] = 65; c[MF_ATAQUE][MC_RISCO] = 60; c[MF_ATAQUE][MC_CRIA] = 60; c[MF_ATAQUE][MC_AMPLITUDE] = 65; c[MF_DEFESA][MC_AMPLITUDE] = 35; c[MF_PERDEU][MC_AMPLITUDE] = 35;
    c[MF_PERDEU][MC_APOS] = PERDEU_RECOMPOE; c[MF_PERDEU][MC_PRESSAO] = 60; c[MF_PERDEU][MC_QUANTOS] = 3; c[MF_GANHOU][MC_APOS] = GANHOU_SOBRA; c[MF_GANHOU][MC_VERTICAL] = 60; c[MF_GANHOU][MC_RITMO] = 60;
    if (estilo > 0 && estilo < NESTILOS) for (const Mexe *x = ESTILOS[estilo].m; x->fases; x++) for (int f = 0; f < MF_N; f++) if (x->fases >> f & 1) c[f][x->k] = faixa(x->k, x->v);
    for (int f = 0; f < MF_N; f++) {
        const int d = pressao - 50;
#define SOMA(k, v) c[f][k] = faixa(k, c[f][k] + (v))
        SOMA(MC_LINHA, m * 8); SOMA(MC_PARTICIPA, m * 14); SOMA(MC_RISCO, m * 6); SOMA(MC_VERTICAL, m * 5); SOMA(MC_PROTEGE, m * -8);
        SOMA(MC_PRESSAO, d); if (f == MF_DEFESA || f == MF_PERDEU) { SOMA(MC_QUANTOS, d / 25); SOMA(MC_LINHA, d / 5); SOMA(MC_AGRESSIVA, d / 3); }
#undef SOMA
    }
}
void motor_plano_estilo(MotorPlano *p, int estilo, uint8_t c[MF_N][MC_N]) { coletivas(c, estilo, p->mentalidade, p->pressao); }

/* ---- das escolhas simples para tudo ---- */
static int papel_de(int x, int y, int estilo) {
    const int lado = abs(y - 52);
    if (x <= 13 && lado <= (x <= 11 ? 24 : 15)) return lado < 6 ? 3 : 2;                                 /* x conta do último homem, que vale 10; zaga: o do meio cobre, os outros constroem */
    if ((x <= 17 && lado > 15) || (x <= 27 && lado > 26)) return estilo == 6 || estilo == 2 ? 4 : 5;                 /* lateral e ala */
    if (x <= 25) return y < 52 || lado < 3 ? (estilo == 6 || estilo == 2 ? 7 : 8) : 7;  /* volantes: um organiza, o outro rouba */
    if (x <= 36) return lado > 20 ? 13 : lado < 6 ? 15 : y < 52 ? 15 : 9;
    if (lado > 20) return estilo == 5 ? 13 : 10;
    return estilo == 1 && lado < 6 ? 12 : lado < 6 || y > 52 ? 11 : 14;
}
/* no centro de cada fase: onde ficam a casa mais recuada e a mais avançada, e quanto da largura do desenho vale */
static const struct { int8_t tras, frente; uint8_t larga; } CAIXA[MF_N] = { { 17, 60, 112 }, { 34, 74, 112 }, { 52, 91, 114 }, { 27, 62, 94 }, { 22, 54, 94 }, { 27, 68, 96 } };
static void lugares(MotorFase *f, int fase, const uint8_t *casa) {
    int a = 99, b = 0;
    for (int i = 0; i < 10; i++) { if (casa[i * 2] < a) a = casa[i * 2]; if (casa[i * 2] > b) b = casa[i * 2]; }
    if (b <= a) b = a + 1;
    for (int i = 0; i < 10; i++) {
        f->x[i] = (uint8_t)(CAIXA[fase].tras + (casa[i * 2] - a) * (CAIXA[fase].frente - CAIXA[fase].tras) / (b - a));
        f->y[i] = (uint8_t)cabe(52 + (casa[i * 2 + 1] - 52) * CAIXA[fase].larga / 100, 3, 101);
    }
}
void motor_fase_lugares(MotorFase *f, int fase, const uint8_t *casa) { lugares(f, fase, casa); }
static int com_bola(int f) { return f == MF_SAIDA || f == MF_PROGRIDE || f == MF_ATAQUE || f == MF_GANHOU; }
void motor_plano_gera(MotorPlano *p) {
    uint8_t c[MF_N][MC_N];
    coletivas(c, p->estilo, p->mentalidade, p->pressao);
    memset(p->f, 0, sizeof p->f);
    for (int f = 0; f < MF_N; f++) {
        MotorFase *k = &p->f[f]; const uint8_t *casa = p->casa[com_bola(f)], *base = p->casa[0]; int fundo = 99;     /* o papel sai da formação, e não de onde o time está na fase */
        for (int i = 0; i < 10; i++) if (base[i * 2] < fundo) fundo = base[i * 2];
        lugares(k, f, casa); memcpy(k->c, c[f], MC_N); memset(k->nivel, MI_PREFERE, MC_N); memset(k->alvo, 255, 10);
        k->papel[0] = p->estilo == 1 || p->estilo == 3 ? 1 : 0;
        for (int i = 0; i < 10; i++) {
            const int x = base[i * 2] - fundo + 10, y = base[i * 2 + 1];
            k->papel[i + 1] = (uint8_t)papel_de(x, y, p->estilo);
            /* híbrido: a zaga e os volantes guardam a posição; meias e atacantes rodam entre si */
            k->livre[i] = (uint8_t)(p->liberdade == 2 ? k->papel[i + 1] != 2 && k->papel[i + 1] != 3 : p->liberdade == 1 ? com_bola(f) && x > 25 : 0);
            k->grupo[i] = 0;
        }
        k->zonas[0] = (uint8_t)(p->pressao >= 70 || p->estilo == 3 ? 0xF8 : p->pressao <= 25 || p->estilo == 6 ? 0x07 : 0x3F); k->zonas[1] = (uint8_t)(p->pressao >= 70 || p->estilo == 3 ? 1 : 0);
        k->gatilhos = (uint8_t)(MG_DOMINIO | MG_COSTAS | (p->pressao >= 35 ? MG_LATERAL | MG_ISOLADO : 0) | (p->pressao >= 50 ? MG_RECUO | MG_PERDA : 0) | (p->pressao >= 65 ? MG_GOLEIRO : 0));
        k->fim = ME_ESCAPOU | ME_LINHAS | ME_CANSOU; k->fim_t = f == MF_GANHOU ? ME_CAMPO | ME_ARRUMOU | ME_RECUOU : ME_CAMPO | ME_ARRUMOU;
    }
    p->avancada = 0; memset(p->feito, 0, sizeof p->feito);
}
void motor_plano_novo(MotorPlano *p, const char *nome, int forma, const uint8_t *casas, int estilo, int mentalidade, int pressao, int liberdade) {
    const uint32_t v = MOTOR_VERSAO;
    memset(p, 0, sizeof *p); memcpy(p->versao, &v, 4); snprintf(p->nome, sizeof p->nome, "%s", nome);
    p->forma = (uint8_t)(forma >= 0 && forma < NFORMAS ? forma : 255); p->estilo = (uint8_t)cabe(estilo, 0, NESTILOS - 1); p->mentalidade = (uint8_t)cabe(mentalidade, 0, 4);
    p->pressao = (uint8_t)cabe(pressao, 0, 100); p->liberdade = (uint8_t)cabe(liberdade, 0, 2);
    if (casas && p->forma < NFORMAS) motor_forma_encaixa(casas, p->forma, p->casa[0]); else memcpy(p->casa[0], casas ? casas : FORMAS[p->forma < NFORMAS ? p->forma : 0].d, 20);
    memcpy(p->casa[1], p->casa[0], 20);
    motor_plano_gera(p);
}
void motor_plano_simples(MotorPlano *p, const MotorPlano *novo) {      /* o que ainda está como o gerador deixou acompanha; o resto fica */
    MotorPlano era = *p, vai = *novo; uint8_t *d = (uint8_t *)p->f; const uint8_t *a, *b; const int avancada = p->avancada;
    motor_plano_gera(&era); motor_plano_gera(&vai); a = (const uint8_t *)era.f; b = (const uint8_t *)vai.f;
    if (avancada) for (size_t i = 0; i < sizeof p->f; i++) {
        if (d[i] != a[i]) p->feito[i >> 3] |= (uint8_t)(1 << (i & 7));
        if (!(p->feito[i >> 3] >> (i & 7) & 1)) d[i] = b[i];
    } else { memcpy(d, b, sizeof p->f); memset(p->feito, 0, sizeof p->feito); }
    p->forma = vai.forma; p->estilo = vai.estilo; p->mentalidade = vai.mentalidade; p->pressao = vai.pressao; p->liberdade = vai.liberdade; memcpy(p->casa, vai.casa, sizeof p->casa);
}
int motor_plano_ok(const MotorPlano *p) {
    uint32_t v; memcpy(&v, p->versao, 4);
    if (v != MOTOR_VERSAO || !memchr(p->nome, 0, sizeof p->nome) || p->modo > MM_AVANCADO || (p->forma != 255 && p->forma >= NFORMAS) || p->estilo >= NESTILOS || p->mentalidade > 4 || p->pressao > 100 || p->liberdade > 2) return 0;
    for (int f = 0; f < 2; f++) for (int i = 0; i < 20; i++) if (p->casa[f][i] > (i & 1 ? 104 : 48)) return 0;
    for (int f = 0; f < MF_N; f++) {
        const MotorFase *k = &p->f[f];
        for (int i = 0; i < 10; i++) {
            if (k->x[i] > 100 || k->y[i] > 104 || k->livre[i] > 1 || k->grupo[i] > 15 || k->troca[i][1] > 3 || (k->alvo[i] > 10 && k->alvo[i] != 255)) return 0;
            for (int o = 0; o < MO_N; o++) if (k->ordem[i][o] < -3 || k->ordem[i][o] > 3) return 0;
        }
        for (int i = 0; i < 11; i++) if (k->papel[i] >= MOTOR_PAPEIS) return 0;
        for (int i = 0; i < MC_N; i++) if (k->c[i] < motor_mc[i].min || k->c[i] > motor_mc[i].max || k->nivel[i] > 2) return 0;
        if (k->zonas[1] > 1 || k->gatilhos > 127 || k->fim & ~15 || k->fim_t & ~56) return 0;
    }
    for (int i = 0; i < MOTOR_REGRAS; i++) {
        const MotorRegra *r = &p->r[i];
        if (r->c[0] >= MR_N || r->c[1] >= MR_N || r->acao >= MA_N || (r->acao == MA_COLETIVA && r->alvo >= MC_N) || (r->acao == MA_ESTILO && r->alvo >= NESTILOS) || (r->acao == MA_PLANO && r->alvo > 8)) return 0;
    }
    return 1;
}
int motor_pode_trocar(const MotorFase *f, int i, int j) {
    const int mi = f->troca[i][0] | f->troca[i][1] << 8, mj = f->troca[j][0] | f->troca[j][1] << 8;
    if (i == j || i < 0 || j < 0 || i > 9 || j > 9 || !f->livre[i] || !f->livre[j]) return 0;
    if (mi || mj) return (!mi || mi >> j & 1) && (!mj || mj >> i & 1);  /* a permissão de um não obriga o outro */
    return (!f->grupo[i] && !f->grupo[j]) || (f->grupo[i] & f->grupo[j]);
}

/* ---- em texto ---- */
static const char *const condicao[MR_N] = { "nada", "perdendo", "ganhando", "empate", "minuto", "expulso_nosso", "expulso_deles", "fase", "pressionado", "linha_alta", "retranca", "cansado", "antes" };
static const char *const acao_[MA_N] = { "nada", "mentalidade", "estilo", "plano", "coletiva" };
static int acha(const char *t, const char *const *l, int n) { for (int i = 0; i < n; i++) if (l[i] && !strcmp(t, l[i])) return i; return -1; }
static int acha_c(const char *t, const MotorCampoTxt *l, int n) { for (int i = 0; i < n; i++) if (!strcmp(t, l[i].chave)) return i; return -1; }
static int igual(const char *a, const char *b) {        /* sem ligar para maiúscula, espaço ou sublinhado */
    for (;;) {
        while (*a == ' ' || *a == '_') a++;
        while (*b == ' ' || *b == '_') b++;
        if (!*a || !*b) return !*a && !*b;
        if (((*a >= 'A' && *a <= 'Z') ? *a + 32 : *a) != ((*b >= 'A' && *b <= 'Z') ? *b + 32 : *b)) return 0;
        a++; b++;
    }
}
/* o que é marcado com sim ou não */
static const char *const marca_chave[4] = { "zona", "gatilho", "fim_pressao", "fim_transicao" };
static const char *const gatilho_chave[7] = { "recuo", "goleiro", "costas", "dominio", "isolado", "lateral", "perda" };
static const char *const fim_chave[6] = { "escapou", "linhas", "cansou", "campo", "arrumou", "recuou" };
static uint8_t *marca_byte(MotorFase *f, int i, int *k) { if (i) return i == 1 ? &f->gatilhos : i == 2 ? &f->fim : &f->fim_t; if (*k > 7) { *k -= 8; return f->zonas + 1; } return f->zonas; }
#define ERRO(...) return snprintf(erro, cap, __VA_ARGS__), 0
static int numero(const char *t, int *v) { char *f; long x = strtol(t, &f, 10); if (f == t || *f) return 0; *v = (int)(x < -9999 ? -9999 : x > 9999 ? 9999 : x); return 1; }
static int regra_le(MotorRegra *r, char **w, int n, char *erro, size_t cap) {      /* se <condição> <valor> [e <condição> <valor>] entao <ação> <alvo> [quanto] prioridade <n> */
    int k = 0, v; memset(r, 0, sizeof *r); r->prioridade = 1;
    if (n < 5 || strcmp(w[0], "se")) ERRO("regra: comece por 'se'");
    for (int i = 1; i < n;) {
        if (!strcmp(w[i], "entao")) { k = i + 1; break; }
        if (!strcmp(w[i], "e")) { i++; continue; }
        const int j = r->c[0] ? 1 : 0, c = acha(w[i], condicao, MR_N);
        if (c < 1 || r->c[1]) ERRO("regra: condicao desconhecida '%s'", w[i]);
        if (i + 1 >= n) ERRO("regra: falta o valor de '%s'", w[i]);
        if (c == MR_FASE) { v = acha(w[i + 1], motor_fase_chave, MF_N); if (v < 0) ERRO("regra: fase desconhecida '%s'", w[i + 1]); }
        else if (!numero(w[i + 1], &v) || v < 0 || v > 150) ERRO("regra: valor invalido '%s'", w[i + 1]);
        r->c[j] = (uint8_t)c; r->v[j] = (uint8_t)v; i += 2;
    }
    if (!r->c[0] || !k || k + 1 >= n) ERRO("regra: falta 'entao' com uma acao");
    if ((v = acha(w[k], acao_, MA_N)) < 1) ERRO("regra: acao desconhecida '%s'", w[k]);
    r->acao = (uint8_t)v;
    if (r->acao == MA_MENTALIDADE) { if (!numero(w[k + 1], &v) || v < -4 || v > 4) ERRO("regra: mentalidade de -4 a 4"); r->quanto = (int8_t)v; k += 2; }
    else if (r->acao == MA_ESTILO) { for (v = 0; v < NESTILOS && strcmp(w[k + 1], ESTILOS[v].chave); v++) ; if (v == NESTILOS) ERRO("regra: estilo desconhecido '%s'", w[k + 1]); r->alvo = (uint8_t)v; k += 2; }
    else if (r->acao == MA_PLANO) { if (!numero(w[k + 1], &v) || v < 0 || v > 8) ERRO("regra: plano de 0 a 8"); r->alvo = (uint8_t)v; k += 2; }
    else { if ((v = acha_c(w[k + 1], motor_mc, MC_N)) < 0) ERRO("regra: instrucao desconhecida '%s'", w[k + 1]); r->alvo = (uint8_t)v; if (k + 2 >= n || !numero(w[k + 2], &v) || v < -100 || v > 100) ERRO("regra: quanto somar, de -100 a 100"); r->quanto = (int8_t)v; k += 3; }
    if (k + 1 < n && !strcmp(w[k], "prioridade")) { if (!numero(w[k + 1], &v) || v < 0 || v > 99) ERRO("regra: prioridade de 0 a 99"); r->prioridade = (uint8_t)v; }
    return 1;
}
int motor_plano_linha(MotorPlano *p, const char *linha, char *erro, size_t cap) {
    char b[200], *w[24]; int n = 0, f0, f1, i, k, v, x;
    if (strlen(linha) >= sizeof b) ERRO("linha longa demais");
    strcpy(b, linha); if (cap) erro[0] = 0;
    for (char *c = strtok(b, " \t\r\n,;="); c && n < 24; c = strtok(NULL, " \t\r\n,;=")) w[n++] = c;
    if (!n) ERRO("linha vazia");
    if (!strcmp(w[0], "nome") && n > 1) { const char *q = linha + strspn(linha, " \t\r\n,;="); q += 4; q += strspn(q, " \t\r\n,;="); snprintf(p->nome, sizeof p->nome, "%s", q); return 1; }
    if (n == 2 && (!strcmp(w[0], "forma") || !strcmp(w[0], "estilo") || !strcmp(w[0], "mentalidade") || !strcmp(w[0], "pressao") || !strcmp(w[0], "liberdade"))) {
        MotorPlano q = *p;
        if (w[0][0] == 'f') { for (v = 0; v < NFORMAS && strcmp(w[1], FORMAS[v].nome); v++) ; if (v == NFORMAS) ERRO("formacao desconhecida '%s'", w[1]); q.forma = (uint8_t)v; motor_forma_encaixa(p->casa[0], v, q.casa[0]); memcpy(q.casa[1], q.casa[0], 20); }
        else if (w[0][0] == 'e') { for (v = 0; v < NESTILOS && strcmp(w[1], ESTILOS[v].chave); v++) ; if (v == NESTILOS) ERRO("estilo desconhecido '%s'", w[1]); q.estilo = (uint8_t)v; }
        else if (w[0][0] == 'm') { if ((v = acha(w[1], mental_chave, 5)) < 0) ERRO("mentalidade desconhecida '%s'", w[1]); q.mentalidade = (uint8_t)v; }
        else if (w[0][0] == 'l') { if ((v = acha(w[1], liberdade_chave, 3)) < 0) ERRO("liberdade desconhecida '%s'", w[1]); q.liberdade = (uint8_t)v; }
        else { if (!numero(w[1], &v) || v < 0 || v > 100) ERRO("pressao de 0 a 100"); q.pressao = (uint8_t)v; }
        motor_plano_simples(p, &q); p->mexida = 1; return 1;
    }
    if (!strcmp(w[0], "regra") && n > 2) {
        MotorRegra r; if (!numero(w[1], &k) || k < 1 || k > MOTOR_REGRAS) ERRO("regra de 1 a %d", MOTOR_REGRAS);
        if (!strcmp(w[2], "nenhuma")) memset(&r, 0, sizeof r); else if (!regra_le(&r, w + 2, n - 2, erro, cap)) return 0;
        p->r[k - 1] = r; p->mexida = 1; return 1;
    }
    if (n < 4) ERRO("nao entendi '%s'", w[0]);
    if (!strcmp(w[1], "todas")) f0 = 0, f1 = MF_N; else { if ((f0 = acha(w[1], motor_fase_chave, MF_N)) < 0) ERRO("fase desconhecida '%s'", w[1]); f1 = f0 + 1; }
    if (!strcmp(w[0], "coletiva")) {
        int nivel = -1;
        if ((k = acha_c(w[2], motor_mc, MC_N)) < 0) ERRO("instrucao desconhecida '%s'", w[2]);
        if (!numero(w[3], &v) || v < motor_mc[k].min || v > motor_mc[k].max) ERRO("%s vai de %d a %d", w[2], motor_mc[k].min, motor_mc[k].max);
        if (n > 4 && (nivel = !strcmp(w[4], "livre") ? 0 : !strcmp(w[4], "preferencial") ? 1 : !strcmp(w[4], "obrigatoria") ? 2 : -1) < 0) ERRO("nivel desconhecido '%s'", w[4]);
        for (int f = f0; f < f1; f++) { p->f[f].c[k] = (uint8_t)v; if (nivel >= 0) p->f[f].nivel[k] = (uint8_t)nivel; }
    } else if ((i = acha(w[0], marca_chave, 4)) >= 0) {        /* uma marca por linha: gatilho defesa recuo 1 */
        if (!i) { if (!numero(w[2], &k) || k < 1 || k > 9) ERRO("zona de 1 a 9: terco * 3 + faixa"); k--; }
        else if ((k = i == 1 ? acha(w[2], gatilho_chave, 7) : acha(w[2], fim_chave, 6)) < 0) ERRO("%s desconhecido '%s'", w[0], w[2]);
        else if ((i == 2 && k > 3) || (i == 3 && k < 3)) ERRO("%s nao usa '%s'", w[0], w[2]);
        if (!numero(w[3], &v) || v < 0 || v > 1) ERRO("%s: 1 liga, 0 desliga", w[0]);
        for (int f = f0; f < f1; f++) { uint8_t *d = marca_byte(&p->f[f], i, &k); if (v) *d |= (uint8_t)(1 << k); else *d &= (uint8_t)~(1 << k); if (!i && d == p->f[f].zonas + 1) k += 8; }
    } else {
        if (!numero(w[2], &i) || i < 0 || i > 10) ERRO("jogador de 1 a 10 (0 = goleiro, so no papel)");
        if (!i && strcmp(w[0], "papel")) ERRO("goleiro so tem papel");
        if (!strcmp(w[0], "papel")) {
            const char *q = linha; for (int j = 0; j < 3; j++) { while (*q == ' ') q++; while (*q && *q != ' ') q++; } while (*q == ' ') q++;
            for (v = 0; v < MOTOR_PAPEIS && !(motor_papeis[v].nome[0] && igual(motor_papeis[v].nome, q)); v++) ;
            if (v == MOTOR_PAPEIS && (!numero(w[3], &v) || v < 0 || v >= MOTOR_PAPEIS || !motor_papeis[v].nome[0])) ERRO("papel desconhecido '%s'", w[3]);
            if (i ? v < 2 : v >= 2 && v < MOTOR_PAPEIS_PRONTOS) ERRO("papel de goleiro so no goleiro, e o goleiro so usa os dele ou um criado");
            for (int f = f0; f < f1; f++) p->f[f].papel[i] = (uint8_t)v;
        } else if (!strcmp(w[0], "lugar")) {
            if (n < 5 || !numero(w[3], &x) || !numero(w[4], &v) || x < 3 || x > 97 || v < 3 || v > 101) ERRO("lugar: frente de 3 a 97 e lado de 3 a 101");
            for (int f = f0; f < f1; f++) { p->f[f].x[i - 1] = (uint8_t)x; p->f[f].y[i - 1] = (uint8_t)v; }
        } else if (!strcmp(w[0], "livre")) {
            if (!numero(w[3], &v) || v < 0 || v > 1) ERRO("livre: 0 posicional, 1 aposicional");
            for (int f = f0; f < f1; f++) p->f[f].livre[i - 1] = (uint8_t)v;
        } else if (!strcmp(w[0], "grupo")) {
            v = 0; if (strcmp(w[3], "nenhum")) for (const char *q = w[3]; *q; q++) { if (*q < 'A' || *q > 'D') ERRO("grupo: letras de A a D, ou nenhum"); v |= 1 << (*q - 'A'); }
            for (int f = f0; f < f1; f++) p->f[f].grupo[i - 1] = (uint8_t)v;
        } else if (!strcmp(w[0], "troca")) {
            v = 0; if (strcmp(w[3], "grupo")) for (int j = 3; j < n; j++) { if (!numero(w[j], &x) || x < 1 || x > 10 || x == i) ERRO("troca: jogadores de 1 a 10"); v |= 1 << (x - 1); }
            for (int f = f0; f < f1; f++) { p->f[f].troca[i - 1][0] = (uint8_t)v; p->f[f].troca[i - 1][1] = (uint8_t)(v >> 8); }
        } else if (!strcmp(w[0], "marca")) {
            if (!strcmp(w[3], "ninguem")) v = 255; else if (!numero(w[3], &v) || v < 1 || v > 10) ERRO("marca: adversario de 1 a 10, ou ninguem");
            for (int f = f0; f < f1; f++) p->f[f].alvo[i - 1] = (uint8_t)v;
        } else if (!strcmp(w[0], "ordem")) {
            if ((k = acha_c(w[3], motor_mo, MO_N)) < 0) ERRO("ordem desconhecida '%s'", w[3]);
            if (n < 5 || !numero(w[4], &v) || v < -3 || v > 3) ERRO("ordem: de -3 (proibido) a 3 (obrigatoria)");
            for (int f = f0; f < f1; f++) p->f[f].ordem[i - 1][k] = (int8_t)v;
        } else ERRO("nao entendi '%s'", w[0]);
    }
    p->avancada = 1; p->mexida = 1; return 1;
}

static void troca_txt(const MotorFase *k, int i, char *o, size_t cap) {
    const int m = k->troca[i][0] | k->troca[i][1] << 8; int n = 0; if (!m) { snprintf(o, cap, "grupo"); return; }
    for (int j = 0; j < 10; j++) if (m >> j & 1) n += snprintf(o + n, cap - (size_t)n, "%s%d", n ? " " : "", j + 1);
}
static void grupo_txt(int g, char *o) { int n = 0; if (!g) { strcpy(o, "nenhum"); return; } for (int j = 0; j < 4; j++) if (g >> j & 1) o[n++] = (char)('A' + j); o[n] = 0; }
static void regra_linha(const MotorRegra *r, int i, char *o, size_t cap) {
    int n; if (!r->c[0]) { snprintf(o, cap, "regra %d nenhuma", i + 1); return; }
    n = snprintf(o, cap, "regra %d se", i + 1);
    for (int j = 0; j < 2; j++) if (r->c[j]) { n += snprintf(o + n, cap - (size_t)n, "%s %s ", j ? " e" : "", condicao[r->c[j]]); n += r->c[j] == MR_FASE ? snprintf(o + n, cap - (size_t)n, "%s", motor_fase_chave[r->v[j] % MF_N]) : snprintf(o + n, cap - (size_t)n, "%d", r->v[j]); }
    n += snprintf(o + n, cap - (size_t)n, " entao %s ", acao_[r->acao]);
    if (r->acao == MA_MENTALIDADE) n += snprintf(o + n, cap - (size_t)n, "%d", r->quanto);
    else if (r->acao == MA_ESTILO) n += snprintf(o + n, cap - (size_t)n, "%s", ESTILOS[r->alvo].chave);
    else if (r->acao == MA_PLANO) n += snprintf(o + n, cap - (size_t)n, "%d", r->alvo);
    else n += snprintf(o + n, cap - (size_t)n, "%s %d", motor_mc[r->alvo].chave, r->quanto);
    snprintf(o + n, cap - (size_t)n, " prioridade %d", r->prioridade);
}
const char *motor_regra_texto(const MotorRegra *r, char *o, size_t cap) {      /* para a tela */
    static const char *const C[MR_N] = { "", "perdendo por %d", "ganhando por %d", "empatado", "depois dos %d min", "com %d expulso", "eles com %d a menos", "na fase", "eles pressionam alto", "eles sobem a linha", "eles se fecham", "f\xC3\xB4lego abaixo de %d%%", "antes dos %d min" };
    int n = 0; if (!r->c[0]) { snprintf(o, cap, "Vaga"); return o; }
    for (int j = 0; j < 2; j++) if (r->c[j]) {
        n += snprintf(o + n, cap - (size_t)n, "%s", j ? " e " : "Se ");
        if (r->c[j] == MR_FASE) n += snprintf(o + n, cap - (size_t)n, "%s", motor_fase_nome[r->v[j] % MF_N]); else n += snprintf(o + n, cap - (size_t)n, C[r->c[j]], r->v[j]);
    }
    n += snprintf(o + n, cap - (size_t)n, ": ");
    if (r->acao == MA_MENTALIDADE) snprintf(o + n, cap - (size_t)n, "mentalidade %+d", r->quanto);
    else if (r->acao == MA_ESTILO) snprintf(o + n, cap - (size_t)n, "estilo %s", ESTILOS[r->alvo].nome);
    else if (r->acao == MA_PLANO) snprintf(o + n, cap - (size_t)n, "usa o plano %d", r->alvo);
    else snprintf(o + n, cap - (size_t)n, "%s %+d", motor_mc[r->alvo].nome, r->quanto);
    return o;
}
/* percorre os campos: com a, só o que é diferente dele */
static int anda(const MotorPlano *a, const MotorPlano *p, MotorDiz diz, void *u) {
    char o[200], x[40], y[40]; int n = 0;
#define SAI(...) do { snprintf(o, sizeof o, __VA_ARGS__); if (diz) diz(u, o); n++; } while (0)
    if (!a || strcmp(a->nome, p->nome)) SAI("nome %s", p->nome);
    if (p->forma < NFORMAS && (!a || a->forma != p->forma)) SAI("forma %s", FORMAS[p->forma].nome);
    if (!a || a->estilo != p->estilo) SAI("estilo %s", ESTILOS[p->estilo].chave);
    if (!a || a->mentalidade != p->mentalidade) SAI("mentalidade %s", mental_chave[p->mentalidade]);
    if (!a || a->pressao != p->pressao) SAI("pressao %d", p->pressao);
    if (!a || a->liberdade != p->liberdade) SAI("liberdade %s", liberdade_chave[p->liberdade]);
    for (int f = 0; f < MF_N; f++) {
        const MotorFase *k = &p->f[f], *q = a ? &a->f[f] : NULL; const char *F = motor_fase_chave[f];
        for (int i = 0; i < 11; i++) if (!q || q->papel[i] != k->papel[i]) SAI("papel %s %d %s", F, i, motor_papeis[k->papel[i]].nome);
        for (int i = 0; i < 10; i++) {
            if (!q || q->x[i] != k->x[i] || q->y[i] != k->y[i]) SAI("lugar %s %d %d %d", F, i + 1, k->x[i], k->y[i]);
            if (!q || q->livre[i] != k->livre[i]) SAI("livre %s %d %d", F, i + 1, k->livre[i]);
            if (q ? q->grupo[i] != k->grupo[i] : k->grupo[i]) { grupo_txt(k->grupo[i], x); SAI("grupo %s %d %s", F, i + 1, x); }
            if (q ? memcmp(q->troca[i], k->troca[i], 2) : k->troca[i][0] | k->troca[i][1]) { troca_txt(k, i, y, sizeof y); SAI("troca %s %d %s", F, i + 1, y); }
            if (q ? q->alvo[i] != k->alvo[i] : k->alvo[i] != 255) { if (k->alvo[i] == 255) SAI("marca %s %d ninguem", F, i + 1); else SAI("marca %s %d %d", F, i + 1, k->alvo[i]); }
            for (int w = 0; w < MO_N; w++) if (q ? q->ordem[i][w] != k->ordem[i][w] : k->ordem[i][w]) SAI("ordem %s %d %s %d", F, i + 1, motor_mo[w].chave, k->ordem[i][w]);
        }
        for (int i = 0; i < 4; i++) for (int b = i == 3 ? 3 : 0; b < (i ? i == 1 ? 7 : i == 2 ? 4 : 6 : 9); b++) {
            int kb = b, qb = b; const int on = *marca_byte((MotorFase *)k, i, &kb) >> kb & 1, era = q ? *marca_byte((MotorFase *)q, i, &qb) >> qb & 1 : -1;
            if (on != era) { if (i) SAI("%s %s %s %d", marca_chave[i], F, i == 1 ? gatilho_chave[b] : fim_chave[b], on); else SAI("zona %s %d %d", F, b + 1, on); }
        }
        for (int c = 0; c < MC_N; c++) if (!q || q->c[c] != k->c[c] || q->nivel[c] != k->nivel[c]) SAI("coletiva %s %s %d %s", F, motor_mc[c].chave, k->c[c], k->nivel[c] == 2 ? "obrigatoria" : k->nivel[c] ? "preferencial" : "livre");
    }
    for (int i = 0; i < MOTOR_REGRAS; i++) if (a ? memcmp(&a->r[i], &p->r[i], sizeof p->r[i]) : p->r[i].c[0]) { regra_linha(&p->r[i], i, o, sizeof o); if (diz) diz(u, o); n++; }
    return n;
}
int motor_plano_difere(const MotorPlano *a, const MotorPlano *b, MotorDiz diz, void *u) { return anda(a, b, diz, u); }
void motor_plano_texto(const MotorPlano *p, MotorDiz diz, void *u) { anda(NULL, p, diz, u); }

/* ---- uma linha em palavras ---- a linha já foi aceita; p é o plano antes dela */
static const char *valor(char *o, size_t cap, int f, int k, int v) {
    static const char *const G[5] = { "contra-atacar", "acelerar", "guardar a bola", "usar a sobra", "reorganizar" }, *const P_[5] = { "pressionar j\xC3\xA1", "voltar", "proteger o gol", "fechar o meio", "retardar" };
    if (k == MC_APOS) return f == MF_GANHOU ? G[v % 5] : P_[v % 5];
    if (motor_mc[k].diz) return motor_mc[k].diz[v];
    snprintf(o, cap, k == MC_PERSEGUE ? "%d m" : k == MC_TEMPO || k == MC_TDURA ? "%d s" : "%d", v); return o;
}
void motor_linha_diz(const MotorPlano *p, const char *linha, const char *(*nome)(int, int), char *o, size_t cap) {
    static const char *const OR[7] = { "nunca", "evita", "quase n\xC3\xA3o", "o papel decide", "se der", "de prefer\xC3\xAAncia", "sempre" };
    MotorPlano q = *p; char e[96], b[200], x[24], y[24], *w[24]; int n = 0, f, i, k; const char *F; const MotorFase *era, *vai;
    o[0] = 0; if (strlen(linha) >= sizeof b || !motor_plano_linha(&q, linha, e, sizeof e)) return;
    strcpy(b, linha); for (char *c = strtok(b, " \t\r\n,;="); c && n < 24; c = strtok(NULL, " \t\r\n,;=")) w[n++] = c;
    if (!strcmp(w[0], "nome")) { snprintf(o, cap, "Nome: %s", q.nome); return; }
    if (!strcmp(w[0], "forma")) { snprintf(o, cap, "Forma\xC3\xA7\xC3\xA3o: de %s para %s", p->forma < NFORMAS ? FORMAS[p->forma].nome : "desenho pr\xC3\xB3prio", FORMAS[q.forma].nome); return; }
    if (!strcmp(w[0], "estilo")) { snprintf(o, cap, "Estilo: de %s para %s", ESTILOS[p->estilo].nome, ESTILOS[q.estilo].nome); return; }
    if (!strcmp(w[0], "mentalidade")) { snprintf(o, cap, "Mentalidade: de %s para %s", motor_mental_nome[p->mentalidade], motor_mental_nome[q.mentalidade]); return; }
    if (!strcmp(w[0], "liberdade")) { snprintf(o, cap, "Movimenta\xC3\xA7\xC3\xA3o: de %s para %s", motor_liberdade_nome[p->liberdade], motor_liberdade_nome[q.liberdade]); return; }
    if (!strcmp(w[0], "pressao")) { snprintf(o, cap, "Press\xC3\xA3o: de %d para %d", p->pressao, q.pressao); return; }
    if (!strcmp(w[0], "regra")) { k = atoi(w[1]) - 1; if (q.r[k].c[0]) { char r[200]; snprintf(o, cap, "Regra %d: %s", k + 1, motor_regra_texto(&q.r[k], r, sizeof r)); } else snprintf(o, cap, "Apagar a regra %d", k + 1); return; }
    f = acha(w[1], motor_fase_chave, MF_N); F = f < 0 ? "Todas as fases" : motor_fase_nome[f]; if (f < 0) f = MF_DEFESA; era = &p->f[f]; vai = &q.f[f];
    if (!strcmp(w[0], "coletiva")) {
        static const char *const N[3] = { ", se der", "", ", sempre" }; k = acha_c(w[2], motor_mc, MC_N); if (k == MC_APOS && !strcmp(w[1], "ganhou")) f = MF_GANHOU;
        if (era->c[k] == vai->c[k]) snprintf(o, cap, "%s: %s em %s%s", F, motor_mc[k].nome, valor(x, sizeof x, f, k, vai->c[k]), vai->nivel[k] == 1 ? ", preferencial" : N[vai->nivel[k]]);
        else snprintf(o, cap, "%s: %s, de %s para %s%s", F, motor_mc[k].nome, valor(x, sizeof x, f, k, era->c[k]), valor(y, sizeof y, f, k, vai->c[k]), N[vai->nivel[k]]);
        return;
    }
    if ((k = acha(w[0], marca_chave, 4)) >= 0) {
        static const char *const T[3] = { "perto do nosso gol", "no meio-campo", "perto do gol deles" }, *const L[3] = { "pela esquerda", "pelo meio", "pela direita" }; const int on = atoi(w[3]);
        if (!k) { i = atoi(w[2]) - 1; snprintf(o, cap, "%s: %s %s, %s", F, on ? "pressiona" : "n\xC3\xA3o pressiona", T[i / 3], L[i % 3]); }
        else snprintf(o, cap, "%s: %s com \"%s\"%s", F, k == 1 ? "press\xC3\xA3o come\xC3\xA7" "a" : k == 2 ? "press\xC3\xA3o termina" : "transi\xC3\xA7\xC3\xA3o termina", k == 1 ? motor_gatilho_nome[acha(w[2], gatilho_chave, 7)] : motor_fim_nome[acha(w[2], fim_chave, 6)], on ? "" : ": desligar");
        return;
    }
    i = atoi(w[2]);
    {
        const char *quem = i ? nome(0, i) : "Goleiro"; const int j = i - 1;
        if (!strcmp(w[0], "papel")) snprintf(o, cap, "%s: %s vira %s", F, quem, motor_papeis[vai->papel[i]].nome);
        else if (!strcmp(w[0], "lugar")) { const int dx = vai->x[j] - era->x[j], dy = vai->y[j] - era->y[j]; snprintf(o, cap, "%s: %s joga%s%s%s", F, quem, dx > 3 ? " mais \xC3\xA0 frente" : dx < -3 ? " mais atr\xC3\xA1s" : "", abs(dx) > 3 && abs(dy) > 4 ? " e" : "", dy > 4 ? " mais \xC3\xA0 direita" : dy < -4 ? " mais \xC3\xA0 esquerda" : abs(dx) > 3 ? "" : " quase no mesmo lugar"); }
        else if (!strcmp(w[0], "livre")) snprintf(o, cap, "%s: %s %s", F, quem, vai->livre[j] ? "pode trocar de lugar" : "guarda o lugar dele");
        else if (!strcmp(w[0], "grupo")) { if (vai->grupo[j]) { grupo_txt(vai->grupo[j], x); snprintf(o, cap, "%s: %s troca de lugar no grupo %s", F, quem, x); } else snprintf(o, cap, "%s: %s sai dos grupos de troca", F, quem); }
        else if (!strcmp(w[0], "troca")) { int m = vai->troca[j][0] | vai->troca[j][1] << 8, u; if (!m) { snprintf(o, cap, "%s: %s troca segundo os grupos", F, quem); return; } u = snprintf(o, cap, "%s: %s troca de lugar com", F, quem); for (int z = 0, c = 0; z < 10 && u < (int)cap - 1; z++) if (m >> z & 1) u += snprintf(o + u, cap - (size_t)u, "%s %s", c++ ? "," : "", nome(0, z + 1)); }
        else if (!strcmp(w[0], "marca")) { if (vai->alvo[j] > 10) snprintf(o, cap, "%s: %s n\xC3\xA3o persegue ningu\xC3\xA9m", F, quem); else snprintf(o, cap, "%s: %s marca %s", F, quem, nome(1, vai->alvo[j])); }
        else if (!strcmp(w[0], "ordem")) { k = acha_c(w[3], motor_mo, MO_N); snprintf(o, cap, "%s: %s, %s: %s", F, quem, motor_mo[k].nome, OR[vai->ordem[j][k] + 3]); }
    }
}
