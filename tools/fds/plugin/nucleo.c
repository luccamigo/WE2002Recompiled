/* Núcleo do FDS dentro do jogo: pacote, recarga ao vivo, eventos, comandos e modo de teste. */
#include "fds.h"
#include "historico.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#define Sleep(ms) usleep((ms) * 1000)
#endif

FdsSec *fds_sec; int fds_nsec;
int fds_ligado;

static const FdsModulo *const modulos[] = { &fds_gameplay, &fds_remendos, &fds_imagens, &fds_blocos, &fds_rostos, &fds_dribles, &fds_cameras, &fds_menus, &fds_audio, &fds_carreira, &fds_estadios, &fds_movimento, &fds_clubes, &fds_atributos, &fds_efeitos, &fds_frente, &fds_comandos, &fds_taticas, &fds_nativo_mod, &fds_faixa, &fds_estatisticas, &fds_historico, &fds_motor_mod, &fds_motor_ia_mod };
/* O Studio procura esta linha no executável para saber o que esta cópia do jogo entende. Os nomes são os dos módulos dele. */
static const char entende[] = "br.fds.modulos=database,textures,gameplay,menus,audio,career,dribbles,animations,stadiums,cameras;";
#define NMOD ((int)(sizeof modulos / sizeof *modulos))

static char *texto;                     /* projeto.fds inteiro; as seções apontam para dentro dele */
static uint32_t quadro;
static FILE *eventos;
static int cpu_x_cpu; static uint32_t piloto_ate;
static int piloto, time_a, time_b, levou, como;   /* ver "piloto" */

/* ---- arquivos ---- */
#ifdef _WIN32
static wchar_t pasta[1024];
static void acha_pasta(void) {
    DWORD n = GetEnvironmentVariableW(L"FDS_PACOTE", pasta, 900);
    if (n && n < 900) return;
    n = GetModuleFileNameW(NULL, pasta, 900);
    while (n && pasta[n - 1] != L'\\' && pasta[n - 1] != L'/') n--;
    wcscpy(pasta + n, L"fds");
}
static int caminho(const char *nome, wchar_t *out) {
    wchar_t w[512];
    if (!pasta[0]) acha_pasta();
    if (strstr(nome, "..") || strchr(nome, ':') || !MultiByteToWideChar(CP_UTF8, 0, nome, -1, w, 512)) return 0;
    return swprintf(out, 1536, L"%ls\\%ls", pasta, w) > 0;
}
FILE *fds_abre(const char *nome, const char *modo) {
    wchar_t c[1536], m[8]; int i = 0;
    if (!caminho(nome, c)) return NULL;
    for (; modo[i] && i < 7; i++) m[i] = (wchar_t)modo[i];
    m[i] = 0;
    return _wfopen(c, m);
}
static int guardado(const char *nome, wchar_t *out) {     /* só nomes simples; cria a pasta */
    wchar_t p[1100], w[200]; size_t n;
    if (!pasta[0]) acha_pasta();
    if (strpbrk(nome, "/\\:") || strstr(nome, "..") || !MultiByteToWideChar(CP_UTF8, 0, nome, -1, w, 200)) return 0;
    wcscpy(p, pasta); n = wcslen(p); while (n && (p[n - 1] == L'\\' || p[n - 1] == L'/')) p[--n] = 0;
    wcscat(p, L"-carreiras"); CreateDirectoryW(p, NULL);
    return swprintf(out, 1536, L"%ls\\%ls", p, w) > 0;
}
int fds_guardado_grava(const char *nome, const void *d, uint32_t n) {
    wchar_t c[1536], t[1540]; FILE *f; int ok;
    if (!guardado(nome, c)) return 0;
    swprintf(t, 1540, L"%ls.tmp", c); if (!(f = _wfopen(t, L"wb"))) return 0;
    ok = fwrite(d, 1, n, f) == n; ok &= !fflush(f); ok &= !fclose(f);
    if (ok) ok = MoveFileExW(t, c, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) DeleteFileW(t);
    return ok;
}
static FILE *guardado_abre(const char *nome) { wchar_t c[1536]; return guardado(nome, c) ? _wfopen(c, L"rb") : NULL; }
void fds_guardado_apaga(const char *nome) { wchar_t c[1536]; if (guardado(nome, c)) DeleteFileW(c); }
static int64_t carimbo(void) {          /* muda quando o arquivo muda; 0 = não existe */
    wchar_t c[1536]; WIN32_FILE_ATTRIBUTE_DATA d;
    if (!caminho("projeto.fds", c) || !GetFileAttributesExW(c, GetFileExInfoStandard, &d)) return 0;
    return ((int64_t)d.ftLastWriteTime.dwHighDateTime << 32 | d.ftLastWriteTime.dwLowDateTime) ^ d.nFileSizeLow;
}
#else
static void caminho(const char *nome, char *out, size_t cap) { const char *p = getenv("FDS_PACOTE"); snprintf(out, cap, "%s/%s", p ? p : "fds", nome); }
FILE *fds_abre(const char *nome, const char *modo) { char c[1536]; if (strstr(nome, "..")) return NULL; caminho(nome, c, sizeof c); return fopen(c, modo); }
static void guardado(const char *nome, char *c, size_t cap) { const char *p = getenv("FDS_PACOTE"); snprintf(c, cap, "%s-carreiras", p ? p : "fds"); mkdir(c, 0755); snprintf(c, cap, "%s-carreiras/%s", p ? p : "fds", nome); }
int fds_guardado_grava(const char *nome, const void *d, uint32_t n) { char c[1536], t[1540]; FILE *f; int ok; guardado(nome, c, sizeof c); snprintf(t, sizeof t, "%s.tmp", c); if (!(f = fopen(t, "wb"))) return 0; ok = fwrite(d, 1, n, f) == n; ok &= !fclose(f); if (ok) ok = !rename(t, c); if (!ok) remove(t); return ok; }
static FILE *guardado_abre(const char *nome) { char c[1536]; guardado(nome, c, sizeof c); return fopen(c, "rb"); }
void fds_guardado_apaga(const char *nome) { char c[1536]; guardado(nome, c, sizeof c); remove(c); }
static int64_t carimbo(void) { char c[1536]; struct stat s; caminho("projeto.fds", c, sizeof c); return stat(c, &s) ? 0 : (int64_t)s.st_mtime ^ ((int64_t)s.st_size << 40); }
#endif

static uint8_t *le_tudo(FILE *f, uint32_t *tam) {
    long n; uint8_t *b;
    if (tam) *tam = 0;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    b = n >= 0 && n < 256 << 20 ? malloc((size_t)n + 1) : NULL;
    if (b && fread(b, 1, (size_t)n, f) == (size_t)n) { b[n] = 0; if (tam) *tam = (uint32_t)n; }
    else { free(b); b = NULL; }
    fclose(f);
    return b;
}
uint8_t *fds_le(const char *nome, uint32_t *tam) { return le_tudo(fds_abre(nome, "rb"), tam); }
uint8_t *fds_guardado_le(const char *nome, uint32_t *tam) { return le_tudo(guardado_abre(nome), tam); }

/* ---- pacote ---- */
static char *apara(char *s) {
    char *f;
    while (isspace((unsigned char)*s)) s++;
    for (f = s + strlen(s); f > s && isspace((unsigned char)f[-1]);) *--f = 0;
    return s;
}

static void solta(void) {
    for (int i = 0; i < fds_nsec; i++) free(fds_sec[i].par);
    free(fds_sec); free(texto);
    fds_sec = NULL; fds_nsec = 0; texto = NULL; fds_ligado = 0;
}

static int interpreta(void) {
    int cs = 0, cp = 0;
    char *l = texto;
    if (!strncmp(l, "\xEF\xBB\xBF", 3)) l += 3;
    while (l && *l) {
        char *prox = strchr(l, '\n'), *ig;
        if (prox) *prox++ = 0;
        l = apara(l);
        if (*l == '[' && l[strlen(l) - 1] == ']') {
            l[strlen(l) - 1] = 0;
            if (fds_nsec == cs) { FdsSec *n = realloc(fds_sec, (size_t)(cs = cs ? cs * 2 : 32) * sizeof *n); if (!n) return 0; fds_sec = n; }
            fds_sec[fds_nsec++] = (FdsSec){ apara(l + 1), NULL, 0 }; cp = 0;
        } else if (*l && *l != '#' && *l != ';' && fds_nsec && (ig = strchr(l, '='))) {
            FdsSec *s = &fds_sec[fds_nsec - 1];
            *ig = 0;
            if (s->n == cp) { FdsPar *n = realloc(s->par, (size_t)(cp = cp ? cp * 2 : 8) * sizeof *n); if (!n) return 0; s->par = n; }
            s->par[s->n++] = (FdsPar){ apara(l), apara(ig + 1) };
        }
        l = prox;
    }
    return fds_nsec > 0;
}

const FdsSec *fds_acha(const char *nome, int i) {
    for (int k = 0; k < fds_nsec; k++) if (!strcmp(fds_sec[k].nome, nome) && !i--) return &fds_sec[k];
    return NULL;
}
const char *fds_txt(const FdsSec *s, const char *chave, const char *padrao) {
    for (int i = 0; s && i < s->n; i++) if (!strcmp(s->par[i].chave, chave)) return s->par[i].valor;
    return padrao;
}
int fds_num(const FdsSec *s, const char *chave, int padrao) {
    const char *t = fds_txt(s, chave, NULL); char *f; long v;
    if (!t || !*t) return padrao;
    v = strtol(t, &f, 0);
    return f == t ? padrao : (int)v;
}
int fds_lista(const char *t, int *out, int max) {
    int n = 0; char *f;
    while (t && *t && n < max) {
        long v = strtol(t, &f, 0);
        if (f == t) { t++; continue; }
        out[n++] = (int)v; t = f;
    }
    return n;
}

/* ---- eventos ---- */
static void escreve_evento(const char *tipo, const char *extra) {
    if (!eventos) return;
    fprintf(eventos, "{\"t\":%u,\"tipo\":\"%s\"", (unsigned)quadro, tipo);
    if (fds_partida()) fprintf(eventos, ",\"relogio\":%d,\"tempo\":%d,\"placar\":[%d,%d]", r32(RELOGIO), r8(TEMPO), r8(GOLS), r8(GOLS + 1));
    if (extra && *extra) fprintf(eventos, ",%s", extra);
    fputs("}\n", eventos); fflush(eventos);
}
void fds_evento(const char *tipo, const char *fmt, ...) {
    char b[1400] = ""; va_list a;
    if (!fds_ligado) return;
    if (fmt) { va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); }
    fds_audio_ouve(tipo, b);
    escreve_evento(tipo, b);
}
void fds_erro(const char *fmt, ...) {
    char b[400], e[500]; va_list a; int n = 0;
    va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    n = snprintf(e, sizeof e, "\"texto\":\"");
    for (char *p = b; *p && n < 490; p++) { if (*p == '"' || *p == '\\') e[n++] = '\\'; e[n++] = (unsigned char)*p < 32 ? ' ' : *p; }
    e[n++] = '"'; e[n] = 0;
    escreve_evento("erro", e);
}

static int64_t visto = -1;
static void carrega(void) {
    solta(); visto = carimbo();
    texto = (char *)fds_le("projeto.fds", NULL);
    if (texto) {
        fds_ligado = interpreta() && fds_num(fds_acha("projeto", 0), "formato", 0) == 1;
        if (fds_ligado && !eventos) eventos = fds_abre("eventos.jsonl", "wb");
        if (!fds_ligado) { fds_erro("projeto.fds invalido ou de outra versao"); solta(); }
    }
    cpu_x_cpu = fds_num(fds_acha("teste", 0), "cpu_x_cpu", 0);
    time_a = fds_num(fds_acha("teste", 0), "time_a", -1); time_b = fds_num(fds_acha("teste", 0), "time_b", -1);
    if (fds_num(fds_acha("teste", 0), "partida", 0) && !levou) { levou = 1; piloto = 1; }
    for (int i = 0; i < NMOD; i++) if (modulos[i]->carrega) modulos[i]->carrega();
    if (fds_ligado) fds_evento("carregou", "\"secoes\":%d", fds_nsec);
}

/* ---- comandos do Studio ---- o servidor de depuração pode atender na linha do jogo (entre dois quadros)
 * ou em outra; no segundo caso o pedido espera o próximo quadro. */
static volatile long pedido;            /* 0 livre, 1 escrevendo, 2 pronto, 3 respondido */
static unsigned long linha_jogo;
static char ped_arg[1024], ped_resp[1024];
#ifdef _WIN32
#define LINHA() GetCurrentThreadId()
#define TROCA_SE(p, de, para) (InterlockedCompareExchange(p, para, de) == (de))
#else
#include <pthread.h>
#define LINHA() ((unsigned long)pthread_self())
#define TROCA_SE(p, de, para) __sync_bool_compare_and_swap(p, de, para)
#endif

static int atende_nucleo(const char *a, char *r, int cap) {
    if (!strcmp(a, "estado"))
        return snprintf(r, cap, "{\"pacote\":%d,\"secoes\":%d,\"quadro\":%u,\"partida\":%d,\"modo\":%d,\"times\":[%d,%d],\"fase\":%d,\"subfase\":%d,\"tempo\":%d,\"relogio\":%d,\"placar\":[%d,%d],\"cpu_x_cpu\":%d,\"entende\":\"%s\"}",
            fds_ligado, fds_nsec, (unsigned)quadro, fds_partida(), r8(MODO), r8(TIMES), r8(TIMES + 1), r8(FASE), r8(SUBFASE), r8(TEMPO), r32(RELOGIO), r8(GOLS), r8(GOLS + 1), cpu_x_cpu, entende);
    if (!strcmp(a, "recarrega")) { carrega(); return snprintf(r, cap, "{\"pacote\":%d,\"secoes\":%d}", fds_ligado, fds_nsec); }
    if (!strncmp(a, "cpu ", 4)) { cpu_x_cpu = atoi(a + 4); return snprintf(r, cap, "{\"cpu_x_cpu\":%d}", cpu_x_cpu); }
    return 0;
}

static void atende(void) {
    int n;
    if (pedido != 2) return;
    ped_resp[0] = 0;
    n = atende_nucleo(ped_arg, ped_resp, sizeof ped_resp);
    for (int i = 0; !n && i < NMOD; i++) if (modulos[i]->comando) n = modulos[i]->comando(ped_arg, ped_resp, sizeof ped_resp);
    if (!n) snprintf(ped_resp, sizeof ped_resp, "{\"erro\":\"pedido desconhecido\"}");
    TROCA_SE(&pedido, 2, 3);
}

static int comando(const char *arg, char *resp, int cap) {
    if (!TROCA_SE(&pedido, 0, 1)) { snprintf(resp, cap, "{\"erro\":\"ocupado\"}"); return -2; }
    snprintf(ped_arg, sizeof ped_arg, "%s", arg ? arg : "");
    TROCA_SE(&pedido, 1, 2);
    if (LINHA() == linha_jogo) atende();
    for (int i = 0; i < 400 && pedido != 3; i++) Sleep(5);
    if (pedido != 3 && TROCA_SE(&pedido, 2, 0)) { snprintf(resp, cap, "{\"erro\":\"jogo parado\"}"); return -3; }
    snprintf(resp, cap, "%s", ped_resp);
    pedido = 0;
    return 0;
}

/* ---- partida ---- */
int fds_partida(void) { return psx_mod_read_word(0x80084438u) == 0x3C038007u && psx_mod_read_word(0x80084E34u) == 0x27BDFFE0u; }

int fds_sorte(int n) { static uint32_t s = 2463534242u; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return n > 0 ? (int)(s % (uint32_t)n) : 0; }

/* Sem controle em nenhuma vaga, o próprio jogo usa a inteligência dele nos dois times. */
static void solta_controles(void) {
    static const uint8_t vagas[] = { 0xD9, 0xDA, 0xDB, 0xDC, 0xE9, 0xEA, 0xEB, 0xEC, 0xED, 0xEE, 0xEF, 0xF0, 0xF1, 0xF2 };
    if (r8(MODO) == 4 || r8(MODO) == 6) return;
    for (int i = 0; i < (int)sizeof vagas; i++) w8(0x80075800u + vagas[i], 0xFF);
    w8(0x8007555Fu, 0);                 /* sem dono, a lista dos pênaltis se arruma sozinha */
    /* bola parada: quem cobra espera o botão enquanto a ficha disser que é de um controle */
    if (r8(SUBFASE) != 1) for (int i = 1; i < 23; i++) { uint32_t p = fds_jog(i); if (!r8(p + 0x334)) w8(p + 0x334, 1); w8(p + J_CTRL, 4); }
}

/* ---- piloto ---- leva do início do jogo até a partida apertando os botões que confirmam cada tela.
 * [teste] partida = 1, time_a, time_b (números do jogo; -1 = o que a tela oferecer), tempo_a/b... */
int fds_no_menu(void) { return fds_nativo() ? fds_nativo_menu() : r8(FASE) == 4 && r32(0x801026A0u) == (int32_t)0x80102678u && r32(0x800F1924u) == 0xC; }
static int pilota(const PSXModPadFrame *e, PSXModPadOutput *s) {
    int f = quadro % 50;                /* botões: 0 = apertado */
    (void)e;
    if (!piloto || (piloto == 1 && fds_nativo() && (fds_nativo_menu() || (fds_nativo_nossa() && (r8(FASE) > 4 || r8(0x80075781u)))))) return 0;     /* com o menu do projeto, quem leva daqui é nativo.c */
    if (piloto == 1 && fds_no_menu() && r8(0x800F1A80u)) { if (quadro % 16 < 4) s->buttons &= ~(1u << 4); return 1; }   /* volta para "Partida" */
    if (f < 4) s->buttons &= ~(1u << 13);
    else if (piloto == 1 && f >= 25 && f < 29) s->buttons &= ~(1u << 3);
    return 1;
}
static void anda_piloto(void) {
    static const PSXModPadTransform t = { sizeof t, 0xF, PSX_MOD_PAD_DUALSHOCK, pilota };
    static int ligado;
    if (piloto == 2 && (!fds_partida() || r8(SUBFASE) == 1)) piloto = 0;      /* 2 = só dar a saída ou a cobrança, sem Start */
    if (piloto == 1 && piloto_ate && quadro > piloto_ate) { piloto = 0; fds_erro("nao cheguei na partida: o jogo ficou parado em outra tela"); }
    if (piloto != ligado) { psx_mod_set_pad_transform(0, piloto ? &t : NULL); ligado = piloto; }
    if (piloto != 1) return;
    if (fds_partida() && r8(FASE) == 6 && r32(RELOGIO) > 0) { piloto = 0; fds_evento("piloto", "\"chegou\":1"); return; }
    if (r8(MODO) != 0) return;
    if (r8(FASE) == 4 || (r8(FASE) == 5 && !fds_partida())) {
        if (time_a >= 0) w8(TIMES, (uint8_t)time_a);
        if (time_b >= 0) w8(TIMES + 1, (uint8_t)time_b);
    }
}

int fds_bola_rola(void) {               /* 1 = rolando; senão aperta por quem está testando até rolar */
    if (!fds_partida()) return 0;
    if (r8(SUBFASE) == 1) return 1;
    if (!piloto) piloto = 2;
    return 0;
}

int fds_pilotando(void) { return piloto == 1; }
int fds_piloto_no_controle(void) { return piloto != 0; }
void fds_piloto_pede(int *a, int *b, int *cpu) { *a = time_a; *b = time_b; *cpu = cpu_x_cpu ? 1 : como; }
void fds_piloto_para(void) { if (piloto == 1) piloto = 0; }
void fds_joga(int a, int b, int cpu) { time_a = a; time_b = b; cpu_x_cpu = cpu == 1; como = cpu; piloto = 1; piloto_ate = quadro + 60 * 90; }

static uint8_t contra[2][32];           /* gol contra, por lado e ordem: o jogo só guarda o do último */
int fds_gol_contra(int lado, int n) { return n >= 0 && n < 32 && contra[lado & 1][n]; }
/* Súmula: gols [lado, lugar, passe, minuto, contra], cartões [lado, lugar, 1 amarelo | 2 vermelho] e quem entrou em campo.
 * Lugar é a posição no elenco, de 0 a 22. */
static void sumula(void) {
    char b[1300]; int k = snprintf(b, sizeof b, "\"times\":[%d,%d],\"gols\":[", r8(TIMES), r8(TIMES + 1)), cap = (int)sizeof b, um = 0;
    for (uint32_t s = 0; s < 2; s++) for (uint32_t n = 0; n < r8(GOLS + s) && n < 24 && k < 800; n++) {
        uint32_t e = 0x800755C4u + s * 0x80 + n * 4; int passe = r8(e + 1);
        k += snprintf(b + k, cap - k, "%s[%u,%d,%d,%d,%d]", um++ ? "," : "", (unsigned)s, r8(e), passe < 23 ? passe : -1, r8(e + 2), contra[s][n]);
    }
    k += snprintf(b + k, cap - k, "],\"cartoes\":["); um = 0;
    for (uint32_t s = 0; s < 2; s++) for (uint32_t v = 0; v < 23 && k < 1100; v++) {
        int c = r8(0x80075568u + s * 0x17 + v) & 15; if (c) k += snprintf(b + k, cap - k, "%s[%u,%u,%d]", um++ ? "," : "", (unsigned)s, (unsigned)v, c > 1 ? 2 : 1);
    }
    k += snprintf(b + k, cap - k, "],\"jogaram\":[");
    for (uint32_t s = 0; s < 2; s++) {
        k += snprintf(b + k, cap - k, "%s0,1,2,3,4,5,6,7,8,9,10", s ? ",[" : "[");
        for (uint32_t i = 0; i < 11; i++) { int v = r8(0x800756C4u + s * 23 + i); if (v > 10 && v < 23) k += snprintf(b + k, cap - k, ",%d", v); }
        k += snprintf(b + k, cap - k, "]");
    }
    snprintf(b + k, cap - k, "]"); fds_evento("sumula", "%s", b);
}

static int apito;                       /* um tempo terminou: falta saber se a partida também */
void fds_no_jogo(CPUState *cpu) {
    if (apito) {                        /* prorrogação, gol de ouro e pênaltis: quem sabe é o jogo */
        int t = r8(TEMPO), fim; apito = 0;
        fim = t && (t >= 3 || (psx_mod_call_guest(cpu, t == 1 ? 0x80108C24u : 0x80108DACu, cpu->gpr[31], 0, 0, 0, 0) & 255));
        fds_evento(fim ? "apito_final" : "intervalo", NULL); if (fim) sumula();
        /* 80108E50: "a prorrogação já decidiu?"; com pênaltis pela frente a tela do fim espera a disputa */
        if (t != 3 || (psx_mod_call_guest(cpu, 0x80108E50u, cpu->gpr[31], 0, 0, 0, 0) & 255)) fds_menus_apito(fim);
        fds_hist_fecha(fim); fds_carreira_apito(fim);
    }
    fds_menus_sons(cpu); fds_audio_no_jogo(cpu);
}

static void observa(void) {             /* transforma mudanças de estado em eventos */
    static int antes, sub, gols[2], tempo, acabou;
    int p = fds_partida() && (antes || r32(RELOGIO) > 0) && r8(FASE);     /* o relógio também fica em 0 no intervalo */
    if (p != antes) {
        if (p) { gols[0] = r8(GOLS); gols[1] = r8(GOLS + 1); tempo = r8(TEMPO); sub = -1; memset(contra, 0, sizeof contra);
                 fds_evento("partida", "\"modo\":%d,\"times\":[%d,%d]", r8(MODO), r8(TIMES), r8(TIMES + 1)); }
        else fds_evento("fim", "\"final\":[%d,%d]", gols[0], gols[1]);
        antes = p;
    }
    { int a = fds_partida() && r8(FASE) == 6 && r8(SUBFASE) == 10 && (r32(RELOGIO) <= 0 || (r8(TEMPO) > 1 && r8(0x8007BA91u) & 2 && r8(GOLS) != r8(GOLS + 1))); if (a && !acabou) apito = 1; acabou = a; }
    if (!p) return;
    for (int i = 0; i < 2; i++) { int g = r8(GOLS + i); if (g != gols[i]) { gols[i] = g; if (g && g <= 32) contra[i][g - 1] = r8(0x8007B839u) == 1; if (g) fds_evento("gol", "\"lado\":%d,\"contra\":%d", i, r8(0x8007B839u) == 1); } }
    if (r8(TEMPO) != tempo) { tempo = r8(TEMPO); fds_evento("tempo", NULL); }
    if (r8(SUBFASE) != sub) {
        static const char *const nome[16] = { [3] = "lateral", [4] = "escanteio", [9] = "tiro_de_meta", [12] = "impedimento" };
        int de = sub; sub = r8(SUBFASE);   /* -1: a partida acabou de carregar e o lance ainda é o da anterior */
        fds_evento("lance", "\"subfase\":%d", sub);
        if (sub == 1 && de == 0) fds_evento("saida", NULL);
        else if (de >= 0 && sub < 16 && nome[sub]) fds_evento(nome[sub], "\"jogador\":%d", r8(0x8007B844u));
    }
}

uint32_t fds_quadro(void) { return quadro; }
static void por_quadro(void) {
    linha_jogo = LINHA();
    if (quadro++ % 30 == 0 && carimbo() != visto) carrega();
    atende();
    if (!fds_ligado) return;
    if (cpu_x_cpu && fds_partida()) solta_controles();
    observa(); anda_piloto();
    for (int i = 0; i < NMOD; i++) if (modulos[i]->quadro) modulos[i]->quadro();
}

static void ativa(void) {
    psx_mod_register_command("fds", comando); carrega();
}
static void zera(void) { for (int i = 0; i < NMOD; i++) if (modulos[i]->zera) modulos[i]->zera(); }

PSX_MOD_CONSTRUCTOR(registra_fds) {
    psx_mod_register_activation_plugin(FDS, ativa);
    psx_mod_register_session_reset_plugin(FDS, zera);
    psx_mod_register_vblank_plugin(FDS, por_quadro);
}
