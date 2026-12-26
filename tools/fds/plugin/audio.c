/* Áudio: volumes por grupo, troca de sons do jogo, música própria, sons ligados a acontecimentos e torcida em camadas.
 *
 * O jogo pede qualquer som por uma rotina só, 0x80037000(número): 0x001 a 0x011 são ordens (pausar, parar), 0x200 a
 * 0x20A são as faixas de CD, 0x500 a 0x526 os efeitos do banco e, dali para cima, narração e torcida lidas do disco
 * para as vozes 23 e 22. Aqui o pedido é visto antes; os sons do projeto são somados na saída, depois do som do console. */
#include "fds.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { SOM = 0x80037000u, VOL_TAB = 0x80055D0Cu, OP_EFEITO = 0x80061B04u, OP_NARRA = 0x80061B06u, OP_MUSICA = 0x80061C5Cu,
       MUSICA_JOGO = 0x80061C66u, FAIXAS = 0x80055F74u, META = 0x3320 };
enum { EFEITOS, MUSICA, TORCIDA, NARRACAO, INTERFACE, NG };            /* grupos de volume */
static const char *const nome_grupo[NG] = { "efeitos", "musica", "torcida", "narracao", "interface" };
static int vol[NG];                                                     /* só dos sons do jogo; os do projeto têm o próprio */

/* ---- sons do pacote ---- WAV de 16 bits a 44100 Hz; o Studio entrega sempre assim */
typedef struct { char *arq; uint8_t *mem; const int16_t *pcm; uint32_t n; int canais; float vol; int usado; } Som;
#define MSOM 256
static Som som[MSOM]; static int nsom;

#define MLIS 16
typedef struct { int de, ate, faz, vol, n, som[MLIS], grupo, ultimo; } Troca;    /* faz: 0 toca, 1 cala, 2 troca, 3 soma */
typedef struct { int id, n, som[MLIS], sorteia, vez, repete; } Faixa;
typedef struct { const char *ev, *nome; int lado, time, jogador, anim, quadro, n, som[MLIS], grupo, vol, atraso, chance, espera, ultimo; uint32_t livre; } Quando;
typedef struct { int som, quando, lado, vol, entra, sai, canal; float nivel; } Camada;
#define MTRO 256
#define MFAI 16
#define MQUA 128
#define MCAM 16
static Troca tro[MTRO]; static Faixa fai[MFAI]; static Quando qua[MQUA]; static Camada cam[MCAM];
static int ntro, nfai, nqua, ncam;

/* ---- mesa ---- */
typedef struct { const Som *s; uint32_t pos, falta; float g, alvo, passo; int grupo, laco, faixa, marca; } Canal;
#define NCAN 48
static Canal can[NCAN];
static float ganho[NG]; static int parado; static float pico;
static uint32_t tocados;

static int abre_wav(Som *s, const char *arq) {
    uint32_t tam = 0, p = 12, rate = 0; int bits = 0, fmt = 0; uint8_t *m = fds_le(arq, &tam);
    if (!m || tam < 44 || memcmp(m, "RIFF", 4) || memcmp(m + 8, "WAVE", 4)) { free(m); return 0; }
    s->mem = m; s->pcm = NULL; s->canais = 0;
    while (p + 8 <= tam) {
        uint32_t n; memcpy(&n, m + p + 4, 4);
        if (n > tam - p - 8) n = tam - p - 8;
        if (!memcmp(m + p, "fmt ", 4) && n >= 16) { fmt = m[p + 8]; s->canais = m[p + 10]; memcpy(&rate, m + p + 12, 4); bits = m[p + 22]; }
        else if (!memcmp(m + p, "data", 4) && s->canais) { s->pcm = (const int16_t *)(m + p + 8); s->n = n / (2u * (uint32_t)s->canais); break; }
        p += 8 + n + (n & 1);
    }
    if (!s->pcm || !s->n || fmt != 1 || bits != 16 || rate != 44100 || s->canais > 2) { free(m); s->mem = NULL; return 0; }
    return 1;
}
static void fecha_som(Som *s) { free(s->mem); free(s->arq); memset(s, 0, sizeof *s); }

static int toca(int i, int grupo, int v, int laco, int atraso_ms) {     /* devolve canal ou -1 */
    int k = -1;
    if (i < 0 || i >= nsom || !som[i].mem) return -1;
    for (int c = 0; c < NCAN; c++) if (!can[c].s) { k = c; break; }
    if (k < 0) { uint32_t m = 0; for (int c = 0; c < NCAN; c++) if (!can[c].laco && !can[c].faixa && can[c].pos >= m) { m = can[c].pos; k = c; } }
    if (k < 0) return -1;
    can[k] = (Canal){ &som[i], 0, (uint32_t)atraso_ms * 441 / 10, som[i].vol * v / 100.f, 0, 0, grupo, laco, 0, 0 };
    can[k].alvo = can[k].g; tocados++;
    return k;
}
static int sorteia(const int *l, int n, int *ultimo) {                  /* não repete o último quando há escolha */
    int k = n > 1 ? fds_sorte(n - (*ultimo >= 0 && *ultimo < n)) : 0;
    if (n > 1 && *ultimo >= 0 && *ultimo < n && k >= *ultimo) k++;
    *ultimo = k;
    return l[k];
}
static void vai(Canal *c, float alvo, int ms) { c->alvo = alvo; c->passo = ms > 0 ? fabsf(alvo - c->g) / (ms * 44.1f) : 1e9f; if (c->passo <= 0) c->passo = 1e9f; }

static int fmus = -1; static int fvol = 100, faixa_n;                   /* música própria: qual faixa do jogo ela substitui */
static void para_musica(int ms) { for (int c = 0; c < NCAN; c++) if (can[c].s && can[c].faixa) { vai(&can[c], 0, ms); can[c].laco = 0; can[c].marca = 1; } fmus = -1; }
static void toca_musica(int f) {
    Faixa *x = &fai[f]; int s, k;
    if (x->sorteia) s = sorteia(x->som, x->n, &x->vez); else { x->vez = (x->vez + 1) % x->n; s = x->som[x->vez]; }
    k = toca(s, MUSICA, 100, x->repete && x->n == 1, 0);
    if (k >= 0) { can[k].faixa = ++faixa_n; fmus = f; fvol = 100; }
}

static int16_t *fita; static uint32_t fita_n, fita_max;                 /* "grava": o que saiu, para conferir ou comparar */

#define BLOCO 1024
static void mistura(int16_t *est, uint32_t frames) {                    /* até BLOCO quadros */
    static float m[BLOCO * 2], teto; int algum = 0;
    for (int c = 0; c < NCAN; c++) if (can[c].s) algum = 1;
    if (!algum && teto <= 32000) return;                                /* sem som do projeto, o jogo sai intacto */
    for (uint32_t i = 0; i < frames * 2; i++) m[i] = est[i];
    for (int c = 0; c < NCAN; c++) {
        Canal *k = &can[c]; const Som *s = k->s; float g, b;
        if (!s) continue;
        if (parado && k->grupo != INTERFACE && k->grupo != MUSICA) continue;
        b = ganho[k->grupo];
        for (uint32_t i = 0; i < frames; i++) {
            if (k->falta) { k->falta--; continue; }
            if (k->g != k->alvo) { if (fabsf(k->alvo - k->g) <= k->passo) k->g = k->alvo; else k->g += k->alvo > k->g ? k->passo : -k->passo; }
            if (k->marca && k->g <= 0) { k->s = NULL; break; }
            if (k->pos >= s->n) { if (k->laco) k->pos = 0; else { k->s = NULL; break; } }
            g = k->g * b;
            for (int e = 0; e < 2; e++) m[i * 2 + e] += s->pcm[k->pos * s->canais + (s->canais == 2 ? e : 0)] * g;
            k->pos++;
        }
    }
    for (uint32_t i = 0; i < frames; i++) {                             /* soma alta demais abaixa por um instante, em vez de estourar */
        float a = fabsf(m[i * 2]), b = fabsf(m[i * 2 + 1]), g;
        if (b > a) a = b;
        if (a > pico) pico = a;
        teto *= 0.9999f; if (a > teto) teto = a;
        g = teto > 32000 ? 32000 / teto : 1;
        for (int e = 0; e < 2; e++) est[i * 2 + e] = (int16_t)(m[i * 2 + e] * g);
    }
}
static void soma(int16_t *est, uint32_t frames) {                       /* saída do console: 44100 Hz, estéreo */
    for (uint32_t i = 0; i < frames; i += BLOCO) mistura(est + i * 2, frames - i < BLOCO ? frames - i : BLOCO);
    if (fita && fita_n < fita_max) {
        uint32_t n = fita_max - fita_n < frames ? fita_max - fita_n : frames;
        memcpy(fita + fita_n * 2, est, n * 4); fita_n += n;
    }
}
static void solta_fita(void) {                                          /* cheia: vira som.wav na pasta do pacote */
    FILE *f; uint32_t n = fita_max * 4, c[11] = { 0x46464952, n + 36, 0x45564157, 0x20746D66, 16, 2u << 16 | 1, 44100, 176400, 16u << 16 | 4, 0x61746164, n };
    if (!fita || fita_n < fita_max) return;
    if ((f = fds_abre("som.wav", "wb"))) { fwrite(c, 4, 11, f); fwrite(fita, 4, fita_max, f); fclose(f); fds_evento("gravado", "\"segundos\":%u", (unsigned)(fita_max / 44100)); }
    free(fita); fita = NULL;
}

/* ---- pedidos do jogo ---- */
static int ult;                                                         /* último efeito pedido */
#define NDIA 32
static struct { uint16_t id; uint32_t q; uint8_t faz; } dia[NDIA]; static uint32_t ndia;

static int grupo_de(int id) {
    if (id < 0x500) return MUSICA;
    if (id < 0x800) return id == 0x501 || id == 0x510 || (id >= 0x51A && id <= 0x523) ? TORCIDA : EFEITOS;
    return id > 0x13B8 && id < 0x17A1 ? TORCIDA : NARRACAO;
}
static Troca *regra(int id) { for (int i = 0; i < ntro; i++) if (id >= tro[i].de && id <= tro[i].ate) return &tro[i]; return NULL; }
static void original(CPUState *cpu, int id) { psx_mod_call_guest(cpu, SOM, cpu->gpr[31], (uint32_t)id, 0, 0, 0); }

static int pede(CPUState *cpu) {
    int id = (int)(cpu->gpr[4] & 0xFFFF); Troca *t; int faz = 0;
    if (!fds_ligado) return 0;
    if (id >= 0x200 && id < 0x300) {
        int f = -1; for (int i = 0; i < nfai; i++) if (fai[i].id == id && fai[i].n) f = i;
        if (f >= 0) {
            dia[ndia % NDIA].id = (uint16_t)id; dia[ndia % NDIA].q = fds_quadro(); dia[ndia++ % NDIA].faz = 2;
            if (fmus == f) return 1;                                    /* o jogo também não recomeça a faixa que já toca */
            if (r16(MUSICA_JOGO)) original(cpu, 10);
            para_musica(300); toca_musica(f);
            return 1;
        }
        para_musica(300);
    } else if (id < 0x500) {
        static const int fade[] = { 97, 48, 32, 12 };                   /* 6 a 9: quadros até sumir */
        if (id >= 6 && id <= 9) para_musica(fade[id - 6] * 1000 / 60);
        else if (id == 10 || id == 0xE || id == 0xF) para_musica(200);
        else if (id >= 0x100) para_musica(300);
    }
    t = regra(id);
    if (id >= 0x500) {
        if (t) faz = t->faz;
        dia[ndia % NDIA].id = (uint16_t)id; dia[ndia % NDIA].q = fds_quadro(); dia[ndia++ % NDIA].faz = (uint8_t)faz;
        if (faz >= 2 && t->n) toca(sorteia(t->som, t->n, &t->ultimo), t->grupo, t->vol, 0, 0);
        if (id == 0x515) fds_evento("trave", NULL);
        if (id == 0x51C) fds_evento("quase", NULL);
        if (faz == 1 || faz == 2) return 1;
        if (id < 0x800) ult = id;
    }
    return 0;
}
static int limita(int v, int m) { return v < 0 ? 0 : v > m ? m : v; }
/* Uma voz do banco pode ficar presa num laço (o murmúrio da torcida toca o jogo inteiro) e o jogo só escolhe o volume ao ligar.
   Por isso cada voz guarda o grupo e o volume cheio dela, e muda junto quando o volume do grupo muda. */
#define EFEITO_TAB 0x80055E3Cu                                          /* 8 bytes por pedido desde 0x500: programa, nota, esquerda, direita... */
#define VOZ_SPU    0x80075358u                                          /* cópia dos registradores do SPU, 16 bytes por voz */
#define VOZ_SUJA   0x80063040u
static struct { uint8_t viva, g; int16_t p; uint16_t e, d, we, wd; } voz_de[24];
static int voz_g = -1, voz_p = 100;                                     /* grupo e volume da troca do pedido que está ligando vozes */
static void ajusta_voz(int v, int liga) {
    int n = fds_pct(vol[voz_de[v].g], voz_de[v].p); uint32_t a = VOZ_SPU + 16u * (uint32_t)v;
    if (!liga && (r16(a) != voz_de[v].we || r16(a + 2) != voz_de[v].wd)) { voz_de[v].viva = 0; return; } /* outro som ocupou a voz */
    int e = limita(voz_de[v].e * n / 100, 0x3FFF), d = limita(voz_de[v].d * n / 100, 0x3FFF);
    if (e == voz_de[v].we && d == voz_de[v].wd) return;
    voz_de[v].we = (uint16_t)e; voz_de[v].wd = (uint16_t)d; w16(a, e); w16(a + 2, d); w8(VOZ_SUJA + (uint32_t)v, r8(VOZ_SUJA + (uint32_t)v) | 3);
}
static void ajusta_vozes(void) { for (int v = 0; v < 24; v++) if (voz_de[v].viva) ajusta_voz(v, 0); }
static int voz(CPUState *cpu) {                                         /* liga uma voz do banco: (programa, nota, esquerda, direita) */
    int id = ult, a = (int)(cpu->gpr[4] & 0xFFFF), b = (int)(cpu->gpr[5] & 0xFFFF); Troca *t;
    if (!fds_ligado) return 0;
#define E_ESTE(i) (r16(EFEITO_TAB + 8u * (uint32_t)((i) - 0x500)) == a && r16(EFEITO_TAB + 8u * (uint32_t)((i) - 0x500) + 2) == b)
    if (id < 0x500 || id > 0x526 || !E_ESTE(id)) for (id = 0x500; id < 0x526 && !E_ESTE(id); id++) {}   /* ao voltar da pausa o jogo religa sem pedir */
    t = regra(id); voz_p = t && !t->n ? t->vol : 100;
    if (!fds_fifa() && fds_pct(vol[grupo_de(id)], voz_p) == 100) return 0;   /* sem o menu de som e com tudo cheio, o caminho é o do jogo */
    voz_g = grupo_de(id);
    func_override_call_original(cpu);
    voz_g = -1;
    return 1;
}
static int voz_liga(CPUState *cpu) {                                    /* a biblioteca acabou de escolher a voz e o volume */
    int v; uint32_t a;
    if (!fds_ligado || (voz_g < 0 && !fds_fifa())) return 0;
    func_override_call_original(cpu);
    v = r16(0x800752F8u); if (v > 23) return 1;
    a = VOZ_SPU + 16u * (uint32_t)v; voz_de[v].viva = voz_g >= 0;
    if (voz_g < 0) return 1;                                            /* sequência: o volume é o da música */
    voz_de[v].g = (uint8_t)voz_g; voz_de[v].p = (int16_t)voz_p; voz_de[v].e = voz_de[v].we = (uint16_t)r16(a); voz_de[v].d = voz_de[v].wd = (uint16_t)r16(a + 2);
    ajusta_voz(v, 1);
    return 1;
}
static int faixa_cd(CPUState *cpu) {                                    /* volume da música: (entrada, esquerda, direita) */
    if (vol[MUSICA] == 100) return 0;
    cpu->gpr[5] = (uint32_t)limita((int16_t)cpu->gpr[5] * vol[MUSICA] / 100, 127); cpu->gpr[6] = (uint32_t)limita((int16_t)cpu->gpr[6] * vol[MUSICA] / 100, 127);
    func_override_call_original(cpu);
    return 1;
}
static int atributo(CPUState *cpu) {                                    /* vozes 22 (torcida) e 23 (narração) */
    uint32_t a = cpu->gpr[4]; uint32_t m = psx_mod_read_word(a), q = psx_mod_read_word(a + 4); int p, e, d;
    if ((m != 0x400000 && m != 0x800000) || (q && !(q & 3))) return 0;
    p = vol[m == 0x400000 ? TORCIDA : NARRACAO];
    if (p == 100) return 0;
    e = r16(a + 8); d = r16(a + 10);
    w16(a + 8, limita(e * p / 100, 0x3FFF)); w16(a + 10, limita(d * p / 100, 0x3FFF));
    func_override_call_original(cpu);
    w16(a + 8, e); w16(a + 10, d);
    return 1;
}

/* ---- acontecimentos ---- os mesmos do diário: gol, chute, falta, drible... */
static int campo(const char *f, const char *c) { char b[32]; const char *p; snprintf(b, sizeof b, "\"%s\":", c); p = f ? strstr(f, b) : NULL; return p ? atoi(p + strlen(b)) : -1; }
static int campo_e(const char *f, const char *v) { char b[80]; snprintf(b, sizeof b, ":\"%s\"", v); return f && strstr(f, b) != NULL; }
static void dispara(Quando *q) {
    if (q->livre > fds_quadro() || (q->chance < 100 && fds_sorte(100) >= q->chance)) return;
    q->livre = fds_quadro() + (uint32_t)q->espera * 60 / 1000;
    toca(sorteia(q->som, q->n, &q->ultimo), q->grupo, q->vol, 0, q->atraso);
}
void fds_audio_ouve(const char *tipo, const char *campos) {
    int lado = -1, time = -1, jog, cam_ = -1;
    if (!nqua || (!strcmp(tipo, "tela") && campo(campos, "aberta") == 0)) return;
    if (!strcmp(tipo, "falta") && campo(campos, "cartao") > 0) fds_audio_ouve("cartao", campos);
    jog = campo(campos, "jogador"); lado = campo(campos, "lado");
    if (jog > 0 && jog < 23 && fds_partida()) { uint32_t p = fds_jog(jog); lado = r8(p + J_TIME); cam_ = r8(p + J_VAGA); }
    if (lado >= 0 && lado < 2) time = r8(TIMES + lado);
    for (int i = 0; i < nqua; i++) {
        Quando *q = &qua[i];
        if (strcmp(q->ev, tipo)) continue;
        if (*q->nome && !campo_e(campos, q->nome)) continue;
        if (q->lado >= 0 && q->lado != lado) continue;
        if (q->time >= 0 && q->time != time) continue;
        if (q->jogador >= 0 && q->jogador != cam_) continue;
        dispara(q);
    }
}
static void animacoes(void) {                                           /* som num quadro certo de uma animação */
    static uint32_t antes[23]; int tem = 0;
    for (int i = 0; i < nqua; i++) tem |= qua[i].anim >= 0;
    if (!tem || !fds_partida() || r8(FASE) != 6) return;
    for (int j = 1; j < 23; j++) {
        uint32_t p = fds_jog(j); int a = r16(p + J_ANIM), f = r8(p + J_QUADRO), a0 = (int)(antes[j] >> 8) - 1, f0 = (int)(antes[j] & 255);
        antes[j] = (uint32_t)(a + 1) << 8 | (uint32_t)f;
        if (!r8(p + 1) || (a == a0 && f == f0)) continue;
        for (int i = 0; i < nqua; i++) {
            Quando *q = &qua[i];
            if (q->anim != a || f < q->quadro || (a == a0 && f0 >= q->quadro && f >= f0) || (a != a0 && f > q->quadro + 4)) continue;
            if (q->lado >= 0 && q->lado != r8(p + J_TIME)) continue;
            dispara(q);
        }
    }
}

/* ---- torcida em camadas ---- cada uma sobe e desce conforme a partida */
enum { SEMPRE, ATAQUE, PERIGO, VENCENDO, PERDENDO, EMPATE, RETA_FINAL, BOLA_PARADA, NQC };
static const char *const nome_qc[NQC] = { "sempre", "ataque", "perigo", "vencendo", "perdendo", "empate", "reta_final", "bola_parada" };
static float quanto(const Camada *c) {
    int x = r16(JOG + J_X), d = r8(GOLS) - r8(GOLS + 1), tot = (r8(TEMPO) > 1 ? 3000 : 9000) * (r8(DURACAO) + 1), lado = c->lado;
    float a = 0;
    switch (c->quando) {
    case ATAQUE: case PERIGO: {                                         /* o lado 0 ataca sempre para x positivo */
        float i = c->quando == ATAQUE ? 0.15f : 0.6f, f = c->quando == ATAQUE ? 0.75f : 0.85f;
        if (r8(SUBFASE) > 1 && r8(SUBFASE) != 4 && r8(SUBFASE) != 6) return 0;
        if (lado != 1) a = (x / (float)META - i) / (f - i);
        if (lado != 0) { float b = (-x / (float)META - i) / (f - i); if (b > a) a = b; }
        return a < 0 ? 0 : a > 1 ? 1 : a; }
    case VENCENDO: return (lado == 1 ? d < 0 : lado == 0 ? d > 0 : d != 0) ? 1.f : 0;
    case PERDENDO: return (lado == 1 ? d > 0 : lado == 0 ? d < 0 : d != 0) ? 1.f : 0;
    case EMPATE: return d ? 0 : 1.f;
    case RETA_FINAL: return (r8(TEMPO) & 1) && r32(RELOGIO) * 9 < tot * 2 ? 1.f : 0;
    case BOLA_PARADA: return r8(SUBFASE) != 1 ? 1.f : 0;
    default: return 1.f;
    }
}
static void camadas(void) {
    int p = fds_partida() && r8(FASE) == 6 && r8(SUBFASE) != 10;
    for (int i = 0; i < ncam; i++) {
        Camada *c = &cam[i]; Canal *k = c->canal >= 0 ? &can[c->canal] : NULL; float a = p ? quanto(c) * c->vol / 100.f * som[c->som].vol : 0;
        c->nivel = a;
        if (k && (k->s != &som[c->som] || !k->laco)) { c->canal = -1; k = NULL; }
        if (!k) { if (a <= 0) continue; c->canal = toca(c->som, TORCIDA, 0, 1, 0); if (c->canal < 0) continue; k = &can[c->canal]; k->pos = (uint32_t)fds_sorte((int)k->s->n); }
        if (k->alvo != a) { int ms = a > k->g ? c->entra : c->sai; k->alvo = a; k->passo = ms ? c->vol / 100.f * som[c->som].vol / (ms * 44.1f) : 1e9f; }
        if (!fds_partida() && k->g <= 0) { k->s = NULL; c->canal = -1; }
    }
}

/* ---- pacote ---- */
static int acha_nome(const char *v, const char *const *l, int n, int padrao) { for (int i = 0; v && i < n; i++) if (!strcmp(v, l[i])) return i; return padrao; }
static int lista_sons(const FdsSec *s, int *o) {
    int v[MLIS], n = fds_lista(fds_txt(s, "sons", ""), v, MLIS), k = 0;
    for (int i = 0; i < n; i++) if (v[i] >= 0 && v[i] < nsom && som[v[i]].mem) o[k++] = v[i];
    return k;
}
static int prende(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int revisa, minha;                                              /* pacote novo: a música que toca pode ter mudado; minha = a que tocava no lugar da do jogo */
static int refaz;                                                       /* repassa ao jogo os volumes que ele só grava de vez em quando */
static void carrega(void) {
    static Som velho[MSOM]; int nv = nsom; const FdsSec *s = fds_acha("audio", 0); int antes[NG];
    memcpy(antes, vol, sizeof vol);
    for (int i = 0; i < NG; i++) vol[i] = prende(fds_num(s, nome_grupo[i], 100), 0, 200);
    if (antes[TORCIDA] != vol[TORCIDA] || antes[NARRACAO] != vol[NARRACAO]) refaz = 1;
    memcpy(velho, som, sizeof som); memset(som, 0, sizeof som);
    for (int c = 0; c < NCAN; c++) if (can[c].s) can[c].marca |= 2;
    for (nsom = 0; nsom < MSOM && (s = fds_acha("som", nsom)); nsom++) {
        const char *a = fds_txt(s, "arquivo", ""); Som *d = &som[nsom]; int j;
        for (j = 0; j < nv; j++) if (velho[j].mem && !strcmp(velho[j].arq, a)) break;
        if (j < nv) {
            *d = velho[j]; memset(&velho[j], 0, sizeof velho[j]);
            for (int c = 0; c < NCAN; c++) if (can[c].marca & 2 && can[c].s == &som[j]) { can[c].s = d; can[c].marca &= ~2; }
        } else if (abre_wav(d, a)) { d->arq = malloc(strlen(a) + 1); if (d->arq) strcpy(d->arq, a); else fecha_som(d); }
        else fds_erro("som %s: nao e WAV de 16 bits a 44100 Hz", a);
        d->vol = prende(fds_num(s, "volume", 100), 0, 200) / 100.f;
    }
    for (int j = 0; j < nv; j++) fecha_som(&velho[j]);
    /* quem perdeu o arquivo some; camadas e músicas recomeçam pelas regras novas */
    for (int c = 0; c < NCAN; c++) if (can[c].marca & 2) can[c].s = NULL;
    if (fmus >= 0) { minha = fai[fmus].id; para_musica(300); }
    revisa = 1;
    for (int c = 0; c < NCAN; c++) if (can[c].s && can[c].laco && !can[c].faixa) { vai(&can[c], 0, 300); can[c].marca = 1; }

    for (ntro = 0; ntro < MTRO && (s = fds_acha("troca", ntro)); ntro++) {
        static const char *const f[] = { "toca", "cala", "troca", "soma" }; Troca *t = &tro[ntro];
        memset(t, 0, sizeof *t); t->de = fds_num(s, "de", 0); t->ate = fds_num(s, "ate", t->de); t->faz = acha_nome(fds_txt(s, "faz", "toca"), f, 4, 0);
        t->vol = prende(fds_num(s, "volume", 100), 0, 200); t->n = lista_sons(s, t->som); t->grupo = grupo_de(t->de); t->ultimo = -1;
        if (t->faz >= 2 && !t->n) t->faz = 0;
    }
    ajusta_vozes();
    for (nfai = 0; nfai < MFAI && (s = fds_acha("musica", nfai)); nfai++) {
        Faixa *f = &fai[nfai]; memset(f, 0, sizeof *f); f->id = fds_num(s, "id", 0); f->n = lista_sons(s, f->som); f->vez = -1;
        f->sorteia = !strcmp(fds_txt(s, "ordem", "fila"), "sorteio"); f->repete = fds_num(s, "repete", 1);
    }
    for (nqua = 0; nqua < MQUA && (s = fds_acha("quando", nqua)); nqua++) {
        Quando *q = &qua[nqua]; memset(q, 0, sizeof *q);
        q->ev = fds_txt(s, "evento", ""); q->nome = fds_txt(s, "nome", ""); q->lado = fds_num(s, "lado", -1); q->time = fds_num(s, "time", -1);
        q->jogador = fds_num(s, "vaga", -1); q->anim = strcmp(q->ev, "animacao") ? -1 : fds_num(s, "animacao", -1); q->quadro = fds_num(s, "quadro", 0);
        q->n = lista_sons(s, q->som); q->grupo = acha_nome(fds_txt(s, "grupo", "efeitos"), nome_grupo, NG, EFEITOS); q->vol = prende(fds_num(s, "volume", 100), 0, 200);
        q->atraso = prende(fds_num(s, "atraso", 0), 0, 30000); q->chance = prende(fds_num(s, "chance", 100), 0, 100); q->espera = prende(fds_num(s, "espera", 0), 0, 600000); q->ultimo = -1;
        if (!q->n) { q->ev = "-"; q->anim = -1; }
    }
    ncam = 0;
    for (int i = 0; ncam < MCAM && (s = fds_acha("torcida", i)); i++) {
        Camada *c = &cam[ncam]; memset(c, 0, sizeof *c); c->som = fds_num(s, "som", -1); c->canal = -1;
        if (c->som < 0 || c->som >= nsom || !som[c->som].mem) continue;
        c->quando = acha_nome(fds_txt(s, "quando", "sempre"), nome_qc, NQC, SEMPRE); c->lado = fds_num(s, "lado", -1);
        c->vol = prende(fds_num(s, "volume", 100), 0, 200); c->entra = prende(fds_num(s, "entra", 800), 0, 20000); c->sai = prende(fds_num(s, "sai", 2500), 0, 20000);
        ncam++;
    }
}

static int pede_som;                                                    /* "toca": som do jogo pedido pelo Studio */
void fds_audio_no_jogo(CPUState *cpu) {
    if (refaz && fds_ligado) { refaz = 0; if (r8(0x80061C7Cu) == 2) { psx_mod_call_guest(cpu, 0x80035168u, cpu->gpr[31], (uint32_t)(r16(OP_EFEITO) & 15), 0, 0, 0); psx_mod_call_guest(cpu, 0x8003542Cu, cpu->gpr[31], (uint32_t)(r16(OP_NARRA) & 15), 0, 0, 0); } }
    if (revisa) {
        int id = minha ? minha : (uint16_t)r16(MUSICA_JOGO); revisa = minha = 0;
        if (id >= 0x200 && id < 0x300 && r8(0x80061C7Cu) == 2) {
            int f = -1; for (int i = 0; i < nfai; i++) if (fai[i].id == id && fai[i].n) f = i;
            if (f >= 0) { if (r16(MUSICA_JOGO)) original(cpu, 10); toca_musica(f); }
            else if (!r16(MUSICA_JOGO)) original(cpu, id);
        }
    }
    if (pede_som) { int id = pede_som; pede_som = 0; original(cpu, id); }
}

static float tab(int i) { return prende(r16(VOL_TAB + 2u * (uint32_t)(i & 15)), 0, 127) / 127.f; }
static void quadro(void) {
    ganho[EFEITOS] = ganho[TORCIDA] = ganho[INTERFACE] = tab(r16(OP_EFEITO)); ganho[NARRACAO] = tab(r16(OP_NARRA)); ganho[MUSICA] = prende(r16(OP_MUSICA), 0, 127) / 127.f;
    parado = fds_partida() && r8(FASE) == 6 && r8(PARADA);
    if (fmus >= 0) {                                                    /* acabou a faixa: a próxima da lista, se a do jogo repete */
        int viva = 0; for (int c = 0; c < NCAN; c++) viva |= can[c].s && can[c].faixa == faixa_n;
        if (!viva) { if (fai[fmus].repete) toca_musica(fmus); else fmus = -1; }
    }
    animacoes(); camadas(); solta_fita();
}
static void zera(void) { memset(can, 0, sizeof can); fmus = -1; ndia = 0; for (int i = 0; i < ncam; i++) cam[i].canal = -1; }

/* volume de um grupo pelo nome; v < 0 só pergunta. -1 = não existe */
int fds_audio_volume(const char *grupo, int v) {
    for (int i = 0; i < NG; i++) if (!strcmp(grupo, nome_grupo[i])) {
        if (v >= 0 && vol[i] != prende(v, 0, 200)) { vol[i] = prende(v, 0, 200); if (i == TORCIDA || i == NARRACAO) refaz = 1; ajusta_vozes(); }
        return vol[i];
    }
    return -1;
}
static int comando(const char *a, char *r, int cap) {
    int n, v = 0;
    if (!strcmp(a, "audio")) {
        for (int c = 0; c < NCAN; c++) v += can[c].s != NULL;
        n = snprintf(r, cap, "{\"sons\":%d,\"trocas\":%d,\"musicas\":%d,\"quando\":%d,\"camadas\":%d,\"tocando\":%d,\"tocados\":%u,\"musica\":%d,\"faixa_do_jogo\":%d,\"pico\":%d,\"ganho\":[%.2f,%.2f,%.2f,%.2f],\"niveis\":[",
            nsom, ntro, nfai, nqua, ncam, v, (unsigned)tocados, fmus >= 0 ? fai[fmus].id : 0, (uint16_t)r16(MUSICA_JOGO), (int)pico, ganho[0], ganho[1], ganho[2], ganho[3]);
        pico = 0;
        for (int i = 0; i < ncam; i++) n += snprintf(r + n, cap - n, "%s%.2f", i ? "," : "", cam[i].canal >= 0 ? can[cam[i].canal].g : 0);
        return n + snprintf(r + n, cap - n, "]}");
    }
    if (!strcmp(a, "pedidos")) {                                        /* últimos sons que o jogo pediu */
        n = snprintf(r, cap, "{\"n\":%u,\"ids\":[", (unsigned)ndia);
        for (uint32_t i = ndia > NDIA ? ndia - NDIA : 0, p = 0; i < ndia; i++, p = 1) n += snprintf(r + n, cap - n, "%s[%d,%u,%d]", p ? "," : "", dia[i % NDIA].id, (unsigned)dia[i % NDIA].q, dia[i % NDIA].faz);
        return n + snprintf(r + n, cap - n, "]}");
    }
    if (!strncmp(a, "toca ", 5)) { pede_som = (int)strtol(a + 5, NULL, 0) & 0xFFFF; return snprintf(r, cap, "{\"toca\":%d}", pede_som); }
    if (!strncmp(a, "grava ", 6)) {
        v = prende(atoi(a + 6), 1, 60);
        if (!fita && (fita = malloc((size_t)v * 176400))) { fita_n = 0; fita_max = (uint32_t)v * 44100; return snprintf(r, cap, "{\"grava\":%d}", v); }
        return snprintf(r, cap, "{\"erro\":\"ja esta gravando\"}");
    }
    if (!strncmp(a, "som ", 4)) { v = atoi(a + 4); return snprintf(r, cap, "{\"som\":%d,\"canal\":%d}", v, toca(v, INTERFACE, 100, 0, 0)); }
    return 0;
}

const FdsModulo fds_audio = { "audio", carrega, quadro, zera, comando };

PSX_MOD_CONSTRUCTOR(registra_fds_audio) {
    for (int i = 0; i < NG; i++) vol[i] = 100;
    psx_mod_register_pcm_plugin(FDS, soma);
    FDS_TROCA("som", 0x80037000u, pede, 0x27BDFFE8u, 0x9383018Cu, 0x24020002u, 0x14620016u);
    FDS_TROCA("voz", 0x80048334u, voz, 0x27BDFFE0u, 0x00801021u, 0x00A01821u, 0x00034202u);
    FDS_TROCA("voz_liga", 0x8004AF54u, voz_liga, 0x3C028006u, 0x8C425C80u, 0x3C088007u, 0x250852F8u);
    FDS_TROCA("musica", 0x80048094u, faixa_cd, 0x27BDFFC0u, 0xAFBF0038u, 0x00A03821u, 0x00804821u);
    FDS_TROCA("voz_cd", 0x8004ED64u, atributo, 0x27BDFFC8u, 0xAFB00018u, 0x00808021u, 0xAFB40028u);
}
