#!/usr/bin/env python3
# Retour d'un invité après un PLANTAGE de son jeu, avec de vrais processus (2026-11-22 ; ADR-0015, précisions du soir ;
# GDD Multijoueur PVE, cas limites). Un hôte et un invité du vrai jeu, sans écran, en ENet sur 127.0.0.1, chacun avec
# son profil (HOME / XDG séparés), le bot aux commandes. En pleine partie, l'invité est TUÉ (SIGKILL : ni « au revoir »,
# ni effacement du billet de retour). Il est relancé avec le MÊME profil et la même adresse : il doit reprendre sa place
# (emplacement 2), recharger l'arène et jouer jusqu'au bout avec des empreintes d'état identiques à celles de l'hôte.
# Usage : python3 tools/net/rejoin_after_crash.py [secondes avant le plantage, 15] [secondes avant la relance, 20]
# Variables : GODOT (exécutable, « godot »), GODOT_BIN (export de DEBUG à tester à la place du projet : la sonde NETPROBE
# n'existe qu'en debug, ex. build/verif/BestSlayer-debug.x86_64).
# Affiche « OK : … » (code 0) ou « ÉCHEC : motif » (code 1).
import json
import os
import random
import re
import signal
import subprocess
import sys
import tempfile
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
GODOT = os.environ.get("GODOT", "godot")
GODOT_BIN = os.environ.get("GODOT_BIN", "")
# Partie de l'invité relancé (s, compté depuis SON départ) et marge de l'hôte au-delà.
GUEST2_RUN_S = 30
MIN_HASH_OK = 10


def cmd(args):
    exe = [os.path.abspath(GODOT_BIN), "--headless"] if GODOT_BIN else [GODOT, "--headless", "--path", ROOT]
    return exe + ["--"] + args


def env_for(work, name):
    env = dict(os.environ)
    for key, sub in (("HOME", "home"), ("XDG_DATA_HOME", "data"), ("XDG_CONFIG_HOME", "cfg"), ("XDG_CACHE_HOME", "cache")):
        env[key] = os.path.join(work, name, sub)
        os.makedirs(env[key], exist_ok=True)
    return env


def launch(work, profile, log_name, args):
    log = open(os.path.join(work, log_name + ".log"), "wb")
    return subprocess.Popen(cmd(args), env=env_for(work, profile), stdout=log, stderr=subprocess.STDOUT,
                            start_new_session=True), log


def lines(work, log_name):
    with open(os.path.join(work, log_name + ".log"), encoding="utf-8", errors="replace") as f:
        return f.read().splitlines()


def wait_for(work, log_name, pattern, timeout_s):
    end = time.monotonic() + timeout_s
    rx = re.compile(pattern)
    while time.monotonic() < end:
        if any(rx.search(l) for l in lines(work, log_name)):
            return True
        time.sleep(0.25)
    return False


def result_stats(work, log_name):
    for l in reversed(lines(work, log_name)):
        m = re.search(r"NETPROBE result .*stats=(\{.*\})", l)
        if m:
            try:
                return json.loads(m.group(1))
            except ValueError:
                return {}
    return {}


def find_ticket(work, profile):
    for dirpath, _, files in os.walk(os.path.join(work, profile)):
        if "rejoin.json" in files and dirpath.endswith(os.path.join("net")):
            return os.path.join(dirpath, "rejoin.json")
    return ""


def stop(proc):
    if proc.poll() is None:
        os.killpg(proc.pid, signal.SIGTERM)
        try:
            proc.wait(5)
        except subprocess.TimeoutExpired:
            os.killpg(proc.pid, signal.SIGKILL)
            proc.wait()


def main():
    crash_after = float(sys.argv[1]) if len(sys.argv) > 1 else 15.0
    relaunch_after = float(sys.argv[2]) if len(sys.argv) > 2 else 20.0
    work = tempfile.mkdtemp(prefix="bs-rejoin-")
    port = random.randint(28000, 29999)
    host_run = int(crash_after + relaunch_after + GUEST2_RUN_S + 60)
    print("Retour après plantage : port %d, plantage à %.0f s, relance %.0f s plus tard, journaux dans %s"
          % (port, crash_after, relaunch_after, work))
    host, host_log = launch(work, "host", "host", ["--net=host:%d" % port, "--expect=1", "--bot", "--mode=tranche",
                                                  "--hero=fantassin", "--quit-after=%d" % host_run])
    procs = [host]
    try:
        time.sleep(3)
        guest, g1_log = launch(work, "guest", "guest1", ["--net=join:127.0.0.1:%d" % port, "--bot", "--hero=breche",
                                                         "--quit-after=600"])
        procs.append(guest)
        if not wait_for(work, "guest1", r"NETPROBE running", 120):
            print("ÉCHEC : la première partie de l'invité n'a pas démarré")
            return 1
        time.sleep(crash_after)
        ticket = find_ticket(work, "guest")
        ticket_data = json.load(open(ticket)) if ticket else {}
        killed_at = time.time()
        os.killpg(guest.pid, signal.SIGKILL)   # plantage : rien n'est écrit ni envoyé
        guest.wait()
        g1_log.close()
        if not ticket_data:
            print("ÉCHEC : aucun billet de retour dans le profil de l'invité au moment du plantage")
            return 1
        if not wait_for(work, "host", r"NETPROBE peer_left slot=2 reason=disconnected", 40):
            print("ÉCHEC : l'hôte n'a pas vu la coupure de l'invité")
            return 1
        time.sleep(max(relaunch_after - 0.0, 0.0))
        guest2, g2_log = launch(work, "guest", "guest2", ["--net=join:127.0.0.1:%d" % port, "--bot",
                                                          "--hero=severe", "--quit-after=%d" % GUEST2_RUN_S])
        procs.append(guest2)
        accepted = wait_for(work, "guest2", r"NETPROBE accepted slot=2", 60)
        running = wait_for(work, "guest2", r"NETPROBE running", 180)
        guest2.wait(GUEST2_RUN_S + 120)
        g2_log.close()
        joined_back = sum(1 for l in lines(work, "host") if "NETPROBE peer_joined slot=2" in l)
        g2 = result_stats(work, "guest2")
        roster = [l for l in lines(work, "guest2") if "NETPROBE roster" in l]
        errors = [l for l in lines(work, "guest2") + lines(work, "host") if re.search(r"SCRIPT ERROR|Parse Error", l)]
        for e in errors[:10]:
            print("  erreur : " + e)
        print("  billet au plantage : emplacement %s, data_version %s, dernier signe de vie %.0f s avant le plantage"
              % (ticket_data.get("slot"), ticket_data.get("data_version"), killed_at - float(ticket_data.get("alive", 0))))
        print("  invité relancé : accepté=%s, partie=%s, %s, empreintes %s identiques / %s différentes, ping %s ms"
              % (accepted, running, roster[-1] if roster else "pas de héros", g2.get("hash_ok"), g2.get("hash_diff"),
                 g2.get("rtt_ms")))
        if not accepted:
            print("ÉCHEC : l'invité relancé n'a pas repris l'emplacement 2")
            return 1
        if not running:
            print("ÉCHEC : l'invité relancé n'est pas revenu en partie")
            return 1
        if joined_back < 2:
            print("ÉCHEC : l'hôte n'a pas rendu sa place à l'invité (peer_joined slot=2 vu %d fois)" % joined_back)
            return 1
        if int(g2.get("hash_diff", 1)) != 0 or int(g2.get("hash_ok", 0)) < MIN_HASH_OK:
            print("ÉCHEC : empreintes de l'invité relancé (%s identiques, %s différentes)"
                  % (g2.get("hash_ok"), g2.get("hash_diff")))
            return 1
        if errors:
            print("ÉCHEC : %d erreur(s) de script" % len(errors))
            return 1
        print("OK : invité tué en pleine partie, relancé %.0f s plus tard avec le même profil : emplacement 2 repris, "
              "arène rechargée, %d empreintes identiques et 0 différente, aucune erreur de script"
              % (relaunch_after, int(g2["hash_ok"])))
        return 0
    finally:
        for p in procs:
            stop(p)
        host_log.close()


if __name__ == "__main__":
    sys.exit(main())
