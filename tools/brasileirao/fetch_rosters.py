"""Coleta os 40 clubes das Séries A e B (temporada 2026) e seus elencos no Transfermarkt.

Gera em mods/brasileirao-data/:
  clubes.csv     clube, série, sigla, cores, escudo
  jogadores.csv  elenco com posição, idade, altura, pé, valor e atributos estimados

Uso: python -I tools/brasileirao/fetch_rosters.py [pasta_de_saida]
O Transfermarkt numera a temporada brasileira de 2026 como saison_id=2025.
"""
import csv
import math
import re
import sys
import time
import unicodedata
from pathlib import Path

import requests
from bs4 import BeautifulSoup

BASE = "https://www.transfermarkt.com.br"
SEASON = "2025"  # = Brasileirão 2026
LEAGUES = [("A", "campeonato-brasileiro-serie-a", "BRA1"), ("B", "campeonato-brasileiro-serie-b", "BRA2")]
HEADERS = {"User-Agent": "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 Chrome/131 Safari/537.36"}

# Siglas curtas usadas no placar (3 letras).
SIGLAS = {
    "679": "CAP", "330": "CAM", "537": "BOT", "614": "FLA", "978": "VAS", "17776": "CHA",
    "10997": "REM", "776": "CFC", "609": "CRU", "10010": "BAH", "2125": "VIT", "2462": "FLU",
    "210": "GRE", "3876": "MIR", "8793": "RBB", "199": "COR", "6600": "INT", "1023": "PAL",
    "221": "SAN", "585": "SAO", "1134": "PON", "2863": "AME", "64918": "ATH", "15172": "ACG",
    "2035": "AVA", "9030": "BFC", "11449": "CRB", "2029": "CEA", "7178": "CRI", "28022": "CUI",
    "10492": "JUV", "10870": "FOR", "3197": "GOI", "37474": "NOV", "1693": "LON", "2646": "NAU",
    "27214": "OPE", "8718": "SPT", "16439": "SBE", "5677": "VNO",
}

# Cores tradicionais para os clubes sem cores no Transfermarkt (preenchidas à mão; conferir).
CORES_MANUAIS = {
    "679": ["#C8102E", "#000000"], "8793": ["#FFFFFF", "#E30613"], "210": ["#0D80BF", "#000000", "#FFFFFF"],
    "776": ["#00544D", "#FFFFFF"], "17776": ["#00843D", "#FFFFFF"], "10870": ["#D71920", "#003DA5", "#FFFFFF"],
    "8718": ["#D71920", "#000000"], "37474": ["#FFD200", "#000000"], "3197": ["#006B3F", "#FFFFFF"],
    "10492": ["#00843D", "#FFFFFF"], "28022": ["#006B3F", "#FFD200"], "11449": ["#D71920", "#FFFFFF"],
    "64918": ["#000000", "#FFFFFF"], "15172": ["#D71920", "#000000"], "9030": ["#D71920", "#FFFFFF", "#000000"],
    "2035": ["#0047AB", "#FFFFFF"], "16439": ["#FFD200", "#000000"], "1693": ["#4FA9E0", "#FFFFFF"],
    "2863": ["#00843D", "#000000", "#FFFFFF"], "2646": ["#D71920", "#FFFFFF"], "1134": ["#000000", "#FFFFFF"],
}

ELENCO_NO_JOGO = 23  # provisório: o limite real de jogadores por time sai do disco
MIN_GOLEIROS = 3

# Posição do Transfermarkt -> posição do WE2002 (sigla em inglês, como no jogo).
POSICOES = {
    "Goleiro": "GK", "Zagueiro": "CB", "Lateral Esq.": "SB", "Lateral Dir.": "SB",
    "Volante": "DMF", "Meia Central": "CMF", "Meia Esquerda": "SMF", "Meia Direita": "SMF",
    "Meia Ofensivo": "OMF", "Ponta-Esquerda": "WF", "Ponta-Direita": "WF",
    "Seg. Atacante": "SS", "Centroavante": "CF", "Atacante": "CF",
}

# Perfil de atributos por posição: deslocamento em relação ao nível geral.
PERFIS = {
    "GK":  dict(ataque=-35, defesa=5, velocidade=-15, passe=-10, chute=-30, tecnica=-15, fisico=0, goleiro=8),
    "CB":  dict(ataque=-20, defesa=8, velocidade=-5, passe=-5, chute=-15, tecnica=-10, fisico=6, goleiro=-45),
    "SB":  dict(ataque=-5, defesa=3, velocidade=5, passe=0, chute=-10, tecnica=-3, fisico=0, goleiro=-45),
    "DMF": dict(ataque=-8, defesa=5, velocidade=-3, passe=3, chute=-8, tecnica=-2, fisico=4, goleiro=-45),
    "CMF": dict(ataque=0, defesa=-2, velocidade=0, passe=6, chute=-3, tecnica=3, fisico=0, goleiro=-45),
    "SMF": dict(ataque=2, defesa=-6, velocidade=5, passe=3, chute=-3, tecnica=3, fisico=-2, goleiro=-45),
    "OMF": dict(ataque=5, defesa=-12, velocidade=0, passe=6, chute=2, tecnica=7, fisico=-4, goleiro=-45),
    "WF":  dict(ataque=6, defesa=-15, velocidade=8, passe=0, chute=2, tecnica=6, fisico=-4, goleiro=-45),
    "SS":  dict(ataque=7, defesa=-15, velocidade=4, passe=2, chute=4, tecnica=6, fisico=-2, goleiro=-45),
    "CF":  dict(ataque=8, defesa=-18, velocidade=2, passe=-4, chute=8, tecnica=0, fisico=5, goleiro=-45),
}


def get(url):
    for tentativa in range(4):
        r = requests.get(url, headers=HEADERS, timeout=30)
        if r.status_code == 200:
            time.sleep(1.5)
            return BeautifulSoup(r.text, "html.parser")
        time.sleep(5 * (tentativa + 1))
    raise RuntimeError(f"{url}: HTTP {r.status_code}")


def ascii_upper(texto):
    return unicodedata.normalize("NFKD", texto).encode("ascii", "ignore").decode().upper()


def nome_curto(nome):
    """Nome para a tela do jogo: sem acento, maiúsculo, até 12 letras (limite provisório)."""
    partes = ascii_upper(nome).split()
    if not partes:
        return ""
    candidato = partes[-1] if len(partes) > 1 else partes[0]
    if len(" ".join(partes)) <= 12:
        candidato = " ".join(partes)
    return candidato[:12]


def valor_em_euros(texto):
    m = re.search(r"([\d.,]+)\s*(mi|mil)", texto)
    if not m:
        return 0
    numero = float(m.group(1).replace(".", "").replace(",", "."))
    return int(numero * (1_000_000 if m.group(2) == "mi" else 1_000))


def clubes_da_liga(serie, slug, codigo):
    sopa = get(f"{BASE}/{slug}/startseite/wettbewerb/{codigo}/saison_id/{SEASON}")
    vistos = {}
    for a in sopa.select(f'a[href*="/startseite/verein/"][href$="/saison_id/{SEASON}"][title]'):
        m = re.match(r"/([^/]+)/startseite/verein/(\d+)/", a["href"])
        if m and m.group(2) not in vistos:
            vistos[m.group(2)] = dict(id=m.group(2), slug=m.group(1), nome=a["title"], serie=serie)
    return list(vistos.values())


def cores_do_clube(clube):
    sopa = get(f"{BASE}/{clube['slug']}/datenfakten/verein/{clube['id']}")
    cores = []
    for span in sopa.select("p.vereinsfarbe span, span.vereinsfarbe, td span[style*=background-color]"):
        m = re.search(r"background-color:\s*(#[0-9A-Fa-f]{6})", span.get("style", ""))
        if m and m.group(1).upper() not in cores:
            cores.append(m.group(1).upper())
    if not cores:
        cores = list(dict.fromkeys(c.upper() for c in re.findall(r"background-color:\s*(#[0-9A-Fa-f]{6})", str(sopa))))[:3]
    return cores


def elenco(clube):
    sopa = get(f"{BASE}/{clube['slug']}/kader/verein/{clube['id']}/saison_id/{SEASON}/plus/1")
    tabela = sopa.select_one("table.items")
    jogadores = []
    for tr in tabela.select("tbody > tr"):
        tds = tr.find_all("td", recursive=False)
        if len(tds) < 10:
            continue
        linhas = tds[1].select("table.inline-table tr")
        nome = linhas[0].get_text(" ", strip=True) if linhas else ""
        posicao = linhas[1].get_text(" ", strip=True) if len(linhas) > 1 else ""
        nasc = tds[2].get_text(" ", strip=True)
        idade = re.search(r"\((\d+)\)", nasc)
        nacs = [img.get("title", "") for img in tds[3].find_all("img")]
        altura = tds[4].get_text(strip=True).replace("m", "").replace(",", "")
        jogadores.append(dict(
            clube_id=clube["id"], numero=tds[0].get_text(strip=True).replace("-", ""),
            nome=nome, nome_jogo=nome_curto(nome), posicao_tm=posicao,
            posicao_we=POSICOES.get(posicao, "?"),
            nascimento=nasc.split(" (")[0], idade=idade.group(1) if idade else "",
            nacionalidade=nacs[0] if nacs else "", altura_cm=altura if altura.isdigit() else "",
            pe=tds[5].get_text(strip=True), valor_eur=valor_em_euros(tds[9].get_text(" ", strip=True)),
        ))
    return jogadores


def estimar_atributos(jogadores):
    """Nível geral 55-95 pelo valor de mercado (percentil entre os 40 clubes), depois perfil por posição.

    É uma estimativa inicial para ajuste manual; a escala final segue o formato do jogo.
    """
    valores = sorted(math.log1p(j["valor_eur"]) for j in jogadores)
    n = len(valores)
    for j in jogadores:
        v = math.log1p(j["valor_eur"])
        abaixo = sum(1 for x in valores if x < v)
        nivel = round(55 + 40 * (abaixo / max(n - 1, 1)))
        j["nivel_estimado"] = nivel
        perfil = PERFIS.get(j["posicao_we"], PERFIS["CMF"])
        for atributo, desvio in perfil.items():
            j[atributo] = max(1, min(99, nivel + desvio))


def selecionar_elenco_do_jogo(jogadores):
    """Marca no_jogo=1 nos 23 mais valiosos de cada clube, garantindo 3 goleiros."""
    por_clube = {}
    for j in jogadores:
        j["no_jogo"] = 0
        por_clube.setdefault(j["clube_id"], []).append(j)
    for lista in por_clube.values():
        lista.sort(key=lambda j: -j["valor_eur"])
        goleiros = [j for j in lista if j["posicao_we"] == "GK"][:MIN_GOLEIROS]
        escolhidos = goleiros + [j for j in lista if j not in goleiros][: ELENCO_NO_JOGO - len(goleiros)]
        for j in escolhidos:
            j["no_jogo"] = 1


def main():
    saida = Path(sys.argv[1] if len(sys.argv) > 1 else "mods/brasileirao-data")
    saida.mkdir(parents=True, exist_ok=True)
    clubes, jogadores = [], []
    for serie, slug, codigo in LEAGUES:
        for clube in clubes_da_liga(serie, slug, codigo):
            cores = cores_do_clube(clube)
            fonte_cores = "transfermarkt"
            if not cores:
                cores, fonte_cores = CORES_MANUAIS.get(clube["id"], []), "manual"
            clube.update(
                cores_fonte=fonte_cores,
                sigla=SIGLAS.get(clube["id"], ascii_upper(clube["nome"])[:3]),
                nome_jogo=ascii_upper(clube["nome"])[:16],
                cor1=cores[0] if cores else "", cor2=cores[1] if len(cores) > 1 else "",
                cor3=cores[2] if len(cores) > 2 else "",
                escudo_url=f"https://tmssl.akamaized.net/images/wappen/big/{clube['id']}.png",
                fonte=f"{BASE}/{clube['slug']}/kader/verein/{clube['id']}/saison_id/{SEASON}",
            )
            js = elenco(clube)
            clube["jogadores"] = len(js)
            clubes.append(clube)
            jogadores.extend(js)
            print(f"{serie} {clube['sigla']} {clube['nome']}: {len(js)} jogadores, cores {cores}", flush=True)
    estimar_atributos(jogadores)
    selecionar_elenco_do_jogo(jogadores)
    nomes = {c["id"]: c["nome"] for c in clubes}
    for j in jogadores:
        j["clube"] = nomes[j["clube_id"]]

    campos_clube = ["id", "serie", "nome", "nome_jogo", "sigla", "cor1", "cor2", "cor3", "cores_fonte", "jogadores", "escudo_url", "fonte"]
    with open(saida / "clubes.csv", "w", newline="", encoding="utf-8-sig") as f:
        w = csv.DictWriter(f, campos_clube, extrasaction="ignore")
        w.writeheader()
        w.writerows(clubes)
    campos_jog = ["clube_id", "clube", "no_jogo", "numero", "nome", "nome_jogo", "posicao_we", "posicao_tm", "nascimento",
                  "idade", "nacionalidade", "altura_cm", "pe", "valor_eur", "nivel_estimado",
                  "ataque", "defesa", "velocidade", "passe", "chute", "tecnica", "fisico", "goleiro"]
    with open(saida / "jogadores.csv", "w", newline="", encoding="utf-8-sig") as f:
        w = csv.DictWriter(f, campos_jog, extrasaction="ignore")
        w.writeheader()
        w.writerows(jogadores)
    print(f"OK: {len(clubes)} clubes, {len(jogadores)} jogadores em {saida}")


if __name__ == "__main__":
    main()
