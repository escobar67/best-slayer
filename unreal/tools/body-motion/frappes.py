#!/usr/bin/env python3
"""Tous les coups du jeu tels que les animateurs les lancent : clip, instant de départ, vitesse, durée tenue.

    frappes.py <racine du dépôt> <impacts.json> <sortie.txt>
Lu par amplitude.h (tableau d'amplitude et contrôle du cloud). Rien n'est recopié ici : phases, durées, fondus et clips viennent des
données du jeu ; impacts.json (heros_poses/) garde les instants d'impact des clips de héros, qui ne sont pas dans le dépôt.

Format : « F id modèle échelle coup taille » puis des lignes « S genre clip départ vitesse durée fondu boucle geste tenue ».
Vitesse négative : le clip entier tient dans cette durée (préparation). Genre : A avant (non mesuré), P préparation, C coup ;
"""
import json
import os
import sys

ROOT, IMPACTS, DEST = sys.argv[1:4]
DATA = os.path.join(ROOT, "unreal/BestSlayer/Data")


def read(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def deep(a, b):
    out = dict(a)
    for k, v in b.items():
        out[k] = deep(out[k], v) if isinstance(v, dict) and isinstance(out.get(k), dict) else v
    return out


def game(name):
    base = read(os.path.join(ROOT, "assets/data", name))
    own = os.path.join(DATA, "reglages", name)
    return deep(base, read(own)) if os.path.exists(own) else base


ANIM = read(DATA + "/animation.json")
PRES = read(DATA + "/presentation.json")["models"]
GEST = read(DATA + "/boss_gestures.json")["bosses"]
CLIPS = read(IMPACTS)
# Taille du modèle au repos, en jeu (cm), mesurée sur son maillage : les os seuls trompent (une carapace, une cape, une lanterne n'en ont pas)
TALL = {"fantassin": 172, "severe": 207, "demain_9": 171, "breche": 198, "faucheur": 197, "tireur": 170, "tank": 212, "petard": 108,
        "fissureur": 117, "soigneur": 286, "volant": 199, "arpenteur": 334, "bourdon": 270, "glaneur": 314, "astrarique": 666,
        "contremaitre": 938, "mere_crachat": 475, "grand_recycleur": 697}
lines = []


def strike(who, model, scale, name, segs):
    lines.append("F %s %s %g %s %d" % (who, model, scale, name, TALL[who]))
    for s in segs:
        kind, clip, start, rate, dur, blend = s[:6]
        loop, gesture, held = (list(s[6:]) + [0, "-", "-"][len(s) - 6:])[:3]
        lines.append("S %s %s %.4f %.4f %.4f %.3f %d %s %s" % (kind, clip, start, rate, dur, blend, loop, gesture, held))


def hero(who):
    data = game("heroes/%s.json" % who)
    kit = data["poses"]["kit"]
    impact = {k: v["impact"] for k, v in CLIPS[who].items()}
    length = {k: v["length"] for k, v in CLIPS[who].items()}
    t = lambda ticks: ticks / 60.0
    phases = [data["attack"]["phases"]] * 2 + [data["attack"]["finisher_phases"]]
    fantassin = who == "fantassin"
    if fantassin:
        own = ANIM["heroes"][who]
        clips, hold = own["clips"], dict(own["hold_s"], **own.get("hold_unreal_s", {}))
        combo = [clips["attack_%d" % i] for i in (1, 2, 3)]
        scale = 1.088
        holds = {"skill": hold["skill"], "ultimate": hold["ultimate"], "hit": hold["hit"], "hit_heavy": hold["hit_heavy"]}
        idle = clips["idle"]
    else:
        clips = PRES[who]["hero_clips"]
        combo = clips["combo"]
        scale = PRES[who]["scale"]
        holds = dict(clips["hold_s"], skill=kit["skill_hold_s"], skill_alt=kit["skill_hold_s"], ultimate=kit["ultimate_hold_s"], hit=kit["hit_hold_s"], hit_heavy=kit["hit_heavy_hold_s"])
        idle = clips["idle"]
    lead = kit.get("lead_s", 0.05)
    rest = ("A", idle, 0, 1, 0.5, 0.1, 1)

    def swing(clip, ph, kind=None):
        """Un coup : il part à son impact moins l'armement."""
        wind, total = t(ph[0]), t(sum(ph))
        start = max(impact.get(clip, 0) - wind, 0)
        blend = min(0.1, max(wind, 0.02)) if fantassin else 0.1
        return [(kind or "P", clip, start, 1, wind, blend), (kind or "C", "=", 0, 1, total - wind, 0)]
    before = [rest]
    for i, clip in enumerate(combo):
        strike(who, who, scale, "coup_%d" % (i + 1), before + swing(clip, phases[i]))
        before = before + swing(clip, phases[i], "A")
    strike(who, who, scale, "reprise", before + swing(combo[0], phases[0]))   # on enchaîne : le premier coup part du retour du troisième

    def led(name, clip, dur, by):
        start = max(impact.get(clip, 0) - by, 0)
        strike(who, who, scale, name, [rest, ("P", clip, start, 1, by, 0.1), ("C", "=", 0, 1, dur - by, 0)])
    if fantassin:
        strike(who, who, scale, "moulinet", before[:5] + swing(clips["spin"], phases[2]))
        dash = data["dash_attack"]
        led("elan", clips["dash_attack"], t(dash["strike_ticks"] + dash["recover_ticks"]), t(3))
        led("montante", clips["rising"], t(sum(phases[0])), t(phases[0][0]))
        charge = data["combos"]["charge"]
        strike(who, who, scale, "charge", [rest, ("A", clips["charge"], 0, 1, 0.5, 0.15), ("C", clips["charge_release"], max(impact.get(clips["charge_release"], 0) - 0.03, 0), 1, t(charge["strike_ticks"][1] + charge["recover_ticks"]), 0.05)])
        strike(who, who, scale, "competence", [rest, ("C", clips["skill"], 0, 1, holds["skill"], 0.1)])
        wind = data["ultimate"]["windup"]
        strike(who, who, scale, "ultime", [rest, ("P", clips["ultimate"], 0, 1, wind, 0.1), ("C", "=", 0, 1, holds["ultimate"] - wind, 0)])
        strike(who, who, scale, "plongeon", [rest, ("A", clips["plunge"], 0, 1, 0.3, 0.06), ("C", clips["plunge_land"], 0, 1, 0.3, 0.05)])
    else:
        if clips.get("pause_finisher"):
            strike(who, who, scale, "retardement", before[:5] + swing(clips["pause_finisher"], phases[2]))
        led("elan", clips["dash_attack"], holds["dash_attack"], lead)
        pose = clips.get("charge_pose") or {}
        by, blend = pose.get("release_lead_s", lead), pose.get("release_blend_s", 0.1)
        clip = clips["charge_release"]
        strike(who, who, scale, "charge", [rest, ("A", clips["charge"], 0, 1, 0.5, 0.15, 1), ("C", clip, max(impact.get(clip, 0) - by, 0), 1, holds["charge_release"], blend)])
        led("competence", clips["skill"], holds["skill"], lead)
        for key, name in (("skill_alt", "competence_2"), ("jump_cancel", "saut"), ("ult_step", "ultime_pas"), ("plunge", "plongeon")):
            if clips.get(key):
                dur = data["ultimate"].get("step_interval", 0.14) if key == "ult_step" else holds.get(key, length[clips[key]])
                led(name, clips[key], dur, lead)
        segs = [rest, ("P", clips["ult_windup"], 0, 1, data["ultimate"]["windup"], 0.1)]
        if clips.get("ultimate"):
            segs.append(("C", clips["ultimate"], max(impact.get(clips["ultimate"], 0) - lead, 0), 1, holds["ultimate"], 0.1))
        strike(who, who, scale, "ultime", segs)
    strike(who, who, scale, "touche", [rest, ("C", clips["hit"], 0, 1, holds["hit"], 0.1)])
    strike(who, who, scale, "choc_lourd", [rest, ("C", clips["hit_heavy"], 0, 1, holds["hit_heavy"], 0.1)])


def foe(who, spec):
    model = {"soigneur": "enm_soigneur_jeu", "volant": "enm_volant_jeu"}.get(who, "enm_%s%s" % (who, "" if who in ("arpenteur", "bourdon", "glaneur") else "_tripo_rig"))
    rest = ("A", "idle", 0, 1, 0.5, 0.12, 1)
    moves = {k: v for k, v in spec.get("moves", {}).items() if isinstance(v, dict) and "windup" in v}
    own = {"arpenteur": "point", "bourdon": "overload", "glaneur": "dump"}.get(who)
    if not moves:
        moves = {"coup": spec}
    for name, m in moves.items():
        clip = own if name == own else "attack"
        wind = m.get("windup") or CLIPS["ennemis"].get(who, {}).get(clip + "_windup", 0.8)
        after = m.get("active", 0.15) + m.get("recover", 0.6)
        strike(who, model, 1, name, [rest, ("P", clip + "_windup", 0, -wind, wind, 0.12), ("C", clip, 0, 1, min(after, 0.6), 0.12)])
    late = spec.get("late_attack")
    if late:
        prof = ANIM["body_motion"]["profiles"][who]
        under = prof.get("late_strike_clip") or "idle"
        strike(who, model, 1, "seconde", [rest, ("P", "idle", 0, 1, late["windup"], 0.12, 1, "-", "late_windup"),
                                          ("C", under, 0, 1, min(late["active"] + late["recover"], 0.6), 0.12, int(under == "idle"), "-", "late_strike")])


def boss(who, spec):
    model = {"contremaitre": "bos_contremaitre_robot"}.get(who, "bos_%s_tripo" % who)
    scale = PRES[who].get("scale") or 3.15
    alias = PRES[who].get("clip_alias", {})
    rest = ("A", "idle", 0, 1, 0.6, 0.15, 1)
    for name, m in spec["attacks"].items():
        if not isinstance(m, dict) or name in ("gutters", "echo"):   # retours d'un coup : le corps finit le sien
            continue
        wind, segs = m["windup"], [rest]
        for kind, key, dur in (("P", "windup_" + name, wind), ("C", "attack_" + name, 0.8)):
            g = GEST.get(who, {}).get(key)
            if g:
                segs.append((kind, g["clip"], 0, -dur if kind == "P" else 1, dur, 0.15, 0, key))
            else:
                segs.append((kind, alias.get(key, key), 0, -dur if kind == "P" else 1, dur, 0.15))
        strike(who, model, scale, name, segs)


for h in ("fantassin", "severe", "demain_9", "breche"):
    hero(h)
types = game("enemies.json")["types"]
for e in ("faucheur", "tireur", "tank", "petard", "fissureur", "soigneur", "volant", "arpenteur", "bourdon", "glaneur"):
    foe(e, types[e])
for b, spec in game("bosses.json").items():
    if isinstance(spec, dict) and "attacks" in spec:
        boss(b, spec)
with open(DEST, "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
