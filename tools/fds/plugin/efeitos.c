/* O que cada nota moderna muda no jogo. O motor original lê oito atributos de cada tipo; aqui, na hora de cada lance, a
 * nota certa entra no lugar do atributo que ele vai ler (chute de longe no lugar da finalização, por exemplo) e sai
 * logo depois. O que o motor não tinha (bloqueio, dosagem, cansaço que volta) é calculado aqui. Sem notas, nada muda. */
#include "fds.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define M 260.0                         /* unidades por metro */
static int s16(uint32_t a) { return r16(a); }
static double lim(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
static double gauss(void) { double s = 0; for (int i = 0; i < 3; i++) s += fds_sorte(2001) / 1000.0 - 1; return s; }     /* desvio 1 */
static int arredonda(double x) { double b = floor(x); return (int)b + (fds_sorte(1000) < (x - b) * 1000); }
static int goleiro(uint32_t p) { int i = r8(p + J_ID); return i == 1 || i == 12; }
static int humano(uint32_t p) { return !r8(p + 0x334); }
static double alto(void) { return -s16(JOG + J_Y); }
static double ate_gol(uint32_t p) { return hypot((r8(p + J_LADO) ? -13088 : 13088) - s16(p + J_X), s16(p + J_Z)) / M; }
static double hoje(uint32_t p, int k) { return fds_nota_hoje(p, k); }

static struct { uint8_t acao, de_primeira; uint32_t dono_em, pensou; double divida, nota; } j[23];       /* nota: a do lance em curso, já com pressão e pé trocado */
static struct { uint32_t ate, visto; int quem, forca; } chute;
static int cruz, interno, quem_anda;
static uint32_t contas[N_TOTAL];        /* quantas vezes cada nota entrou em jogo: "efeitos" no ensaio */
static double vale(int k, double x) { contas[k]++; return x; }

/* quanto o adversário mais perto aperta: 1 a até 1 m, 0 a partir de 2,5 m */
static double aperto(uint32_t p, double *metros) {
    double m = 1e9;
    for (int i = 1; i < 23; i++) {
        uint32_t q = fds_jog(i); double d;
        if (!r8(q + 1) || r8(q + J_LADO) == r8(p + J_LADO)) continue;
        d = hypot(s16(q + J_X) - s16(p + J_X), s16(q + J_Z) - s16(p + J_Z)) / M; if (d < m) m = d;
    }
    if (metros) *metros = m;
    return lim((2.5 - m) / 1.5, 0, 1);
}
static double mistura(double a, double b, double x) { x = lim(x, 0, 1); return a * (1 - x) + b * x; }
static int pe_ruim(uint32_t p) {
    uint32_t w = psx_mod_read_word(ATRIB + r8(p + J_TIME) * 0x120u + r8(p + J_VAGA) * 12u + 8);
    return !(w >> 31) && (w >> 30 & 1) != (uint32_t)(r8(p + J_ESPELHO) & 1);
}
/* a compostura só pesa com alguém em cima; o pé trocado só conta quando é ele que bate */
static double sob_pressao(uint32_t p, double nota, int com_o_pe) {
    double a = aperto(p, NULL);
    if (a > 0) nota -= vale(N_COMPOSTURA, a * lim(78 - fds_nota(p, N_COMPOSTURA), 0, 78) * .5);
    if (com_o_pe && pe_ruim(p)) nota -= vale(N_PE_RUIM, lim(75 - fds_nota(p, N_PE_RUIM), 0, 75) * .6);
    return lim(nota, 1, 99);
}
static double de_chute(uint32_t p) {    /* da área até 16,5 m é finalização; de 25 m em diante, chute de longe */
    double x = (ate_gol(p) - 16.5) / 8.5;
    if (x > 0) contas[N_CHUTE_LONGE]++;
    if (x < 1) contas[N_FINALIZA]++;
    return mistura(hoje(p, N_FINALIZA), hoje(p, N_CHUTE_LONGE), x);
}
static int longe_do_gol(uint32_t p) { return ate_gol(p) > 30 || abs(s16(JOG + J_X)) > 11700; }     /* falta ou escanteio para cruzar, não para bater */
static int na_propria_area(uint32_t p) { int f = r8(p + J_LADO) ? -1 : 1; return f * s16(p + J_X) < -13088 + 16.5 * M && abs(s16(p + J_Z)) < 20.2 * M; }
static int de_lado(uint32_t p) { int f = r8(p + J_LADO) ? -1 : 1; return f * s16(p + J_X) > 3988 && abs(s16(p + J_Z)) > 16 * M; }
/* 8 = lançamento; perto da área ele vira 9 (cruzamento baixo) ou 0x0A e 0x41 (pelo alto). Todos leem o atributo de passe */
static int longa(int a) { return a == 8 || a == 9 || a == 0x0A || a == 0x41; }
static int primeira(int a) { return a == 0x1E || a == 0x1F || a == 0x20 || a == 0x21 || a == 0x22 || (a >= 0x24 && a <= 0x2A) || a == 0x42; }

void fds_efeito_lance(FdsEmp *e, uint32_t p, int a) {
    int id = r8(p + J_ID), dono = r8(DONO) == id; double n;
    j[id].nota = 0;
    if (!fds_nota(p, N_VELOCIDADE)) return;
    if (a != j[id].acao) { j[id].acao = (uint8_t)a; j[id].de_primeira = !dono || fds_quadro() - j[id].dono_em < 12; }
    quem_anda = a <= 3 || a == 7 ? id : 0;
    if (goleiro(p) && a >= 0x80) {
        if (cruz && !r8(DONO)) { n = vale(N_GOL_CRUZA, hoje(p, N_GOL_CRUZA)); fds_nota_troca(e, p, N_ALCANCE, n); fds_nota_troca(e, p, N_IMPULSAO, n); fds_nota_troca(e, p, N_DECISAO, n); }
        else if (a == 0x82) fds_nota_troca(e, p, N_ALCANCE, vale(N_UM_CONTRA_UM, hoje(p, N_UM_CONTRA_UM)));
        return;
    }
    if (a <= 3 && dono) {
        double m, ap = aperto(p, &m), max = r8(p + 0x34D), v = max ? r32(p + J_VEL) / max : 0;
        n = mistura(hoje(p, N_CONDUCAO), hoje(p, N_COND_VEL), (v - .7) / .25); contas[v > .7 ? N_COND_VEL : N_CONDUCAO]++;
        fds_nota_troca(e, p, N_CONDUCAO, n);
        if (ap > .6 || r8(p + 0x335)) { double s = vale(N_SOB_CONTATO, hoje(p, N_SOB_CONTATO)); fds_nota_troca(e, p, N_DOMINIO, s); n = (n + 2 * s) / 3; }
        j[id].nota = n;
    } else if (a == 0x1B) {
        if (alto() > 200) n = vale(N_AEREO, hoje(p, N_AEREO));
        else if (aperto(p, NULL) > .6) n = vale(N_SOB_CONTATO, hoje(p, N_SOB_CONTATO));
        else n = vale(N_DOMINIO, hoje(p, N_DOMINIO));
        fds_nota_troca(e, p, N_DOMINIO, j[id].nota = n);
    } else if (a == 4) {
        fds_nota_troca(e, p, N_FINALIZA, j[id].nota = sob_pressao(p, de_chute(p), 1));
    } else if (a == 5 || a == 6 || longa(a)) {
        int k = a == 6 ? N_ENFIADA : longa(a) ? de_lado(p) ? N_CRUZA : N_PASSE_LONGO : N_PASSE;
        if (!longa(a) && j[id].de_primeira) k = N_PASSE_1A;
        fds_nota_troca(e, p, N_PASSE, j[id].nota = sob_pressao(p, vale(k, hoje(p, k)), 1));
    } else if (primeira(a)) {           /* a altura da bola diz se é de cabeça, no ar ou no chão */
        int k = alto() > 330 ? N_CABECEIO : alto() > 100 ? N_VOLEIO : N_FINALIZA_1A, c = na_propria_area(p) ? N_DESARME_AR : N_CABECEIO;
        n = sob_pressao(p, hoje(p, k), k != N_CABECEIO); contas[k == N_CABECEIO ? c : k]++;
        fds_nota_troca(e, p, N_FINALIZA, j[id].nota = n); if (k != N_CABECEIO) fds_nota_troca(e, p, N_DOMINIO, n);
        fds_nota_troca(e, p, N_CABECEIO, hoje(p, c));
    } else if (a >= 0x30 && a <= 0x35) {
        int escanteio = abs(s16(JOG + J_X)) > 11700, k = escanteio ? N_CRUZA : N_PASSE_LONGO;
        n = vale(N_FALTA, hoje(p, N_FALTA)); contas[k]++; j[id].nota = longe_do_gol(p) ? hoje(p, k) : n;
        fds_nota_troca(e, p, N_FINALIZA, n); fds_nota_troca(e, p, N_EFEITO, (n + hoje(p, N_EFEITO)) / 2); fds_nota_troca(e, p, N_PASSE, hoje(p, k));
    } else if (a == 0x36) {
        fds_nota_troca(e, p, N_FINALIZA, j[id].nota = vale(N_PENALTI, hoje(p, N_PENALTI) * .75 + fds_nota(p, N_COMPOSTURA) * .25));
    } else if (a == 0x16) fds_nota_troca(e, p, N_DESARME, vale(N_CARRINHO, hoje(p, N_CARRINHO)));
}

/* chute em cima de um defensor: um teste por jogador, com a bola passando a até 0,8 m dele */
static void bloqueia(CPUState *cpu, uint32_t p, int id) {
    double d; int sai;
    if (!chute.ate || fds_quadro() > chute.ate || goleiro(p) || (chute.visto >> id & 1) || r8(DONO)) return;
    if (r8(p + J_LADO) == r8(fds_jog(chute.quem) + J_LADO) || alto() > 420) return;
    d = hypot(s16(JOG + J_X) - s16(p + J_X), s16(JOG + J_Z) - s16(p + J_Z));
    if (d > 200) return;
    chute.visto |= 1u << id; contas[N_BLOQUEIO]++;
    if (fds_sorte(1000) >= 1000 * lim((fds_nota(p, N_BLOQUEIO) - 45) * .009, 0, .45)) return;
    sai = (r8(JOG + J_RUMO) + 128 + fds_sorte(121) - 60) & 255; chute.ate = 0;
    interno = 1; psx_mod_call_guest(cpu, 0x800C26F4u, cpu->gpr[31], p, (uint32_t)sai, (uint32_t)(chute.forca * (25 + fds_sorte(20)) / 100), (uint32_t)fds_sorte(8)); interno = 0;
    fds_conta_bloqueio(id); fds_evento("bloqueio", "\"jogador\":%d,\"chutou\":%d", id, chute.quem);
}
void fds_efeito_passo(CPUState *cpu, uint32_t p, int gasto) {
    int id = r8(p + J_ID), max = r8(p + 0x34D);
    quem_anda = 0;
    if (!fds_nota(p, N_VELOCIDADE)) return;
    bloqueia(cpu, p, id);
    /* parte do fôlego gasto numa corrida volta quando ele para ou anda; o resto é o cansaço da partida */
    if (gasto > 0 && gasto < 100) j[id].divida += gasto * .35;
    if (j[id].divida > 1 && r32(p + J_VEL) * 100 < 45 * max) {
        int volta = arredonda(j[id].divida * (.0004 + fds_nota(p, N_RECUPERA) * .000025));
        if (volta > 0) { j[id].divida -= volta; w32(p + J_FOLEGO, r32(p + J_FOLEGO) + volta); contas[N_RECUPERA]++; }
    }
}

/* Erro de execução. O jogo só tem oito níveis, e entre eles quase não há diferença; aqui a nota pesa de novo, de leve
 * nos bons e muito nos fracos: nada a partir de 78, uma volta de `max` (256 = giro inteiro) na nota 30. */
static double erro_de(double n, double max) { return n > 0 && n < 78 ? lim(pow((78 - n) / 48, 1.5), 0, 1.4) * max : 0; }

/* conduzindo e dominando: quem é fraco deixa a bola fugir */
void fds_efeito_conduz(uint32_t p, int a, int *dir, int *f) {
    int id = r8(p + J_ID), dom = a == 0x1B; double n = id < 23 ? j[id].nota : 0;
    if (!n || j[id].acao != a || (a > 3 && !dom) || goleiro(p)) return;
    *f = (int)(*f * lim(1 + (68 - n) * (dom ? .013 : .008), dom ? .8 : .92, dom ? 1.6 : 1.35)) + (dom && n < 68 ? (int)((68 - n) * .4) : 0);
    *dir = (*dir + arredonda(gauss() * erro_de(n, dom ? 9 : 3))) & 255;
}

/* a bola sai do pé (ou das mãos, na reposição) */
void fds_efeito_toque(uint32_t p, int a, int passe, int chuta, int *dir, int *f) {
    int id = r8(p + J_ID), k = 0; double n;
    chute.ate = 0; cruz = 0;
    if (!fds_nota(p, N_VELOCIDADE)) return;
    if (longa(a)) passe = 1;
    if (longa(a) || (a >= 0x30 && a <= 0x35)) cruz = 1;
    if (goleiro(p)) k = a == 0x94 ? r16(p + J_ANIM) == 0x68 ? N_GOL_MAOS : N_GOL_PES : (a >= 0x30 && a <= 0x35) || passe ? N_GOL_PES : 0;
    if (k && *f >= 60) {
        n = lim(95 - vale(k, hoje(p, k)), 0, 94);
        *dir = (*dir + arredonda(gauss() * n * .09)) & 255; *f = (int)(*f * (1 + lim(gauss(), -2, 2) * n * .0025));
        return;
    }
    if (j[id].acao == a && j[id].nota) *dir = (*dir + arredonda(gauss() * (erro_de(j[id].nota, passe ? 13 : 8) + (a == 5 ? lim((62 - j[id].nota) / 32, 0, 1.3) * 13 : 0)))) & 255;     /* no passe curto o companheiro está perto: sem o segundo termo o erro quase não aparecia */
    if (passe) *f = (int)(*f * (1 + lim(gauss(), -2, 2) * (.01 + erro_de(vale(N_DOSAGEM, hoje(p, N_DOSAGEM)), .32))));
    else if (chuta && (a == 4 || primeira(a))) { chute.ate = fds_quadro() + 25; chute.visto = 1u << id; chute.quem = id; chute.forca = *f; }
}
int fds_efeito_cruzamento(void) { return cruz && !r8(DONO); }
int fds_efeito_interno(void) { return interno; }

/* a decisão do computador: cada papel lê a nota do que ele está fazendo */
void fds_efeito_pensa(FdsEmp *e, uint32_t p) {
    int papel = r8(p + 0x383), k = N_POS_DEF;
    if (!fds_nota(p, N_VELOCIDADE)) return;
    if (goleiro(p)) { if (cruz && !r8(DONO)) fds_nota_troca(e, p, N_ALCANCE, vale(N_GOL_CRUZA, hoje(p, N_GOL_CRUZA))); return; }
    if (papel == 0x0D) { fds_nota_troca(e, p, N_PASSE, vale(N_VISAO, fds_nota(p, N_VISAO))); fds_nota_troca(e, p, N_FINALIZA, de_chute(p)); contas[N_DECISAO]++; return; }
    if (papel == 0x10) { fds_nota_troca(e, p, N_POS_OF, vale(N_MOVIMENTA, fds_nota(p, N_MOVIMENTA))); return; }
    if (papel == 0x0F) k = N_MARCACAO; else if (papel == 0x14 || papel == 0x16) k = N_CONTENCAO;
    else if (papel == 0x15) { k = N_ANTECIPA; fds_nota_troca(e, p, N_POS_OF, fds_nota(p, k)); }
    fds_nota_troca(e, p, N_DESARME, vale(k, fds_nota(p, k)));
}
/* Quanto o computador demora entre uma decisão e outra: quem lê mal o lance segue no que estava fazendo por mais tempo. 1 = este quadro ele não pensa. */
int fds_efeito_atraso(uint32_t p) {
    int papel = r8(p + 0x383), a = r8(p + J_ACAO), id = r8(p + J_ID), k, n; double cada = .45;
    if (goleiro(p) || (a > 3 && a != 7) || !(n = fds_nota(p, N_VELOCIDADE))) return 0;
    if (papel == 0x0D) k = N_DECISAO; else if (papel == 0x14 || papel == 0x16) k = N_CONTENCAO; else if (papel == 0x15) k = N_ANTECIPA;
    else if (papel == 0x0F) { k = N_MARCACAO; cada = 1.1; } else if (papel == 0x10) { k = N_MOVIMENTA; cada = 1.1; } else return 0;
    n = fds_nota(p, k);
    if (n >= 70) return 0;
    if (fds_quadro() - j[id].pensou < (70 - n) * cada) { contas[k]++; return 1; }
    j[id].pensou = fds_quadro(); return 0;
}
/* Marcação: com nota alta ele corre para o lado de dentro do rival mais perto (até 10 m); com nota baixa, larga um pouco. */
void fds_efeito_marca(uint32_t p) {
    static int posto_x[23], posto_z[23], jogo_x[23], jogo_z[23];
    int n = fds_nota(p, N_MARCACAO), dono = r8(DONO), lado = r8(p + J_LADO), id = r8(p + J_ID), quem = 0, x, z; double perto = 10 * M, puxa;
    if (!n || goleiro(p) || r8(p + 0x383) != 0x0F || r8(p + J_ACAO) != 7 || dono < 1 || dono > 22 || r8(fds_jog(dono) + J_LADO) == lado) return;
    for (int i = 1; i < 23; i++) {
        uint32_t q = fds_jog(i); double d = hypot(s16(q + J_X) - s16(p + J_X), s16(q + J_Z) - s16(p + J_Z));
        if (r8(q + 1) && r8(q + J_LADO) != lado && !goleiro(q) && d < perto) { perto = d; quem = i; }
    }
    if (!quem || n == 70) return;
    /* o destino que o jogo escolheu fica guardado: a conta parte sempre dele, nunca do que saiu daqui */
    if (s16(p + 0x35A) != posto_x[id] || s16(p + 0x35C) != posto_z[id]) { jogo_x[id] = s16(p + 0x35A); jogo_z[id] = s16(p + 0x35C); }
    puxa = n > 70 ? (n - 70) * .02 : (n - 70) * .007; contas[N_MARCACAO]++;
    x = s16(fds_jog(quem) + J_X) + (int)((lado ? 1.2 : -1.2) * M) - jogo_x[id]; z = s16(fds_jog(quem) + J_Z) - jogo_z[id];
    w16(p + 0x35A, (uint16_t)(jogo_x[id] + (int)(x * puxa))); w16(p + 0x35C, (uint16_t)lim(jogo_z[id] + z * puxa, -8600, 8600));
    posto_x[id] = s16(p + 0x35A); posto_z[id] = s16(p + 0x35C);
}
/* fora de sintonia com o time, ele fica até 2,5 m fora do lugar, em voltas lentas */
void fds_efeito_posto(uint32_t p, int *x, int *z) {
    int n = fds_nota(p, N_COORDENA), id = r8(p + J_ID); double a, t = fds_quadro() / 60.0;
    if (!n || goleiro(p) || n >= 80) return;
    contas[N_COORDENA]++;
    a = (80 - n) / 80.0 * 2.5 * M;
    *x += (int)(a * (sin(t * .31 + id * 1.7) + sin(t * .73 + id * 4.1)) / 2); *z += (int)(a * (sin(t * .27 + id * 2.9) + sin(t * .61 + id * .8)) / 2);
}
double fds_efeito_tranco(uint32_t p) { int n = fds_nota(p, N_EQUILIBRIO); return n ? vale(N_EQUILIBRIO, lim(1 + (70 - n) / 30.0, .25, 2.4)) : 1; }
double fds_efeito_corpo(uint32_t p) {
    int f = fds_nota(p, N_FORCA);
    return f && r8(DONO) == r8(p + J_ID) ? vale(N_PROTECAO, (f + 2 * fds_nota(p, N_PROTECAO)) / 3.0) : f;
}
double fds_efeito_falta(uint32_t p) { int n = humano(p) ? 0 : fds_nota(p, N_DISCIPLINA); return n ? vale(N_DISCIPLINA, lim(1 + (70 - n) / 40.0, .35, 2.1)) : 1; }

/* ---- rotinas do jogo que leem o atributo de sempre ---- */
static int com(CPUState *cpu, uint32_t p, int a, int b, int k) {
    FdsEmp e = { 0 };
    if (!fds_nota(p, k)) return 0;
    contas[k]++; fds_nota_troca(&e, p, a, hoje(p, k)); if (b >= 0) fds_nota_troca(&e, p, b, hoje(p, k));
    func_override_call_original(cpu); fds_nota_volta(&e);
    return 1;
}
static int recompoe(CPUState *c) { return goleiro(c->gpr[4]) ? 0 : com(c, c->gpr[4], N_DESARME, -1, N_ADAPTA); }
static int atento(CPUState *c) { return goleiro(c->gpr[4]) ? 0 : com(c, c->gpr[4], N_DESARME, N_POS_OF, N_CONCENTRA); }
static int intercepta(CPUState *c) { return goleiro(c->gpr[4]) ? 0 : com(c, c->gpr[4], N_REACAO, -1, N_INTERCEPTA); }
static int entra_ou_nao(CPUState *c) { return goleiro(c->gpr[4]) ? 0 : com(c, c->gpr[4], N_DESARME, -1, N_DISCIPLINA); }
static int se_coloca(CPUState *c) { return com(c, c->gpr[4], N_ALCANCE, -1, N_GOL_POS); }
static int sai(CPUState *c) { return com(c, c->gpr[4], N_ALCANCE, -1, cruz && !r8(DONO) ? N_GOL_CRUZA : N_UM_CONTRA_UM); }
static int encaixa(CPUState *c) {       /* devolve 1 = espalma; o jogo quase não separa os níveis, então a nota pesa de novo no resultado */
    uint32_t p = c->gpr[4]; int n = fds_nota(p, N_ENCAIXE), anim = r16(p + J_ANIM), v = r32(JOG + J_VEL) >> 8; double x;
    if (!com(c, p, N_ALCANCE, -1, N_ENCAIXE)) return 0;
    if (r8(0x8007571Cu) == 9 || (anim >= 199 && anim <= 201) || r8(JOG + J_ACAO) == 4 || v < 70) return 1;      /* aqui não há escolha */
    x = (n - 70) * lim((v - 70) / 80.0, .35, 1);                        /* quanto mais forte o chute, mais a mão aparece */
    if (c->gpr[2] & 255) { if (x > 0 && fds_sorte(1000) < x * 20) c->gpr[2] = 0; }
    else if (x < 0 && fds_sorte(1000) < -x * 12) c->gpr[2] = 1;
    return 1;
}
int fds_efeito_larga(CPUState *cpu) {   /* em pé e de frente, o jogo larga 1 bola forte em 10; 0 = larga */
    int n = fds_nota(cpu->gpr[16], N_ENCAIXE);
    if (!n || !goleiro(cpu->gpr[16])) return 0;
    contas[N_ENCAIXE]++; cpu->gpr[2] = fds_sorte(1000) < 100 * pow(2, (70 - n) / 20.0) ? 0u : 1u;
    return 1;
}
static int do_alto(CPUState *c) { return alto() < 200 || goleiro(c->gpr[4]) ? 0 : com(c, c->gpr[4], N_DOMINIO, -1, N_AEREO); }
static int corre_livre(CPUState *cpu) { /* a escolha de quem se desmarca vale para o time inteiro */
    FdsEmp e[23]; memset(e, 0, sizeof e);
    if (!fds_nota(fds_jog(2), N_MOVIMENTA)) return 0;
    for (int i = 1; i < 23; i++) if (r8(fds_jog(i) + 1)) fds_nota_troca(&e[i], fds_jog(i), N_POS_OF, fds_nota(fds_jog(i), N_MOVIMENTA));
    contas[N_MOVIMENTA]++; func_override_call_original(cpu);
    for (int i = 1; i < 23; i++) fds_nota_volta(&e[i]);
    return 1;
}
static int vira(CPUState *cpu) {        /* (quer, atual, limite): quanto o corpo gira num passo */
    int n = quem_anda ? fds_nota(fds_jog(quem_anda), N_AGILIDADE) : 0, l = cpu->gpr[6] & 255;
    if (!n || !l || l >= 0x80) return 0;
    l = arredonda(l * (1 + (n - 70) * .01)); contas[N_AGILIDADE]++;
    cpu->gpr[6] = (uint32_t)(l < 1 ? 1 : l > 0x7F ? 0x7F : l);
    return 0;
}
static int encosta(CPUState *cpu) {     /* o pé ou a cabeça chegou na bola? o corpo mais solto alcança mais longe */
    uint32_t p = cpu->gpr[4]; int n = fds_nota(p, N_MOBILIDADE), confere = cpu->gpr[5] & 255, dela, pos[3]; double r, d;
    if (!n || n == 70) return 0;
    for (int i = 0; i < 3; i++) pos[i] = s16(JOG + J_X + 2 * i);
    dela = r8(p + J_ID) == r8(DONO) || (!r8(0x8007B838u) && r8(0x8007591Au) >= 7);
    func_override_call_original(cpu);
    contas[N_MOBILIDADE]++; r = 96 * (1 + (n - 70) * .009);
    d = hypot(s16(0x1F8000ECu) - s16(0x1F800054u), s16(0x1F8000F0u) - s16(0x1F800084u));
    if (cpu->gpr[2] & 255) { if (d >= r) { cpu->gpr[2] = 0; for (int i = 0; i < 3; i++) w16(JOG + J_X + 2 * i, pos[i]); } }
    else if (dela && n > 70 && d < r && r8(JOG + J_ACAO) != 4 && (!confere || abs(s16(0x1F8000EEu) - s16(0x1F80006Cu)) <= r)) cpu->gpr[2] = 1;
    return 1;
}
static int espalma(CPUState *cpu) {     /* (goleiro, direção, altura, força): para o lado e forte, ou no pé do atacante */
    uint32_t p = cpu->gpr[4]; int n = fds_nota(p, N_REBOTE), campo = r8(p + J_LADO) ? 128 : 0; double r, k;
    if (!n || !goleiro(p)) return 0;
    r = remainder((double)(cpu->gpr[5] & 255) - campo, 256); k = (hoje(p, N_REBOTE) - 60) / 45; contas[N_REBOTE]++;
    if (fabs(r) < 64) r = k > 0 ? mistura(r, r < 0 ? -66 : 66, k) : r * (1 + k);
    cpu->gpr[5] = (uint32_t)((int)floor(r + campo + .5) & 255); cpu->gpr[7] = (uint32_t)((int)cpu->gpr[7] + (int)(k * 14));
    return 0;
}

static void quadro(void) {
    static int ant; int d = r8(DONO);
    if (!fds_partida()) { memset(j, 0, sizeof j); chute.ate = 0; cruz = 0; return; }
    if (d != ant) { ant = d; if (d > 0 && d < 23) j[d].dono_em = fds_quadro(); }
    if (d) cruz = 0;
}
static int comando(const char *a, char *r, int cap) {      /* "efeitos": quantas vezes cada nota entrou em jogo, na ordem do pacote */
    int k;
    if (strncmp(a, "efeitos", 7)) return 0;
    k = snprintf(r, cap, "[");
    for (int i = 0; i < N_TOTAL && k < cap - 16; i++) k += snprintf(r + k, cap - k, "%s%u", i ? "," : "", contas[i]);
    if (strstr(a, "zera")) memset(contas, 0, sizeof contas);
    return k + snprintf(r + k, cap - k, "]");
}
const FdsModulo fds_efeitos = { "efeitos", NULL, quadro, NULL, comando };

PSX_MOD_CONSTRUCTOR(registra_fds_efeitos) {
    FDS_TROCA("recompoe", 0x80125D5Cu, recompoe, 0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFBF001Cu);
    FDS_TROCA("atento", 0x8012EB18u, atento, 0x27BDFFD0u, 0xAFB00020u, 0x00808021u, 0xAFB10024u);
    FDS_TROCA("intercepta", 0x800CF7C8u, intercepta, 0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u);
    FDS_TROCA("entrada", 0x800B8B2Cu, entra_ou_nao, 0x27BDFFD8u, 0xAFB00010u, 0x00808021u, 0xAFB10014u);
    FDS_TROCA("gol_lugar", 0x800F44D8u, se_coloca, 0x27BDFFA0u, 0xAFB00038u, 0x00808021u, 0xAFB60050u);
    FDS_TROCA("gol_sai", 0x800F5E44u, sai, 0x27BDFF98u, 0xAFB10044u, 0x00808821u, 0x24020001u);
    FDS_TROCA("gol_encaixa", 0x80119ED0u, encaixa, 0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u);
    FDS_TROCA("gol_espalma", 0x8011A518u, espalma, 0x27BDFFD0u, 0xAFB50024u, 0x0080A821u, 0xAFB00010u);
    FDS_TROCA("bola_alta", 0x800C30C0u, do_alto, 0x27BDFFC8u, 0xAFB1001Cu, 0x00808821u, 0xAFB00018u);
    FDS_TROCA("desmarca", 0x800EBE58u, corre_livre, 0x3C021F80u, 0x8C420040u, 0x27BDFFD8u, 0xAFB1001Cu);
    FDS_TROCA("vira", 0x80026F50u, vira, 0x00851023u, 0x304700FFu, 0x2CE20081u, 0x10400007u);
    FDS_TROCA("encosta", 0x800B0B30u, encosta, 0x27BDFFD0u, 0xAFB00018u, 0x00808021u, 0xAFB30024u);
}
