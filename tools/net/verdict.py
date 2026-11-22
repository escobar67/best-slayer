#!/usr/bin/env python3
# Verdict du harnais réseau (plan multijoueur E10b-E10c), lu par tools/net/run_two.sh et run_bots.sh.
# Compare les lignes « NETPROBE » (src/net/net_probe.gd) de l'hôte et de chaque invité :
#   chaque invité accepté, partie démarrée partout, même liste de héros partout, mêmes positions aux mêmes ticks
#   (états reçus = états envoyés, à 1 cm près), héros de chaque invité déplacé chez l'hôte par SES entrées (≥ 0,5 m),
#   tous les processus terminés avec le code 0.
# Usage : verdict.py <journal hôte> <code hôte> <journal invité 1> <code invité 1> [<journal invité 2> <code> …]
# Affiche « OK : … » (code 0) ou « ÉCHEC : motif » (code 1).
import re
import sys


def lines(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        return [l.strip()[len("NETPROBE "):] for l in f if l.startswith("NETPROBE ")]


def fail(msg):
    print("ÉCHEC : " + msg)
    sys.exit(1)


def roster(ls):
    return next((l.split(" ", 1)[1] for l in ls if l.startswith("roster ")), "")


def positions(ls):
    out = {}
    for l in ls:
        m = re.match(r"pos tick=(\d+) (.*)", l)
        if m:
            out[int(m.group(1))] = {int(k): tuple(map(float, v.split(","))) for k, v in (p.split(":") for p in m.group(2).split())}
    return out


args = sys.argv[1:]
if len(args) < 4 or len(args) % 2:
    print(__doc__ or "usage : verdict.py hôte code invité code …")
    sys.exit(2)
host, host_code = lines(args[0]), int(args[1])
guests = [(i + 1, lines(args[2 + 2 * i]), int(args[3 + 2 * i])) for i in range((len(args) - 2) // 2)]
hp = positions(host)
summary = []
for n, g, code in guests:
    refused = [l for l in g if l.startswith("refused ")]
    if refused:
        fail("invité %d refusé par l'hôte (%s)" % (n, refused[0][len("refused "):]))
    accepted = [l for l in g if l.startswith("accepted ")]
    if not accepted:
        fail("l'invité %d n'a pas été accepté (codes de sortie : hôte %d, invité %d)" % (n, host_code, code))
    if not any(l.startswith("running") for l in host) or not any(l.startswith("running") for l in g):
        fail("la partie n'a pas démarré chez l'hôte et l'invité %d" % n)
    if roster(g) != roster(host) or roster(host) == "":
        fail("héros différents : hôte « %s », invité %d « %s »" % (roster(host), n, roster(g)))
    gp = positions(g)
    common = sorted(set(hp) & set(gp))
    if len(common) < 3:
        fail("invité %d : trop peu d'états communs (%d) : l'état des héros n'arrive pas" % (n, len(common)))
    for t in common:
        if set(hp[t]) != set(gp[t]):
            fail("tick %d : héros %s chez l'hôte, %s chez l'invité %d" % (t, sorted(hp[t]), sorted(gp[t]), n))
        for slot in hp[t]:
            d = max(abs(a - b) for a, b in zip(hp[t][slot], gp[t][slot]))
            if d > 0.011:
                fail("tick %d : héros %d à %s chez l'hôte, %s chez l'invité %d" % (t, slot, hp[t][slot], gp[t][slot], n))
    slot = int(accepted[0].split("slot=")[1])
    first, last = hp[common[0]][slot], hp[common[-1]][slot]
    moved = sum((a - b) ** 2 for a, b in zip(first, last)) ** 0.5
    if moved < 0.5:
        fail("le héros de l'invité %d (emplacement %d) n'a pas bougé chez l'hôte (%.2f m) : ses entrées n'arrivent pas" % (n, slot, moved))
    if code != 0:
        fail("l'invité %d s'est terminé avec le code %d" % (n, code))
    summary.append("invité %d → emplacement %d, %d états comparés, déplacé de %.1f m" % (n, slot, len(common), moved))
if host_code != 0:
    fail("l'hôte s'est terminé avec le code %d" % host_code)
print("OK : héros « %s » identiques partout ; %s" % (roster(host), " ; ".join(summary)))
