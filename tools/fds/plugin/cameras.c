/* Câmeras: vistas novas para a partida, descritas no pacote, e o botão que troca de uma para outra.
 *
 * O jogo calcula a câmera uma vez por passo em 0x800C9114 (olho, alvo) quando a bola rola ou o lance a segue.
 * Aqui a rotina original roda (ela cuida das transições) e o resultado é trocado pelo da câmera escolhida.
 * Gol, escanteio, falta e replay usam outras rotinas e ficam como no jogo.
 *
 * O direcional do jogo só conhece câmeras a cada 90 graus; o que o jogador aperta é girado para a vista nova. */
#include "fds.h"
#include <math.h>
#include <string.h>
#include "host_osd.h"

#define VISTA    0x8007B834u            /* 1 lateral, 3 ao longo do campo, 0 qualquer: sem esconder partes do estádio */
#define GIRO     0x800757E5u
#define PERTO    0x80075790u            /* 1 = divide as placas do gramado perto da lente */
#define LENTE    0x800757F4u
#define NORMAL   0x560
#define PI       3.14159265358979

enum { BOLA, JOGADOR, CENTRO }; enum { MUNDO, ATAQUE, FRENTE };
typedef struct {
    char id[24], nome[40], titulo[40];
    int segue, base, angulo, dist, altura, alvo, sobe, adianta, zoom, ac_x, ac_z, lim_x, lim_z, suave, vira, firme, folga;
} Camera;
enum { MAX_CAM = 24 };
static Camera cam[MAX_CAM]; static int ncam, atual;         /* atual: 0 = a do jogo, n = cam[n - 1] */
static int botao = 0x100, anota;       /* anota: um evento por passo, para medir o movimento */
static struct { double o[3], a[3], vo[3], va[3], base, lado, bola[2]; int ha, quadro, para[3]; } est;
static int escolhido;                   /* ficha que o comando "segue" pôs no lugar do jogador com a bola; 0 = ninguém */
static int mira[3];                     /* teste: x e z no lugar da bola; o terceiro diz se vale */
static int gira, lente, cru[4], girado[4], preso_em[4];                  /* gira: oitavos de volta entre a vista e a lateral do jogo */

static int nome_em(const char *v, const char *lista) {      /* posição da palavra na lista "a b c" */
    size_t n = strlen(v); int k = 0;
    for (const char *p = lista; *p; k++) { size_t m = strcspn(p, " "); if (m == n && !memcmp(p, v, n)) return k; p += m; while (*p == ' ') p++; }
    return 0;
}
static void carrega(void) {
    const FdsSec *s = fds_acha("cameras", 0); char antes[24] = "";
    if (atual) strcpy(antes, cam[atual - 1].id);
    ncam = 0;
    for (int i = 0; ncam < MAX_CAM && (s = fds_acha("camera", i)); i++) {
        Camera *c = &cam[ncam++]; memset(c, 0, sizeof *c);
        snprintf(c->id, sizeof c->id, "%s", fds_txt(s, "id", "")); snprintf(c->nome, sizeof c->nome, "%s", fds_txt(s, "nome", c->id)); snprintf(c->titulo, sizeof c->titulo, "%s", fds_txt(s, "titulo", c->nome));
        c->segue = nome_em(fds_txt(s, "segue", "bola"), "bola jogador centro");
        c->base = nome_em(fds_txt(s, "referencia", "campo"), "campo ataque jogador");
        c->angulo = fds_num(s, "angulo", 0); c->dist = fds_num(s, "distancia", 7680); c->altura = fds_num(s, "altura", 2560);
        c->alvo = fds_num(s, "alvo_altura", 320); c->sobe = fds_num(s, "alvo_sobe", 0); c->adianta = fds_num(s, "adianta", 0);
        c->zoom = fds_num(s, "lente", NORMAL); if (c->zoom < 200) c->zoom = 200;
        c->ac_x = fds_num(s, "acompanha_x", 100); c->ac_z = fds_num(s, "acompanha_z", 100);
        c->lim_x = fds_num(s, "limite_x", 13300); c->lim_z = fds_num(s, "limite_z", 8800);
        c->suave = fds_num(s, "suavidade", 80); c->vira = fds_num(s, "suavidade_giro", 92);
        c->firme = fds_num(s, "firme", 0); c->folga = fds_num(s, "folga", 0);
    }
    s = fds_acha("cameras", 0);
    static const int bit[] = { 0x100, 0x200, 0x400, 1, 2, 4, 8, 0 };
    botao = s ? bit[nome_em(fds_txt(s, "botao", "select"), "select l3 r3 l2 r2 l1 r1 nenhum")] : 0;
    atual = 0;
    if (antes[0]) { for (int i = 0; i < ncam; i++) if (!strcmp(cam[i].id, antes)) atual = i + 1; }
    else if (s) atual = fds_num(s, "inicial", 0);
    if (atual < 0 || atual > ncam) atual = 0;
    if (!atual) gira = 0;
}
static void usa(int n) {
    atual = n; est.ha = 0; if (!n) gira = 0;
    if (!fds_menu_aberto()) host_osd_push(n ? cam[n - 1].nome : "Camera do jogo", 1500);
    fds_evento("camera", "\"id\":\"%s\"", n ? cam[n - 1].id : "");
}

static uint32_t seguido(void) {         /* quem a câmera "jogador" acompanha */
    int d = r8(DONO);
    if (escolhido) return fds_jog(escolhido);
    for (int i = 1; i < 23; i++) if (r8(fds_jog(i) + J_CTRL) == 0 && !r8(fds_jog(i) + 0x334)) return fds_jog(i);
    if (!d) d = r8(0x8007B843u);        /* o último que tocou */
    return d > 0 && d < 23 ? fds_jog(d) : fds_jog(0);
}
static double volta(double a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
static double preso(double v, int m) { return v < -m ? -m : v > m ? m : v; }

/* câmera firme: a vista anda como presa a uma mola sem balanço (nem o começo nem o fim do movimento dão tranco) */
static double mola(double *v, double x, double para, double w) {
    double d = x - para, t = *v + w * d, e = exp(-w);
    *v = (*v - w * t) * e; return para + (d + t) * e;
}
static int filma(CPUState *cpu) {
    uint32_t para = cpu->gpr[4]; const Camera *c; double p[3], o[3], base, ang, k, lado;
    if (!atual) return 0;
    c = &cam[atual - 1];
    func_override_call_original(cpu);
    { uint32_t f = c->segue == JOGADOR ? seguido() : fds_jog(0), b = fds_jog(0);
      int ult = r8(0x8007B843u);
      lado = ult > 0 && ult < 23 && r8(fds_jog(ult) + J_LADO) ? -1 : 1;
      if (est.ha && (int)fds_quadro() - est.quadro > 20) est.ha = 0;
      p[0] = c->segue == CENTRO ? 0 : r16(f + J_X); p[2] = c->segue == CENTRO ? 0 : r16(f + J_Z);
      if (mira[2]) { p[0] = mira[0]; p[2] = mira[1]; }
      if (c->firme) {                   /* os toques curtos da condução cabem na folga; na troca de posse, a vista vira devagar */
          est.lado = est.ha ? est.lado + (lado - est.lado) * .04 : lado;
          for (int i = 0; i < 2; i++) { double q = p[2 * i], g = est.bola[i]; est.bola[i] = !est.ha ? q : g < q - c->folga ? q - c->folga : g > q + c->folga ? q + c->folga : g; p[2 * i] = est.bola[i]; }
      }
      p[1] = -c->alvo + (r16(b + J_Y) + 0x20) * c->sobe / 100.0;
      base = PI / 2;                    /* de frente para o campo, como a TV */
      if (c->base == ATAQUE) base = lado > 0 ? 0 : PI;
      if (c->base == FRENTE) { base = r8(f + J_FRENTE) * PI / 128; if (f == b) base = lado > 0 ? 0 : PI; }
            if (est.ha && c->base != MUNDO) base = est.base + volta(base - est.base) * (100 - c->vira) / 100;
      est.base = volta(base);
      ang = base + c->angulo * PI / 180;
      /* vista do campo: a câmera inteira anda à frente do lance; atrás do ataque ou do jogador, só o olhar vai à frente */
      if (c->base == MUNDO) p[0] += (c->firme ? est.lado : lado) * c->adianta;
      p[0] = preso(p[0], c->lim_x); p[2] = preso(p[2], c->lim_z);
      o[0] = p[0] * c->ac_x / 100 - cos(ang) * c->dist; o[1] = -c->altura; o[2] = p[2] * c->ac_z / 100 - sin(ang) * c->dist;
      if (c->base != MUNDO) { p[0] += cos(base) * c->adianta; p[2] += sin(base) * c->adianta; } }
    k = est.ha ? (100 - c->suave) / 100.0 : 1;
    if (c->firme) for (int i = 0; i < 3; i++) {
        double d;
        if (!est.ha) { est.a[i] = p[i]; est.o[i] = o[i]; est.va[i] = est.vo[i] = 0; }
        else { est.a[i] = mola(&est.va[i], est.a[i], p[i], 2 * k); est.o[i] = mola(&est.vo[i], est.o[i], o[i], 2 * k); }
        /* o jogo gira a vista em degraus grossos: olho e alvo arredondam juntos, para a direção não ficar indo e voltando */
        d = est.a[i] - est.o[i]; if (!est.ha || fabs(d - est.para[i]) > 1) est.para[i] = (int)floor(d + .5);
        w32(para + 4 * i, (int)floor(est.o[i] + .5)); w32(para + 12 + 4 * i, (int)floor(est.o[i] + .5) + est.para[i]);
    }
    else for (int i = 0; i < 3; i++) {
        est.a[i] = est.ha ? est.a[i] + (p[i] - est.a[i]) * k : p[i];
        est.o[i] = est.ha ? est.o[i] + (o[i] - est.o[i]) * k : o[i];
        w32(para + 4 * i, (int)est.o[i]); w32(para + 12 + 4 * i, (int)est.a[i]);
    }
    est.ha = 1; est.quadro = (int)fds_quadro();
    if (anota) fds_evento("camera_passo", "\"bola\":[%d,%d],\"lado\":%d,\"olho\":[%d,%d,%d],\"alvo\":[%d,%d,%d]", r16(JOG + J_X), r16(JOG + J_Z), (int)lado,
        r32(para), r32(para + 4), r32(para + 8), r32(para + 12), r32(para + 16), r32(para + 20));
    w8(VISTA, 0); w8(GIRO, 0x40); w8(PERTO, 1);
    ang = atan2(est.a[2] - est.o[2], est.a[0] - est.o[0]);
    gira = (int)floor(volta(ang - PI / 2) / (PI / 4) + .5) & 7;
    if (lente != c->zoom) { lente = c->zoom; }
    w32(LENTE, lente); psx_mod_call_guest(cpu, 0x8003F79Cu, cpu->gpr[31], (uint32_t)lente, 0, 0, 0);
    return 1;
}
static int decide(CPUState *cpu) {      /* antes de qualquer câmera: devolve a lente que o jogo espera */
    if (lente) { lente = 0; gira = 0; w32(LENTE, NORMAL); psx_mod_call_guest(cpu, 0x8003F79Cu, cpu->gpr[31], NORMAL, 0, 0, 0); }
    return 0;
}

/* direcional: bits cima 1, direita 2, baixo 4, esquerda 8 */
static int roda(int nib, int oitavos) {
    static const int oitavo[16] = { -1, 2, 0, 1, 6, -1, 7, 0, 4, 3, -1, 2, 5, 4, 6, -1 }, volta_[8] = { 2, 3, 1, 9, 8, 12, 4, 6 };
    return oitavo[nib] < 0 ? nib : volta_[(oitavo[nib] + oitavos) & 7];
}
static int controle(CPUState *cpu) {    /* leitura de um controle: (porta, dados, número) */
    int c = cpu->gpr[6] & 0xff; uint32_t h = 0x8007583Cu + 8u * c, p = h + 4; int v, a, g;
    if (c > 3 || !fds_ligado) return 0;
    if (!r8(cpu->gpr[5]) && r8(cpu->gpr[5] + 1) == 0x80) return 0;     /* multitap: o jogo chama de novo para cada controle */
    if (cru[c] != girado[c] && (uint16_t)r16(h) == girado[c]) w16(h, cru[c]);
    func_override_call_original(cpu);
    v = (uint16_t)r16(h);
    fds_no_jogo(cpu);
    if (r8(SUBFASE) == 11 && fds_partida() && fds_nativo()) {     /* na repetição, □ abriria a tela antiga de salvar no cartão; X pula, como Start */
        int n = r16(p); if (n & 0x40) { n |= 0x800; v |= 0x800; } n &= ~0xC0; v &= ~0xC0; w16(h, v); w16(p, n);
    }
    if (fds_menus_controle(c, h)) { cru[c] = v; girado[c] = (uint16_t)r16(h); return 1; }
    a = (uint16_t)r16(p);
    if (botao && (a & botao) && c == 0 && fds_partida() && r8(SUBFASE) <= 1) { usa((atual + 1) % (ncam + 1)); a &= ~botao; w16(p, a); }
    /* enquanto a mão não muda, vale o giro de quando ela apertou: a câmera vira atrás do jogador e ele segue reto */
    if (!(v >> 12) || v >> 12 != cru[c] >> 12) preso_em[c] = gira;
    g = preso_em[c]; cru[c] = girado[c] = v;
    if (g && atual && fds_partida() && r8(SUBFASE) == 1) {
        girado[c] = (v & 0xfff) | roda(v >> 12, g) << 12; w16(h, girado[c]);
        w16(p, (a & 0xfff) | (a >> 12 ? roda(v >> 12, g) << 12 : 0));
    }
    return 1;
}
int fds_camera_cru(int c) { return cru[c] >> 12; }       /* as setas como a mão apertou, sem o giro da câmera */
int fds_camera_de_fora(void) { return (atual && lente) || (fds_nativo() && r8(TEMPO) == 4 && r8(SUBFASE) == 8); }      /* câmera do projeto filmando, ou o jogo na disputa por pênaltis: nada entre ela e o campo */
int fds_camera_atual(void) { return atual; }
int fds_camera_quantas(void) { return ncam; }
const char *fds_camera_nome(int n) { return n > 0 && n <= ncam ? cam[n - 1].titulo : "C\xC3\xA2mera original do jogo"; }
const char *fds_camera_id(int n) { return n > 0 && n <= ncam ? cam[n - 1].id : ""; }
void fds_camera_medidas(int *dist, int *altura, int *lente_) {      /* em metros, e a lente em % da normal */
    const Camera *c = atual ? &cam[atual - 1] : NULL;
    *dist = c ? (c->dist + 130) / 260 : 0; *altura = c ? (c->altura + 130) / 260 : 0; *lente_ = c ? c->zoom * 100 / NORMAL : 100;
}
int fds_camera_giro(void) { return atual ? gira * 32 : 0; }

static int comando(const char *a, char *r, int cap) {
    if (!strcmp(a, "cameras")) {
        int n = snprintf(r, cap, "{\"atual\":%d,\"giro\":%d,\"olho\":[%d,%d,%d],\"alvo\":[%d,%d,%d],\"lente\":%d,\"cameras\":[", atual, gira,
            r32(0x1F800000u), r32(0x1F800004u), r32(0x1F800008u), r32(0x1F80000Cu), r32(0x1F800010u), r32(0x1F800014u), r32(LENTE));
        for (int i = 0; i < ncam && n < cap - 40; i++) n += snprintf(r + n, cap - n, "%s\"%s\"", i ? "," : "", cam[i].id);
        return n + snprintf(r + n, cap - n, "]}");
    }
    if (!strncmp(a, "camera_anota ", 13)) { anota = a[13] == '1'; return snprintf(r, cap, "{\"anota\":%d}", anota); }
    if (!strncmp(a, "segue ", 6)) {
        int v = -1; fds_lista(a + 6, &v, 1);
        if (v < 0 || v > 22) return snprintf(r, cap, "{\"erro\":\"nao existe\"}");
        escolhido = v; est.ha = 0; return snprintf(r, cap, "{\"segue\":%d}", v);
    }
    if (!strncmp(a, "camera_mira", 11)) { mira[2] = sscanf(a + 11, "%d %d", &mira[0], &mira[1]) == 2; est.ha = 0; return snprintf(r, cap, "{\"mira\":%d}", mira[2]); }
    if (!strncmp(a, "camera ", 7)) {
        int v = -1; fds_lista(a + 7, &v, 1);
        if (v < 0 || v > ncam) return snprintf(r, cap, "{\"erro\":\"nao existe\"}");
        usa(v); return snprintf(r, cap, "{\"camera\":\"%s\"}", v ? cam[v - 1].id : "");
    }
    return 0;
}
static void zera(void) { est.ha = 0; gira = lente = 0; memset(cru, 0, sizeof cru); memset(girado, 0, sizeof girado); }

PSX_MOD_CONSTRUCTOR(registra_fds_cameras) {
    FDS_TROCA("camera", 0x800C9114u, filma, 0x27BDFF38u, 0xAFB200B8u, 0x00809021u, 0xAFB300BCu);
    FDS_TROCA("decide", 0x800C8E10u, decide, 0x3C028007u, 0x90425782u, 0x27BDFFE0u, 0xAFB00010u);
    FDS_TROCA("controle", 0x8001C0B8u, controle, 0x27BDFFE8u, 0x00804021u, 0xAFB00010u, 0x00A08021u);
}
const FdsModulo fds_cameras = { "cameras", carrega, NULL, zera, comando };
