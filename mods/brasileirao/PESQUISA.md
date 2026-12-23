# Pesquisa: limite de times e dados do WE2002 (disco JP SLPM-87056)

Achados de engenharia reversa feitos no disco japonês original (Redump).
Endereços de RAM com SELECT.BIN carregado em 0x8007EB38.

## Times (95 vagas)

- 63 seleções/clássicos (54 seleções + 7 clássicos + 2 All-Stars) e 32 clubes fictícios.
- Nomes em inglês: tabela de 190 ponteiros em SELECT.BIN 0x405B0 (RAM 0x800BF0E8):
  95 nomes completos e 95 siglas de 3 letras.
- Nomes exibidos na tela de seleção: katakana Shift-JIS em SELECT.BIN
  (ex.: "アイルランド" em RAM 0x8007FB6C).
- O código de SELECT.BIN compara índices com 95/96 (`slti`) em 9 pontos,
  além de 63 e 54. O total de times está fixo no código, não numa tabela.
- Tela de seleção: grade fixa de bandeiras (54 seleções) + 32 "?" de clubes
  + linha de clássicos.

## Jogadores

- Seleções/clássicos: 63 x 23 = 1.449 jogadores no executável principal.
  - Nomes: SLPM_870.56 offset 0x467F8 (RAM 0x80055FF8), 10 bytes cada,
    sem terminador quando cheio. Até 0x4A092.
  - Depois dos nomes vêm os atributos, em registros de 12 bytes (formato em `build_mod.py`).
- Clubes: 462 jogadores extras em SELECT.BIN 0x1808 (mesmo formato de 10 bytes),
  misturados com jogadores das seleções. A tabela de elenco está em "Master League", abaixo.
- Cópia por partida: RAM 0x80064570, registros de 16 bytes.

## Prova em jogo (21/12/2026)

- Escrevendo na RAM 0x80055FF8, o goleiro da Irlanda virou "ROSSI" e o
  segundo jogador "Leo Ortiz" na tela de formação, depois de reentrar
  no Modo Partida.
- Letras latinas maiúsculas e minúsculas aparecem normalmente.
  Não precisa converter nomes para katakana.

## Caminhos

1. Trocar times sem mudar o total: 40 das 63 vagas de seleção recebem os clubes
   (cada uma já tem 23 jogadores próprios no executável, o mesmo tamanho do
   nosso elenco). Patch de dados em SLPM_870.56 e SELECT.BIN.
2. Aumentar para mais de 95: mexe no código de SELECT, GAME, ENTER, STAFF2,
   na grade de bandeiras e no save do memory card. Pode usar o mod
   `psx.enhancement.8mb-ram` para espaço extra. Esforço alto.
3. Seletor de liga: opção do mod no launcher (Série A, Série B, original) que
   troca qual conjunto de dados entra nas vagas. Um seletor dentro do jogo
   exige plugin C ou substituição de função.

## Primeiro teste em jogo (build_mod.py)

- Pacote instalado em `Windows/mods/installed/br.brasileirao/0.1.0` e ativado em `mods/state.toml`.
- Este build aceita manifesto até `format_version = 11`; o canal `developer` não aparece, por isso `experimental`.
- O overlay `disc_user` no executável (LBA 24) funciona: o runtime avisa que 7 páginas diferem e roda essas páginas da RAM.
- Nomes de jogador: no máximo 8 letras latinas. Com 9 ou 10 o jogo desenha lixo no lugar.
- Atributos: calibrados por percentil contra os jogadores originais (seleções + clássicos), com fator 0,80.
  Média dos titulares: Série A 15,3 a 16,0; Série B 14,9 a 15,9 (Brasil 2002 = 16,05).
- Strings de nome de time: kana e inglês apontam para a mesma string curta (pool 1952/2376 bytes).
- Partida roda: nomes, números, posições, altura, pé e atributos certos. Uniforme, bandeira e nome da abertura: ver as seções abaixo.
- Toolchain local: `overlay_toolchain/python` estava sem `python313.zip` (corrigido com o pacote embed oficial 3.13.1).
  O recompilador de overlays ainda recusa rodar ("STALE RECOMPILER BINARY"), então o SELECT.BIN modificado roda no interpretador.

## Bandeiras (22/12/2026, com o jogo aberto)
- Tabela por seleção: SELECT2.BIN offset 0x2BBE0 (RAM 0x800F6BE0), 10 bytes por registro.
- O pacote de texturas (`psx.hd-textures`) troca cada bandeira por um PNG. `escudos.py`
  gera os 40 escudos com os nomes de `dados/bandeiras.csv`. Testado no jogo.
- A tela de escolha alarga a bandeira 1,5 vez; o script compensa.
- `save_compatibility = "shared"` deixa o mod e o pacote de texturas ligados juntos.

## Uniformes, torcida e nome da abertura
- `BIN/TEX_NN.BIN` (LBA 8400 + 20*NN, NN = vaga): 12 ponteiros u32 para listas de registros
  de 16 bytes `<HHHHHHI` (tipo, x, y, largura, altura, 0, origem). Tipo 0x0A = imagem
  comprimida; 0xFF09 = paleta crua de 256 cores.
- Cada lista termina com `ff` e 15 zeros. Sem esse fim o jogo segue lendo e corrompe o placar.
- Partes: 0/9 imagens do mandante, 1 paleta, 4 paleta do goleiro, 2/10/3/5 visitante,
  7 bandeiras da torcida, 8 paleta delas, 11 outra imagem do goleiro, 6 vazia.
- `BIN/T_NAME.BIN` (LBA 8350): 28 imagens de 128x128, 4 bits, 4 times por imagem.
- `ENTER.BIN` 0xC444 (RAM 0x8008AF7C): s16 por time, x do nome do visitante = 216 - largura.
  Sem corrigir, um nome mais largo que o original sai da tela.

## Bandeira da abertura, da faixa de gol e da torcida (64x28, 4 bits)
- Times da partida: RAM 0x80075564 (mandante) e 0x80075565 (visitante).
- A rotina 0x80090D50 (SELECT.BIN) copia o desenho para a VRAM em (560,0) e (560,28).
- Desenho por time: 95 bytes em SELECT.BIN 0x15CC (RAM 0x80080104). Posição na VRAM do desenho c:
  c < 36: x = 0x340 + (c%4)*16, y = 0x100 + (c//4)*28;
  36 a 51: x = 0x300 + ((c-36)%4)*16, y = 0x100 + ((c-36)//4)*28;
  52 em diante: x = 0x1C0 + ((c-52)%4)*16, y = ((c-52)//4)*28.
- Paleta p: VRAM x = (p%16)*16, y = 505 + p//16. Vaga 0 = p0; vagas 1 a 35 = vaga + 1; as demais
  das 54 = vaga, menos 39 = p96, 47 = p97, 48 = p47, 49 = p48, 50 = p49, 51 = p50 e 36 = paleta
  própria em (64,498).
- As vagas 48 (Japão, mantida) e 49 (Coreia do Sul, virou clube) usam o mesmo desenho com paletas
  diferentes, por isso trocar uma não mexe na outra.
- `dados/bandeiras_placar.csv` traz os nomes das texturas, e `escudos.py` grava os arquivos.

## Bandeira do placar pequeno, durante o jogo (24x8, 4 bits)
- Folha comprimida em DAT2D.BIN 0x56B8 (128x128 pixels, 5 miniaturas por linha).
- Miniatura do time = tabela 0x15CC + 35; a paleta é a mesma da bandeira grande. As vagas 39 e 47
  (desenhos 52 e 53) não estão nessa folha: foram lidas da VRAM com o jogo rodando.
- Na VRAM, mandante em (640,98) e visitante em (646,98). `dados/bandeiras_mini.csv` traz os nomes.
- Para fotografar, use `present_shot`: o comando `screenshot` não mostra as texturas trocadas.

## Camisas da tela de opções da partida (`previa.py`)
- SELECT2.BIN (base 0x800CB000): 190 uniformes (time*2 + reserva). Paletas de 16 cores em 0x2A040;
  ponteiros das listas de peças em 0x37210.
- Peça de 10 bytes: largura, altura, u, v, dx e dy (s16), fim (0xFF na última), uniforme. A primeira
  da lista fica por cima. As duas primeiras são as mangas compridas: o jogo pula as duas com tempo quente.
- Folha 256x256 de 4 bits em quatro pedaços comprimidos: registros em DATSEL.BIN 0x35EF8 e
  DATSEL2.BIN 0x1E6FC. As linhas 200 a 239 estavam vazias e guardam os nossos desenhos.
- O modo de edição usa outra folha (EDTR_2D.BIN 0x11F60), que não foi alterada.

## Ligas (opção do launcher)
- `[[option]]` "liga" no manifesto e `when = { liga = "..." }` em cada overlay: um conjunto de dados
  por liga, no mesmo pacote. Para criar outra liga, acrescente uma linha em `LIGAS` no `build_mod.py`.
- Para o escudo não aparecer numa seleção original, o mod muda 1/32 do vermelho da cor 1 da paleta da
  bandeira de cada clube (DAT2D.BIN, bloco em 0x11024, que vai para a VRAM em 0,498). O nome da textura
  muda junto, e `dados/bandeiras*.csv` já traz os nomes novos.

## Bandeiras das outras telas
- Desenho por time (95 bytes): SELECT.BIN 0x45F74, REPLAYS.BIN 0xE3C0 e SELFORM.BIN 0x11AD0. Os clubes usam
  o desenho 20. OPENNING.BIN 0x5154 é outra cópia, que a abertura da partida não usa.
- Paleta por time: executável 0x43F38 (RAM 0x80053738). O valor v aponta para DAT2D.BIN
  `0x11024 + (496 + v//16 - 498)*512 + 32*(v%16)`. As vagas 68 e 85 foram levadas para as paletas 229 e 230.
- Nome da textura: XXH3_64 das primeiras cores da paleta (15 na grade e na liga, 13 na ficha do time, 16 nas
  demais). `bandeiras_mestre.py` calcula os nomes a partir do disco, sem abrir o jogo.
- Marca da cor 1: vermelho XOR 1. Clube da Série B em vaga da Master League usa verde XOR 1 (0x20), e assim
  a mesma vaga recebe o escudo certo em qualquer liga.

## Nomes curtos
- Cinco tabelas de ponteiros: SELECT3, SELECTC, REPLAYS, SELFORM e RESULT. As telas de liga aceitam 10 letras.
- O título da ficha do time mostra só 9 letras.

## Master League
- Vagas 63 a 94. Elenco em SELECT.BIN 0x2ED0: pares (time de origem, posição no elenco dele).
- Número da camisa menos 1 em 0x34A8. O original já repete números nas vagas 68 e 74.
- Jogadores extras: início por time em 0x2A14 (u16), nomes em 0x1808 (10 bytes), atributos em 0x2B908 (12 bytes).
- O clube escolhido pelo jogador começa com o elenco fictício do jogo. É a regra original: os adversários e o
  mercado usam os elencos verdadeiros.
- Ligas "a" e "b": 20 clubes da série escolhida e 12 clubes originais.

## RAM útil para testes
- Participantes da liga: 0x800742B0 (16 bytes). Relógio da partida: 0x8007591C (u16).
- `--hidden-window` roda o jogo sem janela visível, e `present_shot` continua fotografando.
- `LNG_TEST_HIDDEN=1` com `LNG_SCRIPT` faz o mesmo no launcher; use `--launcher` se `skip_launcher` estiver ligado.

## Conferido em jogo (22/12/2026)
- Amistoso, liga, copa e Master League com partida até o intervalo ou o fim; pênaltis; All-Star até o menu da partida;
  edição; formação; mercado de transferências; prévia das 80 camisas; troca da liga pelo launcher.

## Falta conferir
- Replay de gol e replay salvo, editor de número, lista de nacionalidades.
- Na Master League, os jogadores fictícios podem mostrar um escudo no lugar da nacionalidade, quando o país
  deles deu lugar a um clube.

## Dois bancos de times na mesma sessão (mais de 95 times)
- O limite de 95 é do código do jogo. O mod não o aumenta: ele guarda os 95 times originais num segundo banco
  e troca com o triângulo no menu principal. Total: 95 originais + 40 clubes = 135 times diferentes.
- Limite: dois times de bancos diferentes não se enfrentam quando um deles só existe em um banco (Irlanda x Flamengo).
- Código: `tools/brasileirao/plugin/bancos.c`. Dados: `originais.webk`, criado pelo `build_mod.py` a partir do disco do
  usuário. Ele tem partes originais do jogo: uso pessoal, nunca publicar.
- Toda carga do disco passa por CdIntToPos (0x8004381C). Com o banco original ligado, o LBA de um arquivo alterado
  vira o LBA da cópia original, colocada depois do fim do disco.
- O que já está carregado no menu é trocado na hora: executável, SELECT.BIN e SELECT2.BIN na RAM; paletas das
  bandeiras (DAT2D.BIN 0x11024) na VRAM em (0,498).
- Menu principal ativo = palavra 0x801026A0 igual a 0x80102678 e palavra 0x800F1924 igual a 0xC. (O teste antigo, 0x801FFE68, lia o ponteiro do texto de ajuda e falhava com a tradução.) Botões do controle 1 = 0x8007583C (1 = apertado).
- Save de liga guarda só o número da vaga. Carregue cada save com o mesmo banco em que ele foi criado.
- Conferido em jogo: troca de ida e volta, todos os bytes do banco original na RAM e na VRAM, partida Escócia x Dinamarca,
  volta para Palmeiras x Bahia, grades da liga e da Master League originais. O triângulo não troca em submenu nem em partida.

## Escolha de time do Amistoso (escolha.c)

- Tela do SELECT2 com 368 x 480 pontos. Objeto 11 em 0x800F1B84: +4/+6 célula de cada lado, +0x16 vez (10 casa, 20 fora, 30 juntos, 50 pronto).
- As bandeiras das seleções ocupam 20 dos 24 pontos da ficha; em Senegal a sobra é preta, por isso são desenhadas com 20.
- Forças: SELECT.BIN +0x45FF0 (RAM 0x800C4B28), 5 bytes por time (ataque, defesa, força, velocidade, técnica), barra = valor + 1. `build_mod.py` calcula as dos clubes pelos elencos, na escala das 54 seleções.
- Só o Amistoso usa a tela nova. Pênaltis, Liga, Copa e Master League seguem com a original.
- Limitação: carregar um estado salvo do emulador perde os escudos em alta até reabrir o jogo (aparecem os pequenos).

## Cabelo e chuteiras apagados pela tela larga
- As figuras do cabelo e das chuteiras ficam na memória de vídeo em x 512..543, y 256..383, e sobem uma única vez, na abertura.
- Na saída da abertura o jogo chama `ClearImage` (0x8003913C) com a área (384, 0, 96, 480). Ela não é múltipla de 64, então
  a biblioteca limpa com um retângulo comum, e o runtime em tela larga empurra 64 pontos o que encosta na direita (regra do
  placar): apagava 448..543. `larga.c` troca essa limpeza pelo preenchimento da GPU, que não passa por essa regra.
- Visual automático dos jogadores: `visual()` no `build_mod.py`, sorteado pelo nome, sem relação com a pessoa real.
