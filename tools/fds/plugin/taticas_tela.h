/* Tela de táticas: parte de frente.c (usa o desenho, a escalação e o estado de lá). À esquerda a inicial e os oito
 * atalhos, no meio o campo, à direita o que se muda: formação, estilo e ordens dos jogadores. */
enum { N_LISTA, N_PAINEL, N_CAMPO, N_OPCAO };
static int ta_k, ta_n, ta_pag, ta_lin, ta_f = 1, ta_j, ta_pega, ta_op, ta_mudou, ta_volta;
static const char *const MENTAL[6] = { "A da partida", "Muito defensiva", "Defensiva", "Equilibrada", "Ofensiva", "Muito ofensiva" };
static const char *const ESTILO[TA_CAMPOS] = { "Mentalidade", "Linha de defesa", "Avan\xC3\xA7o do ataque", "Largura", "Compacta\xC3\xA7\xC3\xA3o", "Marca\xC3\xA7\xC3\xA3o", "Press\xC3\xA3o na bola" };
static const char *const O_COM[5] = { "Livre", "Fica atr\xC3\xA1s", "Entra na \xC3\xA1rea", "Abre na ponta", "Busca o jogo" };
static const char *const O_SEM[5] = { "Livre", "Volta para marcar", "Fica na frente", "Pressiona a bola", "Marca um jogador" };
static const char *const NOMES[] = { "Ataque total", "Press\xC3\xA3o alta", "Contra-ataque", "Segurar o resultado", "Fechar o time", "Cinco atr\xC3\xA1s", "Posse de bola", "Jogo pelas pontas", "Bola na \xC3\xA1rea", "Retranca", "Tudo ou nada", "Meio cheio", "Jogo pelo meio", "Marca\xC3\xA7\xC3\xA3o individual", "T\xC3\xA1tica A", "T\xC3\xA1tica B", "T\xC3\xA1tica C", "T\xC3\xA1tica D" };
#define QN ((int)(sizeof NOMES / sizeof *NOMES))

static FdsTatica *ta_(void) { return fds_tatica(es_l, ta_k); }
static void ta_casa(const FdsTatica *k, int f, int i, int *x, int *y) { if (k->tem >> f & 1) { *x = k->d[f][i * 2]; *y = k->d[f][i * 2 + 1]; } else { *x = r8(TA_CASAS + (uint32_t)(es_l * 20 + i)); *y = r8(TA_CASAS + (uint32_t)(es_l * 20 + 10 + i)); } }
static int ta_valor(const FdsTatica *k, int i) { return k->e[i] == TA_GERAL ? fds_gameplay_geral(i) : k->e[i]; }
static const char *ta_diz(int i, int v) {
    if (!i) return MENTAL[v < 0 || v > 5 ? 0 : v];
    if (i == 6) return v ? f_("mais %d", v) : "Normal";
    if (i < 3) return v ? f_("%d m %s", abs(v), v > 0 ? "\xC3\xA0 frente" : "atr\xC3\xA1s") : "Normal";
    return v == 100 ? "Normal" : f_("%d%%", v);
}
static void ta_setas(float x, float y, int s, Cor c) {  /* o direcional com as setas do atalho acesas */
    static const float px[4] = { 11, 22, 11, 0 }, py[4] = { 0, 11, 22, 11 };
    for (int i = 0; i < 4; i++) tri(x + px[i] + (i & 1 ? 1 : 0), y + py[i], 10, i, s >> i & 1 ? c : (c & 0xFFFFFF00u) | 0x38);
}
static const char *ta_rival(int j) { return es_nome(r8(TIMES + (uint32_t)!es_l), fds_escala(!es_l, j + 1)); }
static const char *ta_quem(int i) { return es_nome(r8(TIMES + (uint32_t)es_l), fds_escala(es_l, i + 1)); }
static const char *ta_num(int l, int i) { const char *c = campo(linha_jog(r8(TIMES + (uint32_t)l), fds_escala(l, i)), 0); return !*c || *c == '-' ? f_("%d", i + 1) : c; }
static const char *ta_ordem(const FdsTatica *k, int com, int i) { const int o = k->ordem[com][i]; return !com && o == TA_MARCA ? f_("Marca %s", ta_rival(k->marca[i])) : com ? O_COM[o] : O_SEM[o]; }

static void ta_campo(const FdsTatica *k) {
    const Cor cor = cor_time(r8(TIMES + (uint32_t)es_l), 0);
    for (int f = 0; f < 2; f++) { const int s = f != ta_f; cx(372 + (float)f * 228, 104, 228, 36, s ? TINTA : BRANCO); tc(1, 18, 486 + (float)f * 228, 113, s ? BRANCO : TINTA, f ? "Sem a bola" : "Com a bola"); }
    tela_ret(372, 140, 456, 512, 0x2C7A4BFF, 0x25693FFF, 0, 0, 0); for (int i = 0; i < 6; i += 2) cx(372, 140 + (float)i * 85.3f, 456, 85.3f, 0xFFFFFF0A);
    tela_ret(384, 152, 432, 488, 0, 0, 0, 2, 0xFFFFFF80); tela_ret(504, 552, 192, 88, 0, 0, 0, 2, 0xFFFFFF80);
    tela_corta(384, 152, 432, 80); tela_ret(536, 88, 128, 128, 0, 0, 64, 2, 0xFFFFFF80); tela_solta();
    tela_ret(581, 594, 38, 38, 0x3A414AFF, 0x3A414AFF, 19, 2, 0xFFFFFFFF); tc(1, 19, 600, 603, BRANCO, ta_num(es_l, 0));
    for (int i = 0; i < 10; i++) {
        int x, y; const int foco = i == ta_j && (ta_n == N_CAMPO || (ta_pag == 2 && ta_n)), pega = foco && ta_pega && ta_n == N_CAMPO; float a, b;
        ta_casa(k, ta_f, i, &x, &y); a = 384 + 432.f * (float)y / 104; b = 566 - (float)(x - 9) * 10.6f;
        if (pega) tela_ret(a - 27, b - 27, 54, 54, 0, 0, 27, 4, OURO);
        tela_ret(a - 19, b - 19, 38, 38, foco ? BRANCO : cor, foco ? BRANCO : cor, 19, 2, foco ? TINTA : 0xFFFFFFFF);
        tc(1, 19, a, b - 10, foco ? TINTA : BRANCO, ta_num(es_l, i + 1)); tc(1, 15, a, b + 20, BRANCO, cabe(1, 15, ta_quem(i), 100));
        if (k->ordem[ta_f][i]) tela_ret(a + 10, b - 21, 14, 14, OURO, OURO, 7, 2, TINTA);
    }
}
static void ta_linha(int i, float y, float h, const char *a, const char *b, int seta) {
    const int foco = ta_n == N_PAINEL && ta_lin == i; const Cor c = foco ? BRANCO : TINTA;
    cx(852, y, 380, h, foco ? TINTA : BRANCO); if (!foco) cx(862, y + h - 1, 360, 1, FIO);
    te(0, 19, 866, y + (h - 20) / 2, foco ? 0xFFFFFFC0 : CINZA, a);
    if (seta && foco) { tri(1206, y + (h - 14) / 2, 14, 1, BRANCO); td(1, 20, 1196, y + (h - 20) / 2, c, b); tri(1186 - tela_largura(1, 20, b) - 14, y + (h - 14) / 2, 14, 3, BRANCO); }
    else td(1, 20, 1218, y + (h - 20) / 2, c, b);
}
static void d_tatica(void) {
    static const char *const pag[3] = { "Forma\xC3\xA7\xC3\xA3o", "Estilo", "Jogadores" }; const int t = r8(TIMES + (uint32_t)es_l); const FdsTatica *k = ta_();
    cx(-4000, -4000, 9280, 9000, PAPEL);
    escudo(t, 48, 22, 60); te(1, 38, 124, 34, TINTA, "T\xC3\xA1ticas"); te(0, 21, 124 + tela_largura(1, 38, "T\xC3\xA1ticas") + 18, 48, CINZA, nome_(t));
    td(0, 19, 1232, 48, CINZA, "Na partida, segure L2 e aperte a seta. Repetir volta para a inicial.");
    for (int i = 0; i < 9; i++) {
        const FdsTatica *q = fds_tatica(es_l, i); const float y = 104 + (float)i * 61; const int s = i == ta_k, foco = s && !ta_n; const Cor c = s ? BRANCO : TINTA;
        cx(48, y, 300, 60, s ? foco ? TINTA : 0x3A414AFF : BRANCO);
        if (i) ta_setas(62, y + 14, fds_tatica_seta[i], c); else tela_ret(68, y + 21, 18, 18, 0, 0, 9, 4, c);
        te(1, 20, 108, y + (fds_tatica_ativa(es_l) == i || q->mexida ? 11 : 20), c, cabe(1, 20, q->nome, 226));
        if (fds_tatica_ativa(es_l) == i) te(0, 16, 108, y + 35, s ? 0x8BE0A8FF : 0x1C7A45FF, "Em uso"); else if (q->mexida) te(0, 16, 108, y + 35, s ? 0xFFFFFFB0 : CINZA, "Mudada por voc\xC3\xAA");
    }
    ta_campo(k);
    for (int p = 0; p < 3; p++) { const int s = p == ta_pag; cx(852 + (float)p * 127, 104, 126, 36, s ? TINTA : BRANCO); tc(1, 18, 915 + (float)p * 127, 113, s ? BRANCO : CINZA, pag[p]); }
    if (ta_n == N_OPCAO) {
        const int q = ta_f ? 5 : 14; const float h = ta_f ? 48 : 33;
        te(1, 20, 852, 154, TINTA, cabe(1, 20, f_("%s, %s a bola", ta_quem(ta_j), ta_f ? "com" : "sem"), 380));
        for (int i = 0; i < q; i++) { const float y = 186 + (float)i * h; const int s = i == ta_op; cx(852, y, 380, h - 1, s ? TINTA : BRANCO); te(1, 19, 868, y + (h - 20) / 2, s ? BRANCO : TINTA, ta_f ? O_COM[i] : i < 4 ? O_SEM[i] : cabe(1, 19, f_("Marca %s, %s", ta_num(!es_l, i - 3), ta_rival(i - 4)), 350)); }
    } else if (ta_pag == 0) {
        ta_linha(0, 150, 54, "Pronta", k->forma >= 0 ? fds_tatica_pronta(k->forma) : k->tem ? "Do seu jeito" : "A do time", 1);
        ta_linha(1, 206, 54, "Lugares com a bola", "Mover", 0); ta_linha(2, 262, 54, "Lugares sem a bola", "Mover", 0);
        ta_linha(3, 318, 54, "Sem a bola", "Copiar os de com a bola", 0);
        te(0, 18, 852, 392, CINZA, "Cada jogador pode ter um lugar quando"); te(0, 18, 852, 416, CINZA, "o time ataca e outro quando defende.");
    } else if (ta_pag == 1) {
        ta_linha(0, 150, 54, "Nome", cabe(1, 20, k->nome, 230), ta_k != 0);
        for (int i = 0; i < TA_CAMPOS; i++) ta_linha(1 + i, 206 + (float)i * 56, 54, ESTILO[i], ta_diz(i, ta_valor(k, i)), 1);
    } else for (int i = 0; i < 10; i++) {
        const float y = 146 + (float)i * 51; const int foco = ta_n && ta_lin == i;
        cx(852, y, 380, 50, foco ? 0x3A414AFF : BRANCO); te(1, 18, 864, y + 5, foco ? BRANCO : TINTA, cabe(1, 18, f_("%s  %s", ta_num(es_l, i + 1), ta_quem(i)), 356));
        for (int f = 0; f < 2; f++) { const float x = 858 + (float)f * 186; const int com = !f, s = foco && ta_f == com, o = k->ordem[com][i]; if (s) cx(x, y + 25, 182, 23, BRANCO); te(o ? 1 : 0, 16, x + 6, y + 28, s ? TINTA : foco ? 0xFFFFFFC0 : o ? TINTA : FRACO, cabe(o ? 1 : 0, 16, o ? ta_ordem(k, com, i) : com ? "Com: livre" : "Sem: livre", 172)); }
    }
    dicas(ta_n == N_LISTA ? k->mexida ? "V T\xC3\xA1tica|O Mudar|Q Com ou sem a bola|T Desfazer mudan\xC3\xA7" "as|X Voltar" : "V T\xC3\xA1tica|O Mudar|Q Com ou sem a bola|X Voltar"
        : ta_n == N_CAMPO ? ta_pega ? "V Mover|H Mover|O Soltar" : "V Jogador|H Jogador|O Pegar|Q Com ou sem a bola|X Pronto"
        : ta_n == N_OPCAO ? "V Ordem|O Escolher|X Voltar" : ta_pag == 2 ? "V Jogador|H Com ou sem a bola|O Escolher a ordem|L Outra p\xC3\xA1gina|X Pronto"
        : ta_pag == 1 ? "V Linha|H Mudar|L Outra p\xC3\xA1gina|X Pronto" : "V Linha|H Mudar|O Escolher|L Outra p\xC3\xA1gina|X Pronto");
}
#include "motor_tela.h"
static void ta_muda(FdsTatica *k) { k->mexida = 1; ta_mudou = 1; }
static void ta_abre_forma(FdsTatica *k) {       /* parte dos lugares de agora */
    for (int f = 0; f < 2; f++) if (!(k->tem >> f & 1)) { for (int i = 0; i < 10; i++) { int x, y; ta_casa(k, f, i, &x, &y); k->d[f][i * 2] = (uint8_t)x; k->d[f][i * 2 + 1] = (uint8_t)y; } k->tem |= (uint8_t)(1 << f); }
}
static void ta_trata(uint32_t b, int dx, int dy) {
    FdsTatica *k = ta_(); const int linhas[3] = { 4, 8, 10 };
    if (fds_motor_versao()) { mt_trata(b, dx, dy); return; }
    if (ta_n == N_LISTA) {
        if (b & B_X) { fds_som(0x505); T = ta_volta; }
        else if (b & B_O) { ta_n = N_PAINEL; ta_lin = 0; fds_som(0x504); }
        else if (b & B_QUAD) { ta_f = !ta_f; fds_som(0x50D); }
        else if (b & B_TRI && k->mexida) { fds_tatica_original(es_l, ta_k); fds_som(0x504); }
        else if (dy) { ta_k = bate(ta_k, dy, 9); fds_som(0x50D); }
    } else if (ta_n == N_CAMPO) {
        if (b & B_O) { ta_pega = !ta_pega; fds_som(ta_pega ? 0x504 : 0x505); }
        else if (b & B_X) { if (ta_pega) ta_pega = 0; else ta_n = N_PAINEL; fds_som(0x505); }
        else if (b & B_QUAD && !ta_pega) { ta_f = !ta_f; fds_som(0x50D); }
        else if ((dx || dy) && ta_pega) {
            uint8_t *c = &k->d[ta_f][ta_j * 2]; const int x = c[0] - dy, y = c[1] + dx * 2;
            c[0] = (uint8_t)(x < 9 ? 9 : x > 45 ? 45 : x); c[1] = (uint8_t)(y < 17 ? 17 : y > 87 ? 87 : y); k->forma = -1; ta_muda(k);
        } else if (dx || dy) {
            int x0, y0, m = -1; float melhor = 1e9f; ta_casa(k, ta_f, ta_j, &x0, &y0);
            for (int i = 0; i < 10; i++) {
                int x, y; float a, l, d; if (i == ta_j) continue;
                ta_casa(k, ta_f, i, &x, &y); a = (float)(dx ? (y - y0) * dx * 1.0 : (x0 - x) * dy * 2.5); l = (float)(dx ? (x - x0) * 2.5 : y - y0);
                if (a <= 0) continue;
                d = a + 2 * fabsf(l); if (d < melhor) { melhor = d; m = i; }
            }
            if (m >= 0) { ta_j = m; fds_som(0x50D); }
        }
    } else if (ta_n == N_OPCAO) {
        if (b & B_X) { ta_n = N_PAINEL; fds_som(0x505); }
        else if (b & B_O) { if (ta_op > 4) { k->ordem[0][ta_j] = TA_MARCA; k->marca[ta_j] = (uint8_t)(ta_op - 4); } else { k->ordem[ta_f][ta_j] = (uint8_t)ta_op; k->marca[ta_j] = 0; } ta_muda(k); ta_n = N_PAINEL; fds_som(0x504); }
        else if (dy) { ta_op = bate(ta_op, dy, ta_f ? 5 : 14); fds_som(0x50D); }
    } else {
        if (b & B_X) { ta_n = N_LISTA; if (ta_mudou) { fds_tatica_guarda(es_l); ta_mudou = 0; } fds_som(0x505); }
        else if (b & (B_L1 | B_R1)) { ta_pag = bate(ta_pag, b & B_R1 ? 1 : -1, 3); ta_lin = 0; ta_j = 0; fds_som(0x50D); }
        else if (dy) { ta_lin = bate(ta_lin, dy, linhas[ta_pag]); if (ta_pag == 2) ta_j = ta_lin; fds_som(0x50D); }
        else if (ta_pag == 0) {
            if (!ta_lin && dx) {        /* a do time, e depois as prontas */
                const int f = bate(k->forma + 1, dx, fds_tatica_prontas() + 1) - 1;
                k->forma = (int8_t)f; if (f < 0) k->tem = 0; else { fds_tatica_encaixa(es_l, f, k->d[0]); memcpy(k->d[1], k->d[0], 20); k->tem = 3; } ta_muda(k); fds_som(0x50D);
            } else if (b & B_O && (ta_lin == 1 || ta_lin == 2)) { ta_abre_forma(k); ta_f = ta_lin == 1; ta_pega = 0; ta_n = N_CAMPO; fds_som(0x504); }
            else if (b & B_O && ta_lin == 3) { ta_abre_forma(k); memcpy(k->d[0], k->d[1], 20); ta_f = 0; ta_muda(k); fds_som(0x504); }
        } else if (ta_pag == 1 && dx) {
            if (!ta_lin && ta_k) { int n = 0; while (n < QN && strcmp(NOMES[n], k->nome)) n++; n = n == QN ? 0 : bate(n, dx, QN); snprintf(k->nome, sizeof k->nome, "%s", NOMES[n]); ta_muda(k); fds_som(0x50D); }
            else if (ta_lin) { const FdsTaticaCampo *c = &fds_tatica_campo[ta_lin - 1]; int v = ta_valor(k, ta_lin - 1) + dx * c->passo; v = v < c->min ? c->min : v > c->max ? c->max : v; k->e[ta_lin - 1] = (int16_t)v; ta_muda(k); fds_som(0x50D); }
        } else if (ta_pag == 2) {
            if (dx) { ta_f = !ta_f; fds_som(0x50D); }
            else if (b & B_O) { ta_op = k->ordem[ta_f][ta_j]; if (!ta_f && ta_op == TA_MARCA) ta_op = 4 + k->marca[ta_j]; ta_n = N_OPCAO; fds_som(0x504); }
        }
    }
}
static void ta_abre(int l) { es_l = l; ta_volta = T == ESCALA ? ESCALA : FECHADA; ta_k = fds_tatica_ativa(l); ta_n = ta_pag = ta_lin = ta_j = ta_pega = ta_mudou = 0; ta_f = 1; mt_abre(); abre(TATICA); }
void fds_frente_taticas(void) { if ((fds_partida() || fds_nativo_antes()) && fds_fifa()) ta_abre(es_meu(0) ? 0 : 1); }
/* na partida, por dois segundos e meio: qual tática entrou */
int fds_frente_aviso(void) {
    const FdsTaticaAviso *a = fds_tatica_aviso(); const int t = a ? r8(TIMES + (uint32_t)a->time) : 0; uint32_t q; float e;
    if (!a) return 0;
    q = fds_quadro() - a->quando; e = q < 10 ? (float)q / 10 : q > 138 ? (float)(150 - q) / 12 : 1;
    tela_muda(0, (1 - e) * 24 - 74, 1, e); cx(48, 588, 392, 68, TINTA); cx(48, 588, 6, 68, cor_time(t, 0)); escudo(t, 66, 598, 48);
    te(0, 16, 126, 597, 0xFFFFFFB0, "T\xC3\xA1tica"); te(1, 24, 126, 617, BRANCO, cabe(1, 24, a->texto[0] ? a->texto : !a->qual ? "Inicial" : fds_motor_versao() ? fds_motor_plano(a->time, a->qual)->nome : fds_tatica(a->time, a->qual)->nome, 250));
    if (a->qual) ta_setas(396, 606, fds_tatica_seta[a->qual], BRANCO);
    tela_muda(0, 0, 1, 1); return 1;
}
