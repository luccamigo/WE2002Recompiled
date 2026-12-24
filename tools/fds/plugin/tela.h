/* Desenho das telas do FDS por cima do jogo, na resolução da janela.
 *
 * Quem desenha trabalha num quadro de 1280 x 720, com a origem no canto de cima à esquerda. A linha do jogo
 * monta a lista com tela_comeca ... tela_termina; a linha de vídeo repete a última lista até chegar outra.
 * Só o vídeo em OpenGL chama o desenho: tela_viva() diz se as telas estão mesmo aparecendo. */
#ifndef FDS_TELA_H
#define FDS_TELA_H
#include <stdint.h>
#define TELA_L 1280
#define TELA_A 720
typedef uint32_t Cor;                   /* 0xRRGGBBAA */

void tela_liga(void);                   /* registra o desenho; pode repetir */
int  tela_viva(void);
void tela_comeca(void);
void tela_termina(void);
void tela_ret(float x, float y, float w, float h, Cor cima, Cor baixo, float raio, float borda, Cor cor_borda);
void tela_img(int img, float x, float y, float w, float h, Cor tinta, float raio);
/* fonte 0 = normal, 1 = forte, 2 em diante = do projeto. y é o topo da linha. Devolve a largura. */
float tela_texto(int fonte, float tam, float x, float y, Cor cor, const char *utf8);
float tela_largura(int fonte, float tam, const char *utf8);
void tela_corta(float x, float y, float w, float h);
void tela_solta(void);
void tela_muda(float dx, float dy, float escala, float alfa);  /* vale para tudo o que vier depois */
int  tela_imagem(const char *arquivo);  /* PNG ou JPG do pacote; -1 se não abre */
int  tela_imagem_tam(int img, int *w, int *h);
int  tela_fonte(int n, const char *arquivo);
/* escreve em b (um byte de cobertura por ponto, w x h) em vez de na tela: px = altura da letra, y = linha de base,
 * inclina = pontos para a direita por linha acima da base. Aperta o texto que passa de `max`. Devolve a largura. */
int  tela_alfa(int fonte, float px, const char *utf8, float inclina, int max, uint8_t *b, int w, int h, int y);
#endif
