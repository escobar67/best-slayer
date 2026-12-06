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


def scene(ls):
    return next((l.split(" ", 1)[1] for l in ls if l.startswith("scene ")), "")


def roster(ls):
    return next((l.split(" ", 1)[1] for l in ls if l.startswith("roster ")), "")


def positions(ls):
    out = {}
    for l in ls:
        m = re.match(r"pos tick=(\d+) (.*)", l)
        if m:
            out[int(m.group(1))] = {int(k): tuple(map(float, v.split(","))) for k, v in (p.split(":") for p in m.group(2).split())}
    return out


# Image de l'invité au-delà de laquelle une seconde de mesure est « à-coup » (seconde figée de l'invité : chargement,
# compilation de shaders). Pendant l'à-coup, l'invité ne lit pas sa liaison : les paquets arrivés et les renvois
# fiables de l'hôte sont comptés d'un coup dans la seconde qui suit. Mesure du 2026-12-06 : image de 512 ms, seconde à
# 44,8 ko/s entre deux secondes à 27 et 23 ko/s.
STALL_MS = 250
# Plafond de la pointe BRUTE : le moyennage d'une seconde d'à-coup ne doit pas cacher une vraie rafale (renvois fiables
# en masse, message trop gros) : au-delà de 1,5 × le budget, échec même si la pointe moyennée passe (relecture du
# 2026-12-06). Pointes brutes mesurées ce jour-là : 31 à 45 ko/s.
RAW_PEAK_CAP = 60000


def stall_aware_peak(stats):
    """Pointe de débit descendant où une seconde à-coup (image > STALL_MS) est moyennée avec la précédente : les octets
    restent comptés, seulement répartis sur les deux secondes. Une seconde à-coup en tête de liste reste seule. La pointe
    brute garde son propre plafond (RAW_PEAK_CAP)."""
    peak = 0
    for i, st in enumerate(stats):
        v = st["down_Bps"]
        if st.get("frame_max_ms", 0) > STALL_MS and i > 0:
            v = (v + stats[i - 1]["down_Bps"]) / 2
        peak = max(peak, v)
    return peak


args = sys.argv[1:]
# --match : partie mesurée (E13e, E17) : empreintes comparées et toutes identiques, ennemis vus chez l'invité, débit
# descendant moyen de l'invité ≤ 40 ko/s (ADR-0015 point 12).
match_checks = "--match" in args
# --predict=S : héros de l'invité prédit (E19) sous latence simulée : écart moyen prédit / confirmé < 10 cm, moins d'une
# correction visible (> 0,5 m, hors recul) par minute, accusés reçus.
predict_s = next((float(a.split("=", 1)[1]) for a in args if a.startswith("--predict=")), 0.0)
# --reconnect : l'invité a coupé sa liaison puis est revenu (E26) : coupure vue par l'hôte, retour au même emplacement
# dans le délai de grâce (jamais « timeout »), reconnexion terminée chez l'invité
reconnect_checks = "--reconnect" in args
# --replay : « Rejouer ensemble » (retour du test du 2026-11-22) : partie perdue, retour au salon des deux côtés, appui
# sur « Rejouer », invité prêt, seconde partie lancée par l'hôte sur la MÊME connexion (une seule acceptation)
replay_checks = "--replay" in args
args = [a for a in args if a not in ("--match", "--reconnect", "--replay") and not a.startswith("--predict=")]
if len(args) < 4 or len(args) % 2:
    print(__doc__ or "usage : verdict.py hôte code invité code …")
    sys.exit(2)
host, host_code = lines(args[0]), int(args[1])
guests = [(i + 1, lines(args[2 + 2 * i]), int(args[3 + 2 * i])) for i in range((len(args) - 2) // 2)]


def last_round(ls):
    """Lignes de la dernière partie seulement (« Rejouer ensemble » : les ticks repartent de 0 à la seconde)."""
    starts = [i for i, l in enumerate(ls) if l.startswith("round n=")]
    return ls[starts[-1]:] if replay_checks and starts else ls


hp = positions(last_round(host))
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
    if scene(g) != scene(host) or scene(host) == "":
        fail("cartes différentes : hôte « %s », invité %d « %s »" % (scene(host), n, scene(g)))
    gp = positions(last_round(g))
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
    extra = ""
    if match_checks:
        import json
        stats = [json.loads(l[len("stats "):]) for l in g if l.startswith("stats ")]
        if not stats:
            fail("invité %d : aucune mesure" % n)
        last = stats[-1]
        loaded_stats = [st for st in stats if st.get("entities", 0) > 0]
        loaded = [st["down_Bps"] for st in loaded_stats]
        avg = sum(loaded) / len(loaded) if loaded else 0
        raw_peak = max(loaded) if loaded else 0
        peak = stall_aware_peak(loaded_stats)
        if last.get("hash_diff", 0) != 0:
            fail("invité %d : %d empreintes différentes de celles de l'hôte (désynchronisation)" % (n, last["hash_diff"]))
        if last.get("hash_ok", 0) < 10:
            fail("invité %d : seulement %d empreintes comparées" % (n, last.get("hash_ok", 0)))
        if last.get("replicas_max", 0) < 1:
            fail("invité %d : aucun ennemi répliqué" % n)
        if avg > 40000:
            fail("invité %d : débit descendant moyen %.1f ko/s > 40 ko/s" % (n, avg / 1000.0))
        if peak > 40000:
            fail("invité %d : pointe de débit descendant %.1f ko/s > 40 ko/s (brute %.1f)" % (n, peak / 1000.0, raw_peak / 1000.0))
        if raw_peak > RAW_PEAK_CAP:
            fail("invité %d : pointe brute de débit descendant %.1f ko/s > %d ko/s" % (n, raw_peak / 1000.0, RAW_PEAK_CAP // 1000))
        host_stats = [json.loads(l[len("stats "):]) for l in host if l.startswith("stats ")]
        # Mesures par seconde des deux côtés depuis le départ : l'hôte tourne quelques secondes de plus, on compare la
        # même seconde (à une seconde de décalage près : 10 éliminations ou 10 %)
        host_kills = host_stats[min(len(stats), len(host_stats)) - 1].get("kills", 0) if host_stats else 0
        guest_kills = stats[-1].get("kills", 0)
        if host_kills > 0 and abs(guest_kills - host_kills) > max(10, host_kills // 10):
            fail("invité %d : %d éliminations affichées pour %d chez l'hôte" % (n, guest_kills, host_kills))
        frame_max = max([st.get("frame_max_ms", 0) for st in stats] or [0])
        extra = ", empreintes %d identiques / 0 différente (%d non comparées), %d ennemis au plus, descendant moyen %.1f ko/s (pointe %.1f, brute %.1f), éliminations %d/%d, préchauffage %d ms, image la plus longue %d ms" % (
            last["hash_ok"], last.get("hash_skipped", 0), last["replicas_max"], avg / 1000.0, peak / 1000.0, raw_peak / 1000.0, guest_kills,
            host_kills, last.get("prewarm_ms", 0), frame_max)
    if predict_s > 0:
        import json
        preds = [json.loads(l[len("stats "):]).get("pred") for l in g if l.startswith("stats ")]
        preds = [p for p in preds if p]
        if not preds:
            fail("invité %d : aucune mesure de prédiction (héros non prédit ?)" % n)
        p = preds[-1]
        if p["acks"] < 10:
            fail("invité %d : seulement %d accusés de prédiction reçus" % (n, p["acks"]))
        if p["err_mean_cm"] >= 10.0:
            fail("invité %d : écart moyen prédit / confirmé %.2f cm ≥ 10 cm" % (n, p["err_mean_cm"]))
        per_min = p["snaps"] * 60.0 / predict_s
        if per_min >= 1.0:
            fail("invité %d : %d corrections visibles (> 0,5 m) en %d s, soit %.1f par minute" % (n, p["snaps"], predict_s, per_min))
        extra += ", prédiction : %d accusés, écart moyen %.2f cm (max %.1f cm), %d rejeux, %d corrections douces, %d visibles, %d reculs, %d trames manquées chez l'hôte, dilatation %.3f" % (
            p["acks"], p["err_mean_cm"], p["err_max_cm"], p["replays"], p["smooth"], p["snaps"], p.get("knockbacks", 0),
            p["starved"], p["dilation"])
    if reconnect_checks:
        if not any(l.startswith("cut for=") for l in g):
            fail("invité %d : la coupure simulée n'a pas eu lieu" % n)
        if not any(l == "reconnect active=false" for l in g):
            fail("invité %d : pas revenu après sa coupure" % n)
        if not any(l == "peer_left slot=%d reason=disconnected" % slot for l in host):
            fail("hôte : la coupure de l'invité %d n'a pas été vue" % n)
        if any(l == "peer_left slot=%d reason=timeout" % slot for l in host):
            fail("hôte : l'invité %d est parti (délai de grâce dépassé)" % n)
        if sum(1 for l in host if l == "peer_joined slot=%d" % slot) < 2:
            fail("hôte : l'invité %d n'est pas revenu à son emplacement" % n)
        after = [t for t in common if t > 60 * 20]
        if len(after) < 3:
            fail("invité %d : trop peu d'états communs après le retour (%d)" % (n, len(after)))
        extra += ", coupure de 6 s puis retour au même emplacement, %d états comparés après" % len(after)
    if replay_checks:
        for who, ls in (("hôte", host), ("invité %d" % n, g)):
            for step in ("replay lobby", "replay pressed", "round n=2"):
                if not any(l.startswith(step) for l in ls):
                    fail("%s : étape « %s » de « Rejouer ensemble » absente" % (who, step))
            if sum(1 for l in ls if l.startswith("running")) != 2:
                fail("%s : %d départs de partie au lieu de 2" % (who, sum(1 for l in ls if l.startswith("running"))))
        if not any(l == "replay ready" for l in g):
            fail("invité %d : ne s'est pas remis prêt au salon" % n)
        if not any(l == "replay start" for l in host):
            fail("hôte : n'a pas relancé la seconde partie")
        if len(accepted) != 1:
            fail("invité %d : %d acceptations (la connexion devait rester ouverte)" % (n, len(accepted)))
        extra += ", seconde partie depuis le salon gardé, sans nouvelle connexion"
    summary.append("invité %d → emplacement %d, %d états comparés, déplacé de %.1f m%s" % (n, slot, len(common), moved, extra))
if host_code != 0:
    fail("l'hôte s'est terminé avec le code %d" % host_code)
print("OK : héros « %s » identiques partout, carte %s ; %s" % (roster(host), scene(host), " ; ".join(summary)))
