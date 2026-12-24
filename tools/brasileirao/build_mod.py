"""Gera o pacote .psxmod do Brasileirão a partir dos CSVs e do disco do jogador.

Uso:
    python tools/brasileirao/build_mod.py --disc-files <pasta> [--out <pasta>]

<pasta> tem os arquivos extraídos do disco original do jogador
(SLPM_870.56, SELECT.BIN, SELECT8.BIN, REPLAYS.BIN, BIN/ e os outros da lista LBA). ATENÇÃO: os
arquivos de uniforme recomprimidos ainda levam partes do jogo original
(goleiro, bandeiras), então o pacote é para uso próprio e não pode ser
distribuído; cada pessoa gera o seu a partir do próprio disco.

Formato decodificado (detalhes em mods/brasileirao/PESQUISA.md):
- Nomes: EXE 0x80055FF8 + (time*23 + i)*10, 10 bytes.
- Números: EXE 0x80059894 + time*16, 4 words com 6 campos de 5 bits.
- Jogador: SELECT.BIN 0x265EC + (time*23 + i)*12, 96 bits LSB primeiro.
- Nomes dos times: 3 tabelas de ponteiros em SELECT.BIN (0x4042C, 0x405B0, 0x4072C).
"""
import argparse, csv, hashlib, os, re, shutil, struct, sys, unicodedata, zipfile

import previa
import texturas

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DADOS = os.path.join(ROOT, 'mods', 'brasileirao', 'dados')

DISC_SHA256 = 'c0379482cfce777d6f2cd82ce1ad5db04a530901afbc54fd1c808a4bf82f7953'
LBA = {'SLPM_870.56': 24, 'SELECT.BIN': 850, 'SELECT8.BIN': 1800, 'REPLAYS.BIN': 2400, 'BIN/T_NAME.BIN': 8350}
LBA['ENTER.BIN'] = 700
LBA.update({'SELECT2.BIN': 1050, 'BIN/DAT2D.BIN': 5300, 'BIN/DATSEL.BIN': 6000, 'BIN/DATSEL2.BIN': 6150})
LBA.update({'BIN/TEX_%02d.BIN' % n: 8400 + 20 * n for n in range(95)})
LBA.update({'RESULT.BIN': 800, 'SELECT3.BIN': 1200, 'SELECTC.BIN': 1950, 'SELFORM.BIN': 2050})
EXE_BASE = 0x8000F800          # endereço = EXE_BASE + offset no arquivo
SEL_BASE = 0x8007EB38          # SELECT.BIN carrega aqui
NAMES = 0x467F8                # offset no EXE
SHIRTS = 0x4A094               # offset no EXE
PLAYERS = 0x265EC              # offset no SELECT.BIN
PTR_KANA, PTR_ENG, PTR_ABBR = 0x4042C, 0x405B0, 0x4072C
POOL_LO, POOL_HI = 0xAE4, 0x142C   # strings kana + inglês (pool contínuo)
# Nome curto de cada time nas telas de liga, copa, edição, formação, replay e resultado:
# arquivo -> (endereço de carga, tabela de ponteiros, quantas entradas ela tem)
NOMES_CURTOS = {'SELECT3.BIN': (0x800CB000, 0x13B88, 130), 'SELECTC.BIN': (0x800FC000, 0x12868, 129),
                'REPLAYS.BIN': (0x8014A000, 0xE1B8, 129), 'SELFORM.BIN': (0x8014A000, 0x13BC4, 95),
                'RESULT.BIN': (0x80149800, 0x4164, 95)}
# Desenho da bandeirinha (16x18) de cada time nas telas de liga e copa e
# da bandeira da tela de escolha: um byte por time.
# Os clubes usam todos o mesmo desenho; a cor vem da paleta, e o escudo cobre tudo. Vários
# desenhos originais são feitos de dois pedaços, e o segundo sobrava embaixo do escudo.
DESENHOS = {'SELECT.BIN': 0x45F74, 'REPLAYS.BIN': 0xE3C0, 'SELFORM.BIN': 0x11AD0}
DESENHO_CLUBE = 20
ABERTURA = 0x15CC              # offset no SELECT.BIN: desenho da bandeira grande da abertura e do gol
PALETAS = 0x43F38              # offset no EXE: paleta da bandeira de cada time (um byte)
# Master League: 32 clubes nas vagas 63 a 94. Cada jogador do elenco é um par (time, posição):
# posição < 23 = jogador daquela seleção; 23 em diante = jogador extra (os 462 nomes de 0x1808).
MESTRE = range(63, 95)
# Ordem fixa da Série B: os 12 primeiros (os mais fortes) entram junto com a Série A.
MESTRE_B = ['10870', '8718', '3197', '15172', '10492', '7178', '5677', '11449', '37474', '64918', '28022', '16439',
            '2029', '9030', '2035', '1693', '2863', '2646', '1134', '27214']
ELENCO_ML = 0x2ED0             # offset no SELECT.BIN: 32 x 23 pares
NUMERO_ML = 0x34A8             # 32 x 23 números de camisa (número - 1)
EXTRA_BASE, EXTRA = 0x2A14, 0x2B908   # primeiro extra de cada time (u16) e os registros deles
FORCAS = 0x45FF0                # offset no SELECT.BIN: barras de cada time, 5 bytes de 0 a 9 (a barra mostra +1)
# barra -> (posições dos titulares que contam, atributos): ataque, defesa, força, velocidade, técnica
BARRAS = [((4, 5, 6, 7), ('OFF', 'SAC', 'SPW', 'TEC')), ((0, 1, 2, 3), ('DEF', 'RES', 'BAL')),
          (range(1, 8), ('BAL', 'STA', 'JMP')), (range(1, 8), ('SPD', 'ACC')),
          (range(1, 8), ('TEC', 'PAS', 'DRI', 'CUR'))]
PALETA_LIVRE = {68: 229, 85: 230}     # estas duas vagas dividiam a paleta com outro time
ABBR_SEL = 0x15A4              # sigla do time t em ABBR_SEL - 4*t
ABBR_SEL8 = 0x4D4
ABBR_REPLAYS = 0x177C
X_VISITANTE = 0xC444           # offset no ENTER.BIN: s16 por time, x do nome do visitante (216 - largura)

# Seleções mantidas (14 principais). Clássicos (56-62) e All-Stars (54-55)
# ficam fora da troca. As outras 40 seleções viram clubes.
KEEP = {41: 'Brasil', 46: 'Argentina', 6: 'França', 12: 'Alemanha', 10: 'Itália',
        5: 'Espanha', 3: 'Inglaterra', 8: 'Holanda', 4: 'Portugal', 45: 'Uruguai',
        48: 'Japão', 38: 'México', 7: 'Bélgica', 22: 'Croácia'}
EUROPA = range(0, 30)

# posicao_we do CSV -> código de posição do WE2002
POS = {'GK': 0, 'CB': 1, 'SB': 2, 'DMF': 3, 'CMF': 4, 'SMF': 4, 'OMF': 5,
       'CF': 6, 'WF': 7, 'SS': 7}
VIZINHOS = {0: [], 1: [2, 3], 2: [1, 4], 3: [4, 1], 4: [3, 5], 5: [4, 7], 6: [7, 5], 7: [6, 5]}

# bits dos atributos (3 bits, valor exibido = 12 + campo)
BIT = {'RES': 42, 'BAL': 46, 'STA': 49, 'DRI': 52, 'SPD': 55, 'ACC': 58, 'OFF': 61,
       'DEF': 64, 'SPW': 67, 'SAC': 70, 'PAS': 73, 'TEC': 76, 'HEA': 79, 'JMP': 82, 'CUR': 85}


TESTE_AREAS = {'camisa': 'FF0000', 'camisa2': 'FF8080', 'calcao': '00FF00', 'meiao': '0000FF',
               'manga': 'FFFF00', 'detalhe': 'FF00FF', 'extra': '00FFFF'}


def slots():
    livres = [t for t in range(54) if t not in KEEP]
    europa = [t for t in livres if t in EUROPA]
    resto = [t for t in livres if t not in EUROPA]
    return europa[:20], europa[20:] + resto   # Série A na Europa, Série B no resto


def vagas_mestre(clubes, series):
    """Vaga da Master League -> id do clube."""
    ids = [c['id'] for c in clubes if c['serie'] == 'A'] * ('A' in series) + MESTRE_B * ('B' in series)
    return dict(zip(MESTRE, ids))


def ascii_up(s):
    s = unicodedata.normalize('NFKD', s).encode('ascii', 'ignore').decode()
    return re.sub(r'[^A-Z0-9 .\-]', '', s.upper()).strip()


NOME_MAX = 8  # com 9+ letras latinas o jogo desenha lixo no lugar do nome


def nome10(nome_jogo, nome):
    n = ascii_up(nome_jogo or nome)
    if len(n) <= NOME_MAX:
        return n
    partes = n.split()
    if len(partes) > 1:
        if len(partes[-1]) <= NOME_MAX:               # JEAN LUCAS -> LUCAS
            return partes[-1]
    return n.replace(' ', '')[:NOME_MAX]


def nome_curto(nome):
    fora = {'SE', 'CR', 'SC', 'EC', 'FC', 'FR', 'FBPA', 'AA', 'RB', 'CLUBE', 'DO', 'FEC'}
    p = [w for w in nome.split() if w not in fora]
    return ' '.join(p) if p else nome


# Nomes que ficariam iguais a outro clube ou compridos demais na tela de escolha.
NOME_TELA = {'537': 'BOTAFOGO', '9030': 'BOTAFOGO SP', '37474': 'NOVORIZONT.', '330': 'ATLETICO MG',
             '15172': 'ATLETICO GO', '679': 'ATHLETICO PR', '2863': 'AMERICA MG', '6600': 'INTER',
             '978': 'VASCO', '10997': 'REMO', '64918': 'ATHLETIC', '8718': 'SPORT'}
TELA_MAX = 12  # maior nome original dessa tabela
# A tela de calendário corta o nome na 10ª letra.
NOME_LIGA = {'CORINTHIANS': 'CORINTIANS', 'CHAPECOENSE': 'CHAPECO', 'ATHLETICO PR': 'ATHLETICO',
             'ATLETICO MG': 'ATLETICOMG', 'ATLETICO GO': 'ATLETICOGO', 'BOTAFOGO SP': 'BOTAFOGOSP',
             'SAO BERNARDO': 'S BERNARDO', 'PONTE PRETA': 'PONTEPRETA', 'NOVORIZONT.': 'NOVORIZONT'}
LIGA_MAX = 10


def largo(s):
    """Letras largas: a tela de escolha não desenha letras latinas simples."""
    return ''.join('\u3000' if c == ' ' else chr(ord(c) + 0xFEE0) for c in s)


def atributos(j):
    """Notas brutas (escala 0-99 do CSV) para cada atributo do jogo."""
    escala = lambda v: v
    g = lambda k: int(j[k] or 50)
    at, de, ve, pa, ch, te, fi, go, ni = (g('ataque'), g('defesa'), g('velocidade'), g('passe'),
                                         g('chute'), g('tecnica'), g('fisico'), g('goleiro'),
                                         g('nivel_estimado'))
    if j['posicao_we'] == 'GK':
        a = {'OFF': escala(at), 'DEF': escala(go), 'BAL': escala((go + fi) // 2),
             'STA': escala(fi - 10), 'SPD': escala(ve - 10), 'ACC': escala(ve - 10),
             'RES': escala(go), 'JMP': escala((go + fi) // 2), 'HEA': escala(at),
             'TEC': escala(te - 15), 'PAS': escala(pa - 15), 'SPW': escala(ch),
             'SAC': escala(at), 'DRI': escala(te - 15), 'CUR': escala(pa - 25)}
    else:
        a = {'OFF': escala(at), 'DEF': escala(de), 'BAL': escala(fi), 'STA': escala((fi + ni) // 2),
             'SPD': escala(ve), 'ACC': escala((ve + te) // 2), 'RES': escala(ni),
             'JMP': escala(fi - 5), 'HEA': escala((at + fi) // 2 - 5), 'TEC': escala(te),
             'PAS': escala(pa), 'SPW': escala(ch), 'SAC': escala((ch + at) // 2),
             'DRI': escala(te), 'CUR': escala((pa + te) // 2 - 5)}
    return a


def monta_elenco(jogs, modelo_pos):
    """23 jogadores: 11 titulares no molde de posições do time original, depois reservas."""
    for j in jogs:
        j['_pos'] = POS.get(j['posicao_we'], 4)
        j['_niv'] = int(j['nivel_estimado'] or 0)
    livres = sorted(jogs, key=lambda j: -j['_niv'])
    tit = []
    for p in modelo_pos[:11]:
        esc = next((j for j in livres if j['_pos'] == p), None)
        if esc is None:
            esc = next((j for v in VIZINHOS[p] for j in livres if j['_pos'] == v), None)
        if esc is None:
            esc = next(j for j in livres if j['_pos'] != 0 or p == 0)
        livres.remove(esc)
        tit.append(esc)
    gks = [j for j in livres if j['_pos'] == 0]
    outros = sorted([j for j in livres if j['_pos'] != 0], key=lambda j: (j['_pos'], -j['_niv']))
    return (tit + outros + gks)[:23]


def numeros(elenco):
    usados, out = set(), []
    for j in elenco:
        n = int(j['numero']) if (j['numero'] or '').isdigit() else 0
        if 1 <= n <= 32 and n not in usados:
            usados.add(n); out.append(n)
        else:
            out.append(None)
    livres = [n for n in range(1, 33) if n not in usados]
    return [n if n else livres.pop(0) for n in out]


FATOR = 0.80  # <1 puxa os clubes para baixo das seleções de 2002


def calibra(jogadores, sel_orig):
    """Converte as notas brutas em campos de 3 bits por percentil: o elenco brasileiro
    passa a ter a mesma distribuição de cada atributo que os jogadores originais do jogo
    (seleções e clássicos), separando goleiros e jogadores de linha."""
    ref = {}
    for t in range(63):
        for i in range(23):
            v = int.from_bytes(sel_orig[PLAYERS + (t * 23 + i) * 12:][:12], 'little')
            gk = (v & 15) == 0
            for k, b in BIT.items():
                ref.setdefault((gk, k), []).append((v >> b) & 7)
    for (gk, k), vals in ref.items():
        vals.sort()
        grupo = [j for j in jogadores if (j['_pos'] == 0) == gk]
        grupo.sort(key=lambda j: (j['_bruto'][k], j['_niv']))
        for r, j in enumerate(grupo):
            q = FATOR * (r + 0.5) / len(grupo)
            j.setdefault('_campos', {})[k] = vals[min(len(vals) - 1, int(q * len(vals)))]


def notas(sel, t):
    """Média, nos 11 titulares da vaga, do que cada barra da tela de escolha representa."""
    tit = [int.from_bytes(sel[PLAYERS + (t * 23 + i) * 12:][:12], 'little') for i in range(11)]
    out = []
    for pos, ats in BARRAS:
        v = [(j >> BIT[k]) & 7 for j in tit if (j & 15) in pos for k in ats]
        out.append(sum(v) / len(v))
    return out


def forcas(orig, sel, vagas):
    """Barras dos clubes a partir do elenco deles, na mesma régua das 54 seleções originais."""
    media = lambda v: sum(v) / len(v)
    desvio = lambda v: media([(x - media(v)) ** 2 for x in v]) ** .5
    notas_ref = list(zip(*(notas(orig, t) for t in range(54))))
    barras_ref = [[orig[FORCAS + 5 * t + k] for t in range(54)] for k in range(5)]
    return {t: bytes(max(1, min(9, round(media(b) + (n - media(r)) / desvio(r) * desvio(b))))
                     for n, r, b in zip(notas(sel, t), notas_ref, barras_ref)) for t in vagas}


# Visual de quem não foi editado: variado, sempre o mesmo para o mesmo nome e sem relação com a aparência
# real da pessoa. Igual a packages/core/src/default-look.ts do Studio. (primeiro bit, largura, opções)
VISUAL = ((32, 2, (0, 0, 0, 1, 1, 1, 2, 2, 2, 3)), (13, 4, (0, 0, 0, 0, 0, 0, 1, 2, 5, 5)),
          (4, 5, (0, 20, 21, 27, 24, 18, 22, 9, 17, 26, 3, 11, 0, 20, 21, 14)),
          (9, 4, (0, 0, 0, 0, 0, 0, 1, 1, 1, 2)), (91, 3, (0, 0, 0, 0, 1, 2, 3, 5, 6, 7)))


def visual(nome):
    """[(bit, largura, valor)] do visual automático."""
    h = 0x811C9DC5
    for b in nome.encode():
        h = (h ^ b) * 0x01000193 & 0xFFFFFFFF
    out = [(17, 3, 0)]
    for bit, larg, op in VISUAL:
        h = (h ^ h >> 15) * 0x01000193 & 0xFFFFFFFF
        out.append((bit, larg, op[(h >> 16) % len(op)]))
    return out


def registro(orig, j, num):
    v = int.from_bytes(orig, 'little')
    def put(bit, width, val):
        nonlocal v
        v = (v & ~(((1 << width) - 1) << bit)) | ((val & ((1 << width) - 1)) << bit)
    put(0, 4, j['_pos'])
    alt = int(j['altura_cm']) if (j['altura_cm'] or '').isdigit() else (188 if j['_pos'] == 0 else 180)
    put(20, 6, max(0, min(63, alt - 148)))
    put(26, 5, num - 1)
    put(94, 1, 1 if j['pe'] == 'esquerdo' else 0)
    if (j['idade'] or '').isdigit(): put(37, 5, max(0, min(31, int(j['idade']) - 15)))
    for campo in visual(j['nome']):
        put(*campo)
    for k, val in j['_campos'].items():
        put(BIT[k], 3, val)
    return v.to_bytes(12, 'little')


def shirt_record(orig, nums):
    w = list(struct.unpack('<4I', orig))
    for k, n in enumerate(nums):
        i, sh = divmod(k, 6)
        w[i] = (w[i] & ~(31 << (5 * sh))) | ((n - 1) << (5 * sh))
    return struct.pack('<4I', *w)


def cstr(s, enc='cp932'):
    return s.encode(enc) + b'\0'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--disc-files', required=True)
    ap.add_argument('--out', default=os.path.join(ROOT, 'mods', 'brasileirao', 'build'))
    ap.add_argument('--teste-areas', action='store_true',
                    help='pinta a vaga 1 com uma cor berrante por área do uniforme')
    a = ap.parse_args()
    orig = {n: open(os.path.join(a.disc_files, n), 'rb').read() for n in LBA}
    empacota(a.out, orig, {liga: constroi(orig, series, a.teste_areas) for liga, _, series in LIGAS})


def constroi(orig, series, teste_areas=False):
    """Arquivos do disco com os clubes das séries pedidas; as outras vagas ficam originais."""
    novo = {n: bytearray(b) for n, b in orig.items()}
    exe, sel = novo['SLPM_870.56'], novo['SELECT.BIN']

    clubes = list(csv.DictReader(open(os.path.join(DADOS, 'clubes.csv'), encoding='utf-8-sig')))
    jogs = [j for j in csv.DictReader(open(os.path.join(DADOS, 'jogadores.csv'), encoding='utf-8-sig'))
            if j['no_jogo'] == '1']
    sa, sb = slots()
    destino = dict(zip([c['id'] for c in clubes if c['serie'] == 'A'], sa))
    destino.update(zip([c['id'] for c in clubes if c['serie'] == 'B'], sb))
    assert len(destino) == 40 and len(set(destino.values())) == 40

    base = lambda t, i: t * 23 + i
    nomes_time = {}
    relatorio = []
    elencos = []
    for c in clubes:
        t = destino[c['id']]
        modelo = [int.from_bytes(orig['SELECT.BIN'][PLAYERS + base(t, i) * 12:][:1], 'little') & 15
                  for i in range(11)]
        el = monta_elenco([j for j in jogs if j['clube_id'] == c['id']], modelo)
        assert len(el) == 23, (c['nome'], len(el))
        elencos.append((c, t, el))
    todos = [j for _, _, el in elencos for j in el]
    for j in todos:
        j['_bruto'] = atributos(j)
    calibra(todos, orig['SELECT.BIN'])          # sempre com os 40, para a força não mudar com a liga
    clubes = [c for c in clubes if c['serie'] in series]
    elencos = [e for e in elencos if e[0]['serie'] in series]
    for c, t, el in elencos:
        nums = numeros(el)
        for i, (j, n) in enumerate(zip(el, nums)):
            o = NAMES + base(t, i) * 10
            exe[o:o + 10] = nome10(j['nome_jogo'], j['nome']).encode('ascii').ljust(10, b'\0')
            o = PLAYERS + base(t, i) * 12
            sel[o:o + 12] = registro(orig['SELECT.BIN'][o:o + 12], j, n)
        o = SHIRTS + t * 16
        exe[o:o + 16] = shirt_record(orig['SLPM_870.56'][o:o + 16], nums)
        sig = ascii_up(c['sigla'])[:3].ljust(3)
        for n, off in (('SELECT.BIN', ABBR_SEL), ('SELECT8.BIN', ABBR_SEL8), ('REPLAYS.BIN', ABBR_REPLAYS)):
            p = off - 4 * t
            assert orig[n][p + 3] == 0
            novo[n][p:p + 3] = sig.encode()
        curto = NOME_TELA.get(c['id']) or nome_curto(ascii_up(c['nome_jogo']))
        assert len(curto) <= TELA_MAX, curto
        assert (largo(curto), curto) not in nomes_time.values(), curto
        nomes_time[t] = (largo(curto), curto)
        relatorio.append((c['serie'], t, c['nome'], [nome10(j['nome_jogo'], j['nome']) for j in el]))

    for t, b in forcas(orig['SELECT.BIN'], sel, nomes_time).items():
        sel[FORCAS + 5 * t:FORCAS + 5 * t + 5] = b

    por_id = {e[0]['id']: e for e in elencos}
    mestre = {t: por_id[i] for t, i in vagas_mestre(clubes, series).items()}
    master_league(orig['SELECT.BIN'], sel, mestre, {t for _, t, _ in elencos})
    for t, (c, v, _) in mestre.items():
        nomes_time[t] = nomes_time[v]
        sel[FORCAS + 5 * t:FORCAS + 5 * t + 5] = sel[FORCAS + 5 * v:FORCAS + 5 * v + 5]
        exe[PALETAS + t] = PALETA_LIVRE.get(t, exe[PALETAS + t])
        for n, off in (('SELECT.BIN', ABBR_SEL), ('SELECT8.BIN', ABBR_SEL8), ('REPLAYS.BIN', ABBR_REPLAYS)):
            novo[n][off - 4 * t:off - 4 * t + 3] = novo[n][off - 4 * v:off - 4 * v + 3]

    # Reempacota o pool de strings kana + inglês com os nomes novos.
    def lestr(tab, t):
        p = struct.unpack_from('<I', orig['SELECT.BIN'], tab + 4 * t)[0] - SEL_BASE
        return orig['SELECT.BIN'][p:orig['SELECT.BIN'].index(b'\0', p) + 1]
    pool = bytearray()
    ptrs, vistos = {}, {}
    for tab, k in ((PTR_KANA, 0), (PTR_ENG, 1)):
        for t in range(95):
            s = cstr(nomes_time[t][k]) if t in nomes_time else lestr(tab, t)
            if s not in vistos:   # strings iguais dividem o mesmo espaço
                vistos[s] = POOL_LO + len(pool)
                pool += s
            ptrs[(tab, t)] = vistos[s]
    assert len(pool) <= POOL_HI - POOL_LO, ('pool cheio', len(pool))
    sel[POOL_LO:POOL_HI] = pool.ljust(POOL_HI - POOL_LO, b'\0')
    for (tab, t), off in ptrs.items():
        struct.pack_into('<I', sel, tab + 4 * t, SEL_BASE + off)

    curtos = {t: NOME_LIGA.get(k[1], k[1]) for t, k in nomes_time.items()}
    assert max(map(len, curtos.values())) <= LIGA_MAX and len(set(curtos.values())) == len(clubes), curtos
    for n, tabela in NOMES_CURTOS.items():
        nomes_curtos(orig[n], novo[n], *tabela, curtos)
    for n, tab in DESENHOS.items():
        for t in curtos:
            novo[n][tab + t] = DESENHO_CLUBE

    for t in mestre:
        sel[ABERTURA + t] = 0
    # Uniformes, bandeiras de torcida e nomes da abertura.
    unis = {u['id']: u for u in csv.DictReader(open(os.path.join(DADOS, 'uniformes.csv'), encoding='utf-8'))}
    times = {}
    for t, c in [(destino[c['id']], c) for c in clubes] + [(t, m[0]) for t, m in mestre.items()]:
        u = unis[c['id']]
        times[t] = dict(nome=nomes_time[t][1], uniforme=u, serie=c['serie'],
                        bandeira=[texturas.hexa(u[k]) for k in ('camisa', 'camisa2', 'camisa')])
        if teste_areas and t == 1:
            times[t]['cores'] = {k: texturas.hexa(v) for k, v in TESTE_AREAS.items()}
    novo.update(texturas.aplica(orig.__getitem__, times))
    novo.update(previa.aplica(orig.__getitem__, times))
    for t, d in times.items():
        struct.pack_into('<h', novo['ENTER.BIN'], X_VISITANTE + 2 * t, 216 - texturas.largura(d['nome']))
    marca_bandeiras(novo['BIN/DAT2D.BIN'], exe, times)
    print('nomes: %d/%d' % (len(pool), POOL_HI - POOL_LO))
    return novo, relatorio


def nomes_curtos(o, n, base, tab, total, nomes):
    """Troca os nomes de uma tabela de ponteiros, reaproveitando só o espaço das strings dela."""
    ptr = [struct.unpack_from('<I', o, tab + 4 * i)[0] - base for i in range(total)]
    texto = lambda p: o[p:o.index(b'\0', p) + 1]
    fora = {struct.unpack_from('<I', o, q)[0] - base for q in range(0, len(o) - 3, 4)
            if not tab <= q < tab + 4 * total}
    livres = sorted({p for p in ptr if p not in fora})      # o que outro ponteiro usa fica no lugar
    vaos = []
    for p in livres:
        fim = p + len(texto(p))
        while fim % 4 and o[fim] == 0:
            fim += 1
        if vaos and p - vaos[-1][1] < 8 and not any(o[vaos[-1][1]:p]):     # só zeros de alinhamento entre elas
            vaos[-1][1] = fim
        else:
            vaos.append([p, fim])
        n[p:fim] = bytes(fim - p)
    quer = {}
    for i, p in enumerate(ptr):
        if i in nomes:
            quer.setdefault(cstr(nomes[i]), []).append(i)
        elif p not in fora:
            quer.setdefault(bytes(texto(p)), []).append(i)
    for s in sorted(quer, key=len, reverse=True):
        v = next((v for v in vaos if v[1] - v[0] >= len(s)), None)
        assert v, ('sem espaço para os nomes curtos', s)
        n[v[0]:v[0] + len(s)] = s
        for i in quer[s]:
            struct.pack_into('<I', n, tab + 4 * i, base + v[0])
        v[0] += len(s)


def master_league(o, n, mestre, trocadas):
    """Elencos da Master League. Cada clube usa os próprios jogadores, na ordem de posições do
    time que ocupava a vaga (a tática da vaga não muda). As vagas que continuam com o clube
    original trocam os jogadores que sumiram com a liga por extras que ficaram sem time."""
    base = struct.unpack_from('<141H', o, EXTRA_BASE)
    par = lambda t, i: ELENCO_ML + ((t - 63) * 23 + i) * 2
    pos = lambda T, i: o[(PLAYERS + (T * 23 + i) * 12) if i < 23 else (EXTRA + (base[T] + i - 23) * 12)] & 15
    velho = {t: [tuple(o[par(t, i):par(t, i) + 2]) for i in range(23)] for t in MESTRE}
    livres = [p for t in mestre for p in velho[t] if p[1] >= 23 or p[0] not in trocadas]
    usados = set()
    for t in MESTRE:
        if t in mestre:
            _, v, el = mestre[t]
            el = [dict(j, _i=i) for i, j in enumerate(el)]
            nums = {i: x for i, x in enumerate(numeros(el))}
            novo = [(v, j['_i']) for j in monta_elenco(el, [pos(*p) for p in velho[t]])]
            for i, p in enumerate(novo):
                n[NUMERO_ML + (t - 63) * 23 + i] = nums[p[1]] - 1
        else:
            novo = []
            for p in velho[t]:
                if p[1] < 23 and p[0] in trocadas:
                    p = next((q for q in livres if pos(*q) == pos(*p)), None) or next(
                        q for v in VIZINHOS[pos(*p)] + list(range(1, 8)) for q in livres if pos(*q) == v)
                    livres.remove(p)
                novo.append(p)
        assert len(set(novo)) == 23 and not usados & set(novo), t
        usados |= set(novo)
        for i, p in enumerate(novo):
            n[par(t, i):par(t, i) + 2] = bytes(p)


def paleta_bandeira(exe, t):
    """Posição, no DAT2D.BIN, da paleta da bandeira do time t (bloco que vai para a VRAM em 0,498)."""
    v = exe[PALETAS + t]
    return 0x11024 + (496 + v // 16 - 498) * 512 + 32 * (v % 16)


def marca_bandeiras(b, exe, times):
    """Muda 1/32 do vermelho da cor 1: não se vê, mas dá à bandeira um nome próprio no
    pacote de texturas. Assim o escudo só aparece quando o clube está mesmo na vaga."""
    pos = {paleta_bandeira(exe, t) + 2: marca(t, d['serie']) for t, d in times.items()}
    assert len(pos) == len(times), 'duas vagas com a mesma paleta'
    for p, m in pos.items():
        b[p] ^= m


def marca(t, serie):
    """Na Master League a mesma vaga pode ter um clube da A ou da B, conforme a liga escolhida."""
    return 0x20 if t in MESTRE and serie == 'B' else 1


def trechos(o_, n_, inteiro):
    i = 0
    while i < len(o_):
        if o_[i] == n_[i]:
            i += 1; continue
        j = i
        while j < len(o_) and (o_[j] != n_[j] or any(o_[k] != n_[k] for k in range(j, min(j + 8, len(o_))))):
            j += 1
        if inteiro:                # arquivo recomprimido: um trecho só
            j = max(k for k in range(len(o_)) if o_[k] != n_[k]) + 1
        yield i, bytes(n_[i:j]), bytes(o_[i:j])
        i = j


def banco_original(orig, novos):
    """Bytes originais de tudo que alguma liga muda, para `plugin/bancos.c` trocar os times com o jogo aberto."""
    base = {'SLPM_870.56': EXE_BASE, 'SELECT.BIN': SEL_BASE, 'SELECT2.BIN': 0x800CB000}
    arqs = []
    for n in LBA:
        muda = bytearray(orig[n])
        for i, b in enumerate(orig[n]):
            if any(novo[n][i] != b for novo in novos):
                muda[i] ^= 0xFF
        tr = [(off, old) for off, _, old in trechos(orig[n], muda, False)]
        if tr:
            arqs.append(struct.pack('<24sII', n.encode(), base.get(n, 0), len(tr))
                        + b''.join(struct.pack('<II', off, len(old)) + old for off, old in tr))
    # Testemunha: uma paleta de bandeira que muda em todas as ligas diz qual banco está na RAM.
    exe = 'SLPM_870.56'
    t = next(t for t in range(95) if all(novo[exe][PALETAS + t] != orig[exe][PALETAS + t] for novo in novos))
    return b'WEBK' + struct.pack('<II', EXE_BASE + PALETAS + t, len(arqs)) + b''.join(arqs)


def empacota(out, orig, ligas):
    # Saída: só os trechos alterados viram overlays, cada um preso à liga dele.
    pkg = os.path.join(out, 'br.brasileirao')
    shutil.rmtree(pkg, ignore_errors=True)
    os.makedirs(os.path.join(pkg, 'assets'))
    sha = lambda b: hashlib.sha256(b).hexdigest()
    linhas = [MANIFEST_HEAD.format(disc=DISC_SHA256, padrao=LIGAS[0][0])]
    linhas += [ESCOLHA.format(v=v, nome=nome) for v, nome, _ in LIGAS]
    feitos, total = {}, 0
    for liga, (novo, relatorio) in ligas.items():
        for n in LBA:
            inteiro = n.startswith('BIN/') and n != 'BIN/DAT2D.BIN'
            if (n, bytes(novo[n])) not in feitos:
                feitos[n, bytes(novo[n])] = list(trechos(orig[n], novo[n], inteiro))
            for off, data, old in feitos[n, bytes(novo[n])]:
                f = 'assets/%s_%06x_%s.bin' % (n.split('.')[0].lower().replace('/', '_'), off, sha(data)[:8])
                open(os.path.join(pkg, f), 'wb').write(data)
                linhas.append(OVERLAY.format(off=LBA[n] * 2048 + off, file=f, n=n, foff=off, liga=liga,
                                             sha=sha(data), exp=sha(old)))
                total += 1
        with open(os.path.join(out, 'elencos_%s.txt' % liga), 'w', encoding='utf-8') as f:
            for s, t, nome, el in relatorio:
                f.write('%s  vaga %2d  %-28s %s\n' % (s, t, nome, ', '.join(el)))
    open(os.path.join(out, 'originais.webk'), 'wb').write(banco_original(orig, [novo for novo, _ in ligas.values()]))
    open(os.path.join(pkg, 'manifest.toml'), 'w', encoding='utf-8', newline='\n').write(''.join(linhas))
    dist = os.path.join(out, 'br.brasileirao-0.1.0.psxmod')
    with zipfile.ZipFile(dist, 'w', zipfile.ZIP_DEFLATED) as z:
        for r, _, fs in os.walk(pkg):
            for fn in sorted(fs):
                p = os.path.join(r, fn)
                z.write(p, os.path.relpath(p, pkg).replace(os.sep, '/'))
    print('overlays:', total, '->', dist)


# valor no manifesto, nome no launcher, séries que entram. A primeira é a padrão.
LIGAS = [('ab', 'Séries A e B', 'AB'), ('a', 'Só a Série A', 'A'),
         ('b', 'Só a Série B', 'B')]

MANIFEST_HEAD = '''# Gerado por tools/brasileirao/build_mod.py. Não editar à mão.
format_version = 11
id = "br.brasileirao"
version = "0.1.0"
name = "Brasileirão 2026 (Séries A e B)"
author = "luccamigo"
description = "Troca 40 seleções pelos clubes das Séries A e B de 2026: nomes, elencos, números, posições e atributos."
license = "MIT"
resolver = "declarative"
save_compatibility = "shared"  # "isolated" impede ligar junto o pacote de texturas (escudos)

[[target]]
game_id = "SLPM-87056"
disc_sha256 = "{disc}"

[[feature]]
id = "clubes"
name = "Clubes e elencos"
description = "Séries A e B no lugar de 40 seleções (ficam as 14 principais, os clássicos e os All-Stars) e no lugar dos clubes inventados da Master League."
group = "Brasileirão"
default_enabled = false
channel = "experimental"

[[resource]]
feature = "clubes"
id = "originais"
label = "Times originais (originais.webk)"
description = "Opcional. Com este arquivo, o botão triângulo no menu principal troca entre os times do mod e os originais."
format = "file"
file_patterns = "*.webk"
file_description = "Banco de times"
required = false

[[plugin]]
feature = "clubes"
id = "br.brasileirao.bancos"

[[option]]
feature = "clubes"
id = "tela"
label = "Formato da tela"
description = "Tela larga: menus e partida ocupam a tela 16:9 inteira, e a partida mostra mais campo. Original: 4:3."
type = "choice"
default = "larga"

[[option.choice]]
value = "larga"
label = "Tela larga (16:9)"

[[option.choice]]
value = "original"
label = "Original (4:3)"

[[option]]
feature = "clubes"
id = "preciso"
label = "Jogadores sem tremer"
description = "Desenha cada vértice na posição exata, sem arredondar para o pixel: o corpo dos jogadores não muda de forma nem fica com buracos."
type = "boolean"
default = "true"

[[option]]
feature = "clubes"
id = "liga"
label = "Liga"
description = "Séries A e B: 40 clubes. Só uma delas: 20 clubes, e as vagas que sobram continuam com os times originais."
type = "choice"
default = "{padrao}"
'''

ESCOLHA = '''
[[option.choice]]
value = "{v}"
label = "{nome}"
'''

OVERLAY = '''
[[overlay]]  # {n} +0x{foff:x}
feature = "clubes"
target = "disc_user"
offset = {off}
file = "{file}"
sha256 = "{sha}"
expected_sha256 = "{exp}"
when = {{ liga = "{liga}" }}
'''

if __name__ == '__main__':
    main()
