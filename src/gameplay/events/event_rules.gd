extends RefCounted
## Règles pures des événements aléatoires (GDD Événements aléatoires, n° 15) : fenêtres, tirage pondéré, coût et
## plancher du Pacte. Aucune scène, aucun hasard caché : le flux `events` est passé en paramètre.
##
##   if EventRules.is_window(wave, cfg, mode): var id := EventRules.draw(cfg, wave, Rng.stream("events"))
##   var pct := EventRules.pact_cost(pacts_done, cfg["events"]["autel_pacte"])   # 0,10 puis 0,20 puis 0,30

const SOURCE_PREFIX := "event:"


## Vrai si une fenêtre d'événement s'ouvre après la vague `wave` dans ce mode (R1).
static func is_window(wave: int, cfg: Dictionary, mode: String) -> bool:
	if not (cfg.get("modes", []) as Array).has(mode):
		return false
	for w: Variant in cfg.get("windows_after_waves", []):
		if int(w) == wave:
			return true
	return false


## Événements débloqués à cette vague (`min_wave`), triés par identifiant pour un tirage stable. Hors solo
## (`solo` faux), les événements marqués `solo_only` (pas encore montrés chez l'invité, ex. Convoi Écrasé) sont exclus.
static func pool(cfg: Dictionary, wave: int, solo: bool = true) -> Array:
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
static func draw(cfg: Dictionary, wave: int, rng: RefCounted, solo: bool = true) -> String:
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



# --- Convoi Écrasé (2026-12-03) -------------------------------------------------------------------------

## Embuscade du pillage : `ambush_base` + vague ÷ `ambush_per_waves` ennemis (plafonné à `ambush_max`), types tirés
## aux poids `ambush_types` dans le flux passé (`events`). Exemple (base 3, +1 toutes les 4 vagues) : vague 6 → 4.
static func convoy_ambush_types(convoy: Dictionary, wave: int, rng: RefCounted) -> Array[String]:
	var per := maxi(int(convoy.get("ambush_per_waves", 4)), 1)
	var count := mini(int(convoy.get("ambush_base", 3)) + floori(float(maxi(wave, 0)) / per), int(convoy.get("ambush_max", 8)))
	var weights: Dictionary = convoy.get("ambush_types", {"faucheur": 1})
	var items: Array = []
	for id: Variant in weights:
		items.append({"id": str(id), "weight": int(weights[id])})
	var out: Array[String] = []
	for i in maxi(count, 0):
		var picked: Variant = rng.pick_weighted(items)
		if picked != null:
			out.append(str((picked as Dictionary)["id"]))
	return out


## Avancée de l'escorte (0 → 1) : elle progresse de `delta / escort_seconds` seulement si un héros escorte le convoi.
static func convoy_step(progress: float, delta: float, escorted: bool, convoy: Dictionary) -> float:
	if not escorted:
		return progress
	return minf(progress + delta / maxf(float(convoy.get("escort_seconds", 30.0)), 0.01), 1.0)


## Convoi perdu : escorte commencée puis plus aucun héros à portée depuis `abandon_seconds`.
static func convoy_lost(unescorted_time: float, convoy: Dictionary) -> bool:
	return unescorted_time >= float(convoy.get("abandon_seconds", 8.0))


## Point d'arrivée du convoi : il traverse l'arène vers le centre puis au-delà, sur `escort_distance` mètres.
## Départ au centre (cas dégénéré) : il part vers +X.
static func convoy_destination(start: Vector3, convoy: Dictionary) -> Vector3:
	var flat := Vector3(-start.x, 0.0, -start.z)
	var dir := flat.normalized() if flat.length() > 0.01 else Vector3.RIGHT
	return Vector3(start.x, 0.0, start.z) + dir * float(convoy.get("escort_distance", 14.0))
