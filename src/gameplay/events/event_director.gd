extends Node
## Directeur des événements aléatoires (GDD Événements aléatoires, n° 15) — côté serveur.
## Après les vagues listées dans `events.json` (`windows_after_waves`), il tire UN événement dans le flux `events` :
##   - `altar` : un Autel du Pacte apparaît dans l'arène pour `poi_seconds`, puis disparaît (l'ignorer ne coûte rien) ;
##   - `merchant` : le Marchand Louche vend quelques objets à prix cassé contre de l'or, parfois maudits ;
##   - `anomaly` : une règle temporaire est posée sur tous les héros (source `event:<id>`) pendant `anomaly_seconds`.
##   - `convoy` : le Convoi Écrasé. [Interagir] le pille tout de suite (or, mais embuscade autour du convoi) ; rester
##     près de lui l'escorte : il traverse l'arène et, arrivé au bout, paie mieux (or + offre épique). Solo seulement.
## Jamais pendant un boss : pas de fenêtre si le boss arrive après la pause, et tout est retiré à l'arrivée d'un boss.
## Aucune référence à l'interface : `event_announced` (bandeau) et `pact_made` (offre épique) sont des signaux.
##
##   director.setup(server, mode, is_free)          # par le directeur de vagues, une fois la partie démarrée
##   director.on_wave_cleared(wave, boss_next)      # fin de vague
##   director.request_pact(hero) -> {ok, reason}    # l'autel, au contact + [Interagir]
##   director.request_loot(hero) -> {ok, reason}    # le convoi, au contact + [Interagir]

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const EventRules := preload("res://src/gameplay/events/event_rules.gd")
const EventPoi := preload("res://src/gameplay/events/event_poi.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const ConvoyWreck := preload("res://src/gameplay/events/convoy_wreck.gd")

## Un événement apparaît (bandeau du HUD) : libellé et sous-titre viennent des données.
signal event_announced(event_id: String, label: String, sub: String)
## Un événement prend fin (utilisé, expiré, anomalie terminée ou retiré par un boss).
signal event_ended(event_id: String, why: String)
## Un héros a conclu un pacte : le joueur `slot` reçoit une offre d'objets au moins épique.
signal pact_made(slot: int, pacts_done: int)
## Un héros ouvre l'étal du marchand (Interagir au contact) : l'interface du joueur `slot` affiche la boutique.
signal merchant_requested(slot: int)
## L'étal a changé (achat) : l'interface se rafraîchit.
signal merchant_changed
## Convoi Écrasé pillé par le joueur `slot` : `gains` versés (monnaies).
signal convoy_looted(slot: int, gains: Dictionary)
## Embuscade du pillage : le directeur de vagues fait apparaître ces ennemis ([{type, pos}], repères d'arrivée).
signal ambush_requested(entries: Array)
## Convoi escorté jusqu'au bout : le joueur `slot` reçoit `gains` et une offre d'objets au moins épique.
signal convoy_escorted(slot: int, gains: Dictionary)

var cfg := {}
var mode := "complete"
var server: Node

## Événement en cours ("" sinon), son type et le temps qui lui reste (secondes de jeu).
var active_id := ""
var active_kind := ""
var time_left := 0.0
## Pactes conclus par emplacement de joueur pendant la partie (sauvegardés à la suspension).
var pacts := {}

## Étal du Marchand Louche : [{item, price, discount, cursed, curse, pitch, sold}] (vide hors marchand). En solo, c'est
## l'étal du joueur ; en coop, celui de l'emplacement 1 (lecture de compatibilité : passer par `stock_of`).
var stock: Array = []
## Étals PAR EMPLACEMENT (plan multijoueur E06b, relecture G1 ; règle anti-sabotage du concept : on ne vole pas un objet
## à un coéquipier) : en coop, chaque joueur a son étal, tiré pour son héros dans le flux `merchant:<emplacement>`.
## Solo : {1: stock}, même tableau, même tirage qu'avant (flux `events`).
var stocks := {}

## Convoi Écrasé : avancée de l'escorte (0 → 1), escorte commencée, secondes sans escorte, trajet.
var convoy_progress := 0.0
var convoy_started := false
var _convoy_alone := 0.0
var _convoy_from := Vector3.ZERO
var _convoy_to := Vector3.ZERO
var _convoy_shown := -1
## Vague qui a ouvert la fenêtre (taille de l'embuscade).
var _wave := 0

var _altar: Area3D
var _is_free: Callable
var _anomaly_heroes: Array[Node3D] = []


## Branche le directeur sur la partie. `is_free(pos)` : sol libre (requête physique du directeur de vagues).
func setup(match_server: Node, match_mode: String, is_free: Callable = Callable()) -> void:
	server = match_server
	mode = match_mode
	cfg = GameData.get_domain("events")
	_is_free = is_free


## Fin de vague (R1, R4) : ouvre une fenêtre si la vague est prévue et qu'aucun boss n'arrive juste après.
## Renvoie l'identifiant tiré ("" sinon).
func on_wave_cleared(wave: int, boss_next: bool) -> String:
	if server == null or not Rng.is_authority() or bool(server.call("is_over")) or boss_next:
		return ""
	if active_id != "" or not EventRules.is_window(wave, cfg, mode):
		return ""
	_wave = wave
	var id := EventRules.draw(cfg, wave, Rng.stream("events"), _is_solo())
	if id == "":
		return ""
	start_event(id)
	return id


## Démarre l'événement `id` (tirage déjà fait, ou test). Renvoie false s'il est inconnu.
func start_event(id: String) -> bool:
	var e: Dictionary = (cfg.get("events", {}) as Dictionary).get(id, {})
	if e.is_empty():
		return false
	clear("replaced")
	active_id = id
	active_kind = str(e.get("kind", ""))
	match active_kind:
		"altar":
			time_left = float(cfg.get("poi_seconds", 60.0))
			_spawn_poi("EventAltar", "Autel du Pacte", "altar_prompt", "request_pact")
		"merchant":
			time_left = float(cfg.get("poi_seconds", 60.0))
			_roll_stocks(e)
			_spawn_poi("EventMerchant", str(e.get("label", "Marchand Louche")), "merchant_prompt", "open_merchant")
		"anomaly":
			time_left = float(cfg.get("anomaly_seconds", 60.0))
			_apply_anomaly(e)
		"convoy":
			time_left = float(cfg.get("poi_seconds", 60.0))
			_spawn_convoy(e)
		_:
			active_id = ""
			return false
	event_announced.emit(id, tr(str(e.get("label", id))), tr(str(e.get("sub", ""))))
	return true


## Retire l'événement en cours (boss, fin de partie, expiration). Ignorer un événement ne coûte rien (CA-04).
func clear(why: String = "removed") -> void:
	if active_id == "":
		return
	var id := active_id
	if is_instance_valid(_altar):
		_altar.queue_free()
	_altar = null
	stock = []
	stocks = {}
	_remove_anomaly()
	convoy_progress = 0.0
	convoy_started = false
	_convoy_alone = 0.0
	_convoy_shown = -1
	active_id = ""
	active_kind = ""
	time_left = 0.0
	event_ended.emit(id, why)


func _physics_process(delta: float) -> void:
	if active_id == "":
		return
	if server != null and bool(server.call("is_over")):
		clear("match_over")
		return
	if active_kind == "convoy":
		_convoy_tick(delta)
		if active_id == "" or convoy_started:
			return   # une escorte en cours ne s'arrête qu'à l'arrivée ou à l'abandon
	time_left -= delta
	if time_left <= 0.0:
		clear("expired")


## Vrai en solo (ou sans serveur de partie : bancs de test).
func _is_solo() -> bool:
	return server == null or not server.has_method("is_solo") or bool(server.call("is_solo"))


# --- Autel du Pacte (F2) ------------------------------------------------------------------------------

## Point d'intérêt posé (autel ou marchand ; null sinon).
func poi() -> Area3D:
	return _altar if is_instance_valid(_altar) else null


## Autel posé (null sinon).
func altar() -> Area3D:
	return poi() if active_kind == "altar" else null


func _altar_cfg() -> Dictionary:
	return (cfg.get("events", {}) as Dictionary).get("autel_pacte", {})


## Emplacement d'un héros INSCRIT dans la partie (0 sinon : héros parti, étranger à la partie). Garde serveur des achats
## et des pactes : une demande ne peut jamais être payée par, ni créditée à, un autre emplacement que celui du héros.
## Sans serveur de partie (bancs de test), `slot_of`.
func buyer_slot(hero: Node3D) -> int:
	if not is_instance_valid(hero):
		return 0
	if server == null or not server.has_method("slot_of_hero"):
		return slot_of(hero)
	if not (server.call("heroes") as Array).has(hero):
		return 0
	return int(server.call("slot_of_hero", hero))


## Emplacement de joueur d'un héros (1 en solo).
func slot_of(hero: Node3D) -> int:
	var own: Variant = hero.get("slot") if is_instance_valid(hero) else null
	if own != null and int(own) >= 1:
		return int(own)
	var heroes: Array = server.call("heroes") if server != null else []
	return maxi(heroes.find(hero), 0) + 1


## Pactes déjà conclus par ce héros pendant la partie.
func pacts_of(hero: Node3D) -> int:
	return int(pacts.get(slot_of(hero), 0))


## Raison du refus d'un pacte pour ce héros ("" = accepté) : mort, partie finie, plancher de PV max.
## Aucune limite de nombre : seul le plancher (PV max actuels après sacrifice ≥ moitié des PV max de base) bloque.
func pact_refusal(hero: Node3D) -> String:
	if active_kind != "altar" or not is_instance_valid(_altar):
		return "no_altar"
	if server == null or bool(server.call("is_over")):
		return "match_over"
	if not is_instance_valid(hero) or bool(hero.get("_dead")):
		return "dead"
	if buyer_slot(hero) < 1:
		return "not_in_match"
	var altar_cfg := _altar_cfg()
	var cost := EventRules.pact_cost(pacts_of(hero), altar_cfg)
	var block: RefCounted = hero.get("stat_block")
	if block != null:
		var base_max := float((block.call("get_breakdown", &"max_health") as Dictionary).get("base", 0.0))
		if not EventRules.pact_allowed_hp(float(block.call("get_stat", &"max_health")), base_max, cost, altar_cfg):
			return "floor"
	elif not EventRules.pact_allowed(EventRules.kept_after(pacts_of(hero), altar_cfg), cost, altar_cfg):
		return "floor"
	return ""


## Invite de l'autel pour ce héros : coût du prochain pacte, ou raison du refus.
func altar_prompt(hero: Node3D) -> String:
	var refusal := pact_refusal(hero)
	if refusal == "floor":
		return tr("PV max trop bas pour un autre pacte")
	if refusal != "":
		return ""
	var pct := roundi(EventRules.pact_cost(pacts_of(hero), _altar_cfg()) * 100.0)
	return tr("[%s]  −%d %% PV max  →  objet épique") % [Settings.binding_label("interact", "kb"), pct]


## Pacte (serveur seul) : PV max × (1 − coût) sous la source `event:autel_pacte:<n>`, puis offre épique.
## L'autel reste en place : un autre joueur peut aussi pactiser (R7). Renvoie {ok, reason}.
func request_pact(hero: Node3D) -> Dictionary:
	if not Rng.is_authority():
		return {"ok": false, "reason": "not_authority"}
	var refusal := pact_refusal(hero)
	if refusal != "":
		return {"ok": false, "reason": refusal}
	var done := pacts_of(hero)
	_apply_pact(hero, done)
	var slot := slot_of(hero)
	pacts[slot] = done + 1
	pact_made.emit(slot, done + 1)
	return {"ok": true, "reason": ""}


func _apply_pact(hero: Node3D, index: int) -> void:
	var block: RefCounted = hero.get("stat_block")
	if block == null:
		return
	var cost := EventRules.pact_cost(index, _altar_cfg())
	block.add_modifier(&"max_health", "mult", 1.0 - cost, EventRules.source("autel_pacte", index))


func _spawn_poi(node_name: String, title: String, prompt_method: String, interact_method: String,
		pedestal := true) -> void:
	var parent := get_parent()
	if parent == null:
		return
	_altar = EventPoi.new()
	_altar.name = node_name
	_altar.director = self
	_altar.title = title
	_altar.prompt_method = prompt_method
	_altar.interact_method = interact_method
	_altar.pedestal = pedestal
	_altar.position = _altar_position()
	parent.add_child(_altar)


## Position de l'autel : anneau autour du centre de l'arène, sol libre, à distance des héros (flux `events`).
func _altar_position() -> Vector3:
	var rng: RefCounted = Rng.stream("events")
	var rmin := float(cfg.get("poi_ring_min", 5.0))
	var rmax := float(cfg.get("poi_ring_max", 12.0))
	var min_hero := float(cfg.get("poi_hero_distance", 3.5))
	var heroes: Array = server.call("heroes") if server != null else []
	var fallback := Vector3.ZERO
	for attempt in int(cfg.get("poi_attempts", 20)):
		var angle: float = rng.call("range_f", 0.0, TAU)
		var radius: float = rng.call("range_f", rmin, rmax)
		var pos := Vector3(cos(angle) * radius, 0.0, sin(angle) * radius)
		if attempt == 0:
			fallback = pos
		var near := false
		for h: Variant in heroes:
			if is_instance_valid(h) and Vector2(pos.x - (h as Node3D).global_position.x,
					pos.z - (h as Node3D).global_position.z).length() < min_hero:
				near = true
		if near or (_is_free.is_valid() and not bool(_is_free.call(pos))):
			continue
		return pos
	return fallback


# --- Marchand Louche (F1, R6) --------------------------------------------------------------------------

func _merchant_cfg() -> Dictionary:
	return (cfg.get("events", {}) as Dictionary).get("marchand_louche", {})


## Étals de l'événement. Solo (ou sans serveur) : un seul, pour le premier héros, flux `events` (inchangé). Coop :
## un par héros inscrit, par emplacement croissant, chacun dans son flux `merchant:<emplacement>`.
func _roll_stocks(e: Dictionary) -> void:
	stocks = {}
	if server == null or not server.has_method("is_solo") or bool(server.call("is_solo")):
		stock = _roll_stock(e)
		stocks[1] = stock
		return
	var slots: Array[int] = []
	for h: Variant in server.call("heroes"):
		if is_instance_valid(h):
			slots.append(int(server.call("slot_of_hero", h)))
	slots.sort()
	for s in slots:
		stocks[s] = _roll_stock(e, server.call("hero_in_slot", s) as Node3D, Rng.stream("merchant:%d" % s))
	stock = stocks.get(1, [])


## Étal du joueur `slot` ([] s'il n'en a pas). Exemple : `director.stock_of(2)[0]["price"]`.
func stock_of(slot: int) -> Array:
	return stocks.get(slot, [])


## Tire un étal (flux `rng`, `events` par défaut) : objets proposables à `for_hero` (premier héros par défaut ; limites
## d'exemplaires respectées, pas d'Unique), puis remise, malédiction éventuelle et boniment pour chacun.
func _roll_stock(e: Dictionary, for_hero: Node3D = null, stream: RefCounted = null) -> Array:
	var rng: RefCounted = stream if stream != null else Rng.stream("events")
	var heroes: Array = server.call("heroes") if server != null else []
	var hero: Node3D = for_hero
	if hero == null:
		hero = heroes[0] if not heroes.is_empty() and is_instance_valid(heroes[0]) else null
	var owned: Dictionary = hero.get("inventory") if hero != null else {}
	var hero_id := str(hero.get("hero_id")) if hero != null else "fantassin"
	var luck := float(hero.call("stat", "luck")) if hero != null and hero.has_method("stat") else 0.0
	var catalog: Dictionary = ItemDB.data()
	var items := ItemDB.items_for_hero(catalog, hero_id)
	# Rareté minimale de l'étal : les raretés inférieures ne sont pas tirées (même procédé que l'offre d'un boss)
	var rarities: Dictionary = (catalog.get("rarities", {}) as Dictionary).duplicate(true)
	var first := maxi(LootOffer.RARITIES.find(str(e.get("min_rarity", ""))), 0)
	for i in first:
		(rarities[LootOffer.RARITIES[i]] as Dictionary)["weight"] = 0
	items = items.filter(func(item: Dictionary) -> bool: return str(item.get("rarity", "")) != "unique")
	var ids := LootOffer.generate(rng, rarities, items, owned, luck, "", int(e.get("offer_count", 3)))
	var by_id := {}
	for item: Dictionary in items:
		by_id[str(item["id"])] = item
	var picked: Array = []
	for id in ids:
		if by_id.has(id):
			picked.append(by_id[id])
	return EventRules.merchant_stock(picked, e, rng)


## Invite du marchand au contact.
func merchant_prompt(_hero: Node3D) -> String:
	return tr("[%s]  Voir l'étal") % Settings.binding_label("interact", "kb")


## Le héros demande à voir l'étal : l'interface de son joueur ouvre la boutique.
func open_merchant(hero: Node3D) -> void:
	if active_kind != "merchant" or not is_instance_valid(hero) or bool(hero.get("_dead")) or buyer_slot(hero) < 1:
		return
	merchant_requested.emit(buyer_slot(hero))


## Raison du refus d'un achat ("" = accepté) : plus de marchand, déjà vendu, héros mort, acheteur hors de la partie,
## trop loin (coop), or insuffisant. L'achat se fait dans l'étal de l'emplacement du héros, payé par son portefeuille.
func buy_refusal(hero: Node3D, index: int) -> String:
	if active_kind != "merchant":
		return tr("Le marchand est parti")
	var slot := buyer_slot(hero)
	var own := stock_of(slot) if slot >= 1 else stock
	if index < 0 or index >= own.size():
		return tr("Objet introuvable")
	if bool((own[index] as Dictionary)["sold"]):
		return tr("Déjà vendu")
	if server == null or bool(server.call("is_over")):
		return tr("La partie est terminée")
	if not is_instance_valid(hero) or bool(hero.get("_dead")):
		return tr("Impossible pendant un K.O.")
	if slot < 1:
		return tr("Acheteur absent de la partie")
	# Coop : le jeu ne s'arrête pas, le héros a pu s'éloigner depuis l'ouverture de l'étal (contrôle serveur)
	if server.has_method("is_solo") and not bool(server.call("is_solo")) and is_instance_valid(_altar) \
			and _altar.has_method("has_hero") and not bool(_altar.call("has_hero", hero)):
		return tr("Trop loin du marchand")
	var purse: RefCounted = server.call("wallet", slot)
	return str(purse.call("refusal", {"gold": int((own[index] as Dictionary)["price"])}))


## Achat (serveur seul) : l'or est dépensé par le serveur de partie, puis l'objet rejoint l'inventaire du héros
## (l'inconvénient d'un objet maudit fait partie de ses stats). Renvoie {ok, reason}.
func request_buy(hero: Node3D, index: int) -> Dictionary:
	if not Rng.is_authority():
		return {"ok": false, "reason": tr("Seul le serveur valide les transactions")}
	var refusal := buy_refusal(hero, index)
	if refusal != "":
		return {"ok": false, "reason": refusal}
	var entry: Dictionary = stock_of(buyer_slot(hero))[index]
	var answer: Dictionary = server.call("request_spend", buyer_slot(hero), {"gold": int(entry["price"])})
	if not bool(answer.get("ok", false)):
		return {"ok": false, "reason": str(answer.get("reason", ""))}
	entry["sold"] = true
	hero.call("add_item", entry["item"])
	merchant_changed.emit()
	return {"ok": true, "reason": ""}


# --- Convoi Écrasé (2026-12-03) ------------------------------------------------------------------------

func _convoy_cfg() -> Dictionary:
	return (cfg.get("events", {}) as Dictionary).get(active_id, {})


func _spawn_convoy(e: Dictionary) -> void:
	convoy_progress = 0.0
	convoy_started = false
	_convoy_alone = 0.0
	_spawn_poi("EventConvoy", str(e.get("label", "Convoi Écrasé")), "convoy_prompt", "request_loot", false)
	if _altar == null:
		return
	_altar.add_child(ConvoyWreck.build())
	_convoy_from = _altar.position
	_convoy_to = EventRules.convoy_destination(_convoy_from, e)


## Héros vivants à portée d'escorte du convoi (distance au sol), par ordre d'inscription.
func convoy_escorts() -> Array[Node3D]:
	var out: Array[Node3D] = []
	if active_kind != "convoy" or not is_instance_valid(_altar) or server == null:
		return out
	var radius := float(_convoy_cfg().get("escort_radius", 5.0))
	var at := _altar.global_position if _altar.is_inside_tree() else _altar.position
	for h: Variant in server.call("heroes"):
		if not is_instance_valid(h) or bool((h as Node).get("_dead")):
			continue
		var p := (h as Node3D).global_position
		if Vector2(p.x - at.x, p.z - at.z).length() <= radius:
			out.append(h as Node3D)
	return out


## Escorte (serveur) : le convoi avance quand un héros est à portée ; arrivé, il paie chaque escorteur ; laissé seul
## trop longtemps après le départ, il est perdu (rien n'est dû).
func _convoy_tick(delta: float) -> void:
	if not Rng.is_authority() or not is_instance_valid(_altar):
		return
	var e := _convoy_cfg()
	var escorts := convoy_escorts()
	var escorted := not escorts.is_empty()
	if escorted:
		convoy_started = true
		_convoy_alone = 0.0
	elif convoy_started:
		_convoy_alone += delta
		if EventRules.convoy_lost(_convoy_alone, e):
			clear("abandoned")
			return
	convoy_progress = EventRules.convoy_step(convoy_progress, delta, escorted, e)
	var pos := _convoy_from.lerp(_convoy_to, convoy_progress)
	_altar.position = Vector3(pos.x, _altar.position.y, pos.z)
	if convoy_progress >= 1.0:
		var gains: Dictionary = (e.get("escort_reward", {}) as Dictionary).duplicate()
		for h in escorts:
			var slot := buyer_slot(h)
			if slot < 1:
				continue
			if not gains.is_empty():
				server.call("grant", slot, gains)
			convoy_escorted.emit(slot, gains)
		clear("escorted")
		return
	var pct := floori(convoy_progress * 100.0)
	if pct != _convoy_shown:
		_convoy_shown = pct
		_altar.call("refresh_prompt")


## Invite du convoi : choix au repos, avancée pendant l'escorte.
func convoy_prompt(_hero: Node3D) -> String:
	var e := _convoy_cfg()
	var loot := int((e.get("loot_reward", {}) as Dictionary).get("gold", 0))
	var paid := int((e.get("escort_reward", {}) as Dictionary).get("gold", 0))
	var key := Settings.binding_label("interact", "kb")
	if convoy_started:
		return tr("Escorte : %d %%  ·  reste près : +%d or, objet épique\n[%s] Piller quand même : +%d or, embuscade") \
			% [floori(convoy_progress * 100.0), paid, key, loot]
	return tr("[%s] Piller : +%d or, embuscade\nReste près pour l'escorter : +%d or, objet épique") % [key, loot, paid]


## Raison du refus d'un pillage ("" = accepté).
func loot_refusal(hero: Node3D) -> String:
	if active_kind != "convoy" or not is_instance_valid(_altar):
		return "no_convoy"
	if server == null or bool(server.call("is_over")):
		return "match_over"
	if not is_instance_valid(hero) or bool(hero.get("_dead")):
		return "dead"
	if buyer_slot(hero) < 1:
		return "not_in_match"
	return ""


## Pillage (serveur seul) : `loot_reward` versé au héros, embuscade autour du convoi, fin de l'événement.
func request_loot(hero: Node3D) -> Dictionary:
	if not Rng.is_authority():
		return {"ok": false, "reason": "not_authority"}
	var refusal := loot_refusal(hero)
	if refusal != "":
		return {"ok": false, "reason": refusal}
	var e := _convoy_cfg()
	var slot := buyer_slot(hero)
	var gains: Dictionary = (e.get("loot_reward", {}) as Dictionary).duplicate()
	if not gains.is_empty():
		server.call("grant", slot, gains)
	var center := _altar.position
	var rng: RefCounted = Rng.stream("events")
	var entries: Array = []
	for type in EventRules.convoy_ambush_types(e, _wave, rng):
		entries.append({"type": type, "pos": _ambush_position(center, e, rng)})
	convoy_looted.emit(slot, gains)
	clear("looted")
	ambush_requested.emit(entries)
	return {"ok": true, "reason": ""}


## Point d'embuscade : anneau autour du convoi, sol libre si possible (flux `events`).
func _ambush_position(center: Vector3, e: Dictionary, rng: RefCounted) -> Vector3:
	var rmin := float(e.get("ambush_ring_min", 5.0))
	var rmax := float(e.get("ambush_ring_max", 8.0))
	var fallback := center
	for attempt in int(cfg.get("poi_attempts", 20)):
		var angle: float = rng.call("range_f", 0.0, TAU)
		var radius: float = rng.call("range_f", rmin, rmax)
		var pos := center + Vector3(cos(angle) * radius, 0.0, sin(angle) * radius)
		pos.y = 0.0
		if attempt == 0:
			fallback = pos
		if _is_free.is_valid() and not bool(_is_free.call(pos)):
			continue
		return pos
	return fallback


# --- Anomalie (F4) ------------------------------------------------------------------------------------

func _apply_anomaly(e: Dictionary) -> void:
	_anomaly_heroes.clear()
	var heroes: Array = server.call("heroes") if server != null else []
	for h: Variant in heroes:
		if not is_instance_valid(h):
			continue
		var block: RefCounted = (h as Node3D).get("stat_block")
		if block == null:
			continue
		for mod: Dictionary in e.get("modifiers", []):
			var stat := StringName(str(mod.get("stat", "")))
			if block.call("has_stat", stat):
				block.call("add_modifier", stat, str(mod.get("layer", "add")), float(mod.get("value", 0.0)),
					EventRules.source(active_id))
		_anomaly_heroes.append(h)


func _remove_anomaly() -> void:
	if active_kind != "anomaly":
		return
	for h in _anomaly_heroes:
		if is_instance_valid(h) and h.get("stat_block") != null:
			(h.get("stat_block") as RefCounted).call("remove_source", EventRules.source(active_id))
	_anomaly_heroes.clear()


# --- Suspension ---------------------------------------------------------------------------------------

## Suspension (entre deux vagues) : seuls les pactes sont gardés ; l'événement en cours est retiré (supposé au GDD).
func snapshot() -> Dictionary:
	var out := {}
	for slot: Variant in pacts:
		out[str(slot)] = int(pacts[slot])
	return {"pacts": out}


## Reprise : repose les pactes sur les héros (les PV max retrouvent leur valeur d'avant la suspension).
func restore(data: Dictionary) -> void:
	pacts.clear()
	var heroes: Array = server.call("heroes") if server != null else []
	var saved: Dictionary = data.get("pacts", {})
	for key: Variant in saved:
		var slot := int(str(key))
		var count := int(saved[key])
		pacts[slot] = count
		if slot - 1 < heroes.size() and is_instance_valid(heroes[slot - 1]):
			for i in count:
				_apply_pact(heroes[slot - 1], i)
