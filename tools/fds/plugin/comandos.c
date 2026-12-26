/* Comandos: [comandos] padrao = fifa troca os botões da partida e acrescenta quatro lances que o jogo não tem:
 * proteger a bola e cercar (L2), dar o bote (O sem a bola) e a cavadinha (L1 + O; a conta está em gameplay.c, com o colocado, R1 + O).
 * Sem a seção, nada muda. As setas saem do direcional durante o jogo: com L2 elas chamam as táticas.
 * Proteger, cercar e bote são passos próprios, como os dribles: enquanto valem, a rotina do jogador não roda. */
#include "fds.h"
#include "taticas.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int fifa;
int fds_fifa(void) { return fifa; }
static int transforma(const PSXModPadFrame *f, PSXModPadOutput *o);
static void carrega(void) { fifa = !strcmp(fds_txt(fds_acha("comandos", 0), "padrao", "original"), "fifa"); }
/* o controle só passa por aqui com a seção; só durante a partida, a cada quadro, porque o motor limpa o registro quando a sessão recomeça */
static void liga(void) {
    static const PSXModPadTransform t = { sizeof t, PSX_MOD_PAD_TYPE_BIT(PSX_MOD_PAD_DIGITAL) | PSX_MOD_PAD_TYPE_BIT(PSX_MOD_PAD_DUALSHOCK), PSX_MOD_PAD_DUALSHOCK, transforma };
    static int ligado; int vale = fifa && fds_partida() && !fds_piloto_no_controle();
    if (vale || ligado) for (uint32_t i = 0; i < 4; i++) if (i || !fds_piloto_no_controle()) psx_mod_set_pad_transform(i, vale ? &t : NULL);
    ligado = vale;
}

/* ---- botões ---- cada ação tem uma linha de cinco: controles 1 a 4 e o computador, que fica como está */
static const struct { uint32_t a; uint16_t era, novo; } bot[] = {
    { 0x80075860u, B_O, B_QUAD },       /* bola longa */
    { 0x80075874u, B_QUAD, B_O },       /* chute */
    { 0x80075888u, B_R1, B_R2 },        /* correr */
    { 0x800758B0u, B_O, B_QUAD },       /* carrinho */
    { 0x800758BAu, B_QUAD, B_R1 },      /* chamar um companheiro */
};
static void botoes(int novo) {
    for (size_t i = 0; i < sizeof bot / sizeof *bot; i++) for (uint32_t c = 0; c < 4; c++) {
        uint32_t a = bot[i].a + 2 * c; int de = novo ? bot[i].era : bot[i].novo;
        if ((uint16_t)r16(a) == de) w16(a, novo ? bot[i].novo : bot[i].era);
    }
}

/* ---- setas ---- */
static struct { int vale; uint32_t b, x, y; } mando;     /* só para teste: o comando "mando" faz as vezes do controle 1 */
static uint8_t seta[4];                 /* as de verdade: 1 cima, 2 direita, 4 baixo, 8 esquerda */
static int rolando(void) { return fifa && fds_partida() && r8(FASE) == 6 && r8(SUBFASE) == 1 && r8(PARADA) != 1; }
/* O analógico inteiro: o jogo só conhece oito direções, todas lidas de uma tabela de 16 casas (uma por combinação de setas).
 * Aqui fica quanto a mão está fora do meio da direção em que caiu; no passo de quem joga, a casa dessa direção leva o ângulo exato. */
static struct { int nib, d; } fino[4]; static int sem_fino;
#define TABELA 0x80137EB4u
static int transforma(const PSXModPadFrame *f, PSXModPadOutput *o) {
    PSXModPadFrame e = *f; int x, y; uint32_t b;
    if (mando.vale && !f->player) { e.buttons = o->buttons = mando.b; e.lx = o->lx = mando.x; e.ly = o->ly = mando.y; }
    x = (int)e.lx - 128; y = (int)e.ly - 128; b = e.buttons | 0xF0;
    if (e.player < 4) seta[e.player] = (uint8_t)(~e.buttons >> 4 & 15);
    if (e.player < 4) fino[e.player].nib = 0;
    if (!rolando()) return mando.vale && !e.player;
    if (x * x + y * y > 48 * 48) {      /* oito direções iguais */
        if (abs(x) * 100 > abs(y) * 41) b &= ~(x > 0 ? 0x20u : 0x80u);
        if (abs(y) * 100 > abs(x) * 41) b &= ~(y > 0 ? 0x40u : 0x10u);
        if (e.player < 4 && (e.buttons & 0xF0) == 0xF0) {
            double g = atan2(-y, x) * 4 / 3.14159265358979;     /* em oitavos de volta, no sentido da tabela */
            fino[e.player].nib = (int)(~b >> 4 & 15); fino[e.player].d = (int)floor((g - floor(g + .5)) * 32 + .5);
        }
    }
    o->buttons = b;
    return 1;
}
static int segura(int c) { return (uint16_t)r16(0x8007583Cu + 8u * (uint32_t)c); }
static int aperta(int c) { return (uint16_t)r16(0x80075840u + 8u * (uint32_t)c); }

/* ---- contas ---- */
#define PI 3.14159265358979
static int dif(int a, int b) { int d = (a - b) & 255; return d > 128 ? d - 256 : d; }
static int x_(uint32_t p) { return (int16_t)r16(p + J_X); }
static int z_(uint32_t p) { return (int16_t)r16(p + J_Z); }
static double longe(uint32_t a, uint32_t b) { return hypot(x_(a) - x_(b), z_(a) - z_(b)); }
static int rumo(uint32_t de, uint32_t a) { return (int)floor(atan2(z_(a) - z_(de), x_(a) - x_(de)) * 128 / PI + .5) & 255; }
static int vira(int de, int para, int max) { int d = dif(para, de); return (de + (d > max ? max : d < -max ? -max : d)) & 255; }
static double nota(uint32_t p, int n) { return fds_nota(p, n) ? fds_nota_hoje(p, n) : 70; }
static double entre(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
static int quem_controla(int id) {      /* o controle de quem joga com ele, ou -1 */
    for (uint32_t i = 0; i < 4; i++) if (r8(0x800758EBu + i) == id && r8(0x800758D9u + i) < 4) return r8(0x800758D9u + i);
    return -1;
}
static int casa(int c) { int s = segura(c) >> 12, cam = r8(0x800757E5u); return cam == 0 ? (s << 1 & 15) | s >> 3 : cam == 0x80 ? s >> 1 | (s << 3 & 8) : s; }
/* antes e depois do passo de quem joga; devolve o que estava na casa, ou -1 */
int fds_fino(int c, int volta) {
    static int onde; int era;
    if (volta >= 0) { w8(TABELA + (uint32_t)onde, (uint8_t)volta); return -1; }
    if (!fifa || sem_fino || c > 3 || !fino[c].nib || fino[c].nib != fds_camera_cru(c) || !rolando()) return -1;
    onde = casa(c); era = onde ? r8(TABELA + (uint32_t)onde) : 255;
    if (era == 255) return -1;
    w8(TABELA + (uint32_t)onde, (uint8_t)(era + fino[c].d));
    return era;
}
static int quer(int c) {                /* direção no campo do que o direcional pede, ou -1 */
    int n = casa(c), r = n ? r8(TABELA + (uint32_t)n) : 255;
    return r == 255 ? -1 : r;
}

/* ---- lances ---- */
enum { NADA, CERCA, PROTEGE, BOTE };
static const uint8_t passo_[4] = { 0, 0x7D, 0x7C, 0x7B };           /* marca no jogador: se mudar, o jogo tomou conta */
static struct { int e, t, testou, rumo, vel, solta; } lance[23];
static struct { int ate, passa; } insiste[23];                      /* quem força a bola protegida tenta uma vez por encontrão */
static int relogio, por_mim, conta[6];
static const char *const nome[4] = { "", "cercar", "proteger", "bote" };

#define G(f, a, b, c, d) psx_mod_call_guest(cpu, f, cpu->gpr[31], (uint32_t)(a), (uint32_t)(b), (uint32_t)(c), (uint32_t)(d))
static void comeca(int id, uint32_t p, int e) {
    memset(&lance[id], 0, sizeof lance[id]); lance[id].e = e; w8(p + J_ACAO, 2); w8(p + J_PASSO, passo_[e]); w8(p + 0x344, 1);
    fds_evento("comando", "\"nome\":\"%s\",\"jogador\":%d", nome[e], id);
}
static int solta(int id, uint32_t p, int passo) {           /* devolve o jogador à rotina do jogo; passo 2 = com um botão para atender */
    fds_evento("comando_fim", "\"nome\":\"%s\",\"jogador\":%d,\"passos\":%d", nome[lance[id].e], id, lance[id].t);
    lance[id].e = NADA; w8(p + J_ACAO, 1); w8(p + J_PASSO, (uint8_t)passo); w8(p + J_ESPELHO, 0); return 0;
}
static void anda(CPUState *cpu, uint32_t p, int para, int olha, int vel) {      /* anda para um lado olhando para outro; para < 0 = parado */
    if (para >= 0) G(0x800229E8u, p, para, olha, vel);
    else {
        G(0x80027F7Cu, p, 14, 0, 0); w8(p + J_FRENTE, (uint8_t)vira(r8(p + J_FRENTE), olha, 10));
        if (r32(p + J_VEL) < 24 && r16(p + J_ANIM) != 1) { w32(p + J_VEL, 0); w8(p + J_RUMO, r8(p + J_FRENTE)); G(0x80027094u, p, 1, 0, 0); }
    }
    G(0x80026FD0u, p, 0, 0, 0); G(0x80027838u, p, 0, 0, 0);
}
static int cerca(CPUState *cpu, int id, uint32_t p, int c) {
    int s = segura(c), dono = r8(DONO); double q = .75 + .3 * nota(p, N_CONTENCAO) / 99;
    if (!(s & B_L2) || (aperta(c) & 0xF8) || seta[c & 3] || (dono ? r8(fds_jog(dono) + J_LADO) == r8(p + J_LADO) : ++lance[id].solta > 40)) return solta(id, p, aperta(c) & 0xF0 ? 2 : 0);
    if (dono) lance[id].solta = 0;      /* no passe deles, continua cercando até alguém dominar */
    anda(cpu, p, quer(c), rumo(p, JOG), (int)(r8(p + 0x34D) * (s & B_R2 ? 1.08 : .88) * q));
    return 1;
}
static uint32_t rival(uint32_t p, double ate) {             /* o adversário mais perto, ou 0 */
    uint32_t r = 0;
    for (int i = 1; i < 23; i++) { uint32_t q = fds_jog(i); double d; if (r8(q + 1) && r8(q + J_LADO) != r8(p + J_LADO) && (d = longe(p, q)) < ate) { ate = d; r = q; } }
    return r;
}
static int protege(CPUState *cpu, int id, uint32_t p, int c) {
    uint32_t b = JOG, r; int fora, dono = r8(DONO);
    if (dono != id || !(segura(c) & B_L2) || (aperta(c) & 0xF0) || seta[c & 3]) return solta(id, p, dono == id && (aperta(c) & 0xF0) ? 2 : 0);
    r = rival(p, 1400);
    /* a marcação do jogo só espera quem está parado: de tempos em tempos quem está colado arrisca o bote */
    if (r && lance[id].t > 15 && longe(p, r) < 420 && quem_controla(r8(r + J_ID)) < 0 && !lance[r8(r + J_ID)].e && !r16(r + J_Y) && fds_sorte(1000) < 22) comeca(r8(r + J_ID), r, BOTE);
    fora = r ? rumo(r, p) : quer(c) >= 0 ? quer(c) : r8(p + J_FRENTE);
    lance[id].rumo = lance[id].t ? vira(lance[id].rumo, fora, 9) : r8(p + J_FRENTE); fora = lance[id].rumo;
    anda(cpu, p, quer(c), fora, (int)(r8(p + 0x34D) * (.32 + .16 * nota(p, N_PROTECAO) / 99)));
    { double a = fora * PI / 128, k = lance[id].t < 6 ? .3 : .6; int ax = x_(p) + (int)(100 * cos(a)), az = z_(p) + (int)(100 * sin(a));
      w16(b + J_X, x_(b) + (int)((ax - x_(b)) * k)); w16(b + J_Z, z_(b) + (int)((az - z_(b)) * k)); w16(b + J_Y, -0x20); }
    w8(b + J_ACAO, 2); w32(b + J_VEL, r32(p + J_VEL) << 8); w8(b + J_RUMO, r8(p + J_RUMO)); w32(b + J_VY, 0); w16(b + 0x364, 0);
    w8(DONO, (uint8_t)id); w8(0x8007591Au, 0); G(0x800C2954u, 0, 0, 0, 0);
    w32(p + J_FOLEGO, r32(p + J_FOLEGO) - 1);
    return 1;
}
/* bote: um passo esticado na bola; um teste só, e quem erra fica para trás */
enum { ESTICA = 25, LANCE_N = 16, VOLTA = 20 };
static int bote(CPUState *cpu, int id, uint32_t p) {
    int t = lance[id].t, dono = r8(DONO), n = fds_anim_quadros(ESTICA), k; uint32_t q = dono ? fds_jog(dono) : 0;
    if (!t) {
        double a = r8(JOG + J_RUMO) * PI / 128, v = q ? r32(q + J_VEL) * 5 : 0;          /* onde a bola estará no meio do lance */
        lance[id].rumo = (int)floor(atan2(z_(JOG) + sin(a) * v - z_(p), x_(JOG) + cos(a) * v - x_(p)) * 128 / PI + .5) & 255;
        lance[id].vel = r32(p + J_VEL) > r8(p + 0x34D) * 6 / 5 ? r32(p + J_VEL) : r8(p + 0x34D) * 6 / 5;
        G(0x80027094u, p, ESTICA, 0, 0);
    }
    w8(p + J_FRENTE, (uint8_t)vira(r8(p + J_FRENTE), lance[id].rumo, 24)); w8(p + J_RUMO, (uint8_t)lance[id].rumo);
    w32(p + J_VEL, t < 8 ? lance[id].vel : t < LANCE_N ? lance[id].vel * (LANCE_N + 2 - t) / 10 : lance[id].vel / 8);
    G(0x80026FD0u, p, 0, 0, 0);
    k = t * n / LANCE_N; if (n > 0 && k < n && k > r8(p + J_QUADRO)) { while (r8(p + J_QUADRO) < k && r8(p + J_QUADRO) < n - 1) G(0x80027838u, p, 0, 0, 0); }
    if (q && t >= 3 && t <= 12 && !lance[id].testou && r8(q + J_LADO) != r8(p + J_LADO) && longe(p, JOG) < 320 && r16(JOG + J_Y) > -0xC0) {
        int lado = abs(dif(rumo(q, p), r8(q + J_FRENTE)));      /* 0 = de frente para o dono, 128 = por trás */
        double chance = 60 + (nota(p, N_DESARME) - (nota(q, N_DRIBLE) + nota(q, N_PROTECAO)) / 2) * .8 - (lance[dono].e == PROTEGE ? 34 : lado > 88 ? 30 : lado > 48 ? 8 : 0);
        int foi = fds_sorte(1000) < (int)(entre(chance, 6, 92) * 10);
        lance[id].testou = 1;
        fds_evento("bote", "\"jogador\":%d,\"contra\":%d,\"chance\":%d,\"tomou\":%d", id, dono, (int)entre(chance, 6, 92), foi);
        if (foi) {
            lance[id].t++; solta(id, p, 0); por_mim = 1; G(0x800C4E48u, p, 1, 0, 0); por_mim = 0;
            return 1;
        }
    }
    if (t >= LANCE_N + VOLTA || (t > 8 && !dono && longe(p, JOG) < 500)) return solta(id, p, 0);
    return 1;
}

/* ---- força do passe ---- toque no X ou no triângulo (em profundidade): o companheiro mais perto daquele lado, como no jogo; segurando, um mais longe.
 * Com a bola no pé o passe sai quando o botão solta (ou enche); de primeira, vale o quanto ele já estava apertado. */
enum { TOQUE = 5, CHEIO = 20 };         /* passos de jogo: 1/6 e 2/3 de segundo */
static struct { int n, id, l1, bt, apertado, solto, mudo; } passe[4];
/* ---- mudar de direção correndo ---- com a bola e o botão de correr, o jogo só vira 22 graus por toque, a cada 2/3 de segundo.
 * Aqui, quem pede uma curva fechada segura a bola perto e toca de lado, como sem correr; alinhado, volta a disparar. */
static int curvas, sem_curva, sem_pressa, adiantados;
static void curva(uint32_t p, int c) {
    int id = r8(p + J_ID), a = r8(p + J_ACAO), q, v; uint32_t h = 0x8007583Cu + 8u * (uint32_t)c;
    if (sem_curva || !rolando() || r8(DONO) != id || (a != 1 && a != 3) || r8(p + 0x334) || (int16_t)r16(JOG + J_Y) < -0x60) return;
    if ((q = quer(c)) < 0) {      /* largou a direção: prende a bola para parar, em vez de seguir correndo até o próximo toque */
        v = r32(JOG + J_VEL); if (!sem_pressa && v < 76 * 256 && v > r32(p + J_VEL) * 90 && !(segura(c) & 0xF0) && longe(p, JOG) > 150) w32(JOG + J_VEL, v * 8 / 10);
        return;
    }
    if (abs(dif(q, r8(p + J_FRENTE))) < 20) return;
    w16(h, segura(c) & ~B_R2); w16(h + 4, aperta(c) & ~B_R2);
    if (r8(0x8007B840u) == id) { if (a == 3) { w8(p + J_ACAO, 1); w8(p + J_PASSO, 2); curvas++; } return; }
    v = r32(JOG + J_VEL); if (v > r32(p + J_VEL) * (sem_pressa ? 128 : 90)) w32(JOG + J_VEL, (int)(v * ((sem_pressa ? .9 : .85) - (sem_pressa ? .15 : .25) * nota(p, N_DRIBLE) / 99)));     /* quem dribla mal demora mais a prender a bola */
}
/* ---- resposta ---- no jogo original, com a bola adiantada, chute, passe e curva esperam o próximo toque, às vezes por mais de meio segundo.
 * Aqui, depois que o botão solta, a bola perde força para ele chegar logo nela; e o giro e a preparação do lance andam um pouco mais depressa.
 * E um botão apertado cedo demais, com a bola ainda a caminho, no fim de um domínio ou de um drible, vale assim que ele pode agir:
 * na direção pedida na hora do aperto e com a força de quanto tempo o botão ficou apertado. */
enum { ESPERA = 9, VINDO = 90, CHEGOU = 30 };   /* passos de jogo que um botão adiantado espera: 0,3 segundo; 3 com a bola a caminho; 1 depois que ela chega */
static struct { int bt, resta, id, sobra, preso, freou, mod, dir, seg, solto, vem; } cedo[4];
static struct { int bt, mod, seg, n, dir, id, foi, onde, era; } vale_[4];       /* o lance que saiu do botão adiantado: segura o botão e a direção por ele */
static int sem_cedo;
int fds_cedo_vem(uint32_t p) {
    int u = r8(0x8007B840u);
    return !r8(DONO) && !sem_cedo && rolando() && (r8(p + J_ACAO) == 0x0B || (u > 0 && u < 23 && r8(fds_jog(u) + J_LADO) == r8(p + J_LADO)));
}
static int espera_bola(int c) { return (cedo[c].resta && cedo[c].bt) || fds_drible_pedido(c); }
static int chutando(int a) { return a == 4 || a == 5 || a == 6 || a == 8; }
static int batendo(int a) { return chutando(a) || (a >= 0x22 && a <= 0x2A); }     /* com as finalizações de primeira */
static int adiantado(uint32_t p, int c) {       /* 1 = o botão adiantado saiu agora */
    int id = r8(p + J_ID), a = r8(p + J_ACAO), ap = aperta(c) & 0xF0, s = segura(c), dono = r8(DONO), vem, bt, q; uint32_t h = 0x8007583Cu + 8u * (uint32_t)c;
    if (cedo[c].id != id) { if (!cedo[c].vem) cedo[c].resta = 0; cedo[c].id = id; }     /* o controle passou para quem vai receber: o pedido vai junto */
    if (!rolando() || sem_pressa || id == 1 || id == 12) { cedo[c].resta = 0; return 0; }
    vem = fds_cedo_vem(p);
    if (ap) {
        cedo[c].resta = 0; vale_[c].n = 0;
        if (vem || (dono == id && a > 3 && !chutando(a))) {
            cedo[c].bt = ap & B_O ? B_O : ap & B_QUAD ? B_QUAD : ap & B_X ? B_X : B_TRI; cedo[c].resta = vem ? VINDO : ESPERA; cedo[c].vem = vem;
            cedo[c].mod = s & (B_L1 | B_R1); cedo[c].dir = quer(c); cedo[c].seg = 1; cedo[c].solto = 0;
        }
        return 0;
    }
    if (!cedo[c].resta) return 0;
    bt = cedo[c].bt;
    if (!cedo[c].solto && (s & bt)) { cedo[c].seg++; cedo[c].mod |= s & (B_L1 | B_R1); if ((q = quer(c)) >= 0) cedo[c].dir = q; } else cedo[c].solto = 1;
    if (dono && dono != id && r8(fds_jog(dono) + J_LADO) != r8(p + J_LADO)) { cedo[c].resta = 0; return 0; }     /* perdeu a bola */
    if (batendo(a)) {                   /* o jogo já vai atender de primeira: falta só guardar a direção até a bola sair */
        cedo[c].resta = 0; if (cedo[c].dir < 0) return 0;
        vale_[c].bt = bt; vale_[c].mod = vale_[c].seg = 0; vale_[c].dir = cedo[c].dir; vale_[c].id = id; vale_[c].n = VINDO; vale_[c].foi = 1; adiantados++;
        fds_evento("adiantado", "\"jogador\":%d,\"botao\":%d,\"direcao\":%d,\"segurou\":%d,\"vinha\":%d,\"primeira\":1", id, bt, cedo[c].dir, cedo[c].seg, cedo[c].vem);
        return 0;
    }
    if (dono == id && cedo[c].resta > CHEGOU) cedo[c].resta = CHEGOU;
    cedo[c].resta--;
    if (dono != id || a > 3 || lance[id].e || fds_driblando(id)) return 0;
    if (!cedo[c].solto && cedo[c].seg < CHEIO && (bt == B_X || bt == B_TRI)) {       /* ainda segurando: continua enchendo a barra */
        if (a > 2) return 0;
        memset(&passe[c], 0, sizeof passe[c]); passe[c].n = passe[c].apertado = cedo[c].seg; passe[c].id = id; passe[c].bt = bt; passe[c].l1 = cedo[c].mod & B_L1;
        cedo[c].resta = 0; return 0;
    }
    memset(&passe[c], 0, sizeof passe[c]); passe[c].apertado = cedo[c].seg; passe[c].bt = bt; passe[c].id = id;
    vale_[c].bt = bt; vale_[c].mod = cedo[c].mod; vale_[c].dir = cedo[c].dir; vale_[c].id = id; vale_[c].n = 18; vale_[c].foi = 0;
    vale_[c].seg = bt == B_X || bt == B_TRI ? 1 : cedo[c].seg > 14 ? 14 : cedo[c].seg;
    w16(h + 4, aperta(c) | bt); cedo[c].resta = 0; adiantados++;
    fds_evento("adiantado", "\"jogador\":%d,\"botao\":%d,\"direcao\":%d,\"segurou\":%d,\"vinha\":%d", id, bt, cedo[c].dir, cedo[c].seg, cedo[c].vem);
    return 1;
}
static int volta_onde = -1, volta_era;
static void firma(uint32_t p, int c) {          /* enquanto o lance adiantado se prepara, valem o botão e a direção de quando foi pedido */
    int a = r8(p + J_ACAO), n; uint32_t h = 0x8007583Cu + 8u * (uint32_t)c;
    if (!vale_[c].n) return;
    if (vale_[c].id != r8(p + J_ID) || !rolando() || (vale_[c].foi && !batendo(a))) { vale_[c].n = 0; return; }
    vale_[c].n--; vale_[c].foi |= batendo(a);
    if (vale_[c].seg > 0) { vale_[c].seg--; w16(h, segura(c) | vale_[c].bt | vale_[c].mod); }
    if (vale_[c].dir < 0) return;
    if (!casa(c) || r8(TABELA + (uint32_t)casa(c)) == 255) w16(h, (segura(c) & 0x0FFF) | 0x1000);
    n = casa(c); volta_onde = n; volta_era = r8(TABELA + (uint32_t)n); w8(TABELA + (uint32_t)n, (uint8_t)vale_[c].dir);
}
void fds_cedo_volta(void) { if (volta_onde >= 0) w8(TABELA + (uint32_t)volta_onde, (uint8_t)volta_era); volta_onde = -1; }
int fds_pressa(uint32_t p, int c, int n) {      /* quantos passos este jogador dá agora */
    int id = r8(p + J_ID), a = r8(p + J_ACAO), pct = 100, v = r32(JOG + J_VEL), piso = r32(p + J_VEL) * 256 * 4 / 10;
    if (c > 3 || n != 1 || sem_pressa || !rolando() || r8(DONO) != id || id == 1 || id == 12 || lance[id].e || fds_driblando(id)) return n;
    cedo[c].preso = chutando(a) && (segura(c) & 0xF0) ? cedo[c].preso + 1 : 0;
    if (a == 14) pct = 135;             /* parando a bola */
    else if (a == 2) pct = 135 + (int)(40 * nota(p, N_DRIBLE) / 99);
    else if (chutando(a)) {
        /* na hora da batida a bola volta a acompanhar o passo dele: devagar demais, ele passa por cima e fura */
        if (r8(p + J_PASSO) > 2 && cedo[c].freou) { cedo[c].freou = 0; if (v < r32(p + J_VEL) * 230) w32(JOG + J_VEL, r32(p + J_VEL) * 230); }
        if (r8(p + J_PASSO) <= 2 && (int16_t)r16(JOG + J_Y) > -0x60 && longe(p, JOG) > 170 && v > piso && v < 76 * 256 && (!cedo[c].preso || cedo[c].preso >= CHEIO)) { cedo[c].freou = 1; w32(JOG + J_VEL, v * 7 / 10 > piso ? v * 7 / 10 : piso); }
    } else cedo[c].freou = 0;
    if (pct == 100) { cedo[c].sobra = 0; return n; }
    cedo[c].sobra += pct - 100; if (cedo[c].sobra >= 100) { cedo[c].sobra -= 100; return 2; }
    return n;
}
float fds_pressa_fase(int id) { for (int c = 0; c < 4; c++) if (cedo[c].id == id && cedo[c].sobra > 0 && fds_partida()) return cedo[c].sobra / 100.f; return 0; }
static void carrega_passe(uint32_t p, int c) {
    int s = segura(c), a = aperta(c), id = r8(p + J_ID), acao = r8(p + J_ACAO), dono = r8(DONO); uint32_t h = 0x8007583Cu + 8u * (uint32_t)c;
    if (!rolando()) { memset(&passe[c], 0, sizeof passe[c]); return; }
    /* chutar com o passe carregando desiste do passe: nada sai até os botões soltarem */
    if (passe[c].n && passe[c].id == id && (a & B_O)) { passe[c].mudo = passe[c].bt | B_O; passe[c].n = passe[c].apertado = 0; passe[c].solto = 99; }
    if (passe[c].mudo) { passe[c].mudo &= s; w16(h, s & ~passe[c].mudo); w16(h + 4, a & ~(passe[c].mudo | B_O)); return; }
    int novo = (a & 0xF0) == B_X ? B_X : (a & 0xF0) == B_TRI ? B_TRI : 0, bt;
    if (novo) { passe[c].apertado = 1; passe[c].solto = 0; if (!passe[c].n) passe[c].bt = novo; } else if (s & passe[c].bt) passe[c].apertado++; else passe[c].solto++;
    if (!passe[c].n) {
        if (!novo || dono != id || acao > 2 || lance[id].e || id == 1 || id == 12) return;
        passe[c].id = id; passe[c].l1 = s & B_L1;
    } else if (passe[c].id != id || (a & 0xF0) || acao > 2 || (dono && dono != id)) { passe[c].n = 0; return; }
    bt = passe[c].bt;
    if (++passe[c].n < CHEIO && (s & bt)) { w16(h, s & ~bt); w16(h + 4, a & ~bt); return; }
    passe[c].n = 0; w16(h, s | bt | passe[c].l1); w16(h + 4, a | bt);
}
void fds_passe_carrega(uint32_t p, int c) {     /* antes do passo de quem o controle move; quem chama devolve os botões depois */
    if (!adiantado(p, c) && !vale_[c].n) { curva(p, c); carrega_passe(p, c); } else if (passe[c].solto < 99) passe[c].solto++;
    firma(p, c);
}
/* em profundidade, quem segura também põe a bola mais à frente do companheiro */
int fds_passe_pct(uint32_t p) {
    int c = r8(p + J_CTRL), n;
    if (!fifa || c > 3 || r8(p + 0x334) || r8(p + J_ACAO) != 6 || passe[c].bt != B_TRI) return 100;
    n = passe[c].apertado > CHEIO ? CHEIO : passe[c].apertado; return n > TOQUE ? 100 + 14 * (n - TOQUE) / (CHEIO - TOQUE) : 100;
}
int fds_passe_botao(int c) { return passe[c & 3].bt; }
int fds_passe_forca(int c, int *id) { *id = passe[c & 3].id; return passe[c & 3].n > TOQUE ? (passe[c & 3].n - TOQUE) * 100 / (CHEIO - TOQUE) : 0; }
static int recebe(CPUState *cpu) {      /* quem recebe o passe curto: (quem passa) → ficha, 255 = ninguém */
    uint32_t p = cpu->gpr[4], q; int id = r8(p + J_ID), c = r8(p + J_CTRL), perto, foi, dir, base = id > 11 ? 12 : 1, n;
    double d[23], ang[23], min = 1e9, max = 0, quero, melhor = 1e9, k;
    if (!fifa || c > 3 || r8(p + 0x334) || id < 1 || id > 22 || (r8(p + J_ACAO) != 5 && r8(p + J_ACAO) != 6)) return 0;
    func_override_call_original(cpu);
    perto = foi = cpu->gpr[2] & 255; dir = r8(p + 0x34C); n = passe[c].solto < 20 ? passe[c].apertado : 0; if (n > CHEIO) n = CHEIO;
    for (int i = base; i < base + 11; i++) {
        q = fds_jog(i); d[i] = 0;
        if (i == id || i == base || !r8(q + 1)) continue;
        { double x = x_(q) + r32(q + 8) * 8 - x_(JOG), z = z_(q) + r32(q + 0x10) * 8 - z_(JOG);
          ang[i] = abs(dif((int)floor(atan2(z, x) * 128 / PI + .5) & 255, dir)); d[i] = hypot(x, z); }
    }
    if (n > TOQUE) {
        k = (double)(n - TOQUE) / (CHEIO - TOQUE);
        for (int abre = 24; abre <= 40 && foi == perto; abre += 8) {
            double piso = perto >= base && perto < base + 11 ? d[perto] + 400 : 512;
            min = 1e9; max = 0;
            for (int i = base; i < base + 11; i++) if (d[i] > piso && d[i] < 10400 && ang[i] <= abre) { if (d[i] < min) min = d[i]; if (d[i] > max) max = d[i]; }
            if (!max) continue;
            quero = min + (max - min) * k;
            for (int i = base; i < base + 11; i++) if (d[i] > piso && d[i] < 10400 && ang[i] <= abre) { double v = fabs(d[i] - quero) + ang[i] * 30; if (v < melhor) { melhor = v; foi = i; } }
        }
        /* ninguém daquele lado: em vez de bola no vazio, o mais perto do que foi pedido */
        if (foi < base || foi > base + 10) for (int i = base; i < base + 11; i++) if (d[i] > 300 && d[i] < 10400 && ang[i] <= 88) { double v = d[i] + ang[i] * 45; if (v < melhor) { melhor = v; foi = i; } }
    }
    cpu->gpr[2] = (uint32_t)foi;
    fds_evento("alvo_passe", "\"jogador\":%d,\"acao\":%d,\"segurou\":%d,\"perto\":%d,\"dist_perto\":%d,\"alvo\":%d,\"dist\":%d", id, r8(p + J_ACAO), n, perto, perto < 23 ? (int)d[perto] : 0, foi, foi < 23 ? (int)d[foi] : 0);
    return 1;
}

/* ---- receber em movimento ---- o jogo manda quem recebe para um ponto e ele espera ali, parado. Aqui o ponto muda a cada passo:
 * sem direcional, o primeiro lugar em que ele alcança a bola (vai ao encontro dela); com direcional, o mais longe daquele lado
 * em que a bola ainda chega com força, para dominar correndo. Quem anda continua sendo a rotina do jogo. */
enum { PONTO_X = 0x80075778, PONTO_Z = 0x8007577A };
static struct { int x, z, dx, dz, vel, t; } bola;       /* a bola no último passo, para saber quanto ela anda */
static struct { int passo, prazo, mais; } vai[23];         /* até quando quem recebe pode correr antes de dominar */
static int ajustes, ajuste[3];
static void encontra(uint32_t p, int c) {
    int q = quer(c), melhor_t = -1; double bx = x_(JOG), bz = z_(JOG), dx = bola.dx, dz = bola.dz, v = hypot(dx, dz), k, melhor = -1e9, mx = 0, mz = 0;
    double corre = r8(p + 0x34D) * (segura(c) & B_R2 ? 1.05 : .9) * .8, a = q * PI / 128;
    int id = r8(p + J_ID);
    if (r8(p + J_PASSO) < 1) memset(&vai[id], 0, sizeof vai[id]);
    vai[id].passo++;
    if (r8(p + J_PASSO) < 1 || r8(p + J_PASSO) > 3 || r8(DONO) || v < 12 || v > 400 || (int16_t)r16(JOG + J_Y) < -0x180 || longe(p, JOG) < 420) return;
    /* chegou e a bola ainda demora: segue mais um pouco para o lado pedido */
    if (rival(p, 850) || rival(JOG, 500) || espera_bola(c)) q = -1;       /* marcado de perto, não há tempo para correr */
    if (q >= 0 && vai[id].prazo && vai[id].prazo - vai[id].passo > 5 && vai[id].mais < 3 && hypot((int16_t)r16(PONTO_X) - x_(p), (int16_t)r16(PONTO_Z) - z_(p)) < 220) { vai[id].prazo += 6; vai[id].mais++; }
    k = .98;
    for (int t = 1; t < 90; t++) {
        double d, vale;
        bx += dx; bz += dz; dx *= k; dz *= k;
        if (hypot(dx, dz) < 14 || fabs(bx) > 12700 || fabs(bz) > 8200) break;
        d = hypot(bx - x_(p), bz - z_(p));
        if (d > corre * t + 60) continue;
        if (q < 0) { mx = bx; mz = bz; melhor_t = t; break; }
        if (!vai[id].prazo) vai[id].prazo = vai[id].passo + t + 14;
        if (melhor_t >= 0 && (d > 2600 || vai[id].passo + t > vai[id].prazo)) break;
        vale = (bx - x_(p)) * cos(a) + (bz - z_(p)) * sin(a) - (corre * t - d) * .6;      /* chegar cedo demais é ficar parado */
        if (vale > melhor) { melhor = vale; mx = bx; mz = bz; if (melhor_t < 0) melhor_t = t; }
    }
    if (melhor_t < 0) return;
    ajustes++; ajuste[0] = (int)mx; ajuste[1] = (int)mz; ajuste[2] = melhor_t;
    w16(PONTO_X, (uint16_t)(int)mx); w16(PONTO_Z, (uint16_t)(int)mz);
}

/* ---- domínio orientado ---- o domínio com o direcional do jogo vira o corpo e para; aqui ele sai jogando assim que toca na bola */
void fds_orienta(uint32_t p) {
    int id = r8(p + J_ID), c, alvo = r8(p + 0x33E), v = r8(p + 0x34D), pede;
    if (!fifa || r8(p + J_ACAO) != 0x0B || r8(p + J_PASSO) != 9 || r8(p + J_QUADRO) < 4 || r8(p + 0x334) || (c = quem_controla(id)) < 0 || (!(pede = espera_bola(c)) && quer(c) < 0)) return;
    if ((r8(DONO) && r8(DONO) != id) || longe(p, JOG) > 420 || r8(SUBFASE) != 1) return;
    v = (int)(v * (.55 + .3 * nota(p, N_DOMINIO) / 99));
    if (pede) { alvo = r8(p + J_FRENTE); v = v * 6 / 10; }      /* já tem o que fazer com a bola: não vira, só a deixa pronta */
    w8(DONO, (uint8_t)id); w8(0x8007B840u, (uint8_t)id); w8(JOG + J_ACAO, 3);
    w8(p + J_RUMO, (uint8_t)alvo); w8(p + J_FRENTE, (uint8_t)vira(r8(p + J_FRENTE), alvo, 40)); w32(p + J_VEL, v);
    w8(p + 0x344, 1); w8(p + J_ACAO, 1); w8(p + J_PASSO, 0);
    fds_evento("dominio_orientado", "\"jogador\":%d,\"direcao\":%d", id, alvo);
}

/* antes da rotina do jogo; 1 = o passo deste jogador já foi feito */
int fds_comanda(CPUState *cpu, uint32_t p) {
    int id = r8(p + J_ID), c, e, a, dono = r8(DONO), contra, r = 0;
    if (!fifa || id < 1 || id > 22) return 0;
    e = lance[id].e; a = r8(p + J_ACAO);
    if (e && (r8(SUBFASE) != 1 || a != 2 || r8(p + J_PASSO) != passo_[e])) { conta[4]++; lance[id].e = e = NADA; }
    c = quem_controla(id);
    if (e && e != BOTE && c < 0) return solta(id, p, 0);
    if (r8(SUBFASE) != 1 || r8(0x8007B838u) || id == 1 || id == 12) return 0;
    contra = dono && dono != id && r8(fds_jog(dono) + J_LADO) != r8(p + J_LADO);
    if (c >= 0 && e != BOTE && (e || a <= 2 || a == 7) && !r16(p + J_Y)) {
        if (contra && (aperta(c) & B_O) && longe(p, JOG) < 950) { if (e) solta(id, p, 0); comeca(id, p, BOTE); }
        else if (!e && (segura(c) & (B_L2 | 0xF0)) == B_L2 && !seta[c & 3]) {
            if (contra && longe(p, JOG) < 6500) comeca(id, p, CERCA);
            else if (dono == id && r16(JOG + J_Y) >= -0x60 && longe(p, JOG) < 0x180) comeca(id, p, PROTEGE);
        }
    }
    if (c >= 0 && a == 0x0B) encontra(p, c);
    switch (lance[id].e) {
    case CERCA: r = cerca(cpu, id, p, c); break;
    case PROTEGE: r = protege(cpu, id, p, c); break;
    case BOTE: r = bote(cpu, id, p); break;
    }
    if (r) lance[id].t++;
    return r;
}
/* alguém vai tomar a bola do dono: com ela protegida, quem vem por trás do corpo quase não passa. 1 = não tomou */
int fds_comando_segura(uint32_t p) {
    int id = r8(p + J_ID), dono = r8(DONO); uint32_t q; double chance;
    if (!fifa || por_mim || id < 1 || id > 22) return 0;
    if (lance[id].e == BOTE) return 1;          /* no bote quem decide é o teste do bote */
    if (dono < 1 || dono > 22 || dono == id || lance[dono].e != PROTEGE) return 0;
    q = fds_jog(dono); if (r8(q + J_LADO) == r8(p + J_LADO)) return 0;
    if (relogio > insiste[id].ate) {
        int lado = abs(dif(rumo(q, p), rumo(q, JOG)));      /* 128 = o corpo está bem no meio */
        chance = (lado > 72 ? 14 : lado > 40 ? 34 : 65) + (nota(p, N_DESARME) * .5 + nota(p, N_FORCA) * .5 - nota(q, N_PROTECAO) * .65 - nota(q, N_FORCA) * .35) * .8;
        insiste[id].passa = fds_sorte(1000) < (int)(entre(chance, 3, 90) * 10);
        fds_evento("protecao", "\"jogador\":%d,\"contra\":%d,\"chance\":%d,\"tomou\":%d", dono, id, (int)entre(chance, 3, 90), insiste[id].passa);
    }
    insiste[id].ate = relogio + 24;     /* encostado, vale o mesmo resultado */
    return !insiste[id].passa;
}

static void quadro(void) {
    static struct { int s, n, foi; } at[4]; static int posto;
    int vale = fifa && fds_partida();
    relogio++; liga();
    if (vale) { int x = x_(JOG), z = z_(JOG); if (x != bola.x || z != bola.z) { bola.dx = x - bola.x; bola.dz = z - bola.z; bola.x = x; bola.z = z; } }
    if (vale || posto) { botoes(vale); posto = vale; }
    for (int c = 0; c < 4; c++) {       /* L2 + seta: espera firmar, para a diagonal não virar duas */
        int s = vale && r8(FASE) == 6 && r8(PARADA) != 1 && (segura(c) & B_L2) ? seta[c] : 0;
        if (s != at[c].s) { at[c].s = s; at[c].n = 0; if (!s) at[c].foi = 0; }
        else if (s && ++at[c].n == 5 && !at[c].foi) { at[c].foi = 1; conta[5]++; fds_evento("atalho", "\"controle\":%d,\"setas\":%d", c, s);
            for (int i = 1; i < 23; i++) if (r8(fds_jog(i) + J_CTRL) == c) { fds_tatica_atalho(r8(fds_jog(i) + J_TIME) & 1, s); break; } }
    }
}
static void zera(void) { memset(lance, 0, sizeof lance); memset(insiste, 0, sizeof insiste); memset(passe, 0, sizeof passe); memset(cedo, 0, sizeof cedo); memset(vale_, 0, sizeof vale_); }
static int comando(const char *a, char *r, int cap) {
    if (!strncmp(a, "mando", 5)) { unsigned b, x, y; mando.vale = sscanf(a + 5, "%x %u %u", &b, &x, &y) == 3; if (mando.vale) { mando.b = b & 0xFFFF; mando.x = x & 255; mando.y = y & 255; } return snprintf(r, cap, "{\"mando\":%d}", mando.vale); }
    if (!strncmp(a, "curva ", 6)) { sem_curva = a[6] == '0'; return snprintf(r, cap, "{\"curvas\":%d}", curvas); }     /* teste: 0 desliga */
    if (!strncmp(a, "pressa ", 7)) { sem_pressa = a[7] == '0'; return snprintf(r, cap, "{\"pressa\":%d,\"adiantados\":%d}", !sem_pressa, adiantados); }     /* teste: 0 desliga */
    if (!strncmp(a, "cedo ", 5)) { sem_cedo = a[5] == '0'; return snprintf(r, cap, "{\"cedo\":%d}", !sem_cedo); }     /* teste: 0 desliga */
    if (!strncmp(a, "fino ", 5)) { sem_fino = a[5] == '0'; return snprintf(r, cap, "{\"fino\":[%d,%d]}", fino[0].nib, fino[0].d); }     /* teste: 0 volta às oito direções */
    if (strcmp(a, "comandos")) return 0;
    int n = snprintf(r, cap, "{\"fifa\":%d,\"setas\":%d,\"perdidos\":%d,\"ajustes\":[%d,%d,%d,%d],\"lances\":[", fifa, seta[0], conta[4], ajustes, ajuste[0], ajuste[1], ajuste[2]), k = 0;
    for (int i = 1; i < 23; i++) if (lance[i].e) n += snprintf(r + n, cap - n, "%s{\"jogador\":%d,\"nome\":\"%s\",\"passo\":%d}", k++ ? "," : "", i, nome[lance[i].e], lance[i].t);
    return n + snprintf(r + n, cap - n, "]}");
}
const FdsModulo fds_comandos = { "comandos", carrega, quadro, zera, comando };

/* as combinações de L2 do original (mentalidade e estratégias) dão lugar às táticas */
static int cala(CPUState *cpu) { (void)cpu; return fifa; }
PSX_MOD_CONSTRUCTOR(registra_fds_comandos) {
    FDS_TROCA("mentalidade", 0x800EE3F0u, cala, 0x3C078007u, 0x24E754E0u, 0x00003021u, 0x24080001u);
    FDS_TROCA("recebe", 0x80097774u, recebe, 0x27BDFFB8u, 0xAFB3002Cu, 0x00809821u, 0xAFBF0044u);
    FDS_TROCA("estrategias", 0x800EE6F0u, cala, 0x27BDFFD0u, 0xAFB20018u, 0x24120001u, 0xAFB00010u);
}
