/* Dribles: cada seção [drible] do pacote é um drible completo. O gesto do analógico direito é lido em relação à
 * frente do jogador; o movimento é um roteiro de chaves (corrida, giro e bola) sobre uma animação do jogo ou do projeto.
 * Enquanto o roteiro roda, a rotina do jogador é substituída; no fim (ou se alguém tomar a bola) o jogo assume de volta. */
#include "fds.h"
#include "historico.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int t, vel, lado, giro, bf, bl, bh; } Chave;       /* vel e lado em % da corrida do jogador; giro em 1/256 */
typedef struct {
    const char *id;
    int np, passo[8], segura, espelha, janela;
    int dri, vel_min;
    int anim, ini, ritmo, inverte, dur, nc; Chave c[16];
    int sai, sai_livre, sai_vel, toque;
    int folego, cancela, encadeia, cpu;
    int d_quando, d_raio, d_abre, d_chance, d_dur, d_anim, d_vel, d_lado;
} Drible;
#define EMBALO 9
#define MAXD 64
static Drible lista[MAXD]; static int nd, cpu_usa;

static int botao(const char *t) {       /* na ordem em que o jogo guarda os botões */
    static const struct { const char *n; int b; } bs[] = { { "l2", 0 }, { "r2", 1 }, { "l1", 2 }, { "r1", 3 } };
    for (int i = 0; t && i < 4; i++) if (!strcmp(t, bs[i].n)) return 1 << bs[i].b;
    return 0;
}
static int setor(const char *t, int n) {        /* no sentido do giro do jogo; 8 = centro */
    static const char *const s[] = { "f", "fd", "d", "td", "t", "te", "e", "fe", "c" };
    for (int i = 0; i < 9; i++) if ((int)strlen(s[i]) == n && !strncmp(s[i], t, (size_t)n)) return i;
    return -1;
}

static struct { int d, t, f0, esp, bx, bz, tecla, vem; unsigned visto; } ativo[23];         /* d = drible + 1 */
static struct { int t, dur, anim, vel, rumo; } abalo[23];
static struct { int d, esp, ate; } espera[4];                      /* gesto reconhecido, à espera da bola */
static struct { int d, esp, t; } quase[4];                          /* gesto que ainda pode virar outro maior */

static void carrega(void) {
    const FdsSec *s; int v[7];
    nd = 0; memset(ativo, 0, sizeof ativo); memset(abalo, 0, sizeof abalo); memset(espera, 0, sizeof espera); memset(quase, 0, sizeof quase);
    cpu_usa = fds_num(fds_acha("dribles", 0), "cpu", 0);
    for (int i = 0; nd < MAXD && (s = fds_acha("drible", i)); i++) {
        Drible *d = &lista[nd]; const char *g = fds_txt(s, "gesto", "");
        memset(d, 0, sizeof *d);
        d->id = fds_txt(s, "id", "?");
        while (*g && d->np < 8) {
            int n = (int)strcspn(g, " ,"), k = n ? setor(g, n) : -1;
            if (n && k < 0) fds_erro("drible %s: gesto desconhecido", d->id);
            if (k >= 0) d->passo[d->np++] = k;
            g += n; while (*g == ' ' || *g == ',') g++;
        }
        d->segura = botao(fds_txt(s, "segura", NULL)); d->espelha = fds_num(s, "espelha", 1);
        d->janela = fds_num(s, "janela", 15);
        d->dri = fds_num(s, "habilidade", 0); d->vel_min = fds_num(s, "velocidade_min", 0);
        d->anim = fds_num(s, "animacao", 0x92); d->ini = fds_num(s, "quadro", 0); d->ritmo = fds_num(s, "ritmo", 100);
        d->inverte = fds_num(s, "invertida", 0); d->dur = fds_num(s, "duracao", 0);
        d->sai = fds_num(s, "saida", 0); d->sai_livre = fds_num(s, "saida_livre", 0);
        d->sai_vel = fds_num(s, "saida_velocidade", 100); d->toque = fds_num(s, "toque", 0);
        d->folego = fds_num(s, "folego", 0); d->cancela = fds_num(s, "cancela", 0); d->encadeia = fds_num(s, "encadeia", 0);
        d->cpu = fds_num(s, "cpu", 0);
        d->d_quando = fds_num(s, "defesa_quando", 0); d->d_raio = fds_num(s, "defesa_raio", 0); d->d_abre = fds_num(s, "defesa_abertura", 40);
        d->d_chance = fds_num(s, "defesa_chance", 0); d->d_dur = fds_num(s, "defesa_duracao", 0); d->d_anim = fds_num(s, "defesa_animacao", 0);
        d->d_vel = fds_num(s, "defesa_velocidade", 0); d->d_lado = fds_num(s, "defesa_lado", 0);
        for (int k = 0; k < s->n && d->nc < 16; k++) if (!strcmp(s->par[k].chave, "chave") && fds_lista(s->par[k].valor, v, 7) == 7)
            d->c[d->nc++] = (Chave){ v[0], v[1], v[2], v[3], v[4], v[5], v[6] };
        if (!d->nc || d->dur < 1 || d->dur > 240) { fds_erro("drible %s: faltam chaves ou duracao", d->id); continue; }
        nd++;
    }
}

/* ---- contas ---- x = cos, z = sen; volta = 256 */
static double rad(int a) { return a * (3.14159265358979 / 128); }
static int dif(int a, int b) { int d = (a - b) & 255; return d > 128 ? d - 256 : d; }
static int angulo(double x, double z) { return (int)floor(atan2(z, x) * 128 / 3.14159265358979 + .5) & 255; }
static uint32_t atrib(uint32_t p) { return ATRIB + r8(p + J_TIME) * 0x120u + r8(p + J_VAGA) * 12u; }
static int hab_drible(uint32_t p) { return r32(atrib(p) + 4) >> 20 & 7; }
/* com as notas, as estrelas dizem quais dribles ele sabe; a execução é do drible técnico e enganar é da finta corporal */
static int sabe(const Drible *d, uint32_t p) { int n = fds_nota(p, N_FINTAS); return n ? n >= 1 + d->dri * 4 / 7 : hab_drible(p) >= d->dri; }
static int hab_defesa(uint32_t p) { return r32(atrib(p) + 8) & 7; }
static uint32_t bola(void) { return psx_mod_read_word(0x80075710u); }

static Chave agora(const Drible *d, int t) {
    int i = 0;
    while (i + 1 < d->nc && d->c[i + 1].t <= t) i++;
    if (i + 1 >= d->nc || t < d->c[i].t) return d->c[i];
    const Chave *a = &d->c[i], *b = a + 1; Chave r; int n = b->t - a->t, k = t - a->t;
#define M(q) r.q = a->q + (b->q - a->q) * k / n
    r.t = t; M(vel); M(lado); M(giro); M(bf); M(bl); M(bh);
#undef M
    return r;
}

/* ---- gesto ---- os setores percorridos por cada analógico, com a hora de cada mudança */
#define HIST 16
static struct { int ang[HIST], t[HIST], n, ult; } hist[4];  /* ang: direção no campo, ou -1 = centro */
static int relogio;

static int direcao(int x, int y) {      /* direção no campo do que a mão aponta na tela, ou -1 */
    static const int cima[3] = { 2, 8, 1 }, direita[3] = { 4, 1, 2 };   /* como o jogo gira o direcional em cada câmera */
    int cam = r8(0x800757E5u), k = cam == 0 ? 0 : cam == 0x80 ? 1 : 2, u, r;
    if (x * x + y * y < 60 * 60) return -1;
    u = r8(0x80137EB4u + cima[k]); r = r8(0x80137EB4u + direita[k]);
    double a = atan2(x, -y) * 128 / 3.14159265358979;       /* a partir de cima, sentido do relógio */
    return (u + fds_camera_giro() + (int)floor((dif(r, u) > 0 ? a : -a) + .5)) & 255;
}
static struct { int x, y, n; } fita[16]; static int fita_n, fita_i, fita_seg;     /* analógico (e botão segurado) virtual do ensaio */
static int manche(int c, uint8_t s[4]) {
    if (c || fita_i >= fita_n) return psx_mod_read_local_pad_sticks((uint32_t)c, s);
    s[2] = (uint8_t)fita[fita_i].x; s[3] = (uint8_t)fita[fita_i].y;
    if (--fita[fita_i].n <= 0 && ++fita_i >= fita_n) fita_seg = 0;
    return 1;
}
static void le_analogico(int c) {
    uint8_t s[4]; int d, q;
    if (!manche(c, s)) return;
    d = direcao(s[2] - 128, s[3] - 128);
    q = d < 0 ? -1 : ((d + 16) >> 5 & 7) * 32;
    if (relogio > 1 && q == hist[c].ult) return;
    int i = hist[c].n++ % HIST; hist[c].ang[i] = q; hist[c].t[i] = relogio; hist[c].ult = q;
}
/* mão do lado direito do jogador: no jogo o ângulo cresce para a esquerda ou para a direita? x=cos, z=sen e a câmera decidem;
 * aqui "d" é sempre a direita de quem joga, medida pelo sentido do direcional */
static int sentido(void) { int k = r8(0x800757E5u); return dif(r8(0x80137EB4u + (k == 0 ? 4 : k == 0x80 ? 1 : 2)), r8(0x80137EB4u + (k == 0 ? 2 : k == 0x80 ? 8 : 1))) > 0 ? 1 : -1; }

static int bate_gesto(const Drible *d, int c, int frente, int esp, int inteiro) {    /* quantos passos já saíram (todos, se inteiro) */
    int n = hist[c].n, usa = inteiro ? d->np : d->np - 1, k, i, prox = relogio;
    for (; usa >= 1; usa--) {
        i = n - 1; prox = relogio;
        for (k = usa - 1; k >= 0; k--) {
            int alvo = d->passo[k], achou = 0;
            for (int pula = 0; i >= 0 && i > n - HIST; i--, pula++) {
                int a = hist[c].ang[i % HIST], t = hist[c].t[i % HIST], rel;
                if (prox - t > d->janela * (k == usa - 1 ? 1 : 2) && k < usa - 1 && pula) break;
                if (a < 0) rel = 8;
                else { rel = ((dif(a, frente) * sentido() + 16) >> 5) & 7; if (esp) rel = (8 - rel) & 7; }
                if (rel == alvo) { if (k == usa - 1 && relogio - t > d->janela) break; achou = 1; prox = t; i--; break; }
                if (k == usa - 1) break;                    /* o último passo é o de agora */
                if (pula >= 2 || (alvo != 8 && rel == 8)) break;
            }
            if (!achou) break;
        }
        if (k < 0) return usa;
        if (inteiro) return 0;
    }
    return 0;
}

static int segurados(uint32_t p) { int c = r8(p + J_CTRL); return c < 4 ? (uint16_t)r16(0x8007583Cu + 8u * c) : 0; }
static int apertados(uint32_t p) { int c = r8(p + J_CTRL); return c < 4 ? (uint16_t)r16(0x80075840u + 8u * c) : 0; }

static int pode(const Drible *d, uint32_t p) { return fds_anim(d->anim) && sabe(d, p) && r32(p + J_VEL) * 100 >= d->vel_min * r8(p + 0x34D); }

/* ---- roteiro ---- */
static void anima(uint32_t p, int id, int q) {
    uint32_t l = fds_anim(id);
    if (!l) return;
    w16(p + J_ANIM, id); w8(p + J_QUADRO, (uint8_t)q); w32(p + 0x18, l); w32(p + 0x1C, psx_mod_read_word(l + 4u * (uint32_t)q));
}

static void comeca(int id, uint32_t p, int qual, int esp) {
    const Drible *d = &lista[qual]; uint32_t b = bola(); int f = r8(p + J_FRENTE);
    double dx = r16(b + J_X) - r16(p + J_X), dz = r16(b + J_Z) - r16(p + J_Z), c = cos(rad(f)), s = sin(rad(f));
    ativo[id].d = qual + 1; ativo[id].t = ativo[id].tecla = 0; ativo[id].visto = 0; ativo[id].f0 = f; ativo[id].esp = esp ? -1 : 1; ativo[id].vem = r32(p + J_VEL) * 100 / (r8(p + 0x34D) ? r8(p + 0x34D) : 1);
    ativo[id].bx = (int)(dx * c + dz * s); ativo[id].bz = (int)(-dx * s + dz * c) * sentido();
    w8(p + 0x344, 1);                                       /* emenda suave com a animação que vinha */
    w8(p + J_ESPELHO, (uint8_t)((d->inverte != 0) ^ (esp != 0)));
    fds_evento("drible", "\"nome\":\"%s\",\"jogador\":%d,\"espelhado\":%d", d->id, id, esp ? 1 : 0);
}

static int reage(int id, uint32_t p, const Drible *d) {     /* marcadores à frente caem ou não na finta */
    int f0 = ativo[id].f0, n = 0;
    for (int o = 1; o < 23; o++) {
        uint32_t q = fds_jog(o); double dx, dz; int chance;
        if (o == 12 || o == 1 || r8(q + 1) == 0 || r8(q + J_LADO) == r8(p + J_LADO) || abalo[o].dur || (ativo[id].visto >> o & 1)) continue;
        dx = r16(q + J_X) - r16(p + J_X); dz = r16(q + J_Z) - r16(p + J_Z);
        if (dx * dx + dz * dz > (double)d->d_raio * d->d_raio || abs(dif(angulo(dx, dz), f0)) > d->d_abre) continue;
        ativo[id].visto |= 1u << o;                         /* cada marcador é testado uma vez, quando entra no alcance */
        chance = d->d_chance + (fds_nota(p, N_FINTA_CORPO) ? (int)(fds_nota_hoje(p, N_FINTA_CORPO) - fds_nota_hoje(q, N_CONTENCAO)) : 8 * (hab_drible(p) - hab_defesa(q)));
        int caiu = fds_sorte(100) < chance;
        fds_evento("marcador", "\"jogador\":%d,\"contra\":%d,\"caiu\":%d,\"chance\":%d", o, id, caiu, chance);
        if (!caiu) continue;
        abalo[o].t = 0; abalo[o].dur = d->d_dur; abalo[o].anim = d->d_anim; abalo[o].vel = d->d_vel;
        abalo[o].rumo = d->d_lado ? (f0 - 64 * ativo[id].esp * sentido() * d->d_lado) & 255 : r8(q + J_RUMO);
        w8(q + 0x344, 1); n++;
    }
    return n;
}

static void soma(CPUState *cpu, uint32_t p) { psx_mod_call_guest(cpu, 0x80026FD0u, cpu->gpr[31], p, 0, 0, 0); }

static void larga(int id, uint32_t p, const char *por) {
    fds_evento("drible_fim", "\"nome\":\"%s\",\"jogador\":%d,\"como\":\"%s\",\"passos\":%d", lista[ativo[id].d - 1].id, id, por, ativo[id].t);
    fds_lance(L_FINTA, id, 0, strcmp(por, "perdeu") != 0, 0);
    ativo[id].d = 0; w8(p + J_ACAO, 1); w8(p + J_PASSO, 0);
}

static int anda(CPUState *cpu, int id, uint32_t p) {        /* um passo do roteiro; 0 = a rotina do jogo continua daqui */
    const Drible *d = &lista[ativo[id].d - 1]; uint32_t b = bola(); int t = ativo[id].t, s = sentido() * ativo[id].esp, dono = r8(DONO);
    int f0 = ativo[id].f0, frente, vel, q, nq; Chave k; double x, z, c0 = cos(rad(f0)), s0 = sin(rad(f0));
    if (r8(SUBFASE) != 1 || r8(p + J_ACAO) != 2 || r8(p + J_PASSO) != 0x7F) { ativo[id].d = 0; if (r8(SUBFASE) == 1) fds_lance(L_FINTA, id, 0, dono == id, 0); fds_evento("drible_fim", "\"nome\":\"%s\",\"jogador\":%d,\"como\":\"interrompido\",\"passos\":%d,\"acao\":%d", d->id, id, t, r8(p + J_ACAO)); return 0; }
    if (dono && dono != id) { larga(id, p, "perdeu"); return 0; }
    if (d->cancela) {                                       /* passe ou chute pedido no meio sai assim que o drible deixa */
        if (apertados(p) & 0xF0) ativo[id].tecla = apertados(p);
        if (ativo[id].tecla && t >= d->cancela) {
            w16(0x80075840u + 8u * r8(p + J_CTRL), ativo[id].tecla); w8(DONO, (uint8_t)id); w8(p + J_ESPELHO, 0);
            larga(id, p, "cancelado"); w8(p + J_PASSO, 2); return 0;
        }
    }
    if (t >= d->d_quando && d->d_raio) reage(id, p, d);
    k = agora(d, t);
    frente = (f0 + k.giro * s) & 255;
    x = k.vel; z = k.lado * s;
    if (fds_fifa() && t < EMBALO && x < ativo[id].vem) x += (ativo[id].vem - x) * (EMBALO - t) / EMBALO;     /* o embalo da corrida entra no drible e some aos poucos */
    vel = (int)(sqrt(x * x + z * z) * r8(p + 0x34D) / 100);
    w8(p + J_FRENTE, (uint8_t)frente);
    w8(p + J_RUMO, (uint8_t)(vel ? f0 + angulo(x, z) : frente));
    w32(p + J_VEL, vel); soma(cpu, p);
    w32(p + J_FOLEGO, r32(p + J_FOLEGO) - (d->folego * (t + 1) / d->dur - d->folego * t / d->dur) - 1);
    nq = fds_anim_quadros(d->anim); q = d->ini + t * d->ritmo / 100;
    if (nq > 0) q %= nq;
    anima(p, d->anim, q);
    /* bola: parte de onde estava e chega ao roteiro em poucos passos */
    { int e = d->dur / 4 < 6 ? d->dur / 4 + 1 : 6, bf = k.bf, bl = k.bl * ativo[id].esp;
      if (t < e) { bf = ativo[id].bx + (bf - ativo[id].bx) * t / e; bl = ativo[id].bz + (bl - ativo[id].bz) * t / e; }
      bl *= sentido();
      w16(b + J_X, r16(p + J_X) + (int)(bf * c0 - bl * s0)); w16(b + J_Z, r16(p + J_Z) + (int)(bf * s0 + bl * c0));
      w16(b + J_Y, -0x20 - k.bh); }
    w8(b + J_ACAO, k.bh ? 1 : 2); w32(b + J_VEL, vel << 8); w8(b + J_RUMO, r8(p + J_RUMO)); w32(b + J_VY, 0); w16(b + 0x364, 0);
    w8(DONO, (uint8_t)id); w8(0x8007591Au, 0);
    psx_mod_call_guest(cpu, 0x800C2954u, cpu->gpr[31], 0, 0, 0, 0);
    if (++ativo[id].t < d->dur) return 1;
    /* saída: direção do roteiro, ou a do direcional quando o drible deixa */
    { int seg = segurados(p) >> 12, cam = r8(0x800757E5u), nib = cam == 0 ? (seg << 1 & 15) | seg >> 3 : cam == 0x80 ? seg >> 1 | (seg << 3 & 8) : seg;
      int rumo = (f0 + d->sai * s) & 255, quer = nib ? r8(0x80137EB4u + (uint32_t)nib) : 255, dv = quer == 255 ? 0 : dif(quer, rumo);
      if (d->sai_livre) { if (dv > d->sai_livre) dv = d->sai_livre; if (dv < -d->sai_livre) dv = -d->sai_livre; rumo = (rumo + dv) & 255; }
      int toque = d->toque, tec = (int)fds_nota_hoje(p, N_DRIBLE);
      vel = r8(p + 0x34D) * d->sai_vel / 100;
      if (tec) { vel = (int)(vel * (.75 + .3 * tec / 99)); if (fds_sorte(100) < (75 - tec)) toque += 20 + fds_sorte(40); }      /* mal feito: sai mais lento, ou com a bola adiantada */
      w8(p + J_FRENTE, (uint8_t)rumo); w8(p + J_RUMO, (uint8_t)rumo); w32(p + J_VEL, vel); w8(p + 0x33E, (uint8_t)rumo);
      w16(b + J_Y, -0x20);
      psx_mod_call_guest(cpu, 0x800C26F4u, cpu->gpr[31], p, (uint32_t)rumo, (uint32_t)(vel + toque), 0);
      w8(DONO, (uint8_t)id); w8(p + J_ESPELHO, 0);
      psx_mod_call_guest(cpu, 0x80027094u, cpu->gpr[31], p, 0x92, 0, 0);
      psx_mod_call_guest(cpu, 0x800C2954u, cpu->gpr[31], 0, 0, 0, 0); }
    larga(id, p, "completo");
    return 1;
}

static int abalado(CPUState *cpu, int id, uint32_t p) {     /* marcador que caiu na finta */
    int t = abalo[id].t, nq = fds_anim_quadros(abalo[id].anim), acao = r8(p + J_ACAO), v;
    if (r8(SUBFASE) != 1 || r8(DONO) == id || (t && (acao != 2 || r8(p + J_PASSO) != 0x7E))) { abalo[id].dur = 0; return 0; }
    w8(p + J_ACAO, 2); w8(p + J_PASSO, 0x7E);
    v = r8(p + 0x34D) * abalo[id].vel / 100 * (abalo[id].dur - t) / abalo[id].dur;
    w8(p + J_RUMO, (uint8_t)abalo[id].rumo); w32(p + J_VEL, v); soma(cpu, p);
    if (abalo[id].anim) anima(p, abalo[id].anim, nq > 0 ? (t < nq ? t : nq - 1) : 0);
    if (++abalo[id].t >= abalo[id].dur) {
        abalo[id].dur = 0; w8(p + J_ACAO, 0); w8(p + J_PASSO, 0); w32(p + J_VEL, 0);
        psx_mod_call_guest(cpu, 0x80027094u, cpu->gpr[31], p, 1, 0, 0);
    }
    return 1;
}

/* gancho de "este jogador tomou a bola do dono": quem caiu na finta fica no lugar e não toma */
static int toma(CPUState *cpu) {
    int id = r8(cpu->gpr[4] + J_ID);
    if (fds_comando_segura(cpu->gpr[4])) { cpu->gpr[2] = 1; return 1; }
    if (id < 1 || id > 22 || !abalo[id].dur || !r8(DONO) || r8(DONO) == id) return 0;
    cpu->gpr[2] = 1; return 1;
}
PSX_MOD_CONSTRUCTOR(registra_fds_dribles) { FDS_TROCA("toma", 0x800C4E48u, toma, 0x27BDFFD0u, 0xAFB20018u, 0x00809021u, 0x3C041F80u); }

static int com_a_bola(int id, uint32_t p) {     /* dono, com a bola no chão e perto */
    uint32_t b = bola(); int a = r8(p + J_ACAO); double x = r16(b + J_X) - r16(p + J_X), z = r16(b + J_Z) - r16(p + J_Z);
    return r8(DONO) == id && id != 1 && id != 12 && a <= 2 && r16(b + J_Y) >= -0x60 && x * x + z * z < 0x200 * 0x200;
}

static int marcador_perto(uint32_t p) {
    for (int o = 1; o < 23; o++) {
        uint32_t q = fds_jog(o); double x = r16(q + J_X) - r16(p + J_X), z = r16(q + J_Z) - r16(p + J_Z);
        if (r8(q + J_LADO) != r8(p + J_LADO) && x * x + z * z < 900.0 * 900 && abs(dif(angulo(x, z), r8(p + J_FRENTE))) < 56 && o != 1 && o != 12) return 1;
    }
    return 0;
}

/* chamada pelo gancho do passo do jogador (gameplay.c), antes da rotina original; 1 = já resolvido */
static int pedido_d, pedido_esp;
static uint8_t antes[4], gesto_[4], gesto_vem[4], gesto_fr[4];      /* antes: o drible foi pedido com a bola a caminho; gesto_*: para onde ele olhava quando o gesto começou */
int fds_dribla(CPUState *cpu, uint32_t p) {
    int id = r8(p + J_ID), c, novo = -1, esp = 0;
    if (!nd || id < 1 || id > 22) return 0;
    if (abalo[id].dur) return abalado(cpu, id, p);
    if (ativo[id].d && (!lista[ativo[id].d - 1].encadeia || ativo[id].t < lista[ativo[id].d - 1].encadeia)) return anda(cpu, id, p);
    if (r8(SUBFASE) != 1 || !(ativo[id].d || com_a_bola(id, p))) return ativo[id].d ? anda(cpu, id, p) : 0;
    c = r8(p + J_CTRL);
    if (pedido_d) { novo = pedido_d - 1; esp = pedido_esp; pedido_d = 0; if (!fds_anim(lista[novo].anim)) novo = -1; }
    else if (r8(p + 0x334) == 0 && c < 4 && espera[c].d && espera[c].ate >= relogio) {
        novo = espera[c].d - 1; esp = espera[c].esp; espera[c].d = 0;
        if (antes[c] && !pode(&lista[novo], p) && sabe(&lista[novo], p) && fds_anim(lista[novo].anim)) { espera[c].d = novo + 1; novo = -1; }      /* falta embalo: tenta de novo enquanto ele arranca */
        else if (!pode(&lista[novo], p)) { fds_evento("drible_negado", "\"nome\":\"%s\",\"jogador\":%d", lista[novo].id, id); novo = -1; }
    } else if (r8(p + 0x334) && cpu_usa && !ativo[id].d && fds_sorte(100) < cpu_usa && marcador_perto(p)) {
        int soma_p = 0, r;                                  /* o computador escolhe pelo peso de cada drible */
        for (int i = 0; i < nd; i++) if (pode(&lista[i], p)) soma_p += lista[i].cpu;
        r = fds_sorte(soma_p);
        for (int i = 0; soma_p && i < nd; i++) if (pode(&lista[i], p) && (r -= lista[i].cpu) < 0) { novo = i; esp = lista[i].espelha && fds_sorte(2); break; }
    }
    if (novo >= 0) { if (ativo[id].d) larga(id, p, "encadeado"); comeca(id, p, novo, esp); w8(p + J_ACAO, 2); w8(p + J_PASSO, 0x7F); }
    return ativo[id].d ? anda(cpu, id, p) : 0;
}

static uint8_t vindo[4];                /* o gesto foi feito com a bola ainda a caminho: espera ela chegar */
int fds_drible_pedido(int c) { return c >= 0 && c < 4 && espera[c].d && espera[c].ate >= relogio; }
static void quadro(void) {              /* reconhece o gesto de cada controle e deixa pronto para o passo do jogador */
    relogio++;
    if (!nd || !fds_partida() || r8(SUBFASE) != 1) return;
    for (int c = 0; c < 4; c++) {
        int id = 0, melhor = -1, esp = 0, np = 0, mais = 0; uint32_t p;
        le_analogico(c);
        if (vindo[c] && r8(DONO)) { if (r8(DONO) < 23 && r8(fds_jog(r8(DONO)) + J_LADO) == vindo[c] - 1) espera[c].ate = relogio + 45; else espera[c].d = 0; vindo[c] = 0; }
        if (quase[c].d && relogio - quase[c].t > 40) quase[c].d = 0;
        if (!hist[c].n || relogio - hist[c].t[(hist[c].n - 1) % HIST] > 30) { gesto_[c] = 0; continue; }
        for (int i = 1; i < 23; i++) if (r8(fds_jog(i) + J_CTRL) == c && r8(fds_jog(i) + 0x334) == 0 && (r8(DONO) == i || (fds_fifa() && fds_cedo_vem(fds_jog(i))))) id = i;
        if (!id) continue;
        p = fds_jog(id);
        int fr, seg = segurados(p) | (c ? 0 : fita_seg);
        if (!gesto_[c]) { gesto_[c] = 1; gesto_vem[c] = r8(DONO) != id; gesto_fr[c] = r8(p + J_FRENTE); }
        fr = gesto_vem[c] ? gesto_fr[c] : r8(p + J_FRENTE);           /* quem recebe vai girando para a bola: vale a frente do começo do gesto */
        for (int i = 0; i < nd; i++) for (int e = 0; e <= (lista[i].espelha ? 1 : 0); e++) {
            const Drible *d = &lista[i]; int peso = d->np * 2 + (d->segura != 0);
            if (d->np && !(d->segura & ~seg) && peso > np && bate_gesto(d, c, fr, e, 1)) { np = peso; melhor = i; esp = e; }
        }
        if (melhor >= 0) { quase[c].d = melhor + 1; quase[c].esp = esp; quase[c].t = relogio; }
        if (!quase[c].d) continue;
        /* se este gesto também é o começo de outro mais longo, espera o analógico voltar ao centro (e, se o outro passa pelo centro, mais um instante) ou o tempo passar */
        for (int i = 0, k; i < nd; i++) for (int e = 0; e <= (lista[i].espelha ? 1 : 0); e++) {
            const Drible *d = &lista[i], *q = &lista[quase[c].d - 1];
            if (d->np > q->np && !(d->segura & ~seg) && (k = bate_gesto(d, c, fr, e, 0)) >= q->np && k - q->np + 1 > mais) mais = k > q->np ? 2 : 1;
        }
        if ((hist[c].ult >= 0 ? mais && relogio - quase[c].t < lista[quase[c].d - 1].janela : mais == 2 && relogio - hist[c].t[(hist[c].n - 1) % HIST] < 9)) { if (melhor >= 0) quase[c].t = hist[c].t[(hist[c].n - 1) % HIST]; continue; }
        espera[c].d = quase[c].d; espera[c].esp = quase[c].esp; vindo[c] = r8(DONO) == id ? 0 : 1 + r8(p + J_LADO); antes[c] = vindo[c] != 0; gesto_[c] = 0; espera[c].ate = relogio + (vindo[c] ? 180 : 20); hist[c].n = 0; quase[c].d = 0;
    }
}

/* ---- ensaio ---- "analogico ..." move um analógico direito virtual; "drible N [espelhado]" manda o dono da bola fazer; "gesto N [espelhado]" faz o gesto dele no controle 1; "cena distancia lado" põe quem está no controle 1 (ou, sem ninguém, o dono da bola) sozinho no meio do campo, com um marcador à frente */
int fds_driblando(int id) { return id < 23 && ativo[id].d; }
static int comando(const char *a, char *r, int cap) {
    int v[3] = { 0, 0, 0 };
    if (!strcmp(a, "dribles")) {
        int k = 0, n = snprintf(r, cap, "{\"dribles\":%d,\"dono\":%d,\"direcao\":%d,\"ativo\":[", nd, r8(DONO), hist[0].ult);
        for (int i = 1; i < 23 && n < cap - 80; i++) if (ativo[i].d) n += snprintf(r + n, cap - n, "%s{\"jogador\":%d,\"nome\":\"%s\",\"passo\":%d}", k++ ? "," : "", i, lista[ativo[i].d - 1].id, ativo[i].t);
        return n + snprintf(r + n, cap - n, "]}");
    }
    if (!strncmp(a, "drible ", 7)) {
        fds_lista(a + 7, v, 2);
        if (v[0] < 0 || v[0] >= nd) return snprintf(r, cap, "{\"erro\":\"nao existe\"}");
        pedido_d = v[0] + 1; pedido_esp = v[1];
        return snprintf(r, cap, "{\"drible\":\"%s\"}", lista[v[0]].id);
    }
    if (!strncmp(a, "gesto ", 6)) {
        const Drible *d; int dono = r8(DONO), fr;
        fds_lista(a + 6, v, 2);
        if (v[0] < 0 || v[0] >= nd) return snprintf(r, cap, "{\"erro\":\"nao existe\"}");
        for (int i = 1; !dono && i < 23; i++) if (!r8(fds_jog(i) + J_CTRL) && !r8(fds_jog(i) + 0x334) && fds_fifa() && fds_cedo_vem(fds_jog(i))) dono = i;
        if (!dono || r8(fds_jog(dono) + 0x334) || r8(fds_jog(dono) + J_CTRL)) return snprintf(r, cap, "{\"erro\":\"o controle 1 esta sem a bola\"}");
        d = &lista[v[0]]; fr = r8(fds_jog(dono) + J_FRENTE);
        for (int i = 0; i < d->np; i++) {                   /* a direção da mão que vira o passo pedido nesta câmera */
            int s = d->passo[i], alvo, perto = 999;
            fita[i].x = fita[i].y = 128; fita[i].n = 4;
            if (s == 8) continue;
            alvo = fr + (v[1] ? -s : s) * 32 * sentido();
            for (int k = 0; k < 16; k++) {
                int x = (int)(127 * sin(k * .3926991)), y = (int)(-127 * cos(k * .3926991)), e = abs(dif(direcao(x, y), alvo & 255));
                if (e < perto) { perto = e; fita[i].x = 128 + x; fita[i].y = 128 + y; }
            }
        }
        fita[d->np].x = fita[d->np].y = 128; fita[d->np].n = 40;
        fita_n = d->np + 1; fita_i = 0; fita_seg = d->segura;
        return snprintf(r, cap, "{\"gesto\":\"%s\"}", d->id);
    }
    if (!strncmp(a, "analogico ", 10)) {        /* "x y quadros" repetido, 0 a 255, meio em 128 */
        int l[48], n = fds_lista(a + 10, l, 48) / 3;
        for (int i = 0; i < n; i++) { fita[i].x = l[3 * i]; fita[i].y = l[3 * i + 1]; fita[i].n = l[3 * i + 2]; }
        fita_n = n; fita_i = fita_seg = 0;
        return snprintf(r, cap, "{\"passos\":%d}", n);
    }
    if (!strncmp(a, "cena ", 5)) {
        int eu = 0, m; uint32_t p, q, b = bola();
        fds_lista(a + 5, v, 3);
        if (!fds_bola_rola()) return snprintf(r, cap, "{\"erro\":\"a bola nao esta rolando\",\"partida\":%d}", fds_partida() != 0);
        for (int i = 2; i < 23; i++) if (i != 12 && r8(fds_jog(i) + J_CTRL) == 0 && !r8(fds_jog(i) + 0x334)) eu = i;
        if (!eu && r8(DONO) != 1 && r8(DONO) != 12) eu = r8(DONO);
        if (!eu || eu > 22) return snprintf(r, cap, "{\"erro\":\"a bola nao esta rolando\"}");
        p = fds_jog(eu); m = eu < 12 ? 16 : 5;
        for (int i = 2; i < 23; i++) if (i != 12) {         /* os outros vão para longe e voltam jogando */
            q = fds_jog(i); w16(q + J_X, i == eu ? 0 : -8000 - 150 * i); w16(q + J_Z, i == eu ? 0 : (i % 11 - 5) * 900); w32(q + J_VEL, 0);
            w8(q + J_ACAO, 0); w8(q + J_PASSO, 0); ativo[i].d = 0; abalo[i].dur = 0;
        }
        w8(p + J_FRENTE, 0); w8(p + J_RUMO, 0); w8(p + J_ACAO, 1); w8(p + J_PASSO, 0);
        if (v[0]) { q = fds_jog(m); w16(q + J_X, v[0]); w16(q + J_Z, v[1] * sentido()); w8(q + J_FRENTE, 128); w8(q + J_RUMO, 128); }
        w16(b + J_X, 110); w16(b + J_Z, 0); w16(b + J_Y, -0x20); w8(b + J_ACAO, 2); w32(b + J_VEL, 0); w32(b + J_VY, 0); w16(b + 0x364, 0);
        w8(DONO, (uint8_t)eu); w8(b + 0x34A, 4);
        return snprintf(r, cap, "{\"dono\":%d,\"marcador\":%d}", eu, v[0] ? m : 0);
    }
    return 0;
}
static void zera(void) { memset(ativo, 0, sizeof ativo); memset(abalo, 0, sizeof abalo); memset(hist, 0, sizeof hist); memset(espera, 0, sizeof espera); memset(quase, 0, sizeof quase); memset(antes, 0, sizeof antes); memset(gesto_, 0, sizeof gesto_); pedido_d = 0; }

const FdsModulo fds_dribles = { "dribles", carrega, quadro, zera, comando };
