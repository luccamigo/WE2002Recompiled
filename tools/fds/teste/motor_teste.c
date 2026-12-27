/* Prova o motor tático fora do jogo: regras do plano, cenários montados e partidas num campo de prova.
 *   cl /utf-8 /std:c11 /O2 /Itools/fds/plugin tools/fds/teste/motor_teste.c tools/fds/plugin/motor_plano.c tools/fds/plugin/motor_decide.c
 *   motor_teste                          todos os testes
 *   motor_teste partida <estiloA> <estiloB> [liberdadeA liberdadeB formaA formaB semente segundos qualidadeA qualidadeB]
 *   motor_teste cena <nome> <saida.json> [segundos]       um cenário repetível, para ver no laboratório (tools/fds/laboratorio)
 * O campo de prova só imita o que o motor precisa: gente que corre até o destino e bola que rola. Não é o jogo. */
#include "motor.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int ok, ruim;
#define DEVE(c, ...) do { if (c) ok++; else { ruim++; printf("FALHOU %s:%d  ", __func__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static MotorPlano A, B; static Motor M; static MotorCampo C;
static uint32_t sem = 7; static float ale(void) { sem ^= sem << 13; sem ^= sem >> 17; sem ^= sem << 5; return (float)(sem & 0xFFFF) / 65535.f; }

/* ---- filme ---- o que cada um queria a cada 0,2 s, no formato que o laboratório mostra */
static FILE *filme; static float filme_t, filme_vez; static int filme_n, filme_log;
static void passo(float dt) {
    motor_passo(&M, &C, dt); if (!filme) return; filme_t += dt; if ((filme_vez -= dt) > 0) return; filme_vez = .2f;
    fprintf(filme, "%s{\"t\":%.2f,\"f\":[\"%s\",\"%s\"],\"b\":[%.1f,%.1f],\"d\":[%d,%d],\"j\":[", filme_n++ ? ",\n" : "", filme_t, motor_fase_chave[M.t[0].fase], motor_fase_chave[M.t[1].fase], C.bx, C.by, C.dono_t, C.dono_i);
    for (int k = 0; k < 2; k++) for (int i = 0; i < 11; i++) {
        const MotorJog *j = &C.j[k][i]; const MotorTime *m = &M.t[k]; const float f = C.frente[k]; fprintf(filme, "%s", i ? "," : k ? "],[" : "["); if (!j->ativo) { fprintf(filme, "null"); continue; }
        fprintf(filme, "[%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,\"%s\",%.2f,%d,%d]", j->x, j->y, f * m->alvo[i][0], f * m->alvo[i][1], f * m->ref[i][0], f * m->ref[i][1], motor_ob_nome[m->ob[i]], m->util[i], m->casa[i], m->corre[i]);
    }
    fprintf(filme, "]],\"n\":["); if (filme_log < M.log_n - MOTOR_LOG) filme_log = M.log_n - MOTOR_LOG;
    for (int v = 0; filme_log < M.log_n; filme_log++) { const MotorNota *n = &M.log[filme_log % MOTOR_LOG]; if (n->jog >= 0) fprintf(filme, "%s[%.1f,%d,%d,\"%s\",%.2f,\"%s\",%.2f,\"%s\"]", v++ ? "," : "", n->t, n->time, n->jog, motor_ob_nome[n->ob], n->u, n->ob == OB_BOLA ? motor_jb_nome[n->ob2] : motor_ob_nome[n->ob2], n->u2, n->por ? n->por : ""); }
    fprintf(filme, "]}");
}
static void campo(void) {       /* os dois times nas casas da defesa, bola no meio */
    memset(&C, 0, sizeof C); C.frente[0] = 1; C.frente[1] = -1; C.viva = 1; C.dono_t = C.dono_i = C.ult_t = C.passe_i = -1; C.qualidade[0] = C.qualidade[1] = 1;
    for (int t = 0; t < 2; t++) for (int i = 0; i < 11; i++) {
        MotorJog *j = &C.j[t][i]; const MotorFase *f = &(t ? &B : &A)->f[MF_DEFESA]; j->ativo = 1; j->gas = 1; for (int n = 0; n < MN_N; n++) j->n[n] = .7f;
        j->x = C.frente[t] * (i ? f->x[i - 1] - 50.f : -48); j->y = C.frente[t] * (i ? (f->y[i - 1] - 52) * .615f : 0);
    }
}
static void plano(int ea, int eb) { motor_plano_novo(&A, "A", 1, NULL, ea, 2, 50, 0); motor_plano_novo(&B, "B", 0, NULL, eb, 2, 50, 0); }
static void comeca(void) { M.plano[0] = &A; M.plano[1] = &B; motor_zera(&M, 99); }
static void leva(float seg) {   /* todo mundo anda para onde o motor manda; a bola fica com quem está */
    for (float t = 0; t < seg; t += 1 / 30.f) {
        passo(1 / 30.f);
        for (int k = 0; k < 2; k++) for (int i = 0; i < 11; i++) {
            MotorJog *j = &C.j[k][i]; const MotorTime *m = &M.t[k]; float dx, dy, d, v; if (!j->ativo || j->humano || (C.dono_t == k && C.dono_i == i)) { j->vx = j->vy = 0; continue; }
            dx = C.frente[k] * m->alvo[i][0] - j->x; dy = C.frente[k] * m->alvo[i][1] - j->y; d = sqrtf(dx * dx + dy * dy); v = m->corre[i] ? 7.2f : 4.2f; if (d < .3f) { j->vx = j->vy = 0; continue; } if (v > d * 3) v = d * 3;
            j->vx += (dx / d * v - j->vx) * .2f; j->vy += (dy / d * v - j->vy) * .2f; j->x += j->vx / 30; j->y += j->vy / 30;
        }
        if (C.dono_t >= 0) { C.bx = C.j[C.dono_t][C.dono_i].x; C.by = C.j[C.dono_t][C.dono_i].y; }
    }
}
static void bola(int t, int i, float x, float y) { C.dono_t = t; C.dono_i = i; C.ult_t = t; C.j[t][i].x = C.bx = x; C.j[t][i].y = C.by = y; C.j[t][i].vx = C.j[t][i].vy = 0; }
static int conta(int t, int ob) { int n = 0; for (int i = 1; i < 11; i++) n += M.t[t].ob[i] == ob; return n; }

/* ---- plano ---- */
static MotorPlano lido; static int erros; static char prim[200];
static void rele(void *u, const char *l) { char e[120]; (void)u; if (!motor_plano_linha(&lido, l, e, sizeof e)) { if (!erros++) snprintf(prim, sizeof prim, "%s -> %s", l, e); } }
static void t_plano(void) {
    for (int i = 0; i < MOTOR_PAPEIS_PRONTOS; i++) DEVE(memchr(motor_papeis[i].nome, 0, sizeof motor_papeis[i].nome) != NULL, "o nome do papel %d não cabe", i);
    char e[160]; MotorPlano q, s;
    for (int f = 0; f < motor_formas(); f++) for (int k = 0; k < motor_estilos(); k++) for (int m = 0; m < 5; m++) for (int l = 0; l < 3; l++) for (int p = 0; p <= 100; p += 25) { motor_plano_novo(&q, "x", f, NULL, k, m, p, l); if (!motor_plano_ok(&q)) { DEVE(0, "gerado inválido %d %d %d %d", f, k, m, p); return; } }
    ok++;
    plano(3, 0); A.modo = MM_AVANCADO;
    { static const char *const L[] = { "coletiva defesa linha 80 obrigatoria", "papel ataque 10 Falso nove", "lugar saida 3 25 10", "livre todas 9 1", "livre todas 8 1", "grupo progressao 8 AB", "troca ataque 9 8 10", "marca defesa 1 10", "ordem ataque 5 infiltrar 3", "ordem ataque 6 avancar -3",
        "gatilho defesa goleiro 0", "zona defesa 9 1", "zona defesa 1 0", "fim_pressao defesa campo 1", "fim_transicao ganhou recuou 0", "regra 1 se perdendo 1 e minuto 75 entao mentalidade 2 prioridade 5", "regra 2 se fase defesa entao coletiva pressao 20 prioridade 1", "regra 3 se linha_alta 0 entao estilo direto prioridade 2" };
      for (int i = 0; i < (int)(sizeof L / sizeof *L); i++) DEVE(motor_plano_linha(&A, L[i], e, sizeof e), "%s: %s", L[i], e); }
    DEVE(motor_plano_ok(&A), "plano mexido inválido"); DEVE(A.f[MF_DEFESA].zonas[1] == 1 && !(A.f[MF_DEFESA].zonas[0] & 1), "zonas");
    motor_plano_novo(&lido, "vazio", 0, NULL, 0, 2, 50, 0); erros = 0; motor_plano_texto(&A, rele, NULL); DEVE(!erros, "texto recusado: %s", prim); DEVE(!motor_plano_difere(&A, &lido, NULL, NULL), "ida e volta em texto difere em %d", motor_plano_difere(&A, &lido, NULL, NULL));
    motor_plano_novo(&lido, "A", 1, NULL, 3, 2, 50, 0); q = lido; erros = 0; motor_plano_difere(&q, &A, rele, NULL); DEVE(!erros && !motor_plano_difere(&A, &lido, NULL, NULL), "aplicar a diferença não chega no mesmo plano");
    { static const char *const R[] = { "coletiva defesa linha 101", "coletiva nada linha 50", "coletiva defesa nada 50", "papel ataque 10 Goleiro tradicional", "papel ataque 0 Falso nove", "papel ataque 3 Inventado", "lugar saida 11 10 10", "lugar saida 1 200 10", "ordem ataque 5 voar 3", "ordem ataque 5 infiltrar 9",
        "regra 9 nenhuma", "regra 1 se perdendo 1", "regra 1 se perdendo x entao mentalidade 1", "troca ataque 3 3", "apaga tudo agora ja", "", "gatilho defesa nada 1", "zona defesa 10 1" };
      q = A; for (int i = 0; i < (int)(sizeof R / sizeof *R); i++) DEVE(!motor_plano_linha(&A, R[i], e, sizeof e) && e[0], "aceitou '%s'", R[i]); DEVE(!memcmp(&q, &A, sizeof q), "linha recusada mudou o plano"); }
    /* simples e avançado são o mesmo plano: mudar o simples não apaga o que foi mexido à mão */
    motor_plano_novo(&q, "q", 1, NULL, 0, 2, 50, 1); s = q; motor_plano_linha(&q, "coletiva defesa linha 90", e, sizeof e); motor_plano_linha(&q, "mentalidade ofensiva", e, sizeof e); motor_plano_linha(&s, "mentalidade ofensiva", e, sizeof e);
    DEVE(q.f[MF_DEFESA].c[MC_LINHA] == 90, "mudar a mentalidade apagou a linha"); DEVE(q.f[MF_ATAQUE].c[MC_PARTICIPA] == s.f[MF_ATAQUE].c[MC_PARTICIPA] && q.f[MF_ATAQUE].c[MC_PARTICIPA] > 50, "o resto não acompanhou");
    { MotorPlano n; motor_plano_novo(&n, "q", 1, NULL, 0, 3, 50, 1); DEVE(!memcmp(n.f, s.f, sizeof n.f), "simples mudado e simples novo diferem"); }
    { uint8_t *b = (uint8_t *)&q; int passou = 0; for (int i = 0; i < 20000; i++) { MotorPlano z = q; ((uint8_t *)&z)[(size_t)(ale() * (sizeof z - 1))] = (uint8_t)(ale() * 255); if (motor_plano_ok(&z)) { passou++; M.plano[0] = &z; M.plano[1] = &B; motor_zera(&M, 3); campo(); bola(0, 5, 0, 0); motor_passo(&M, &C, .03f); motor_passo(&M, &C, .2f); } } (void)b; DEVE(passou > 1000, "arquivo estragado: só %d aceitos", passou); }
}
/* ---- fases ---- */
/* ---- textos e lugares ---- */
static const char *nome_(int t, int i) { static char n[2][16]; snprintf(n[t & 1], 16, "%s%d", t ? "Rival" : "Jogador", i); return n[t & 1]; }
static int mudas_, curtas; static void diz_(void *u, const char *l) { char o[160], c[24]; (void)u; memset(c, '#', sizeof c); motor_linha_diz(&A, l, nome_, o, sizeof o); if (!o[0]) { if (!mudas_++) printf("  sem texto: %s\n", l); }
    motor_linha_diz(&A, l, nome_, c, 20); if (c[20] != '#' || !memchr(c, 0, 20)) curtas++; }
static void t_textos(void) {
    MotorPlano q; char o[160]; int fora = 0, iguais = 1;
    plano(0, 0); mudas_ = curtas = 0;
    for (int f = 0; f < motor_formas(); f++) for (int e = 0; e < motor_estilos(); e++) { motor_plano_novo(&q, "Outro", f, NULL, e, 3, 80, 2); motor_plano_difere(&A, &q, diz_, NULL); motor_plano_texto(&q, diz_, NULL); }
    DEVE(!mudas_, "toda mudan\xC3\xA7" "a aceita tem um texto para o t\xC3\xA9" "cnico (%d sem texto)", mudas_); DEVE(!curtas, "texto cortado n\xC3\xA3o passa do espa\xC3\xA7o (%d)", curtas);
    motor_linha_diz(&A, "papel defesa 3 inexistente", nome_, o, sizeof o); DEVE(!o[0], "linha recusada n\xC3\xA3o vira texto");
    motor_linha_diz(&A, "marca defesa 2 9", nome_, o, sizeof o); DEVE(strstr(o, "Jogador2") && strstr(o, "Rival9"), "marca\xC3\xA7\xC3\xA3o diz os dois nomes: %s", o);
    q = A; motor_fase_lugares(&q.f[MF_ATAQUE], MF_ATAQUE, motor_forma_casas(3));
    for (int i = 0; i < 10; i++) { if (q.f[MF_ATAQUE].x[i] > 100 || q.f[MF_ATAQUE].y[i] > 104) fora++; if (q.f[MF_ATAQUE].x[i] != A.f[MF_ATAQUE].x[i] || q.f[MF_ATAQUE].y[i] != A.f[MF_ATAQUE].y[i]) iguais = 0; }
    DEVE(!fora && !iguais && motor_plano_ok(&q), "lugares de uma fase saem de outro desenho, dentro do campo"); memcpy(q.f[MF_ATAQUE].x, A.f[MF_ATAQUE].x, 20); DEVE(!memcmp(&q, &A, sizeof q), "e s\xC3\xB3 os lugares dessa fase mudam");
}

static void t_fases(void) {
    int trocas = 0, f; float x0[11][2], pulo = 0;
    plano(0, 0); campo(); comeca(); bola(0, 2, -35, 0); leva(2); DEVE(M.t[0].fase == MF_SAIDA && M.t[1].fase == MF_DEFESA, "saída: %d %d", M.t[0].fase, M.t[1].fase);
    bola(0, 6, 0, 0); leva(1); DEVE(M.t[0].fase == MF_PROGRIDE, "progressão: %d", M.t[0].fase);
    bola(0, 9, 30, 5); leva(1); DEVE(M.t[0].fase == MF_ATAQUE, "ataque: %d", M.t[0].fase);
    f = M.t[0].fase; for (int k = 0; k < 40; k++) { bola(0, 9, 17 + (k & 1 ? 1.8f : -1.8f), 5); leva(.3f); if (M.t[0].fase != f) { trocas++; f = M.t[0].fase; } } DEVE(!trocas, "fase oscilou %d vezes na divisa", trocas);
    bola(1, 3, 17, 5); leva(.1f); DEVE(M.t[0].fase == MF_ATAQUE, "a posse virou sem confirmar");
    memcpy(x0, M.t[0].ref, sizeof x0); for (int k = 0; k < 30; k++) { leva(1 / 30.f); for (int i = 1; i < 11; i++) { const float d = hypotf(M.t[0].ref[i][0] - x0[i][0], M.t[0].ref[i][1] - x0[i][1]); if (d > pulo) pulo = d; } memcpy(x0, M.t[0].ref, sizeof x0); }
    DEVE(M.t[0].fase == MF_PERDEU && M.t[1].fase == MF_GANHOU, "transições: %d %d", M.t[0].fase, M.t[1].fase); DEVE(pulo < 2, "a referência saltou %.1f m", pulo);
    leva(12); DEVE(M.t[0].fase == MF_DEFESA && M.t[1].fase < MF_PERDEU, "fim da transição: %d %d", M.t[0].fase, M.t[1].fase);
    C.viva = 0; bola(0, 5, 0, 0); leva(.2f); DEVE(M.t[0].fase == MF_PROGRIDE, "bola parada não é transição: %d", M.t[0].fase);
}
/* cada fase com o seu desenho, e o time chega nele */
static void t_formas(void) {
    char e[99]; float s = 0;
    plano(0, 0); motor_plano_linha(&A, "lugar progressao 1 80 90", e, 99); motor_plano_linha(&A, "lugar defesa 1 20 40", e, 99); campo(); comeca(); bola(0, 6, 0, 0); leva(8);
    { const float y = M.t[0].ref[1][1]; bola(1, 6, 0, 0); leva(14); DEVE(M.t[0].fase == MF_DEFESA && y > 15 && M.t[0].ref[1][1] < 2, "fases com lugares iguais: %.1f %.1f", y, M.t[0].ref[1][1]); }
    for (int i = 1; i < 11; i++) if (M.t[0].ob[i] == OB_REFERENCIA || M.t[0].ob[i] == OB_RECOMPOR) { const float d = hypotf(C.j[0][i].x - M.t[0].ref[i][0], C.j[0][i].y - M.t[0].ref[i][1]); if (d > s) s = d; } DEVE(s < 3, "longe da referência: %.1f m", s);
    /* as referências andam com a bola */
    { const float a = M.t[0].ref[5][0], b = M.t[0].ref[5][1]; bola(1, 6, -20, 20); leva(6); DEVE(M.t[0].ref[5][0] < a - 5 && M.t[0].ref[5][1] > b + 2, "a referência não acompanhou a bola"); }
}
/* posicional e aposicional */
static int fora_de_casa(void) { int n = 0; for (int i = 1; i < 11; i++) n += M.t[0].casa[i] != i; return n; }
static void poe(int a, int b) { const float *r = M.t[0].ref[b]; C.j[0][a].x = r[0]; C.j[0][a].y = r[1]; }
static void cruza(int a, int b, float seg) { for (float t = 0; t < seg; t += .1f) { poe(a, b); poe(b, a); leva(.1f); } }
static void t_trocas(void) {
    char e[99];
    plano(0, 0); campo(); comeca(); bola(0, 5, 0, 0); leva(6); cruza(8, 10, 3); DEVE(!fora_de_casa(), "posicionais trocaram de casa"); leva(5);
    { float d = 0; for (int k = 0; k < 40; k++) { leva(.25f); d += hypotf(M.t[0].alvo[8][0] - M.t[0].ref[8][0], M.t[0].alvo[8][1] - M.t[0].ref[8][1]) / 40; } DEVE(d < 8, "posicional não voltou: %.1f m", d); }
    plano(0, 0); for (int i = 8; i <= 10; i++) { char l[60]; snprintf(l, 60, "livre todas %d 1", i); motor_plano_linha(&A, l, e, 99); }
    campo(); comeca(); bola(0, 5, 0, 0); leva(6); cruza(8, 10, 1.5f); DEVE(M.t[0].casa[8] == 10 && M.t[0].casa[10] == 8, "aposicionais não trocaram: %d %d", M.t[0].casa[8], M.t[0].casa[10]);
    for (int i = 1; i < 8; i++) DEVE(M.t[0].casa[i] == i, "a troca empurrou o posicional %d", i);
    cruza(9, 7, 3); DEVE(M.t[0].casa[7] == 7, "trocou com posicional");
    /* ao entrar numa fase que não deixa, desfaz */
    for (int f = 0; f < MF_N; f++) if (f == MF_DEFESA || f == MF_PERDEU) memset(A.f[f].livre, 0, 10); bola(1, 5, 0, 0); leva(1); DEVE(!fora_de_casa(), "a fase sem rotação manteve a troca");
    plano(0, 0); for (int i = 8; i <= 10; i++) { char l[60]; snprintf(l, 60, "livre todas %d 1", i); motor_plano_linha(&A, l, e, 99); } motor_plano_linha(&A, "grupo todas 8 A", e, 99); motor_plano_linha(&A, "grupo todas 9 A", e, 99); motor_plano_linha(&A, "grupo todas 10 B", e, 99);
    campo(); comeca(); bola(0, 5, 0, 0); leva(6); cruza(8, 10, 2); DEVE(!fora_de_casa(), "grupos diferentes trocaram"); cruza(8, 9, 2); DEVE(M.t[0].casa[8] == 9, "o mesmo grupo não trocou");
    motor_plano_linha(&A, "troca todas 8 10", e, 99); DEVE(!motor_pode_trocar(&A.f[0], 7, 8) && motor_pode_trocar(&A.f[0], 7, 9), "permissão individual não manda no grupo");
    DEVE(M.t[0].m.trocas_ruins == 0, "houve troca proibida");
}
/* você no comando: ninguém dá ordem a ele, e o buraco dele é coberto */
static void t_humano(void) {
    int cobre = 0; plano(0, 0); campo(); comeca(); bola(1, 6, -8, 8); leva(10);
    C.j[0][2].humano = 1; C.j[0][2].x = 20; C.j[0][2].y = -25; for (int k = 0; k < 40 && !cobre; k++) { leva(.1f); for (int i = 1; i < 11; i++) cobre |= M.t[0].cobre[i] == 2; }
    DEVE(cobre, "ninguém cobriu a casa do zagueiro que você tirou"); DEVE(M.t[0].ob[2] == OB_HUMANO, "deu ordem ao jogador do usuário");
    C.j[0][2].humano = 0; leva(.3f); DEVE(M.t[0].ob[2] != OB_HUMANO, "não retomou"); { const float d = hypotf(C.j[0][2].x - M.t[0].ref[2][0], C.j[0][2].y - M.t[0].ref[2][1]); leva(5); DEVE(hypotf(C.j[0][2].x - M.t[0].ref[2][0], C.j[0][2].y - M.t[0].ref[2][1]) < d * .5f, "não voltou para a função"); }
}
/* expulsão: 10 em campo, a casa vazia é coberta e ninguém quebra */
static void t_expulso(void) { int c = 0; plano(0, 0); campo(); comeca(); C.j[0][1].ativo = 0; bola(1, 6, -10, 8); for (int k = 0; k < 60; k++) { leva(.1f); for (int i = 2; i < 11; i++) c |= M.t[0].cobre[i] == 1; } DEVE(c, "a casa do expulso ficou vazia"); }
static void t_pressao(void) {
    int max = 0, n; char e[99]; plano(3, 0); campo(); comeca(); C.j[1][5].x = 25; C.j[1][5].y = 26; bola(1, 5, 25, 26); leva(5);
    C.j[0][8].x = 20; C.j[0][8].y = 20; leva(.6f); DEVE(M.t[0].pressiona, "não pressionou perto da lateral"); DEVE(M.t[0].press_por[0], "sem motivo");
    for (int k = 0; k < 20 && M.t[0].pressiona; k++) { leva(.1f); n = conta(0, OB_PRESSIONAR) + conta(0, OB_DOBRAR) + conta(0, OB_FECHAR); if (n > max) max = n; DEVE(conta(0, OB_PRESSIONAR) <= 1, "mais de um direto na bola"); }
    DEVE(max >= 2 && max <= (int)M.t[0].c[MC_QUANTOS], "participantes: %d de %d", max, (int)M.t[0].c[MC_QUANTOS]);
    { float corrida = 0, maior = 0; for (int k = 0; k < 900; k++) { leva(.03f); corrida = M.t[0].pressiona ? corrida + 1 / 30.f : 0; if (corrida > maior) maior = corrida; } DEVE(maior < M.t[0].c[MC_TEMPO] + .5f, "a pressão não acaba: %.1f s", maior); } DEVE(M.t[0].press_fim > 0, "não registrou o fim");
    /* bola longe escapa */
    plano(3, 0); campo(); comeca(); bola(1, 5, 25, 26); leva(4); C.j[0][8].x = 21; C.j[0][8].y = 22; leva(1); if (M.t[0].pressiona) { bola(1, 8, -10, -20); leva(.5f); DEVE(!M.t[0].pressiona, "seguiu pressionando depois da inversão"); DEVE(!strcmp(M.t[0].press_acabou, "a bola escapou"), "motivo: %s", M.t[0].press_acabou); } else DEVE(0, "nem pressionou");
    /* bloco baixo: fora da zona ninguém sai, só um contém */
    plano(6, 0); campo(); comeca(); bola(1, 5, 20, 26); leva(6); DEVE(!M.t[0].pressiona, "bloco baixo pressionou no campo deles"); DEVE(conta(0, OB_PRESSIONAR) + conta(0, OB_CONTER) <= 1, "gente demais na bola");
    /* sem gatilho nem intensidade, não */
    motor_plano_linha(&A, "coletiva todas pressao 0", e, 99); bola(1, 5, -20, 26); leva(3); DEVE(!M.t[0].pressiona, "pressionou com intensidade zero");
}
static void t_marcacao(void) {
    char e[99]; int v[11] = { 0 }; plano(0, 0); motor_plano_linha(&A, "coletiva todas marcacao 2", e, 99); motor_plano_linha(&A, "coletiva todas perseguicao 30", e, 99); motor_plano_linha(&A, "marca defesa 4 9", e, 99); campo(); comeca(); bola(1, 6, -5, 0);
    C.j[1][9].x = -25; C.j[1][9].y = -10; C.j[1][10].x = -25; C.j[1][10].y = 12; leva(12); DEVE(M.t[0].marca[4] == 9, "a marcação escolhida não vale: %d", M.t[0].marca[4]);
    for (int i = 1; i < 11; i++) if (M.t[0].marca[i] > 0) v[M.t[0].marca[i]]++; for (int i = 1; i < 11; i++) DEVE(v[i] < 2, "dois no mesmo homem %d", i);
    { const MotorJog *a = &C.j[0][4], *b = &C.j[1][9]; DEVE(hypotf(a->x - b->x, a->y - b->y) < 6, "longe do homem dele: %.1f", hypotf(a->x - b->x, a->y - b->y)); }
}
static void t_regras(void) {
    char e[160]; float l; plano(0, 0); campo(); comeca(); bola(1, 6, 0, 0); leva(8); l = M.t[0].c[MC_PRESSAO];
    motor_plano_linha(&A, "regra 1 se perdendo 1 entao coletiva pressao 30 prioridade 1", e, 160); motor_plano_linha(&A, "regra 2 se minuto 80 entao coletiva pressao -20 prioridade 9", e, 160); motor_plano_linha(&A, "regra 3 se expulso_nosso 1 entao mentalidade -2 prioridade 3", e, 160);
    C.placar[1] = 1; leva(1); DEVE(fabsf(M.t[0].c[MC_PRESSAO] - l) < 1, "a regra valeu na hora"); leva(4); DEVE(M.t[0].c[MC_PRESSAO] > l + 25, "perdendo não pressionou mais: %.0f", M.t[0].c[MC_PRESSAO]);
    C.minuto = 85; leva(5); DEVE(M.t[0].c[MC_PRESSAO] < l - 15, "a prioridade maior não mandou: %.0f", M.t[0].c[MC_PRESSAO]);
    motor_plano_linha(&A, "coletiva todas pressao 50 obrigatoria", e, 160); leva(4); DEVE(fabsf(M.t[0].c[MC_PRESSAO] - 50) < 1, "regra mudou uma obrigatória");
    { const float linha = M.t[0].c[MC_LINHA]; C.j[0][10].ativo = 0; leva(5); DEVE(M.t[0].mentalidade == -2 && M.t[0].c[MC_LINHA] < linha - 8, "expulsão não recuou"); }
}
/* com a bola: atributo, estilo, dificuldade */
static MotorJogada escolhe(int n, float q, int *tipos) { MotorJogada j = { 0 }; memset(tipos, 0, JB_N * sizeof(int)); for (int k = 0; k < n; k++) { C.qualidade[0] = q; motor_com_bola(&M, &C, 0, C.dono_i, &j); tipos[j.tipo]++; } return j; }
static void t_com_bola(void) {
    int t[JB_N]; MotorJogada j; plano(0, 0); campo(); comeca(); bola(0, 10, 41, 1); for (int i = 1; i < 11; i++) { C.j[1][i].x = 20; } leva(.2f); C.j[1][0].x = 48; j = escolhe(50, 1, t); DEVE(t[JB_CHUTE] > 45, "na cara do gol não chutou: %d (%s)", t[JB_CHUTE], motor_jb_nome[j.tipo]);
    campo(); comeca(); bola(0, 6, -10, 0); leva(5);
    { const float p = motor_passe_p(&C, 0, 0, 0, 20, 0, .9f, 0), r = motor_passe_p(&C, 0, 0, 0, 20, 0, .3f, 0); DEVE(p > r, "nota de passe não muda a chance"); }
    memset(&C.j[1], 0, sizeof C.j[1]); C.j[1][1].ativo = 1; C.j[1][1].x = 10; C.j[1][1].y = 0; DEVE(motor_passe_p(&C, 0, 0, 0, 20, 0, .7f, 0) < .4f, "passe por cima do marcador"); C.j[1][1].y = 14; DEVE(motor_passe_p(&C, 0, 0, 0, 20, 0, .7f, 0) > .8f, "passe livre ruim");
}

/* os atalhos valem por cima do plano, e sobre a obrigatória; repetir ou o tempo acabar devolve o plano */
static void aperta(uint8_t tipo, uint8_t a, int8_t b, uint8_t seg, int liga) { char d[60]; const MotorAtalho k = { tipo, a, b, seg }; const int r = motor_atalho(&M, 0, &k, d, sizeof d); DEVE(r == liga && d[0], "atalho %d: %d '%s'", tipo, r, d); leva(4); }
static void t_atalhos(void) {
    char e[160]; float l, p; plano(0, 0); motor_plano_linha(&A, "coletiva todas pressao 50 obrigatoria", e, 160); campo(); comeca(); bola(1, 6, 0, 0); leva(8); l = M.t[0].c[MC_LINHA]; p = M.t[0].c[MC_PRESSAO];
    aperta(MT_MENTAL, 0, 1, 0, 1); DEVE(M.t[0].mentalidade == 1 && M.t[0].c[MC_LINHA] > l + 4, "mentalidade não subiu a linha");
    aperta(MT_MENTAL, 0, 2, 0, 1); DEVE(M.t[0].mentalidade == 2, "outro valor não entrou no lugar"); aperta(MT_MENTAL, 0, 2, 0, 0); DEVE(!M.t[0].mentalidade && fabsf(M.t[0].c[MC_LINHA] - l) < 1, "não voltou ao plano: %d", M.t[0].mentalidade);
    aperta(MT_PRESSAO, 0, 25, 0, 1); DEVE(M.t[0].c[MC_PRESSAO] > p + 20, "a pressão pedida agora perdeu para a obrigatória: %.0f", M.t[0].c[MC_PRESSAO]);
    motor_zera(&M, 9); leva(4);
    aperta(MT_RAPIDA, 5, 0, 0, 1); DEVE(M.t[0].c[MC_LINHA] > l + 20, "subir a linha: %.0f", M.t[0].c[MC_LINHA]); aperta(MT_RAPIDA, 5, 0, 0, 0); DEVE(fabsf(M.t[0].c[MC_LINHA] - l) < 1, "rápida não desligou");
    aperta(MT_TEMPORARIA, 5, 0, 2, 1); DEVE(M.t[0].c[MC_LINHA] > l + 20, "temporária não ligou"); leva(8); DEVE(fabsf(M.t[0].c[MC_LINHA] - l) < 1, "temporária não acabou: %.0f", M.t[0].c[MC_LINHA]);
    /* posicional contra aposicional na hora */
    plano(0, 0); campo(); comeca(); bola(0, 5, 0, 0); leva(6); cruza(8, 10, 1.5f); DEVE(!fora_de_casa(), "trocou sendo posicional");
    aperta(MT_POSICIONA, 2, 0, 0, 1); cruza(8, 10, 1.5f); DEVE(M.t[0].casa[8] == 10, "o atalho não liberou a rotação"); aperta(MT_POSICIONA, 0, 0, 0, 1); DEVE(!fora_de_casa(), "o atalho não prendeu"); aperta(MT_POSICIONA, 0, 0, 0, 0);
    DEVE(!A.f[MF_ATAQUE].livre[8], "o atalho mexeu no plano"); { const MotorAtalho r = { MT_N, 0, 0, 0 }; DEVE(!motor_atalho_ok(&r), "atalho inválido aceito"); }
}
/* o fôlego e os atributos mudam o que o jogador faz, não só como ele executa */
static float soma_ob(int ob) { return M.t[0].m.ob[ob]; }
static void ensaio(float gas, int nota, float v) {      /* 60 s de ataque e 60 s de defesa, sempre os mesmos */
    plano(3, 0); campo(); comeca(); for (int i = 0; i < 11; i++) { C.j[0][i].gas = gas; if (nota >= 0) C.j[0][i].n[nota] = v; }
    for (int k = 0; k < 12; k++) { bola(0, 6 + (k & 1), -4 + (float)k * 1.5f, k & 1 ? 9.f : -9.f); leva(5); }
    for (int k = 0; k < 12; k++) { bola(1, 4 + (k & 1), 12 - (float)k, k & 1 ? 24.f : -24.f); leva(5); }
}
static void t_cansaco(void) {
    float inf, pre, cor; ensaio(1, -1, 0); inf = soma_ob(OB_INFILTRAR) + soma_ob(OB_ULTRAPASSAR); pre = soma_ob(OB_PRESSIONAR) + soma_ob(OB_DOBRAR); cor = M.t[0].m.corre;
    ensaio(.15f, -1, 0); printf("  fôlego 100 contra 15: corridas %.0f e %.0f, pressão %.0f e %.0f, correndo %.0f e %.0f\n", inf, soma_ob(OB_INFILTRAR) + soma_ob(OB_ULTRAPASSAR), pre, soma_ob(OB_PRESSIONAR) + soma_ob(OB_DOBRAR), cor, M.t[0].m.corre);
    DEVE(soma_ob(OB_INFILTRAR) + soma_ob(OB_ULTRAPASSAR) < inf * .8f, "cansado infiltra igual"); DEVE(soma_ob(OB_PRESSIONAR) + soma_ob(OB_DOBRAR) < pre * .8f, "cansado pressiona igual"); DEVE(M.t[0].m.corre < cor, "cansado corre igual");
}
static void t_atributos(void) {
    float a; ensaio(1, MN_MOVE, .95f); a = soma_ob(OB_INFILTRAR) + soma_ob(OB_ULTRAPASSAR) + soma_ob(OB_ENTRELINHAS); ensaio(1, MN_MOVE, .2f); printf("  movimentação 95 contra 20: desmarques %.0f e %.0f\n", a, soma_ob(OB_INFILTRAR) + soma_ob(OB_ULTRAPASSAR) + soma_ob(OB_ENTRELINHAS));
    DEVE(a > (soma_ob(OB_INFILTRAR) + soma_ob(OB_ULTRAPASSAR) + soma_ob(OB_ENTRELINHAS)) * 1.1f, "a movimentação não muda os desmarques");
}

/* ---- partidas no campo de prova ---- */
typedef struct { int gols[2], passes[2], certos[2], chutes[2]; float fase[2][MF_N], posse[2], xg[2]; MotorMedida m[2]; } Placar;
static Placar partida(uint32_t s, float seg, float q0, float q1) {
    Placar r = { 0 }; float voo = 0, pensa = 0; int alvo = -1, tipo = 0; float fx = 0, fy = 0, vel = 0; MotorJogada j = { 0 };
    sem = s | 1; campo(); C.qualidade[0] = q0; C.qualidade[1] = q1; comeca(); motor_zera(&M, s); bola(s & 1, 9, 0, 0);
    for (float t = 0; t < seg; t += 1 / 30.f) {
        C.minuto = (int)(t / seg * 90); passo(1 / 30.f);
        for (int k = 0; k < 2; k++) for (int i = 0; i < 11; i++) {
            MotorJog *p = &C.j[k][i]; const MotorTime *m = &M.t[k]; float dx = C.frente[k] * m->alvo[i][0] - p->x, dy = C.frente[k] * m->alvo[i][1] - p->y, d, v; int cor = m->corre[i];
            if (C.dono_t == k && C.dono_i == i) { dx = C.frente[k] * j.x - p->x; dy = C.frente[k] * j.y - p->y; if (j.tipo != JB_CONDUZ && j.tipo != JB_DRIBLA) dx = dy = 0; cor = j.tipo == JB_DRIBLA; }
            d = hypotf(dx, dy) + .01f; v = (cor ? 5.5f + 2.4f * p->n[MN_VEL] : 4) * (.75f + .25f * p->gas); if (v > d * 3) v = d * 3;
            p->vx += (dx / d * v - p->vx) * .16f; p->vy += (dy / d * v - p->vy) * .16f; p->x += p->vx / 30; p->y += p->vy / 30; p->gas -= (cor ? .00022f : .00004f) * (300 / seg); if (p->gas < 0) p->gas = 0;
        }
        if (C.dono_t >= 0) {
            MotorJog *p = &C.j[C.dono_t][C.dono_i]; const int k = C.dono_t; C.bx = p->x; C.by = p->y; C.bvx = p->vx; C.bvy = p->vy; r.posse[k] += 1 / 30.f;
            for (int i = 1; i < 11; i++) { const MotorJog *o = &C.j[!k][i]; if (hypotf(o->x - p->x, o->y - p->y) < 1.2f && ale() < (.02f + .03f * o->n[MN_CONTEM]) * (j.tipo == JB_PROTEGE ? .6f : 1)) { bola(!k, i, p->x, p->y); j.tipo = 0; pensa = .4f; break; } }
            if (C.dono_t == k && (pensa -= 1 / 30.f) <= 0) {
                motor_com_bola(&M, &C, k, C.dono_i, &j); motor_fez(&M, k, &j); pensa = .35f; tipo = j.tipo; alvo = j.alvo; fx = C.frente[k] * j.x; fy = C.frente[k] * j.y;
                if (tipo >= JB_PASSE && tipo <= JB_CHUTE) {
                    const float pr = tipo == JB_CHUTE ? j.p * .8f : motor_passe_p(&C, k, C.bx, C.by, fx, fy, p->n[MN_PASSE], tipo != JB_PASSE); int certo = ale() < pr; C.ult_t = k;
                    if (tipo == JB_CHUTE) { r.chutes[k]++; r.xg[k] += pr; if (certo) { r.gols[k]++; C.placar[k]++; } C.viva = 0; bola(!k, certo ? 9 : 0, certo ? 0 : C.frente[k] * 46, 0); motor_passo(&M, &C, 1 / 30.f); C.viva = 1; pensa = 1; j.tipo = 0; continue; }
                    r.passes[k]++; r.certos[k] += certo; voo = hypotf(fx - C.bx, fy - C.by) / (vel = 15); if (!certo) alvo = -1; C.dono_t = C.dono_i = -1; C.passe_i = alvo; C.bvx = (fx - C.bx) / voo; C.bvy = (fy - C.by) / voo;
                } else if (tipo == JB_AFASTA) { alvo = -1; voo = 1.8f; C.ult_t = k; C.dono_t = C.dono_i = -1; C.bvx = (fx - C.bx) / voo; C.bvy = (fy - C.by) / voo; }
            }
        } else {
            C.bx += C.bvx / 30; C.by += C.bvy / 30;
            if ((voo -= 1 / 30.f) <= 0) { int bt = -1, bi = 0; float m = 99; for (int k = 0; k < 2; k++) for (int i = 0; i < 11; i++) if (alvo < 0 ? k != C.ult_t : k == C.ult_t && i == alvo) { const float d = hypotf(C.j[k][i].x - C.bx, C.j[k][i].y - C.by); if (d < m) { m = d; bt = k; bi = i; } }
                if (m < 1.5f || voo < -1.5f) { if (m > 6) { bt = !C.ult_t; for (int i = 0; i < 11; i++) { const float d = hypotf(C.j[bt][i].x - C.bx, C.j[bt][i].y - C.by); if (!i || d < m) { m = d; bi = i; } } } bola(bt, bi, C.j[bt][bi].x, C.j[bt][bi].y); C.passe_i = -1; pensa = .3f; j.tipo = 0; } else { const float k = .9f; C.bvx *= k; C.bvy *= k; } }
        }
        if (fabsf(C.by) > 32 || fabsf(C.bx) > 50) { const int k = C.ult_t == 0; C.viva = 0; bola(k, fabsf(C.bx) > 50 ? 0 : 4, C.bx > 48 ? 46.f : C.bx < -48 ? -46.f : C.bx, C.by > 30 ? 30.f : C.by < -30 ? -30.f : C.by); motor_passo(&M, &C, 1 / 30.f); C.viva = 1; pensa = .5f; j.tipo = 0; C.passe_i = -1; }
        for (int k = 0; k < 2; k++) for (int i = 0; i < 11; i++) if (!(fabsf(C.j[k][i].x) < 60 && fabsf(C.j[k][i].y) < 40)) { DEVE(0, "jogador fora do campo"); return r; }
    }
    for (int k = 0; k < 2; k++) { r.m[k] = M.t[k].m; memcpy(r.fase[k], M.t[k].m.fase, sizeof r.fase[k]); }
    return r;
}
static void mostra(const Placar *r) {
    for (int k = 0; k < 2; k++) {
        const MotorMedida *m = &r->m[k]; const float q = m->quadros ? m->quadros : 1, min = m->tempo / 60 + .001f;
        printf("  time %d: gols %d, chutes %d, passes %d (%.0f%%), posse %.0f%% | compacto %.1f m, largura %.1f, entre linhas %.1f, da referência %.1f, linhas de passe %.1f\n", k, r->gols[k], r->chutes[k], r->passes[k], 100.f * r->certos[k] / (r->passes[k] + .01f), 100 * r->posse[k] / (r->posse[0] + r->posse[1] + .01f), m->compacta / q, m->largura / q, m->linhas / q, m->perto / q, m->linhas_passe / (m->tempo * r->posse[k] / (r->posse[0] + r->posse[1] + .01f) * 30 + 1));
        printf("    pressões %.0f (%.0f com roubo), roubadas %.0f, trocas %.0f (%.0f proibidas), decisões/min/jogador %.1f, vaivém/min/jogador %.2f, casa vazia %.0f s, correndo %.0f%%\n    fases", m->pressa, m->venceu, m->roubadas, m->trocas, m->trocas_ruins, m->decisoes / min / 10, m->vaivem / min / 10, m->buraco, 10 * m->corre / m->tempo);
        for (int f = 0; f < MF_N; f++) printf(" %s %.0f%%", motor_fase_chave[f], 100 * m->fase[f] / (m->tempo + 1)); printf("\n    objetivos"); for (int o = 1; o < OB_N; o++) if (m->ob[o] > m->tempo * .05f) printf(" %s %.1f%%", motor_ob_nome[o], 10 * m->ob[o] / m->tempo);
        printf("\n    com a bola"); for (int o = 1; o < JB_N; o++) printf(" %s %.0f", motor_jb_nome[o], m->jogada[o]); printf("\n");
    }
}
static void t_partidas(void) {
    Placar soma[8] = { 0 }; float compacta[8], linha_v[8], quali = 0; int j; MotorPlano ga, gb;
    for (int e = 0; e < motor_estilos(); e++) { compacta[e] = linha_v[e] = 0; for (int s = 1; s <= 4; s++) { Placar r; motor_plano_novo(&A, "A", 1, NULL, e, 2, 50, 1); motor_plano_novo(&B, "B", 0, NULL, 0, 2, 50, 0); r = partida((uint32_t)(s * 7919), 300, 1, 1); compacta[e] += r.m[0].compacta / r.m[0].quadros / 4; linha_v[e] += r.m[0].pressa; soma[e].passes[0] += r.passes[0]; soma[e].certos[0] += r.certos[0]; soma[e].gols[0] += r.gols[0]; soma[e].gols[1] += r.gols[1]; soma[e].m[0].jogada[JB_LONGO] += r.m[0].jogada[JB_LONGO] + r.m[0].jogada[JB_ENFIADA]; soma[e].m[0].vaivem += r.m[0].vaivem; soma[e].m[0].trocas_ruins += r.m[0].trocas_ruins + r.m[1].trocas_ruins; soma[e].posse[0] += r.posse[0]; soma[e].posse[1] += r.posse[1]; }
        printf("  %-20s passes %4d, longos e enfiadas %3.0f, posse %.0f%%, pressões %3.0f, comprimento %.1f m, gols %d a %d, vaivém %.2f/min/jogador\n", motor_estilo_nome(e), soma[e].passes[0], soma[e].m[0].jogada[JB_LONGO], 100 * soma[e].posse[0] / (soma[e].posse[0] + soma[e].posse[1]), linha_v[e], compacta[e], soma[e].gols[0], soma[e].gols[1], soma[e].m[0].vaivem / 200);
        DEVE(!soma[e].m[0].trocas_ruins, "trocas proibidas"); DEVE(soma[e].m[0].vaivem / 200 < 3, "indeciso: %.1f por minuto", soma[e].m[0].vaivem / 200); }
    DEVE(linha_v[3] > linha_v[6] * 1.5f, "pressão alta não pressiona mais que o bloco baixo"); DEVE(soma[4].m[0].jogada[JB_LONGO] / soma[4].passes[0] > soma[1].m[0].jogada[JB_LONGO] / soma[1].passes[0], "jogo direto não é mais direto que a posse");
    motor_plano_novo(&A, "A", 1, NULL, 0, 2, 50, 1); motor_plano_novo(&B, "B", 1, NULL, 0, 2, 50, 1); ga = A; gb = B; j = 0;
    for (int q = 0; q < 2; q++) {       /* mesmo elenco e plano: só a decisão muda, trocando de lado a cada jogo */
        float xg[2] = { 0 }; int ps[2] = { 0 }, ct[2] = { 0 }, ch[2] = { 0 }, gl[2] = { 0 };
        for (int s = 1; s <= 40; s++) { const int l = s & 1; const float ruim_ = q ? .5f : 0; const Placar r = partida((uint32_t)(s * 104729), 300, l ? 1 : ruim_, l ? ruim_ : 1); for (int k = 0; k < 2; k++) { const int z = l ? k : !k; xg[k] += r.xg[z]; ps[k] += r.passes[z]; ct[k] += r.certos[z]; ch[k] += r.chutes[z]; gl[k] += r.gols[z]; } }
        printf("  decisão 100 contra %d (40 jogos): chutes %d a %d, chance de gol somada %.1f a %.1f, gols %d a %d, passes certos %.0f%% a %.0f%%\n", q ? 50 : 0, ch[0], ch[1], xg[0], xg[1], gl[0], gl[1], 100.f * ct[0] / ps[0], 100.f * ct[1] / ps[1]); if (!q) quali = xg[0] - xg[1]; else DEVE(xg[0] > xg[1] * 1.2f, "decisão 50 joga como 100");
    }
    DEVE(quali > 3, "a qualidade da decisão não aparece"); (void)j;
    DEVE(!memcmp(&ga, &A, sizeof A) && !memcmp(&gb, &B, sizeof B), "a partida mudou o plano");
    { const Placar a = partida(5, 60, 1, 1), b = partida(5, 60, 1, 1); DEVE(!memcmp(&a, &b, sizeof a), "a mesma semente deu outra partida"); }
}
/* ---- cenários ---- sempre os mesmos: servem para comparar versões do motor e para olhar uma decisão de perto */
static int cena(const char *nome, const char *arq, float seg) {
    static const char *const N[] = { "saida", "perda", "ganha", "pressao", "bloco", "trocas", "humano", "expulso", "cansaco", "partida" }; int q = 0; const int n = (int)(sizeof N / sizeof *N);
    while (q < n && strcmp(N[q], nome)) q++;
    if (q == n) { printf("cenas:"); for (q = 0; q < n; q++) printf(" %s", N[q]); printf("\n"); return 2; }
    if (!(filme = fopen(arq, "wb"))) { printf("n\xC3\xA3o deu para gravar %s\n", arq); return 1; }
    plano(q == 3 ? 3 : q == 4 ? 6 : q == 2 ? 2 : 0, q == 9 ? 1 : 0); if (q == 5) motor_plano_novo(&A, "A", 1, NULL, 0, 2, 50, 2);
    fprintf(filme, "{\"nome\":\"Cen\xC3\xA1rio: %s\",\"times\":[\"%s\",\"%s\"],\"fases\":[", nome, motor_estilo_nome(A.estilo), motor_estilo_nome(B.estilo)); for (int f = 0; f < MF_N; f++) fprintf(filme, "%s\"%s\"", f ? "," : "", motor_fase_chave[f]); fprintf(filme, "],\"quadros\":[");
    campo(); comeca();
    switch (q) {
    case 0: bola(0, 0, -46, 0); leva(seg / 3); bola(0, 2, -36, -8); leva(seg / 3); bola(0, 5, -20, 0); leva(seg / 3); break;
    case 1: bola(0, 9, 28, 4); leva(seg / 3); bola(1, 3, 26, 4); leva(seg / 3); bola(1, 7, 5, -12); leva(seg / 3); break;
    case 2: bola(1, 9, -25, 6); leva(seg / 3); bola(0, 3, -27, 6); leva(seg / 3); bola(0, 7, 5, 18); leva(seg / 3); break;
    case 3: bola(1, 5, 25, 26); C.j[0][8].x = 20; C.j[0][8].y = 20; leva(seg / 2); bola(1, 8, -10, -20); leva(seg / 2); break;
    case 4: bola(1, 5, 20, 26); leva(seg / 2); bola(1, 7, -18, 20); leva(seg / 2); break;
    case 5: bola(0, 5, 0, 0); leva(seg / 3); cruza(8, 10, 1.5f); leva(seg * 2 / 3); break;
    case 6: bola(1, 6, -8, 8); leva(seg / 3); C.j[0][2].humano = 1; C.j[0][2].x = 20; C.j[0][2].y = -25; leva(seg / 3); C.j[0][2].humano = 0; leva(seg / 3); break;
    case 7: bola(1, 6, -10, 8); leva(seg / 3); C.j[0][1].ativo = 0; leva(seg * 2 / 3); break;
    case 8: for (int i = 0; i < 11; i++) C.j[0][i].gas = .15f; bola(0, 6, 5, 0); leva(seg / 2); bola(1, 5, 10, 20); leva(seg / 2); break;
    default: partida(5, seg, 1, 1);
    }
    fprintf(filme, "],\"medidas\":{"); { const MotorMedida *a = &M.t[0].m, *b = &M.t[1].m; const float x = a->quadros ? (float)a->quadros : 1, y = b->quadros ? (float)b->quadros : 1;
#define ME(NOME, C_) fprintf(filme, ",\"" NOME "\":[%.1f,%.1f]", (float)a->C_, (float)b->C_)
        fprintf(filme, "\"comprimento\":[%.1f,%.1f],\"largura\":[%.1f,%.1f],\"entre_linhas\":[%.1f,%.1f],\"longe_da_casa\":[%.1f,%.1f]", a->compacta / x, b->compacta / y, a->largura / x, b->largura / y, a->linhas / x, b->linhas / y, a->perto / x, b->perto / y);
        ME("pressoes", pressa); ME("pressoes_certas", venceu); ME("roubadas", roubadas); ME("trocas", trocas); ME("trocas_ruins", trocas_ruins); ME("vaivem", vaivem); ME("decisoes", decisoes); }
    fprintf(filme, "}}\n"); fclose(filme); filme = NULL; printf("%d quadros em %s\n", filme_n, arq); return 0;
}
/* ---- o que a revisão independente achou ---- cada opção do menu tem de mudar alguma coisa em campo */
static int linha(MotorPlano *p, const char *l) { char e[160]; return motor_plano_linha(p, l, e, sizeof e); }
typedef struct { float linha, larg, volta, corre, perto; int pressa, fecham; } Perda;
static Perda perdeu(int apos, int fecha) {      /* o time estava no ataque, os da frente ficaram longe da casa, e o 6 deles roubou */
    char l[80]; Perda r = { 0 }; float y0 = 99, y1 = -99; int n = 0; plano(0, 0); snprintf(l, sizeof l, "coletiva perdeu apos %d", apos); linha(&A, l); linha(&A, "coletiva perdeu duracao 15"); linha(&A, "fim_transicao perdeu campo 0"); linha(&A, "fim_transicao perdeu arrumou 0");
    snprintf(l, sizeof l, "coletiva todas fecha %d", fecha); linha(&A, l); linha(&A, "coletiva todas quantos 6"); linha(&A, "coletiva perdeu participantes 10");
    campo(); comeca(); bola(0, 7, 20, 5); leva(6); for (int i = 1; i < 11; i++) C.j[0][i].x += 12;
    bola(1, 6, C.bx, C.by); C.ult_t = 1;
    for (int k = 0; k < 40; k++) { leva(.1f); if (M.t[0].fase != MF_PERDEU) continue; n++; for (int i = 1; i < 11; i++) { r.corre += M.t[0].corre[i]; if (M.t[0].ob[i] == OB_RECOMPOR) r.volta += M.t[0].corre[i]; } if (M.t[0].pressiona) r.pressa++; { const int c = conta(0, OB_FECHAR); if (c > r.fecham) r.fecham = c; } }
    for (int i = 1; i < 11; i++) { const float y = M.t[0].ref[i][1]; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    r.linha = M.t[0].linha_nossa; r.larg = y1 - y0; r.corre /= (float)(n ? n : 1); r.volta /= (float)(n ? n : 1); { float d = 99; for (int i = 1; i < 11; i++) { const float z = hypotf(C.j[0][i].x - C.bx, C.j[0][i].y - C.by); if (z < d) d = z; } r.perto = d; }
    DEVE(n > 30, "a transição não durou: %d", n); return r;
}
static int corredores(int q) {
    char l[80]; int max = 0; plano(0, 0); snprintf(l, sizeof l, "coletiva ganhou participantes %d", q); linha(&A, l); linha(&A, "coletiva ganhou duracao 15"); linha(&A, "coletiva ganhou apos 0"); linha(&A, "coletiva todas participacao 90"); linha(&A, "coletiva todas profunda 100"); linha(&A, "coletiva todas ritmo 100");
    for (int z = 0; z < 3; z++) linha(&A, z == 0 ? "fim_transicao ganhou campo 0" : z == 1 ? "fim_transicao ganhou arrumou 0" : "fim_transicao ganhou recuou 0");
    campo(); comeca(); bola(1, 6, 0, 0); leva(6); bola(0, 7, 2, 0); C.j[1][6].x = 20;
    for (int k = 0; k < 40; k++) { int n = 0; leva(.1f); if (M.t[0].fase != MF_GANHOU) continue; for (int i = 1; i < 11; i++) n += M.t[0].infiltra[i] > 0; if (n > max) max = n; } return max;
}
/* o papel pronto vem da formação: igual em todas as fases, e zagueiro é zagueiro */
static void t_papeis(void) {
    for (int f = 0; f < motor_formas(); f++) {
        MotorPlano p; int zaga = 0; motor_plano_novo(&p, "x", f, NULL, 0, 2, 50, 2);
        for (int i = 1; i < 11; i++) { zaga += p.f[0].papel[i] == 2 || p.f[0].papel[i] == 3; for (int k = 1; k < MF_N; k++) DEVE(p.f[k].papel[i] == p.f[0].papel[i], "%s: o %d muda de papel com a fase", motor_forma_nome(f), i); }
        DEVE(zaga == (motor_forma_nome(f)[0] == '4' ? 2 : 3), "%s: %d zagueiros", motor_forma_nome(f), zaga);
        for (int i = 1; i < 11; i++) DEVE(!p.f[4].livre[i - 1] == (p.f[4].papel[i] == 2 || p.f[4].papel[i] == 3), "%s: liberdade do %d", motor_forma_nome(f), i);
    }
}
static void t_revisao(void) {
    int t[JB_N]; MotorPlano p, n, x; char e[160];
    /* o que foi mexido à mão sobrevive a ir a outro estilo e voltar, mesmo quando vale igual ao do outro */
    motor_plano_novo(&p, "p", 1, NULL, 0, 2, 50, 1); motor_plano_novo(&n, "n", 1, NULL, 6, 2, 50, 1); linha(&p, "coletiva defesa linha 80"); snprintf(e, sizeof e, "coletiva defesa pressao %d", n.f[MF_DEFESA].c[MC_PRESSAO]); linha(&p, e); p.avancada = 1; x = p;
    n = p; n.estilo = 6; motor_plano_simples(&p, &n); n = p; n.estilo = 0; motor_plano_simples(&p, &n);
    DEVE(p.f[MF_DEFESA].c[MC_LINHA] == 80 && p.f[MF_DEFESA].c[MC_PRESSAO] == x.f[MF_DEFESA].c[MC_PRESSAO], "ir a outro estilo e voltar perdeu o que foi mexido"); DEVE(!motor_plano_difere(&x, &p, NULL, NULL), "ir e voltar mudou o plano"); DEVE(motor_plano_ok(&p), "plano ruim");
    DEVE(linha(&p, "nome o time") && !strcmp(p.nome, "o time"), "nome: '%s'", p.nome); DEVE(linha(&p, "  nome  nome novo") && !strcmp(p.nome, "nome novo"), "nome: '%s'", p.nome);
    DEVE(!linha(&p, "fim_pressao defesa arrumou 1") && !linha(&p, "fim_transicao perdeu escapou 1") && linha(&p, "fim_pressao defesa campo 1") && linha(&p, "fim_transicao perdeu recuou 1"), "condição de fim que não existe ali");
    /* goleiro: os dele ou um criado */
    snprintf(motor_papeis[MOTOR_PAPEIS_PRONTOS].nome, sizeof motor_papeis[0].nome, "Goleiro meu"); motor_papeis[MOTOR_PAPEIS_PRONTOS].v[MP_CACA] = 100; motor_papeis[MOTOR_PAPEIS_PRONTOS].v[MP_AVANCA] = 100;
    DEVE(linha(&p, "papel ataque 0 Goleiro meu"), "goleiro não aceitou papel criado"); DEVE(!linha(&p, "papel ataque 0 Falso nove"), "goleiro de falso nove");
    plano(0, 0); campo(); comeca(); bola(0, 7, 30, 0); leva(3); { const float a = M.t[0].ref[0][0]; linha(&A, "papel todas 0 Goleiro meu"); leva(3); DEVE(M.t[0].ref[0][0] > a + 5, "o papel criado não adiantou o goleiro: %.1f %.1f", a, M.t[0].ref[0][0]); } memset(&motor_papeis[MOTOR_PAPEIS_PRONTOS], 0, sizeof motor_papeis[0]);
    /* nunca é nunca, sempre é sempre que dá */
    plano(0, 0); linha(&A, "ordem todas 10 chutar -3"); campo(); comeca(); bola(0, 10, 41, 1); for (int i = 1; i < 11; i++) C.j[1][i].x = 20; leva(.2f); C.j[1][0].x = 48; escolhe(200, 1, t); DEVE(!t[JB_CHUTE], "nunca chutar e chutou %d vezes", t[JB_CHUTE]);
    for (int z = 0; z < 2; z++) { int d[2]; for (int w = 0; w < 2; w++) { plano(0, 0); if (w || !z) linha(&A, z ? "ordem todas 10 chutar 3" : w ? "ordem todas 10 driblar 3" : "ordem todas 10 driblar -3"); campo(); comeca(); bola(0, 10, z ? 27 : 5, z ? 4 : 0); leva(.2f); for (int i = 1; i < 11; i++) C.j[1][i].y = 28; for (int i = 1; !z && i < 4; i++) { C.j[1][i].x = 8; C.j[1][i].y = (float)(i - 2) * 3; } escolhe(200, 1, t); d[w] = t[z ? JB_CHUTE : JB_DRIBLA]; }
        if (z) DEVE(d[1] > 180 && d[0] < 180, "sempre chutar: %d sem ordem, %d com", d[0], d[1]); else DEVE(!d[0] && d[1] > 120, "driblar: nunca %d, sempre %d", d[0], d[1]); }
    /* a ordem de depois da perda muda o time */
    { Perda q[5]; for (int a = 0; a < 5; a++) q[a] = perdeu(a, 50);
      if (getenv("VER")) for (int a = 0; a < 5; a++) printf("  perdeu %d: linha %.1f largura %.1f volta %.2f corre %.2f perto %.1f pressa %d fecham %d\n", a, q[a].linha, q[a].larg, q[a].volta, q[a].corre, q[a].perto, q[a].pressa, q[a].fecham);
      DEVE(q[0].pressa > q[1].pressa, "contrapressionar não pressiona mais: %d %d", q[0].pressa, q[1].pressa); DEVE(q[1].volta > q[3].volta, "voltar não corre mais: %.2f %.2f", q[1].volta, q[3].volta); DEVE(q[2].linha < q[1].linha - 3, "proteger não recua: %.1f %.1f", q[2].linha, q[1].linha); DEVE(q[3].larg < q[1].larg - 3, "fechar não estreita: %.1f %.1f", q[3].larg, q[1].larg); DEVE(!q[4].pressa && q[4].perto > 2.5f, "retardar deu o bote: %d %.1f", q[4].pressa, q[4].perto); }
    { const int a = perdeu(PERDEU_CONTRAPRESSIONA, 0).fecham, b = perdeu(PERDEU_CONTRAPRESSIONA, 20).fecham, c = perdeu(PERDEU_CONTRAPRESSIONA, 100).fecham; DEVE(!a && b == 1 && c > b, "fechar linhas 0, 20, 100: %d %d %d", a, b, c); }
    { const int a = corredores(1), b = corredores(10); DEVE(a <= 1 && b > a, "participantes do contra-ataque: 1 -> %d, 10 -> %d", a, b); }
    /* regra que mexe na duração da transição, e o fim "eles recuaram" */
    for (int z = 0; z < 2; z++) { float d = 0; plano(0, 0); linha(&A, "coletiva perdeu duracao 4"); linha(&A, "fim_transicao perdeu campo 0"); linha(&A, "fim_transicao perdeu arrumou 0"); if (z) linha(&A, "regra 1 se perdendo 1 entao coletiva duracao 8 prioridade 5"); C.placar[1] = 1; campo(); C.placar[1] = 1; comeca(); bola(0, 7, 10, 0); leva(8); bola(1, 6, 10, 0); for (int k = 0; k < 160; k++) { leva(.1f); d += M.t[0].fase == MF_PERDEU ? .1f : 0; } DEVE(z ? d > 9 : d < 5.5f, "duração da transição com regra %d: %.1f s", z, d); }
    { float d = 0; plano(0, 0); linha(&A, "coletiva perdeu duracao 15"); linha(&A, "fim_transicao perdeu campo 0"); linha(&A, "fim_transicao perdeu arrumou 0"); linha(&A, "fim_transicao perdeu recuou 1"); campo(); comeca(); bola(0, 7, 0, 0); leva(6); bola(1, 6, 0, 0); for (int k = 0; k < 100; k++) { leva(.1f); if (k == 30) bola(1, 1, 25, 0); d += M.t[0].fase == MF_PERDEU ? .1f : 0; } DEVE(d < 5, "eles recuaram e a transição seguiu: %.1f s", d); }
}
/* qualquer coisa que o jogador possa escrever num plano, em partida: nada fora da faixa, nada que não seja número */
static void t_acaso(void) {
    static const char *const F[7] = { "saida", "progressao", "ataque", "perdeu", "defesa", "ganhou", "todas" }; int aceitas = 0, foras = 0, planos = 0; sem = 4242;
#define R(n) ((int)(ale() * (float)(n) * .9999f))
    for (int k = 0; k < 60; k++) {
        plano(R(motor_estilos()), R(motor_estilos()));
        for (int t = 0; t < 2; t++) for (int l = 0; l < 60; l++) {
            MotorPlano *p = t ? &B : &A; char s[160]; const char *f = F[R(7)]; const int j = R(11), c = R(MC_N), o = R(MO_N);
            switch (R(9)) {
            case 0: snprintf(s, sizeof s, "coletiva %s %s %d%s", f, motor_mc[c].chave, motor_mc[c].min + R(motor_mc[c].max - motor_mc[c].min + 1), R(4) ? "" : " obrigatoria"); break;
            case 1: snprintf(s, sizeof s, "papel %s %d %s", f, j, motor_papeis[R(MOTOR_PAPEIS_PRONTOS)].nome); break;
            case 2: snprintf(s, sizeof s, "lugar %s %d %d %d", f, j, R(110), R(110)); break;
            case 3: snprintf(s, sizeof s, "livre %s %d %d", f, j, R(2)); break;
            case 4: snprintf(s, sizeof s, "ordem %s %d %s %d", f, j, motor_mo[o].chave, R(7) - 3); break;
            case 5: snprintf(s, sizeof s, "marca %s %d %d", f, j, R(12)); break;
            case 6: snprintf(s, sizeof s, "zona %s %d %d", f, 1 + R(9), R(2)); break;
            case 7: snprintf(s, sizeof s, "regra %d se %s %d entao coletiva %s %d prioridade %d", 1 + R(8), R(2) ? "minuto" : "cansado", R(90), motor_mc[c].chave, R(200) - 100, R(99)); break;
            default: snprintf(s, sizeof s, "%s %d %s", F[R(7)], R(300), f); }
            aceitas += linha(p, s);
        }
        DEVE(motor_plano_ok(&A) && motor_plano_ok(&B), "plano %d fora da faixa", k); planos++;
        partida((uint32_t)(k + 1) * 77u, 40.f, ale(), ale());
        for (int t = 0; t < 2; t++) { const MotorTime *m = &M.t[t]; int casa = 0; for (int i = 0; i < 11; i++) { foras += !(fabsf(m->alvo[i][0]) < 60 && fabsf(m->alvo[i][1]) < 45 && fabsf(m->ref[i][0]) <= 50 && fabsf(m->ref[i][1]) <= 35 && isfinite(m->util[i])) || m->ob[i] >= OB_N; casa |= 1 << m->casa[i]; } foras += casa != 0x7FF; for (int c = 0; c < MC_N; c++) foras += !(m->c[c] >= motor_mc[c].min - .01f && m->c[c] <= motor_mc[c].max + .01f); }
    }
    DEVE(!foras, "%d valores fora da faixa em %d partidas com planos ao acaso", foras, planos); DEVE(aceitas > 2500, "poucas linhas aceitas: %d", aceitas);
#undef R
}
int main(int c, char **v) {
    motor_papeis_prontos();
    if (c > 3 && !strcmp(v[1], "cena")) return cena(v[2], v[3], c > 4 ? (float)atof(v[4]) : 30);
    if (c > 3 && !strcmp(v[1], "partida")) {
#define AR(i, d) (c > (i) ? atoi(v[i]) : (d))
        Placar r; motor_plano_novo(&A, "A", AR(6, 1), NULL, atoi(v[2]), 2, 50, AR(4, 1)); motor_plano_novo(&B, "B", AR(7, 1), NULL, atoi(v[3]), 2, 50, AR(5, 1)); r = partida((uint32_t)AR(8, 1), (float)AR(9, 600), AR(10, 100) / 100.f, AR(11, 100) / 100.f); mostra(&r);
        for (int i = M.log_n > 25 ? M.log_n - 25 : 0; i < M.log_n; i++) { const MotorNota *n = &M.log[i % MOTOR_LOG]; printf("  %6.1f t%d j%-2d %-12s %.2f (2a: %s %.2f) em %.0f,%.0f: %s\n", n->t, n->time, n->jog, motor_ob_nome[n->ob], n->u, n->ob == OB_BOLA ? motor_jb_nome[n->ob2] : motor_ob_nome[n->ob2], n->u2, n->x, n->y, n->por); }
        return 0;
    }
    t_plano(); t_fases(); t_formas(); t_trocas(); t_humano(); t_expulso(); t_pressao(); t_marcacao(); t_regras(); t_com_bola(); t_atalhos(); t_cansaco(); t_atributos(); t_textos(); t_papeis(); t_revisao(); t_acaso(); t_partidas();
    printf("%d certos, %d falharam\n", ok, ruim); return ruim != 0;
}
