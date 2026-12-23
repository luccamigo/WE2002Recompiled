"""Calcula os nomes das texturas de bandeira das vagas da Master League.

Uso:
    python tools/brasileirao/bandeiras_mestre.py --disc-files <pasta>

Só precisa rodar de novo se as paletas ou os desenhos mudarem. O nome que o jogo dá a uma
textura leva o hash da paleta; aqui ele sai direto do disco, sem abrir o jogo. Precisa do xxhash.
"""
import argparse, csv, os
import xxhash
from build_mod import DADOS, LIGAS, PALETAS, PALETA_LIVRE, marca, paleta_bandeira, vagas_mestre

# formato: (quantas cores entram no hash, nomes)
NOMES = {
    'bandeiras': (15, ['texupload-P4-D70D16C28B1367C9-{}-32x128-0-80-24x16-P0-14.png']),
    'bandeiras_liga': (15, ['texupload-P4-D70D16C28B1367C9-{}-32x128-64-2-16x18-P1-15.png']),
    'bandeiras_info': (13, ['texupload-P4-3297C5AEB09CBCB5-{}-32x128-0-12-64x28-P1-13.png']),
    'bandeiras_edicao': (16, ['texupload-P4-A99C2DF1B6A19A54-{}-32x128-0-72-24x8-P0-15.png']),
    'bandeiras_mini': (16, ['texpage-P4-092191416BEE41BE-{}-64x256-%d-98-24x8-P0-15.png' % u for u in (0, 24)]),
    'bandeiras_placar': (16, ['texpage-P4-FAF4B3A0744253DD-{}-64x256-192-%d-64x28-P0-15.png' % v for v in (0, 28)]),
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--disc-files', required=True)
    a = ap.parse_args()
    exe = bytearray(open(os.path.join(a.disc_files, 'SLPM_870.56'), 'rb').read())
    dat = open(os.path.join(a.disc_files, 'BIN', 'DAT2D.BIN'), 'rb').read()
    for t, v in PALETA_LIVRE.items():
        exe[PALETAS + t] = v
    clubes = list(csv.DictReader(open(os.path.join(DADOS, 'clubes.csv'), encoding='utf-8-sig')))
    serie = {c['id']: c['serie'] for c in clubes}
    vistos = set()
    with open(os.path.join(DADOS, 'bandeiras_mestre.csv'), 'w', encoding='utf-8', newline='') as f:
        w = csv.writer(f, lineterminator='\n')
        w.writerow(['vaga', 'serie', 'formato', 'textura'])
        for t, s in sorted({(t, serie[i]) for _, _, x in LIGAS for t, i in vagas_mestre(clubes, x).items()}):
            p = paleta_bandeira(exe, t)
            pal = bytearray(dat[p:p + 32])
            pal[2] ^= marca(t, s)
            for formato, (cores, nomes) in NOMES.items():
                h = '%016X' % xxhash.xxh3_64_intdigest(bytes(pal[:2 * cores]))
                for n in nomes:
                    assert n.format(h) not in vistos, (t, s, formato)
                    vistos.add(n.format(h))
                    w.writerow([t, s, formato, n.format(h)])
    for tipo in NOMES:
        for linha in csv.DictReader(open(os.path.join(DADOS, tipo + '.csv'), encoding='utf-8-sig')):
            assert linha['textura'] not in vistos, linha
    print('texturas:', len(vistos))


if __name__ == '__main__':
    main()
