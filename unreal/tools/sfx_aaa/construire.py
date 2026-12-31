#!/usr/bin/env python3
"""Fabrique les bruitages de la refonte (ue_pro_<événement>_<n>.ogg) et leur table (Data/audio_refonte.json).

  python3 unreal/tools/sfx_aaa/construire.py              tout
  python3 unreal/tools/sfx_aaa/construire.py impact pas_  seulement les événements dont le nom contient un de ces mots
  python3 unreal/tools/sfx_aaa/construire.py --table      la table seule, d'après les fichiers présents

Chaque nouveau son garde de l'ancien événement le niveau entendu (à l'écart écrit dans la recette près), le volume, la priorité, le bus et
l'instant du temps fort : le mixage du jeu et le calage sur les animations restent valables. Seuls les fichiers changent.
"""
import json
import os
import re
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np
import soundfile as sf

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import pro  # noqa: E402
from recettes_pro import son as _son  # noqa: E402,F401  (déclare les recettes)

RECETTES = pro.RECETTES
D = pro.D
UE = os.path.join(D.ROOT, "unreal", "BestSlayer")
DIRS = (os.path.join(D.ROOT, "assets", "audio", "sfx"), os.path.join(UE, "Audio", "sfx"))
# Ce qui part quand on frappe, plusieurs fois par seconde : aucune note tenue (le « ding » que Juan David ne supporte pas, 31/12).
SANS_DING = re.compile(r"^imp_|_impact$|^hit$|^crit$|_finisher$|_plunge$|^rebond_|^trempe$|^gem$|^card_pick$|^percee_|^forge_prete$|^pret_|blade_catch$|^esquive_lue$|^shield_block$|"
                       r"^bulwark_pulse$|^breche_(garde|parade)$|^reflect$|^foyer_palier$|^bos_\w+_hit$|^boss_impact_|^enemy_\w+_death$|^enemy_die$|^item_gain$|^arpenteur_point$")
TABLE = os.path.join(UE, "Data", "audio_refonte.json")


def anciens():
    """Événements tels qu'avant la refonte : Godot, puis les ajouts d'Unreal."""
    with open(os.path.join(D.ROOT, "assets", "data", "audio.json"), encoding="utf-8") as h:
        ev = dict(json.load(h)["events"])
    with open(os.path.join(UE, "Data", "audio_cues.json"), encoding="utf-8") as h:
        ev.update(json.load(h)["audio_overlay"]["events"])
    return ev


def chemin(f):
    return next((os.path.join(d, f) for d in DIRS if os.path.exists(os.path.join(d, f))), None)


def repere(ev):
    """(niveau entendu, instant du temps fort, durée) de l'ancien événement."""
    lv, tp, du = [], [], []
    for f in ev["files"]:
        x = D.read(chemin(f))
        e = np.convolve(D.K(x) ** 2, np.ones(480) / 480, "same")
        lv.append(D.punch(x))
        tp.append(np.argmax(e) / D.SR)
        du.append(len(x) / D.SR)
    # deux anciennes prises en désaccord : la plus prompte fait foi, le jeu lance le son à l'instant du coup
    return float(np.mean(lv)), float(min(tp) if max(tp) - min(tp) > 0.06 and len(tp) == 2 else np.median(tp)), float(np.median(du))


def devant(nom):
    """(marge en dB du choc sur la suite, un seul choc par prise) selon la famille."""
    if re.search(r"^imp_|^impact_|_impact$|_coup$|^hit$|^crit$|^hurt|rebond_|^enemy_tireur_shot|^bos_\w+_hit$|_claque$|_masse$|_frappe$|^forge_frappe$", nom):
        return 4, True
    if re.search(r"_attack_|_strike_|^boss_impact|finisher$|plunge$|_step$|^reception|_death$|_phase$|_dash$|_swing$|charge_depart|wall_slam|^card_|^gem$|foyer|coop|^menu_|^item_|^lock_|^trempe$|^wave_start$|^posture|^rarete|^rebond|_release$|_slam$|_parade$|^pas_", nom):
        return 2, False
    return None, False


def part_grave(nom):
    """Part d'énergie permise sous 120 Hz : le poids est réservé aux coups lourds et aux boss, les lames et les éclairs restent clairs."""
    for motif, p in ((r"^(card|menu|offer|hero|lock|gem|item_gain|level_up|rarete_[123]|pvp|foyer|blade_catch|fantassin_blade)", 0.05),
                     (r"_swing$|dash$|_thrust$|_glisse$|_frappe$|blade_throw$|_dash$|parade|garde|reflect|esquive", 0.12),
                     (r"^(hit|crit|hurt|hurt_light)$|_claque$|^imp_heros|^(fantassin|severe|demain|breche)_impact$|^demain_|^impact_f|_shot$", 0.16),
                     (r"explosion$", 0.25),
                     (r"^severe_|_masse$|_hit$|^enemy_|^breche_|^fantassin_|^pas_|_step$", 0.32)):
        if re.search(motif, nom) and not re.search("ult_|finisher|plunge", nom):
            return p
    return 0.45


def fabrique(nom):
    r = RECETTES[nom]
    niveau, temps, duree = repere(anciens()[nom])
    T = temps if r["T"] is None else r["T"]
    faits, xs = [], []
    for i in range(r["prises"]):
        if r["coup"] is None:
            x = pro.monte(nom, i, r["couches"], T, niveau + r["niveau"], r["long"], r["stereo"], *devant(nom), part_grave(nom))
        else:
            x = pro.entier(nom, i, r["couches"], T, r["long"], r["stereo"], r["part"] or 0.35, r["choc"] or isinstance(r["coup"], (int, float)), chute=r["chute"], eclats=r["eclats"])
        if SANS_DING.search(nom):
            x = pro.mate(x if x.ndim > 1 else x[:, None], T)
            x = x if r["stereo"] else x[:, 0]
        xs.append(pro.comble(x) if "_windup_" in nom else x)
    for i, x in enumerate(xs if r["coup"] is None else pro.egales(xs)):
        out = os.path.join(UE, "Audio", "sfx", "ue_pro_{}_{}.ogg".format(nom, i + 1))
        with sf.SoundFile(out, "w", D.SR, 2 if r["stereo"] else 1, format="OGG", subtype="VORBIS", compression_level=0.35) as h:
            for k in range(0, len(x), 48000):
                h.write(x[k:k + 48000])
        faits.append(os.path.basename(out))
    return nom, faits


def volume(nom):
    """Volume de l'événement, pour que le nouveau son s'entende dans le jeu au niveau voulu : celui de l'ancien, ou celui de sa recette (coup)."""
    r, ev = RECETTES[nom], anciens()[nom]
    neuf = np.mean([D.punch(D.read(chemin("ue_pro_{}_{}.ogg".format(nom, i + 1)))) for i in range(r["prises"])])
    vise = r["coup"] if isinstance(r["coup"], (int, float)) else ev.get("volume_db", 0) + repere(ev)[0] + r["niveau"]
    return nom, round(float(vise - neuf), 1)


def table():
    ev, out = anciens(), {}
    for nom in sorted(RECETTES):
        files = ["ue_pro_{}_{}.ogg".format(nom, i + 1) for i in range(RECETTES[nom]["prises"])]
        if all(chemin(f) for f in files):
            out[nom] = {**ev[nom], "files": files}
    with ProcessPoolExecutor() as pool:
        for nom, v in pool.map(volume, out, chunksize=8):
            out[nom]["volume_db"] = v
    doc = ("Refonte des bruitages. Écrit par unreal/tools/sfx_aaa/construire.py, ne pas modifier à la main : mêmes événements que audio.json et "
           "audio_cues.json (bus, priorité, délais inchangés), seuls les fichiers et leur volume changent. Lu après audio_cues.json ; vider « events » rend les anciens sons.")
    with open(TABLE, "w", encoding="utf-8") as h:
        json.dump({"_doc": doc, "audio_overlay": {"events": out}}, h, indent=1, ensure_ascii=False)
        h.write("\n")
    return len(out), sum(len(e["files"]) for e in out.values())


def main():
    mots = [a for a in sys.argv[1:] if not a.startswith("--")]
    if "--table" not in sys.argv:
        noms = [k for k in RECETTES if not mots or any(m in k for m in mots)]
        absents = [k for k in noms if k not in anciens()]
        assert not absents, absents
        with ProcessPoolExecutor() as pool:
            for nom, faits in pool.map(fabrique, noms):
                print("{:36} {}".format(nom, len(faits)))
    print("table : {} événements, {} fichiers".format(*table()))


if __name__ == "__main__":
    main()
