# Mod Brasileirão 2026 (Séries A e B)

Mod do WE2002 Recompiled com os 40 clubes das Séries A e B de 2026.

## Onde está cada parte

| Caminho | O que é |
| --- | --- |
| `mods/brasileirao/dados/clubes.csv` | 40 clubes: série, nome, sigla, cores, escudo e fonte |
| `mods/brasileirao/dados/jogadores.csv` | Elencos completos com posição no WE, idade, altura, pé, valor e atributos estimados |
| `tools/brasileirao/fetch_rosters.py` | Refaz as duas planilhas a partir do Transfermarkt |
| `mods/preloaded/packages/br.brasileirao/0.1.0/` | Pacote `.psxmod` (ainda rascunho) |

Atualizar os dados:

```sh
python -I tools/brasileirao/fetch_rosters.py mods/brasileirao/dados
```

## Como os dados foram montados

- **Clubes:** listas da Série A (BRA1) e Série B (BRA2) do Transfermarkt, temporada 2026 (o site chama de `saison_id=2025`).
- **Cores:** do Transfermarkt quando existem; senão, cores tradicionais preenchidas à mão (`cores_fonte = manual`, conferir).
- **Escudos:** só o link da imagem (`escudo_url`). As imagens não vão para o repositório, porque são marcas dos clubes.
- **Jogadores no jogo:** `no_jogo = 1` marca os 23 mais valiosos de cada clube, sempre com pelo menos 3 goleiros quando o clube tem 3.
- **Atributos:** estimativa inicial. O nível geral (55 a 95) vem do valor de mercado comparado com os 40 clubes, e depois cada atributo é ajustado pela posição. Jogador sem valor no site fica com 55. Revisar à mão os principais.
- **Nomes no jogo:** sem acento, em maiúsculas, até 12 letras. É um limite provisório.

## O que ainda depende do disco (SLPM-87056)

1. **Vagas de time:** quantas equipes o jogo tem e quais podem ser trocadas. Se forem menos de 40, a Série B vai substituir seleções, ou parte dela fica de fora.
2. **Formato dos dados:** onde ficam nomes, elencos, uniformes e atributos, e em que codificação. A versão japonesa pode usar caracteres próprios.
3. **Limites reais:** jogadores por time (hoje 23), tamanho dos nomes (hoje 12) e escala dos atributos (hoje de 1 a 99).
4. **Lista de atributos do WE2002:** as 8 colunas atuais são genéricas e serão convertidas nos atributos do jogo.
5. **Hashes e posições:** `disc_sha256`, `disc_files` e as posições dos `[[overlay]]` no manifesto.
6. **Texturas de uniforme e escudo:** formato das imagens do jogo, para converter as cores e os escudos.

Com o disco em `Windows/disc/WE2002.bin` e `WE2002.cue`, o próximo passo é mapear o arquivo de times e preencher o manifesto.
