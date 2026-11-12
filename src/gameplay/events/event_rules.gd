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


## Événements débloqués à cette vague (`min_wave`), triés par identifiant pour un tirage stable.
static func pool(cfg: Dictionary, wave: int) -> Array:
	var out: Array = []
	var events: Dictionary = cfg.get("events", {})
	var ids := events.keys()
	ids.sort()
	for id: Variant in ids:
		var e: Dictionary = events[id]
		if wave >= int(e.get("min_wave", 0)) and float(e.get("weight", 0.0)) > 0.0:
			out.append({"id": str(id), "weight": float(e["weight"])})
	return out


## Tire UN événement parmi ceux débloqués (poids). "" si aucun.
static func draw(cfg: Dictionary, wave: int, rng: RefCounted) -> String:
	var candidates := pool(cfg, wave)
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


## Part des PV max gardée après `pacts_done` pactes (produit des 1 − coût successifs).
static func kept_after(pacts_done: int, altar: Dictionary) -> float:
	var kept := 1.0
	for i in maxi(pacts_done, 0):
		kept *= 1.0 - pact_cost(i, altar)
	return kept


## Source des modificateurs d'un événement (« event:anomalie_rage », « event:autel_pacte:2 »).
static func source(id: String, index: int = -1) -> String:
	return SOURCE_PREFIX + id + (":%d" % index if index >= 0 else "")
