"""Gera plugin/fonte.h: letras latinas com acento, em retângulos, a partir de uma fonte livre (OFL).

uso: python gera_fonte.py RobotoCondensed.ttf saida.h [previa.png]
Cada letra vira uma lista de retângulos (x, y, largura, altura, brilho 1..3). O jogo não ganha
textura nova: o plugin desenha os retângulos direto, então nenhuma tela perde espaço de vídeo.
"""
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

LETRAS = [chr(c) for c in range(33, 127)] + list('áàâãéêíóôõúüçÁÀÂÃÉÊÍÓÔÕÚÜÇºª°–²³×«»¡¿ñÑ')
ICONES = '\x01\x02\x03\x04'                 # círculo, xis, quadrado, triângulo
# nome, altura da maiúscula, esticada na horizontal, peso, linha de base, altura da linha
FONTES = [('G', 15, .86, 700, 20, 25), ('B', 11, .90, 650, 14, 18), ('BC', 11, .72, 600, 14, 18),
          ('N', 9, .92, 560, 12, 16), ('C', 9, .76, 540, 12, 16), ('S', 8, .72, 540, 10, 13), ('M', 7, .92, 560, 8, 10)]
Z = 16


def icone(i, cap, base, alt):
    s = cap + 1
    im = Image.new('L', (s * Z, alt * Z)); d = ImageDraw.Draw(im)
    t, y0, g, m = Z * 3 // 2, (base - s) * Z, s * Z, Z // 2
    a, b, c, e = m, y0 + m, g - m, y0 + g - m
    if i == 0: d.ellipse((a, b, c, e), outline=255, width=t)
    if i == 1: d.line((a, b, c, e), 255, t); d.line((a, e, c, b), 255, t)
    if i == 2: d.rectangle((a, b, c, e), outline=255, width=t)
    if i == 3: d.line((g // 2, b, c, e, a, e, g // 2, b, c, e), 255, t)
    return im, s + 1


def glifo(f, ch, sx, base, alt):
    larg = f.getlength(ch)
    im = Image.new('L', (int(larg + 6 * Z), alt * Z))
    ImageDraw.Draw(im).text((2 * Z, base * Z), ch, 255, f, anchor='ls')
    n = max(1, round(larg * sx / Z))
    # a letra inteira cabe na largura arredondada: cada coluna final cobre a mesma fatia do desenho
    im = im.crop((2 * Z, 0, int(2 * Z + larg), alt * Z)).resize((n * Z, alt * Z), Image.BILINEAR)
    return im, n


def reduz(im, n, alt):
    a = np.asarray(im, float)[:alt * Z, :n * Z]
    a = np.pad(a, ((0, 0), (0, max(0, n * Z - a.shape[1]))))
    a = a.reshape(alt, Z, n, Z).mean((1, 3)) / 255
    return np.digitize(a, (.2, .45, .72))


def retangulos(a):
    a, out = a.copy(), []
    for y in range(a.shape[0]):
        for x in range(a.shape[1]):
            v = a[y, x]
            if not v: continue
            w = 1
            while x + w < a.shape[1] and a[y, x + w] == v: w += 1
            h = 1
            while y + h < a.shape[0] and (a[y + h, x:x + w] == v).all(): h += 1
            h1 = 1
            while y + h1 < a.shape[0] and a[y + h1, x] == v: h1 += 1
            if h1 > w * h: w, h = 1, h1
            a[y:y + h, x:x + w] = 0
            out.append((x, y, w, h, int(v)))
    return out


def main():
    ttf, saida = sys.argv[1:3]
    rs, gl, fo, prev = [], [], [], []
    for nome, cap, sx, peso, base, alt in FONTES:
        f = ImageFont.truetype(ttf, 100); f.set_variation_by_axes([peso])
        x0, y0, x1, y1 = f.getbbox('H', anchor='ls')
        f = ImageFont.truetype(ttf, round(100 * cap * Z / (y1 - y0))); f.set_variation_by_axes([peso])
        tabela = [None] * 256
        for i, ch in enumerate(ICONES):
            im, n = icone(i, cap, base, alt); tabela[ord(ch)] = (reduz(im, n, alt), n)
        for ch in LETRAS:
            im, n = glifo(f, ch, sx, base, alt)
            cod = {'–': 0x96}.get(ch) or ch.encode('latin-1')[0]
            tabela[cod] = (reduz(im, n, alt), n)
        fo.append((nome, alt, len(gl), max(3, round(f.getlength(' ') * sx / Z))))
        for t in tabela:
            r = retangulos(t[0]) if t else []
            gl.append((len(rs), len(r), t[1] if t else 0)); rs += r
        prev.append((tabela, alt, fo[-1][3]))
    with open(saida, 'w', encoding='utf-8', newline='\n') as o:
        o.write('/* Gerado por tools/traducao/gera_fonte.py a partir da Roboto Condensed (licença OFL 1.1). */\n')
        o.write('typedef struct { unsigned char x, y, w, h, v; } Ret;\n')
        o.write('typedef struct { unsigned short r; unsigned char n, w; } Glifo;\n')
        o.write('typedef struct { unsigned char alt, esp; unsigned short g; } Fonte;\n')
        o.write('enum { %s, NFONTES };\n' % ', '.join('F_' + f[0] for f in fo))
        o.write('static const Fonte fontes[NFONTES] = { %s };\n' % ', '.join('{%d,%d,%d}' % (a, e, g) for _, a, g, e in fo))
        def bloco(tipo, itens):
            o.write('static const %s = {\n' % tipo)
            for i in range(0, len(itens), 12):
                o.write(','.join('{%s}' % ','.join(map(str, t)) for t in itens[i:i + 12]) + ',\n')
            o.write('};\n')
        bloco('Glifo glifos[]', gl); bloco('Ret rets[]', rs)
    print('retângulos', len(rs), 'média por letra', len(rs) / len(LETRAS) / len(FONTES), [(f[0], f[3]) for f in fo])
    if len(sys.argv) > 3:
        W = np.zeros((sum(p[1] * 2 + 6 for p in prev), 512), int); y = 0
        for tab, alt, esp in prev:
            for linha in ('Configurações do jogo: não é possível salvar! ÁÉÍÓÚÇÃÕ 0123456789', 'Partida, exibição, cartão de memória (90 min) Confirma \x01 Cancela \x02 \x03 \x04 JOGADOR'):
                x = 4
                for ch in linha:
                    if ch == ' ': x += esp; continue
                    a, n = tab[ch.encode('latin-1')[0]]
                    if x + n < 512: W[y:y + alt, x:x + n] = a
                    x += n
                y += alt + 2
            y += 2
        Image.fromarray((W * 80 + 10).astype(np.uint8)).resize((1280, W.shape[0] * 2), Image.NEAREST).save(sys.argv[3])


main()
