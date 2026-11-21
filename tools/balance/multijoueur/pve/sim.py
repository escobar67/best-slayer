"""Simulation d'équilibrage Best Slayer (solo et coop), lecture seule des JSON de assets/data/.

Reproduit les formules du code :
- StatBlock (src/gameplay/stats/stat_block.gd) : (base + Σflat) × max(0, 1 + Σadd) × Πmult, bornes ; recharges : base × clamp((1+Σadd)×Πmult, 0,3 ; 2,0)
- Rotation de DPS (tests/balance/boss_ttk_test.gd) généralisée aux 4 héros
- Offres (loot_offer.gd) : rareté pondérée, affinité par famille, carte de kit 30 %, max_stacks
- Transformations (3 objets d'une famille) et Éveil (3 augments de kit différents)
- Vagues (wave_composer.gd) : budget F1/F1b, achat pondéré avec parts max, Élites F3, PV R12/F1b, dégâts F8, M(N)
- Boss (wave_manager.gd + boss_base.gd) : PV des créneaux × (1 + 0,75 (N − 1))
Usage : python3 sim.py
"""
import json, math, random, os, sys
from collections import defaultdict

import os as _os
ROOT = _os.path.join(_os.path.dirname(_os.path.abspath(__file__)), "..", "..", "..", "..", "assets", "data") + _os.sep
def load(p):
    return json.load(open(ROOT + p))

STATS = load("stats.json")
LOOT = load("loot_items.json")
WAVES = load("arena_waves.json")
ENEM = load("enemies.json")
PROG = load("progression.json")
BOSS = load("bosses.json")
FORGE = load("forge.json")
EVENTS = load("events.json")
CUR = load("currencies.json")
HEROES = {h: load("heroes/%s.json" % h) for h in ["fantassin", "breche", "severe", "demain_9"]}

# ------------------------------------------------------------------ StatBlock
class Block:
    def __init__(self):
        self.cat = STATS["stats"]
        self.mods = defaultdict(list)
    def copy(self):
        b = Block(); b.mods = defaultdict(list, {k: list(v) for k, v in self.mods.items()}); return b
    def add(self, stat, layer, v):
        if stat not in self.cat:
            return
        self.mods[stat].append((layer, v))
    def get(self, stat):
        e = self.cat.get(stat)
        if e is None:
            return 0.0
        fl = sum(v for l, v in self.mods[stat] if l == "flat")
        ad = sum(v for l, v in self.mods[stat] if l == "add")
        mu = 1.0
        for l, v in self.mods[stat]:
            if l == "mult":
                mu *= v
        base = float(e.get("base", 0))
        K = OPT["dr"].get(stat)
        if K and ad > 0:
            ad = ad / (1 + ad / K)
        if e.get("kind") == "cooldown":
            if OPT["haste"] and ad < 0:
                return base * min(max(mu / (1 - ad), 0.3), 2.0)
            return base * min(max((1 + ad) * mu, 0.3), 2.0)
        raw = (base + fl) * max(0.0, 1 + ad) * mu
        return min(max(raw, float(e.get("min", -1e9))), float(e.get("max", 1e9)))
    def raw_add(self, stat):
        return sum(v for l, v in self.mods[stat] if l == "add")

MAP = STATS["item_stat_map"]
def apply_stats(block, stats):
    for k, v in stats.items():
        m = MAP.get(k)
        if m:
            block.add(m["stat"], m["layer"], float(v))

# ------------------------------------------------------------------ Héros : stats de base + DPS
def hero_block(hid):
    h = HEROES[hid]
    b = Block()
    s = h["stats"]
    b.add("max_health", "flat", s["max_health"] - 100.0)
    b.add("armor", "flat", s.get("armor", 0.0))
    b.add("crit_chance", "flat", s.get("crit_chance", 0.0))
    return b

def ticks(t, asp):
    return max(1.0, round(t / max(asp, 0.3)))

def specials_count(state):
    return state["specials"]

def rotation(hid, b, state, aoe=False):
    """DPS sur cible unique (aoe=False) ou par cible en vague (aoe=True ne change que les effets de zone ajoutés).
    Renvoie (dps_total, détail)."""
    h = HEROES[hid]
    atk = h["attack"]
    asp = b.get("attack_speed_mult")
    dmg = b.get("damage_mult")
    if hid == "breche":
        bonus_armor = max(0.0, b.get("armor") - h["stats"]["armor"])
        f = max(b.get("armor_power_mult"), 1.0)
        dmg *= 1 + min(bonus_armor * h["passive"]["armor_damage_per_point"] * f, h["passive"]["armor_damage_cap"] * f)
    hits = list(atk["combo_damage"])
    ph = atk.get("phases", [3, 3, 8]); fph = atk.get("finisher_phases", [22, 4, 14])
    sp = {k: min(v, OPT["special_cap"]) for k, v in state["specials"].items()}
    if hid == "severe":
        extra = int(b.get("crescent_count_add"))
        n = 2 + extra
        throws = [hits[i % 2] for i in range(n)]
        fin = hits[2] + 8.0 * extra
        shards = int(b.get("shard_count_add")) * h["attack"]["shard_damage"] * 0.35  # éventail : ~35 % touchent une cible unique
        total = sum(throws) + fin + shards
        time = n * sum(ticks(t, asp) for t in ph) / 60 + sum(ticks(t, asp) for t in fph) / 60
        fin_per_s = 1 / time
    else:
        total = 0.0; time = 0.0
        for i, d in enumerate(hits):
            p = fph if i == len(hits) - 1 else ph
            time += sum(ticks(t, asp) for t in p) / 60
            total += d
        fin_per_s = 1 / time
    hits_per_s = (len(hits) if hid != "severe" else (2 + int(b.get("crescent_count_add")) + 1)) / time
    melee = total / time * dmg
    # effets d'objets liés au combo
    melee += sp.get("finisher_blast", 0) * LOOT["special_params"]["finisher_blast"]["damage"] * fin_per_s * dmg
    oc = LOOT["special_params"]["overcharge_chain"]
    melee += sp.get("overcharge_chain", 0) * oc["damage"] * hits_per_s / oc["hits_needed"] * dmg
    sk = h["skill"]
    sdm = b.get("skill_damage_mult")
    cd = sk["cooldown"] * b.get("skill_cooldown_mult")
    if hid == "fantassin":
        blades = 1 + sp.get("twin_boomerang", 0) * 0.7 + b.get("blade_count_add") * 0.7
        marks = h["passive"]["max_marks"] + b.get("rust_marks_add")
        rip = marks * h["passive"]["rip_damage_per_mark"] * sdm
        recall = sk["return_cut_bonus"] * b.get("recall_cut_mult")
        per_cast = sk["damage"] * sdm * (1 + 0.5 * b.get("blade_return_mult")) * blades + 0.5 * recall + rip
    elif hid == "breche":
        per_cast = sk["damage"] * 2 * sdm
    elif hid == "severe":
        pulses = sk["pulses"] + b.get("braise_pulses_add")
        det = sk["detonation_damage"] * b.get("braise_detonation_mult")
        embers = b.get("ember_count_add") * pulses * sk["ember_damage"] * 0.5  # la moitié des flammèches sur la cible
        per_cast = (pulses * sk["damage"] + det + embers) * sdm
    else:  # demain_9
        per_cast = (sk["damage"] + sk["mark_bonus"] + sk["damage"] * sk["outbound_damage_ratio"] * min(b.get("outbound_mark"), 1)) * sdm
        cd = max(cd * (1 - b.get("return_skill_refund")), 0.3)
    skill = per_cast * dmg / cd
    crit = 1 + min(b.get("crit_chance"), 1.0) * (b.get("crit_damage") - 1)
    return (melee + skill) * crit, {"melee": melee * crit, "skill": skill * crit, "dmg": dmg, "asp": asp, "sdm": sdm, "cd": cd, "crit": crit}

def ehp(hid, b):
    hp = b.get("max_health")
    arm = min(b.get("armor"), 150.0)
    return hp * (1 + arm / 100.0) / max(b.get("damage_taken_mult"), 0.25)

# ------------------------------------------------------------------ Catalogue d'objets et offres
RAR0 = None
RAR = ["commun", "rare", "super_rare", "epique", "legendaire", "unique"]
OPT = {"unique_limit": 99, "unique_add": False, "rift_min": "epique", "finisher_cap": 99, "dr": {}, "haste": False, "special_cap": 99}
RW = {k: LOOT["rarities"][k]["weight"] for k in RAR}
ITEMS = LOOT["items"]
SPECIAL_HEROES = LOOT["special_heroes"]

def items_for(hid):
    out = []
    for it in ITEMS:
        if "hero" in it and it["hero"] != hid:
            continue
        if it.get("special") in SPECIAL_HEROES and SPECIAL_HEROES[it["special"]] != hid:
            continue
        out.append(it)
    return out

def gen_unique(rng, hid):
    ug = LOOT["unique_generator"]
    B = rng.randint(ug["budget"][0], ug["budget"][1])
    pool = [s for s in ug["special_pool"] if s not in SPECIAL_HEROES or SPECIAL_HEROES[s] == hid]
    pool = [s for s in pool if LOOT["budget"]["effect_points"].get(s, 9) <= ug["effect_max_points"]]
    eff = rng.choice(pool)
    e = LOOT["budget"]["effect_points"][eff]
    prim = rng.choice(ug["primary_pool"])
    pp = math.ceil(ug["primary_share"] * (B - e))
    units = LOOT["budget"]["unit"]
    base_key = MAP[prim]["stat"]
    ukey = {"damage_mult": "damage_mult", "attack_speed_mult": "attack_speed_mult", "move_speed_mult": "move_speed_mult",
            "dash_cooldown_mult": "dash_cooldown_mult", "skill_cooldown_mult": "skill_cooldown_mult",
            "skill_damage_mult": "skill_damage_mult", "max_health": "max_health_x"}[base_key]
    u = units[ukey]
    if base_key == "max_health":
        factor = 1 + pp * u / 1.5
    else:
        factor = 1 + pp * u / 1.5  # u négatif pour les recharges -> facteur < 1
    sec = rng.choice(ug["secondary_pool"])
    sp = B - e - pp
    sval = sp * units.get(sec if sec != "max_health_add" else "max_health_add", 0.15)
    if OPT["unique_add"]:
        addkey = {"damage_factor": "damage_mult", "attack_speed_factor": "attack_speed_mult", "move_speed_factor": "move_speed_mult",
                  "dash_cooldown_factor": "dash_cooldown_mult", "skill_cooldown_factor": "skill_cooldown_mult",
                  "skill_damage_factor": "skill_damage_mult", "max_health_factor": "max_health_add"}[prim]
        val = (factor - 1) if addkey != "max_health_add" else pp * 20
        return {"id": "unique_%d" % rng.randint(0, 10**9), "rarity": "unique", "stats": {addkey: val, sec: sval}, "special": eff, "max_stacks": 1}
    return {"id": "unique_%d" % rng.randint(0, 10**9), "rarity": "unique", "stats": {prim: factor, sec: sval}, "special": eff, "max_stacks": 1}

def is_kit(it):
    return "hero" in it and "kit" in it

def roll_offer(rng, hid, owned, min_rarity="", capped=set()):
    pool_all = items_for(hid)
    aff = LOOT["hero_affinity"].get(hid, {})
    offer = []
    tries = 0
    while len(offer) < 3 and tries < 12:
        tries += 1
        pool = [it for it in pool_all if it["id"] not in [o["id"] for o in offer]
                and (it.get("max_stacks", 0) <= 0 or owned.get(it["id"], 0) < it["max_stacks"]) and it["id"] not in capped]
        ws = []
        for k in RAR:
            if min_rarity and RAR.index(k) < RAR.index(min_rarity):
                ws.append(0); continue
            n_u = sum(v for kk, v in owned.items() if kk.startswith("unique_"))
            has = (k == "unique" and n_u < OPT["unique_limit"]) or any(it["rarity"] == k for it in pool)
            ws.append(RW[k] if has else 0)
        k = rng.choices(RAR, ws)[0]
        if k == "unique":
            offer.append(gen_unique(rng, hid)); continue
        cands = sorted([it for it in pool if it["rarity"] == k], key=lambda x: x["id"])
        w = [min(max(aff.get(it.get("family", ""), 1.0), 0.25), 3.0) for it in cands]
        offer.append(rng.choices(cands, w)[0])
    # carte de kit
    if not any(is_kit(o) for o in offer) and rng.random() < PROG["kit_offer_chance"]:
        slots = []
        for i, o in enumerate(offer):
            cands = [it for it in pool_all if is_kit(it) and it["rarity"] == o["rarity"] and it["id"] not in capped
                     and (it.get("max_stacks", 0) <= 0 or owned.get(it["id"], 0) < it["max_stacks"])
                     and it["id"] not in [x["id"] for x in offer]]
            if cands:
                slots.append((i, cands))
        if slots:
            i, c = rng.choice(slots)
            offer[i] = rng.choice(c)
    return offer

TRANS = LOOT["transformations"]

class Hero:
    def __init__(self, hid, rng):
        self.hid = hid
        self.rng = rng
        self.b = hero_block(hid)
        self.owned = {}
        self.fam = defaultdict(int)
        self.kits = set()
        self.gained = set()
        self.state = {"specials": defaultdict(int)}
        self.level = 1
        self.items = []
        self.forge_ranks = defaultdict(int)
    def dps(self, aoe=False):
        return rotation(self.hid, self.b, self.state, aoe)[0]
    def ehp(self):
        return ehp(self.hid, self.b)
    def level_up(self):
        self.level += 1
        self.b.add("max_health", "flat", PROG["level_bonus_health"])
        self.b.add("damage_mult", "add", PROG["level_bonus_damage_add"])
    def apply(self, it):
        apply_stats(self.b, it.get("stats", {}))
        if it.get("special"):
            self.state["specials"][it["special"]] += 1
        self.owned[it["id"]] = self.owned.get(it["id"], 0) + 1
        self.items.append(it)
        fam = it.get("family")
        if fam and fam in TRANS["families"] and not is_kit(it):
            self.fam[fam] += 1
            if self.fam[fam] >= TRANS["threshold"] and fam not in self.gained:
                self.gained.add(fam)
                t = TRANS["families"][fam]
                apply_stats(self.b, t["stats"])
                if t.get("special"):
                    self.state["specials"][t["special"]] += 1
        if is_kit(it):
            self.kits.add(it.get("family", it["id"]))
            if len(self.kits) >= TRANS["awakening_threshold"] and "awake" not in self.gained:
                self.gained.add("awake")
                apply_stats(self.b, TRANS["awakenings"][self.hid]["stats"])
    def value(self, it, mode):
        c = Hero.__new__(Hero)
        c.__dict__.update(self.__dict__)
        c.b = self.b.copy(); c.owned = dict(self.owned); c.fam = defaultdict(int, self.fam); c.kits = set(self.kits)
        c.gained = set(self.gained); c.state = {"specials": defaultdict(int, self.state["specials"])}; c.items = list(self.items)
        c.apply(it)
        if mode == "dps":
            return c.dps()
        # puissance F1 du GDD Héros : EHP^0,4 × DPS^0,6 (vitesse ignorée)
        return (c.ehp() ** 0.4) * (c.dps() ** 0.6)
    def choose(self, offer, policy):
        if policy == "random":
            return offer[0]
        if policy == "moyen":   # modèle du test d'équilibrage : 1 fois sur 2 la carte la plus offensive
            if self.rng.random() < 0.5:
                return max(offer, key=lambda it: self.value(it, "dps"))
            return offer[0]
        if policy == "optimise":
            return max(offer, key=lambda it: self.value(it, "power"))
        if policy == "dps":
            return max(offer, key=lambda it: self.value(it, "dps"))

def capped_kits(hero):
    out = set()
    for it in items_for(hero.hid):
        if is_kit(it):
            for k, v in it.get("stats", {}).items():
                st = MAP.get(k, {}).get("stat")
                if st and hero.b.get(st) >= float(STATS["stats"][st].get("max", 1e9)) - 1e-6:
                    out.add(it["id"])
    return out

# ------------------------------------------------------------------ Calendrier d'une partie (minutes)
def level_at(minute):
    """Niveau atteint (courbe calibrée : tests/balance, GDD XP F2 ; niveaux 5/10/15/20 à 2,4/8,3/15,3/22,7 min).
    Extrapolation linéaire au-delà de 22,7 min (≈ 0,77 niveau/min)."""
    pts = [(0, 1), (2.4, 5), (8.3, 10), (15.3, 15), (22.7, 20), (27.0, 23)]
    for (t0, l0), (t1, l1) in zip(pts, pts[1:]):
        if minute <= t1:
            return l0 + (l1 - l0) * (minute - t0) / (t1 - t0)
    return 23 + (minute - 27) * 0.7

def build_at(hid, minute, policy, seed, extras=True, forge=True, n_players=1):
    """Construit un build au temps `minute`.
    policy : moyen | optimise | dps. extras : offres hors niveau (boss épique, Faille épique+, Autel épique).
    """
    rng = random.Random(seed)
    h = Hero(hid, rng)
    lv = int(level_at(minute))
    rerolls = PROG["rerolls_per_game"] if policy != "moyen" else 0
    offers = []
    for l in range(2, lv + 1):
        offers.append(("niveau", ""))
    if minute >= 10.5:
        offers.append(("boss", "epique"))
    if minute >= 21:
        offers.append(("boss", "epique"))
    if extras:
        # Failles : ~0,35 par pause dès la vague 2 (pitié 3, max 5) ; espérance mesurée par rift_expectation()
        n_rift = RIFT_BY_MIN(minute)
        for i in range(n_rift):
            offers.append(("faille", OPT["rift_min"]))
        if policy != "moyen":
            for i in range(ALTAR_BY_MIN(minute)):
                offers.append(("autel", "epique"))
    for kind, minr in offers:
        if kind == "niveau":
            h.level_up()
        offer = roll_offer(rng, hid, h.owned, minr, capped_kits(h))
        if policy != "moyen" and rerolls > 0 and max(RAR.index(o["rarity"]) for o in offer) <= 1:
            rerolls -= 1
            offer = roll_offer(rng, hid, h.owned, minr, capped_kits(h))
        pick = h.choose(offer, policy)
        h.apply(pick)
        if kind == "autel":
            h.b.add("max_health", "mult", 0.9)  # pacte −10 % PV max (premier palier)
    if forge:
        gold = gold_by_min(minute, n_players)
        ferrite = ferrite_by_min(minute, n_players)
        buy_forge(h, gold, ferrite, policy)
    return h

def buy_forge(h, gold, ferrite, policy):
    tracks = FORGE["heroes"][h.hid]["tracks"]
    rank = 0
    muts = FORGE["mutations"]
    while rank < FORGE["max_rank"]:
        cost = math.ceil(FORGE["cost"]["gold_base"] * FORGE["cost"]["gold_growth"] ** rank)
        if gold < cost or ferrite < rank + 1:
            break
        best = None; bv = -1
        for t in tracks:
            if h.forge_ranks[t["id"]] >= t["max"]:
                continue
            c = h.b.copy(); apply_stats(c, t["stats"])
            v = rotation(h.hid, c, h.state)[0]
            if v > bv:
                bv = v; best = t
        if best is None:
            break
        apply_stats(h.b, best["stats"]); h.forge_ranks[best["id"]] += 1
        gold -= cost; ferrite -= rank + 1; rank += 1
        if rank in muts["ranks"] and gold >= muts["gold"]:
            gold -= muts["gold"]
            # mutation la plus offensive
            bestm = max(muts["list"].values(), key=lambda m: rotation(h.hid, (lambda c: (apply_stats(c, m["stats"]), c)[1])(h.b.copy()), h.state)[0])
            apply_stats(h.b, bestm["stats"])
    h.forge_rank = rank

# ------------------------------------------------------------------ Vagues
TYPES = ENEM["types"]
def budget(w):
    d = max(w - WAVES["late_from_wave"], 0)
    return WAVES["budget_base"] + WAVES["budget_growth"] * (w - 1) + WAVES["budget_growth_late"] * d * d
def hp_mult(w):
    d = max(w - WAVES["late_from_wave"], 0)
    return 1 + WAVES["health_growth_per_wave"] * (w - 1) + WAVES["health_growth_late"] * d * d
def dmg_mult(w):
    return 1 + WAVES["damage_growth_per_wave"] * (w - 1)
def M(N, k=None):
    k = WAVES["coop_scale_per_player"] if k is None else k
    return 1 + k * (N - 1)

def compose(w, N, rng, k=None):
    total = budget(w) * M(N, k)
    weights = WAVES["type_weights"]; shares = WAVES["type_max_share"]
    left = total; spent = defaultdict(float); q = []
    keys = sorted(weights)
    while True:
        opts = []; ow = []
        for t in keys:
            if w < WAVES["type_unlock_wave"][t]:
                continue
            c = TYPES[t]["cost"]
            if c > left + 1e-4: continue
            if t in shares and spent[t] + c > shares[t] * total + 1e-4: continue
            opts.append(t); ow.append(weights[t])
        if not opts: break
        t = rng.choices(opts, ow)[0]
        left -= TYPES[t]["cost"]; spent[t] += TYPES[t]["cost"]; q.append([t, False])
    e = 0.0 if w < WAVES["elite_from_wave"] else (WAVES["elite_base"] + WAVES["elite_growth"] * (w - 1)) * M(N, k)
    ne = int(e) + (1 if rng.random() < e - int(e) else 0)
    unl = [t for t in sorted(TYPES) if w >= WAVES["type_unlock_wave"][t]]
    for i in range(ne):
        q.append([rng.choice(unl), True])
    return q

def wave_hp(q, w):
    tot = 0.0
    for t, el in q:
        tot += TYPES[t]["health"] * hp_mult(w) * (ENEM["elite"]["health_mult"] if el else 1)
    return tot

def wave_start_minute(w):
    # prep 5 s, vagues de 65 s au plus + 6 s de pause ; boss à 10:00 et 20:00 (~65 s chacun)
    t = WAVES["prep_time"] + (w - 1) * (WAVES["wave_duration"] + WAVES["break_time"])
    if w > 8: t += 70
    if w > 16: t += 70
    return t / 60

# ------------------------------------------------------------------ Économie (or, ferrite) au fil de la partie
def _economy_table(N):
    rng = random.Random(99)
    gold = CUR["start"]["gold"]; fer = CUR["start"]["ferrite"]
    table = [(0.0, gold, fer)]
    for w in range(1, 21):
        q = compose(w, N, rng)
        g = 0; f = 0.0
        for t, el in q:
            if el:
                g += math.ceil(CUR["sources"]["elite"]["gold_base"] * (1 + CUR["gold_wave_growth"] * w) - 1e-4); f += 1
            else:
                g += math.ceil(1 * (1 + CUR["gold_wave_growth"] * w) - 1e-4); f += CUR["sources"]["normal"]["chances"]["ferrite"]
        gold += g; fer += f
        if w in (8, 16):
            gold += CUR["sources"]["boss"]["gold_flat"]; fer += 2
        table.append((wave_start_minute(w + 1), gold, fer))
    return table
ECO = {n: _economy_table(n) for n in (1, 2, 3, 4)}
def gold_by_min(m, N=1):
    last = ECO[N][0]
    for row in ECO[N]:
        if row[0] <= m: last = row
    return last[1]
def ferrite_by_min(m, N=1):
    last = ECO[N][0]
    for row in ECO[N]:
        if row[0] <= m: last = row
    return int(last[2])

def _rift_expectation(seeds=4000):
    cfg = WAVES["rift"]; out = defaultdict(float)
    for s in range(seeds):
        r = random.Random(s); count = 0; since = 0; last = False
        for w in range(1, 20):
            m = wave_start_minute(w + 1)
            if w + 1 < cfg["from_wave"] or w in WAVES["modes"]["complete"]["mid_boss_after_waves"] or last or count >= cfg["max_per_match"]:
                last = False; since += 1
            else:
                if since >= cfg["pity"] or r.random() < cfg["chance"]:
                    count += 1; since = 0; last = True
                else:
                    since += 1; last = False
            out[round(m, 2)] += count / seeds
    return sorted(out.items())
RIFT_TABLE = _rift_expectation()
def RIFT_BY_MIN(m):
    v = 0.0
    for t, c in RIFT_TABLE:
        if t <= m: v = c
    return int(round(v))
def ALTAR_BY_MIN(m):
    n = 0.0
    for w in EVENTS["windows_after_waves"]:
        if wave_start_minute(w + 1) <= m:
            n += 10 / (24 if w < 6 else 30)
    return int(round(n))

if __name__ == "__main__":
    print("Failles attendues :", [(t, round(c, 2)) for t, c in RIFT_TABLE][::3])
    print("Or solo / N=4 :", [(round(t, 1), g) for t, g, f in ECO[1]][::4], [(round(t, 1), g) for t, g, f in ECO[4]][::4])
