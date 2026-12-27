"""Laboratório tático: ferramenta de desenvolvimento, fora do jogo e fora do Studio.

  lab.py grava <saida.json> [segundos] [comando fds ...]   filma uma partida de computador contra computador (jogo aberto, porta em PORTA)
  lab.py cena <nome> <saida.json> [segundos]               roda um cenário repetível no campo de prova (motor_teste cena)
  lab.py ver <saida.json> [pagina.html]                    página com campo, zonas, destinos, decisões e valores
  lab.py mede <saida.json> [segundos] [comando fds ...]    só os números, sem filme
  lab.py compara <a.json> <b.json>                         duas gravações lado a lado (versões, estilos, dificuldades)

Para comparar versões do motor: "motor versao 0" é o do jogo original, "motor versao 1" é o novo.
MOTOR_TESTE aponta para o motor_teste compilado; sem ele, procura ao lado deste arquivo.
"""
import json, os, re, socket, subprocess, sys, time

AQUI = os.path.dirname(os.path.abspath(__file__))
FASES = ["saida", "progressao", "ataque", "perdeu", "defesa", "ganhou"]
QUIETO = 60  # quanto do relógio fica travado para a partida não acabar no meio da medida


def jogo(c, **k):
    s = socket.create_connection(("127.0.0.1", int(os.environ.get("PORTA", "4370"))), timeout=30)
    with s:
        s.sendall((json.dumps({**k, "id": 1, "cmd": c}) + "\n").encode())
        b = b""
        while not b.endswith(b"\n"):
            x = s.recv(1 << 20)
            if not x: break
            b += x
    return json.loads(b)


def fds(a): return json.loads(jogo("mod_cmd", name="fds", args=a)["reply"])


def le(end, n): return bytes.fromhex(jogo("read_ram", addr="0x%08X" % end, len=n)["hex"])


def quadro(vai):
    a, b = fds("motor campo 0"), fds("motor campo 1")
    log = fds("motor log %d" % vai)
    lado = lambda c, s: [None if p[0] == "fora" else [s * p[1], s * p[2], s * p[3], s * p[4], s * p[5], s * p[6], p[0], p[8], p[7], p[9]] for p in c["j"]]
    return dict(f=[a["fase"], b["fase"]], b=a["bola"], d=a["dono"], j=[lado(a, 1), lado(b, -1)],
                n=[[l[0], l[1], l[2], l[4], l[5], "", l[6], l[7]] for l in log["log"] if l[2] >= 0]), log["vai"]


def medidas(antes):
    est, m = fds("estatisticas"), [fds("motor medidas 0"), fds("motor medidas 1")]
    r = {k: [b[k] - a[k] for a, b in zip(antes, est)] for k in est[0] if isinstance(est[0][k], (int, float))}
    r = {k: [round(x, 2) for x in v] for k, v in r.items()}
    for k in ("comprimento", "largura", "entre_linhas", "longe_da_casa", "linhas_passe", "pressoes", "pressoes_certas", "roubadas", "trocas", "trocas_ruins", "vaivem", "corre", "gas", "tempo"):
        r[k] = [x[k] for x in m]
    for i, f in enumerate(FASES): r["fase " + f + " (s)"] = [x["fases"][i] for x in m]
    x = fds("medidas")  # estas não dependem do motor: valem para comparar a versão 0 com a 1
    for k in ("defesa", "meio", "ataque", "largura", "marcacao", "pressao"): r["campo " + k] = [t[k] for t in x["times"]]
    r["campo velocidade"] = [x["velocidade"]]
    r["motor (ms)"] = [fds("motor")["ms_medio"], fds("motor")["ms_max"]]
    return r


def grava(saida, seg=60, *cmds, filme=True):
    seg = float(seg); fds("cpu 1")
    for c in cmds: print(c, "->", str(fds(c))[:160])
    while fds("estado")["subfase"] != 1: time.sleep(.3)
    fds("medidas zera"); fds("motor medidas 0 zera"); fds("motor medidas 1 zera"); fds("motor zera"); antes = fds("estatisticas")
    vai = fds("motor log 0")["vai"]; q = []; t0 = time.time(); agora0 = fds("motor")["agora"]
    while time.time() - t0 < seg:
        if le(0x8007591D, 1)[0] < 20: jogo("write_ram", addr="0x8007591D", val=hex(QUIETO))
        if filme:
            x, vai = quadro(vai); x["t"] = round(time.time() - t0, 2); q.append(x); time.sleep(.12)
        else: time.sleep(.5)
    e = fds("motor")
    json.dump(dict(nome="Partida gravada no jogo", times=[t["estilo"] for t in e["times"]], fases=FASES, versao=e["versao"], comandos=cmds, segundos=seg, motor_s=round(e["agora"] - agora0, 1), medidas=medidas(antes), quadros=q),
              open(saida, "w", encoding="utf8"), ensure_ascii=False)
    print(len(q), "quadros em", saida)


def cena(nome, saida, seg=30):
    exe = os.environ.get("MOTOR_TESTE") or os.path.join(AQUI, "motor_teste.exe")
    subprocess.run([exe, "cena", nome, saida, str(seg)], check=True)


def ver(entrada, saida=None):
    saida = saida or re.sub(r"\.json$", "", entrada) + ".html"
    d = json.dumps(json.load(open(entrada, encoding="utf8")), ensure_ascii=False).replace("</", "<\\/")
    open(saida, "w", encoding="utf8").write(open(os.path.join(AQUI, "ver.html"), encoding="utf8").read().replace("/*DADOS*/null", d))
    print(saida)


def compara(a, b):
    A, B = (json.load(open(x, encoding="utf8")) for x in (a, b))
    print("%-22s %18s %18s" % ("", os.path.basename(a), os.path.basename(b)))
    for k in dict.fromkeys([*A["medidas"], *B["medidas"]]):
        print("%-22s %18s %18s" % (k, *(" / ".join("%g" % y for y in x["medidas"].get(k, [])) for x in (A, B))))


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf8"); f, *r = sys.argv[1:] or ["ajuda"]
    {"grava": grava, "cena": cena, "ver": ver, "compara": compara, "mede": lambda *a: grava(*a, filme=False)}.get(f, lambda *a: print(__doc__))(*r)
