# Mod Brasileirão 2026 (Séries A e B)

Mod do WE2002 Recompiled com os 40 clubes das Séries A e B de 2026.

## Onde está cada parte

| Caminho | O que é |
| --- | --- |
| `mods/brasileirao/dados/clubes.csv` | 40 clubes: série, nome, sigla, cores, escudo e fonte |
| `mods/brasileirao/dados/jogadores.csv` | Elencos completos com posição no WE, idade, altura, pé, valor e atributos estimados |
| `tools/brasileirao/fetch_rosters.py` | Refaz as duas planilhas a partir do Transfermarkt |
| `mods/brasileirao/dados/uniformes.csv` | Desenho e cores dos uniformes |
| `mods/brasileirao/dados/bandeiras*.csv` | Nome da textura que cada escudo substitui |
| `tools/brasileirao/build_mod.py` | Monta o mod a partir dos dados e do seu disco |
| `tools/brasileirao/texturas.py` | Uniformes, bandeiras da torcida e nomes da abertura |
| `tools/brasileirao/previa.py` | Camisas da tela de opções da partida |
| `tools/brasileirao/escudos.py` | Baixa os escudos e cria o pacote de texturas |
| `tools/brasileirao/bandeiras_mestre.py` | Calcula os nomes das bandeiras da Master League (`bandeiras_mestre.csv`) |
| `mods/brasileirao/manifest.toml.rascunho` | Rascunho do manifesto (fora de `mods/preloaded`, que exige pacote completo) |

Atualizar os dados:

```sh
python -I tools/brasileirao/fetch_rosters.py mods/brasileirao/dados
```

Montar o mod e os escudos:

```sh
python tools/brasileirao/build_mod.py --disc-files <arquivos extraídos do seu disco> --out <saída>
python tools/brasileirao/escudos.py --pacote <mods/texture-packs/SLPM-87056>
```

No launcher, em Mods, a opção **Liga** escolhe o que entra: Séries A e B, só a A ou só a B. As vagas que
sobram ficam com as seleções originais. A Master League recebe 32 clubes (séries A e B) ou os 20 da série
escolhida e 12 originais. Depois de trocar a liga, comece uma sessão nova: um save state
gravado com outra liga mistura os dados.

No menu principal, o **triângulo** troca entre os times do mod e os 95 originais, sem fechar o jogo. São 135
times diferentes na mesma sessão. Um clube e a seleção que ele substituiu não se enfrentam. Carregue cada save
com os mesmos times em que ele foi criado. Precisa do arquivo `originais.webk`, que o `build_mod.py` cria a partir
do seu disco. Ele é só para uso pessoal: tem partes originais do jogo.

**Uso pessoal:** o `.psxmod` gerado contém partes recomprimidas do jogo original, e os escudos
são marcas dos clubes. Não publique nenhum dos dois. Cada pessoa gera o seu, com o próprio disco.

## Como os dados foram montados

- **Clubes:** listas da Série A (BRA1) e Série B (BRA2) do Transfermarkt, temporada 2026 (o site chama de `saison_id=2025`).
- **Cores:** do Transfermarkt quando existem; senão, cores tradicionais preenchidas à mão (`cores_fonte = manual`, conferir).
- **Escudos:** só o link da imagem (`escudo_url`). As imagens não vão para o repositório, porque são marcas dos clubes.
- **Jogadores no jogo:** `no_jogo = 1` marca os 23 mais valiosos de cada clube, sempre com pelo menos 3 goleiros quando o clube tem 3.
- **Atributos:** estimativa inicial. O nível geral (55 a 95) vem do valor de mercado comparado com os 40 clubes, e depois cada atributo é ajustado pela posição. Jogador sem valor no site fica com 55. Revisar à mão os principais.
- **Nomes no jogo:** sem acento; jogador com até 8 letras, clube com até 12, e até 10 nas telas de liga.

O que se sabe dos arquivos do jogo, e o que falta conferir, está em `PESQUISA.md`.

## Escolha de time

Em Amistoso, Pênaltis, Liga, Copa e Master League: primeiro a liga (Série A, Série B ou Seleções), depois o time, com escudo grande e barras de força calculadas pelo elenco. Quadrado sorteia, círculo confirma, X volta.

## Tela larga e jogadores sem tremer

Duas opções no launcher, em Mods:

- **Formato da tela:** larga (16:9, com mais campo visível e placar, nomes e radar nos cantos) ou original (4:3).
- **Jogadores sem tremer:** desenha cada vértice na posição exata, sem arredondar para o pixel.

O código está em `tools/brasileirao/plugin/larga.c`. Save state gravado numa versão anterior do executável pode não abrir na nova; o memory card continua valendo.
