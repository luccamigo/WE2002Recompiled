"""Transforma mods/traducao-ptbr/textos.tsv em plugin/textos.h.

Cada linha do .tsv: hash (FNV-1a 32 bits dos bytes originais) <tab> texto em português.
O texto japonês não entra no repositório. No texto: / quebra a linha, ÷ é uma barra comum,
¬ no começo da linha desce meia linha,
{12} pula para a coluna 12 e os sinais ● ★ ■ ▲ são os botões círculo, xis, quadrado e triângulo.

rotulos.tsv, na mesma pasta, tem os letreiros feitos de recortes de imagem: hash dos recortes <tab>
alinhamento e largura <tab> texto. e75 = à esquerda em até 75 pontos; c60 = no centro; d40 = à direita;
c60+19 = no centro, 19 pontos para o lado. Texto vazio apaga o recorte.

nomes.tsv tem os nomes de jogadores (até 8 letras) e times (até 10): hash do original <tab> nome.
"""
import os
import re
import sys

SINAIS = str.maketrans({'●': '\x01', '○': '\x01', '★': '\x02', '■': '\x03', '▲': '\x04', '△': '\x04', '/': '\n', '÷': '/', '¬': '\x0b', '–': '-'})


def codifica(t):
    t = re.sub(r'\{(\d+)\}', lambda m: '\t' + chr(int(m[1]) + 32), t.translate(SINAIS))
    return t.encode('latin-1')


def main():
    tsv, saida = sys.argv[1:3]
    tab = {}
    for linha in open(tsv, encoding='utf-8'):
        linha = linha.rstrip('\n')
        if not linha or linha[0] == '#': continue
        h, t = linha.split('\t', 1)
        assert tab.setdefault(int(h, 16), codifica(t)) == codifica(t), 'hash repetido ' + h
    dados, idx = bytearray(), []
    for h in sorted(tab):
        idx.append((h, len(dados))); dados += tab[h] + b'\0'
    rot = {}
    arq = os.path.join(os.path.dirname(tsv), 'rotulos.tsv')
    for linha in open(arq, encoding='utf-8') if os.path.exists(arq) else []:
        linha = linha.rstrip('\n')
        if not linha or linha[0] == '#': continue
        h, f, t = linha.split('\t')
        m = re.fullmatch(r'([ecd])(\d+)([+-]\d+)?', f)
        rot[int(h, 16)] = ('ecd'.index(m[1]), int(m[2]), int(m[3] or 0), len(dados)); dados += codifica(t) + b'\0'
    arq = os.path.join(os.path.dirname(tsv), 'nomes.tsv')
    nomes = [l.rstrip('\n').split('\t') for l in open(arq, encoding='ascii') if l[0] != '#']
    assert all(len(n) <= 10 for _, n in nomes)
    nomes.sort(key=lambda l: int(l[0], 16))
    with open(saida, 'w', encoding='ascii', newline='\n') as o:
        o.write('/* Gerado por tools/traducao/gera_textos.py. */\n')
        o.write('#define NTEXTOS %d\nstatic const struct { unsigned h, o; } indice[NTEXTOS] = {\n' % len(idx))
        for i in range(0, len(idx), 6): o.write(','.join('{0x%08xu,%d}' % x for x in idx[i:i + 6]) + ',\n')
        o.write('};\n#define NROTULOS %d\n' % len(rot))
        o.write('static const struct { unsigned h; unsigned char al; short larg, dx; unsigned o; } rotulos[NROTULOS + 1] = {\n')
        for h in sorted(rot): o.write('{0x%08xu,%d,%d,%d,%d},\n' % ((h,) + rot[h]))
        o.write('{0,0,0,0,0}};\nstatic const unsigned char textos[] = {\n')
        for i in range(0, len(dados), 32): o.write(','.join(map(str, dados[i:i + 32])) + ',\n')
        o.write('};\n#define NNOMES %d\nstatic const struct { unsigned h; char n[11]; } nomes[NNOMES] = {\n' % len(nomes))
        for i in range(0, len(nomes), 6): o.write(','.join('{0x%su,"%s"}' % tuple(n) for n in nomes[i:i + 6]) + ',\n')
        o.write('};\n')
    print(len(nomes), 'nomes,', len(idx), 'textos,', len(rot), 'letreiros,', len(dados), 'bytes')


main()
