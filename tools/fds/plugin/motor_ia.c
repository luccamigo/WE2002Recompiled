#include "fds.h"
#include "assistente.h"
#include "historico.h"
#include "motor_ia.h"
#include "motor_jogo.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TIMES 0x80075564u
#define GOLS 0x80075702u
static Mia a_; static int minha, mudou;
const struct MiaPedido motor_ia_pedido[MIA_PEDIDOS] = {
    { "Montar uma t\xC3\xA1tica para este jogo", "Olha os dois elencos e prop\xC3\xB5" "e forma\xC3\xA7\xC3\xA3o, estilo e instru\xC3\xA7\xC3\xB5" "es" },
    { "Melhorar a t\xC3\xA1tica de agora", "Mant\xC3\xA9m a sua ideia e ajusta o que combina mais com os seus jogadores" },
    { "Ver o que est\xC3\xA1 dando errado", "Usa os n\xC3\xBAmeros da partida para achar o problema e o conserto" },
    { "Pap\xC3\xA9is e ordens dos jogadores", "Compara os atributos com o que cada um est\xC3\xA1 fazendo" },
    { "Quem pode trocar de lugar", "Sugere quem fica livre, quem guarda o lugar e os grupos de troca" },
    { "Substitui\xC3\xA7\xC3\xB5" "es", "Olha cansa\xC3\xA7o, atributos e banco" } };
static const char *const PEDE[MIA_PEDIDOS] = {
    "Monte a melhor t\xC3\xA1tica para este advers\xC3\xA1rio com este elenco. Pode mudar forma\xC3\xA7\xC3\xA3o, estilo, pap\xC3\xA9is, instru\xC3\xA7\xC3\xB5" "es e liberdade. Se mudar a forma\xC3\xA7\xC3\xA3o ou o estilo, ponha essas linhas primeiro. De 6 a 12 mudan\xC3\xA7" "as.",
    "Mantenha a forma\xC3\xA7\xC3\xA3o e o estilo do t\xC3\xA9" "cnico e melhore os detalhes que n\xC3\xA3o combinam com os jogadores ou com o advers\xC3\xA1rio. De 3 a 8 mudan\xC3\xA7" "as.",
    "Ache nos n\xC3\xBAmeros da partida os problemas mais importantes, diga quais s\xC3\xA3o e proponha o conserto de cada um. Se ainda h\xC3\xA1 poucos n\xC3\xBAmeros, diga isso e proponha pouco. At\xC3\xA9 8 mudan\xC3\xA7" "as.",
    "Escolha papel e ordens para os jogadores que hoje fazem algo que n\xC3\xA3o combina com os atributos deles. Nas mudan\xC3\xA7" "as, s\xC3\xB3 linhas de papel e de ordem. At\xC3\xA9 10 mudan\xC3\xA7" "as.",
    "Escolha quem deve ser aposicional e quem deve ser posicional, e os grupos de troca, para a movimenta\xC3\xA7\xC3\xA3o fazer sentido com os atributos e sem abrir a defesa. Nas mudan\xC3\xA7" "as, s\xC3\xB3 linhas de livre, grupo e troca. At\xC3\xA9 12 mudan\xC3\xA7" "as.",
    "Proponha as substitui\xC3\xA7\xC3\xB5" "es que valem a pena, por cansa\xC3\xA7o ou por caracter\xC3\xADstica, e no m\xC3\xA1ximo tr\xC3\xAAs mudan\xC3\xA7" "as de t\xC3\xA1tica que elas pe\xC3\xA7" "am. Se ningu\xC3\xA9m deve sair, n\xC3\xA3o proponha nenhuma e explique no resumo." };

const Mia *motor_ia(void) { return &a_; }
int motor_ia_mudou(void) { const int m = mudou; mudou = 0; return m; }
static void estado(int e) { a_.estado = e; mudou = 1; }

/* ---- a pergunta ---- */
enum { PMAX = 40000 };
static char *pg; static size_t pn;
static void p_(const char *f, ...) { va_list v; int n; if (pn >= PMAX - 1) return; va_start(v, f); n = vsnprintf(pg + pn, PMAX - pn, f, v); va_end(v); if (n > 0) pn += (size_t)n; if (pn > PMAX - 1) pn = PMAX - 1; }
static int slot(int t) { return r8(TIMES + (uint32_t)t); }
static const char *quem(int t, int pos) { return fds_elenco(slot(t), fds_escala(t, pos), 2); }
static int folego(int t, int vaga) {
    for (int id = 1; id < 23 && r8(FASE) == 6; id++) { const uint32_t p = fds_jog(id); if ((r8(p + J_TIME) & 1) == t && r8(p + J_VAGA) == vaga) { const int max = fds_folego_max(t, vaga), v = max > 0 ? (int)((int64_t)r32(p + J_FOLEGO) * 100 / max) : 100; return v < 0 ? 0 : v > 100 ? 100 : v; } }
    return -1;
}
static void jogador(int t, int pos) {
    static const struct { int n; const char *s; } A[] = { { N_VELOCIDADE, "veloc" }, { N_RESISTENCIA, "resist" }, { N_FORCA, "for\xC3\xA7" "a" }, { N_PASSE, "passe" }, { N_PASSE_LONGO, "passe longo" }, { N_VISAO, "vis\xC3\xA3o" }, { N_DRIBLE, "drible" }, { N_CRUZA, "cruza" }, { N_FINALIZA, "finaliza" }, { N_CABECEIO, "cabeceio" }, { N_POS_OF, "posi\xC3\xA7\xC3\xA3o no ataque" }, { N_POS_DEF, "posi\xC3\xA7\xC3\xA3o na defesa" }, { N_MARCACAO, "marca\xC3\xA7\xC3\xA3o" }, { N_DESARME, "desarme" }, { N_DECISAO, "decis\xC3\xA3o" } };
    const int v = fds_escala(t, pos), g = folego(t, v); const uint8_t *n = fds_notas_linha(slot(t), v);
    p_("%d; %s; %s", pos, quem(t, pos), fds_elenco(slot(t), v, 1));
    if (n) { if (!pos || !strcmp(fds_elenco(slot(t), v, 1), "GOL")) p_("; reflexos %d, coloca\xC3\xA7\xC3\xA3o %d, p\xC3\xA9s %d", n[N_REFLEXOS], n[N_GOL_POS], n[N_GOL_PES]); else for (int i = 0; i < (int)(sizeof A / sizeof *A); i++) p_("%s %s %d", i ? "," : ";", A[i].s, n[A[i].n]); }
    if (g >= 0 && pos < 11) p_("; f\xC3\xB4lego %d%%", g);
    if (pos < 11 && r8(FASE) == 6) { uint16_t k[NNUM]; fds_hist_numeros(t, v, k); p_("; hoje: %d de %d passes, %d chutes, %d de %d dribles, %d desarmes, %d cortes, %d bolas perdidas", k[N_CERTOS], k[N_PASSES], k[N_CHUTES], k[N_DRIB_OK], k[N_DRIBLES], k[N_DESARMES], k[N_CORTES], k[N_PERDAS]); }
    { const int f = fds_escala_fora(t, pos); if (f) p_("; %s", f == 2 ? "EXPULSO" : f == 1 ? "j\xC3\xA1 saiu, n\xC3\xA3o pode voltar" : "n\xC3\xA3o pode jogar"); }
    p_("\n");
}
static void time_hoje(int t) {
    int n[NNUM] = { 0 }; uint16_t k[NNUM]; const MotorMedida *m = &fds_motor()->t[t].m; float s = 0;
    for (int v = 0; v < 23; v++) { fds_hist_numeros(t, v, k); for (int i = 0; i < NNUM; i++) n[i] += k[i]; }
    p_("%d chutes (%d no gol), %d,%02d gols esperados, %d de %d passes certos, %d de %d dribles, %d desarmes, %d cortes, %d bolas perdidas", n[N_CHUTES], n[N_NOGOL], n[N_XG] / 100, n[N_XG] % 100, n[N_CERTOS], n[N_PASSES], n[N_DRIB_OK], n[N_DRIBLES], n[N_DESARMES], n[N_CORTES], n[N_PERDAS]);
    for (int f = 0; f < MF_N; f++) s += m->fase[f];
    if (s > 60) { p_("; %.0f vezes pressionou junto e em %.0f tomou a bola; tempo em cada fase:", m->pressa, m->venceu); for (int f = 0; f < MF_N; f++) p_(" %s %.0f%%", motor_fase_chave[f], 100 * m->fase[f] / s); if (m->quadros > 0) p_("; time com %.0f metros entre o \xC3\xBAltimo e o primeiro", m->compacta / m->quadros); }
    p_("\n");
}
static const char *const GAT[7] = { "recuo", "goleiro", "costas", "dominio", "isolado", "lateral", "perda" }, *const FIM[6] = { "escapou", "linhas", "cansou", "campo", "arrumou", "recuou" };
static void marcas(const MotorFase *k) {
    p_("; pressiona nas zonas:"); for (int z = 0; z < 9; z++) if ((k->zonas[0] | k->zonas[1] << 8) >> z & 1) p_(" %d", z + 1);
    p_("; gatilhos:"); for (int g = 0; g < 7; g++) if (k->gatilhos >> g & 1) p_(" %s", GAT[g]);
    p_("; fim_pressao:"); for (int g = 0; g < 4; g++) if (k->fim >> g & 1) p_(" %s", FIM[g]);
    p_("; fim_transicao:"); for (int g = 3; g < 6; g++) if (k->fim_t >> g & 1) p_(" %s", FIM[g]);
    p_("\n");
}
static void plano_(const MotorPlano *p) {
    char o[200];
    p_("nome %s; forma\xC3\xA7\xC3\xA3o %s; estilo %s; mentalidade %s; press\xC3\xA3o %d; movimenta\xC3\xA7\xC3\xA3o %s\n", p->nome, p->forma < motor_formas() ? motor_forma_nome(p->forma) : "pr\xC3\xB3pria", motor_estilo_nome(p->estilo), motor_mental_nome[p->mentalidade], p->pressao, motor_liberdade_nome[p->liberdade]);
    for (int f = 0; f < MF_N; f++) {
        const MotorFase *k = &p->f[f]; p_("%s: jogadores (n\xC3\xBAmero, papel, frente, lado, livre):", motor_fase_chave[f]);
        for (int i = 0; i < 10; i++) { p_(" %d %s %d %d %d", i + 1, motor_papeis[k->papel[i + 1]].nome, k->x[i], k->y[i], k->livre[i]); if (k->grupo[i]) { p_(" grupo "); for (int g = 0; g < 4; g++) if (k->grupo[i] >> g & 1) p_("%c", 'A' + g); } for (int w = 0; w < MO_N; w++) if (k->ordem[i][w]) p_(" %s %+d", motor_mo[w].chave, k->ordem[i][w]); p_(";"); }
        p_(" coletivas:"); for (int c = 0; c < MC_N; c++) p_(" %s %d", motor_mc[c].chave, k->c[c]);
        marcas(k);
    }
    for (int i = 0; i < MOTOR_REGRAS; i++) if (p->r[i].c[0]) p_("regra %d: %s\n", i + 1, motor_regra_texto(&p->r[i], o, sizeof o));
}
static void pergunta(int t, int k, int pedido) {
    char n[2][64]; const int jogo = r8(FASE) == 6; MotorPlano p = *fds_motor_plano(t, k); memcpy(p.r, fds_motor_plano(t, 0)->r, sizeof p.r);
    for (int s = 0; s < 2; s++) if (fds_nome_time(slot(s), n[s], sizeof n[s]) < 1) snprintf(n[s], sizeof n[s], "time %d", s + 1);
    p_("Voc\xC3\xAA \xC3\xA9 o auxiliar t\xC3\xA9" "cnico de um time em um jogo de futebol de videogame. Fale com o t\xC3\xA9" "cnico em portugu\xC3\xAAs do Brasil, direto, concreto e f\xC3\xA1" "cil de ler.\n"
       "Use s\xC3\xB3 os dados abaixo. N\xC3\xA3o invente fatos, nomes nem n\xC3\xBAmeros, e n\xC3\xA3o use o que souber dos jogadores de verdade. Atributos v\xC3\xA3o de 0 a 99. N\xC3\xA3o use travess\xC3\xA3o, listas, aspas nem negrito.\n"
       "N\xC3\xA3o use ferramentas. Responda somente com as linhas pedidas no fim, cada uma come\xC3\xA7" "ando pela palavra em mai\xC3\xBAsculas e dois pontos.\n\n");
    p_("PEDIDO DO T\xC3\x89" "CNICO: %s\n\nPARTIDA: %s contra %s. ", PEDE[pedido], n[t], n[!t]);
    if (jogo) p_("%d min, placar %d x %d para o seu time contando primeiro. Trocas de jogador que restam: %d.\nSeu time hoje: ", fds_minuto(), r8(GOLS + (uint32_t)t), r8(GOLS + (uint32_t)!t), fds_escala_restam(t)); else p_("Ainda n\xC3\xA3o come\xC3\xA7ou.\n");
    if (jogo) { time_hoje(t); p_("Advers\xC3\xA1rio hoje: "); time_hoje(!t); }
    p_("\nSEU TIME EM CAMPO (n\xC3\xBAmero em campo; nome; posi\xC3\xA7\xC3\xA3o; atributos). O 0 \xC3\xA9 o goleiro:\n"); for (int i = 0; i < 11; i++) jogador(t, i);
    p_("\nSEU BANCO:\n"); for (int i = 11; i < 23; i++) jogador(t, i);
    p_("\nADVERS\xC3\x81RIO EM CAMPO, desenho %s:\n", fds_motor_plano(!t, 0)->forma < motor_formas() ? motor_forma_nome(fds_motor_plano(!t, 0)->forma) : "pr\xC3\xB3prio"); for (int i = 0; i < 11; i++) jogador(!t, i);
    p_("\nT\xC3\x81TICA DE AGORA\n"); plano_(&p);
    p_("\nCOMO ESCREVER UMA MUDAN\xC3\x87" "A. Fases: saida (bola no nosso campo), progressao, ataque, perdeu (acabou de perder a bola), defesa, ganhou (acabou de ganhar a bola) ou todas.\n"
       "forma F, uma destas:"); for (int i = 0; i < motor_formas(); i++) p_(" %s", motor_forma_nome(i));
    p_("\nestilo E, um destes: equilibrado posse contra_ataque pressao_alta direto pelos_lados bloco_baixo vertical\nmentalidade M: muito_defensiva defensiva equilibrada ofensiva muito_ofensiva\npressao 0 a 100\nliberdade L: posicional hibrido aposicional\n"
       "coletiva FASE CHAVE VALOR, com estas chaves:"); for (int i = 0; i < MC_N; i++) { p_(" %s (%s, %d a %d", motor_mc[i].chave, motor_mc[i].nome, motor_mc[i].min, motor_mc[i].max); if (motor_mc[i].diz && i != MC_APOS) for (int v = motor_mc[i].min; v <= motor_mc[i].max; v++) p_(", %d %s", v, motor_mc[i].diz[v]); if (i == MC_APOS) p_("; em ganhou 0 contra-atacar 1 acelerar 2 guardar a bola 3 usar a sobra 4 reorganizar; em perdeu 0 pressionar 1 voltar 2 proteger o gol 3 fechar o meio 4 retardar"); p_(")"); }
    p_("\npapel FASE JOGADOR NOME, um destes para os de linha:"); for (int i = 2; i < MOTOR_PAPEIS; i++) if (motor_papeis[i].nome[0]) p_("%s %s", i > 2 ? "," : "", motor_papeis[i].nome);
    p_("\nlugar FASE JOGADOR FRENTE LADO: frente de 3 (nosso gol) a 97, lado de 3 (esquerda) a 101 (direita)\nlivre FASE JOGADOR 0 ou 1: 0 posicional, guarda o lugar; 1 aposicional, pode trocar\ngrupo FASE JOGADOR letras de A a D juntas, ou nenhum: s\xC3\xB3 troca com quem divide uma letra\n"
       "ordem FASE JOGADOR CHAVE VALOR, de -3 (nunca) a 3 (sempre), 0 deixa com o papel:"); for (int i = 0; i < MO_N; i++) p_(" %s", motor_mo[i].chave);
    p_("\nmarca FASE JOGADOR ADVERS\xC3\x81RIO: marca\xC3\xA7\xC3\xA3o individual em um advers\xC3\xA1rio de 1 a 10, ou ninguem\n"
       "zona FASE N 0 ou 1: onde o time pressiona, N de 1 a 9; 1 2 3 perto do nosso gol, 4 5 6 no meio, 7 8 9 perto do gol deles, sempre esquerda, meio, direita\n"
       "gatilho FASE CHAVE 0 ou 1, o que dispara a press\xC3\xA3o: recuo goleiro costas dominio isolado lateral perda\nfim_pressao FASE CHAVE 0 ou 1: escapou linhas cansou campo\nfim_transicao perdeu ou ganhou CHAVE 0 ou 1: campo arrumou recuou\n"
       "regra N se CONDI\xC3\x87\xC3\x83O VALOR entao mentalidade PASSOS prioridade P: N de 1 a 8; condi\xC3\xA7\xC3\xB5" "es perdendo, ganhando (gols), minuto, antes (minuto), expulso_nosso, expulso_deles, cansado (f\xC3\xB4lego); passos de -2 a 2. Tamb\xC3\xA9m vale entao coletiva CHAVE QUANTO, de -100 a 100\n"
       "Exemplo: coletiva defesa linha 60\nExemplo: regra 1 se perdendo 1 e minuto 75 entao mentalidade 1 prioridade 50\n"
       "\nMexa s\xC3\xB3 no que tem motivo nos dados, e n\xC3\xA3o repita o que j\xC3\xA1 est\xC3\xA1 assim. Mudan\xC3\xA7" "a de lugar pequena n\xC3\xA3o vale a pena. Responda com estas linhas, sempre come\xC3\xA7" "ando pelo RESUMO:\n"
       "RESUMO: a ideia geral, at\xC3\xA9 220 letras\nPROBLEMA: um problema que voc\xC3\xAA viu e o dado que prova, at\xC3\xA9 150 letras (no m\xC3\xA1ximo tr\xC3\xAAs linhas; nenhuma se n\xC3\xA3o houver)\n"
       "MUDA: a mudan\xC3\xA7" "a escrita como acima | por qu\xC3\xAA, com o dado que prova, at\xC3\xA9 140 letras\nTROCA: sai JOGADOR entra BANCO | por qu\xC3\xAA, at\xC3\xA9 140 letras (s\xC3\xB3 se valer a pena; jogador de 0 a 10, banco de 11 a 22)\n");
}

/* ---- a resposta ---- */
static const char *nome_(int t, int i) { return quem(t ? !a_.t : a_.t, i); }
static void limpa(const char *s, char *o, size_t cap) {         /* só o que as letras do jogo têm, sem partir uma ao cortar */
    size_t k = 0; while (*s == ' ' || *s == '|' || *s == '-') s++;
    while (*s && k + 3 < cap) {
        const uint8_t c = (uint8_t)*s;
        if (c < 0x80) { if (c >= 32 && !strchr("*`#\"\\", c) && !(c == ' ' && k && o[k - 1] == ' ')) o[k++] = (char)c; s++; }
        else if (c == 0xC3 && s[1]) { o[k++] = s[0]; o[k++] = s[1]; s += 2; }
        else { if (c == 0xE2 && (uint8_t)s[1] == 0x80 && ((uint8_t)s[2] == 0x93 || (uint8_t)s[2] == 0x94) && k) { while (k && o[k - 1] == ' ') k--; o[k++] = ','; } s++; while (((uint8_t)*s & 0xC0) == 0x80) s++; }
    }
    if (*s) while (k && o[k - 1] != ' ' && o[k - 1] != '.') k--;
    while (k && o[k - 1] == ' ') k--;
    o[k] = 0;
}
static char bruto[4000];                /* a última resposta como veio, para os testes */
static int vaga_[2], quem_[11]; static MotorPlano base_;       /* os times e o plano para os quais a proposta foi escrita */
static MotorPlano agora_(void) { MotorPlano p = *fds_motor_plano(a_.t, a_.k); memcpy(p.r, fds_motor_plano(a_.t, 0)->r, sizeof p.r); return p; }
static void marca_base(void) { base_ = agora_(); vaga_[0] = slot(0); vaga_[1] = slot(1); for (int i = 0; i < 11; i++) quem_[i] = fds_escala(a_.t, i); }
static void entende(char *t) {
    snprintf(bruto, sizeof bruto, "%s", t);
    MotorPlano p = agora_(), q; char e[160]; int saiu = 0;
    a_.n = a_.nprob = a_.fora = 0; a_.resumo[0] = 0;
    for (char *l = t, *f; l; l = f) {
        char *d; f = strchr(l, '\n'); if (f) *f++ = 0;
        l += strspn(l, " *-#\r\xEF\xBB\xBF"); d = strchr(l, ':'); if (!d) continue;
        d++; d += strspn(d, " *`");
        if (!_strnicmp(l, "RESUMO", 6)) { if (!a_.resumo[0]) limpa(d, a_.resumo, sizeof a_.resumo); continue; }
        if (!strncmp(l, "PROBLEMA", 8)) { if (a_.nprob < 3) { limpa(d, a_.prob[a_.nprob], sizeof a_.prob[0]); a_.nprob += a_.prob[a_.nprob][0] != 0; } continue; }
        if (strncmp(l, "MUDA", 4) && strncmp(l, "TROCA", 5)) continue;
        {
            MiaItem *i = &a_.i[a_.n]; char *m = strchr(d, '|'); if (a_.n >= MIA_ITENS) { a_.fora++; continue; }
            memset(i, 0, sizeof *i); i->usa = 1; if (m) { *m = 0; limpa(m + 1, i->motivo, sizeof i->motivo); }
            for (char *x = d; *x; x++) if (*x == '"' || *x == '\\') *x = '\'';
            for (size_t n = strlen(d); n && strchr(" *`\r.", d[n - 1]); ) d[--n] = 0;
            if (*l == 'T') {
                int s = -1, v = -1; if (sscanf(d, "sai %d entra %d", &s, &v) != 2 || s < 0 || s > 10 || v < 11 || v > 22 || saiu >> s & 1 || saiu >> v & 1 || fds_escala_fora(a_.t, s) || fds_escala_fora(a_.t, v)) { a_.fora++; continue; }
                saiu |= 1 << s | 1 << v; i->sai = (uint8_t)s; i->entra = (uint8_t)v; i->vsai = (uint8_t)fds_escala(a_.t, s); i->ventra = (uint8_t)fds_escala(a_.t, v); snprintf(i->texto, sizeof i->texto, "Entra %s no lugar de %s", quem(a_.t, v), quem(a_.t, s)); a_.n++; continue;
            }
            q = p; if (strlen(d) >= sizeof i->linha || !motor_plano_linha(&q, d, e, sizeof e) || !motor_plano_difere(&p, &q, NULL, NULL)) { a_.fora++; continue; }
            strcpy(i->linha, d); motor_linha_diz(&p, d, nome_, i->texto, sizeof i->texto); if (!i->texto[0]) { a_.fora++; continue; }
            p = q; a_.n++;
        }
    }
    if (!a_.resumo[0]) { if (a_.n || a_.nprob) strcpy(a_.resumo, "Estas s\xC3\xA3o as mudan\xC3\xA7" "as que ele faria."); else { strcpy(a_.resumo, "Ele respondeu algo que o jogo n\xC3\xA3o entendeu. Tente de novo."); estado(MIA_FALHOU); return; } }
    estado(MIA_PRONTA);
}

/* ---- */
int motor_ia_pede(int t, int k, int pedido) {
    if (ia_estado() != IA_LIVRE || a_.estado == MIA_PENSA || pedido < 0 || pedido >= MIA_PEDIDOS || k < 0 || k >= MOTOR_ATALHOS) return 0;
    if (!(pg = malloc(PMAX))) return 0;
    memset(&a_, 0, sizeof a_); a_.t = t & 1; a_.k = k; a_.pedido = pedido; marca_base(); pn = 0; pergunta(a_.t, k, pedido);
    if (ia_pede(pg)) { minha = ia_vez(); estado(MIA_PENSA); }
    free(pg); pg = NULL; return a_.estado == MIA_PENSA;
}
void motor_ia_recusa(void) { if (a_.estado == MIA_PENSA && ia_vez() == minha) ia_cancela(); memset(&a_, 0, sizeof a_); mudou = 1; }
void motor_ia_liga(int i) { if (i >= 0 && i < a_.n) { a_.i[i].usa ^= 1; mudou = 1; } }
int motor_ia_aplica(char *diz, int cap, int *oque) {
    char e[160]; int n = 0, espera = 0, nao = 0; MotorPlano agora; int outros = 0; *oque = 0; if (a_.estado != MIA_PRONTA) return 0;
    agora = agora_(); for (int i = 0; i < 11; i++) outros |= quem_[i] != fds_escala(a_.t, i);
    if (outros || slot(0) != vaga_[0] || slot(1) != vaga_[1] || motor_plano_difere(&base_, &agora, NULL, NULL)) {
        snprintf(diz, (size_t)cap, "A t\xC3\xA1tica ou a escala\xC3\xA7\xC3\xA3o mudou depois do pedido. Pe\xC3\xA7" "a de novo."); memset(&a_, 0, sizeof a_); mudou = 1; return 0;
    }
    for (int i = 0; i < a_.n; i++) if (a_.i[i].usa) {
        const MiaItem *x = &a_.i[i]; int ok = 0;
        if (x->entra) { int r = 2; if (fds_escala(a_.t, x->sai) == x->vsai && fds_escala(a_.t, x->entra) == x->ventra && fds_escala_pedida(a_.t, x->sai) < 0 && fds_escala_pedida(a_.t, x->entra) < 0) r = fds_escala_troca(a_.t, x->sai, x->entra); ok = !r || r == 3; espera |= r == 3; }
        else { MotorPlano *p = fds_motor_plano(a_.t, strncmp(x->linha, "regra", 5) ? a_.k : 0); ok = motor_plano_linha(p, x->linha, e, sizeof e); }
        if (ok) { n++; *oque |= x->entra ? MIA_TROCA : strncmp(x->linha, "regra", 5) ? MIA_PLANO : MIA_REGRA; } else nao++;
    }
    if (*oque & MIA_PLANO && a_.k) memset(fds_motor_seta(a_.t, a_.k), 0, sizeof(MotorAtalho));  /* o atalho passa a ser o plano que ele mudou */
    snprintf(diz, (size_t)cap, "%d mudan\xC3\xA7" "a%s feita%s%s%s", n, n == 1 ? "" : "s", n == 1 ? "" : "s", espera ? ". A troca entra na pr\xC3\xB3xima bola parada" : "", nao ? ". Uma parte n\xC3\xA3o valia mais" : "");
    memset(&a_, 0, sizeof a_); mudou = 1; return n;
}
static void quadro(void) {
    if (a_.estado != MIA_PENSA) return;
    if (ia_vez() != minha) { strcpy(a_.resumo, "O pedido foi interrompido por outro relat\xC3\xB3rio. Pe\xC3\xA7" "a de novo."); estado(MIA_FALHOU); return; }
    if (ia_estado() == IA_PRONTA) { char *r = ia_resposta(); if (r) { entende(r); free(r); } }
    if (a_.estado == MIA_PENSA && (ia_estado() == IA_FALHOU || ia_estado() == IA_LIVRE)) { ia_cancela(); strcpy(a_.resumo, "N\xC3\xA3o deu para falar com o ChatGPT nem com o Claude agora."); estado(MIA_FALHOU); }
}
static void zera(void) { if (a_.estado) motor_ia_recusa(); }
/* auxiliar | auxiliar pede <time> <plano> <pedido> | item <i> | liga <i> | aplica | recusa | pergunta <t> <k> <pedido> <de> | entende <t> <k> <linhas separadas por //> */
static int comando(const char *a, char *r, int cap) {
    int t, k, i, n = 0; const size_t c = (size_t)cap; if (strncmp(a, "auxiliar", 8)) return 0; a += 8; while (*a == ' ') a++;
    if (sscanf(a, "pede %d %d %d", &t, &k, &i) == 3) return snprintf(r, c, "{\"ok\":%d}", motor_ia_pede(t, k, i));
    if (sscanf(a, "item %d", &i) == 1 && i >= 0 && i < a_.n) return snprintf(r, c, "{\"usa\":%d,\"linha\":\"%s\",\"texto\":\"%s\",\"motivo\":\"%s\"}", a_.i[i].usa, a_.i[i].linha, a_.i[i].texto, a_.i[i].motivo);
    if (sscanf(a, "liga %d", &i) == 1) { motor_ia_liga(i); return snprintf(r, c, "{\"ok\":1}"); }
    if (!strncmp(a, "aplica", 6)) { char d[160] = ""; t = a_.t; k = a_.k; n = motor_ia_aplica(d, sizeof d, &i); if (i & MIA_PLANO) fds_motor_guarda(t, k); if (i & MIA_REGRA) fds_motor_guarda(t, 0); return snprintf(r, c, "{\"feitas\":%d,\"diz\":\"%s\"}", n, d); }
    if (!strncmp(a, "recusa", 6)) { motor_ia_recusa(); return snprintf(r, c, "{\"ok\":1}"); }
    {
        int de; if (sscanf(a, "pergunta %d %d %d %d", &t, &k, &i, &de) == 4 && k >= 0 && k < MOTOR_ATALHOS && i >= 0 && i < MIA_PEDIDOS && de >= 0 && (pg = malloc(PMAX)) != NULL) {
            pn = 0; pergunta(t & 1, k, i); n = snprintf(r, c, "{\"tam\":%d,\"txt\":\"", (int)pn);
            for (size_t j = (size_t)de; j < pn && n < cap - 8 && j < (size_t)de + 700; j++) { if (pg[j] == '\n') { r[n++] = '\\'; r[n++] = 'n'; } else if (pg[j] != '"' && pg[j] != '\\') r[n++] = pg[j]; }
            free(pg); pg = NULL; return n + snprintf(r + n, c - (size_t)n, "\"}");
        }
    }
    if (sscanf(a, "bruto %d", &i) == 1) {
        const size_t tam = strlen(bruto); n = snprintf(r, c, "{\"tam\":%d,\"txt\":\"", (int)tam);
        for (size_t j = i < 0 ? 0 : (size_t)i; j < tam && n < cap - 8 && j < (size_t)i + 700; j++) { if (bruto[j] == '\n') { r[n++] = '\\'; r[n++] = 'n'; } else if (bruto[j] != '"' && bruto[j] != '\\' && bruto[j] != '\r') r[n++] = bruto[j]; }
        return n + snprintf(r + n, c - (size_t)n, "\"}");
    }
    if (sscanf(a, "entende %d %d %n", &t, &k, &n) >= 2 && n && k >= 0 && k < MOTOR_ATALHOS) { char *b = malloc(strlen(a + n) + 1), *q; if (!b) return 0; strcpy(b, a + n); while ((q = strstr(b, "//")) != NULL) { q[0] = '\n'; q[1] = ' '; } motor_ia_recusa(); a_.t = t & 1; a_.k = k; marca_base(); entende(b); free(b); }
    return snprintf(r, c, "{\"estado\":%d,\"time\":%d,\"plano\":%d,\"itens\":%d,\"problemas\":%d,\"fora\":%d,\"resumo\":\"%s\"}", a_.estado, a_.t, a_.k, a_.n, a_.nprob, a_.fora, a_.resumo);
}
const FdsModulo fds_motor_ia_mod = { "motor-auxiliar", NULL, quadro, zera, comando };
