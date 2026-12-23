# Tradução pt-BR do WE2002: pesquisa (22/12/2026)

Os textos originais não entram neste repositório, só medidas e endereços.

## Confirmado nos arquivos do disco
- Codificação: Shift-JIS sem compressão, terminado em NUL, com `\n` dentro do texto.
- 934 ocorrências em japonês, 835 textos únicos, cerca de 44 KB (busca automática; pode faltar algum).
- 882 das 934 ocorrências têm um ponteiro de 32 bits, então dá para apontar para um texto maior em outro lugar.
- Folga depois de cada texto: 1,7 byte em média. Trocar no lugar não basta.

| Arquivo | Base na RAM | Textos | Com ponteiro |
|---|---|---|---|
| SELECT2.BIN | 0x800CB000 | 131 | 130 |
| SELECT3.BIN | 0x800CB000 | 91 | 91 |
| SELECT8.BIN | 0x800CB000 | 26 | 24 |
| SELECTC.BIN | 0x800FC000 | 233 | 223 |
| SELECT.BIN | 0x8007EB38 | 238 | 235 |
| REPLAYS.BIN | 0x8014A000 | 98 | 96 |
| SELFORM.BIN | 0x8014A000 | 10 | 7 |
| SLPM_870.56 | 0x8000F800 (offset do arquivo) | 69 | 56 |

Os demais arquivos (ENDING, RESULT, STAFF2, OPENNING) somam 38 e têm base incerta.

## Letras
- 0x8003873C chama a BIOS B(51h), Krom2RawAdd. O endereço do desenho de cada
  letra sai de 0x8003BEEC (entrada: código Shift-JIS; saída: ponteiro).
- Cada letra ocupa 30 bytes (`índice * 15 * 2`): 16x15, 1 bit por ponto.
- A fonte Shift-JIS não tem letras latinas acentuadas.

## Motor
- `psxrecomp/docs/STRING_TRANSLATION.md`: troca de textos em execução por
  `translations/*.toml`, com escolha de idioma no launcher.

## Hipóteses a testar com o jogo aberto
- Substituir 0x8003BEEC (`psx_mod_set_function_replacement`) e devolver desenhos
  próprios para á, ã, ç etc.
- Letras latinas mais estreitas que 16 pontos, para o português caber nas caixas.
- Quais textos o motor consegue trocar sozinho.
- Quais menus são imagens, e não texto.

## Provado com o jogo aberto (22/12/2026, compilação própria)
Troca feita só na memória, no menu principal. Nada foi gravado no disco.
- Texto em português aparece na caixa de ajuda (SELECT2.BIN 0x14A0, RAM 0x800CC4A0).
- Letras acentuadas aparecem ("Só", "pênaltis"). O jogo tem uma tabela extra de
  22 desenhos: códigos (u16) em 0x800BCA58 e desenhos em 0x800BCA84, 32 bytes
  cada, 15 linhas de 16 pontos, byte alto primeiro. 0x80033204 consulta a tabela
  depois da fonte normal.
- Essas 22 vagas são de ideogramas usados em nomes japoneses. Substituí-las
  estraga esses nomes; a versão final deve usar códigos novos.
- 0x8003BEEC tem uma única chamada direta (0x800331B8), ótimo ponto de troca.
  `psx_mod_register_function_override` atua no despachante e, pelo código, não
  exige gerar o jogo de novo. Ainda não testado.
- Os títulos do menu principal usam uma segunda fonte, guardada como textura:
  katakana, alguns ideogramas e A-Z maiúsculo. Logo, os títulos provavelmente
  são montados letra a letra. Falta achar os códigos e onde pôr os acentos.
- O avanço entre letras latinas é de cerca de 12 pontos; cabem perto de 28 por
  linha nessa caixa. Falta achar onde o avanço é definido.
- `text_xlate.cpp` descarta a quebra de linha (0x0A) em textos terminados em
  NUL, que é o formato deste jogo. Para usar o motor é preciso tratar isso.

## Como ficou (versão 1.1, instalada)
Tudo em `tools/traducao/plugin/ptbr.c`, só na memória. O disco não muda e o motor não foi alterado.
- **Textos** (`textos.tsv`): os desenhistas 0x800324B4, 0x80031BA4, 0x800D7348, 0x800D6B54 e 0x8010AA0C são
  substituídos. O texto original é achado pelo hash FNV-1a de 32 bits. "/" quebra a linha, "÷" vira barra,
  `{n}` é tabulação e "¬" no começo da linha desce meia linha. Texto montado em pedaços é traduzido por partes
  e para em `P` 0xFE, a marca de fim do letreiro de resultados.
- **Rótulos** (`rotulos.tsv`): menus que são imagem, achados pelo hash do recorte. Vazio apaga; `=hash@x` vale
  só naquela posição; `~` no começo usa a letra de 5 pontos.
- **Retoques**: palavras dentro de figuras maiores ("Capitão", "Concluir", "Refazer") são redesenhadas na textura,
  com largura dobrada porque essas telas têm 512 colunas.
- **Nomes** (`nomes.tsv`): seleções, clubes e jogadores trocados na RAM a cada quadro. As vagas de convocação do
  Japão ficam em 0x8010EA88 (16 bytes cada) e a origem em 0x800C4FA4 (15 de 10 bytes).
- Gerar: `gera_fonte.py` e `gera_textos.py`, depois compilar.

## Fica em inglês ou japonês de propósito
Narração, artes de TV (HALF TIME, CORNER KICK, HOME/AWAY), títulos Match/League/Cup Mode, siglas de posição,
placas de publicidade e o teclado de letras japonesas. O "P" depois de cada placar no letreiro do intervalo é
do jogo original.

## Ainda não visto na tela
Aviso de gol e gol contra, replay salvo, final de copa, abertura da Divisão 1 na Master League e aviso de
jogador substituído.
