/* Gameplay: cada ajuste em 100 (ou 0, nos que somam) deixa a rotina original intocada. */
#include "fds.h"
#include <stdlib.h>
#include <string.h>

enum { VEL, VEL_BOLA, VEL_GOL, ACEL, FREIO, CANSACO, CHUTE, PASSE, ALT_CHUTE, ALT_PASSE, ERRO, GRAV, QUIQUE, ATRITO, AR, CURVA,
       DUR, FALTAS, CARTOES, CPU_VEL, CPU_CHUTE, CPU_ERRO, NP };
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
};
static int v[NP];

static void poe(int i, int x) { v[i] = x < def[i].min ? def[i].min : x > def[i].max ? def[i].max : x; }
static void carrega(void) {
    const FdsSec *s = fds_acha("gameplay", 0);
    for (int i = 0; i < NP; i++) poe(i, fds_num(s, def[i].nome, def[i].padrao));
}

static int time_cpu(uint32_t p) { return r8(0x800758E9u + (r8(p + J_LADO) & 1)) == 0xFF; }
static int goleiro(uint32_t p) { int id = r8(p + J_ID); return id == 1 || id == 12; }
static int com_bola(uint32_t p) { int d = r8(DONO); return d && d == r8(p + J_ID); }

/* ---- jogadores ---- */
/* Quanto a corrida deste jogador muda. A velocidade é gravada em mais de cem pontos do jogo; por isso o ajuste
 * é no deslocamento do quadro, e o toque de quem conduz acompanha para a bola não ficar para trás. */
static int pct_corrida(uint32_t p) {
    int pct = goleiro(p) ? v[VEL_GOL] : com_bola(p) ? fds_pct(v[VEL], v[VEL_BOLA]) : v[VEL];
    return time_cpu(p) ? fds_pct(pct, v[CPU_VEL]) : pct;
}
static int correndo(int acao) { return acao <= 2 || acao == 7; }   /* sem bola, conduzindo, girando, corrida da IA */

static int corre(CPUState *cpu) {       /* (jogador, velocidade desejada, divisor da aceleração) */
    int divi = (int)cpu->gpr[6], nd;
    if (v[ACEL] == 100 || divi <= 0) return 0;
    nd = divi * 100 / v[ACEL];          /* passo = desejada / divisor */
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

static int age(CPUState *cpu) {         /* um passo de um jogador: aqui dentro ele anda e gasta fôlego */
    static int resto[23], sobra[23][2];
    uint32_t p = cpu->gpr[4]; int c = v[CANSACO], id = r8(p + J_ID), antes, gasto, pct, pos[2], acao;
    if (v[DUR] != 100) c = c * 100 / v[DUR];
    if (id > 22) return 0;
    if (fds_dribla(cpu, p)) return 1;
    pct = pct_corrida(p); acao = r8(p + J_ACAO);
    if (!correndo(acao)) pct = 100;
    if (c == 100 && pct == 100) return 0;
    antes = r32(p + J_FOLEGO); pos[0] = (int16_t)r16(p + J_X); pos[1] = (int16_t)r16(p + J_Z);
    func_override_call_original(cpu);
    gasto = antes - r32(p + J_FOLEGO);
    if (gasto > 0 && gasto < 100) {
        int t = gasto * c + resto[id];
        resto[id] = t % 100;
        w32(p + J_FOLEGO, antes - t / 100);
    }
    if (pct != 100 && correndo(r8(p + J_ACAO))) for (int e = 0; e < 2; e++) {
        uint32_t q = p + (e ? J_Z : J_X); int d = (int16_t)r16(q) - pos[e], t;
        if (!d || d > 160 || d < -160) { sobra[id][e] = 0; continue; }     /* reposicionado: não é corrida */
        t = d * pct + sobra[id][e];
        sobra[id][e] = t % 100;
        w16(q, (uint16_t)(pos[e] + t / 100));
    }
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
    if (q == JOG || id > 22) return 0;
    if (tipo == TOQUE) {
        if (acao == 1 || acao == 2) nf = fds_pct(f, pct_corrida(q));    /* quem conduz mais rápido empurra mais longe */
    } else {
        int passe = tipo == PASSA, pct = passe ? v[PASSE] : v[CHUTE];
        if (time_cpu(q)) { if (!passe) pct = fds_pct(pct, v[CPU_CHUTE]); erro += v[CPU_ERRO]; }
        nf = fds_pct(f, pct); nh = fds_pct(h, passe ? v[ALT_PASSE] : v[ALT_CHUTE]);
        if (nf > 0x7F0) nf = 0x7F0;
        if (erro) nd = (dir + fds_sorte(2 * erro + 1) - erro) & 255;
        fds_evento(passe ? "passe" : "chute", "\"jogador\":%d,\"acao\":%d,\"anim\":%d,\"forca\":%d,\"altura\":%d,\"direcao\":%d", id, acao, r16(q + J_ANIM), nf, nh, nd);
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
static int julgando;
static int falta(CPUState *cpu) {       /* (quem deu o carrinho, quem sofreu) → 1 = falta marcada */
    uint32_t a = cpu->gpr[4], b = cpu->gpr[5];
    if (!fds_ligado) return 0;
    if (v[FALTAS] < 100 && fds_sorte(100) >= v[FALTAS]) { w8(b + 0x335, 8); w16(a + 0x364, 1); cpu->gpr[2] = 0; return 1; }
    julgando = v[FALTAS] != 100 || v[CARTOES] != 100;
    func_override_call_original(cpu);
    julgando = 0;
    if (cpu->gpr[2]) fds_evento("falta", "\"jogador\":%d,\"sofreu\":%d,\"cartao\":%d", r8(a + J_ID), r8(b + J_ID), r8(0x8007B89Cu));
    return 1;
}
static int sorteia(CPUState *cpu) {     /* sorteio do jogo; só interfere enquanto a falta é decidida */
    int n = (int)cpu->gpr[4];
    if (!julgando) return 0;
    if (n == 100 && v[FALTAS] > 100) {  /* chance da falta: compara com 1 ou 12 em 100 */
        cpu->gpr[2] = (uint32_t)(fds_sorte(100) * 100 / v[FALTAS]); return 1;
    }
    if (n == 12 && v[CARTOES] != 100) { /* 0 = cartão; no original, 1 em 12 */
        cpu->gpr[2] = fds_sorte(1200) < v[CARTOES] ? 0u : 1u; return 1;
    }
    return 0;
}

static int comando(const char *a, char *r, int cap) {
    if (!strcmp(a, "gameplay")) {
        int n = snprintf(r, cap, "{");
        for (int i = 0; i < NP && n < cap - 48; i++) n += snprintf(r + n, cap - n, "%s\"%s\":%d", i ? "," : "", def[i].nome, v[i]);
        return n + snprintf(r + n, cap - n, "}");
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

const FdsModulo fds_gameplay = { "gameplay", carrega, NULL, NULL, comando };

PSX_MOD_CONSTRUCTOR(registra_fds_gameplay) {
    for (int i = 0; i < NP; i++) v[i] = def[i].padrao;
    FDS_TROCA("corre", 0x80027E78u, corre, 0x8C870330u, 0x3C038007u, 0x246354E0u, 0x00A7102Au);
    FDS_TROCA("freia", 0x80027F7Cu, freia, 0x8C830330u, 0x00000000u, 0x00A3102Au, 0x14400003u);
    FDS_TROCA("sorteio", 0x8001CF2Cu, sorteia, 0x27BDFFE8u, 0xAFB00010u, 0x00808021u, 0x12000014u);
    FDS_TROCA("jogador", 0x80084E34u, age, 0x27BDFFE0u, 0xAFB00010u, 0x00808021u, 0xAFBF0018u);
    FDS_TROCA("bate", 0x800C26F4u, bate, 0x27BDFFE0u, 0x3C028007u, 0x8C425710u, 0x00804021u);
    FDS_TROCA("bola", 0x800C20ECu, bola_ou_ensaio, 0x27BDFFE8u, 0x3C068007u, 0x24C654E0u, 0xAFB00010u);
    FDS_TROCA("relogio", 0x800C730Cu, relogio, 0x3C028007u, 0x8C42591Cu, 0x27BDFFD8u, 0xAFB10014u);
    FDS_TROCA("falta", 0x800B3C9Cu, falta, 0x27BDFFE0u, 0xAFB10014u, 0x00808821u, 0xAFB00010u);
}
