"""Uniformes, bandeiras de torcida e nomes de abertura do Brasileirão.

Formato (validado no jogo em 22/12/2026, ver mods/brasileirao/PESQUISA.md):
- BIN/TEX_NN.BIN: 12 ponteiros (base 0x800F0000) para registros de 16 bytes
  <tipo u8, u8, x, y, larg, alt, 0, origem u32>. Tipo 0x0A = imagem comprimida,
  0x09 = paleta crua de 256 cores, 0xFF = fim da lista (obrigatório em cada uma).
- BIN/T_NAME.BIN: 28 imagens 128x128 de 4 bits, 4 times por imagem.
Tudo aqui sai dos arquivos do disco do próprio usuário; nada do jogo vai ao repositório.
"""
import hashlib
import os
import struct
import tempfile
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image, ImageDraw, ImageFont

BASE = 0x800F0000
IMGS = (0, 9, 2, 10, 7, 11)       # partes que são imagem
CLUTS = (1, 3, 4, 5, 8)
TONS = 20                          # tons por área
AREAS = ('camisa', 'camisa2', 'calcao', 'meiao', 'manga', 'detalhe', 'extra')
MAX_NOME = 126


# ---------- compressão da Konami ----------
def descomprime(s, p=0):
    o, f = bytearray(), 0
    while True:
        f >>= 1
        if not f & 0x100:
            f = s[p] | 0xFF00; p += 1
        b = s[p]; p += 1
        if not f & 1:
            o.append(b); continue
        if b & 0xC0 == 0xC0:
            if b == 0xFF:
                return bytes(o), p
            n = b - 0xB8
            o += s[p:p + n]; p += n; continue
        if b & 0x80:
            n, d = (b >> 4) - 6, (b & 15) + 1
        else:
            d = (b & 3) << 8 | s[p]; p += 1
            n = (b >> 2) + 3
        if not 0 < d <= len(o):
            raise ValueError('distância inválida')
        for _ in range(n):
            o.append(o[-d])


def comprime(dados):
    """Versão com cache em disco (pasta temporária): refazer o mod fica rápido."""
    arq = os.path.join(tempfile.gettempdir(), 'brasileirao-lz', hashlib.sha256(dados).hexdigest())
    if os.path.exists(arq):
        c = open(arq, 'rb').read()
        if descomprime(c)[0] == dados:
            return c
    c = _comprime(dados)
    os.makedirs(os.path.dirname(arq), exist_ok=True)
    tmp = '%s.%d' % (arq, os.getpid())
    open(tmp, 'wb').write(c)
    os.replace(tmp, arq)
    return c


def _comprime(dados):
    """Inverso de descomprime(): escolha ótima por programação dinâmica (custo em bits)."""
    n = len(dados)
    ult, melhor = {}, [(0, 0)] * n
    for i in range(n):               # maior repetição até 1023 bytes atrás
        k = dados[i:i + 2]
        L = D = 0
        for j in reversed(ult.get(k, ())):
            if i - j > 1023:
                break
            if L and (i + L >= n or dados[j + L] != dados[i + L]):
                continue             # não tem como ser maior que a atual
            m = 2
            while m < 34 and i + m < n and dados[j + m] == dados[i + m]:
                m += 1
            if m > L:
                L, D = m, i - j
                if m == 34:
                    break
        melhor[i] = (L, D)
        ult.setdefault(k, []).append(i)
    custo, passo = [0] * (n + 1), [None] * n
    for i in range(n - 1, -1, -1):
        c, s = custo[i + 1] + 9, ('l', 1, 0)
        L, D = melhor[i]
        for m in range(3, L + 1):
            v = custo[i + m] + 17
            if v < c:
                c, s = v, ('m', m, D)
        for d in range(1, 17):       # repetição curta: 2 a 5 bytes, até 16 atrás
            if d > i:
                break
            m = 0
            while m < 5 and i + m < n and dados[i + m] == dados[i + m - d]:
                m += 1
            for q in range(2, m + 1):
                v = custo[i + q] + 9
                if v < c:
                    c, s = v, ('c', q, d)
        custo[i], passo[i] = c, s
    itens, i = [], 0
    while i < n:
        t, m, d = passo[i]
        if t == 'l':
            itens.append((0, dados[i:i + 1]))
        elif t == 'm':
            itens.append((1, bytes([(m - 3) << 2 | d >> 8, d & 255])))
        else:
            itens.append((1, bytes([(m + 6) << 4 | d - 1])))
        i += m
    itens.append((1, b'\xff'))
    out = bytearray()
    for k in range(0, len(itens), 8):
        g = itens[k:k + 8]
        out.append(sum(b << j for j, (b, _) in enumerate(g)))
        for _, x in g:
            out += x
    assert descomprime(bytes(out))[0] == dados
    return bytes(out)


# ---------- TEX_NN ----------
class Tex:
    def __init__(self, b):
        self.recs, self.dados = [], []
        for p in struct.unpack_from('<12I', b):
            if not p:
                self.recs.append(None); self.dados.append(None); continue
            r = struct.unpack_from('<6HI', b, p - BASE)
            s = r[6] - BASE
            if r[0] & 255 == 0x0A:
                _, e = descomprime(b, s)
                self.dados.append(b[s:e])
            else:
                self.dados.append(b[s:s + 512])
            self.recs.append(r)

    def imagem(self, k):
        r = self.recs[k]
        # a bandeira traz linhas sobrando depois da área enviada
        return np.frombuffer(descomprime(self.dados[k])[0], np.uint8, r[3] * 2 * r[4]).reshape(r[4], r[3] * 2).copy()

    def poe(self, k, img):
        self.dados[k] = comprime(img.astype(np.uint8).tobytes())

    def paleta(self, k):
        return np.frombuffer(self.dados[k], '<u2').copy()

    def poe_paleta(self, k, p):
        self.dados[k] = np.asarray(p, '<u2').tobytes()

    def monta(self):
        out, src = bytearray(48), {}
        for k in range(12):
            if self.recs[k]:
                out += b'\0' * (-len(out) % 4)
                src[k] = len(out); out += self.dados[k]
        out += b'\0' * (-len(out) % 4)
        for k in range(12):
            if self.recs[k]:
                struct.pack_into('<I', out, 4 * k, BASE + len(out))
                out += struct.pack('<6HI', *self.recs[k][:6], BASE + src[k])
                out += b'\xff' + b'\0' * 15   # fim da lista: sem isto o jogo segue lendo e estraga a VRAM
        return bytes(out)


def rgb(p):
    p = np.asarray(p)
    return np.stack([p & 31, p >> 5 & 31, p >> 10 & 31], -1).astype(np.float32)


def cor15(c, tom=1.0):
    r, g, b = (int(min(31, max(0, round(v / 255 * 31 * tom)))) for v in c)
    v = r | g << 5 | b << 10
    return v or 0x0421                # 0 seria transparente


def hexa(s):
    s = s.lstrip('#')
    return tuple(int(s[i:i + 2], 16) for i in (0, 2, 4))


def area_map():
    """(imagem 0/2, imagem 9/10) -> índice da área, -1 = não mexer."""
    A = {n: i for i, n in enumerate(AREAS)}
    a, b = np.full((128, 128), -1), np.full((128, 128), -1)
    a[0:30, 0:64] = A['camisa']
    a[30:48, 0:64] = A['calcao']
    a[48:66, 0:32] = A['meiao']
    a[48:66, 32:48] = A['calcao']
    a[66:80, 0:64] = A['manga']
    b[0:128, 0:32] = A['extra']
    for y0, y1 in ((0, 56), (71, 79), (82, 107)):
        b[y0:y1, 32:64] = A['manga']
    return a, b


def molde(texs):
    """Sombra média das 63 seleções (0..1) e pontos transparentes, por imagem."""
    A = area_map()
    r = []
    for par, pal, mapa in (((0, 2), (1, 3), A[0]), ((9, 10), (1, 3), A[1])):
        som, vaz = [], []
        for t in texs:
            for k, c in zip(par, pal):
                ix = t.imagem(k); L = rgb(t.paleta(c))[ix].sum(-1)
                for a in range(len(AREAS)):
                    m = mapa == a
                    if m.any():
                        L[m] = L[m] / max(6, np.percentile(L[m], 90))
                som.append(L); vaz.append(t.paleta(c)[ix] == 0)
        r.append((np.clip(np.median(som, 0), 0.25, 1.0), np.mean(vaz, 0) > 0.6))
    return r


def desenho(padrao, mapa, k):
    """Aplica listras/faixas na camisa: troca a área camisa por camisa2 em parte dos pontos."""
    m = mapa.copy()
    y, x = np.mgrid[0:128, 0:128]
    cam = mapa == 0
    if k == 0:
        if padrao == 'listras':
            m[cam & ((x + 3) // 5 % 2 == 1)] = 1
        elif padrao == 'aros':
            m[cam & (y >= 8) & ((y - 8) // 5 % 2 == 1)] = 1
        elif padrao == 'faixa':       # faixa diagonal no peito e nas costas
            m[cam & (np.abs((x % 42) - 6 - (y - 4)) <= 3)] = 1
        elif padrao == 'peito':       # uma faixa horizontal
            m[cam & (y >= 13) & (y < 18)] = 1
        elif padrao == 'metade':
            m[cam & (x % 42 >= 21)] = 1
    return m


def indices(orig, mapa, sombra, vazio, passo=1):
    s0 = np.clip(((1 - sombra) / 0.75 * (TONS - 1) / passo).round() * passo, 0, TONS - 1).astype(int)
    out = orig.copy()
    ok = mapa >= 0
    out[ok] = (1 + mapa * TONS + s0)[ok]
    out[ok & vazio] = 0
    return out


def paleta_kit(orig, cores, numero):
    p = np.asarray(orig).copy()
    for i, a in enumerate(AREAS):
        for s in range(TONS):
            p[1 + i * TONS + s] = cor15(cores[a], 1 - s / (TONS - 1) * 0.75)
    base = rgb(p[240:244]).sum(-1)
    top = max(base.max(), 1)
    for j in range(4):
        if p[240 + j]:
            p[240 + j] = cor15(numero, max(0.45, base[j] / top))
    return p


def goleiro_amarelo(orig):
    p = np.asarray(orig).copy()
    luz = rgb(p).max(-1)
    top = np.percentile(luz[1:240][p[1:240] > 0], 95)
    for i in range(1, 256):
        if p[i]:
            p[i] = cor15((20, 20, 20) if i >= 240 else (250, 205, 30), 1 if i >= 240 else min(1, .25 + .75 * luz[i] / top))
    return p


def bandeira(irlanda, cores):
    """Paleta nova para a bandeira tricolor da Irlanda (3 faixas verticais)."""
    p = irlanda.copy()
    for i, v in enumerate(p):
        if not v:
            continue
        r, g, b = rgb(v)
        t = max(r, g, b)
        if t - min(r, g, b) <= 5:
            c, tom = cores[1], t / 31
        elif g > r:
            c, tom = cores[0], min(1, t / 19)
        else:
            c, tom = cores[2], min(1, t / 26)
        p[i] = cor15(c, max(tom, 0.2))
    return p


# ---------- T_NAME ----------
def fonte(tam):
    for f in ('arialbi.ttf', 'DejaVuSans-BoldOblique.ttf'):
        try:
            return ImageFont.truetype(f, tam)
        except OSError:
            pass
    raise SystemExit('Falta uma fonte negrito itálico (arialbi.ttf)')


def nomes_abertura(b, nomes, mapa=map):
    """nomes: {vaga: texto}. Reescreve só as imagens que mudam."""
    tab = struct.unpack_from('<I', b, 0)[0]
    tab = tab - BASE if tab >= BASE + 0x1000 and tab < BASE + len(b) else None
    tab = 0xD1AC if tab is None else tab
    recs, q = [], tab
    while b[q] == 0x0A:
        recs.append(struct.unpack_from('<6HI', b, q)); q += 16
    out, novos, brutos = bytearray(b[:4]), [], []
    for i, r in enumerate(recs):
        s = r[6] - BASE
        bruto, _ = descomprime(b, s)
        muda = {t: n for t, n in nomes.items() if t // 4 == i}
        if muda:
            v = np.frombuffer(bruto, np.uint8).reshape(128, 64)
            im = np.zeros((128, 128), np.uint8); im[:, 0::2] = v & 15; im[:, 1::2] = v >> 4
            for t, nome in muda.items():
                y = t % 4 * 32
                im[y:y + 32] = 0
                im[y:y + 32] = letra(nome)
            bruto = (im[:, 0::2] | im[:, 1::2] << 4).tobytes()
        brutos.append(bruto)
    for r, dado in zip(recs, mapa(comprime, brutos)):
        out += b'\0' * (-len(out) % 4)
        novos.append((r, len(out))); out += dado
    out += b'\0' * (-len(out) % 4)
    struct.pack_into('<I', out, 0, BASE + len(out))
    for r, s in novos:
        out += struct.pack('<6HI', *r[:6], BASE + s)
    return bytes(out + b[q:])


def letra(nome):
    g = Image.new('L', (400, 32), 0)
    ImageDraw.Draw(g).text((4, 6), nome, font=fonte(16), fill=255, anchor='lm')
    cx = g.getbbox()
    g = g.crop((cx[0], 0, cx[2], 13))
    if g.width > MAX_NOME:
        g = g.resize((MAX_NOME, 13), Image.LANCZOS)
    a = np.zeros((32, 128), int); a[1:14, 1:1 + g.width] = np.asarray(g)
    sombra = np.zeros_like(a); sombra[1:, 1:] = a[:-1, :-1]
    c = np.where(sombra > 110, 13, 0)                  # 13 = sombra
    c = np.where(a > 100, 6, c)                         # borda suave
    return np.where(a > 175, 15, c).astype(np.uint8)   # 15 = letra


def largura(nome):
    return int(np.nonzero(letra(nome).any(0))[0][-1]) + 1


def _um_time(bruto, d, som, irl):
    t, u, mapas = Tex(bruto), d['uniforme'], area_map()
    t.dados[7], t.recs[7] = irl[0], irl[1]
    t.poe_paleta(8, bandeira(irl[2], d['bandeira']))
    kits = (('', (0, 9), 1), ('_r', (2, 10), 3))
    for suf, _, pal in kits:
        c = {a: hexa(u[a + suf]) for a in ('camisa', 'camisa2', 'calcao', 'meiao', 'manga')}
        c['detalhe'], c['extra'] = c['camisa2'], c['camisa']
        c.update(d.get('cores', {}))
        t.poe_paleta(pal, paleta_kit(t.paleta(pal), c, hexa(u['numero' + suf])))
        if max(c['camisa']) < 60:     # time de preto: os goleiros originais são escuros também
            t.poe_paleta({1: 4, 3: 5}[pal], goleiro_amarelo(t.paleta({1: 4, 3: 5}[pal])))
    orig = {im: t.imagem(im) for _, imgs, _ in kits for im in imgs}
    for passo in (1, 2, 3, 5):        # menos tons quando a vaga é pequena
        for suf, imgs, _ in kits:
            for k, im in enumerate(imgs):
                t.poe(im, indices(orig[im], desenho(u['padrao' + suf], mapas[k], k), *som[k], passo))
        novo = t.monta()
        if len(novo) <= len(bruto):
            return novo.ljust(len(bruto), b'\0'), passo
        t.dados[11] = comprime(descomprime(t.dados[11])[0])
    raise ValueError('%s não cabe: %d > %d' % (d['nome'], len(novo), len(bruto)))


def aplica(ler, times):
    """times: {vaga: dict(nome, uniforme=linha do CSV, bandeira=[3 cores])}.
    Devolve {arquivo: bytes} do mesmo tamanho dos originais."""
    todos = [Tex(ler('BIN/TEX_%02d.BIN' % n)) for n in range(63)]
    som = molde(todos)
    irl = (todos[0].dados[7], todos[0].recs[7], todos[0].paleta(8))
    fora = {}
    with ProcessPoolExecutor(max(1, min(8, (os.cpu_count() or 2) // 2))) as ex:
        fs = [ex.submit(_um_time, ler('BIN/TEX_%02d.BIN' % v), d, som, irl) for v, d in times.items()]
        for vaga, f in zip(times, fs):
            fora['BIN/TEX_%02d.BIN' % vaga], passo = f.result()
            if passo > 1:
                print('sombra reduzida:', times[vaga]['nome'], passo)
        b = ler('BIN/T_NAME.BIN')
        novo = nomes_abertura(b, {v: d['nome'] for v, d in times.items()}, ex.map)
    assert len(novo) <= len(b), ('T_NAME', len(novo), len(b))
    fora['BIN/T_NAME.BIN'] = novo.ljust(len(b), b'\0')
    return fora
