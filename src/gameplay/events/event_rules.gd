extends RefCounted
## Règles pures des événements aléatoires (GDD Événements aléatoires, n° 15) : fenêtres, tirage pondéré, coût et
## plancher du Pacte. Aucune scène, aucun hasard caché : le flux `events` est passé en paramètre.
##
##   if EventRules.is_window(wave, cfg, mode): var id := EventRules.draw(cfg, wave, Rng.stream("events"))
##   var pct := EventRules.pact_cost(pacts_done, cfg["events"]["autel_pacte"])   # 0,10 puis 0,20 puis 0,30

const SOURCE_PREFIX := "event:"
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")


## Vrai si une fenêtre d'événement s'ouvre après la vague `wave` dans ce mode (R1).
static func is_window(wave: int, cfg: Dictionary, mode: String) -> bool:
	if not (cfg.get("modes", []) as Array).has(mode):
		return false
	for w: Variant in cfg.get("windows_after_waves", []):
		if int(w) == wave:
			return true
	return false


## Événements débloqués à cette vague (`min_wave`), triés par identifiant pour un tirage stable.
## `solo_only` : vrai en solo ; faux à plusieurs, où les événements marqués `"solo_only": true` sont écartés
## (le Convoi Écrasé n'est pas encore répliqué chez les invités).
static func pool(cfg: Dictionary, wave: int, solo := true) -> Array:
	var out: Array = []
	var events: Dictionary = cfg.get("events", {})
	var ids := events.keys()
	ids.sort()
	for id: Variant in ids:
		var e: Dictionary = events[id]
		if not solo and bool(e.get("solo_only", false)):
			continue
		if wave >= int(e.get("min_wave", 0)) and float(e.get("weight", 0.0)) > 0.0:
			out.append({"id": str(id), "weight": float(e["weight"])})
	return out


## Tire UN événement parmi ceux débloqués (poids). "" si aucun.
static func draw(cfg: Dictionary, wave: int, rng: RefCounted, solo := true) -> String:
	var candidates := pool(cfg, wave, solo)
	if candidates.is_empty():
		return ""
	return str((rng.pick_weighted(candidates) as Dictionary)["id"])


## F2 — part des PV max sacrifiée au pacte n° `pacts_done` + 1 : base × (1 + pactes déjà faits), plafonnée.
static func pact_cost(pacts_done: int, altar: Dictionary) -> float:
	var base := float(altar.get("sacrifice_base", 0.10))
	return minf(base * (1.0 + maxi(pacts_done, 0)), float(altar.get("sacrifice_max", 0.30)))


## Plancher (Edge Case) : après le sacrifice, les PV max gardent au moins `health_floor` de leur valeur sans pacte.
## `kept` : produit des parts déjà gardées (1,0 sans pacte ; 0,9 après un pacte de 10 %).
static func pact_allowed(kept: float, cost: float, altar: Dictionary) -> bool:
	return kept * (1.0 - cost) >= float(altar.get("health_floor", 0.5)) - 0.0001


## Plancher sans limite de nombre de pactes : le pacte est permis tant que les PV max ACTUELS, après le sacrifice,
## restent au moins à `health_floor` × PV max de base du héros. Les PV max regagnés en cours de partie (objets,
## niveaux) rouvrent donc d'autres pactes.
## Exemple (plancher 0,5, base 100) : 50,4 PV max, pacte de 30 % → 35,3 < 50, refusé ;
## avec +40 PV max d'objets (90,4) → 63,3 ≥ 50, accepté.
static func pact_allowed_hp(current_max: float, base_max: float, cost: float, altar: Dictionary) -> bool:
	return current_max * (1.0 - cost) >= float(altar.get("health_floor", 0.5)) * base_max - 0.0001


## Part des PV max gardée après `pacts_done` pactes (produit des 1 − coût successifs).
static func kept_after(pacts_done: int, altar: Dictionary) -> float:
	var kept := 1.0
	for i in maxi(pacts_done, 0):
		kept *= 1.0 - pact_cost(i, altar)
	return kept


## Source des modificateurs d'un événement (« event:anomalie_rage », « event:autel_pacte:2 »).
static func source(id: String, index: int = -1) -> String:
	return SOURCE_PREFIX + id + (":%d" % index if index >= 0 else "")


# --- Marchand Louche (F1) ------------------------------------------------------------------------------

## F1 — prix en or : prix de base de la rareté × (1 − remise), arrondi, jamais sous 1.
static func merchant_price(rarity: String, discount: float, merchant: Dictionary) -> int:
	var base := float((merchant.get("base_price", {}) as Dictionary).get(rarity, 0.0))
	return maxi(roundi(base * (1.0 - clampf(discount, 0.0, 1.0))), 1)


## Objet maudit (R6) : copie de l'objet dont les stats reçoivent l'inconvénient (toujours sous la source
## `item:<id>`), avec le libellé de la malédiction, affiché avant l'achat (CA-03).
static func cursed(item: Dictionary, curse: Dictionary) -> Dictionary:
	var out := item.duplicate(true)
	var stats: Dictionary = out.get("stats", {})
	for key: String in curse.get("stats", {}):
		stats[key] = float(stats.get(key, 0.0)) + float(curse["stats"][key])
	out["stats"] = stats
	out["curse"] = str(curse.get("label", ""))
	out["curse_id"] = str(curse.get("id", ""))
	return out


## Étal du marchand : une entrée par objet tiré, dans l'ordre fourni —
## {item, price, discount, cursed, curse, pitch, sold}. Tout le hasard vient de `rng` (flux `events`) :
## remise dans [discount_min, discount_max], malédiction avec la probabilité `curse_chance`, boniment au hasard.
static func merchant_stock(items: Array, merchant: Dictionary, rng: RefCounted) -> Array:
	var stock: Array = []
	var curses: Array = merchant.get("curses", [])
	var pitches: Array = merchant.get("pitches", [])
	for item: Dictionary in items:
		var discount: float = rng.range_f(float(merchant.get("discount_min", 0.3)), float(merchant.get("discount_max", 0.6)))
		var is_cursed: bool = not curses.is_empty() and rng.chance(float(merchant.get("curse_chance", 0.25)))
		var curse: Dictionary = rng.pick_weighted(curses) if is_cursed else {}
		var pitch := str(pitches[int(rng.range_f(0.0, float(pitches.size()))) % pitches.size()]) if not pitches.is_empty() else ""
		stock.append({
			"item": cursed(item, curse) if is_cursed else item.duplicate(true),
			"price": merchant_price(str(item.get("rarity", "commun")), discount, merchant),
			"discount": discount,
			"cursed": is_cursed,
			"curse": str(curse.get("label", "")),
			"pitch": pitch,
			"sold": false,
		})
	return stock



# --- Convoi Écrasé (R2 : piller vite et risqué, ou escorter long et mieux payé) -----------------------------

## Or du pillage à la vague `wave` : `loot_gold_base + loot_gold_per_wave × vague`, arrondi.
## Exemple (données de base 20 + 4 × vague) : vague 3 → 32 or ; vague 12 → 68 or.
static func convoy_loot_gold(wave: int, convoy: Dictionary) -> int:
	return maxi(roundi(float(convoy.get("loot_gold_base", 20.0)) + float(convoy.get("loot_gold_per_wave", 4.0)) * maxi(wave, 0)), 0)


## Or de l'escorte menée à bout : or du pillage × `escort_gold_mult` (en plus de l'offre d'objets).
## Exemple (× 2) : vague 3 → 64 or.
static func convoy_escort_gold(wave: int, convoy: Dictionary) -> int:
	return roundi(convoy_loot_gold(wave, convoy) * float(convoy.get("escort_gold_mult", 2.0)))


## Taille de l'embuscade déclenchée par un pillage : `ambush_base + vague / ambush_per_waves` (division entière),
## plafonnée à `ambush_max`. Exemple (2 + vague / 3, max 6) : vague 3 → 3 ; vague 18 → 6.
static func convoy_ambush_count(wave: int, convoy: Dictionary) -> int:
	var per := maxi(int(convoy.get("ambush_per_waves", 3)), 1)
	return clampi(int(convoy.get("ambush_base", 2)) + maxi(wave, 0) / per, 0, int(convoy.get("ambush_max", 6)))


## Avancée de l'escorte (mètres parcourus) après `delta` secondes : le convoi n'avance que si un héros vivant est à
## moins de `escort_radius` ; jamais au-delà de `escort_distance`.
static func convoy_advance(progress: float, delta: float, escorted: bool, convoy: Dictionary) -> float:
	var total := float(convoy.get("escort_distance", 14.0))
	if not escorted:
		return minf(progress, total)
	return minf(progress + float(convoy.get("escort_speed", 0.6)) * maxf(delta, 0.0), total)


## Vrai quand le convoi est arrivé au bout de sa route.
static func convoy_arrived(progress: float, convoy: Dictionary) -> bool:
	return progress >= float(convoy.get("escort_distance", 14.0)) - 0.0001


## Vrai si un des points `heroes` (positions des héros VIVANTS) est à moins de `escort_radius` du convoi (plan XZ).
static func convoy_escorted(convoy_pos: Vector3, heroes: Array, convoy: Dictionary) -> bool:
	var r := float(convoy.get("escort_radius", 5.0))
	for p: Variant in heroes:
		var v := p as Vector3
		if Vector2(v.x - convoy_pos.x, v.z - convoy_pos.z).length() <= r:
			return true
	return false


## Composition de l'embuscade : `count` entrées {type, elite, affix} tirées dans `ambush_types` (poids, flux `rng`).
static func convoy_ambush_entries(count: int, convoy: Dictionary, rng: RefCounted) -> Array:
	var out: Array = []
	var types: Array = convoy.get("ambush_types", [])
	if types.is_empty():
		return out
	for i in maxi(count, 0):
		var pick: Dictionary = rng.pick_weighted(types)
		out.append({"type": str(pick.get("id", "faucheur")), "elite": false, "affix": ""})
	return out


# --- Faille Instable (R2, F3) ---------------------------------------------------------------------------

## F3 — coffres de la Faille Instable : `chests_base` + ⌊vague ÷ `chests_per_waves`⌋, plafonné à `chests_max`.
## Exemple (3, 5, 8) : vague 3 → 3 ; vague 10 → 5 ; vague 30 → 8.
static func breach_chest_count(wave: int, breach: Dictionary) -> int:
	var per := maxi(int(breach.get("chests_per_waves", 5)), 1)
	return clampi(int(breach.get("chests_base", 3)) + floori(float(maxi(wave, 0)) / per), 0,
		int(breach.get("chests_max", 8)))


## F3 — danger : ennemis supplémentaires achetés avec `danger_budget_mult` × le budget de la vague `wave`
## (même achat pondéré et mêmes Élites qu'une vague, `WaveComposer.compose`), entrées {type, elite, affix}.
## `waves` : flux du tirage (`events`). `waves_cfg` / `enemy_cfg` : domaines `arena_waves` / `enemies`.
static func breach_danger(wave: int, breach: Dictionary, waves_cfg: Dictionary, enemy_cfg: Dictionary,
		waves: RefCounted) -> Array:
	var cfg := waves_cfg.duplicate()
	var specials: Dictionary = (cfg.get("specials", {}) as Dictionary).duplicate()
	specials["faille_instable"] = {"budget_mult": float(breach.get("danger_budget_mult", 0.5))}
	cfg["specials"] = specials
	return WaveComposer.compose(maxi(wave, 1), "faille_instable", 1, cfg, enemy_cfg, waves, waves)
