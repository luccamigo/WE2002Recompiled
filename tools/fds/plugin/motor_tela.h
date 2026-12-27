/* Tela do motor tático: parte de frente.c, com o que taticas_tela.h já tem. Três jeitos de mexer no mesmo plano (motor.h):
 * simples, avançada e auxiliar técnico. À esquerda a inicial e os oito atalhos, no meio o campo, à direita as linhas.
 *
 * Cada página é uma função só. mt_pagina roda três vezes: para contar as linhas, para desenhar e para tratar o controle;
 * u_ devolve o que o jogador fez na linha em foco (-1 e 1 = setas, 2 = O, 3 = triângulo) e 0 no resto. */
#include "motor_ia.h"
enum { PG_SIMPLES, PG_AVANCADA, PG_AUXILIAR, PG_LUGARES, PG_JOGADORES, PG_JOGADOR, PG_TROCA, PG_ATAQUE, PG_DEFESA, PG_PRESSAO, PG_TRANSICAO, PG_REGRAS, PG_REGRA, PG_PAPEIS, PG_PAPEL, PG_COLECAO, PG_GUARDADO, PG_N };
enum { U_CONTA, U_DESENHA, U_TRATA };
enum { U_SETAS = 1, U_TITULO = 2, U_APAGADA = 4, U_VERDE = 8 };
enum { ES_LISTA, ES_LINHAS, ES_CAMPO, ES_NOME };
#define SETAS_(r) ((r) == 1 || (r) == -1)
static struct { int modo, n, foco, b, dx; float x, w, y, topo, alto, cabe, fy, fh; const char *dica, *extra; } ui;
static int mt_e, mt_f = MF_PROGRIDE, mt_vale, mt_pilha[8], mt_nivel, mt_foco[PG_N], mt_j, mt_regra, mt_papel, mt_gua, mt_copia, mt_nome_de, mt_cur, mt_certeza; static char mt_nome_b[28]; static float mt_topo[PG_N];
enum { SUJO_PLANO = 1, SUJO_REGRA = 2, SUJO_SETA = 4, SUJO_PAPEL = 8, SUJO_COLECAO = 16 };

static MotorPlano *mp_(void) { return fds_motor_plano(es_l, ta_k); }
static int mt_pg(void) { return mt_pilha[mt_nivel]; }
static void mt_vai(int pg) { if (mt_nivel < 7) { mt_pilha[++mt_nivel] = pg; mt_foco[pg] = 0; mt_topo[pg] = 0; mt_certeza = 0; fds_som(0x504); } }
static void mt_guarda(void) {
    if (ta_mudou & SUJO_PLANO) fds_motor_guarda(es_l, ta_k);
    if (ta_mudou & SUJO_REGRA) fds_motor_guarda(es_l, 0);
    if ((ta_mudou & (SUJO_SETA | SUJO_PLANO | SUJO_REGRA)) == SUJO_SETA) fds_motor_guarda(es_l, -1);
    if (ta_mudou & SUJO_PAPEL) fds_motor_guarda_papeis();
    if (ta_mudou & SUJO_COLECAO) fds_motor_guarda_colecao();
    ta_mudou = 0;
}
static void mt_mudou(void) { MotorPlano *p = mp_(); p->avancada = 1; p->mexida = 1; ta_mudou |= SUJO_PLANO; fds_som(0x50D); }
static int mt_com(int f) { return f == MF_SAIDA || f == MF_PROGRIDE || f == MF_ATAQUE || f == MF_GANHOU; }
static int mt_entra(int f) { return f == mt_f || mt_vale == 2 || (mt_vale == 1 && mt_com(f) == mt_com(mt_f)); }
#define FASES(f) for (int f = 0; f < MF_N; f++) if (mt_entra(f))

/* ---- linhas ---- */
static void mt_texto(float x, float y, float w, int linhas, float tam, float passo, Cor c, const char *s) {     /* quebra em palavras */
    char b[160];
    while (*s && linhas--) {
        size_t n = 0, ult = 0;
        while (s[n] && n < sizeof b - 4) { size_t k = n + 1; while (s[k] && s[k] != ' ') k++; if (k >= sizeof b - 4) break; memcpy(b, s, k); b[k] = 0; if (n && tela_largura(0, tam, b) > w) break; ult = n = k; }
        if (!ult) ult = strlen(s) < 100 ? strlen(s) : 100;
        memcpy(b, s, ult); b[ult] = 0; if (!linhas && s[ult]) strcat(b, "\xE2\x80\xA6");
        te(0, tam, x, y, c, cabe(0, tam, b, w)); y += passo; s += ult; while (*s == ' ') s++;
    }
}
static char mt_diz[120];                /* a linha escolhida, para os testes */
static int u_sub(const char *a, const char *v, int tipo, const char *dica, const char *sub) {
    const int titulo = tipo & U_TITULO, i = titulo ? -1 : ui.n++, foco = i >= 0 && i == ui.foco && mt_e == ES_LINHAS; const float h = titulo ? 34 : sub ? 66 : 46, y = ui.y; const Cor c = foco ? BRANCO : tipo & U_APAGADA ? FRACO : tipo & U_VERDE ? 0x1C7A45FF : TINTA;
    ui.y += h;
    if (i >= 0 && i == ui.foco) { ui.fy = y; ui.fh = h; if (ui.modo == U_DESENHA) { ui.dica = dica; snprintf(mt_diz, sizeof mt_diz, "%s|%s", a, v ? v : ""); } if (ui.modo == U_TRATA) { ui.foco = -2 - i; return ui.dx ? ui.dx : ui.b & B_O ? 2 : ui.b & B_TRI ? 3 : 0; } }
    if (ui.modo != U_DESENHA || y + h < ui.topo || y > ui.topo + ui.cabe) return 0;
    {
        const float yy = ui.alto + y - ui.topo; float x = ui.x + 14, lv;
        if (titulo) { te(1, 17, ui.x, yy + 12, CINZA, a); return 0; }
        cx(ui.x, yy, ui.w, h - 1, foco ? TINTA : BRANCO);
        v = v ? cabe(1, 19, v, *a ? ui.w * .62f : ui.w - 60) : ""; lv = tela_largura(1, 19, v);
        te(tipo & U_VERDE || sub ? 1 : 0, 19, x, yy + (sub ? 9 : 13), foco ? 0xFFFFFFD8 : tipo & (U_APAGADA | U_VERDE) ? c : sub ? TINTA : CINZA, cabe(sub ? 1 : 0, 19, a, ui.w - lv - 50 - (tipo & U_SETAS ? 30.f : 0)));
        if (tipo & U_SETAS && foco) { tri(ui.x + ui.w - 26, yy + 16, 14, 1, BRANCO); td(1, 19, ui.x + ui.w - 34, yy + 13, c, v); tri(ui.x + ui.w - 34 - lv - 22, yy + 16, 14, 3, BRANCO); }
        else td(1, 19, ui.x + ui.w - 14, yy + (sub ? 9 : 13), c, v);
        if (sub) te(0, 17, x, yy + 37, foco ? 0xFFFFFFC0 : CINZA, cabe(0, 17, sub, ui.w - 28));
    }
    return 0;
}
static int u_(const char *a, const char *v, int tipo, const char *dica) { return u_sub(a, v, tipo, dica, NULL); }
static void u_titulo(const char *a) { u_(a, NULL, U_TITULO, NULL); }
static int u_num(int v, int d, int min, int max, int passo) { v = v % passo && passo >= 5 ? d > 0 ? v + passo - v % passo : v - v % passo : v + d * passo; /* cai sempre em número redondo */ return v < min ? min : v > max ? max : v; }
static int u_marca(const char *a, int on, const char *dica) { const int r = u_(a, on ? "Sim" : "N\xC3\xA3o", U_SETAS, dica); return r == 2 || SETAS_(r); }

/* ---- textos ---- */
static const char *const FASE_C[MF_N] = { "Sa\xC3\xAD" "da", "Avan\xC3\xA7o", "Ataque", "Perdeu", "Defesa", "Ganhou" };
static const char *const FASE_D[MF_N] = { "A bola est\xC3\xA1 no nosso campo e o time come\xC3\xA7" "a a jogada.", "O time avan\xC3\xA7" "a pelo meio do campo.", "A bola chegou perto da \xC3\xA1rea deles.", "Os primeiros segundos depois de perder a bola.", "Eles t\xC3\xAAm a bola e o time est\xC3\xA1 arrumado.", "Os primeiros segundos depois de ganhar a bola." };
static const char *const VALE[3] = { "S\xC3\xB3 nesta fase", "Com a bola ou sem", "Todas as fases" };
static const char *const ORDEM_D[7] = { "Nunca", "Evita", "Quase n\xC3\xA3o", "O papel decide", "Se der", "De prefer\xC3\xAAncia", "Sempre" };
static const char *const GANHOU_D[5] = { "Contra-atacar", "Acelerar", "Guardar a bola", "Usar a sobra", "Reorganizar" };
static const char *const PERDEU_D[5] = { "Pressionar j\xC3\xA1", "Voltar", "Proteger o gol", "Fechar o meio", "Retardar" };
static const char *const MC_D[MC_N] = {
    "O quanto o time abre at\xC3\xA9 as laterais.", "O quanto as linhas ficam perto umas das outras.", "Onde fica a \xC3\xBAltima linha: baixo protege, alto espreme o campo.", "O quanto o time sai para tomar a bola.",
    "Baixo segura a bola, alto joga em poucos toques.", "O quanto a bola procura o gol em vez do lado.", "Aceita passe dif\xC3\xAD" "cil para ganhar campo.", "O quanto cada um pode fugir do combinado para criar.", "Quantos sobem para perto da \xC3\xA1rea.", "O quanto a defesa cuida da bola nas costas.",
    "Preferir sair tocando desde o goleiro.", "Preferir a bola longa para o ataque.", "Preferir jogar por dentro.", "Preferir jogar pelas pontas.", "Trocar a bola de lado quando o outro est\xC3\xA1 livre.", "Lan\xC3\xA7" "ar para quem corre nas costas da zaga.", "Procurar quem est\xC3\xA1 entre a defesa e o meio deles.", "Carregar e driblar quando houver espa\xC3\xA7o.",
    "Por zona guarda o lugar, individual segue o jogador, mista junta as duas.", "Entrega o marcado ao companheiro mais perto, em vez de segui-lo.", "O quanto os outros cobrem quem saiu do lugar.", "Dois em cima de quem tem a bola perto da lateral.", "At\xC3\xA9 onde o marcador vai atr\xC3\xA1s do dele.", "O quanto se cola no marcado, em d\xC3\xA9" "cimos de metro.", "O quanto entra no lance em vez de esperar.", "Alto empurra o advers\xC3\xA1rio para a lateral, baixo para o meio.",
    "Quantos participam ao mesmo tempo.", "Depois disso, quem pressionou volta para o lugar.", "Deixa um lado aberto e fecha quando a bola entra.", "Quem n\xC3\xA3o pressiona corta os passes perto da bola.",
    "A primeira escolha do time neste momento.", "Depois disso o jogo volta para a fase normal.", "Quantos largam o lugar por causa dela." };
static const char *const MP_D[MP_N] = { "Fica mais \xC3\xA0 frente do lugar dele.", "Corre para as costas da zaga.", "Fica aberto, perto da lateral.", "Aparece perto de quem tem a bola.", "Recebe entre a defesa e o meio deles.", "Passa por fora de quem tem a bola.", "Tenta o passe dif\xC3\xAD" "cil.", "Procura quem est\xC3\xA1 longe.", "Parte para cima.", "Finaliza quando pode.", "P\xC3\xB5" "e a bola na \xC3\xA1rea.",
    "Sai para tomar a bola.", "Tapa o buraco de quem saiu.", "Cola no advers\xC3\xA1rio.", "Volta quando o time perde a bola.", "Larga o lugar para ca\xC3\xA7" "ar a bola." };
static const char *const MO_D[MO_N] = { "Jogar mais \xC3\xA0 frente do lugar.", "Ficar perto da lateral.", "Correr nas costas da zaga.", "Buscar o jogo perto da bola.", "Sair para tomar a bola.", "Tapar o buraco de quem saiu.", "Partir para cima com a bola.", "Finalizar quando puder.", "Tentar o passe dif\xC3\xAD" "cil.", "Seguir o marcado para longe do lugar." };
static const char *const MR_C[MR_N] = { "Nenhuma", "Perdendo por", "Ganhando por", "Empatado", "Depois do minuto", "Expulsos nossos", "Expulsos deles", "Na fase", "Eles pressionam alto", "Eles sobem a linha", "Eles se fecham", "F\xC3\xB4lego abaixo de", "Antes do minuto" };
static const char *const MA_C[MA_N] = { "Nada", "Mentalidade", "Trocar o estilo", "Usar um plano", "Uma instru\xC3\xA7\xC3\xA3o" };
static const char *mc_diz(int f, int k, int v) {
    if (k == MC_APOS) return f == MF_GANHOU ? GANHOU_D[v % 5] : PERDEU_D[v % 5];
    if (motor_mc[k].diz) return motor_mc[k].diz[v];
    if (k == MC_PERSEGUE) return f_("%d m", v);
    if (k == MC_DISTANCIA) return f_("%d,%d m", v / 10, v % 10);
    if (k == MC_TEMPO || k == MC_TDURA) return f_("%d s", v);
    return f_("%d", v);
}
static const char *mt_grupo(int g) { char o[8]; int n = 0; for (int j = 0; j < 4; j++) if (g >> j & 1) { if (n) o[n++] = ' '; o[n++] = (char)('A' + j); } o[n] = 0; return n ? f_("%s", o) : "Qualquer um livre"; }
static int mt_fora(int i) { return fds_escala_fora(es_l, i + 1); }

/* ---- pedaços de página ---- */
static void mt_fase_linha(void) {       /* em que fase se mexe, e até onde a mudança vale */
    int r = u_("Fase", motor_fase_nome[mt_f], U_SETAS, FASE_D[mt_f]); if (SETAS_(r)) { mt_f = bate(mt_f, r, MF_N); fds_som(0x50D); }
    r = u_("Mudar em", mt_vale == 1 ? mt_com(mt_f) ? "Fases com a bola" : "Fases sem a bola" : VALE[mt_vale], U_SETAS, "At\xC3\xA9 onde vale cada mudan\xC3\xA7" "a que voc\xC3\xAA fizer aqui."); if (SETAS_(r)) { mt_vale = bate(mt_vale, r, 3); fds_som(0x50D); }
}
static void mt_coletiva(int k) {
    MotorFase *q = &mp_()->f[mt_f]; const int v = q->c[k], n = q->nivel[k], r = u_(motor_mc[k].nome, f_("%s%s", mc_diz(mt_f, k, v), n == MI_OBRIGA ? ", sempre" : n ? "" : ", se der"), U_SETAS, MC_D[k]);
    if (ui.dica == MC_D[k]) ui.extra = f_("Tri\xC3\xA2ngulo muda o rigor. Agora: %s.", n == MI_OBRIGA ? "obrigat\xC3\xB3ria" : n ? "preferencial" : "livre");
    if (SETAS_(r)) { const int nv = u_num(v, r, motor_mc[k].min, motor_mc[k].max, motor_mc[k].passo); FASES(f) mp_()->f[f].c[k] = (uint8_t)nv; mt_mudou(); }
    else if (r == 3) { FASES(f) mp_()->f[f].nivel[k] = (uint8_t)((n + 1) % 3); mt_mudou(); }
}
static void mt_bits(const char *const *nome, int n, size_t onde, const char *dica) { for (int i = 0; i < n; i++) { const int on = *((uint8_t *)&mp_()->f[mt_f] + onde) >> i & 1; if (u_marca(nome[i], on, dica)) { FASES(f) { uint8_t *d = (uint8_t *)&mp_()->f[f] + onde; *d = (uint8_t)(on ? *d & ~(1 << i) : *d | 1 << i); } mt_mudou(); } } }
static void mt_nome_abre(int de, const char *s) {       /* escreve com o controle: só letras sem acento, números e espaço */
    static const char base[] = "AAAAAAACEEEEIIIIDNOOOOO/OUUUUYPSaaaaaaaceeeeiiiidnooooo/ouuuuypy"; int n = 0;
    for (; *s && n < 23; s++) { char c = (uint8_t)*s == 0xC3 && s[1] ? base[(uint8_t)*++s & 63] : *s; if (!(c & 0x80)) mt_nome_b[n++] = c; }
    mt_nome_b[n] = 0; mt_nome_de = de; mt_cur = n ? n - 1 : 0; if (!n) strcpy(mt_nome_b, "A"); mt_e = ES_NOME; fds_som(0x504);
}
static void mt_nome_linha(int de, char *nome, size_t cap) {
    const int r = u_("Nome", nome, U_SETAS, "Escolha um nome pronto com as setas, ou aperte O para escrever o seu.");
    if (r == 2) mt_nome_abre(de, nome);
    else if (SETAS_(r) && de == 1) { int n = 0; while (n < QN && strcmp(NOMES[n], nome)) n++; n = n == QN ? 0 : bate(n, r, QN); snprintf(nome, cap, "%s", NOMES[n]); mp_()->mexida = 1; ta_mudou |= SUJO_PLANO; fds_som(0x50D); }
}
static void mt_escala(void) { mt_guarda(); if (ta_volta != ESCALA) { es_n = 23; es_nf = fds_forma_quantas(); volta_t = TATICA; } es_i = 0; es_m = -1; *es_msg = 0; T = ESCALA; ani = 14; fds_som(0x504); }
/* o que a seta faz: um plano inteiro ou um ajuste por cima do que está em campo. Devolve 1 se é um plano */
static int mt_seta(void) {
    MotorAtalho *a; int r; if (!ta_k) return 1;
    a = fds_motor_seta(es_l, ta_k);
    r = u_("Este atalho", motor_atalho_nome[a->tipo], U_SETAS, "Uma seta pode trocar o plano inteiro ou s\xC3\xB3 ajustar o que est\xC3\xA1 em campo.");
    if (SETAS_(r)) { static const MotorAtalho novo[MT_N] = { { 0 }, { MT_MENTAL, 0, 1, 0 }, { MT_PRESSAO, 0, 25, 0 }, { MT_POSICIONA, 0, 0, 0 }, { MT_RAPIDA, 0, 0, 0 }, { MT_TEMPORARIA, 4, 0, 4 } }; *a = novo[bate(a->tipo, r, MT_N)]; ta_mudou |= SUJO_SETA; fds_som(0x50D); return a->tipo == MT_PLANO; }
    if (a->tipo == MT_PLANO) return 1;
#define MUDA(e) { e; ta_mudou |= SUJO_SETA; fds_som(0x50D); }
    if (a->tipo == MT_MENTAL) { r = u_("Mudan\xC3\xA7" "a", f_("%+d", a->b), U_SETAS, "Um passo a mais ou a menos na mentalidade. Repetir o atalho desfaz."); if (SETAS_(r)) MUDA({ int v = a->b + r; if (!v) v = r; a->b = (int8_t)(v > 2 ? 2 : v < -2 ? -2 : v); }) }
    if (a->tipo == MT_PRESSAO) { r = u_("Mudan\xC3\xA7" "a", f_("%+d", a->b), U_SETAS, "Pressionar mais ou menos. Repetir o atalho desfaz."); if (SETAS_(r)) MUDA({ int v = a->b + r * 5; if (!v) v = r * 5; a->b = (int8_t)(v > 60 ? 60 : v < -60 ? -60 : v); }) }
    if (a->tipo == MT_POSICIONA) { r = u_("Movimenta\xC3\xA7\xC3\xA3o", motor_liberdade_nome[a->a], U_SETAS, "Quem pode trocar de lugar enquanto o atalho estiver ligado."); if (SETAS_(r)) MUDA(a->a = (uint8_t)bate(a->a, r, 3)) }
    if (a->tipo >= MT_RAPIDA) { r = u_("Instru\xC3\xA7\xC3\xA3o", motor_rapidas[a->a].nome, U_SETAS, a->tipo == MT_RAPIDA ? "Vale at\xC3\xA9 voc\xC3\xAA repetir o atalho." : "Desliga sozinha depois do tempo."); if (SETAS_(r)) MUDA(a->a = (uint8_t)bate(a->a, r, MOTOR_RAPIDAS)) }
    if (a->tipo == MT_TEMPORARIA) { r = u_("Dura", f_("%d s", a->seg * 5), U_SETAS, "Tempo de bola rolando."); if (SETAS_(r)) MUDA(a->seg = (uint8_t)u_num(a->seg, r, 2, 60, 1)) }
#undef MUDA
    return 0;
}
static void mt_campo_agora(void) {
    if (fds_tatica_ativa(es_l) == ta_k) return;
    if (u_("P\xC3\xB4r em campo agora", "", U_VERDE, "O mesmo que usar o atalho na partida.") == 2) { mt_guarda(); fds_tatica_poe(es_l, ta_k, 0); fds_som(0x504); }
}

/* ---- páginas ---- */
static void pg_simples(void) {
    MotorPlano *p = mp_(), q = *p; int r, mudou = 0;
    if (!mt_seta()) return;
    mt_campo_agora(); mt_nome_linha(1, p->nome, sizeof p->nome);
    r = u_("Forma\xC3\xA7\xC3\xA3o", p->forma < motor_formas() ? motor_forma_nome(p->forma) : "Do seu jeito", U_SETAS, "Cada um vai para o lugar mais perto de onde j\xC3\xA1 joga.");
    if (SETAS_(r)) { q.forma = (uint8_t)bate(p->forma < motor_formas() ? p->forma : r > 0 ? -1 : 0, r, motor_formas()); motor_forma_encaixa(p->casa[0], q.forma, q.casa[0]); memcpy(q.casa[1], q.casa[0], 20); mudou = 1; }
    r = u_("Estilo", motor_estilo_nome(p->estilo), U_SETAS, "Como o time joga com a bola, sem ela e nas viradas de posse."); if (SETAS_(r)) { q.estilo = (uint8_t)bate(p->estilo, r, motor_estilos()); mudou = 1; }
    r = u_("Mentalidade", motor_mental_nome[p->mentalidade], U_SETAS, "Quanto o time se arrisca para atacar."); if (SETAS_(r)) { q.mentalidade = (uint8_t)u_num(p->mentalidade, r, 0, 4, 1); mudou = 1; }
    r = u_("Press\xC3\xA3o", f_("%d", p->pressao), U_SETAS, "0 espera atr\xC3\xA1s, 100 sufoca. Pressionar cansa."); if (SETAS_(r)) { q.pressao = (uint8_t)u_num(p->pressao, r, 0, 100, 5); mudou = 1; }
    r = u_("Movimenta\xC3\xA7\xC3\xA3o", motor_liberdade_nome[p->liberdade], U_SETAS, p->liberdade == 0 ? "Cada um guarda o seu lugar." : p->liberdade == 1 ? "Quem \xC3\xA9 da frente troca de lugar, quem \xC3\xA9 de tr\xC3\xA1s guarda o seu." : "Os jogadores trocam de lugar entre si."); if (SETAS_(r)) { q.liberdade = (uint8_t)bate(p->liberdade, r, 3); mudou = 1; }
    if (mudou) { motor_plano_simples(p, &q); p->mexida = 1; ta_mudou |= SUJO_PLANO; fds_som(0x50D); }
    if (u_("Escala\xC3\xA7\xC3\xA3o", "Abrir", 0, "Titulares, banco e trocas.") == 2) { mt_escala(); return; }
    if (u_("T\xC3\xA1ticas guardadas", "Abrir", 0, "Guarde esta t\xC3\xA1tica ou use uma que j\xC3\xA1 guardou.") == 2) { mt_vai(PG_COLECAO); return; }
    r = u_("Ajuda aos companheiros", f_("%d", fds_motor_companheiros), U_SETAS, "Qualidade das decis\xC3\xB5" "es de quem voc\xC3\xAA n\xC3\xA3o controla. N\xC3\xA3o muda a for\xC3\xA7" "a de ningu\xC3\xA9m, nem depende da dificuldade."); if (SETAS_(r)) { fds_motor_ajuda(fds_motor_companheiros + r * 5); fds_som(0x50D); }
    if (p->avancada && u_sub("Voltar ao autom\xC3\xA1tico", mt_certeza ? "Aperte de novo" : "", 0, "Apaga os ajustes finos e deixa s\xC3\xB3 as escolhas desta tela.", "H\xC3\xA1 ajustes da tela avan\xC3\xA7" "ada valendo") == 2) {
        if (!mt_certeza) { mt_certeza = 1; fds_som(0x504); } else { MotorRegra g[MOTOR_REGRAS]; memcpy(g, p->r, sizeof g); motor_plano_gera(p); memcpy(p->r, g, sizeof g); p->mexida = 1; mt_certeza = 0; ta_mudou |= SUJO_PLANO; fds_som(0x504); } }
}
static void pg_avancada(void) {
    static const struct { int pg; const char *nome, *dica; } S_[] = {
        { PG_LUGARES, "Lugares em campo", "Um desenho para cada fase, livre ou pronto." }, { PG_JOGADORES, "Jogadores", "Papel, liberdade, trocas, ordens e marca\xC3\xA7\xC3\xA3o de cada um." },
        { PG_ATAQUE, "Com a bola", "Como o time constr\xC3\xB3i e ataca." }, { PG_DEFESA, "Sem a bola", "Linha, marca\xC3\xA7\xC3\xA3o, cobertura e dobra." }, { PG_PRESSAO, "Press\xC3\xA3o", "Onde, quando, quantos e at\xC3\xA9 quando." },
        { PG_TRANSICAO, "Viradas de posse", "O que fazer logo depois de ganhar ou perder a bola." }, { PG_REGRAS, "Mudan\xC3\xA7" "as autom\xC3\xA1ticas", "Se acontecer isto, o time faz aquilo." }, { PG_PAPEIS, "Pap\xC3\xA9is", "Crie os seus, para usar em qualquer jogador." }, { PG_COLECAO, "T\xC3\xA1ticas guardadas", "Guarde esta t\xC3\xA1tica ou use uma que j\xC3\xA1 guardou." } };
    if (!mt_seta()) return;
    mt_campo_agora(); mt_nome_linha(1, mp_()->nome, sizeof mp_()->nome);
    for (int i = 0; i < (int)(sizeof S_ / sizeof *S_); i++) if (u_(S_[i].nome, "Abrir", 0, S_[i].dica) == 2) {
        if (S_[i].pg == PG_TRANSICAO && mt_f != MF_PERDEU && mt_f != MF_GANHOU) mt_f = mt_com(mt_f) ? MF_GANHOU : MF_PERDEU;
        if ((S_[i].pg == PG_PRESSAO || S_[i].pg == PG_DEFESA) && mt_com(mt_f)) mt_f = MF_DEFESA;
        if (S_[i].pg == PG_ATAQUE && !mt_com(mt_f)) mt_f = MF_PROGRIDE;
        mt_vai(S_[i].pg); return; }
}
static void pg_lugares(void) {
    MotorPlano *p = mp_(); int r; static int forma;
    mt_fase_linha();
    if (u_("Mover no campo", "Abrir", 0, "Escolha o jogador, aperte O e leve para onde quiser.") == 2) { mt_e = ES_CAMPO; ta_pega = 0; fds_som(0x504); return; }
    r = u_("Desenho pronto", motor_forma_nome(forma), U_SETAS, "Setas escolhem, O usa este desenho.");
    if (SETAS_(r)) { forma = bate(forma, r, motor_formas()); fds_som(0x50D); }
    else if (r == 2) { uint8_t c[20]; FASES(f) { for (int i = 0; i < 10; i++) { c[i * 2] = (uint8_t)(9 + p->f[f].x[i] * 36 / 100); c[i * 2 + 1] = p->f[f].y[i]; } motor_forma_encaixa(c, forma, c); motor_fase_lugares(&p->f[f], f, c); } mt_mudou(); }
    r = u_("Copiar lugares de", motor_fase_nome[mt_copia], U_SETAS, "Setas escolhem a outra fase, O copia.");
    if (SETAS_(r)) { mt_copia = bate(mt_copia, r, MF_N); fds_som(0x50D); }
    else if (r == 2) { FASES(f) if (f != mt_copia) { memcpy(p->f[f].x, p->f[mt_copia].x, 10); memcpy(p->f[f].y, p->f[mt_copia].y, 10); } mt_mudou(); }
    if (u_("Copiar a fase inteira", motor_fase_nome[mt_copia], 0, "Lugares, pap\xC3\xA9is, instru\xC3\xA7\xC3\xB5" "es e ordens da fase escolhida acima.") == 2) { FASES(f) if (f != mt_copia) p->f[f] = p->f[mt_copia]; mt_mudou(); }
    if (u_("Voltar ao autom\xC3\xA1tico", "", 0, "Os lugares que saem da forma\xC3\xA7\xC3\xA3o do plano.") == 2) { FASES(f) motor_fase_lugares(&p->f[f], f, p->casa[mt_com(f)]); mt_mudou(); }
}
static int mt_papel_muda(int de, int d, int gol) { for (int i = 0; i < MOTOR_PAPEIS; i++) { de = bate(de, d, MOTOR_PAPEIS); if (motor_papeis[de].nome[0] && (gol ? de < 2 || de >= MOTOR_PAPEIS_PRONTOS : de >= 2)) break; } return de; }
static void pg_jogadores(void) {
    mt_fase_linha(); u_titulo("As setas mudam o papel, O abre o resto");
    for (int i = -1; i < 10; i++) {
        MotorFase *k = &mp_()->f[mt_f]; const int r = u_(f_("%s  %s", ta_num(es_l, i + 1), i < 0 ? es_nome(r8(TIMES + (uint32_t)es_l), fds_escala(es_l, 0)) : ta_quem(i)), motor_papeis[k->papel[i + 1]].nome, U_SETAS, i < 0 ? "O goleiro s\xC3\xB3 tem papel." : k->livre[i] ? "Livre: pode trocar de lugar com outro livre." : "Posicional: ningu\xC3\xA9m toma o lugar dele.");
        if (ui.modo != U_CONTA && i >= 0 && ui.n - 3 == i + 1 && (ui.foco == ui.n - 1 || ui.foco == -1 - ui.n)) mt_j = i;
        if (SETAS_(r)) { const int v = mt_papel_muda(k->papel[i + 1], r, i < 0); FASES(f) mp_()->f[f].papel[i + 1] = (uint8_t)v; mt_mudou(); }
        else if (r == 2 && i >= 0) { mt_j = i; mt_vai(PG_JOGADOR); return; }
    }
}
static void pg_jogador(void) {
    MotorFase *k = &mp_()->f[mt_f]; const int i = mt_j; int r;
    mt_fase_linha(); u_titulo(f_("%s  %s", ta_num(es_l, i + 1), ta_quem(i)));
    r = u_("Papel", motor_papeis[k->papel[i + 1]].nome, U_SETAS, "O que ele procura fazer. Cada fase pode ter um papel diferente."); if (SETAS_(r)) { const int v = mt_papel_muda(k->papel[i + 1], r, 0); FASES(f) mp_()->f[f].papel[i + 1] = (uint8_t)v; mt_mudou(); }
    if ((r = u_("Lugar", k->livre[i] ? "Aposicional" : "Posicional", U_SETAS, k->livre[i] ? "Pode trocar de lugar com outro aposicional." : "Volta sempre para o lugar dele, e ningu\xC3\xA9m o tira de l\xC3\xA1.")) == 2 || SETAS_(r)) { const int v = !k->livre[i]; FASES(f) mp_()->f[f].livre[i] = (uint8_t)v; mt_mudou(); }
    r = u_("Grupo de troca", mt_grupo(k->grupo[i]), U_SETAS | (k->livre[i] ? 0 : U_APAGADA), "S\xC3\xB3 troca com quem divide um grupo com ele. A, B, C e D podem somar."); if (SETAS_(r)) { const int v = bate(k->grupo[i], r, 16); FASES(f) mp_()->f[f].grupo[i] = (uint8_t)v; mt_mudou(); }
    { const int m = k->troca[i][0] | k->troca[i][1] << 8; int n = 0; for (int j = 0; j < 10; j++) n += m >> j & 1; if (u_("Troca com", m ? f_("%d escolhido%s", n, n > 1 ? "s" : "") : "Segue os grupos", k->livre[i] ? 0 : U_APAGADA, k->livre[i] ? "Aperte O para escolher um por um." : "Primeiro mude o Lugar dele para aposicional.") == 2 && k->livre[i]) { mt_vai(PG_TROCA); return; } }
    r = u_("Marca", k->alvo[i] > 10 ? "Ningu\xC3\xA9m em especial" : !k->alvo[i] ? "Goleiro" : ta_rival(k->alvo[i] - 1), U_SETAS, "Marca\xC3\xA7\xC3\xA3o individual, mesmo com o time marcando por zona."); if (SETAS_(r)) { const int e = k->alvo[i] > 10 || !k->alvo[i] ? 0 : k->alvo[i], v = bate(e, r, 11); FASES(f) mp_()->f[f].alvo[i] = (uint8_t)(v ? v : 255); mt_mudou(); }
    u_titulo("Ordens s\xC3\xB3 para ele");
    for (int o = 0; o < MO_N; o++) { const int v = k->ordem[i][o]; r = u_(motor_mo[o].nome, ORDEM_D[v + 3], U_SETAS | (v ? 0 : U_APAGADA), MO_D[o]); if (SETAS_(r)) { const int nv = u_num(v, r, -3, 3, 1); FASES(f) mp_()->f[f].ordem[i][o] = (int8_t)nv; mt_mudou(); } }
}
static void pg_troca(void) {
    MotorFase *k = &mp_()->f[mt_f]; const int i = mt_j; int m = k->troca[i][0] | k->troca[i][1] << 8, era = m;
    u_titulo(f_("%s troca de lugar com", ta_quem(i)));
    if (u_("Seguir os grupos", m ? "" : "Em uso", 0, "Desfaz a lista abaixo.") == 2) m = 0;
    for (int j = 0; j < 10; j++) if (j != i && u_marca(f_("%s  %s", ta_num(es_l, j + 1), ta_quem(j)), m >> j & 1, k->livre[j] ? motor_pode_trocar(k, i, j) ? "Os dois podem trocar de lugar agora." : "Um dos dois ainda n\xC3\xA3o aceita esta troca." : "Ele \xC3\xA9 posicional: n\xC3\xA3o troca com ningu\xC3\xA9m at\xC3\xA9 voc\xC3\xAA o soltar.")) m ^= 1 << j;
    if (m != era) { FASES(f) { mp_()->f[f].troca[i][0] = (uint8_t)m; mp_()->f[f].troca[i][1] = (uint8_t)(m >> 8); } mt_mudou(); }
}
static void pg_lista(int a, int b) { for (int k = a; k <= b; k++) mt_coletiva(k); }
static void pg_ataque(void) { mt_fase_linha(); u_titulo("O time"); mt_coletiva(MC_AMPLITUDE); pg_lista(MC_RITMO, MC_PARTICIPA); mt_coletiva(MC_LINHA); mt_coletiva(MC_COMPACTA); u_titulo("Por onde a bola vai"); pg_lista(MC_CURTA, MC_CONDUZ); }
static void pg_defesa(void) { mt_fase_linha(); u_titulo("As linhas"); mt_coletiva(MC_LINHA); mt_coletiva(MC_COMPACTA); mt_coletiva(MC_AMPLITUDE); mt_coletiva(MC_PROTEGE); u_titulo("Marca\xC3\xA7\xC3\xA3o"); pg_lista(MC_MARCACAO, MC_ORIENTA); }
static void pg_pressao(void) {
    static const char *const T_[3] = { "Perto do nosso gol", "No meio-campo", "Perto do gol deles" }, *const L_[8] = { "N\xC3\xA3o", "Esquerda", "Meio", "Esquerda e meio", "Direita", "Os dois lados", "Meio e direita", "Toda a largura" };
    mt_fase_linha(); mt_coletiva(MC_PRESSAO); pg_lista(MC_QUANTOS, MC_FECHA); u_titulo("Onde pressiona");
    for (int t = 2; t >= 0; t--) { const MotorFase *k = &mp_()->f[mt_f]; const int z = k->zonas[0] | k->zonas[1] << 8, r = u_(T_[t], L_[z >> t * 3 & 7], U_SETAS, "O campo mostra as partes escolhidas."); if (SETAS_(r)) { const int v = bate(z >> t * 3 & 7, r, 8); FASES(f) { int w = mp_()->f[f].zonas[0] | mp_()->f[f].zonas[1] << 8; w = (w & ~(7 << t * 3)) | v << t * 3; mp_()->f[f].zonas[0] = (uint8_t)w; mp_()->f[f].zonas[1] = (uint8_t)(w >> 8); } mt_mudou(); } }
    u_titulo("Come\xC3\xA7" "a quando"); mt_bits(motor_gatilho_nome, 7, offsetof(MotorFase, gatilhos), "Cada sinal ligado chama o time para cima da bola.");
    u_titulo("Termina quando"); mt_bits(motor_fim_nome, 4, offsetof(MotorFase, fim), "Quem pressionou volta para o lugar. O tempo acima tamb\xC3\xA9m encerra.");
}
static void pg_transicao(void) {
    const int r = u_("Quando o time", mt_f == MF_GANHOU ? "Ganha a bola" : "Perde a bola", U_SETAS, FASE_D[mt_f]); if (SETAS_(r)) { mt_f = mt_f == MF_GANHOU ? MF_PERDEU : MF_GANHOU; fds_som(0x50D); }
    mt_vale = 0; pg_lista(MC_APOS, MC_TQUANTOS); mt_coletiva(MC_RITMO); mt_coletiva(MC_VERTICAL); if (mt_f == MF_PERDEU) mt_coletiva(MC_PRESSAO);
    u_titulo("Termina quando"); { static const char *const F_[6] = { NULL, NULL, NULL, "A bola mudou de campo", "O time se arrumou", "A bola voltou para tr\xC3\xA1s" };
    for (int i = 3; i < 6; i++) { MotorFase *k = &mp_()->f[mt_f]; const int on = k->fim_t >> i & 1; if (u_marca(F_[i], on, "O tempo acima tamb\xC3\xA9m encerra.")) { k->fim_t ^= (uint8_t)(1 << i); mt_mudou(); } } }
}
static MotorRegra *mr_(void) { return &fds_motor_plano(es_l, 0)->r[mt_regra]; }
static void mt_regra_mudou(void) { fds_motor_plano(es_l, 0)->mexida = 1; ta_mudou |= SUJO_REGRA; fds_som(0x50D); }
static void pg_regras(void) {
    char o[200]; if (ta_k) u_titulo("Valem para o time todo, com qualquer plano");
    for (int i = 0; i < MOTOR_REGRAS; i++) { const MotorRegra *q = &fds_motor_plano(es_l, 0)->r[i]; const char *s = motor_regra_texto(q, o, sizeof o); if (u_sub(q->c[0] ? f_("Regra %d", i + 1) : "Vaga", q->c[0] ? f_("prioridade %d", q->prioridade) : "", q->c[0] ? 0 : U_APAGADA, "Se duas regras brigam pela mesma coisa, vale a de prioridade maior.", q->c[0] ? f_("%s", s) : "Aperte O para criar") == 2) { mt_regra = i; mt_vai(PG_REGRA); return; } }
}
static void pg_regra(void) {
    MotorRegra *q = mr_(); char o[200]; int r;
    static const struct { uint8_t min, max, passo, ini; } V[MR_N] = { { 0, 0, 0, 0 }, { 1, 5, 1, 1 }, { 1, 5, 1, 1 }, { 0, 0, 0, 0 }, { 5, 120, 5, 70 }, { 1, 3, 1, 1 }, { 1, 3, 1, 1 }, { 0, 5, 1, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 20, 90, 5, 45 }, { 5, 120, 5, 30 } };
    for (int j = 0; j < 2; j++) {
        const int c = q->c[j]; if (j && !q->c[0]) break;
        r = u_(j ? "E tamb\xC3\xA9m" : "Se", MR_C[c], U_SETAS, j ? "Opcional: as duas coisas ao mesmo tempo." : "O que precisa acontecer.");
        if (SETAS_(r)) { q->c[j] = (uint8_t)bate(c, r, MR_N); q->v[j] = V[q->c[j]].ini; if (!q->c[0]) memset(q, 0, sizeof *q); else if (!q->acao) { q->acao = MA_MENTALIDADE; q->quanto = 1; q->prioridade = 50; } mt_regra_mudou(); return; }
        if (V[c].max) { r = u_("Quanto", c == MR_FASE ? motor_fase_nome[q->v[j] % MF_N] : c == MR_CANSADO ? f_("%d%%", q->v[j]) : f_("%d", q->v[j]), U_SETAS, ""); if (SETAS_(r)) { q->v[j] = (uint8_t)u_num(q->v[j], r, V[c].min, V[c].max, V[c].passo); mt_regra_mudou(); } }
    }
    if (!q->c[0]) return;
    r = u_("Ent\xC3\xA3o", MA_C[q->acao], U_SETAS, "O que muda enquanto a condi\xC3\xA7\xC3\xA3o durar."); if (SETAS_(r)) { q->acao = (uint8_t)(1 + bate(q->acao - 1, r, MA_N - 1)); q->alvo = q->acao == MA_COLETIVA ? MC_PRESSAO : q->acao == MA_MENTALIDADE ? 0 : 1; q->quanto = (int8_t)(q->acao == MA_MENTALIDADE ? 1 : q->acao == MA_COLETIVA ? 20 : 0); mt_regra_mudou(); return; }
    if (q->acao == MA_ESTILO) { r = u_("Estilo", motor_estilo_nome(q->alvo), U_SETAS, ""); if (SETAS_(r)) { q->alvo = (uint8_t)bate(q->alvo, r, motor_estilos()); mt_regra_mudou(); } }
    if (q->acao == MA_PLANO) { r = u_("Plano", fds_motor_plano(es_l, q->alvo)->nome, U_SETAS, "Um dos planos da lista \xC3\xA0 esquerda."); if (SETAS_(r)) { q->alvo = (uint8_t)bate(q->alvo, r, MOTOR_ATALHOS); mt_regra_mudou(); } }
    if (q->acao == MA_COLETIVA) { r = u_("Instru\xC3\xA7\xC3\xA3o", motor_mc[q->alvo].nome, U_SETAS, MC_D[q->alvo]); if (SETAS_(r)) { q->alvo = (uint8_t)bate(q->alvo, r, MC_N); mt_regra_mudou(); } }
    if (q->acao == MA_COLETIVA || q->acao == MA_MENTALIDADE) { const int m = q->acao == MA_MENTALIDADE; r = u_("Mudan\xC3\xA7" "a", f_("%+d", q->quanto), U_SETAS, m ? "Passos na mentalidade." : "Quanto somar ou tirar."); if (SETAS_(r)) { int v = q->quanto + r * (m || motor_mc[q->alvo].max <= 20 ? 1 : 5); if (!v) v = r; q->quanto = (int8_t)(m ? v > 4 ? 4 : v < -4 ? -4 : v : v > 100 ? 100 : v < -100 ? -100 : v); mt_regra_mudou(); } }
    r = u_("Prioridade", f_("%d", q->prioridade), U_SETAS, "Se duas regras brigam pela mesma coisa, vale a maior."); if (SETAS_(r)) { q->prioridade = (uint8_t)u_num(q->prioridade, r, 0, 99, 5); mt_regra_mudou(); }
    if (u_("Apagar esta regra", "", 0, motor_regra_texto(q, o, sizeof o)) == 2) { memset(q, 0, sizeof *q); mt_regra_mudou(); }
    if (ui.dica == o) ui.dica = f_("%s", o);
}
static void pg_papeis(void) {
    u_titulo("Prontos: O faz uma c\xC3\xB3pia para voc\xC3\xAA mudar");
    for (int i = 0; i < MOTOR_PAPEIS; i++) {
        int r; if (i == MOTOR_PAPEIS_PRONTOS) u_titulo("Seus pap\xC3\xA9is");
        if (!motor_papeis[i].nome[0]) continue;
        r = u_(motor_papeis[i].nome, i < 2 ? "Pronto" : i < MOTOR_PAPEIS_PRONTOS ? "Copiar" : "Mudar", i < 2 ? U_APAGADA : 0, i < 2 ? "Papel de goleiro: escolha qual ele usa em Jogadores." : i < MOTOR_PAPEIS_PRONTOS ? "Serve para qualquer jogador de linha." : "Feito por voc\xC3\xAA.");
        if (r != 2 || i < 2) continue;
        if (i >= MOTOR_PAPEIS_PRONTOS) { mt_papel = i; mt_vai(PG_PAPEL); return; }
        for (int k = MOTOR_PAPEIS_PRONTOS; k < MOTOR_PAPEIS; k++) if (!motor_papeis[k].nome[0]) { motor_papeis[k] = motor_papeis[i]; snprintf(motor_papeis[k].nome, sizeof motor_papeis[k].nome, "Meu papel %d", k - MOTOR_PAPEIS_PRONTOS + 1); ta_mudou |= SUJO_PAPEL; mt_papel = k; mt_vai(PG_PAPEL); return; }
        fds_som(0x512); return;
    }
}
static void pg_papel(void) {
    MotorPapel *q = &motor_papeis[mt_papel]; int r;
    if (u_("Nome", q->nome, 0, "Aperte O para escrever.") == 2) { mt_nome_abre(2, q->nome); return; }
    r = u_("Usar em", f_("%s, %s", ta_num(es_l, mt_j + 1), ta_quem(mt_j)), U_SETAS, "Setas escolhem o jogador, O d\xC3\xA1 o papel a ele em todas as fases."); if (SETAS_(r)) { mt_j = bate(mt_j, r, 10); fds_som(0x50D); } else if (r == 2) { for (int f = 0; f < MF_N; f++) mp_()->f[f].papel[mt_j + 1] = (uint8_t)mt_papel; mt_mudou(); }
    u_titulo("50 \xC3\xA9 o normal de um jogador");
    for (int i = 0; i < MP_N; i++) { r = u_(motor_mp[i].nome, f_("%d", q->v[i]), U_SETAS, MP_D[i]); if (SETAS_(r)) { q->v[i] = (uint8_t)u_num(q->v[i], r, 0, 100, 5); ta_mudou |= SUJO_PAPEL; fds_som(0x50D); } }
    if (u_("Apagar este papel", mt_certeza ? "Aperte de novo" : "", 0, "Quem usa este papel volta para o autom\xC3\xA1tico.") == 2) { if (!mt_certeza) { mt_certeza = 1; fds_som(0x504); } else { fds_motor_apaga_papel(mt_papel); ta_mudou &= ~SUJO_PAPEL; mt_certeza = 0; mt_nivel--; mt_foco[PG_PAPEIS] = 0; fds_som(0x505); } }
}
static void pg_colecao(void) {
    u_titulo("Servem em qualquer time e em qualquer atalho");
    for (int i = 0; i < MOTOR_COLECAO; i++) {
        MotorPlano *q = fds_motor_colecao(i); const int tem = q->nome[0]; const int r = u_sub(tem ? q->nome : "Vaga", tem ? "Abrir" : "Guardar aqui", tem ? 0 : U_APAGADA, tem ? "Usar, trocar ou apagar." : "Guarda uma c\xC3\xB3pia da t\xC3\xA1tica de agora.", tem ? f_("%s, %s, %s", q->forma < motor_formas() ? motor_forma_nome(q->forma) : "desenho pr\xC3\xB3prio", motor_estilo_nome(q->estilo), motor_mental_nome[q->mentalidade]) : "Sem t\xC3\xA1tica");
        if (r != 2) continue;
        if (tem) { mt_gua = i; mt_vai(PG_GUARDADO); return; }
        *q = *mp_(); ta_mudou |= SUJO_COLECAO; mt_guarda(); fds_som(0x504);
    }
}
static void pg_guardado(void) {
    MotorPlano *q = fds_motor_colecao(mt_gua); u_titulo(q->nome);
    if (u_("Usar aqui", ta_k ? "Neste atalho" : "Na inicial", 0, "Troca a t\xC3\xA1tica que est\xC3\xA1 neste lugar pela guardada.") == 2) { *mp_() = *q; mp_()->mexida = 1; ta_mudou |= SUJO_PLANO; if (ta_k) { memset(fds_motor_seta(es_l, ta_k), 0, sizeof(MotorAtalho)); ta_mudou |= SUJO_SETA; } mt_guarda(); mt_nivel--; fds_som(0x504); return; }
    if (u_("Guardar por cima", "", 0, "Troca a guardada pela t\xC3\xA1tica de agora.") == 2) { *q = *mp_(); ta_mudou |= SUJO_COLECAO; mt_guarda(); mt_nivel--; fds_som(0x504); return; }
    if (u_("Apagar", mt_certeza ? "Aperte de novo" : "", 0, "S\xC3\xB3 a guardada: quem j\xC3\xA1 usa n\xC3\xA3o muda.") == 2) { if (!mt_certeza) { mt_certeza = 1; fds_som(0x504); } else { memset(q, 0, sizeof *q); ta_mudou |= SUJO_COLECAO; mt_guarda(); mt_certeza = 0; mt_nivel--; fds_som(0x505); } }
}
static void pg_auxiliar(void) {
    const Mia *a = motor_ia();
    if (a->estado != MIA_NADA && (a->t != es_l || a->k != ta_k)) { u_titulo("A proposta \xC3\xA9 para outra t\xC3\xA1tica"); if (u_("Ir at\xC3\xA9 ela", fds_motor_plano(a->t, a->k)->nome, 0, "") == 2 && a->t == es_l) { mt_guarda(); ta_k = a->k; fds_som(0x504); } if (u_("Descartar", "", 0, "Nada foi mudado no time.") == 2) { motor_ia_recusa(); fds_som(0x505); } return; }
    if (a->estado == MIA_PENSA) { u_titulo("O auxiliar est\xC3\xA1 olhando o elenco, a t\xC3\xA1tica e a partida"); if (u_("Cancelar o pedido", "", 0, "Pode levar perto de um minuto. Voc\xC3\xAA pode voltar para o jogo enquanto isso.") == 2) { motor_ia_recusa(); fds_som(0x505); } return; }
    if (a->estado == MIA_FALHOU) { u_titulo(a->resumo); if (u_("Voltar", "", 0, "O resto da t\xC3\xA1tica funciona sem o auxiliar.") == 2) { motor_ia_recusa(); fds_som(0x505); } return; }
    if (a->estado == MIA_PRONTA) {
        int usa = 0; for (int i = 0; i < a->n; i++) usa += a->i[i].usa;
        for (int i = 0; i < a->nprob; i++) u_sub(i ? "Tamb\xC3\xA9m notou" : "O que ele notou", "", 0, a->prob[i], a->prob[i]);
        if (a->n) u_titulo("O que ele prop\xC3\xB5" "e: O tira ou p\xC3\xB5" "e cada mudan\xC3\xA7" "a"); else u_titulo("Ele n\xC3\xA3o mudaria nada agora");
        for (int i = 0; i < a->n; i++) if (u_sub(a->i[i].texto, a->i[i].usa ? "Entra" : "Fica de fora", a->i[i].usa ? 0 : U_APAGADA, a->i[i].motivo, a->i[i].motivo) == 2) { motor_ia_liga(i); fds_som(0x50D); }
        if (a->n && u_(f_("Aprovar %d mudan\xC3\xA7" "a%s", usa, usa == 1 ? "" : "s"), "", U_VERDE | (usa ? 0 : U_APAGADA), "S\xC3\xB3 agora a t\xC3\xA1tica muda.") == 2 && usa) { char d[120]; int o; motor_ia_aplica(d, sizeof d, &o); es_diz(d); if (o & MIA_PLANO) { mp_()->mexida = 1; ta_mudou |= SUJO_PLANO; } if (o & MIA_REGRA) ta_mudou |= SUJO_REGRA; if (o & (MIA_PLANO | MIA_REGRA)) mt_guarda(); mt_foco[PG_AUXILIAR] = 0; fds_som(0x504); return; }
        if (u_(a->n ? "Recusar tudo" : "Certo", "", 0, "Nada muda no time.") == 2) { motor_ia_recusa(); mt_foco[PG_AUXILIAR] = 0; fds_som(0x505); }
        return;
    }
    u_titulo("O que voc\xC3\xAA quer dele?");
    for (int i = 0; i < MIA_PEDIDOS; i++) if (u_sub(motor_ia_pedido[i].nome, "", 0, "Ele s\xC3\xB3 prop\xC3\xB5" "e. Nada muda sem voc\xC3\xAA aprovar.", motor_ia_pedido[i].diz) == 2) { mt_guarda(); if (motor_ia_pede(es_l, ta_k, i)) { mt_foco[PG_AUXILIAR] = 0; fds_som(0x504); } else { es_diz("O auxiliar est\xC3\xA1 ocupado com outro relat\xC3\xB3rio. Tente daqui a pouco"); fds_som(0x512); } return; }
}
static void (*const MT_PAG[PG_N])(void) = { pg_simples, pg_avancada, pg_auxiliar, pg_lugares, pg_jogadores, pg_jogador, pg_troca, pg_ataque, pg_defesa, pg_pressao, pg_transicao, pg_regras, pg_regra, pg_papeis, pg_papel, pg_colecao, pg_guardado };
static const char *const PAG_N[PG_N] = { "", "", "", "Lugares em campo", "Jogadores", "Jogador", "Trocas", "Com a bola", "Sem a bola", "Press\xC3\xA3o", "Viradas de posse", "Mudan\xC3\xA7" "as autom\xC3\xA1ticas", "Regra", "Pap\xC3\xA9is", "Papel", "T\xC3\xA1ticas guardadas", "T\xC3\xA1tica guardada" };
static void mt_roda(int modo) { ui.modo = modo; ui.n = 0; ui.y = 0; ui.foco = mt_foco[mt_pg()]; if (modo != U_TRATA) { ui.fy = 0; ui.fh = 46; } MT_PAG[mt_pg()](); }

/* ---- desenho ---- */
/* o nome vai embaixo, ou em cima, ou não vai: nunca por cima de outro nome ou de outro jogador */
static void mt_nomes(const MotorFase *k, int foco) {
    float r[10][3]; int nr = 0;
    for (int q = foco < 0 ? 0 : -1; q < 10; q++) {
        const int i = q < 0 ? foco : q; const float a = 384 + 432.f * k->y[i] / 104, b = 624 - k->x[i] * 4.6f; const char *n = mt_fora(i) ? "expulso" : ta_quem(i), *u = strrchr(n, ' '); float w;
        if (q == foco && q >= 0) continue;
        if (u && strlen(u) > 4 && strcmp(u, " Junior") && strcmp(u, " Neto") && strcmp(u, " Filho") && strcmp(u, " J\xC3\xBAnior")) n = u + 1;
        n = cabe(1, 15, n, 100); w = tela_largura(1, 15, n) / 2 + 2;
        for (int m = 0; m < 2; m++) {
            const float y = m ? b - 37 : b + 20; int bate_ = 0;
            for (int j = 0; j < nr; j++) if (fabsf(r[j][0] - a) < r[j][2] + w && fabsf(r[j][1] - y) < 16) bate_ = 1;
            for (int j = 0; j < 10; j++) if (j != i && fabsf(384 + 432.f * k->y[j] / 104 - a) < w + 19 && fabsf(624 - k->x[j] * 4.6f - (y + 8)) < 26) bate_ = 1;
            if (bate_ && !(q < 0 && m)) continue;
            tc(1, 15, a, y, mt_fora(i) ? 0xFFFFFF80 : BRANCO, n); r[nr][0] = a; r[nr][1] = y; r[nr++][2] = w; break;
        }
    }
}
static void mt_campo(void) {
    const MotorPlano *p = mp_(); const MotorFase *k = &p->f[mt_f]; const Cor cor = cor_time(r8(TIMES + (uint32_t)es_l), 0); const int pg = mt_pg(), acende = mt_e == ES_CAMPO || (mt_e == ES_LINHAS && (pg == PG_JOGADORES || pg == PG_JOGADOR || pg == PG_TROCA || pg == PG_PAPEL));
    for (int f = 0; f < MF_N; f++) { const int s = f == mt_f; cx(372 + (float)f * 76, 104, 75, 36, s ? TINTA : BRANCO); tc(1, 16, 409.5f + (float)f * 76, 114, s ? BRANCO : TINTA, FASE_C[f]); }
    tela_ret(372, 140, 456, 512, 0x2C7A4BFF, 0x25693FFF, 0, 0, 0); for (int i = 0; i < 6; i += 2) cx(372, 140 + (float)i * 85.3f, 456, 85.3f, 0xFFFFFF0A);
    if (pg == PG_PRESSAO) for (int z = 0; z < 9; z++) if ((k->zonas[0] | k->zonas[1] << 8) >> z & 1) cx(384 + (float)(z % 3) * 144, 152 + (float)(2 - z / 3) * 162.6f, 142, 160.6f, 0xFFD23F48);
    tela_ret(384, 152, 432, 488, 0, 0, 0, 2, 0xFFFFFF80); cx(384, 395, 432, 2, 0xFFFFFF80); tela_ret(504, 566, 192, 74, 0, 0, 0, 2, 0xFFFFFF80); tela_ret(504, 152, 192, 74, 0, 0, 0, 2, 0xFFFFFF80); tela_ret(545, 341, 110, 110, 0, 0, 55, 2, 0xFFFFFF80);
    tela_ret(581, 606, 38, 38, 0x3A414AFF, 0x3A414AFF, 19, 2, 0xFFFFFFFF); tc(1, 19, 600, 615, BRANCO, ta_num(es_l, 0));
    if (pg == PG_TROCA) for (int j = 0; j < 10; j++) if (motor_pode_trocar(k, mt_j, j)) { const float ax = 384 + 432.f * k->y[mt_j] / 104, ay = 624 - k->x[mt_j] * 4.6f, bx = 384 + 432.f * k->y[j] / 104, by = 624 - k->x[j] * 4.6f; for (int q = 1; q < 24; q++) cx(ax + (bx - ax) * (float)q / 24 - 2, ay + (by - ay) * (float)q / 24 - 2, 4, 4, OURO); }
    for (int i = 0; i < 10; i++) {
        const float a = 384 + 432.f * k->y[i] / 104, b = 624 - k->x[i] * 4.6f; const int foco = acende && i == mt_j; int o = 0; for (int q = 0; q < MO_N; q++) o |= k->ordem[i][q];
        if (foco && ta_pega && mt_e == ES_CAMPO) tela_ret(a - 27, b - 27, 54, 54, 0, 0, 27, 4, OURO);
        tela_ret(a - 19, b - 19, 38, 38, foco ? BRANCO : cor, foco ? BRANCO : cor, 19, k->livre[i] ? 4 : 2, k->livre[i] ? 0x7FD4FFFF : foco ? TINTA : 0xFFFFFFFF);
        tc(1, 19, a, b - 10, foco ? TINTA : BRANCO, ta_num(es_l, i + 1)); 
        if (o || k->alvo[i] < 11) tela_ret(a + 10, b - 21, 14, 14, OURO, OURO, 7, 2, TINTA);
        if (k->livre[i] && k->grupo[i]) { char g[8]; int n = 0; for (int q = 0; q < 4; q++) if (k->grupo[i] >> q & 1) g[n++] = (char)('A' + q); g[n] = 0; tc(1, 14, a - 24, b - 24, 0xBFE9FFFF, g); }
    }
    mt_nomes(k, acende ? mt_j : -1);
}
static void d_motor(void) {
    static const char *const M[3] = { "Simples", "Avan\xC3\xA7" "ada", "Auxiliar" }; const int t = r8(TIMES + (uint32_t)es_l), modo = fds_motor_modo(-1), pg = mt_pg(), larga = pg == PG_AUXILIAR; const MotorPlano *p = mp_();
    cx(-4000, -4000, 9280, 9000, PAPEL);
    escudo(t, 48, 22, 60); te(1, 38, 124, 34, TINTA, "T\xC3\xA1ticas"); te(0, 21, 124 + tela_largura(1, 38, "T\xC3\xA1ticas") + 18, 48, CINZA, cabe(0, 21, nome_(t), 260));
    for (int m = 0; m < 3; m++) { const int s = m == modo; cx(852 + (float)m * 127, 34, 126, 40, s ? TINTA : BRANCO); tc(1, 20, 915 + (float)m * 127, 44, s ? BRANCO : TINTA, M[m]); }
    td(0, 17, 836, 48, CINZA, "L1 R1");
    for (int i = 0; i < 9; i++) {
        const MotorPlano *q = fds_motor_plano(es_l, i); const MotorAtalho *h = fds_motor_seta(es_l, i); const float y = 104 + (float)i * 61; const int s = i == ta_k, foco = s && mt_e == ES_LISTA, usa = fds_tatica_ativa(es_l) == i; const Cor c = s ? BRANCO : TINTA; const char *n = i && h->tipo ? motor_atalho_nome[h->tipo] : q->nome, *b;
        b = i && h->tipo ? h->tipo == MT_MENTAL ? f_("%+d na mentalidade", h->b) : h->tipo == MT_PRESSAO ? f_("%+d na press\xC3\xA3o", h->b) : h->tipo == MT_POSICIONA ? motor_liberdade_nome[h->a] : motor_rapidas[h->a].nome : f_("%s%s%s%s", usa ? "Em uso: " : "", q->forma < motor_formas() ? motor_forma_nome(q->forma) : "", q->forma < motor_formas() ? ", " : "", motor_estilo_nome(q->estilo));
        cx(48, y, 300, 60, s ? foco ? TINTA : 0x3A414AFF : BRANCO);
        if (i) ta_setas(62, y + 19, fds_tatica_seta[i], c); else tela_ret(68, y + 21, 18, 18, 0, 0, 9, 4, c);
        te(1, 20, 108, y + 10, c, cabe(1, 20, n, 226)); te(0, 16, 108, y + 35, usa ? s ? 0x8BE0A8FF : 0x1C7A45FF : s ? 0xFFFFFFB0 : CINZA, cabe(0, 16, b, 230));
    }
    ui.x = larga ? 372 : 852; ui.w = larga ? 860 : 380; ui.alto = 104; ui.cabe = 460; ui.dica = NULL; ui.extra = NULL;
    if (mt_nivel) { te(1, 22, ui.x, 108, TINTA, PAG_N[pg]); ui.alto = 142; ui.cabe = 424; }
    if (larga && motor_ia()->estado == MIA_PRONTA) { cx(372, 104, 860, 84, BRANCO); cx(372, 104, 5, 84, 0x1C7A45FF); mt_texto(390, 114, 826, 3, 18, 23, TINTA, motor_ia()->resumo); ui.alto = 196; ui.cabe = 370; }
    ui.topo = mt_topo[pg]; mt_roda(U_CONTA);
    { const int f = ui.n ? (mt_foco[pg] % ui.n + ui.n) % ui.n : 0; const float tudo = ui.y; if (f != mt_foco[pg]) { mt_foco[pg] = f; mt_roda(U_CONTA); }
      if (ui.fy - 40 < ui.topo) ui.topo = ui.fy - 40; if (ui.fy + ui.fh > ui.topo + ui.cabe) ui.topo = ui.fy + ui.fh - ui.cabe; if (ui.topo > tudo - ui.cabe) ui.topo = tudo - ui.cabe; if (ui.topo < 0) ui.topo = 0; mt_topo[pg] = ui.topo;
      tela_corta(ui.x - 2, ui.alto, ui.w + 14, ui.cabe); mt_roda(U_DESENHA); tela_solta();
      if (tudo > ui.cabe) { cx(ui.x + ui.w + 4, ui.alto, 4, ui.cabe, FIO); cx(ui.x + ui.w + 4, ui.alto + ui.cabe * ui.topo / tudo, 4, ui.cabe * ui.cabe / tudo, CINZA); } }
    if (!larga) mt_campo();                                  /* depois das linhas: são elas que dizem quem está escolhido */
    if (mt_e == ES_NOME) {
        const float w = tela_largura(1, 34, mt_nome_b); float x = ui.x + 14; char c[2] = { 0 }; cx(ui.x, 566, ui.w, 90, TINTA); te(0, 16, x, 574, 0xFFFFFFB0, "Cima e baixo trocam a letra, os lados andam"); { const float k = w > ui.w - 30 ? (ui.w - 30) / w : 1;
        for (int i = 0; mt_nome_b[i]; i++) { float l; c[0] = mt_nome_b[i] == ' ' ? '_' : mt_nome_b[i]; l = tela_largura(1, 34 * k, c) + 1; if (i == mt_cur) cx(x - 1, 634, l + 1, 4, OURO); te(1, 34 * k, x, 598, i == mt_cur ? OURO : BRANCO, c); x += l; } }
    } else if (mt_e == ES_CAMPO) mt_texto(ui.x, 576, ui.w, 3, 18, 24, CINZA, f_("%s: %s. Anel azul: pode trocar de lugar. Ponto amarelo: tem ordem pr\xC3\xB3pria.", ta_quem(mt_j), motor_papeis[p->f[mt_f].papel[mt_j + 1]].nome));
    else if (mt_e == ES_LINHAS && ui.dica) { mt_texto(ui.x, 574, ui.w, ui.extra ? 2 : 3, 18, 24, CINZA, ui.dica); if (ui.extra) mt_texto(ui.x, 626, ui.w, 1, 17, 24, TINTA, ui.extra); }
    else if (mt_e == ES_LISTA) mt_texto(ui.x, 574, ui.w, 3, 18, 24, CINZA, ta_k ? "Na partida, segure L2 e aperte a seta. Repetir volta para a inicial." : "A inicial come\xC3\xA7" "a a partida. As outras entram com L2 e a seta.");
    if (*es_msg && fds_quadro() - es_q < 240) { float w = tela_largura(1, 22, es_msg) + 48; tela_ret(640 - w / 2, 596, w, 48, TINTA, TINTA, 0, 0, 0); tc(1, 22, 640, 609, BRANCO, es_msg); }
    dicas(mt_e == ES_LISTA ? fds_motor_mexido(es_l, ta_k) ? "V T\xC3\xA1tica|O Mudar|Q Outra fase|L Outra tela|T Desfazer mudan\xC3\xA7" "as|X Voltar" : "V T\xC3\xA1tica|O Mudar|Q Outra fase|L Outra tela|X Voltar"
        : mt_e == ES_CAMPO ? ta_pega ? "V Mover|H Mover|O Soltar" : "V Jogador|H Jogador|O Pegar|T Posicional ou livre|Q Outra fase|X Pronto"
        : mt_e == ES_NOME ? "V Letra|H Andar|Q Apagar a letra|O Pronto|X Desistir" : larga ? "V Linha|O Escolher|X Voltar" : "V Linha|H Mudar|O Escolher|Q Outra fase|X Voltar");
}

/* ---- controle ---- */
static void mt_letra(int d) {
    static const char A[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-"; const char *p = strchr(A, mt_nome_b[mt_cur]); mt_nome_b[mt_cur] = A[bate(p ? (int)(p - A) : 0, d, (int)sizeof A - 1)];
}
static void mt_outro_modo(uint32_t b) {     /* de qualquer lista: guarda o que mudou e abre a outra tela no começo */
    if (ta_mudou) mt_guarda();
    mt_nivel = 0; mt_pilha[0] = fds_motor_modo(bate(fds_motor_modo(-1), b & B_R1 ? 1 : -1, 3)); mt_foco[mt_pg()] = 0; mt_topo[mt_pg()] = 0; mt_certeza = 0; fds_som(0x50D);
}
static void mt_trata(uint32_t b, int dx, int dy) {
    const int pg = mt_pg(), n = (int)strlen(mt_nome_b);
    if (mt_e == ES_NOME) {
        if (b & B_X) { mt_e = ES_LINHAS; fds_som(0x505); }
        else if (b & B_O) {
            int f = n; while (f && mt_nome_b[f - 1] == ' ') mt_nome_b[--f] = 0;
            if (!f) { strcpy(mt_nome_b, "A"); mt_cur = 0; fds_som(0x512); return; }
            if (mt_nome_de == 1) { snprintf(mp_()->nome, sizeof mp_()->nome, "%s", mt_nome_b); mp_()->mexida = 1; ta_mudou |= SUJO_PLANO; } else { snprintf(motor_papeis[mt_papel].nome, sizeof motor_papeis->nome, "%s", mt_nome_b); ta_mudou |= SUJO_PAPEL; }
            mt_e = ES_LINHAS; fds_som(0x504);
        } else if (b & B_QUAD) { if (n > 1) { memmove(mt_nome_b + mt_cur, mt_nome_b + mt_cur + 1, (size_t)(n - mt_cur)); if (mt_cur >= n - 1) mt_cur = n - 2; } fds_som(0x50D); }
        else if (dy) { mt_letra(-dy); fds_som(0x50D); }
        else if (dx) { mt_cur += dx; if (mt_cur < 0) mt_cur = 0; if (mt_cur >= n) { if (n < 22) { mt_nome_b[n] = ' '; mt_nome_b[n + 1] = 0; } else mt_cur = n - 1; } fds_som(0x50D); }
        return;
    }
    if (b & B_QUAD && !(mt_e == ES_CAMPO && ta_pega) && pg != PG_AUXILIAR) { mt_f = pg == PG_TRANSICAO ? mt_f == MF_GANHOU ? MF_PERDEU : MF_GANHOU : bate(mt_f, 1, MF_N); fds_som(0x50D); return; }
    if (mt_e == ES_LISTA) {
        if (b & B_X) { mt_guarda(); fds_som(0x505); T = ta_volta; }
        else if (b & (B_L1 | B_R1)) mt_outro_modo(b);
        else if (b & B_O) { mt_e = ES_LINHAS; mt_foco[pg] = 0; mt_topo[pg] = 0; mt_certeza = 0; fds_som(0x504); }
        else if (b & B_TRI && fds_motor_mexido(es_l, ta_k)) { fds_motor_original(es_l, ta_k); fds_som(0x504); }
        else if (dy) { ta_k = bate(ta_k, dy, 9); fds_som(0x50D); }
    } else if (mt_e == ES_CAMPO) {
        MotorFase *k = &mp_()->f[mt_f];
        if (b & B_O) { ta_pega = !ta_pega; fds_som(ta_pega ? 0x504 : 0x505); }
        else if (b & B_X) { if (ta_pega) ta_pega = 0; else mt_e = ES_LINHAS; fds_som(0x505); }
        else if (b & B_TRI && !ta_pega) { const int v = !k->livre[mt_j]; FASES(f) mp_()->f[f].livre[mt_j] = (uint8_t)v; mt_mudou(); }
        else if ((dx || dy) && ta_pega) { const int x = u_num(k->x[mt_j], -dy, 3, 97, 2), y = u_num(k->y[mt_j], dx, 3, 101, 2); FASES(f) { mp_()->f[f].x[mt_j] = (uint8_t)x; mp_()->f[f].y[mt_j] = (uint8_t)y; } mt_mudou(); }
        else if (dx || dy) {
            int m = -1; float melhor = 1e9f;
            for (int i = 0; i < 10; i++) { const float px = (float)(k->y[i] - k->y[mt_j]), py = (float)(k->x[mt_j] - k->x[i]), a = dx ? px * (float)dx : py * (float)dy, l = dx ? py : px; if (i != mt_j && a > 0 && a + 2 * fabsf(l) < melhor) { melhor = a + 2 * fabsf(l); m = i; } }
            if (m >= 0) { mt_j = m; fds_som(0x50D); }
        }
    } else if (b & (B_L1 | B_R1)) mt_outro_modo(b);
    else if (b & B_X) { mt_certeza = 0; if (ta_mudou) mt_guarda(); if (mt_nivel) mt_nivel--; else mt_e = ES_LISTA; fds_som(0x505); }
    else if (dy) { mt_roda(U_CONTA); mt_foco[pg] = bate(mt_foco[pg], dy, ui.n); mt_certeza = 0; fds_som(0x50D); }
    else if (dx || b & (B_O | B_TRI)) { ui.b = (int)b; ui.dx = dx; mt_roda(U_TRATA); }
}
static void mt_abre(void) { mt_e = ES_LISTA; mt_nivel = 0; mt_pilha[0] = fds_motor_modo(-1); mt_certeza = 0; *es_msg = 0; }
