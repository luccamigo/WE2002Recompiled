/* Gameplay: cada ajuste em 100 (ou 0, nos que somam) deixa a rotina original intocada. */
#include "fds.h"
#include "historico.h"
#include "taticas.h"
#include "motor_jogo.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { VEL, VEL_BOLA, VEL_GOL, ACEL, FREIO, CANSACO, CHUTE, PASSE, ALT_CHUTE, ALT_PASSE, ERRO, GRAV, QUIQUE, ATRITO, AR, CURVA,
       DUR, FALTAS, CARTOES, CPU_VEL, CPU_CHUTE, CPU_ERRO,
       DIFIC, MENTE, LINHA, AVANCO, LARG, COMPACTO, MARCA, PRESSAO, GOL_DEMORA, GOL_ALCANCE, GOL_SAIDA, CORPO, TRANCO, NP };
static const struct { const char *nome; int padrao, min, max; } def[NP] = {
    { "velocidade", 100, 30, 250 },         /* corrida máxima de todos */
    { "velocidade_com_bola", 100, 30, 250 },
    { "velocidade_goleiro", 100, 30, 250 },
    { "aceleracao", 100, 20, 400 },
    { "freio", 100, 20, 400 },
    { "cansaco", 100, 0, 1000 },            /* 0 = ninguém cansa */
    { "forca_chute", 100, 30, 250 },
    { "forca_passe", 100, 30, 250 },
    { "altura_chute", 100, 0, 400 },
    { "altura_passe", 100, 0, 400 },
    { "erro_direcao", 0, 0, 32 },           /* desvio sorteado, em 1/256 de volta, para cada lado */
    { "gravidade_bola", 100, 20, 300 },
    { "quique", 100, 0, 200 },
    { "atrito_grama", 100, 0, 500 },
    { "resistencia_ar", 100, 0, 500 },
    { "curva", 100, 0, 500 },
    { "duracao_partida", 100, 5, 1000 },
    { "faltas", 100, 0, 800 },
    { "cartoes", 100, 0, 1200 },
    { "cpu_velocidade", 100, 30, 250 },     /* só times sem ninguém no controle */
    { "cpu_forca_chute", 100, 30, 250 },
    { "cpu_erro_direcao", 0, 0, 32 },
    { "dificuldade", 0, 0, 3 },             /* 0 = a das opções do jogo; 1 a 3 = fácil, normal, difícil */
    { "mentalidade", 0, 0, 5 },             /* 0 = a escolhida na partida; 1 a 5 = da mais defensiva à mais ofensiva */
    { "linha_defesa", 0, -15, 25 },         /* metros para a frente */
    { "avanco_ataque", 0, -25, 15 },
    { "largura", 100, 40, 140 },
    { "compactacao", 100, 50, 250 },        /* maior = todos mais perto da linha da bola */
    { "marcacao", 100, 40, 400 },           /* maior = marcador mais colado */
    { "pressao", 0, 0, 5 },                 /* quantos a mais vão em cima de quem tem a bola */
    { "goleiro_demora", 0, -12, 40 },       /* quadros a mais até reagir ao chute */
    { "goleiro_alcance", 100, 20, 300 },     /* raio em volta das mãos em que ele pega a bola */
    { "goleiro_saida", 100, 0, 300 },
    { "colisao_corpo", 100, 0, 250 },
    { "colisao_tranco", 100, 0, 400 },
};
static int v[NP], vt[2][NP];             /* vt: o ajuste que vale para cada time em campo */
#define VT(p, i) vt[r8((p) + J_TIME) & 1][i]

static void poe(int i, int x) { v[i] = x < def[i].min ? def[i].min : x > def[i].max ? def[i].max : x; }
static void carrega(void) {
    const FdsSec *s = fds_acha("gameplay", 0);
    for (int i = 0; i < NP; i++) poe(i, fds_num(s, def[i].nome, def[i].padrao));
}
/* As duas formas do time: com_bola e sem_bola = "x:y" de cada um dos dez, nas mesmas casas da formação.
 * O jogo original põe cada um no lugar só pela bola; aqui o lugar também depende de quem está com ela. */
static struct { int tem[2], d[2][20]; double com; } forma_[2];  /* com: 0 = sem a bola, 1 = com ela, e o caminho entre as duas */
static int transicao = 30;              /* quadros para o time passar de uma forma para a outra */
/* quem tem a bola; solta, vale o último que tocou */
static void posse(void) {
    int d = r8(DONO), t; if (d < 1 || d > 22) d = r8(0x8007B843u);
    if (d < 1 || d > 22) return;
    t = r8(fds_jog(d) + J_TIME) & 1;
    for (int i = 0; i < 2; i++) { double alvo = i == t, passo = 1.0 / transicao, x = alvo - forma_[i].com; forma_[i].com += x > passo ? passo : x < -passo ? -passo : x; }
}
int fds_gameplay_geral(int i) { return v[MENTE + i]; }
/* o que vale agora para cada time: a tática em uso (taticas.c); campo ausente segue o ajuste geral */
static void taticas(void) {
    for (int t = 0; t < 2; t++) {
        const FdsTatica *k = fds_tatica(t, fds_tatica_ativa(t));
        memcpy(vt[t], v, sizeof v);
        for (int i = 0; i < TA_CAMPOS; i++) if (k->e[i] != TA_GERAL) vt[t][MENTE + i] = k->e[i];
        for (int f = 0; f < 2; f++) { forma_[t].tem[f] = k->tem >> f & 1; for (int i = 0; i < 20; i++) forma_[t].d[f][i] = k->d[f][i]; }
    }
}

static int time_cpu(uint32_t p) { return r8(0x800758E9u + (r8(p + J_TIME) & 1)) == 0xFF; }
static int goleiro(uint32_t p) { int id = r8(p + J_ID); return id == 1 || id == 12; }
static int com_bola(uint32_t p) { int d = r8(DONO); return d && d == r8(p + J_ID); }

/* ---- jogadores ---- */
/* Quanto a corrida deste jogador muda. A velocidade é gravada em mais de cem pontos do jogo; por isso o ajuste
 * é no deslocamento do quadro, e o toque de quem conduz acompanha para a bola não ficar para trás. */
static int pct_corrida(uint32_t p) {
    int pct = goleiro(p) ? v[VEL_GOL] : com_bola(p) ? fds_pct(v[VEL], v[VEL_BOLA]) : v[VEL];
    return time_cpu(p) ? fds_pct(pct, v[CPU_VEL]) : pct;
}
/* a nota na corrida cheia: o jogo separa pouco os níveis, e com a bola quase nada (3 = conduzindo na corrida) */
static int pct_nota(uint32_t p) {
    int a = r8(p + J_ACAO), n = fds_nota(p, N_VELOCIDADE);
    if (!n || goleiro(p) || (a > 3 && a != 7) || r32(p + J_VEL) * 10 <= r8(p + 0x34D) * 7) return 100;
    return 100 + (int)lround((n - 70) * (com_bola(p) ? .35 : .25));
}
/* sem bola, conduzindo, girando, corrida da IA; o goleiro usa 130 (se coloca) e 157 (sai do gol) */
static int correndo(int acao) { return acao <= 2 || acao == 7 || acao == 130 || acao == 157; }

static int corre(CPUState *cpu) {       /* (jogador, velocidade desejada, divisor da aceleração) */
    int divi = (int)cpu->gpr[6], nd, n = fds_nota(cpu->gpr[4], N_ACELERA), ac = n ? v[ACEL] * (100 + (n - 70)) / 100 : v[ACEL];
    if (ac == 100 || divi <= 0) return 0;
    nd = v[ACEL] == ac ? divi * 100 / ac : (divi * 100 + ac / 2) / ac;          /* passo = desejada / divisor */
    cpu->gpr[6] = (uint32_t)(nd < 1 ? 1 : nd);
    func_override_call_original(cpu);
    return 1;
}

static int freia(CPUState *cpu) {
    if (v[FREIO] == 100) return 0;
    cpu->gpr[5] = (uint32_t)fds_pct((int)cpu->gpr[5], v[FREIO]);
    func_override_call_original(cpu);
    return 1;
}

/* ---- chute colocado ---- R1 segurado no chute: menos força, efeito e mira no canto; a nota decide o quanto ele acerta */
static uint8_t coloca[23], viu_chute[23];
static int curva_n, curva_lado;         /* o efeito entra depois do passo: a rotina do chute limpa o da bola */
static void entorta(CPUState *cpu) {
    if (!curva_n) return;
    w16(JOG + 0x364, curva_n); w16(JOG + 0x366, curva_lado); curva_n = 0;
    psx_mod_call_guest(cpu, 0x800C2A74u, cpu->gpr[31], 0, 0, 0, 0);        /* a previsão de onde ela cai, já com o efeito */
}
static double mira(int de_x, int de_z, int para_x, int para_z) { return atan2(para_z - de_z, para_x - de_x) * 128 / 3.14159265358979; }
static int chute_colocado(uint32_t q, int dir, int *f, int *h) {
    int gx = r8(q + J_LADO) ? -13088 : 13088, x = (int16_t)r16(JOG + J_X), z = (int16_t)r16(JOG + J_Z), lado, nota = fds_nota(q, N_FINALIZA) ? fds_nota(q, N_FINALIZA) : 70, efeito = fds_nota(q, N_EFEITO) ? fds_nota(q, N_EFEITO) : 70, n;
    double alvo = mira(x, z, gx, 0), d = hypot(gx - x, z), desvio, erro, sai;
    *f = *f * 86 / 100; *h = *h * 92 / 100;
    n = (int)(8.5 - (efeito - 50) * .11); n = n < 3 ? 3 : n > 10 ? 10 : n;
    desvio = remainder(dir - alvo, 256);
    if (fabs(desvio) > 28 || d > 9100) { curva_n = n; curva_lado = desvio > 0 ? 0 : 1; return dir; }       /* longe ou torto: só o efeito */
    /* para o lado que ele apontou; no meio, o canto mais longe */
    { double bate_em = z + tan((dir + (gx < 0 ? 128 : 0)) * 3.14159265358979 / 128) * (gx - x); lado = bate_em > 260 ? 1 : bate_em < -260 ? -1 : z > 0 ? -1 : 1; }
    alvo = mira(x, z, gx, lado * 720); sai = remainder(mira(x, z, gx, lado * 1000) - alvo, 256) > 0 ? 1 : -1;
    erro = .5 + (nota < 88 ? (88 - nota) * .05 : 0) + (r8(q + 0x335) ? 1.5 : 0);
    { double frente = fabs(remainder(alvo - r8(q + J_FRENTE), 256)); if (frente > 40) erro += (frente - 40) * .03; }
    erro *= (fds_sorte(2001) + fds_sorte(2001) + fds_sorte(2001) - 3000) / 1000.0;
    curva_n = n; curva_lado = sai > 0 ? 0 : 1;
    return (int)floor(alvo + sai * d / *f / n * .6 + erro + fds_sorte(1000) / 1000.0) & 255;
}
/* Cavadinha: L1 segurado no chute. Sobe por cima de quem sai e cai atrás da linha; a finalização decide a dosagem. */
static uint8_t cava[23];
static int cavadinha(uint32_t q, int dir, int *f, int *h) {
    int gx = r8(q + J_LADO) ? -13088 : 13088, x = (int16_t)r16(JOG + J_X), z = (int16_t)r16(JOG + J_Z), nota = fds_nota(q, N_FINALIZA) ? fds_nota(q, N_FINALIZA) : 70;
    double alvo = mira(x, z, gx, 0), d = hypot(gx - x, z), sobe = 17 + d / 420, erro = (fds_sorte(2001) + fds_sorte(2001) - 2000) / 2000.0;
    sobe = sobe < 18 ? 18 : sobe > 32 ? 32 : sobe; *h = (int)sobe;
    if (fabs(remainder(dir - alvo, 256)) > 32) { *f = *f * 6 / 10; return dir; }
    { double para = z + tan((dir + (gx < 0 ? 128 : 0)) * 3.14159265358979 / 128) * (gx - x); para = para > 640 ? 640 : para < -640 ? -640 : para; alvo = mira(x, z, gx, (int)para); d = hypot(gx - x, para - z); }
    *f = (int)(d / (sobe + sqrt(sobe * sobe - 180)) * (1 + erro * (.05 + (99 - nota) * .005)));          /* passos até descer à altura de 1 m */
    if (*f < 24) *f = 24; if (*f > 200) *f = 200;
    return (int)floor(alvo + (fds_sorte(2001) - 1000) / 1000.0 * (1 + (99 - nota) * .05) + .5) & 255;
}
static void quer_colocar(uint32_t p, int id, int acao) {
    if (acao != 4 || !fds_fifa()) { coloca[id] = viu_chute[id] = cava[id] = 0; return; }
    if (r8(p + J_CTRL) < 4) { int s = (uint16_t)r16(p + J_SEGURA); if (s & B_L1) cava[id] = 1; else if (s & B_R1) coloca[id] = 1; }
    else if (!viu_chute[id]) {
        int nota = fds_nota(p, N_FINALIZA); double d = hypot((r8(p + J_LADO) ? -13088 : 13088) - (int16_t)r16(p + J_X), (int16_t)r16(p + J_Z)) / 260;
        coloca[id] = nota >= 70 && d > 9 && d < 24 && fds_sorte(100) < (nota - 60) * 3 / 2;
    }
    viu_chute[id] = 1;
}

/* ensaio: "chute_ensaio x z forca altura alvo_z [colocado]" põe um atacante sozinho contra o goleiro e chuta mirando um ponto do gol.
 * Colocado + 2: sem goleiro, e a bola para antes da linha; + 4: o mesmo com o goleiro; "chutes" devolve onde cada um cruzaria. */
static int ec[6], ec_quem, ec_limpo, ec_z[64], ec_n, ec_ant[2];
static void vigia_ensaio(void) {
    int x = (int16_t)r16(JOG + J_X), z = (int16_t)r16(JOG + J_Z);
    if (!ec_limpo || (x == ec_ant[0] && z == ec_ant[1])) return;
    if (x > (ec[5] & 4 ? 12850 : 12500) && x > ec_ant[0] + 40) {
        if (ec_n < 64) ec_z[ec_n++] = z + (z - ec_ant[1]) * (13088 - x) / (x - ec_ant[0]);
        w16(JOG + J_X, 0); w16(JOG + J_Z, 0); w32(JOG + J_VEL, 0); ec_limpo = 0;
    }
    ec_ant[0] = x; ec_ant[1] = z;
}
static void chuta_ensaio(CPUState *cpu, uint32_t p) {
    uint32_t b = JOG, q; int d;
    for (int i = 2; i < 23; i++) if (i != 12) {
        q = fds_jog(i); w16(q + J_X, (uint16_t)(-8000 - 150 * i)); w16(q + J_Z, (uint16_t)((i % 11 - 5) * 900)); w32(q + J_VEL, 0); w8(q + J_ACAO, 0); w8(q + J_PASSO, 0);
    }
    for (int i = 1; i < 23; i += 11) if (r8(fds_jog(i) + J_LADO)) { q = fds_jog(i); w16(q + J_X, 12600); w16(q + J_Z, ec[5] & 2 ? (uint16_t)-7000 : 0); w32(q + J_VEL, 0); w8(q + J_FRENTE, 128); w8(q + J_RUMO, 128); }
    d = (int)psx_mod_call_guest(cpu, 0x80026A58u, cpu->gpr[31], (uint32_t)ec[0], (uint32_t)ec[1], 13088, (uint32_t)ec[4]) & 255;
    w16(p + J_X, (uint16_t)ec[0]); w16(p + J_Z, (uint16_t)ec[1]); w8(p + J_FRENTE, (uint8_t)d); w8(p + J_RUMO, (uint8_t)d);
    w16(b + J_X, (uint16_t)(ec[0] + 110)); w16(b + J_Z, (uint16_t)ec[1]); w16(b + J_Y, (uint16_t)-0x20); w32(b + J_VY, 0); w8(b + J_ACAO, 2);
    ec_limpo = ec[5] & 6; ec_ant[0] = ec[0]; ec_ant[1] = ec[1];
    coloca[r8(p + J_ID)] = ec[5] & 1; psx_mod_call_guest(cpu, 0x800C26F4u, cpu->gpr[31], p, (uint32_t)d, (uint32_t)ec[2], (uint32_t)ec[3]); w8(DONO, 0);
    coloca[r8(p + J_ID)] = 0; entorta(cpu);
}

static int passo(CPUState *cpu) {       /* um passo de um jogador: aqui dentro ele anda e gasta fôlego */
    static int resto[23], sobra[23][2];
    uint32_t p = cpu->gpr[4]; int c = v[CANSACO], id = r8(p + J_ID), antes, gasto, pct, pos[2], acao, notas; FdsEmp e = { 0 };
    if (v[DUR] != 100) c = c * 100 / v[DUR];
    if (id > 22) return 0;
    vigia_ensaio();
    if (ec_quem && id == ec_quem) { ec_quem = 0; chuta_ensaio(cpu, p); }
    if (fds_dribla(cpu, p) || fds_comanda(cpu, p)) return 1;
    pct = pct_corrida(p); acao = r8(p + J_ACAO); notas = fds_nota(p, N_RESISTENCIA) > 0;
    if (!correndo(acao)) pct = 100;
    pct = fds_pct(pct, pct_nota(p));
    if (c == 100 && pct == 100 && !notas && !fds_fifa()) return 0;
    quer_colocar(p, id, acao);
    if (notas) fds_efeito_lance(&e, p, acao);
    antes = r32(p + J_FOLEGO); pos[0] = (int16_t)r16(p + J_X); pos[1] = (int16_t)r16(p + J_Z);
    func_override_call_original(cpu);
    if (notas) fds_nota_volta(&e);
    fds_orienta(p);
    entorta(cpu);
    gasto = antes - r32(p + J_FOLEGO);
    if (gasto > 0 && gasto < 100) {
        int t = (notas ? fds_nota_cansa(p, gasto) * 11 / 10 * c / 100 : gasto * c) + resto[id];
        resto[id] = t % 100;
        gasto = t / 100; w32(p + J_FOLEGO, antes - gasto);
    }
    if (notas) fds_efeito_passo(cpu, p, gasto);
    if (pct != 100 && (correndo(r8(p + J_ACAO)) || (notas && r8(p + J_ACAO) == 3))) for (int e = 0; e < 2; e++) {
        uint32_t q = p + (e ? J_Z : J_X); int d = (int16_t)r16(q) - pos[e], t;
        if (!d || d > 160 || d < -160) { sobra[id][e] = 0; continue; }     /* reposicionado: não é corrida */
        t = d * pct + sobra[id][e];
        sobra[id][e] = t % 100;
        w16(q, (uint16_t)(pos[e] + t / 100));
    }
    return 1;
}

/* O passo inteiro, na cadência que o módulo de animações pede: animação, deslocamento e regras andam juntos. */
static int age(CPUState *cpu) {
    static uint16_t guardado[23]; uint32_t p = cpu->gpr[4], g[4], ra = cpu->gpr[31], c; int id = r8(p + J_ID), n, a0, f0, era, segurado, fino = -1;
    if (id > 22) return 0;
    n = fds_ritmo(p); a0 = r16(p + J_ANIM); f0 = r8(p + J_QUADRO); memcpy(g, &cpu->gpr[4], sizeof g);
    c = r8(p + J_CTRL) < 4 && !r8(p + 0x334) ? 0x80075840u + 8u * r8(p + J_CTRL) : 0; era = c ? r16(c) : 0; segurado = c ? r16(c - 4) : 0;       /* quem joga: a rotina copia os botões daqui */
    if (!n) { guardado[id] |= era; return 1; }      /* o botão apertado espera o próximo passo */
    if (c && guardado[id]) w16(c, era | guardado[id]);
    guardado[id] = 0;
    if (c && fds_fifa()) fino = fds_fino(r8(p + J_CTRL), -1);     /* daqui até o fim do passo, a direção é a do analógico, não a das oito setas */
    if (c && fds_fifa()) fds_passe_carrega(p, r8(p + J_CTRL));
    if (c && fds_fifa()) n = fds_pressa(p, r8(p + J_CTRL), n);
    const int ajuda = c ? -1 : fds_motor_dificuldade(p), dif = r8(0x8007B8A5u); if (ajuda >= 0) w8(0x8007B8A5u, ajuda);   /* companheiro de quem joga: segue a ajuda escolhida, não a dificuldade do adversário */
    for (int i = 0; i < n; i++) {
        if (i) { memcpy(&cpu->gpr[4], g, sizeof g); cpu->gpr[31] = ra; if (c) w16(c, 0); }
        { int x = r16(p + J_X), z = r16(p + J_Z), apressado = i && fds_fifa();
          if (!passo(cpu)) func_override_call_original(cpu);
          if (apressado) { w16(p + J_X, (uint16_t)x); w16(p + J_Z, (uint16_t)z); } }     /* o passo a mais adianta o gesto, não o corpo: andar dois passos num quadro parece teleporte */
        fds_momentos(cpu, p, a0, f0); a0 = r16(p + J_ANIM); f0 = r8(p + J_QUADRO);
    }
    if (ajuda >= 0) w8(0x8007B8A5u, dif);
    if (c && fds_fifa()) fds_cedo_volta();
    if (fino >= 0) fds_fino(0, fino);
    if (c) { w16(c, era); w16(c - 4, segurado); }
    return 1;
}

/* ---- chute ---- */
/* Conferido apertando cada botão com a bola no pé: 4 = chute, 5 = passe, 6 = enfiada, 8 = lançamento/cruzamento.
 * 0x22 a 0x2A são os lances de primeira (cabeça, voleio, bicicleta). O resto é toque, carrinho ou domínio. */
enum { TOQUE, PASSA, CHUTA };
static int tipo_de_lance(int a, int forca) {
    if (a == 5 || a == 6 || a == 8) return PASSA;
    if (a == 4 || (a >= 0x22 && a <= 0x2A)) return CHUTA;
    return forca >= 100 ? CHUTA : TOQUE;                    /* bola parada e afins */
}

static int bate(CPUState *cpu) {        /* (quem, direção, força, altura) */
    uint32_t q = cpu->gpr[4]; int dir = cpu->gpr[5] & 255, f = (int)cpu->gpr[6], h = (int)cpu->gpr[7];
    int id = r8(q + J_ID), acao = r8(q + J_ACAO), tipo = tipo_de_lance(acao, f), erro = v[ERRO], nf = f, nh = h, nd = dir;
    if (q == JOG || id > 22 || fds_efeito_interno()) return 0;
    if (tipo == TOQUE) {
        if (acao == 1 || acao == 2) nf = fds_pct(f, pct_corrida(q));    /* quem conduz mais rápido empurra mais longe */
        if (acao == 0x0B && r8(q + J_PASSO) == 9 && nf < 64 && fds_fifa() && r8(q + J_CTRL) < 4) nf = 64;       /* domínio orientado: a bola vai à frente */
        nf = fds_pct(nf, pct_nota(q)); fds_efeito_conduz(q, acao, &nd, &nf);
    } else {
        int passe = tipo == PASSA, pct = passe ? v[PASSE] : v[CHUTE];
        if (time_cpu(q)) { if (!passe) pct = fds_pct(pct, v[CPU_CHUTE]); erro += v[CPU_ERRO]; }
        if (!passe && acao != 9 && acao != 0x0A && acao != 0x41 && fds_nota(q, N_POTENCIA)) pct = pct * (1000 + (fds_nota(q, N_POTENCIA) - 70) * 6) / 1000;
        nf = fds_pct(f, passe ? pct * fds_passe_pct(q) / 100 : pct); nh = fds_pct(h, passe ? v[ALT_PASSE] : v[ALT_CHUTE]);
        if (nf > 0x7F0) nf = 0x7F0;
        if (!passe && cava[id]) nd = cavadinha(q, dir, &nf, &nh);
        else if (!passe && coloca[id]) nd = chute_colocado(q, dir, &nf, &nh);
        fds_efeito_toque(q, acao, passe, !passe, &nd, &nf);
        if (erro) nd = (nd + fds_sorte(2 * erro + 1) - erro) & 255;
        fds_anim_toque(q); fds_conta_toque(q, passe ? 1 : 2);
        fds_evento(passe ? "passe" : "chute", "\"jogador\":%d,\"modo\":%d,\"acao\":%d,\"anim\":%d,\"forca\":%d,\"altura\":%d,\"direcao\":%d", id, passe ? 0 : cava[id] ? 2 : coloca[id], acao, r16(q + J_ANIM), nf, nh, nd);
    }
    if (nf == f && nh == h && nd == dir) return 0;
    cpu->gpr[5] = (uint32_t)nd; cpu->gpr[6] = (uint32_t)nf; cpu->gpr[7] = (uint32_t)nh;
    func_override_call_original(cpu);
    return 1;
}

/* ---- bola ---- trabalha no rascunho 0x1F8000xx; a previsão da IA usa a mesma rotina, então ela acompanha */
static int bola(CPUState *cpu) {
    enum { VH = 0x1F8000F8, VV = 0x1F8000FC, CUR = 0x1F800100, FORMA = 0x1F800102 };
    int forma = r8(FORMA), h0, v0, h1, v1, c0, mudou;
    if ((forma != 1 && forma != 2) || (v[GRAV] == 100 && v[QUIQUE] == 100 && v[ATRITO] == 100 && v[AR] == 100 && v[CURVA] == 100)) return 0;
    h0 = r32(VH); v0 = r32(VV); c0 = r8(CUR); mudou = c0;
    if (forma == 1 && c0 && v[CURVA] != 100) {      /* o número é "gira a cada n quadros": menor = mais curva */
        mudou = v[CURVA] ? (c0 * 100 + v[CURVA] / 2) / v[CURVA] : 0;
        if (v[CURVA] && mudou < 1) mudou = 1;
        if (mudou > 255) mudou = 255;
        w8(CUR, (uint8_t)mudou);
    }
    func_override_call_original(cpu);
    if (mudou != c0 && r8(FORMA) == 1) w8(CUR, (uint8_t)(c0 + (r8(CUR) - mudou)));
    h1 = r32(VH); v1 = r32(VV);
    if (forma == 2) {
        if (v[ATRITO] != 100 && h0 > 0) {
            h1 = h0 - fds_pct(h0 - h1, v[ATRITO]);
            if (h1 < 0) h1 = 0;
            w32(VH, h1);
            if (h1 < 0x200) w8(FORMA, 0); else w8(FORMA, 2);
        }
        return 1;
    }
    if (v0 > 0 && v1 <= 0) {                        /* bateu no chão */
        if (v[QUIQUE] != 100) { v1 = fds_pct(v1, v[QUIQUE]); if (v1 > -0x2C9) { v1 = 0; w8(FORMA, 2); } w32(VV, v1); }
    } else {
        if (v[GRAV] != 100) w32(VV, v1 + fds_pct(0x2C9, v[GRAV]) - 0x2C9);
        if (v[AR] != 100 && h0 > h1) { h1 = h0 - fds_pct(h0 - h1, v[AR]); w32(VH, h1 < 0 ? 0 : h1); }
    }
    return 1;
}

/* Ensaio: roda a rotina de bola do próprio jogo, com os ajustes de agora, longe da partida, e mede a trajetória.
 * O pedido chega por "ensaio vh vv curva" e é feito na próxima passada da bola; "ensaio" sozinho devolve o resultado. */
static int ens_pede, ens_vh, ens_vv, ens_cur;
static char ens_txt[240];
static int bola_ou_ensaio(CPUState *cpu) {
    enum { INI = 0x1F8000A0, N = 0x70 };
    uint32_t salvo[N / 4]; int passos = 0, topo = 0, quiques = 0, voo = 0, desvio = 0, dist, vv;
    if (!ens_pede) return bola(cpu);
    ens_pede = 0;
    for (int i = 0; i < N / 4; i++) salvo[i] = r32(INI + 4 * i);
    w16(0x1F8000A4, 0); w16(0x1F8000A6, 0xFFE0); w16(0x1F8000A8, 0); w16(0x1F8000F6, 0);
    w32(0x1F8000F8, ens_vh); w32(0x1F8000FC, -ens_vv);
    w8(0x1F800100, (uint8_t)ens_cur); w8(0x1F800101, 1); w8(0x1F800102, ens_vv ? 1 : 2); w8(0x1F800103, 0);
    while (passos < 900 && r8(0x1F800102)) {
        vv = r32(0x1F8000FC); passos++;
        psx_mod_call_guest(cpu, 0x800C20ECu, cpu->gpr[31], (uint32_t)passos, 0, 0, 0);
        int y = -(int16_t)r16(0x1F8000A6);
        if (y > topo) topo = y;
        if (vv > 0 && r32(0x1F8000FC) <= 0) { if (!quiques++) voo = passos; }
    }
    dist = (int16_t)r16(0x1F8000A4); desvio = (int16_t)r16(0x1F8000A8);
    for (int i = 0; i < N / 4; i++) w32(INI + 4 * i, (int)salvo[i]);
    snprintf(ens_txt, sizeof ens_txt, "{\"passos\":%d,\"topo\":%d,\"quiques\":%d,\"voo\":%d,\"x\":%d,\"z\":%d}", passos, topo, quiques, voo, dist, desvio);
    return bola(cpu);
}

/* ---- tempo ---- chamada uma vez por passo do relógio, antes de mostrar os minutos */
static int relogio(CPUState *cpu) {
    static int antes, resto; int agora = r32(RELOGIO), passo = antes - agora;
    (void)cpu;
    if (v[DUR] != 100 && passo > 0 && passo < 64) {
        int t = passo * 100 + resto;
        resto = t % v[DUR];
        agora = antes - t / v[DUR];
        if (agora < 0) agora = 0;
        w32(RELOGIO, agora);
    } else resto = 0;
    antes = agora;
    return 0;
}

/* ---- arbitragem ---- */
static int julgando, faltas, cartoes;   /* os ajustes, já com a disciplina de quem deu o carrinho */
/* 0x8007B89C diz a falta: 1 = simples, 2 = amarelo, 3 = vermelho. Quem chama ainda pode mudar o valor, então ele é lido no quadro seguinte.
   0x80075568 + time * 23 + vaga guarda os cartões do jogo: 1 = amarelo, 2 = dois amarelos, 4 ou mais = vermelho. */
#define FALTA_TIPO 0x8007B89Cu
#define CARTOES_DO_JOGO 0x80075568u
static struct { uint32_t a, b; int amarelo; } apito;
static int marca_falta(uint32_t a, uint32_t b) {
    if (!fds_fifa()) return 0;
    apito.a = a; apito.b = b; apito.amarelo = r8(CARTOES_DO_JOGO + (uint32_t)((r8(a + J_TIME) & 1) * 23 + r8(a + J_VAGA))); return 1;
}
static void apita(void) {
    const int k = r8(FALTA_TIPO), lado = r8(apito.a + J_LADO) ? -1 : 1, x = (int16_t)r16(0x8007B820u) * lado, z = abs((int16_t)r16(0x8007B822u)); int c;
    if (!apito.a) return;
    c = k == 3 ? 2 : k != 2 ? 0 : apito.amarelo ? 3 : 1;
    fds_evento("falta", "\"jogador\":%d,\"sofreu\":%d,\"cartao\":%d", r8(apito.a + J_ID), r8(apito.b + J_ID), c);
    fds_lance(L_FALTA, r8(apito.a + J_ID), r8(apito.b + J_ID), c, 0);
    fds_faixa_falta(r8(apito.a + J_ID), c, x < -0x23E2 && z < 0x12F4); apito.a = 0;
}
static int carrinho(CPUState *cpu) {    /* a falta do carrinho é decidida em outra rotina */
    const uint32_t a = cpu->gpr[4], b = cpu->gpr[5];
    if (!fds_ligado || !fds_fifa()) return 0;
    func_override_call_original(cpu);
    if (cpu->gpr[2] & 255) marca_falta(a, b);
    return 1;
}
static int falta(CPUState *cpu) {       /* (quem deu o carrinho, quem sofreu) → 1 = falta marcada */
    uint32_t a = cpu->gpr[4], b = cpu->gpr[5]; double d;
    if (!fds_ligado) return 0;
    d = fds_efeito_falta(a); faltas = (int)(v[FALTAS] * d); cartoes = (int)(v[CARTOES] * (d > 1 ? 1 + (d - 1) * .6 : d));
    if (faltas < 100 && fds_sorte(100) >= faltas) { w8(b + 0x335, 8); w16(a + 0x364, 1); cpu->gpr[2] = 0; return 1; }
    julgando = faltas != 100 || cartoes != 100;
    func_override_call_original(cpu);
    julgando = 0;
    if (cpu->gpr[2] && marca_falta(a, b)) return 1;
    if (cpu->gpr[2]) { fds_evento("falta", "\"jogador\":%d,\"sofreu\":%d,\"cartao\":%d", r8(a + J_ID), r8(b + J_ID), r8(0x8007B89Cu)); fds_lance(L_FALTA, r8(a + J_ID), r8(b + J_ID), r8(0x8007B89Cu) & 3, 0); }
    return 1;
}
static int sorteia(CPUState *cpu) {     /* sorteio do jogo; só interfere enquanto a falta é decidida */
    int n = (int)cpu->gpr[4];
    if (n == 10 && cpu->gpr[31] == 0x80112BACu) return fds_efeito_larga(cpu);
    if (!julgando) return 0;
    if (n == 100 && faltas > 100) {     /* chance da falta: compara com 1 ou 12 em 100 */
        cpu->gpr[2] = (uint32_t)(fds_sorte(100) * 100 / faltas); return 1;
    }
    if (n == 12 && cartoes != 100) {    /* 0 = cartão; no original, 1 em 12 */
        cpu->gpr[2] = fds_sorte(1200) < cartoes ? 0u : 1u; return 1;
    }
    return 0;
}

/* ---- posicionamento ---- */
static int s16(uint32_t a) { return (int16_t)r16(a); }
static int entre(int x, int a, int b) { return x < a ? a : x > b ? b : x; }
static int raiz(int n) { int r = 0; for (int b = 1 << 15; b; b >>= 1) if ((int64_t)(r + b) * (r + b) <= n) r += b; return r; }

#define CASAS TA_CASAS
/* alvos: no mesmo instante, o lugar que o jogo daria e o que a forma dá, somados sem e com a bola */
static int alvos_; static double alvo_[2][23][5];
/* a conta do jogo, com o jogador na casa da forma f; sem a forma, na dele mesmo */
static void lugar(CPUState *cpu, int t, int i, int f, int *x, int *z) {
    uint32_t p = cpu->gpr[4], px = cpu->gpr[5], pz = cpu->gpr[6], cx = CASAS + (uint32_t)(t * 20 + i), cy = cx + 10; int ax = r8(cx), ay = r8(cy);
    if (f < 2 && forma_[t].tem[f]) { w8(cx, (uint8_t)forma_[t].d[f][i * 2]); w8(cy, (uint8_t)forma_[t].d[f][i * 2 + 1]); }
    func_override_call_original(cpu);
    w8(cx, (uint8_t)ax); w8(cy, (uint8_t)ay); *x = s16(px); *z = s16(pz);
    cpu->gpr[4] = p; cpu->gpr[5] = px; cpu->gpr[6] = pz;
}
static int posto(CPUState *cpu) {       /* (jogador, &x, &z): lugar dele na formação para a bola de agora */
    uint32_t p = cpu->gpr[4], px = cpu->gpr[5], pz = cpu->gpr[6]; int funcao = r8(p + 0x325), frente = r8(p + J_LADO) ? -1 : 1, x, z, m, t = r8(p + J_TIME) & 1;
    if (fds_motor_posto(p, &x, &z)) { w16(px, x); w16(pz, z); return 1; }
    const int *w = vt[t], id = r8(p + J_ID), formas = (forma_[t].tem[0] || forma_[t].tem[1]) && !goleiro(p) && id > 1 && id < 23 && r8(SUBFASE) == 1,
        ordens = r8(SUBFASE) == 1 && (fds_tatica_ordem(p, 0) || fds_tatica_ordem(p, 1));
    if (!w[LINHA] && !w[AVANCO] && w[LARG] == 100 && w[COMPACTO] == 100 && !formas && !ordens && !fds_nota(p, N_COORDENA)) return 0;
    if (formas) {
        const int i = (id - 2) % 11; const double c = forma_[t].com; int a[2] = { 0, 0 }, b[2] = { 0, 0 };
        if (c < 1) lugar(cpu, t, i, 0, &a[0], &a[1]);
        if (c > 0) lugar(cpu, t, i, 1, &b[0], &b[1]);
        x = (int)(a[0] * (1 - c) + b[0] * c); z = (int)(a[1] * (1 - c) + b[1] * c);
        if (alvos_ && (c <= 0 || c >= 1)) {
            double *k = alvo_[c >= 1][id]; int o[2]; lugar(cpu, t, i, 2, &o[0], &o[1]);
            k[0]++; k[1] += frente * o[0] / 260.0 + 51.1; k[2] -= frente * o[1] / 260.0; k[3] += frente * x / 260.0 + 51.1; k[4] -= frente * z / 260.0;
        }
    } else { func_override_call_original(cpu); x = s16(px); z = s16(pz); }
    if (w[COMPACTO] != 100) { int b = s16(0x80061E08u); x = b + (x - b) * 100 / w[COMPACTO]; }
    m = funcao <= 8 ? w[LINHA] * 2 : funcao <= 13 ? w[LINHA] + w[AVANCO] : w[AVANCO] * 2;   /* zaga, meio, ataque */
    fds_efeito_posto(p, &x, &z);
    x += frente * m * 130;                                                                  /* 260 unidades = 1 m */
    z = fds_pct(z, w[LARG]);
    if (ordens) fds_tatica_posto(t, (id - 2) % 11, frente, forma_[t].com, &x, &z);
    w16(px, (uint16_t)entre(x, -0x32A0, 0x32A0));
    w16(pz, (uint16_t)entre(z, -0x2070, 0x2070));
    return 1;
}

static int marca(CPUState *cpu) {       /* (marcador, quem ele marca, &x, &z) */
    uint32_t alvo = JOG + (cpu->gpr[5] & 255) % 0x18 * JOG_TAM, px = cpu->gpr[6], pz = cpu->gpr[7]; int ax, az, m = VT(cpu->gpr[4], MARCA);
    if (m == 100) return 0;
    func_override_call_original(cpu);
    ax = s16(alvo + J_X); az = s16(alvo + J_Z);
    w16(px, (uint16_t)entre(ax + (s16(px) - ax) * 100 / m, -0x32A0, 0x32A0));
    w16(pz, (uint16_t)entre(az + (s16(pz) - az) * 100 / m, -0x2070, 0x2070));
    return 1;
}

static uint32_t aperta;                 /* um bit por jogador que deixa o lugar para pressionar a bola */
static void escolhe_pressao(void) {
    int dono = r8(DONO), lado, d[23]; uint32_t b;
    aperta = 0;
    int quantos;
    if (fds_motor_on() || r8(SUBFASE) != 1 || dono < 1 || dono > 22) return;
    b = fds_jog(dono); lado = r8(b + J_LADO); quantos = vt[(r8(b + J_TIME) & 1) ^ 1][PRESSAO];
    for (int i = 1; i < 23; i++) {
        uint32_t p = fds_jog(i); int dx = s16(p + J_X) - s16(b + J_X), dz = s16(p + J_Z) - s16(b + J_Z);
        d[i] = !r8(p + 1) || goleiro(p) || r8(p + J_LADO) == lado || !r8(p + 0x334) || i == r8(0x8007B846u + 2 * (lado ^ 1)) ? 0x7FFFFFFF : dx * dx + dz * dz;
    }
    for (int i = 1; i < 23; i++) if (d[i] < 6500 * 6500 && fds_tatica_ordem(fds_jog(i), 0) == TA_PRESSIONA) { aperta |= 1u << i; d[i] = 0x7FFFFFFF; }       /* a ordem dele é essa, além dos outros */
    for (int n = 0; n < quantos; n++) {
        int m = 0;
        for (int i = 1; i < 23; i++) if (d[i] < (m ? d[m] : 6500 * 6500)) m = i;      /* até 25 m */
        if (!m) return;
        aperta |= 1u << m; d[m] = 0x7FFFFFFF;
    }
}
static int pensa(CPUState *cpu) {       /* a IA de um jogador; depois dela, quem pressiona troca de destino */
    uint32_t p = cpu->gpr[4], b; int id = r8(p + J_ID), vai = id < 23 && (aperta >> id & 1), t = r8(p + J_TIME) & 1, ordem; FdsEmp e = { 0 };
    if (fds_motor_on() && id < 23) { fds_efeito_pensa(&e, p); func_override_call_original(cpu); fds_nota_volta(&e); fds_motor_pensa(p); return 1; }
    ordem = id < 23 && r8(SUBFASE) == 1 && r8(DONO) != id ? fds_tatica_ordem(p, forma_[t].com > .5) : 0;
    if (id > 22 || (!vai && !ordem && !fds_nota(p, N_VISAO))) return 0;
    if (!vai && fds_efeito_atraso(p)) { w16(p + J_APERTA, 0); w16(p + J_SEGURA, r16(p + 0x36E)); w8(p + 0x336, 0); return 1; }     /* o que o jogo faz nos quadros em que ele não pensa */
    fds_efeito_pensa(&e, p);
    func_override_call_original(cpu);
    fds_nota_volta(&e);
    if (!vai) fds_efeito_marca(p);
    if ((!vai && !ordem) || r8(p + J_ACAO) != 7) return 1;  /* só quem está correndo sem bola */
    if (!vai) {                                             /* a ordem vale até para quem ia sair do lugar por conta própria */
        int x = s16(p + 0x35A), z = s16(p + 0x35C), dx, dz;
        fds_tatica_posto(t, (id - 2) % 11, r8(p + J_LADO) ? -1 : 1, forma_[t].com, &x, &z);
        x = entre(x, -0x32A0, 0x32A0); z = entre(z, -0x2070, 0x2070); dx = x - s16(p + J_X); dz = z - s16(p + J_Z);
        w16(p + 0x35A, (uint16_t)x); w16(p + 0x35C, (uint16_t)z);
        { const int perto = ordem == TA_BUSCA && forma_[t].com > .5 ? 900 : 1800; if (dx * dx + dz * dz > perto * perto) w16(p + J_SEGURA, r16(p + J_SEGURA) | r16(0x80075888u + 2u * r8(p + J_CTRL))); }     /* longe, vai correndo */
        return 1;
    }
    b = fds_jog(r8(DONO));
    w16(p + 0x35A, r16(b + J_X)); w16(p + 0x35C, r16(b + J_Z));
    w8(p + 0x34B, 0x30);
    w16(p + J_SEGURA, r16(p + J_SEGURA) | r16(0x80075888u + 2u * r8(p + J_CTRL)));     /* botão de correr */
    return 1;
}

/* ---- goleiro ---- */
static int sai_do_gol(CPUState *cpu) {  /* adversário com a bola: decide se o goleiro abafa */
    uint32_t p = cpu->gpr[4], b; int dono = r8(DONO), gx = r8(p + J_LADO) ? 0x3320 : -0x3320, dx, dz, d, sai = v[GOL_SAIDA], nota = fds_nota(p, N_UM_CONTRA_UM);
    if (nota) sai = fds_pct(sai, nota < 75 ? 100 - (75 - nota) * 8 / 5 : 25 + nota);
    if (sai == 100) return 0;
    if (dono < 1 || dono > 22 || r8(fds_jog(dono) + J_LADO) == r8(p + J_LADO)) return sai == 0;
    b = fds_jog(dono); dx = s16(b + J_X) - gx; dz = s16(b + J_Z); d = raiz(dx * dx + dz * dz);
    if (sai < 100) return d > 65 * sai;   /* 25 m por 100% */
    if (d > 1430 + (sai - 100) * 29) return 0;     /* 5,5 m, mais 11 m a cada 100% */
    w16(p + J_SEGURA, r16(0x800758CEu + 2u * r8(p + J_CTRL)));
    return 1;
}
static int alcanca(CPUState *cpu) {     /* a bola está nas mãos dele? a1 = raio, de 64 a 256 conforme o lance */
    int nota = fds_nota(cpu->gpr[4], fds_efeito_cruzamento() ? N_GOL_CRUZA : N_ALCANCE), pct = nota ? v[GOL_ALCANCE] * (1000 + (nota - 75) * 10) / 1000 : v[GOL_ALCANCE];
    cpu->gpr[5] = (uint32_t)fds_pct((int)cpu->gpr[5], pct);
    return 0;
}
static void demora(void) {              /* tabela do jogo: quanto cada nível de defesa antecipa a reação */
    static const int16_t era[8] = { -3, -2, -2, -1, -1, -1, 0, 0 };
    static int posta;
    uint32_t t = 0x80139604u; int nova = v[GOL_DEMORA], n, d = r8(0x8007B843u);
    if (d > 0 && d < 23) for (int i = 1; i < 23; i += 11) {          /* a tabela é uma só: vale para o goleiro que espera o chute */
        uint32_t p = fds_jog(i); int nota = fds_nota(p, N_REFLEXOS);
        if (nota && r8(p + J_LADO) != r8(fds_jog(d) + J_LADO)) nova += (int)lround((75 - nota) / 6.0);
    }
    if (!nova && !posta) return;
    for (int i = 0; i < 8; i++) { n = era[i] - s16(t + 2 * i); if (!i) posta = n; if (n != posta || abs(n) > 60) return; }   /* a tabela dele, com ou sem o nosso desconto (um estado salvo traz o de antes) */
    for (int i = 0; i < 8; i++) w16(t + 2 * i, (uint16_t)(era[i] - nova));
    posta = nova;
}

/* Quem perde o tranco. Com as notas, a força decide na chance, e o resultado vale enquanto os dois estão encostados. */
static uint32_t perde(uint32_t p, uint32_t q) {
    static struct { uint32_t quadro, quem; } par[23][23]; const double fa = fds_efeito_corpo(p), fb = fds_efeito_corpo(q); int a = r8(p + J_ID), b = r8(q + J_ID); uint32_t agora = fds_quadro();
    if (!fa || !fb || a > 22 || b > 22) return r8(q + 0x353) < r8(p + 0x353) - 2 ? q : p;
    if (!par[a][b].quem || agora - par[a][b].quadro > 20) par[a][b].quem = fds_sorte(1000) < 1000 / (1 + exp((fb - fa) / 9.0)) ? q : p;
    par[a][b].quadro = agora;
    return par[a][b].quem;
}

/* ---- contato ---- a rotina original com o tamanho do corpo e o peso do tranco soltos */
static void tranco(uint32_t p) {
    int t = v[TRANCO];
    w8(p + 0x335, (uint8_t)(t ? entre((3 * t * (int)(100 * fds_efeito_tranco(p)) / 100 + fds_sorte(100)) / 100, 1, 12) : 0));
    if (t > 100) w32(p + J_VEL, r32(p + J_VEL) * (1300 - t) / 1200);
}
static int esbarra(CPUState *cpu) {     /* (1 = só quem aparece na tela) */
    int so = cpu->gpr[4] & 255, r = fds_pct(144, v[CORPO]);
    if (v[CORPO] == 100 && v[TRANCO] == 100 && !fds_nota(fds_jog(2), N_FORCA)) return 0;
    for (int i = 1; i < 23; i++) { uint32_t p = fds_jog(i); if (r8(p + 0x335)) w8(p + 0x335, r8(p + 0x335) - 1); }
    for (int i = 1; i < 22; i++) {
        uint32_t p = fds_jog(i);
        if (!r8(p + 1) || (so && r8(p + 0x338))) continue;
        for (int j = i + 1; j < 23; j++) {
            uint32_t q = fds_jog(j); int dx, dz, d, e, mx, mz;
            if (!r8(q + 1) || (so && r8(q + 0x338))) continue;
            dx = s16(q + J_X) - s16(p + J_X); dz = s16(q + J_Z) - s16(p + J_Z); d = dx * dx + dz * dz;
            if (d > r * r) continue;
            if (r8(p + J_LADO) != r8(q + J_LADO)) tranco(perde(p, q));
            d = raiz(d); e = (r - d) / 2 + 2;
            if (!d) dx = d = 1;
            mx = dx * e / d; mz = dz * e / d;
            if (!s16(p + J_Y) && !s16(q + J_Y)) {
                if (r32(p + J_VEL) + r32(q + J_VEL)) {      /* andando: escorregam para o lado em vez de travar */
                    if (abs(dz) < abs(dx)) mz += dz > 0 ? 8 : -8; else mx += r32(q + 8) < r32(p + 8) ? -8 : 8;
                }
            } else for (int k = 0; k < 2; k++) {
                uint32_t o = k ? q : p;
                if (!goleiro(o)) { w32(o + 8, r32(o + 8) * 8 / 10); w32(o + 16, r32(o + 16) * 8 / 10); }
            }
            w16(p + J_X, (uint16_t)(s16(p + J_X) - mx)); w16(p + J_Z, (uint16_t)(s16(p + J_Z) - mz));
            w16(q + J_X, (uint16_t)(s16(q + J_X) + mx)); w16(q + J_Z, (uint16_t)(s16(q + J_Z) + mz));
        }
    }
    return 1;
}

/* ---- escolhas do jogo que o projeto pode travar ---- */
static void trava(uint32_t a, int novo, int *era, int *posto_) {
    int agora = r8(a);
    if (novo < 0) { if (*posto_ >= 0 && agora == *posto_) w8(a, (uint8_t)*era); *posto_ = -1; return; }
    if (agora != *posto_) *era = agora;
    if (agora != novo) w8(a, (uint8_t)novo);
    *posto_ = novo;
}
/* ---- medidas ---- o que os jogadores fizeram, somado quadro a quadro com a bola rolando ("Antes e depois") */
static struct { double n, bx, bxx, d[3], bd[3], larg, nl, marca, nm, perto, np, gol, ng, vel, nv, tropeca, junto; } med;
static struct { double n, d[3], larg, marca, nm, perto, np; } medt[2];       /* o mesmo, só de um time */
static double dist(uint32_t a, uint32_t b) {
    double x = (int16_t)r16(a + J_X) - (int16_t)r16(b + J_X), z = (int16_t)r16(a + J_Z) - (int16_t)r16(b + J_Z); return sqrt(x * x + z * z) / 260;
}
static void mede(void) {
    int dono = r8(DONO); double bx = (int16_t)r16(JOG + J_X) / 260.0;
    if (r8(SUBFASE) != 1 || r8(PARADA)) return;
    for (int l = 0; l < 2; l++) {           /* fundura = metros à frente do próprio gol */
        double s[3] = { 0 }, z0 = 1e9, z1 = -1e9, b = (l ? -bx : bx) + 50.3; int c[3] = { 0 }, t = 0;
        for (int i = 1; i < 23; i++) {
            uint32_t p = fds_jog(i); int f = r8(p + 0x325), g = f <= 8 ? 0 : f <= 13 ? 1 : 2; double x = (int16_t)r16(p + J_X) / 260.0, z = (int16_t)r16(p + J_Z) / 260.0;
            if (!r8(p + 1) || goleiro(p) || (r8(p + J_LADO) & 1) != l) continue;
            s[g] += (l ? -x : x) + 50.3; c[g]++; t = r8(p + J_TIME) & 1; if (z < z0) z0 = z; if (z > z1) z1 = z;
        }
        if (!c[0] || !c[1] || !c[2]) continue;
        med.n++; med.bx += b; med.bxx += b * b; med.larg += z1 - z0; med.nl++; medt[t].n++; medt[t].larg += z1 - z0;
        for (int g = 0; g < 3; g++) { s[g] /= c[g]; medt[t].d[g] += s[g]; med.d[g] += s[g]; med.bd[g] += s[g] * b; }
    }
    for (int i = 1; i < 23; i++) {
        uint32_t p = fds_jog(i); int m = r8(p + 0x37C);
        if (!r8(p + 1)) continue;
        med.tropeca += r8(p + 0x335) > 0; med.vel += r32(p + J_VEL); med.nv++;
        if (r8(p + 0x383) == 15 && m > 0 && m < 23) { double x = dist(p, fds_jog(m)); int t = r8(p + J_TIME) & 1; med.marca += x; med.nm++; medt[t].marca += x; medt[t].nm++; }
        for (int j = i + 1; j < 23; j++) if (r8(fds_jog(j) + 1) && dist(p, fds_jog(j)) < .55) med.junto++;
    }
    if (dono > 0 && dono < 23) {
        uint32_t q = fds_jog(dono); int l = r8(q + J_LADO) & 1; double v4[4] = { 99, 99, 99, 99 };
        for (int i = 1; i < 23; i++) {
            uint32_t p = fds_jog(i); double x = dist(p, q);
            if (!r8(p + 1) || goleiro(p) || (r8(p + J_LADO) & 1) == l) continue;
            for (int k = 0; k < 4; k++) if (x < v4[k]) { double t = v4[k]; v4[k] = x; x = t; }
        }
        med.perto += (v4[0] + v4[1] + v4[2] + v4[3]) / 4; med.np++; { int t = (r8(q + J_TIME) & 1) ^ 1; medt[t].perto += (v4[0] + v4[1] + v4[2] + v4[3]) / 4; medt[t].np++; }
        for (int i = 1; i < 23; i += 11) { uint32_t p = fds_jog(i); int e = r8(p + J_LADO) & 1; double gx = e ? 51.08 : -51.08, qx = (int16_t)r16(q + J_X) / 260.0, qz = (int16_t)r16(q + J_Z) / 260.0, x = (int16_t)r16(p + J_X) / 260.0, z = (int16_t)r16(p + J_Z) / 260.0;
            if (e != l && hypot(qx - gx, qz) < 25) { med.gol += hypot(x - gx, z); med.ng++; } }
    }
}
/* onde cada um ficou em média, com e sem a bola, em metros: frente a partir do próprio gol, direita a partir do meio */
static struct { double n[2], s[2][23][2]; } mapa_[2];
static void mede_mapa(void) {
    int d = r8(DONO), quem; if (r8(SUBFASE) != 1 || r8(PARADA)) return;
    if (d < 1 || d > 22) d = r8(0x8007B843u);
    if (d < 1 || d > 22) return;
    quem = r8(fds_jog(d) + J_TIME) & 1;
    for (int t = 0; t < 2; t++) mapa_[t].n[t == quem]++;
    for (int i = 1; i < 23; i++) {
        uint32_t p = fds_jog(i); int t = r8(p + J_TIME) & 1; double f = r8(p + J_LADO) ? -1 : 1;
        mapa_[t].s[t == quem][i][0] += f * (int16_t)r16(p + J_X) / 260.0 + 51.1; mapa_[t].s[t == quem][i][1] -= f * (int16_t)r16(p + J_Z) / 260.0;
    }
}
static int mapa(const char *a, char *r, int cap) {
    int k = snprintf(r, cap, "{\"times\":[");
    for (int t = 0; t < 2; t++) {
        k += snprintf(r + k, cap - k, "%s{\"vaga\":%d,\"formas\":%d", t ? "," : "", r8(TIMES + t), forma_[t].tem[0] + 2 * forma_[t].tem[1]);
        for (int c = 0; c < 2; c++) {
            double n = mapa_[t].n[c] > 0 ? mapa_[t].n[c] : 1; int m = 0;
            k += snprintf(r + k, cap - k, ",\"%s\":{\"quadros\":%.0f,\"lugar\":[", c ? "com" : "sem", mapa_[t].n[c]);
            for (int i = 1; i < 23; i++) if ((r8(fds_jog(i) + J_TIME) & 1) == t) k += snprintf(r + k, cap - k, "%s[%.1f,%.1f]", m++ ? "," : "", mapa_[t].s[c][i][0] / n, mapa_[t].s[c][i][1] / n);
            k += snprintf(r + k, cap - k, "]}");
        }
        k += snprintf(r + k, cap - k, "}");
    }
    k += snprintf(r + k, cap - k, "]}");
    if (strstr(a, "zera")) memset(mapa_, 0, sizeof mapa_);
    return k;
}
static int alvos(const char *a, char *r, int cap) {   /* [jogador, contas, frente e lado do jogo, frente e lado da forma] */
    int k = snprintf(r, cap, "{");
    for (int c = 0; c < 2; c++) {
        int m = 0; k += snprintf(r + k, cap - k, "%s\"%s\":[", c ? "," : "", c ? "com" : "sem");
        for (int i = 1; i < 23; i++) { const double *v = alvo_[c][i]; if (v[0] > 0) k += snprintf(r + k, cap - k, "%s[%d,%.0f,%.1f,%.1f,%.1f,%.1f]", m++ ? "," : "", i, v[0], v[1] / v[0], v[2] / v[0], v[3] / v[0], v[4] / v[0]); }
        k += snprintf(r + k, cap - k, "]");
    }
    k += snprintf(r + k, cap - k, "}");
    if (strstr(a, "zera")) memset(alvo_, 0, sizeof alvo_), alvos_ = 1;
    return k;
}
static int medidas(const char *a, char *r, int cap) {
    static const char *const nome[3] = { "defesa", "meio", "ataque" }; double n = med.n > 0 ? med.n : 1, det = n * med.bxx - med.bx * med.bx; int k;
#define DIV(x, y) ((y) > 0 ? (x) / (y) : 0)
    k = snprintf(r, cap, "{\"quadros\":%.0f,\"bola\":%.2f", med.n / 2, med.bx / n);
    for (int g = 0; g < 3; g++) {           /* reta fundura × bola: "no_meio" compara partidas com a bola em lugares diferentes */
        double inc = det > 1 ? (n * med.bd[g] - med.bx * med.d[g]) / det : 0, cte = (med.d[g] - inc * med.bx) / n;
        k += snprintf(r + k, cap - k, ",\"%s\":%.2f,\"%s_no_meio\":%.2f,\"%s_acompanha\":%.2f", nome[g], med.d[g] / n, nome[g], cte + inc * 50.3, nome[g], inc);
    }
    k += snprintf(r + k, cap - k, ",\"largura\":%.2f,\"marcacao\":%.2f,\"pressao\":%.2f,\"goleiro\":%.2f,\"velocidade\":%.2f,\"tropecos\":%.3f,\"encostados\":%.3f,\"times\":[",
        DIV(med.larg, med.nl), DIV(med.marca, med.nm), DIV(med.perto, med.np), DIV(med.gol, med.ng), DIV(med.vel, med.nv), med.tropeca * 2 / n, med.junto * 2 / n);
    for (int t = 0; t < 2; t++) k += snprintf(r + k, cap - k, "%s{\"defesa\":%.2f,\"meio\":%.2f,\"ataque\":%.2f,\"largura\":%.2f,\"marcacao\":%.2f,\"pressao\":%.2f}", t ? "," : "",
        DIV(medt[t].d[0], medt[t].n), DIV(medt[t].d[1], medt[t].n), DIV(medt[t].d[2], medt[t].n), DIV(medt[t].larg, medt[t].n), DIV(medt[t].marca, medt[t].nm), DIV(medt[t].perto, medt[t].np));
    k += snprintf(r + k, cap - k, "]}");
    if (strstr(a, "zera")) { memset(&med, 0, sizeof med); memset(medt, 0, sizeof medt); }
    return k;
}

static void quadro(void) {
    static int era[3], posto_[3] = { -1, -1, -1 };
    taticas();
    if (r8(FASE) != 6) { posto_[0] = posto_[1] = posto_[2] = -1; aperta = 0; apito.a = 0; return; }
    apita();
    trava(0x8007B8A5u, v[DIFIC] - 1, &era[0], &posto_[0]);
    for (int t = 0; t < 2; t++) trava(0x800758FFu + t, vt[t][MENTE] - 1, &era[1 + t], &posto_[1 + t]);
    demora(); escolhe_pressao(); posse(); mede(); mede_mapa();
}

static int comando(const char *a, char *r, int cap) {
    if (!strncmp(a, "falta ", 6)) {     /* de teste: apita agora a falta deste tipo, de um jogador em outro */
        int k = 0, q = 0, s = 0; if (sscanf(a + 6, "%d %d %d", &k, &q, &s) != 3 || k < 1 || k > 3 || q < 1 || q > 22 || s < 1 || s > 22 || !fds_fifa()) return 0;
        w8(FALTA_TIPO, (uint8_t)k); w8(FALTA_TIPO - 0x58, (uint8_t)q); w8(FALTA_TIPO - 0x57, (uint8_t)s); w8(fds_jog(s) + J_ACAO, 0x10); w8(fds_jog(s) + J_PASSO, 0);
        marca_falta(fds_jog(q), fds_jog(s)); w8(SUBFASE, 6); w8(SUBFASE + 1, 0); return snprintf(r, (size_t)cap, "{\"falta\":%d}", k);
    }
    if (!strcmp(a, "gameplay")) {
        int n = snprintf(r, cap, "{");
        for (int i = 0; i < NP && n < cap - 48; i++) n += snprintf(r + n, cap - n, "%s\"%s\":%d", i ? "," : "", def[i].nome, v[i]);
        return n + snprintf(r + n, cap - n, "}");
    }
    if (!strncmp(a, "medidas", 7)) return medidas(a, r, cap);
    if (!strncmp(a, "mapa", 4)) return mapa(a, r, cap);
    if (!strncmp(a, "alvos", 5)) return alvos(a, r, cap);
    if (!strcmp(a, "chutes")) {
        int n = snprintf(r, cap, "[");
        for (int i = 0; i < ec_n && n < cap - 16; i++) n += snprintf(r + n, cap - n, "%s%d", i ? "," : "", ec_z[i]);
        ec_n = 0; return n + snprintf(r + n, cap - n, "]");
    }
    if (!strncmp(a, "chute_ensaio ", 13)) {
        ec[5] = 0;
        if (fds_lista(a + 13, ec, 6) < 5 || !fds_bola_rola()) return snprintf(r, cap, "{\"erro\":\"x z forca altura alvo, com a bola rolando\"}");
        for (int i = 2; i < 23; i++) if (i != 12 && !r8(fds_jog(i) + J_LADO)) { ec_quem = i; break; }
        return snprintf(r, cap, "{\"jogador\":%d}", ec_quem);
    }
    if (!strncmp(a, "ensaio", 6)) {
        int n[3] = { 0, 0, 0 };
        if (fds_lista(a + 6, n, 3) < 2) return snprintf(r, cap, "%s", ens_txt[0] ? ens_txt : "{}");
        ens_txt[0] = 0; ens_vh = n[0]; ens_vv = n[1]; ens_cur = n[2]; ens_pede = 1;
        return snprintf(r, cap, "{\"ensaio\":1}");
    }
    if (!strncmp(a, "set ", 4)) {
        const char *ig = strchr(a, '=');
        for (int i = 0; ig && i < NP; i++)
            if ((size_t)(ig - a - 4) == strlen(def[i].nome) && !strncmp(a + 4, def[i].nome, ig - a - 4)) {
                poe(i, atoi(ig + 1));
                return snprintf(r, cap, "{\"%s\":%d}", def[i].nome, v[i]);
            }
    }
    return 0;
}

const FdsModulo fds_gameplay = { "gameplay", carrega, quadro, NULL, comando };

PSX_MOD_CONSTRUCTOR(registra_fds_gameplay) {
    for (int i = 0; i < NP; i++) v[i] = def[i].padrao;
    FDS_TROCA("corre", 0x80027E78u, corre, 0x8C870330u, 0x3C038007u, 0x246354E0u, 0x00A7102Au);
    FDS_TROCA("freia", 0x80027F7Cu, freia, 0x8C830330u, 0x00000000u, 0x00A3102Au, 0x14400003u);
    FDS_TROCA("sorteio", 0x8001CF2Cu, sorteia, 0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x12000014u);
    FDS_TROCA("jogador", 0x80084E34u, age, 0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFBF0018u);
    FDS_TROCA("bate", 0x800C26F4u, bate, 0x27BDFFE0u, 0x3C028007u, 0x8C425710u, 0x00804021u);
    FDS_TROCA("bola", 0x800C20ECu, bola_ou_ensaio, 0x27BDFFE8u, 0x3C068007u, 0x24C654E0u, 0xAFB00010u);
    FDS_TROCA("relogio", 0x800C730Cu, relogio, 0x3C028007u, 0x8C42591Cu, 0x27BDFFD8u, 0xAFB10014u);
    FDS_TROCA("posto", 0x80025BACu, posto, 0x27BDFFD0u, 0x00803821u, 0x3C022E8Bu, 0xAFB00028u);
    FDS_TROCA("marca", 0x8012CFD0u, marca, 0x27BDFF88u, 0xAFB10054u, 0x00808821u, 0xAFB40060u);
    FDS_TROCA("pensa", 0x800D6014u, pensa, 0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFB10014u);
    FDS_TROCA("saida", 0x800F3AC8u, sai_do_gol, 0x27BDFFC0u, 0xAFB00020u, 0x00808021u, 0xAFBF0038u);
    FDS_TROCA("maos", 0x8011A0C8u, alcanca, 0x27BDFFD8u, 0xAFB1001Cu, 0x00A08821u, 0x3C028007u);
    FDS_TROCA("contato", 0x80027880u, esbarra, 0x27BDFFC0u, 0xAFBE0038u, 0x0080F021u, 0xAFB60030u);
    FDS_TROCA("carrinho", 0x800C9D2Cu, carrinho, 0x27BDFFD8u, 0xAFB00010u, 0x00808021u, 0xAFB10014u);
    FDS_TROCA("falta", 0x800B3C9Cu, falta, 0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u);
}
