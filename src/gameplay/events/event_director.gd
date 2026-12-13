extends Node
## Directeur des événements aléatoires (GDD Événements aléatoires, n° 15) — côté serveur.
## Après les vagues listées dans `events.json` (`windows_after_waves`), il tire UN événement dans le flux `events` :
##   - `altar` : un Autel du Pacte apparaît dans l'arène pour `poi_seconds`, puis disparaît (l'ignorer ne coûte rien) ;
##   - `merchant` : le Marchand Louche vend quelques objets à prix cassé contre de l'or, parfois maudits ;
##   - `convoy` : le Convoi Écrasé — le piller (Interagir) paie tout de suite mais déclenche une embuscade ; rester près
##     de lui le fait avancer, et au bout de sa route il paie plus et ouvre une offre d'objets (solo seulement) ;
##   - `breach` : la Faille Instable — l'ouvrir (Interagir) fait jaillir des coffres à rafler au contact en 25 s,
##     et sortir des ennemis (moitié du budget d'une vague). Solo seulement.
##   - `anomaly` : une règle temporaire est posée sur tous les héros (source `event:<id>`) pendant `anomaly_seconds`.
## Jamais pendant un boss : pas de fenêtre si le boss arrive après la pause, et tout est retiré à l'arrivée d'un boss.
## Aucune référence à l'interface : `event_announced` (bandeau) et `pact_made` (offre épique) sont des signaux.
##
##   director.setup(server, mode, is_free)          # par le directeur de vagues, une fois la partie démarrée
##   director.on_wave_cleared(wave, boss_next)      # fin de vague
##   director.request_pact(hero) -> {ok, reason}    # l'autel, au contact + [Interagir]

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const EventRules := preload("res://src/gameplay/events/event_rules.gd")
const EventPoi := preload("res://src/gameplay/events/event_poi.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const LootOffer := preload("res://src/gameplay/items/loot_offer.gd")
const PaintedLook := preload("res://src/core/painted_look.gd")
const RiftDirector := preload("res://src/gameplay/events/rift_director.gd")
const BreachChest := preload("res://src/gameplay/events/breach_chest.gd")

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
## Convoi pillé par le joueur `slot` : `gold` or gagné ; une embuscade suit (`ambush_requested`).
signal convoy_looted(slot: int, gold: int)
## Convoi escorté jusqu'au bout : le joueur `slot` reçoit `gold` or et une offre d'objets (branchée par le directeur de vagues).
signal convoy_escorted(slot: int, gold: int)
## Embuscade du pillage : le directeur de vagues fait surgir `entries[i]` ({type, elite, affix}) en `positions[i]`.
signal ambush_requested(entries: Array, positions: Array)
## Faille Instable : le joueur `slot` a ouvert un coffre et reçu `gains` (monnaies, source « chest »).
signal breach_chest_opened(slot: int, gains: Dictionary)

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

var _altar: Area3D
var _is_free: Callable
var _anomaly_heroes: Array[Node3D] = []
## Convoi Écrasé : départ et arrivée de sa route, mètres déjà parcourus.
var convoy_from := Vector3.ZERO
var convoy_to := Vector3.ZERO
var convoy_progress := 0.0
## Dernière vague terminée (fenêtre d'événement) : sert aux formules du convoi.
var event_wave := 0
## Faille Instable : ouverte (coffres posés, compte à rebours de `loot_seconds`) et coffres encore au sol.
var breach_open := false
var breach_chests: Array[Area3D] = []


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
	event_wave = wave
	var solo: bool = server == null or not server.has_method("is_solo") or bool(server.call("is_solo"))
	var id := EventRules.draw(cfg, wave, Rng.stream("events"), solo)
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
			_spawn_poi("EventAltar", tr("Autel du Pacte"), "altar_prompt", "request_pact")
		"merchant":
			time_left = float(cfg.get("poi_seconds", 60.0))
			_roll_stocks(e)
			_spawn_poi("EventMerchant", str(e.get("label", "Marchand Louche")), "merchant_prompt", "open_merchant")
		"convoy":
			time_left = float(e.get("seconds", cfg.get("poi_seconds", 60.0)))
			_spawn_poi("EventConvoy", str(e.get("label", "Convoi Écrasé")), "convoy_prompt", "request_loot", false)
			_setup_convoy_route(e)
		"breach":
			breach_open = false
			time_left = float(cfg.get("poi_seconds", 60.0))
			_spawn_poi("EventBreach", str(e.get("label", "Faille Instable")), "breach_prompt", "open_breach", false,
				_rift_color())
			if is_instance_valid(_altar):
				_altar.add_child(RiftDirector.portal_visual(_rift_color()))
		"anomaly":
			time_left = float(cfg.get("anomaly_seconds", 60.0))
			_apply_anomaly(e)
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
	_remove_chests()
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
	if active_kind == "convoy" and _advance_convoy(delta):
		return
	time_left -= delta
	if active_kind == "breach" and breach_open:
		_tick_breach()
	if time_left <= 0.0:
		clear("closed" if breach_open else "expired")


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


func _spawn_poi(node_name: String, title: String, prompt_method: String, interact_method: String, pedestal := true,
		accent := Color("#ffc93c")) -> void:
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
	_altar.accent = accent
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


# --- Convoi Écrasé (R2) ---------------------------------------------------------------------------------

func _convoy_cfg() -> Dictionary:
	return (cfg.get("events", {}) as Dictionary).get(active_id, {})


## Convoi posé (null sinon).
func convoy() -> Area3D:
	return poi() if active_kind == "convoy" else null


## Route du convoi : du point d'apparition vers le centre de l'arène (sombre et dégagé), sur `escort_distance` m.
func _setup_convoy_route(e: Dictionary) -> void:
	convoy_progress = 0.0
	convoy_from = _altar.position if is_instance_valid(_altar) else Vector3.ZERO
	var dir := Vector3(-convoy_from.x, 0.0, -convoy_from.z)
	dir = dir.normalized() if dir.length() > 0.01 else Vector3.FORWARD
	convoy_to = convoy_from + dir * float(e.get("escort_distance", 14.0))
	if is_instance_valid(_altar):
		_altar.add_child(convoy_visual(str(e.get("model", ""))))
		_altar.rotation.y = atan2(dir.x, dir.z)   # le chariot pointe vers sa destination


## Positions (XZ) des héros vivants de la partie.
func _living_positions() -> Array:
	var out: Array = []
	var heroes: Array = server.call("heroes") if server != null else []
	for h: Variant in heroes:
		if is_instance_valid(h) and not bool((h as Node).get("_dead")):
			out.append((h as Node3D).global_position)
	return out


## Fait avancer le convoi tant qu'un héros vivant l'escorte ; vrai s'il vient d'arriver (et de payer).
func _advance_convoy(delta: float) -> bool:
	if not is_instance_valid(_altar) or not Rng.is_authority():
		return false
	var e := _convoy_cfg()
	var escorted := EventRules.convoy_escorted(_altar.global_position, _living_positions(), e)
	convoy_progress = EventRules.convoy_advance(convoy_progress, delta, escorted, e)
	var total := maxf(float(e.get("escort_distance", 14.0)), 0.001)
	_altar.position = convoy_from.lerp(convoy_to, convoy_progress / total)
	if not EventRules.convoy_arrived(convoy_progress, e):
		return false
	_pay_escort(e)
	return true


## Escorte menée à bout : chaque héros vivant reçoit l'or de l'escorte et une offre (`convoy_escorted`).
func _pay_escort(e: Dictionary) -> void:
	var gold := EventRules.convoy_escort_gold(_wave(), e)
	var heroes: Array = server.call("heroes") if server != null else []
	for h: Variant in heroes:
		if not is_instance_valid(h) or bool((h as Node).get("_dead")):
			continue
		var slot := slot_of(h as Node3D)
		if server.has_method("grant"):
			server.call("grant", slot, {"gold": gold})
		convoy_escorted.emit(slot, gold)
	clear("escorted")


## Vague dont la fin a ouvert l'événement (base des gains et de l'embuscade du convoi).
func _wave() -> int:
	return event_wave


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


## Invite du convoi au contact : or du pillage et rappel de l'escorte.
func convoy_prompt(hero: Node3D) -> String:
	if loot_refusal(hero) != "":
		return ""
	var e := _convoy_cfg()
	return tr("[%s]  Piller (%d or, embuscade)  ·  Rester près : escorter") % [
		Settings.binding_label("interact", "kb"), EventRules.convoy_loot_gold(_wave(), e)]


## Pillage (serveur seul) : l'or tout de suite pour ce héros, puis une embuscade autour du convoi, qui disparaît.
## Renvoie {ok, reason, gold}.
func request_loot(hero: Node3D) -> Dictionary:
	if not Rng.is_authority():
		return {"ok": false, "reason": "not_authority", "gold": 0}
	var refusal := loot_refusal(hero)
	if refusal != "":
		return {"ok": false, "reason": refusal, "gold": 0}
	var e := _convoy_cfg()
	var slot := buyer_slot(hero)
	var gold := EventRules.convoy_loot_gold(_wave(), e)
	if server.has_method("grant"):
		server.call("grant", slot, {"gold": gold})
	var center := _altar.global_position
	var rng: RefCounted = Rng.stream("events")
	var entries := EventRules.convoy_ambush_entries(EventRules.convoy_ambush_count(_wave(), e), e, rng)
	var positions: Array = []
	for i in entries.size():
		positions.append(_ambush_position(center, i, entries.size(), e, rng))
	convoy_looted.emit(slot, gold)
	clear("looted")
	if not entries.is_empty():
		ambush_requested.emit(entries, positions)
	return {"ok": true, "reason": "", "gold": gold}


## Place d'un embusqué : anneau autour du convoi, réparti en secteurs, sol libre si possible (flux `events`).
func _ambush_position(center: Vector3, index: int, count: int, e: Dictionary, rng: RefCounted) -> Vector3:
	var rmin := float(e.get("ambush_ring_min", 4.0))
	var rmax := float(e.get("ambush_ring_max", 7.0))
	var sector := TAU / float(maxi(count, 1))
	var fallback := center
	for attempt in int(cfg.get("poi_attempts", 20)):
		var angle: float = sector * index + float(rng.call("range_f", 0.0, sector))
		var radius: float = rng.call("range_f", rmin, rmax)
		var pos := center + Vector3(cos(angle) * radius, 0.0, sin(angle) * radius)
		pos.y = 0.0
		if attempt == 0:
			fallback = pos
		if not _is_free.is_valid() or bool(_is_free.call(pos)):
			return pos
	return fallback


## Épave du convoi : chariot couché et caisses éparses, teintes de rouille désaturées (art bible : le décor reste
## terne, l'or de la colonne signale la récompense). Visuel seulement, aucune collision.
## `model_path` (`events.json > convoi_ecrase > model`) : épave modélisée (tools/blender/convoy_wreck.py, audit visuel
## 2026-12-03, lot 7), origine au sol, timon vers +Z ; sans fichier, repli sur les primitives ci-dessous.
static func convoy_visual(model_path := "") -> Node3D:
	if model_path != "" and ResourceLoader.exists(model_path):
		var scene := load(model_path) as PackedScene
		if scene != null:
			var wreck := scene.instantiate() as Node3D
			wreck.name = "ConvoyWreck"
			PaintedLook.stylize(wreck)   # même éclairage enveloppé que les boss ; cartes rugosité/métal gardées (PaintedLook.is_pbr)
			return wreck
	var root := Node3D.new()
	root.name = "ConvoyWreck"
	var rust := StandardMaterial3D.new()
	rust.albedo_color = Color(0.30, 0.22, 0.17)
	rust.roughness = 0.85
	rust.metallic = 0.35
	var wood := StandardMaterial3D.new()
	wood.albedo_color = Color(0.26, 0.21, 0.16)
	wood.roughness = 0.95
	var iron := StandardMaterial3D.new()
	iron.albedo_color = Color(0.14, 0.14, 0.15)
	iron.roughness = 0.6
	iron.metallic = 0.7
	# Plateau du chariot, incliné (essieu cassé)
	var bed := _box(Vector3(1.8, 0.25, 3.0), rust)
	bed.position = Vector3(0.0, 0.55, 0.0)
	bed.rotation = Vector3(0.0, 0.0, deg_to_rad(-9.0))
	root.add_child(bed)
	# Ridelles
	for side in [-1.0, 1.0]:
		var rail := _box(Vector3(0.12, 0.5, 3.0), wood)
		rail.position = Vector3(0.85 * side, 0.85 + 0.12 * side, 0.0)
		rail.rotation = bed.rotation
		root.add_child(rail)
	# Roues : trois debout, une tombée
	var wheels := [[Vector3(-1.0, 0.45, 1.0), 0.0], [Vector3(-1.0, 0.45, -1.0), 0.0], [Vector3(1.0, 0.3, -1.0), 0.0],
		[Vector3(1.6, 0.08, 1.4), 90.0]]
	for w: Array in wheels:
		var wheel := MeshInstance3D.new()
		var cyl := CylinderMesh.new()
		cyl.top_radius = 0.45
		cyl.bottom_radius = 0.45
		cyl.height = 0.14
		cyl.radial_segments = 16
		wheel.mesh = cyl
		wheel.material_override = iron
		wheel.position = w[0]
		wheel.rotation = Vector3(0.0, 0.0, deg_to_rad(90.0 - float(w[1])))
		root.add_child(wheel)
	# Caisses renversées autour
	var crates := [[Vector3(0.2, 1.0, 0.6), 0.55, 12.0], [Vector3(-0.3, 0.95, -0.7), 0.5, -20.0],
		[Vector3(-1.7, 0.25, 0.4), 0.5, 35.0], [Vector3(1.3, 0.22, 1.9), 0.45, -8.0], [Vector3(-1.4, 0.2, -1.6), 0.4, 50.0]]
	for c: Array in crates:
		var crate := _box(Vector3.ONE * float(c[1]), wood)
		crate.position = c[0]
		crate.rotation = Vector3(0.0, deg_to_rad(float(c[2])), deg_to_rad(float(c[2]) * 0.3))
		root.add_child(crate)
	return root


static func _box(size: Vector3, mat: Material) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	var b := BoxMesh.new()
	b.size = size
	m.mesh = b
	m.material_override = mat
	return m


# --- Faille Instable (R2, F3) ---------------------------------------------------------------------------

## Violet de la Faille (art bible), lu dans `arena_waves.json > rift > color`.
static func _rift_color() -> Color:
	return Color(str((GameData.get_domain("arena_waves").get("rift", {}) as Dictionary).get("color", "#a45cff")))


func _breach_cfg() -> Dictionary:
	return (cfg.get("events", {}) as Dictionary).get(active_id, {})


## Raison du refus d'ouvrir la Faille Instable ("" = accepté).
func breach_refusal(hero: Node3D) -> String:
	if active_kind != "breach" or not is_instance_valid(_altar):
		return "no_breach"
	if breach_open:
		return "already_open"
	if server == null or bool(server.call("is_over")):
		return "match_over"
	if not is_instance_valid(hero) or bool(hero.get("_dead")):
		return "dead"
	if buyer_slot(hero) < 1:
		return "not_in_match"
	return ""


## Invite du portail : avant l'ouverture, ce qu'on y gagne et ce qu'on risque ; après, coffres et temps restants.
func breach_prompt(hero: Node3D) -> String:
	var e := _breach_cfg()
	if breach_open:
		return tr("%d coffre(s)  ·  %d s") % [breach_chests.size(), ceili(maxf(time_left, 0.0))]
	if breach_refusal(hero) != "":
		return ""
	return tr("[%s]  Ouvrir : %d coffres en %d s… et ce qui en sort") % [Settings.binding_label("interact", "kb"),
		EventRules.breach_chest_count(event_wave, e), roundi(float(e.get("loot_seconds", 25.0)))]


## Ouverture (serveur seul) : les coffres jaillissent autour du portail pour `loot_seconds`, et des ennemis sortent
## de la Faille (danger F3, `ambush_requested`). Renvoie {ok, reason}.
func open_breach(hero: Node3D) -> Dictionary:
	if not Rng.is_authority():
		return {"ok": false, "reason": "not_authority"}
	var refusal := breach_refusal(hero)
	if refusal != "":
		return {"ok": false, "reason": refusal}
	var e := _breach_cfg()
	breach_open = true
	time_left = float(e.get("loot_seconds", 25.0))
	var rng: RefCounted = Rng.stream("events")
	var center := _altar.global_position
	var n := EventRules.breach_chest_count(event_wave, e)
	for i in n:
		_spawn_chest(_ring_position(center, i, n, float(e.get("chest_ring_min", 3.0)),
			float(e.get("chest_ring_max", 7.0)), rng))
	var danger := EventRules.breach_danger(event_wave, e, GameData.get_domain("arena_waves"),
		GameData.get_domain("enemies"), rng)
	var positions: Array = []
	for i in danger.size():
		positions.append(_ring_position(center, i, danger.size(), float(e.get("danger_ring_min", 2.0)),
			float(e.get("danger_ring_max", 4.0)), rng))
	_altar.call("refresh_prompt")
	if not danger.is_empty():
		ambush_requested.emit(danger, positions)
	return {"ok": true, "reason": ""}


## Coffre ouvert par `hero` (contact, serveur) : gains de la source « chest » tirés pour son emplacement, puis le
## coffre disparaît. Faille vidée : l'événement se termine. Renvoie les gains ({} si refusé).
func open_chest(chest: Area3D, hero: Node3D) -> Dictionary:
	if not Rng.is_authority() or not breach_open or not breach_chests.has(chest):
		return {}
	if not is_instance_valid(hero) or bool(hero.get("_dead")) or buyer_slot(hero) < 1:
		return {}
	var slot := buyer_slot(hero)
	var gains: Dictionary = server.call("roll_drops", "chest", event_wave, "", slot) if server != null else {}
	if not gains.is_empty():
		server.call("grant", slot, gains)
	breach_chests.erase(chest)
	if is_instance_valid(chest):
		chest.queue_free()
	breach_chest_opened.emit(slot, gains)
	if breach_chests.is_empty():
		clear("emptied")
	elif is_instance_valid(_altar):
		_altar.call("refresh_prompt")
	return gains


## Compte à rebours affiché sur le portail, une fois par seconde entière.
func _tick_breach() -> void:
	if is_instance_valid(_altar) and ceili(time_left) != ceili(time_left + get_physics_process_delta_time()):
		_altar.call("refresh_prompt")


func _spawn_chest(pos: Vector3) -> void:
	var parent := get_parent()
	if parent == null:
		return
	var chest := BreachChest.new()
	chest.director = self
	chest.position = pos
	parent.add_child(chest)
	breach_chests.append(chest)


func _remove_chests() -> void:
	for chest in breach_chests:
		if is_instance_valid(chest):
			chest.queue_free()
	breach_chests.clear()
	breach_open = false


## Place `index` sur `count` dans un anneau autour de `center`, réparti en secteurs, sol libre si possible.
func _ring_position(center: Vector3, index: int, count: int, rmin: float, rmax: float, rng: RefCounted) -> Vector3:
	var sector := TAU / float(maxi(count, 1))
	var fallback := center
	for attempt in int(cfg.get("poi_attempts", 20)):
		var angle: float = sector * index + float(rng.call("range_f", 0.0, sector))
		var radius: float = rng.call("range_f", rmin, rmax)
		var pos := center + Vector3(cos(angle) * radius, 0.0, sin(angle) * radius)
		pos.y = 0.0
		if attempt == 0:
			fallback = pos
		if not _is_free.is_valid() or bool(_is_free.call(pos)):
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
