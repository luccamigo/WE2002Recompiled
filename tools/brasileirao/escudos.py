"""Gera, no computador do jogador, os escudos dos clubes no lugar das bandeiras.

Uso:
    python tools/brasileirao/escudos.py --pacote <mods/texture-packs/SLPM-87056>

Baixa cada escudo da URL em clubes.csv e grava os PNG em <pacote>/replacements.
As imagens são dos clubes: não vão para o repositório nem para o .psxmod.
bandeiras.csv liga cada vaga ao nome da textura original (só o identificador).
bandeiras_placar.csv faz o mesmo para a bandeira maior da
abertura e do placar (mandante e visitante), e bandeiras_liga.csv para as
bandeirinhas das telas de liga e copa; bandeiras_info.csv, para a bandeira que
tremula nas informações do time; bandeiras_edicao.csv, para o modo de edição.
bandeiras_mestre.csv tem todos esses para as vagas da Master League. Precisa do Pillow.
"""
import argparse, csv, io, os, time, urllib.request
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, ImageDraw
from build_mod import DADOS, LIGAS, slots, vagas_mestre

# (largura, altura, quanto o jogo alarga a textura ao desenhar)
ESCOLHA = (24 * 16, 16 * 16, 1.5)     # tela de escolha
PLACAR = (64 * 8, 28 * 8, 1 / 1.6)  # bandeira da abertura e da faixa de gol: aparece estreitada
MINI = (24 * 3, 8 * 3, 1 / 1.65)     # bandeira do placar pequeno: 3x, o tamanho em que aparece na tela
LIGA = (16 * 3, 16 * 3, 1.5)          # bandeirinha das telas de liga e copa
INFO = (64 * 8, 28 * 8, 1 / 1.85)      # bandeira tremulando nas informações do time


def ler(nome):
    with open(os.path.join(DADOS, nome), encoding='utf-8-sig') as f:
        return list(csv.DictReader(f))


def baixa(url):
    req = urllib.request.Request(url, headers={'User-Agent': 'Mozilla/5.0'})
    for tentativa in range(4):  # o servidor às vezes derruba a conexão
        try:
            with urllib.request.urlopen(req, timeout=30) as r:
                dados = r.read()
            break
        except OSError:
            if tentativa == 3:
                raise
            time.sleep(2 ** tentativa)
    img = Image.open(io.BytesIO(dados)).convert('RGBA')
    # Alguns escudos vêm com fundo branco chapado: apaga só o que toca os cantos.
    for x, y in ((0, 0), (img.width - 1, 0), (0, img.height - 1), (img.width - 1, img.height - 1)):
        r, g, b, a = img.getpixel((x, y))
        if a > 250 and min(r, g, b) > 240:
            ImageDraw.floodfill(img, (x, y), (255, 255, 255, 0), thresh=40)
    return img


def quadro(img, larg, alt, estica):
    """Centra o escudo; estica = quanto o jogo alarga a textura ao desenhar."""
    img = img.crop(img.getbbox())
    k = min(larg * estica / img.width, alt / img.height)
    img = img.resize((max(1, round(img.width * k / estica)), max(1, round(img.height * k))), Image.LANCZOS)
    q = Image.new('RGBA', (larg, alt), (0, 0, 0, 0))
    q.alpha_composite(img, ((larg - img.width) // 2, (alt - img.height) // 2))
    return q


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--pacote', required=True)
    a = ap.parse_args()
    clubes = ler('clubes.csv')
    sa, sb = slots()
    vaga = dict(zip([c['id'] for c in clubes if c['serie'] == 'A'], sa))
    vaga.update(zip([c['id'] for c in clubes if c['serie'] == 'B'], sb))
    formatos = {'bandeiras': ESCOLHA, 'bandeiras_placar': PLACAR, 'bandeiras_mini': MINI, 'bandeiras_liga': LIGA,
                'bandeiras_info': INFO, 'bandeiras_edicao': MINI}
    linhas = {(c['id'], tipo): [] for c in clubes for tipo in formatos}
    for tipo in formatos:
        texturas = {}
        for p in ler(tipo + '.csv'):
            texturas.setdefault(int(p['vaga']), []).append(p['textura'])
        for i, t in vaga.items():
            linhas[i, tipo] += texturas[t]
    serie = {c['id']: c['serie'] for c in clubes}
    no_mestre = {(t, serie[i]): i for _, _, s in LIGAS for t, i in vagas_mestre(clubes, s).items()}
    for p in ler('bandeiras_mestre.csv'):
        linhas[no_mestre[int(p['vaga']), p['serie']], p['formato']].append(p['textura'])
    with ThreadPoolExecutor(4) as ex:
        imagens = list(ex.map(lambda c: baixa(c['escudo_url']), clubes))
    out = os.path.join(a.pacote, 'replacements')
    os.makedirs(out, exist_ok=True)
    n = 0
    for c, img in zip(clubes, imagens):
        for tipo, formato in formatos.items():
            q = quadro(img, *formato)
            for textura in linhas[c['id'], tipo]:
                q.save(os.path.join(out, textura))
                n += 1
    print('escudos:', len(clubes), 'arquivos:', n, '->', out)


if __name__ == '__main__':
    main()
