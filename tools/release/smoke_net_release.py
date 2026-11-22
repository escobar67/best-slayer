#!/usr/bin/env python3
# Contrôle réseau du build RELEASE exporté (2026-11-22, alpha coop 0.2.0 ; procédure : design/multijoueur/deploiement.md).
# La sonde NETPROBE du harnais (tools/net/run_two.sh) n'existe qu'en debug : ici, un hôte et un invité du binaire
# DISTRIBUÉ jouent ensemble sans écran (bot scripté, `--expect=1` : l'hôte lance dès que l'invité est là ; profils
# séparés par HOME / XDG), l'invité passant par un relais UDP local qui compte le trafic dans chaque sens.
# Une partie en cours se voit au trafic : paquets d'entrées de l'invité vers l'hôte (60 /s), instantanés de l'hôte vers
# l'invité (20 /s, net.json > snapshot_hz) ; dans le salon, seuls quelques messages passent. Puis le journal réseau que
# chaque poste écrit dans son profil (user://logs/net_host_*.log, net_guest_*.log, aussi en release) : pair connecté,
# empreintes d'état identiques chez l'invité, ennemis tués et vus.
# Usage : python3 tools/release/smoke_net_release.py build/BestSlayer.x86_64 [secondes de partie, 40 par défaut]
#           [--guest=<autre binaire>]   invité lancé avec un autre binaire que l'hôte (Linux ↔ Windows sous Wine :
#                                       tools/release/wine_run.sh tient lieu de binaire, voir son en-tête)
#           [--startup=<s>]             attente avant de lancer l'invité (3 s ; 15 s si l'hôte tourne sous Wine)
# Affiche le trafic par tranche de 5 s, puis « OK : … » (code 0) ou « ÉCHEC : motif » (code 1).
import json
import os
import random
import re
import select
import signal
import socket
import subprocess
import sys
import tempfile
import time

# Seuils d'une partie en cours, en paquets par seconde sur les 10 dernières secondes (moitié des fréquences nominales).
MIN_DOWN_PPS = 10.0
MIN_UP_PPS = 20.0
# Empreintes d'état comparées par l'invité (une par seconde de partie) : au moins ce nombre, et aucune différente.
MIN_HASH_OK = 10
STARTUP_S = 3.0
ERROR_PATTERNS = re.compile(r"SCRIPT ERROR|Parse Error|USER ERROR|ERROR: .*(load|Failed|Cannot|Invalid)")


def launch(binary, work, name, args):
    env = dict(os.environ)
    # Exe Windows sous Wine (tools/release/wine_run.sh) : son préfixe modèle reste dans le VRAI dossier personnel (sinon
    # recréé à chaque poste, ~700 Mo et une minute), HOME étant remplacé ci-dessous par le profil du poste.
    env.setdefault("WINE_TEMPLATE", os.path.join(os.environ.get("HOME", "/tmp"), ".cache", "bs-wine-template"))
    for key, sub in (("HOME", "home"), ("XDG_DATA_HOME", "data"), ("XDG_CONFIG_HOME", "cfg"), ("XDG_CACHE_HOME", "cache")):
        env[key] = os.path.join(work, name, sub)
        os.makedirs(env[key], exist_ok=True)
    log = open(os.path.join(work, name + ".log"), "wb")
    return subprocess.Popen([binary, "--headless", "--"] + args, env=env, stdout=log, stderr=subprocess.STDOUT,
                            start_new_session=True), log


def stop(proc):
    if proc.poll() is None:
        os.killpg(proc.pid, signal.SIGTERM)
        try:
            proc.wait(5)
        except subprocess.TimeoutExpired:
            os.killpg(proc.pid, signal.SIGKILL)
            proc.wait()


def errors_in(work, name):
    found = []
    paths = [os.path.join(work, name + ".log")]
    for dirpath, _, files in os.walk(os.path.join(work, name)):
        paths += [os.path.join(dirpath, f) for f in files if f.endswith(".log")]
    for p in paths:
        with open(p, encoding="utf-8", errors="replace") as f:
            found += [l.strip() for l in f if ERROR_PATTERNS.search(l)]
    return found


def net_journal(work, name):
    """Dernière mesure du journal réseau du poste (user://logs/net_<rôle>_*.log, écrit aussi en release : une ligne
    « <ms> {mesures} » par seconde, NetSession.net_stats) ; {} si absent."""
    for dirpath, _, files in os.walk(os.path.join(work, name)):
        for f in sorted(files):
            if f.startswith("net_") and f.endswith(".log"):
                with open(os.path.join(dirpath, f), encoding="utf-8", errors="replace") as fh:
                    rows = [l.split(" ", 1)[1] for l in fh if l.strip() and " {" in l]
                for row in reversed(rows):   # la dernière ligne peut être coupée par l'arrêt du processus
                    try:
                        return json.loads(row)
                    except ValueError:
                        continue
    return {}


def main():
    options = [a for a in sys.argv[1:] if a.startswith("--")]
    positional = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not positional:
        print("usage : smoke_net_release.py <binaire exporté> [secondes] [--guest=<binaire de l'invité>]")
        return 2
    binary = os.path.abspath(positional[0])
    seconds = float(positional[1]) if len(positional) > 1 else 40.0
    guest_binary = binary
    startup_s = STARTUP_S
    for opt in options:
        if opt.startswith("--guest="):
            guest_binary = os.path.abspath(opt[len("--guest="):])
        elif opt.startswith("--startup="):   # hôte sous Wine : il met plus longtemps à écouter (15 s suffisent)
            startup_s = float(opt[len("--startup="):])
        else:
            print("Option inconnue : " + opt)
            return 2
    for b in {binary, guest_binary}:
        if not os.access(b, os.X_OK):
            print("ÉCHEC : binaire introuvable ou non exécutable : " + b)
            return 1
    work = tempfile.mkdtemp(prefix="bs-release-net-")
    host_port = random.randint(26000, 27999)
    relay = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    relay.bind(("127.0.0.1", 0))
    relay_port = relay.getsockname()[1]
    upstream = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    upstream.bind(("127.0.0.1", 0))
    print("Contrôle réseau du build release : hôte %s sur %d, invité %s par le relais %d, journaux dans %s"
          % (os.path.basename(binary), host_port, os.path.basename(guest_binary), relay_port, work))

    host, host_log = launch(binary, work, "host", ["--net=host:%d" % host_port, "--expect=1", "--bot",
                                                   "--mode=tranche", "--hero=fantassin"])
    time.sleep(startup_s)
    guest, guest_log = launch(guest_binary, work, "guest", ["--net=join:127.0.0.1:%d" % relay_port, "--bot", "--hero=breche"])
    guest_addr = None
    per_s = []  # [paquets montants, octets montants, paquets descendants, octets descendants] par seconde
    start = time.monotonic()
    bucket = [0, 0, 0, 0]
    next_tick = start + 1.0
    while time.monotonic() - start < seconds:
        ready, _, _ = select.select([relay, upstream], [], [], 0.05)
        for s in ready:
            data, addr = s.recvfrom(65535)
            if s is relay:
                guest_addr = addr
                upstream.sendto(data, ("127.0.0.1", host_port))
                bucket[0] += 1
                bucket[1] += len(data)
            elif guest_addr is not None:
                relay.sendto(data, guest_addr)
                bucket[2] += 1
                bucket[3] += len(data)
        now = time.monotonic()
        while now >= next_tick:
            per_s.append(bucket)
            bucket = [0, 0, 0, 0]
            next_tick += 1.0
        if host.poll() is not None or guest.poll() is not None:
            break
    alive = {"hôte": host.poll() is None, "invité": guest.poll() is None}
    codes = {"hôte": host.poll(), "invité": guest.poll()}
    stop(guest)
    stop(host)
    host_log.close()
    guest_log.close()

    for i in range(0, len(per_s), 5):
        chunk = per_s[i:i + 5]
        n = len(chunk)
        print("  t=%3d-%3d s  invité→hôte %5.1f paquets/s %6.2f ko/s   hôte→invité %5.1f paquets/s %6.2f ko/s"
              % (i, i + n, sum(c[0] for c in chunk) / n, sum(c[1] for c in chunk) / n / 1000.0,
                 sum(c[2] for c in chunk) / n, sum(c[3] for c in chunk) / n / 1000.0))
    started = next((i for i, c in enumerate(per_s) if c[2] >= MIN_DOWN_PPS and c[0] >= MIN_UP_PPS), None)
    tail = per_s[-10:] if len(per_s) >= 10 else per_s
    up = sum(c[0] for c in tail) / max(len(tail), 1)
    down = sum(c[2] for c in tail) / max(len(tail), 1)
    errs = errors_in(work, "host") + errors_in(work, "guest")
    for e in errs[:10]:
        print("  erreur : " + e)
    if not all(alive.values()):
        dead = [k for k, v in alive.items() if not v]
        print("ÉCHEC : %s arrêté avant la fin (code %s)" % (", ".join(dead), ", ".join(str(codes[k]) for k in dead)))
        return 1
    if guest_addr is None or sum(c[0] for c in per_s) == 0:
        print("ÉCHEC : l'invité n'a rien envoyé")
        return 1
    if started is None or up < MIN_UP_PPS or down < MIN_DOWN_PPS:
        print("ÉCHEC : pas de trafic de partie sur les 10 dernières secondes (invité→hôte %.1f /s, hôte→invité %.1f /s)"
              % (up, down))
        return 1
    if errs:
        print("ÉCHEC : %d erreur(s) dans les journaux" % len(errs))
        return 1
    hj, gj = net_journal(work, "host"), net_journal(work, "guest")
    print("  journal réseau de l'hôte : invités %s, éliminations %s, entités %s, ping %s ms"
          % (hj.get("peers"), hj.get("kills"), hj.get("entities"), hj.get("rtt_ms")))
    print("  journal réseau de l'invité : empreintes identiques %s / différentes %s, éliminations vues %s, répliques %s, "
          "ping %s ms" % (gj.get("hash_ok"), gj.get("hash_diff"), gj.get("kills"), gj.get("replicas_max"), gj.get("rtt_ms")))
    if int(hj.get("peers", 0)) != 1 or int(gj.get("peers", 0)) != 1:
        print("ÉCHEC : journal réseau absent ou sans pair connecté à la fin")
        return 1
    if int(gj.get("hash_diff", 1)) != 0 or int(gj.get("hash_ok", 0)) < MIN_HASH_OK:
        print("ÉCHEC : empreintes d'état de l'invité (%s identiques, %s différentes ; il en faut %d identiques et 0 "
              "différente)" % (gj.get("hash_ok"), gj.get("hash_diff"), MIN_HASH_OK))
        return 1
    if int(hj.get("kills", 0)) < 1 or int(gj.get("replicas_max", 0)) < 1:
        print("ÉCHEC : aucun ennemi tué chez l'hôte ou aucun ennemi vu chez l'invité")
        return 1
    print("OK : connexion, départ de la partie à t≈%d s, partie en cours jusqu'à la fin (%d s ; 10 dernières s : "
          "invité→hôte %.1f paquets/s, hôte→invité %.1f paquets/s), %d empreintes identiques et 0 différente, "
          "%d éliminations, aucun plantage ni erreur de script"
          % (started, len(per_s), up, down, int(gj["hash_ok"]), int(hj["kills"])))
    return 0


if __name__ == "__main__":
    sys.exit(main())
