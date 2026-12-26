/* Estádios: cenário próprio do projeto no lugar do estádio do jogo.
 *
 * O jogo continua carregando um estádio dele (a base: traves, redes, placas da beira do campo e linhas). O resto
 * dele fica escondido e o do projeto entra na mesma lista de desenho, montado pela mesma função do jogo que
 * desenha quadriláteros com textura e cor (0x80015AB8), com a câmera da partida. Os pontos, os pacotes e as
 * listas de profundidade ficam na memória própria, longe do buffer apertado do jogo.
 *
 * estadio_N.bin (palavras de 32 bits, ver docs/runtime/estadios.md):
 *   "FDSE", 1, pedaços, pontos, faces, remendos, linhas de paleta que mexem (bits), quadros por fase
 *   pedaço: 1º ponto, pontos, 1ª face, faces, normal x | z << 16, distância, topo, marcas (1 = tem costas, 2 = campo, 4 = chão e horizonte; aproximação << 8)
 *   ponto: x, y, z, 0 (s16)    face: 11 palavras do jogo (GT4) + 4 cores da noite
 *   texturas: 2 páginas de 128 x 256 meias-palavras; paletas: 3 fases x 12 linhas x 256
 *   remendo: x | y << 16, larg | alt << 16, base (ou -1) e os pontos (em palavras de 32 bits)
 *   no fim, se a seção tem `placar`: os algarismos 0 a 9, de 16 x 24 pontos cada */
#include "fds.h"
#include "gpu.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { MAXE = 32, MAXP = 256, MAXV = 16384, MAXF = 4096, NOT = 1024, LISTA = 24, NFASE = 3 };
#define NOITE     0x80075561u           /* 0 dia, 1 noite */
#define CLIMA     0x80075562u
#define ESCURO    0x80075563u           /* luz de refletor: sombras e texturas da noite */
#define ESTADIO   0x80075560u
#define PACOTES   0x8007578Cu
#define DESENHA   0x80015AB8u
#define VAGAS     0x8007B670u           /* 27 peças do estádio, 16 bytes cada */
#define NO_CAMPO  0x8007DE80u
#define CEU       0x8006377Cu
#define FUNDO     0x800757B8u

typedef struct { char nome[60], arq[72]; int base, clubes[64], nclubes, comp[16], ncomp, troca[17], ntroca, todos, horario, clima, band[168], nband, ceu[2][6], fundo[2][3], placar[4], nplacar; } Est;
typedef struct { uint32_t v0, nv, f0, nf; int nx, nz, d, topo; uint32_t marca; int meio[3], raio; } Pedaco;
static Est E[MAXE + 1]; static int ne;       /* o último lugar guarda o que saiu do pacote com a partida aberta */
static int ativo = -1, base_, forca = -1, carregado = -1, montado, pedido;       /* pedido: refazer no próximo desenho */
static uint8_t *bin; static Pedaco P[MAXP]; static int np, nv, nf, nr; static uint32_t mexe, passo;
static const uint32_t *pf_, *pr_; static const uint8_t *pv_; static const uint16_t *ptex, *ppal, *pdig; static int gols[2];
static uint32_t arena, a_no, a_v, a_f, a_ot, a_pk; static int fase_, faces_, fora_;
static struct { uint32_t ceu[2], fundo; int tem; } velho;
#define TAM_PK (MAXF * 52u)

static uint32_t le(const uint32_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }

static void solta(void) { free(bin); bin = NULL; carregado = -1; np = nv = nf = nr = 0; }
static int abre(int e) {                /* deixa o arquivo do estádio e na memória do computador */
    uint32_t tam = 0, *p; size_t quer;
    if (carregado == e) return 1;
    solta(); bin = fds_le(E[e].arq, &tam); p = (uint32_t *)bin;
    if (!bin || tam < 32 || memcmp(bin, "FDSE", 4) || p[1] != 1) goto ruim;
    np = (int)p[2]; nv = (int)p[3]; nf = (int)p[4]; nr = (int)p[5]; mexe = p[6]; passo = p[7] ? p[7] : 10;
    if (np < 1 || np > MAXP || nv < 4 || nv > MAXV || nf < 1 || nf > MAXF || nr < 0 || nr > 64) goto ruim;
    quer = 32 + (size_t)np * 32 + (size_t)nv * 8 + (size_t)nf * 60 + 131072 + NFASE * 6144;
    if (tam < quer) goto ruim;
    p += 8;
    for (int i = 0; i < np; i++, p += 8) {
        P[i] = (Pedaco){ p[0], p[1], p[2], p[3], (int16_t)p[4], (int16_t)(p[4] >> 16), (int)p[5], (int)p[6], p[7], {0}, 0 };
        if (P[i].v0 + (uint64_t)P[i].nv > (uint32_t)nv || P[i].f0 + (uint64_t)P[i].nf > (uint32_t)nf) goto ruim;
        for (uint32_t k = 0; k < P[i].nf; k++) {
            const uint32_t *f = (const uint32_t *)(bin + 32 + (size_t)np * 32 + (size_t)nv * 8) + (P[i].f0 + k) * 15;
            if ((f[9] & 0xFFFF) >= P[i].nv || f[9] >> 16 >= P[i].nv || (f[10] & 0xFFFF) >= P[i].nv || f[10] >> 16 >= P[i].nv) goto ruim;
        }
    }
    pv_ = (const uint8_t *)p; pf_ = p + nv * 2; ptex = (const uint16_t *)(pf_ + nf * 15); ppal = ptex + 65536; pr_ = (const uint32_t *)(ppal + NFASE * 3072);
    for (int i = 0; i < nr; i++) {      /* confere os remendos até o fim do arquivo */
        size_t aqui = (size_t)((const uint8_t *)pr_ - bin); const uint32_t *r = pr_;
        for (int k = 0; k <= i; k++) {
            uint32_t x, y, w, h;
            if (aqui + 12 > tam) goto ruim;
            x = r[0] & 0xFFFF; y = r[0] >> 16; w = r[1] & 0xFFFF; h = r[1] >> 16; aqui += 12 + (w * h + 1) / 2 * 4;
            if (!w || !h || x + w > 1024 || y + h > 512 || (x < 512 && y < 480) || x < 256 || aqui > tam) goto ruim;
            r += 3 + (w * h + 1) / 2;
        }
    }
    {
        const uint32_t *r = pr_;
        for (int i = 0; i < nr; i++) r += 3 + ((r[1] & 0xFFFF) * (r[1] >> 16) + 1) / 2;
        pdig = E[e].nplacar == 4 && (size_t)((const uint8_t *)r - bin) + 3840 <= tam ? (const uint16_t *)r : NULL;
    }
    for (int i = 0; i < np; i++) {      /* esfera em volta de cada pedaço, para pular o que está fora da vista */
        int lo[3] = { 32767, 32767, 32767 }, hi[3] = { -32768, -32768, -32768 }; double t = 0;
        for (uint32_t k = 0; k < P[i].nv; k++) for (int j = 0; j < 3; j++) { int16_t v; memcpy(&v, pv_ + (P[i].v0 + k) * 8 + j * 2, 2); if (v < lo[j]) lo[j] = v; if (v > hi[j]) hi[j] = v; }
        for (int j = 0; j < 3; j++) { P[i].meio[j] = (lo[j] + hi[j]) / 2; t += (double)(hi[j] - lo[j]) * (hi[j] - lo[j]) / 4; }
        P[i].raio = (int)sqrt(t) + 64;
    }
    carregado = e; return 1;
ruim:
    fds_erro("%s: estadio invalido", E[e].arq); solta(); return 0;
}

/* ---- memória de vídeo ---- */
static void manda(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) {
    uint32_t n = w * h;
    gpu_write_gp0(0x01000000u); gpu_write_gp0(0xA0000000u); gpu_write_gp0(y << 16 | x); gpu_write_gp0(h << 16 | w);
    for (uint32_t i = 0; i + 1 < n; i += 2) gpu_write_gp0(p[i] | (uint32_t)p[i + 1] << 16);
    if (n & 1) gpu_write_gp0(p[n - 1]);
}
static void paletas(int f, uint32_t quais) { for (uint32_t l = 0; l < 12; l++) if (quais >> l & 1) manda(256, 481 + l, 256, 1, ppal + f * 3072 + l * 256); }
static void placar(void) {
    const int *c = E[ativo].placar;
    if (!pdig) return;
    for (int i = 0; i < 2; i++) { gols[i] = r8(GOLS + (uint32_t)i); manda((uint32_t)c[i * 2], (uint32_t)c[i * 2 + 1], 8, 24, pdig + (gols[i] % 10) * 192); }
}
static void texturas(void) {
    const uint32_t *r = pr_;
    for (uint32_t y = 0; y < 64; y++) manda(768, y, 96, 1, ptex + y * 128);     /* (864,0) 32 x 64 é da textura dos rostos (rostos.c) */
    manda(768, 64, 128, 192, ptex + 64 * 128); manda(896, 0, 128, 256, ptex + 32768); fase_ = 0; paletas(0, 0xFFF);
    for (int i = 0; i < nr; i++) {
        uint32_t w = r[1] & 0xFFFF, h = r[1] >> 16;
        if ((int)r[2] < 0 || (int)r[2] == r8(ESTADIO)) manda(r[0] & 0xFFFF, r[0] >> 16, w, h, (const uint16_t *)(r + 3));
        r += 3 + (w * h + 1) / 2;
    }
    placar();
}
/* o jogo mandou alguma coisa para o lugar das texturas do estádio (imagens.c avisa) */
void fds_estadio_textura(int x, int y, int w, int h) {
    if (ativo < 0 || !montado) return;
    if ((x + w > 768 && y < 256) || (x < 512 && x + w > 256 && y + h > 481 && y < 493)) pedido |= 2;
}

/* ---- escolha ---- */
static int tem_(const int *l, int n, int v) { for (int i = 0; i < n; i++) if (l[i] == v) return 1; return 0; }
static int orig_;                       /* o estádio que o jogo ia usar */
static int escolhe(int original) {
    int c = fds_carreira_competicao(), casa = r8(TIMES);
    if (!ne || r8(MODO) == 4 || original == 13 || original == 16) return -1;
    if (forca >= 0 && forca < ne) return forca;
    if (c >= 0) for (int i = 0; i < ne; i++) if (tem_(E[i].comp, E[i].ncomp, c)) return i;
    for (int i = 0; i < ne; i++) if (tem_(E[i].clubes, E[i].nclubes, casa)) return i;
    for (int i = 0; i < ne; i++) if (tem_(E[i].troca, E[i].ntroca, original)) return i;
    for (int i = 0; i < ne; i++) if (E[i].todos) return i;
    return -1;
}
const char *fds_nome_estadio(int original) { const int i = escolhe(original); return i >= 0 && E[i].nome[0] ? E[i].nome : NULL; }
static void devolve(void) {             /* céu e fundo que eram do jogo */
    if (!velho.tem) return;
    w32(CEU, velho.ceu[0]); w32(CEU + 4, velho.ceu[1]);
    for (int i = 0; i < 3; i++) w8(FUNDO + (uint32_t)i, (uint8_t)(velho.fundo >> 8 * i));
    velho.tem = 0;
}
/* o carregador do jogo vai ler um arquivo: 5 = texturas do estádio, 4 = modelo dele */
void fds_estadio_carrega(CPUState *cpu, int comeca) {
    uint32_t id = cpu->gpr[4] & 0xFFFF, x = cpu->gpr[5];
    if (id == 5 && x < 34u * 170 && x % 170 == 0) {
        if (comeca) {
            int o = (int)(x / 340); orig_ = o; devolve(); montado = 0; pedido = 0; psx_mod_set_host_gpu_draw_range(1, 0, 0);
            ativo = escolhe(o);
            if (ativo >= 0 && !abre(ativo)) ativo = -1;
            if (ativo >= 0) {
                const Est *e = &E[ativo]; base_ = e->base;
                if (e->horario >= 0) { w8(NOITE, (uint8_t)e->horario); w8(ESCURO, (uint8_t)e->horario); }
                if (e->clima >= 0) w8(CLIMA, (uint8_t)e->clima);
                w8(ESTADIO, (uint8_t)base_);
            }
            if (ne) fds_evento("estadio", "\"original\":%d,\"usado\":%d,\"base\":%d,\"noite\":%d", o, ativo, ativo < 0 ? o : base_, r8(NOITE));
        }
        if (ativo >= 0) cpu->gpr[5] = ((uint32_t)base_ * 2 + (r8(ESCURO) != 0)) * 170;
    } else if (id == 4 && ativo >= 0 && x < 17u * 25 && x % 25 == 0) { cpu->gpr[5] = (uint32_t)base_ * 25; w8(ESTADIO, (uint8_t)base_); }
}

/* ---- montagem ---- */
static int memoria(void) {
    if (arena) return 1;
    arena = psx_mod_alloc_gpu_dma_memory(256 + MAXV * 8 + MAXF * 44 + 4 * NOT * 4 + 2 * TAM_PK, 256);
    if (!arena) { fds_erro("sem memoria para o estadio"); return 0; }
    a_no = arena; a_v = arena + 256; a_f = a_v + MAXV * 8; a_ot = a_f + MAXF * 44; a_pk = a_ot + 4 * NOT * 4;
    return 1;
}
static uint32_t chuva_(uint32_t c) { return ((c & 0xFF) * 13 / 16) | ((c >> 8 & 0xFF) * 13 / 16) << 8 | ((c >> 16 & 0xFF) * 14 / 16) << 16; }
static void grama(void) {
    if (!(P[0].marca & 2)) return;
    for (uint32_t s = 4; s < 6; s++) {
        uint32_t a = VAGAS + s * 16;
        w32(a, a_v + P[0].v0 * 8); w32(a + 4, a_f + P[0].f0 * 44); w32(a + 8, P[0].nf);
        w8(a + 12, (uint8_t)s); w8(a + 13, 0); w8(a + 14, (uint8_t)(s + 1)); w8(a + 15, s == 5 ? 0x80 : 0); w8(0x800649A0u + s, 0);
    }
}
static void monta(CPUState *cpu) {
    static uint32_t f[MAXF * 11]; const Est *e = &E[ativo]; const int n = r8(NOITE) == 1, molhado = e->clima == 1 || (e->clima < 0 && r8(CLIMA));
    if (!memoria()) { ativo = -1; return; }
    for (int i = 0; i < nf; i++) {
        const uint32_t *p = pf_ + i * 15; memcpy(f + i * 11, p, 44);
        for (int k = 0; k < 4; k++) { uint32_t c = n ? p[11 + k] : p[5 + k]; f[i * 11 + 5 + k] = molhado ? chuva_(c) : c; }
    }
    psx_mod_write_gpu_draw_memory(a_v, pv_, (uint32_t)nv * 8); psx_mod_write_gpu_draw_memory(a_f, f, (uint32_t)nf * 44);
    texturas();
    if (!velho.tem) {
        velho.ceu[0] = (uint32_t)r32(CEU); velho.ceu[1] = (uint32_t)r32(CEU + 4); velho.fundo = r8(FUNDO) | (uint32_t)r8(FUNDO + 1) << 8 | (uint32_t)r8(FUNDO + 2) << 16;
        velho.tem = 1;
    }
    for (uint32_t i = 0; i < 3; i++) { w8(CEU + i, (uint8_t)e->ceu[n][i]); w8(CEU + 4 + i, (uint8_t)e->ceu[n][3 + i]); w8(FUNDO + i, (uint8_t)e->fundo[n][i]); }
    psx_mod_call_guest(cpu, 0x8001D758u, cpu->gpr[31], 0, 0, 0, 0);
    montado = 1; pedido = 0; grama();
    psx_mod_set_host_gpu_draw_range(1, a_ot, 4 * NOT * 4 + 2 * TAM_PK);
}
static int prepara(CPUState *cpu) {     /* o jogo montou as peças do estádio dele */
    if (ativo < 0) return 0;
    func_override_call_original(cpu); monta(cpu); return 1;
}
static int vista_grama(CPUState *cpu) { (void)cpu; if (ativo < 0 || !montado || !(P[0].marca & 2)) return 0; grama(); return 1; }

/* ---- desenho ---- */
static void liga(uint32_t ot, uint32_t alvo) {      /* põe a lista ot inteira na frente do que já está em alvo */
    uint32_t v = (uint32_t)r32(alvo), n = v & 0xFFFFFF;
    psx_mod_write_gpu_draw_memory(ot, &n, 4); w32(alvo, (v & 0xFF000000u) | ((ot + (NOT - 1) * 4) & 0xFFFFFF));
}
static int fora_da_vista(const Pedaco *p) {        /* com folga: tela larga e o recorte do próprio jogo ficam por dentro */
    double v[3], lente = r32(0x800757F4u), r = p->raio * 1.3;
    for (uint32_t l = 0; l < 3; l++) {
        v[l] = r32(0x1F8000E4u + l * 4);
        for (uint32_t c = 0; c < 3; c++) v[l] += (double)r16(0x1F8000D0u + l * 6 + c * 2) * p->meio[c] / 4096;
    }
    if (v[2] + r < 0) return 1;
    return (fabs(v[0]) - r) * lente > 420 * (v[2] + r) || (fabs(v[1]) - r) * lente > 340 * (v[2] + r);
}
static int desenha(CPUState *cpu) {
    static const uint8_t some[] = { 2, 3, 6, 7, 8, 9, 10, 11, 12, 13, 19, 20, 21, 22, 23, 25 };
    static uint32_t limpa[NOT]; uint8_t antes[27]; uint32_t ab, pk, sp = cpu->gpr[29], ra = cpu->gpr[31], ot[2], est[3], real, comum; int32_t olho[3]; int kind, tem[2] = { 0, 0 };
    if (ativo < 0) return 0;
    if (!montado || pedido & 1) { if (!abre(ativo)) { ativo = -1; return 0; } monta(cpu); if (ativo < 0) return 0; }
    if (pedido & 2) { pedido = 0; texturas(); }
    ab = r8(0x1F8000ABu) & 1; kind = r8(0x8007B834u); comum = (uint32_t)r32(0x1F8000A0u);
    for (int i = 0; i < 3; i++) olho[i] = r32(0x1F800000u + 4u * (uint32_t)i);
    for (uint32_t o = 0; o < 2; o++) {
        ot[o] = a_ot + (ab * 2 + o) * NOT * 4; limpa[0] = 0xFFFFFF;
        for (uint32_t i = 1; i < NOT; i++) limpa[i] = (ot[o] + (i - 1) * 4) & 0xFFFFFF;
        psx_mod_write_gpu_draw_memory(ot[o], limpa, sizeof limpa);
        est[o] = a_no + 0x60 + o * 0x14; w32(est[o] + 4, ot[o]);
    }
    /* chão e horizonte: atrás de tudo, na última casa da lista */
    est[2] = est[1] + 0x14; w32(est[2] + 4, ot[0] + (NOT - 1) * 4); w32(est[2] + 8, 0);
    /* o nó do campo, com a mesma câmera e sem o giro de cada metade: os pontos já estão na medida do campo */
    for (uint32_t i = 0; i < 0x4C; i += 4) w32(a_no + i, r32(NO_CAMPO + i));
    w32(a_no, 0); w32(a_no + 4, 4096); w32(a_no + 8, 0); w32(a_no + 12, 4096); w32(a_no + 16, 0); w32(a_no + 20, 4096);
    psx_mod_call_guest_uncharged(cpu, 0x80040DCCu, ra, a_no, 0x1F8000D0u, 0, 0, 0, NULL);
    psx_mod_call_guest_uncharged(cpu, 0x8003CD5Cu, ra, 0x1F8000D0u, 0, 0, 0, 0, NULL);
    psx_mod_call_guest_uncharged(cpu, 0x8003CD8Cu, ra, 0x1F8000D0u, 0, 0, 0, 0, NULL);
    pk = a_pk + ab * TAM_PK; real = pk; cpu->gpr[29] = sp - 0x40; fora_ = 0;
    for (int i = 0; i < np; i++) {
        const Pedaco *p = &P[i]; int o = 0; uint32_t s = cpu->gpr[29];
        if (p->marca & 2 || !p->nf || fora_da_vista(p)) continue;
        if (p->marca & 1 && ((int64_t)p->nx * olho[0] + (int64_t)p->nz * olho[2]) / 4096 > p->d) {
            if (kind == 1 || olho[1] > p->topo || fds_camera_de_fora()) { fora_++; continue; }
            o = 1;
        }
        if (p->marca & 4) o = 2; else w32(est[o] + 8, (int8_t)(p->marca >> 8) * 64);
        w32(s + 0x10, o == 2 ? 0xE : 6); w32(s + 0x14, est[o]); w32(s + 0x18, 0); w32(s + 0x1C, LISTA); w8(0x800649A0u + LISTA, 0);
        pk = psx_mod_call_guest_uncharged(cpu, DESENHA, ra, a_f + p->f0 * 44, a_v + p->v0 * 8, pk, p->nf, 0, NULL); tem[o & 1] = 1;
    }
    cpu->gpr[29] = sp; faces_ = (int)((pk - real) / 52);
    if (tem[0]) liga(ot[0], (uint32_t)r32(0x8006F320u + ab * 0x14 + 4));
    if (tem[1]) liga(ot[1], (uint32_t)r32(comum + 4) + 8);
    for (uint32_t i = 0; i < 27; i++) antes[i] = r8(VAGAS + i * 16 + 13);
    for (size_t i = 0; i < sizeof some; i++) w8(VAGAS + some[i] * 16u + 13, 1);
    func_override_call_original(cpu);
    for (uint32_t i = 0; i < 27; i++) w8(VAGAS + i * 16 + 13, antes[i]);
    for (uint32_t i = 0; i < 3; i++) w8(0x80061DD4u + i, 1);       /* bandeirões presos ao estádio original */
    return 1;
}

/* bandeiras da torcida (x, y, z, número): vão para as arquibancadas do projeto; sem arquibancada, não aparecem */
static int bandeira(CPUState *cpu) {
    uint32_t i = cpu->gpr[7] & 0xFF; const Est *e; int k;
    if (ativo < 0 || i > 27) return 0;
    e = &E[ativo]; k = i < 18 ? (r16(cpu->gpr[4]) > 0 ? 18 : 0) + (int)i : 36 + (r16(cpu->gpr[6]) > 0 ? 10 : 0) + (int)i - 18;
    if (e->nband != 168 || e->band[k * 3] == 32767) return 1;
    for (int j = 0; j < 3; j++) w16(cpu->gpr[4 + j], (uint16_t)e->band[k * 3 + j]);
    return 0;
}

static void quadro_(void) {             /* a torcida mexe trocando de paleta */
    uint32_t p = passo;
    if (ativo >= 0 && montado && bin && pdig && fds_partida() && (gols[0] != r8(GOLS) || gols[1] != r8(GOLS + 1))) placar();
    if (ativo < 0 || !montado || !mexe || !bin || !fds_partida() || r8(PARADA)) return;
    if (r8(SUBFASE) == 7) p = p / 2 ? p / 2 : 1;
    if (fds_quadro() % p == 0) { fase_ = (fase_ + 1) % NFASE; paletas(fase_, mexe); }
}

/* ---- pacote ---- */
static void cores(const FdsSec *s, const char *k, int *o, int n) { int v[6]; if (fds_lista(fds_txt(s, k, ""), v, n) == n) memcpy(o, v, sizeof(int) * (size_t)n); }
static void carrega(void) {
    const FdsSec *s; const int jogando = ativo >= 0 && bin; const Est era = E[ativo < 0 ? 0 : ativo];
    ne = 0;
    for (int i = 0; ne < MAXE && (s = fds_acha("estadio", i)); i++) {
        Est *e = &E[ne++]; memset(e, 0, sizeof *e);
        snprintf(e->nome, sizeof e->nome, "%s", fds_txt(s, "nome", "")); snprintf(e->arq, sizeof e->arq, "%s", fds_txt(s, "arquivo", ""));
        e->base = fds_num(s, "base", 14); if (e->base < 0 || e->base > 16) e->base = 14;
        e->nclubes = fds_lista(fds_txt(s, "clubes", ""), e->clubes, 64); e->ncomp = fds_lista(fds_txt(s, "competicoes", ""), e->comp, 16); e->ntroca = fds_lista(fds_txt(s, "troca", ""), e->troca, 17);
        e->todos = fds_num(s, "todos", 0); e->horario = fds_num(s, "noite", -1); e->clima = fds_num(s, "chuva", -1);
        e->nband = fds_lista(fds_txt(s, "bandeiras", ""), e->band, 168);
        e->nplacar = fds_lista(fds_txt(s, "placar", ""), e->placar, 4);
        for (int k = 0; k < 4 && e->nplacar == 4; k++) if (e->placar[k] < (k & 1 ? 0 : 768) || e->placar[k] > (k & 1 ? 232 : 1016)) e->nplacar = 0;
        cores(s, "ceu_dia", e->ceu[0], 6); cores(s, "ceu_noite", e->ceu[1], 6); cores(s, "fundo_dia", e->fundo[0], 3); cores(s, "fundo_noite", e->fundo[1], 3);
    }
    if (jogando) {                      /* com a bola rolando o estádio original não está mais na memória: na falta de outro, fica o que está */
        const int novo = escolhe(orig_);
        if (novo < 0) { E[MAXE] = era; ativo = carregado = MAXE; return; }
        solta(); ativo = novo;
        if (abre(novo)) { pedido |= 1; return; }
    }
    solta(); if (ativo >= 0) { ativo = -1; montado = 0; psx_mod_set_host_gpu_draw_range(1, 0, 0); }
}
static void zera(void) { ativo = -1; montado = pedido = 0; velho.tem = 0; arena = 0; }

static int comando(const char *a, char *r, int cap) {
    int v;
    if (strncmp(a, "estadio", 7) || (a[7] && a[7] != ' ')) return 0;
    if (sscanf(a + 7, " ver %d", &v) == 1) {
        if (v < -1 || v >= ne) return snprintf(r, (size_t)cap, "{\"erro\":\"esse estadio nao existe\"}");
        forca = v;
        if (v >= 0 && fds_partida() && r8(FASE) == 6 && r8(ESTADIO) != 13 && r8(ESTADIO) != 16 && abre(v)) { ativo = v; base_ = r8(ESTADIO); pedido |= 1; }
    }
    return snprintf(r, (size_t)cap, "{\"estadios\":%d,\"ativo\":%d,\"nome\":\"%s\",\"montado\":%d,\"base\":%d,\"noite\":%d,\"clima\":%d,\"faces\":%d,\"desenhadas\":%d,\"escondidos\":%d,\"camera\":[%d,%d,%d]}",
        ne, ativo, ativo >= 0 ? E[ativo].nome : "", montado, r8(ESTADIO), r8(NOITE), r8(CLIMA), nf, faces_, fora_, r32(0x1F800000u), r32(0x1F800004u), r32(0x1F800008u));
}

const FdsModulo fds_estadios = { "estadios", carrega, quadro_, zera, comando };

PSX_MOD_CONSTRUCTOR(registra_fds_estadios) {
    FDS_TROCA("estadio_prepara", 0x8001DA34u, prepara, 0x27BDFFE8u, 0xAFBF0014u, 0x0C007610u, 0xAFB00010u);
    FDS_TROCA("estadio_desenha", 0x80016074u, desenha, 0x3C028006u, 0x904249C4u, 0x27BDFFB8u, 0xAFB60038u);
    FDS_TROCA("estadio_bandeira", 0x80018840u, bandeira, 0x27BDFFC8u, 0xAFB5002Cu, 0x8FB50048u, 0xAFB00018u);
    FDS_TROCA("estadio_grama", 0x8001D938u, vista_grama, 0x3C028008u, 0x9042B6BEu, 0x27BDFFE8u, 0x1040001Eu);
}
