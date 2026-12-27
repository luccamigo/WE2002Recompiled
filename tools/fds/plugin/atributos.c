/* Notas de 1 a 99. A ficha do jogo guarda oito níveis por atributo; aqui a nota fica inteira e, com a bola rolando, o
 * nível escrito na ficha da partida alterna entre os dois vizinhos para a média ser a da nota. As que o jogo não tinha
 * entram na hora do lance (efeitos.c). Sem [atributos] no pacote nada é escrito. */
#include "fds.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* onde cada nota mora na ficha de 96 bits, para jogador de linha e para goleiro; 0 = só existe aqui.
 * "de": sem linha no pacote, ela vale a desta outra. */
static const struct { const char *nome; uint8_t linha, gol; int8_t de; } def[N_TOTAL] = {
    [N_VELOCIDADE] = { "velocidade", 55, 55, 0 }, [N_ACELERA] = { "aceleracao", 58, 58, 0 }, [N_AGILIDADE] = { "agilidade", 0, 0, N_ACELERA },
    [N_EQUILIBRIO] = { "equilibrio", 0, 0, N_FORCA }, [N_FORCA] = { "forca", 46, 46, 0 }, [N_IMPULSAO] = { "impulsao", 82, 82, 0 },
    [N_RESISTENCIA] = { "resistencia", 49, 49, 0 }, [N_RECUPERA] = { "recuperacao_esforco", 0, 0, N_RESISTENCIA },
    [N_MOBILIDADE] = { "mobilidade", 0, 0, N_ACELERA }, [N_DURABILIDADE] = { "durabilidade", 0, 0, N_RESISTENCIA },
    [N_DOMINIO] = { "dominio", 76, 76, 0 }, [N_CONDUCAO] = { "conducao", 52, 52, 0 }, [N_COND_VEL] = { "conducao_velocidade", 0, 0, N_CONDUCAO },
    [N_DRIBLE] = { "drible", 0, 0, N_CONDUCAO }, [N_FINTA_CORPO] = { "finta_corporal", 0, 0, N_CONDUCAO }, [N_SOB_CONTATO] = { "controle_contato", 0, 0, N_DOMINIO },
    [N_PROTECAO] = { "protecao", 0, 0, N_FORCA }, [N_PE_RUIM] = { "pe_nao_dominante", 0, 0, N_DOMINIO }, [N_AEREO] = { "controle_aereo", 0, 0, N_DOMINIO },
    [N_FINTAS] = { "fintas", 0, 0, N_CONDUCAO },
    [N_PASSE] = { "passe_curto", 73, 73, 0 }, [N_PASSE_LONGO] = { "passe_longo", 0, 0, N_PASSE }, [N_ENFIADA] = { "passe_profundidade", 0, 0, N_PASSE },
    [N_CRUZA] = { "cruzamento", 0, 0, N_PASSE }, [N_PASSE_1A] = { "passe_primeira", 0, 0, N_PASSE }, [N_DOSAGEM] = { "dosagem", 0, 0, N_PASSE },
    [N_EFEITO] = { "efeito", 85, 85, 0 },
    [N_FINALIZA] = { "finalizacao", 70, 70, 0 }, [N_CHUTE_LONGE] = { "chute_longe", 0, 0, N_FINALIZA }, [N_POTENCIA] = { "potencia", 67, 67, 0 },
    [N_FINALIZA_1A] = { "finalizacao_primeira", 0, 0, N_FINALIZA }, [N_VOLEIO] = { "voleio", 0, 0, N_FINALIZA }, [N_CABECEIO] = { "cabeceio", 79, 79, 0 },
    [N_FALTA] = { "faltas", 0, 0, N_EFEITO }, [N_PENALTI] = { "penaltis", 0, 0, N_FINALIZA },
    [N_DESARME] = { "desarme", 64, 0, N_ALCANCE }, [N_CARRINHO] = { "carrinho", 0, 0, N_DESARME }, [N_INTERCEPTA] = { "interceptacao", 0, 0, N_REACAO },
    [N_BLOQUEIO] = { "bloqueio", 0, 0, N_DESARME }, [N_MARCACAO] = { "marcacao", 0, 0, N_DESARME }, [N_CONTENCAO] = { "contencao", 0, 0, N_DESARME },
    [N_DESARME_AR] = { "desarme_aereo", 0, 0, N_CABECEIO }, [N_DISCIPLINA] = { "disciplina", 0, 0, N_DESARME },
    [N_POS_OF] = { "posicionamento_ofensivo", 61, 61, 0 }, [N_POS_DEF] = { "posicionamento_defensivo", 0, 0, N_DESARME },
    [N_MOVIMENTA] = { "movimentacao", 0, 0, N_POS_OF }, [N_VISAO] = { "visao", 0, 0, N_PASSE }, [N_ANTECIPA] = { "antecipacao", 0, 0, N_REACAO },
    [N_DECISAO] = { "decisao", 88, 88, 0 }, [N_COORDENA] = { "coordenacao", 0, 0, N_DECISAO }, [N_ADAPTA] = { "adaptacao", 0, 0, N_DECISAO },
    [N_REACAO] = { "reacao", 42, 0, N_REFLEXOS }, [N_COMPOSTURA] = { "compostura", 0, 0, N_DOMINIO }, [N_CONCENTRA] = { "concentracao", 0, 0, N_REACAO },
    [N_CONSISTENCIA] = { "consistencia", 0, 0, N_DECISAO }, [N_RESILIENCIA] = { "resiliencia", 0, 0, N_DECISAO }, [N_LIDERANCA] = { "lideranca", 0, 0, N_DECISAO },
    [N_REFLEXOS] = { "gol_reflexos", 0, 42, 0 }, [N_GOL_POS] = { "gol_posicionamento", 0, 0, N_ALCANCE }, [N_ALCANCE] = { "gol_alcance", 0, 64, 0 },
    [N_ENCAIXE] = { "gol_encaixe", 0, 0, N_ALCANCE }, [N_REBOTE] = { "gol_rebote", 0, 0, N_ALCANCE }, [N_GOL_CRUZA] = { "gol_cruzamentos", 0, 0, N_ALCANCE },
    [N_UM_CONTRA_UM] = { "gol_um_contra_um", 0, 0, N_ALCANCE }, [N_GOL_MAOS] = { "gol_maos", 0, 0, N_ALCANCE }, [N_GOL_PES] = { "gol_pes", 0, 0, N_POTENCIA },
    [N_POTENCIAL] = { "potencial", 0, 0, N_DOMINIO }, [N_APRENDE] = { "aprendizagem", 0, 0, N_DOMINIO }, [N_PROFISSIONAL] = { "profissionalismo", 0, 0, N_DOMINIO },
    [N_RECUPERA_JOGO] = { "recuperacao_partidas", 0, 0, N_RESISTENCIA },
};
#define SO_GOL(k) ((k) >= N_REFLEXOS && (k) <= N_GOL_PES)
#define BIT(k, g) ((g) ? def[k].gol : def[k].linha)
static const int faixa[9] = { 1, 40, 50, 58, 66, 74, 82, 90, 100 };     /* attribute-types.ts: BANDS */
static int nivel_de(int nota) { int l = 7; while (l && nota < faixa[l]) l--; return l; }
static double meio(int l) { return (faixa[l] + faixa[l + 1] - 1) / 2.0; }
static double continuo(double nota) {   /* 0 a 7; no meio da faixa é o próprio nível */
    if (nota <= meio(0)) return 0;
    for (int l = 0; l < 7; l++) if (nota <= meio(l + 1)) return l + (nota - meio(l)) / (meio(l + 1) - meio(l));
    return 7;
}

typedef struct { int camisa, pos, alt, pe; uint8_t nota[N_TOTAL]; } Linha;
typedef struct { int time[8], nt, ini, n; } Clube;
static Linha *linhas; static int nl; static Clube *clubes; static int nc;
typedef struct {
    int viva, tem, tempo; uint32_t base[3], posta[3];
    uint8_t nota[N_TOTAL]; float x[N_TOTAL], falta[N_TOTAL]; int8_t agora[N_TOTAL];
    float dia, moral;                   /* em níveis: como ele acordou hoje, e a confiança que vai e volta */
} Ficha;
static Ficha f[2][24];
#define FIXO1 0x3FFu                    /* o que não é nota nas palavras 1 e 2 da ficha */
#define FIXO2 0xF8000000u

static uint32_t onde(int t, int s) { return ATRIB + (uint32_t)t * 0x120u + (uint32_t)s * 12u; }
static int le_nivel(const uint32_t *w, int bit) { return w[bit >> 5] >> (bit & 31) & 7; }
static void poe_nivel(uint32_t *w, int bit, int l) { w[bit >> 5] = (w[bit >> 5] & ~(7u << (bit & 31))) | (uint32_t)l << (bit & 31); }

static void volta(int t, int s) {       /* a ficha como o jogo deixou */
    Ficha *p = &f[t][s]; uint32_t a = onde(t, s);
    if (!p->viva || !p->tem) return;
    for (int i = 1; i < 3; i++) if (p->posta[i] != p->base[i] && psx_mod_read_word(a + 4 * i) == p->posta[i]) w32(a + 4 * i, p->base[i]);
    memcpy(p->posta, p->base, sizeof p->posta);
}
static void volta_todas(void) { for (int t = 0; t < 2; t++) for (int s = 0; s < 24; s++) volta(t, s); }

static void carrega(void) {
    const FdsSec *s;
    volta_todas(); memset(f, 0, sizeof f);
    free(linhas); free(clubes); linhas = NULL; clubes = NULL; nl = nc = 0;
    for (int i = 0; (s = fds_acha("atributos", i)) != NULL; i++) { nc++; nl += s->n; }
    if (!nc) return;
    linhas = calloc((size_t)nl, sizeof *linhas); clubes = calloc((size_t)nc, sizeof *clubes);
    if (!linhas || !clubes) { nl = nc = 0; return; }
    nl = 0;
    for (int i = 0; i < nc; i++) {
        Clube *c = &clubes[i]; s = fds_acha("atributos", i); c->nt = fds_lista(fds_txt(s, "times", ""), c->time, 8); c->ini = nl;
        for (int k = 0; k < s->n; k++) {
            int v[4 + N_TOTAL]; Linha *l = &linhas[nl];
            if (strcmp(s->par[k].chave, "j")) continue;
            if (fds_lista(s->par[k].valor, v, 4 + N_TOTAL) != 4 + N_TOTAL) { fds_erro("atributos: linha incompleta"); continue; }
            l->camisa = v[0]; l->pos = v[1]; l->alt = v[2]; l->pe = v[3];
            for (int n = 0; n < N_TOTAL; n++) l->nota[n] = (uint8_t)(v[4 + n] < 0 ? 0 : v[4 + n] > 99 ? 99 : v[4 + n]);
            nl++;
        }
        c->n = nl - c->ini;
    }
}

const uint8_t *fds_notas_linha(int t, int i) {
    for (int c = 0; c < nc; c++) for (int j = 0; j < clubes[c].nt; j++) if (clubes[c].time[j] == t) return i >= 0 && i < clubes[c].n ? linhas[clubes[c].ini + i].nota : NULL;
    return NULL;
}
static int mesmo(const Linha *l, const uint32_t *w) { return l->pos == (int)(w[0] & 15) && l->alt == (int)(w[0] >> 20 & 63) && l->pe == (int)(w[2] >> 30 & 1); }
/* pelo clube e a camisa; fora do clube dele (Master League), pela ficha inteira, se só um servir */
static const Linha *procura(int t, const uint32_t *w) {
    int vaga = r8(TIMES + t); const Linha *so = NULL;
    for (int c = 0; c < nc; c++) for (int j = 0; j < clubes[c].nt; j++) if (clubes[c].time[j] == vaga)
        for (int i = 0; i < clubes[c].n; i++) { const Linha *l = &linhas[clubes[c].ini + i]; if (l->camisa == (int)(w[0] >> 26 & 31) + 1 && mesmo(l, w)) return l; }
    for (int i = 0; i < nl; i++) {
        const Linha *l = &linhas[i]; int k = 0, gol = !l->pos;
        if (!mesmo(l, w)) continue;
        while (k < N_TOTAL && (!BIT(k, gol) || nivel_de(l->nota[k]) == le_nivel(w, BIT(k, gol)))) k++;
        if (k < N_TOTAL) continue;
        if (so) return NULL;
        so = l;
    }
    return so;
}
/* a consistência é o tamanho do sorteio, não a média: quem é regular joga sempre parecido */
static void acorda(Ficha *p) {
    double s = 0; for (int i = 0; i < 4; i++) s += fds_sorte(2001) / 1000.0 - 1;      /* desvio 1,15 */
    p->dia = (float)(p->tem ? s * (99 - p->nota[N_CONSISTENCIA]) / 99 * .32 : 0); p->moral = 0;
}
static double fim;                      /* 0 a 1 nos últimos 20% da partida: quem não se concentra cai */
static double forma(const Ficha *p) { double x = p->dia + p->moral - (p->nota[N_CONCENTRA] < 85 ? fim * (85 - p->nota[N_CONCENTRA]) / 99 * .4 : 0); return x > .8 ? .8 : x < -.8 ? -.8 : x; }
static int tecnica(int k) { return k == N_DOMINIO || k == N_CONDUCAO || k == N_PASSE || k == N_EFEITO || k == N_FINALIZA || k == N_CABECEIO || k == N_DESARME || k == N_REFLEXOS || k == N_ALCANCE; }
static void conhece(int t, int s, const uint32_t *w, const Ficha *velhas) {
    Ficha *p = &f[t][s]; const Linha *l; int gol = !(w[0] & 15);
    memset(p, 0, sizeof *p); memcpy(p->base, w, sizeof p->base); p->viva = 1;
    for (int i = 0; i < 24; i++) if (velhas[i].viva && !memcmp(velhas[i].posta, w, sizeof p->base)) { memcpy(p->base, velhas[i].base, sizeof p->base); break; }   /* trocou de vaga */
    memcpy(p->posta, w, sizeof p->posta);
    l = procura(t, p->base); p->tem = l != NULL;
    for (int k = 0; k < N_TOTAL; k++) {
        int b = BIT(k, gol), era = b ? le_nivel(p->base, b) : 0;
        p->nota[k] = (uint8_t)(l ? l->nota[k] : b ? (int)(meio(era) + .5) : 0);
        if (b && l) { p->x[k] = (float)(continuo(p->nota[k]) + era - nivel_de(p->nota[k])); p->x[k] = p->x[k] < 0 ? 0 : p->x[k] > 7 ? 7 : p->x[k]; }
        p->falta[k] = (float)(fds_sorte(1000) / 1000.0 - .5); p->agora[k] = (int8_t)era;
    }
    if (!l) for (int volta = 0; volta < 2; volta++) for (int k = 0; k < N_TOTAL; k++)        /* sem linha no pacote: as novas saem das vizinhas */
        if (!BIT(k, gol) && !p->nota[k] && (gol || !SO_GOL(k))) p->nota[k] = p->nota[def[k].de];
    if (!l) p->nota[N_FINTAS] = (uint8_t)(1 + nivel_de(p->nota[N_CONDUCAO]) * 4 / 7);
    if (p->nota[N_FINTAS] > 5) p->nota[N_FINTAS] = 5;
    acorda(p);
}

static int sorteia(Ficha *p, int k) {   /* o que faltou ou sobrou desta vez entra na conta da próxima */
    float x = p->x[k] + p->falta[k] + (tecnica(k) ? (float)forma(p) : 0); int l = (int)floorf(x + .5f);
    l = l < 0 ? 0 : l > 7 ? 7 : l; p->falta[k] = x - l;
    return l;
}
#define PERIODO 28                      /* quadros entre um sorteio e outro do mesmo jogador */
/* ---- confiança ---- cai com gol sofrido e bola perdida, sobe um pouco com gol feito, e volta a zero com o tempo */
static uint8_t gols_ant[2]; static int nova = 1, tempo_ant, dono_ant, cheio_;
static int lider(int t) { int m = 0; for (int i = 1; i < 23; i++) { uint32_t p = fds_jog(i); int s = r8(p + J_VAGA); if (r8(p + 1) && r8(p + J_TIME) == t && s < 24 && f[t][s].nota[N_LIDERANCA] > m) m = f[t][s].nota[N_LIDERANCA]; } return m; }
static void abala(Ficha *p, double x) {
    if (x < 0) x *= (110 - p->nota[N_RESILIENCIA]) / 60.0;
    x += p->moral; p->moral = (float)(x < -.6 ? -.6 : x > .3 ? .3 : x);
}
static void confianca(void) {
    int d = r8(DONO);
    for (int g = 0; g < 2; g++) if (r8(GOLS + g) != gols_ant[g]) {
        int fez = r8(GOLS + g) > gols_ant[g]; gols_ant[g] = r8(GOLS + g);
        if (fez) for (int t = 0; t < 2; t++) { double freio = 1 - .5 * lider(t) / 99; for (int s = 0; s < 24; s++) if (f[t][s].tem) abala(&f[t][s], t == g ? .1 : -.25 * freio); }
    }
    if (d > 0 && d < 23) {                                  /* roubaram a bola dele */
        if (dono_ant && d != dono_ant && r8(fds_jog(d) + J_LADO) != r8(fds_jog(dono_ant) + J_LADO)) fds_moral(fds_jog(dono_ant), -.05);
        dono_ant = d;
    }
    for (int t = 0; t < 2; t++) { double freio = 1 + lider(t) / 99.0; for (int s = 0; s < 24; s++) { Ficha *p = &f[t][s]; p->moral *= (float)(1 - (.5 + p->nota[N_RESILIENCIA] / 99.0) * freio / 9000); } }
}

static void quadro(void) {
    int rola = r8(FASE) == 6 && !r8(PARADA);
    if (!nl) return;
    if (!fds_partida() || r8(TEMPO) < tempo_ant) nova = 1;
    if (r8(TEMPO) != tempo_ant || nova) cheio_ = 0;
    tempo_ant = r8(TEMPO); if (r32(RELOGIO) > cheio_) cheio_ = r32(RELOGIO);
    fim = tempo_ant > 1 ? 1 : tempo_ant && cheio_ ? fmax(0, 1 - r32(RELOGIO) / (.4 * cheio_)) : 0;
    if (!rola) { volta_todas(); return; }
    if (nova) for (int t = 0; t < 2; t++) for (int s = 0; s < 24; s++) acorda(&f[t][s]);
    if (nova) { nova = 0; gols_ant[0] = r8(GOLS); gols_ant[1] = r8(GOLS + 1); }
    confianca();
    for (int t = 0; t < 2; t++) {
        Ficha velhas[24]; int copiei = 0;
        for (int s = 0; s < 24; s++) {
            uint32_t w[3], a = onde(t, s); Ficha *p = &f[t][s]; int gol;
            for (int i = 0; i < 3; i++) w[i] = psx_mod_read_word(a + 4 * i);
            if (!p->viva || w[0] != p->base[0] || (w[1] ^ p->base[1]) & FIXO1 || (w[2] ^ p->base[2]) & FIXO2) {
                if (!copiei) { memcpy(velhas, f[t], sizeof velhas); copiei = 1; }
                conhece(t, s, w, velhas); p->tempo = s % PERIODO;
            }
            if (!p->tem) continue;
            gol = !(p->base[0] & 15);
            if (--p->tempo <= 0) {
                p->tempo = PERIODO;
                for (int k = 0; k < N_TOTAL; k++) if (BIT(k, gol) && k != N_RESISTENCIA) p->agora[k] = (int8_t)sorteia(p, k);
            }
            memcpy(w, p->base, sizeof w);
            for (int k = 0; k < N_TOTAL; k++) if (BIT(k, gol) && k != N_RESISTENCIA) poe_nivel(w, BIT(k, gol), p->agora[k]);
            for (int i = 1; i < 3; i++) if (psx_mod_read_word(a + 4 * i) != w[i]) w32(a + 4 * i, w[i]);
            memcpy(p->posta, w, sizeof w);
        }
    }
}

/* ---- para os outros módulos ---- */
static Ficha *de(uint32_t p) { int t = r8(p + J_TIME), s = r8(p + J_VAGA); return nl && t < 2 && s < 24 && f[t][s].viva ? &f[t][s] : NULL; }
int fds_nota(uint32_t p, int k) { const Ficha *q = de(p); return q ? q->nota[k] : 0; }
double fds_nota_hoje(uint32_t p, int k) { const Ficha *q = de(p); double n = q ? q->nota[k] : 0; return n ? fmax(1, fmin(99, n + 8 * forma(q))) : 0; }
void fds_moral(uint32_t p, double x) { Ficha *q = de(p); if (q && q->tem) abala(q, x); }
void fds_nota_troca(FdsEmp *e, uint32_t p, int lugar, double nota) {
    const Ficha *q = de(p); double x; int l, b, i;
    if (!q || nota <= 0 || !(b = BIT(lugar, !(q->base[0] & 15)))) return;
    if (!e->a) { e->a = onde(r8(p + J_TIME), r8(p + J_VAGA)) + 4; e->era[0] = psx_mod_read_word(e->a); e->era[1] = psx_mod_read_word(e->a + 4); }
    i = b / 32 - 1; b &= 31; x = continuo(nota); l = (int)x; if (fds_sorte(1000) < (x - l) * 1000) l++;
    e->m[i] |= 7u << b;
    w32(e->a + 4 * i, (psx_mod_read_word(e->a + 4 * i) & ~(7u << b)) | (uint32_t)l << b);
}
void fds_nota_volta(FdsEmp *e) {        /* só os bits emprestados: o resto da ficha o jogo pode ter mudado no meio */
    for (int i = 0; e->a && i < 2; i++) if (e->m[i]) { w32(e->a + 4 * i, (psx_mod_read_word(e->a + 4 * i) & ~e->m[i]) | (e->era[i] & e->m[i])); e->m[i] = 0; }
    e->a = 0;
}
/* fôlego inicial por nível no jogo: 14000 até o 3, depois 15, 16, 18 e 21 mil; abaixo do 3 a nota também passa a contar */
int fds_nota_cansa(uint32_t p, int gasto) {
    static const double cheio[8] = { 14, 14, 14, 14, 15, 16, 18, 21 }; const Ficha *q = de(p); double x, quer; int l;
    if (!q || !q->tem) return gasto * 100;       /* em centésimos, como a conta de baixo */
    x = q->x[N_RESISTENCIA]; l = (int)x; if (l > 6) l = 6;
    quer = x < 3 ? 14 - (3 - x) * .7 : cheio[l] + (cheio[l + 1] - cheio[l]) * (x - l);
    return (int)(gasto * 100 * cheio[le_nivel(q->base, def[N_RESISTENCIA].linha)] / quer + .5);
}

static int comando(const char *a, char *r, int cap) {      /* "notas 12": quem está em campo a partir do 12, e o que está valendo; "nota 9 4 95": troca a 4 do jogador 9 até o fim da partida */
    int k, g, n; const char *t = a + 5; char *fim_;
    if (!strncmp(a, "nota ", 5)) {
        g = (int)strtol(t, &fim_, 10); t = fim_;
        for (int feitas = 0;; feitas++) {
            Ficha *q = g > 0 && g < 23 ? de(fds_jog(g)) : NULL;
            k = (int)strtol(t, &fim_, 10); if (fim_ == t) return snprintf(r, cap, "{\"feitas\":%d}", feitas);
            t = fim_; n = (int)strtol(t, &fim_, 10); t = fim_;
            if (!q || !q->tem || k < 0 || k >= N_TOTAL || n < 1 || n > 99) return snprintf(r, cap, "{\"erro\":\"jogador, nota ou valor\"}");
            q->nota[k] = (uint8_t)n; if (BIT(k, !(q->base[0] & 15))) { q->x[k] = (float)continuo(n); q->tempo = 1; }
        }
    }
    if (strncmp(a, "notas", 5)) return 0;
    k = snprintf(r, cap, "{\"clubes\":%d,\"linhas\":%d,\"jogadores\":[", nc, nl);
    for (int i = atoi(a + 5) > 0 ? atoi(a + 5) : 1; i < 23 && k < cap - 280; i++) {
        uint32_t p = fds_jog(i); const Ficha *q = de(p);
        k += snprintf(r + k, cap - k, "%s[%d,%d,%d,%d", r[k - 1] == '[' ? "" : ",", i, r8(p + J_VAGA), q ? q->tem : -1, q ? (int)lround(100 * forma(q)) : 0);
        for (int n = 0; q && n < N_TOTAL; n++) k += snprintf(r + k, cap - k, ",%d", q->nota[n]);
        k += snprintf(r + k, cap - k, "]");
    }
    return k + snprintf(r + k, cap - k, "]}");
}

const FdsModulo fds_atributos = { "atributos", carrega, quadro, NULL, comando };
