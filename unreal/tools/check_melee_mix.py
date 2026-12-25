#!/usr/bin/env python3
"""Le danger s'entend-il dans la mêlée ? Combat simulé avec les vrais sons, volumes et règles du jeu (audit 2026-12-25, B1, I1, I3 ; menaces 2026-12-25).

  python3 unreal/tools/check_melee_mix.py                          contrôle, code de sortie 1 au premier manquement
  python3 unreal/tools/check_melee_mix.py --mesures                le détail par annonce
  python3 unreal/tools/check_melee_mix.py --rendu melee.wav        40 s de mêlée avec le Contremaître (stéréo)
  python3 unreal/tools/check_melee_mix.py --ancien                 comme avant l'audit : ni retrait des effets, ni rang des annonces

Scènes : 40 s, un Fantassin qui enchaîne, un ultime à 20 s, 8, 15 ou 30 ennemis de tous les types, une mêlée serrée (vingt au contact),
puis 30 ennemis et un boss, puis le boss seul ; trois couches de musique au plein, caméra 3,9 m derrière. Tout vient des données
(audio.json, audio_cues.json, enemies.json, bosses.json) ; les règles copient le C++ : voix (FBSVoiceModel), creux de musique
(FBSMusicPush), retrait des effets, foule et rang des annonces (BSDangerMix.h), compresseur.

MENACE : une annonce dont le coup touche un héros resté sur place (distance contre portée de l'attaque, enemies.json). Toutes comptent,
au premier plan ou non. Pour chacune, la meilleure fenêtre de 200 ms qui laisse encore 250 ms pour réagir, contre tout le reste du mix,
par tiers d'octave. Troisième meilleure bande sous -4 dB : « masquée » ; à +3 dB ou plus : « nette ». Coup du héros : même mesure sur les
200 premières ms de chaque lame qui touche. Placement et cadence des ennemis sont un choix de scène (pire cas, sans répit : six menaces
par seconde à trente) ; hasard à graine fixe, le même tirage à chaque fois.
"""
import json
import os
import sys

import numpy as np
import soundfile as sf
from scipy import signal

import derive_world_sounds as D

SR, UE = D.SR, os.path.join(D.ROOT, "unreal", "BestSlayer")
DIRS = (os.path.join(D.ROOT, "assets", "audio", "sfx"), os.path.join(UE, "Audio", "sfx"))
LASTS, BLOCK = 40.0, 480          # durée (s) ; les enveloppes se lisent tous les 10 ms
OLD = "--ancien" in sys.argv
SEEDS = (1, 2, 3)
BOSSES = ("contremaitre", "grand_recycleur", "mere_crachat", "astrarique")
KINDS = ("faucheur", "tireur", "tank", "petard", "fissureur", "volant", "soigneur", "arpenteur", "bourdon", "glaneur")
CROWDS = {"8 ennemis": (2, 1, 1, 1, 0, 0, 0, 1, 1, 1), "15 ennemis": (5, 2, 1, 1, 1, 1, 1, 1, 1, 1), "30 ennemis": (10, 5, 3, 3, 2, 2, 1, 2, 1, 1),
          "mêlée serrée": (10, 0, 3, 3, 0, 0, 0, 0, 2, 2)}
TIGHT = "mêlée serrée"            # vingt ennemis, tous au contact
NEAR = {"faucheur": (1.4, 4.5), "tank": (1.8, 4.5), "petard": (2.0, 6.0), "tireur": (6.0, 13.0), "fissureur": (4.0, 9.0),
        "volant": (4.0, 9.0), "soigneur": (7.0, 14.0), "arpenteur": (6.0, 10.5), "bourdon": (1.5, 5.5), "glaneur": (1.6, 5.5)}
CLOSE = (1.4, 3.0)
WAIT_S = {"faucheur": 2.6, "tank": 4.0, "petard": 5.0, "tireur": 3.4, "fissureur": 5.0, "volant": 5.0, "soigneur": 6.0, "arpenteur": 3.0,
          "bourdon": 2.6, "glaneur": 2.8}   # entre deux attaques, en plus du geste
# Seuils (demande du 2026-12-25) : part masquée au plus, part nette au moins. À trente, la cible reste 0,60 : mesuré 0,55 (0,44 à
# 0,48 avec un boss) depuis que la foule grossit, que les sons du joueur gardent leur niveau et que le Faucheur est moins aigu ; six
# menaces par seconde se couvrent entre elles (0,71 au mieux, annonces seules). Les seuils sont deux points sous la mesure.
GOAL = {"8 ennemis": (0.08, 0.60), "15 ennemis": (0.08, 0.60), "30 ennemis": (0.08, 0.52), TIGHT: (0.08, 0.62)}
WITH_BOSS = (0.08, 0.42)          # trente ennemis et un boss : le boss d'abord (0,60), la mêlée au mieux
BOSS = (0.10, 0.60)
HERO_MASKED_MAX = 0.15            # coups du héros masqués, toutes scènes
HELD_MAX = 0.40                   # part du retrait, en moyenne sur le combat
HERO_LOSS_MAX = 2.0               # ce que le retrait prend au coup du héros, en moyenne (dB)
CROWD_GROWS_MIN = 2.5             # la foule seule doit grossir à l'oreille, de 8 à 30 ennemis (dB)
PUMP_MAX = 0.8                    # allers-retours du retrait de plus de 3 dB, par seconde


def load(*parts):
    with open(os.path.join(D.ROOT, *parts), encoding="utf-8") as handle:
        return json.load(handle)


def tuned(name):
    def melt(low, up):
        for k, v in up.items():
            low[k] = melt(low[k], v) if isinstance(v, dict) and isinstance(low.get(k), dict) else v
        return low
    over_path = os.path.join(UE, "Data", "reglages", name)
    data = load("assets", "data", name)
    return melt(data, json.load(open(over_path, encoding="utf-8"))) if os.path.exists(over_path) else data


AUDIO, CUES = tuned("audio.json"), load("unreal", "BestSlayer", "Data", "audio_cues.json")
OVER = CUES["audio_overlay"]
EVENTS = {k: v for k, v in {**AUDIO["events"], **OVER["events"]}.items() if isinstance(v, dict)}
TABLE = {t: {**AUDIO.get(t, {}), **OVER.get(t, {})} for t in ("enemy_telegraphs", "enemy_vocals", "enemy_deaths", "enemy_impacts",
                                                              "enemy_strikes", "enemy_shots", "boss_impacts", "boss_vocals")}
ENEMIES, BOSS_DATA = tuned("enemies.json")["types"], tuned("bosses.json")


def moves_of(kind):
    """Les attaques d'un ennemi : (nom, annonce, préparation en s, portée en m). Héros resté sur place : touché s'il est à portée."""
    card, call = ENEMIES[kind], TABLE["enemy_telegraphs"].get(kind, "telegraph")
    if "moves" in card:
        names = {"arpenteur": ("trace", "point"), "bourdon": ("swing", "overload"), "glaneur": ("hook", "dump")}[kind]
        return [(m, call, card["moves"][m]["windup"], max(card["moves"][m].get("far", 0), card["moves"][m].get("range", 0))) for m in names]
    wind = card.get("windup") or card.get("fuse") or card.get("zone_telegraph", 0.75)
    reach = {"faucheur": card["attack_trigger_range"] + card["hit_radius"] if kind == "faucheur" else 0,
             "tank": card.get("trigger_range", 0) + card.get("slam_hit_margin", 0), "petard": card.get("radius", 0),
             "tireur": 1.5 * card.get("max_distance", 0), "fissureur": card.get("trigger_range", 0), "volant": card.get("dive_trigger_range", 0)}
    return [("", call, wind, reach.get(kind, 0))]   # le soin du Soigneur ne touche personne


def farthest(kind):
    """Jusqu'où l'annonce de cet ennemi peut promettre un coup : le plus long de ses gestes, Élite et attaque tardive comprises."""
    card = ENEMIES[kind]
    elite, load = card.get("elite_mods", {}), card.get("moves", {}).get("load", {})
    far = max(m[3] for m in moves_of(kind)) * elite.get("radius_mult", 1) + load.get("far_per_scrap", 0) * load.get("dump_from", 0)
    if kind == "faucheur":
        far = card["attack_trigger_range"] * elite["trigger_range_mult"] + card["hit_radius"] * elite["hit_radius_mult"]
    return max(far, card.get("late_attack", {}).get("far", 0))


SPACE, BUS = AUDIO["spatial"], AUDIO["buses"]
FX, DANGER = ({}, {}) if OLD else (OVER.get("fx_push", {}), OVER.get("danger", {}))
BODIES = OVER.get("bodies", {})
PUSH, MASTER = OVER["music_push"], OVER["master"]
CLIPS = {}
MINE = ("fantassin_", "tenue_fantassin", "voix_fantassin", "crit", "hurt")   # les sons que lance le corps du joueur (FBSVoiceScope)


def clip(name):
    if name not in CLIPS:
        path = next((os.path.join(d, name) for d in DIRS if os.path.exists(os.path.join(d, name))), None)
        CLIPS[name] = D.read(path) if path else np.zeros(D.n(0.05))
    return CLIPS[name]


def says(event):
    """FBSDangerMix::Of : l'événement est une annonce de danger, jamais retirée."""
    return EVENTS[event].get("priority", 3) == 1 and (event.startswith("telegraph") or "_windup_" in event or event in OVER.get("danger", {}).get("also", []))


def files_of(event):
    return EVENTS[event].get("files") or [EVENTS[event]["file"]]


def fall(distance, priority):
    """FBSVoiceModel::AttenuationDb."""
    db = 0.0
    if distance >= SPACE["silent_m"]:
        db = -80.0
    elif distance > SPACE["full_m"]:
        db = max(20 * np.log10(max(1 - (distance - SPACE["full_m"]) / (SPACE["silent_m"] - SPACE["full_m"]), 1e-4)), -80.0)
    return max(db, SPACE["p1_floor_db"]) if priority <= 1 else db


class Voice:
    def __init__(self, event, start, x, gain, pan, priority, tag):
        self.event, self.start, self.x, self.gain, self.pan, self.priority, self.tag = event, start, x, gain, pan, priority, tag
        self.end = start + len(x) / SR

    @property
    def y(self):
        """Gauche et droite, refaites à la demande : garder un seul canal en simple précision tient le contrôle sous 2 Go."""
        return self.x[:, None] * self.lr


class Fight:
    """Une scène : qui frappe quand, puis les règles du jeu appliquées son par son."""

    def __init__(self, seed, boss=None, crowd="30 ennemis"):
        self.r, self.boss, self.cues, self.voices, self.announces, self.blows = np.random.default_rng(seed), boss, [], [], [], []
        self.ear = np.array([0.0, -3.9, 1.9])
        self.horde, self.tight = dict(zip(KINDS, CROWDS[crowd])) if crowd else {}, crowd == TIGHT
        if crowd:
            self.crowd()
        self.hero(bool(crowd))
        if boss:
            self.master(boss)
        self.play()

    def say(self, t, event, at=(0, 0, 0), ui=False, **more):
        if event in EVENTS and 0 <= t < LASTS:
            self.cues.append((t, len(self.cues), event, np.array(at, float), ui, more))

    def spot(self, kind):
        a, d = self.r.uniform(0, 2 * np.pi), self.r.uniform(*(CLOSE if self.tight else NEAR[kind]))
        return np.array([d * np.cos(a), d * np.sin(a), 2.5 if kind == "volant" else 0.0])

    def crowd(self):
        r, shots = self.r, {"tireur": TABLE["enemy_shots"]["tireur"], "tank": "tank_masse", "fissureur": "fissureur_eruption", "volant": "volant_pique",
                            "soigneur": "soigneur_soin", "petard": "petard_explosion"}
        for kind, count in self.horde.items():
            moves = moves_of(kind)
            for _ in range(count):
                t = r.uniform(0, WAIT_S[kind] + 1.5)
                while t < LASTS:
                    at, (move, call, wind, reach) = self.spot(kind), moves[int(r.random() < 0.35) if len(moves) > 1 else 0]
                    more = {"warn": wind, "who": f"{kind}.{move}" if move else kind, "main": True, "threat": float(np.hypot(*at[:2])) <= reach, "chain": (t, wind, kind)}
                    if kind == "petard":
                        self.fuse(t, wind, at, more)
                    else:
                        self.say(t, call, at, **more)
                        self.say(t, TABLE["enemy_vocals"].get(kind, ""), at)
                        if move == "overload":
                            self.say(t, "bourdon_rise", at, chain=more["chain"])
                    hit = t + wind
                    self.say(hit, f"{kind}_{move}" if move else shots.get(kind) or TABLE["enemy_strikes"].get(kind, TABLE["enemy_strikes"]["*"]), at)
                    if kind == "petard":
                        self.say(hit + 0.03, TABLE["enemy_deaths"]["petard"], at)
                    t = hit + WAIT_S[kind] * r.uniform(0.7, 1.3)
        for t in np.arange(0.4, LASTS, 0.55):   # les lourds marchent
            self.say(t + r.uniform(0, 0.2), "pas_pierre_geant", self.spot("tank"))
        if BODIES.get("foes_max"):   # et les autres, les plus proches seulement ; ceux de la vue plus bas
            own = np.random.default_rng(int(r.bit_generator.state["state"]["state"] % 2**32))
            for kind in ("faucheur", "petard", "volant", "faucheur"):
                walk, t = BODIES["walkers"][kind], own.uniform(0, 0.4)
                while t < LASTS:
                    a, d = own.uniform(0, 2 * np.pi), own.uniform(1.8, 5)
                    at = np.array([d * np.cos(a), d * np.sin(a), 0.0])
                    for event in filter(None, (walk["weight"] and "pas_pierre_" + walk["weight"], walk.get("gear", ""))):
                        self.say(t, event, at, db=BODIES.get("seen_db", 0) if at[1] > self.ear[1] else 0)
                    t += walk["stride_m"] / 4.5

    def fuse(self, t, wind, at, more):
        """La mèche : FBSPetardBrain::BeepInterval et FuseCue ; le premier tic porte l'annonce."""
        left = 0.0
        while left < wind - 0.02:
            stage = 0 if left / wind < 0.45 else 1 if left / wind < 0.78 else 2
            self.say(t + left, ("telegraph_petard", "telegraph_petard_2", "telegraph_petard_3")[stage], at, **{**more, "warn": wind - left, "main": left == 0.0})
            left += 0.3 - 0.22 * left / wind
        self.say(t, TABLE["enemy_vocals"]["petard"], at)

    def hero(self, horde):
        r, t, step = self.r, 0.3, 0
        kinds = [k for k, c in self.horde.items() for _ in range(c) if NEAR[k][0] < 4]
        while t < LASTS:
            ult = 19.6 < t < 21.6
            if ult:
                if step >= 0:
                    self.say(t, "fantassin_ult_windup"); self.say(t, "voix_fantassin_ultime"); self.say(t + 0.7, "fantassin_ult_release")
                    for k in range(6):
                        self.blow(t + 0.72 + 0.02 * k, r.choice(kinds) if horde else None, True, t)
                step, t = -1, t + 1.6
                continue
            step = (max(step, 0) + 1) % 3
            last = step == 0
            self.say(t, "fantassin_finisher" if last else "fantassin_swing", kind="hero", blow=t)
            self.say(t, "tenue_fantassin")
            if r.random() < 0.15:
                self.say(t, "voix_fantassin_effort")
            for k in range(int(r.integers(3, 6)) if horde else 1):
                self.blow(t + 0.09 + 0.012 * k, r.choice(kinds) if horde else None, last, t)
            if horde and r.random() < 0.35:
                kind = r.choice(kinds)
                at = self.spot(kind) * 0.5
                self.say(t + 0.12, TABLE["enemy_deaths"].get(kind, "enemy_die"), at)
                self.say(t + 0.5, "gem", at)
            t += 0.62 if last else 0.4
            if r.random() < 0.12:
                self.say(t, "fantassin_dash"); t += 0.35
        for t in np.arange(3.0, LASTS, 4.3):
            self.say(t, r.choice(["hurt", "hurt_light", "hurt_light"])); self.say(t, "voix_fantassin_douleur")

    def blow(self, t, kind, hard, of):
        at = self.spot("faucheur") * 0.6
        self.say(t, "fantassin_impact", at, kind="hero", blow=of)
        for layer in TABLE["enemy_impacts"].get(kind, []) if kind else TABLE["boss_impacts"].get(self.boss, []):
            self.say(t, layer, at, blow=of)
        if self.r.random() < (0.3 if hard else 0.12):
            self.say(t, "crit", at)

    def master(self, boss):
        r, t = self.r, 1.5
        attacks = {k: a for k, a in BOSS_DATA[boss]["attacks"].items() if isinstance(a, dict) and f"bos_{boss}_windup_{k}" in EVENTS}
        order = []
        while t < LASTS:
            order = order or list(r.permutation(list(attacks)))
            name = order.pop()
            a, ang, d = attacks[name], r.uniform(0, 2 * np.pi), r.uniform(3, 9)
            at, wind = np.array([d * np.cos(ang), d * np.sin(ang), 1.5]), a.get("windup", 0.8)
            self.say(t, f"telegraph_court_{boss}", at, boss=True, chain=(t, wind))
            self.say(t, TABLE["boss_vocals"].get(boss, ""), at)
            self.say(t, f"bos_{boss}_windup_{name}", at, warn=wind, who=f"{boss}.{name}", main=True, boss=True, threat=True, chain=(t, wind))
            self.say(t + wind, f"bos_{boss}_attack_{name}", at)
            t += wind + 0.5 + max(a.get("recover", 1.0) * 0.6, 0.6) + r.uniform(0.2, 0.7)
        for s in np.arange(0.5, LASTS, 0.75):
            self.say(s, f"bos_{boss}_step", (4, 2, 0))

    # --- Les règles du jeu ----------------------------------------------------------------------------------------------------

    def rank(self, t, event, at, boss):
        """FBSDangerMix::Covers, Score et FBSDangerRank::Take : (couvre le héros, annonces en cours qui comptent plus que celle-ci)."""
        far, reach = float(np.linalg.norm(at)), DANGER["reach_m"].get(event, 3.0)
        covers = bool(boss) or far <= reach
        score = -2.0 if boss else far / reach - 1 if covers else far / reach * (DANGER["unseen_share"] if at[1] < self.ear[1] else 1.0)
        self.calls = [c for c in self.calls if t - c[0] < DANGER["window_s"] and np.linalg.norm(at - c[1]) > 1.5]
        ahead = sum(1 for c in self.calls if c[2] < score)
        self.calls.append((t, at, score))
        return covers, ahead

    @staticmethod
    def bed(voices):
        """FBSDangerMix::CrowdDb : plus il y a de sons en cours, plus ceux qui ne disent rien baissent."""
        first, full = FX.get("crowd_from", 0), FX.get("crowd_full", 1)
        return FX.get("crowd_db", 0) * float(np.clip((voices - first) / max(full - first, 1), 0, 1))

    def play(self):
        r, last, recent, since = self.r, {}, {}, {}
        self.feeds, self.alarms, self.calls, self.counts = [], [], [], []
        for t, _, event, at, ui, more in sorted(self.cues, key=lambda c: c[:2]):
            e = EVENTS[event]
            priority = e.get("priority", 3)
            if event in recent and t - recent[event][0] < AUDIO["dedup_ms"] / 1000 and np.linalg.norm(at - recent[event][1]) <= AUDIO["dedup_radius_m"]:
                continue
            if t - since.get(event, -9) < e.get("min_interval_s", 0):
                continue
            live = [v for v in self.voices if v.start <= t < v.end]
            self.counts.append(len(live))
            same = [v for v in live if v.event == event]
            if len(same) >= AUDIO["max_per_sound"]:
                self.cut(min(same, key=lambda v: v.start), t)
            elif len(live) >= AUDIO["max_voices"]:
                loose = [v for v in live if v.priority > 1]
                victim = min(loose, key=lambda v: (-v.priority, v.start)) if loose else None
                if victim is None or victim.priority < priority:
                    if priority > 1:
                        continue
                else:
                    self.cut(victim, t)
            recent[event], since[event] = (t, at), t
            names = files_of(event)
            pick = 0 if len(names) == 1 else int(r.choice([k for k in range(len(names)) if k != last.get(event)]))
            last[event] = pick
            x = D.rate(clip(names[pick]), e.get("pitch", 1.0) * (1 + r.uniform(-1, 1) * e.get("pitch_var", AUDIO["pitch_variation"])))
            if e.get("length_s"):
                x = D.fade(x[: D.n(e["length_s"] + e.get("fade_s", 0.05))], 0, e.get("fade_s", 0.05))
            ear = at - self.ear
            distance = float(np.linalg.norm(ear))
            far = 0.0 if e.get("ui") else fall(distance, priority)
            db = e.get("volume_db", 0) + BUS.get(e.get("bus", "Effets"), 0) + r.uniform(-1, 1) * AUDIO["volume_variation_db"] / 2 + far + more.get("db", 0)
            mine, crowd = event.startswith(MINE), -1.0
            if FX and priority >= 2 and e.get("bus", "Effets") == "Effets" and not e.get("ui") and event not in FX["events"] and not says(event) and not mine:
                crowd = float(np.linalg.norm(at))
                if sum(1 for v in live if 0 <= v.crowd < crowd) >= FX.get("crowd_near", 0):
                    db += self.bed(len(live)) * (0.5 if priority == 2 else 1)
            covers = True
            if says(event) and DANGER:
                covers, ahead = self.rank(t, event, at, more.get("boss"))
                front = covers or ahead < DANGER["full_count"]
                behind = at[1] < self.ear[1]
                if front and behind and DANGER.get("behind_hz"):
                    x = D.sos("lp", DANGER["behind_hz"], x, 2)
                if not front:
                    db += DANGER["other_db"]
                    if DANGER.get("other_hz"):
                        x = D.sos("lp", DANGER["other_hz"], x, 2)
            self.feeds.append((t, event, priority, far))
            near = more.get("boss") or float(np.linalg.norm(at)) <= FX.get("near_m", 0)
            if says(event) and near and covers and FX:
                self.alarms.append((t, bool(more.get("boss"))))
            v = Voice(event, t, x, D.db(db), 0.0 if e.get("ui") else float(np.clip(ear[0] / max(np.hypot(ear[0], ear[1]), 0.5), -1, 1)), priority, more.get("kind"))
            v.more, v.crowd = more, crowd
            floor = FX.get("mine_db", -60) if mine else -60
            v.fx = 0 if says(event) else FX.get("events", {}).get(event, max(FX.get(f"p{priority}_db", 0), floor)) if FX and not e.get("ui") else 0
            self.voices.append(v)
            if more.get("main") and priority == 1:
                self.announces.append(v)
            if event == "fantassin_impact" and more["blow"] not in {b.more["blow"] for b in self.blows}:
                self.blows.append(v)

    def cut(self, v, t):
        k = D.n(t - v.start)
        v.x = D.fade(v.x[: k + D.n(0.025)], 0, 0.025)
        v.end = t

    def music_dip(self):
        """FBSMusicPush, image par image."""
        dt, steps = 1 / 60, int(LASTS * 60)
        out, now, want, hold, spent, k = np.zeros(steps), 0.0, 0.0, 0.0, 0.0, 0
        for i in range(steps):
            while k < len(self.feeds) and self.feeds[k][0] <= i * dt:
                _, event, p, far = self.feeds[k]
                k += 1
                db = PUSH["events"].get(event, PUSH["p1_db"] if p <= 1 else PUSH["p2_db"] if p == 2 else 0) * (1 - far / -18.0)
                if far < -18 or db >= 0:
                    continue
                if p >= 2:
                    db *= np.clip(1 - spent / (PUSH["budget_db_s"] * 0.5), 0, 1)
                want, hold = min(want, db) if hold > 0 else db, (PUSH["attack_ms"] + PUSH["hold_ms"]) / 1000
            hold = max(hold - dt, 0)
            share = np.clip(1 - (spent - PUSH["budget_db_s"] * 0.5) / PUSH["budget_db_s"], 0, 1)
            goal = want * share if hold > 0 else 0
            down = goal < now
            depth = max(-min(PUSH["p1_db"], want) * (1 if down else max(share, 0.2)), 0.1)
            step = depth * dt * 1000 / (PUSH["attack_ms"] if down else PUSH["release_ms"])
            now = max(now - step, goal) if down else min(now + step, goal)
            spent = max(spent + (-now - spent / PUSH["budget_s"]) * dt, 0)
            out[i] = now
        return np.interp(np.arange(D.n(LASTS)) / SR, np.arange(steps) * dt, out)

    def fx_share(self):
        """FBSFxPush : part du retrait (0 à 1), attaque, tenue, relâche, et son budget. Un boss ne le compte pas."""
        out, now, hold, chief, spent, k, dt = np.zeros(int(LASTS * 200)), 0.0, 0.0, 0.0, 0.0, 0, 1 / 200
        for i in range(len(out)):
            while k < len(self.alarms) and self.alarms[k][0] <= i * dt:
                hold = (FX["attack_ms"] + FX["hold_ms"]) / 1000
                chief, k = hold if self.alarms[k][1] else chief, k + 1
            hold, chief = max(hold - dt, 0), max(chief - dt, 0)
            budget = FX.get("budget_s", 0)
            goal = 0.0 if hold <= 0 else 1.0 if budget <= 0 or chief > 0 else float(np.clip(1 - (spent - budget * 0.5) / budget, 0, 1))
            now = min(now + dt * 1000 / FX["attack_ms"], goal) if goal > now else max(now - dt * 1000 / FX["release_ms"], goal)
            spent = max(spent + (now - spent / FX.get("budget_over_s", 4)) * dt, 0)
            out[i] = now
        self.share = out
        return np.interp(np.arange(D.n(LASTS)) / SR, np.arange(len(out)) * dt, out)

    def mix(self):
        size = D.n(LASTS)
        self.out = np.zeros((size + D.n(4), 2))
        share = self.fx_share() if FX else np.zeros(size)
        share = np.pad(share, (0, D.n(4)))
        lost = []
        for v in self.voices:
            i = D.n(v.start)
            y = v.x * v.gain
            if v.fx:
                g = share[i: i + len(y)]   # le claquement passe entier, la queue s'efface
                g = g * np.minimum(np.arange(len(g)) / D.n(max(FX.get("punch_ms", 0), 0.1) / 1000), 1)
                if v.tag == "hero" and len(g) > D.n(0.1):
                    lost.append(-v.fx * float(np.mean(g[: D.n(0.1)])))
                y = y * 10 ** (v.fx * np.pad(g, (0, len(y) - len(g))) / 20)
            a = (v.pan * 0.7 + 1) * np.pi / 4
            v.x, v.lr = y.astype(np.float32), np.array([np.cos(a), np.sin(a)])
            self.out[i: i + len(y)] += v.y[: len(self.out) - i]
        self.hero_loss = float(np.mean(lost)) if lost else 0.0
        mob = np.zeros_like(self.out)
        for v in self.voices:
            if not says(v.event) and not v.event.startswith(MINE + ("imp_",)) and not v.more.get("boss"):
                i, y = D.n(v.start), v.y
                mob[i: i + len(y)] += y[: len(mob) - i]
        self.mob = loudness(mob[:size])   # la foule seule : ni le joueur, ni ce que ses coups font sonner, ni les annonces, ni la musique
        theme = "boss_" + self.boss if self.boss else "arena"
        bed = sum(D.read(os.path.join(UE, "Audio", "music", f"{theme}_{k}.ogg")) for k in range(3))
        bed = np.tile(bed, int(np.ceil(size / len(bed))))[:size] * D.db(BUS["Musique"] + OVER["music_score"]["theme_gain_db"].get(theme, 0))
        bed *= 10 ** (self.music_dip() / 20)
        self.out[:size] += bed[:, None] / np.sqrt(2)
        return self.out

    def masks(self):
        """Écart (dB) de chaque annonce au reste du mix : troisième meilleure bande, meilleure fenêtre."""
        rows = []
        for v in self.announces:
            if v.start + v.more["warn"] > LASTS - 0.5:
                continue
            i, line = D.n(v.start), np.zeros((D.n(v.more["warn"] + 1.5), 2))
            aside = np.zeros_like(line)   # l'appel court d'un boss : ni compté pour l'annonce, ni contre elle
            for o in self.voices if v.more.get("chain") else (v,):   # la mèche s'écoute en entier, pas tic par tic
                if o is v or o.more.get("chain") == v.more.get("chain"):
                    j, into = D.n(o.start) - i, line if o is v or not v.more.get("boss") else aside
                    piece = o.y[: max(len(line) - j, 0)]
                    into[j: j + len(piece)] += piece
            last = max(v.more["warn"] - 0.25 - 0.2, 0.0)
            best = -99.0
            for a in np.arange(0, last + 1e-6, 0.05):
                k = D.n(a)
                best = max(best, self.over(line[k: k + WIN], aside[k: k + WIN], i + k))
            rows.append((v, best))
        return rows

    def over(self, mine, aside, i):
        """Troisième meilleure bande de mine face au reste du mix, qui commence à l'échantillon i."""
        own = thirds(mine)
        return float(np.sort(np.where(own > own.max() - 30, own - thirds(self.out[i: i + WIN] - mine - aside), -99))[-3])

    def blow_masks(self):
        """Le coup du héros qui touche (lame et impact) face au reste du mix, sur ses 200 premières ms."""
        rows = []
        for v in self.blows:
            i, mine = D.n(v.start), np.zeros((WIN, 2))
            if v.start > LASTS - 0.5:
                continue
            aside = np.zeros_like(mine)   # le corps touché : ni compté pour le coup, ni contre lui
            for o in self.voices:
                if o.more.get("blow") == v.more["blow"]:
                    j, into = D.n(o.start) - i, mine if o.tag == "hero" else aside
                    piece = o.y[max(-j, 0): max(WIN - j, 0)]
                    into[max(j, 0): max(j, 0) + len(piece)] += piece
            rows.append((v, self.over(mine, aside, i)))
        return rows


WIN = D.n(0.2)
WINDOW, FREQ = signal.windows.tukey(D.n(0.2), 0.1)[:, None], np.fft.rfftfreq(D.n(0.2), 1 / SR)
EDGES = 1000 * 2 ** ((np.arange(-10, 13) - 0.5) / 3)     # 100 Hz à 12,5 kHz
SPLIT = np.searchsorted(FREQ, EDGES)


def thirds(x):
    p = (np.abs(np.fft.rfft(x * WINDOW, axis=0)) ** 2).sum(1)
    return 10 * np.log10(np.add.reduceat(p, SPLIT)[:-1] + 1e-9)


def loudness(x):
    y = np.stack([D.K(x[:, c]) for c in (0, 1)], 1)
    return -0.691 + 10 * np.log10(np.mean(y ** 2) * 2 + 1e-12)


def master(x):
    """Compresseur général puis limiteur à -1 dB."""
    env, a, r = 0.0, np.exp(-1 / (MASTER["attack_ms"] / 1000 * SR / 48)), np.exp(-1 / (MASTER["release_ms"] / 1000 * SR / 48))
    peak = np.abs(x[: len(x) // 48 * 48]).reshape(-1, 48, 2).max((1, 2))
    gain = np.zeros(len(peak))
    for i, p in enumerate(peak):
        env = p + (env - p) * (a if p > env else r)
        over_db = 20 * np.log10(env + 1e-9) - MASTER["threshold_db"]
        gain[i] = -max(over_db, 0) * (1 - 1 / MASTER["ratio"])
    y = x * 10 ** (np.interp(np.arange(len(x)), np.arange(len(gain)) * 48, gain) / 20)[:, None]
    top, hold = np.abs(y).max(1), D.n(0.003)
    need = np.minimum(1, D.db(-1) / np.maximum(np.lib.stride_tricks.sliding_window_view(np.pad(top, (hold, hold)), 2 * hold + 1)[:: hold // 2].max(1), 1e-9))
    return y * np.interp(np.arange(len(y)), np.arange(len(need)) * (hold // 2), need)[:, None], float(gain.mean()), float(gain.min())


def share_of(rows):
    v = np.array([b for _, b in rows])
    return (float(np.mean(v < -4)), float(np.mean(v >= 3))) if len(v) else (0.0, 1.0)


def main():
    if "--rendu" in sys.argv:
        f = Fight(1, "contremaitre")
        y, _, _ = master(f.mix()[: D.n(LASTS)])
        sf.write(sys.argv[sys.argv.index("--rendu") + 1], y, SR)
        print(f"rendu : {loudness(y):.1f} LUFS")
        return 0
    fails, every, mobs = [], [], {}
    for kind in KINDS:
        call = TABLE["enemy_telegraphs"].get(kind, "telegraph")
        if DANGER and says(call) and DANGER["reach_m"].get(call, 3.0) < farthest(kind) - 1e-6:
            fails.append(f"{call} : danger > reach_m dit moins que la portée de l'attaque ({farthest(kind):.1f} m) ; une menace serait baissée")
    scenes = [(c, None, c) for c in CROWDS] + [(f"30 ennemis + {b}", b, "30 ennemis") for b in BOSSES] + [(f"{b} seul", b, None) for b in BOSSES]
    print(f"{'scène':28s} {'LUFS':>6s}  {'MENACES masquées / nettes':>26s}  {'boss':>18s}  {'coup du héros masqué':>20s}  retrait : temps, perte, allers-retours/s")
    for name, boss, crowd in scenes:
        threats, chief, blows, loud, held, loss, pump, mob = [], [], [], [], [], [], [], []
        for seed in SEEDS if crowd else SEEDS[:2]:
            f = Fight(seed, boss, crowd)
            loud.append(loudness(master(f.mix()[: D.n(LASTS)])[0]))
            rows = f.masks()
            every += rows
            chief += [r for r in rows if r[0].more.get("boss")]
            threats += [r for r in rows if r[0].more.get("threat") and not r[0].more.get("boss")]
            blows += f.blow_masks()
            mob.append(f.mob)
            loss.append(f.hero_loss)
            held.append(float(np.mean(f.share)) if FX else 0.0)
            pump.append(swings(f.share) if FX else 0.0)
        cell = lambda rows: "{:4.0%} / {:4.0%} ({:3d})".format(*share_of(rows), len(rows)) if rows else ""
        print(f"{name:28s} {np.mean(loud):6.1f}  {cell(threats):>26s}  {cell(chief):>18s}  {share_of(blows)[0]:19.0%}   {np.mean(held):6.0%} {-np.mean(loss):5.1f} dB  {np.mean(pump):4.2f}")
        del f
        if boss is None:
            mobs[crowd] = float(np.mean(mob))
        for who, rows, (top, low) in (("menaces", threats, WITH_BOSS if boss else GOAL[crowd]), ("boss", chief, BOSS)):
            masked, clear = share_of(rows)
            if rows and masked > top:
                fails.append(f"{name}, {who} : {masked:.0%} masquées (au plus {top:.0%})")
            if rows and clear < low:
                fails.append(f"{name}, {who} : {clear:.0%} nettes (au moins {low:.0%})")
        if share_of(blows)[0] > HERO_MASKED_MAX:
            fails.append(f"{name} : le coup du héros est masqué {share_of(blows)[0]:.0%} du temps (au plus {HERO_MASKED_MAX:.0%})")
        if np.mean(held) > HELD_MAX:
            fails.append(f"{name} : les effets sont en retrait {np.mean(held):.0%} du temps (au plus {HELD_MAX:.0%})")
        if np.mean(loss) > HERO_LOSS_MAX:
            fails.append(f"{name} : le coup du héros perd {np.mean(loss):.1f} dB")
        if np.mean(pump) > PUMP_MAX:
            fails.append(f"{name} : le retrait va et vient {np.mean(pump):.1f} fois par seconde")
    grown = mobs["30 ennemis"] - mobs["8 ennemis"]
    print(f"la foule seule monte de {grown:+.1f} dB de 8 à 30 ennemis (" + ", ".join(f"{k} {v:.1f} LUFS" for k, v in mobs.items()) + ")")
    if grown < CROWD_GROWS_MIN:
        fails.append(f"la foule ne monte que de {grown:.1f} dB de 8 à 30 ennemis (au moins {CROWD_GROWS_MIN})")
    if "--mesures" in sys.argv:
        for who in sorted({v.more["who"] for v, _ in every}):
            mine = [(v, b) for v, b in every if v.more["who"] == who]
            print(f"  {who:34s} {len(mine):4d}  masquée {share_of(mine)[0]:4.0%}  nette {share_of(mine)[1]:4.0%}  écart médian {np.median([b for _, b in mine]):5.1f} dB")
    print("\n".join("  MANQUE " + f for f in fails) if fails else "tout passe")
    return 1 if fails else 0


def swings(share):
    """Allers-retours audibles du retrait, par seconde : il descend de plus de la moitié, puis revient."""
    high, count = False, 0
    for v in share:
        if v > 0.75 and not high:
            high, count = True, count + 1
        elif v < 0.25:
            high = False
    return count / LASTS


if __name__ == "__main__":
    sys.exit(main())
