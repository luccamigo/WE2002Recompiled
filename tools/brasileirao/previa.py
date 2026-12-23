"""Camisas da tela de opções da partida (prévia do uniforme) e da lista de times.

SELECT2.BIN (base 0x800CB000), 190 uniformes (time*2 + reserva):
- paletas em 0x2A040, 16 cores cada;
- lista de peças: ponteiro em 0x37210 + 4*uniforme; peça de 10 bytes
  <larg, alt, u, v, dx s16, dy s16, fim (0xFF), uniforme>. A primeira fica por cima.
  As duas primeiras são as mangas compridas: o jogo pula as duas com tempo quente.
As peças vêm de uma folha 256x256 de 4 bits enviada em quatro pedaços por DATSEL e
DATSEL2 (iguais). As linhas 200 a 239 estão vazias: ali entram os nossos padrões. A folha
do modo de edição (EDTR_2D) é outra e fica como está.
"""
import struct

import numpy as np

import texturas as T

BASE = 0x800CB000
PALETAS, PTRS = 0x2A040, 0x37210
ARQS = {'BIN/DATSEL.BIN': 0x35F18, 'BIN/DATSEL2.BIN': 0x1E71C}
PADROES = ('liso', 'listras', 'aros', 'faixa', 'peito', 'metade')
X0, Y0, LARG, ALT, Y_FOLHA = 15, 10, 24, 33, 200     # recorte do tronco e onde ele vai na folha
CAMISA, ESCURO, CAMISA2 = 15, 3, 6
# mangas, gola, tronco liso, cintura e calção do próprio jogo
PECAS = [(16, 24, 0, 128, -55, 79), (16, 24, 16, 128, -18, 79), (16, 16, 96, 96, -37, 62),
         (40, 32, 40, 32, -49, 65), (24, 8, 24, 96, -41, 97), (24, 24, 128, 0, -41, 104)]


def _pixels(b, recs, base):
    """Quatro pedaços de 32x128 palavras -> folha 256x256 de índices."""
    f = np.zeros((256, 256), np.uint8)
    for r in recs:
        v = np.frombuffer(T.descomprime(b, r[6] - base)[0], np.uint8, 64 * 128).reshape(128, 64)
        x, y = (r[1] - 384) * 4, r[2] - 256
        f[y:y + 128, x:x + 128:2], f[y:y + 128, x + 1:x + 128:2] = v & 15, v >> 4
    return f


def _tronco(f):
    """Máscara do tronco: pontos de camisa das peças do jogo, na posição da figura."""
    g = np.zeros((66, 56), np.uint8)
    for w, h, u, v, dx, dy in reversed(PECAS[:5]):
        q = f[v:v + h, u:u + w]
        a = g[dy - 62:dy - 62 + h, dx + 55:dx + 55 + w]
        a[q[:, :a.shape[1]] > 0] = q[:, :a.shape[1]][q[:, :a.shape[1]] > 0]
    return g[Y0:Y0 + ALT, X0:X0 + LARG]


def _padroes(f):
    t = _tronco(f)
    y, x = np.mgrid[0:ALT, 0:LARG]
    corpo = np.isin(t, (3, 6, 7, 15))
    segunda = {'liso': x < 0, 'listras': (x + 1) // 3 % 2 == 1, 'aros': y // 4 % 2 == 1,
               'faixa': np.abs(x * 1.2 - y + 2) <= 3.2, 'peito': (y >= 9) & (y < 15), 'metade': x >= 11}
    out = {}
    for p in PADROES:
        q = np.where(segunda[p], CAMISA2, np.where(t == 3, ESCURO, CAMISA))
        out[p] = np.where(corpo, q, 0).astype(np.uint8)
    return out


def _folha(nome, b):
    i = ARQS[nome]
    b = bytearray(b)
    recs = [struct.unpack_from('<6HI', b, k) for k in (i - 32, i - 16, i, i + 16)]
    assert [r[1:5] for r in recs] == [(384, 256, 32, 128), (416, 256, 32, 128), (384, 384, 32, 128), (416, 384, 32, 128)]
    base = T.BASE
    f = _pixels(b, recs, base)
    assert not f[Y_FOLHA:Y_FOLHA + ALT, :LARG * len(PADROES)].any(), nome
    for k, q in enumerate(_padroes(f).values()):
        f[Y_FOLHA:Y_FOLHA + ALT, k * LARG:(k + 1) * LARG] = q
    # recomprime os quatro no lugar: a nossa compressão é melhor e paga o desenho novo
    ini = min(r[6] for r in recs) - base
    fim = max(T.descomprime(b, r[6] - base)[1] for r in recs)
    pos = ini
    for k, r in enumerate(recs):
        x, y = (r[1] - 384) * 4, r[2] - 256
        q = f[y:y + 128, x:x + 128]
        c = T.comprime((q[:, 0::2] | q[:, 1::2] << 4).tobytes())
        pos += -pos % 4
        recs[k] = (r[:6] + (base + pos,), pos, c)
        pos += len(c)
    assert pos <= fim, (nome, pos, fim)
    for k, (r2, p, c) in enumerate(recs):
        b[p:p + len(c)] = c
        struct.pack_into('<6HI', b, i - 32 + 16 * k, *r2)
    return bytes(b)


def _paleta(orig, u, suf):
    c = {k: T.hexa(u[k + suf]) for k in ('camisa', 'camisa2', 'calcao', 'manga')}
    p = np.asarray(orig).copy()
    cam, m, cal = c['camisa'], c['manga'], c['calcao']
    for i, cor, tom in ((CAMISA, cam, 1), (ESCURO, cam, .72), (CAMISA2, c['camisa2'], 1), (7, m, .8),
                        (5, m, 1), (4, m, .85), (2, m, .72), (8, m, .8),
                        (14, cal, 1), (11, cal, .85), (12, cal, .85), (13, cal, .7), (10, c['camisa2'], 1)):
        p[i] = T.cor15(cor, tom)
    p[1] = T.cor15((30, 30, 30))
    p[9] = T.cor15((150, 150, 150))
    return p


def aplica(ler, times):
    s = bytearray(ler('SELECT2.BIN'))
    ptr = lambda k: struct.unpack_from('<I', s, PTRS + 4 * k)[0] - BASE
    livres = []
    for t in times:
        for k in (2 * t, 2 * t + 1):
            a = o = ptr(k)
            while True:
                assert s[o + 9] == k, (t, k, hex(o))
                o += 10
                if s[o - 2] == 255:
                    break
            livres.append([a, o])
    livres.sort()
    junto = []
    for a, o in livres:
        if junto and junto[-1][1] == a:
            junto[-1][1] = o
        else:
            junto.append([a, o])
    for t, d in times.items():
        for suf, k in (('', 2 * t), ('_r', 2 * t + 1)):
            o = PALETAS + 32 * k
            s[o:o + 32] = _paleta(np.frombuffer(bytes(s[o:o + 32]), '<u2'), d['uniforme'], suf).astype('<u2').tobytes()
            ov = (LARG, ALT, PADROES.index(d['uniforme']['padrao' + suf]) * LARG, Y_FOLHA, X0 - 55, Y0 + 62)
            itens = PECAS[:2] + [ov] + PECAS[2:]
            vao = next(v for v in junto if v[1] - v[0] >= 10 * len(itens))
            struct.pack_into('<I', s, PTRS + 4 * k, BASE + vao[0])
            for i, it in enumerate(itens):
                struct.pack_into('<4B2h2B', s, vao[0], *it, 255 if i == len(itens) - 1 else 0, k)
                vao[0] += 10
    fora = {'SELECT2.BIN': bytes(s)}
    for n in ARQS:
        fora[n] = _folha(n, ler(n))
    return fora
