extends Node
## Événements de l'hôte vus par l'INVITÉ (plan multijoueur E16 ; GDD Événements aléatoires) : remplace chez lui
## l'EventDirector et le RiftDirector (mêmes signaux, mêmes lectures pour le HUD, l'étal et les points d'intérêt), sans
## rien décider ni tirer. Autel, Marchand et Faille sont posés par l'hôte et répliqués (E_POI) ; « Interagir » part
## dans la trame du héros de l'invité, que le point d'intérêt de l'HÔTE lit pour CE héros (même chemin qu'en coop
## locale) : pacte et ouverture de la Faille sont donc validés par l'hôte pour l'emplacement de l'expéditeur. L'étal de
## l'invité arrive de l'hôte quand il l'ouvre ; un achat est demandé à l'hôte (NetSession), qui répond.
##
## Exemple : var m := EventMirror.new(); wave_manager.events = m; wave_manager.rift = m; m.apply("announced", [...])

const EventRules := preload("res://src/gameplay/events/event_rules.gd")
const RiftDirector := preload("res://src/gameplay/events/rift_director.gd")
const GameData := preload("res://src/core/game_data.gd")

# Signaux de l'EventDirector (HUD, étal)
signal event_announced(event_id: String, label: String, sub: String)
signal event_ended(event_id: String, why: String)
signal pact_made(slot: int, pacts_done: int)
signal merchant_requested(slot: int)
signal merchant_changed
## Réponse de l'hôte à un achat de ce joueur (l'étal affiche le résultat).
signal buy_answered(ok: bool, reason: String)
# Signaux du RiftDirector (HUD)
signal rift_announced(label: String, sub: String)
signal rift_accepted(slot: int)
signal rift_wave_started(label: String, sub: String)
signal rift_rewarded(slot: int, gains: Dictionary, min_rarity: String)

## Ce que l'hôte peut annoncer (`apply`), avec les types attendus des arguments.
const KINDS := {"announced": [TYPE_STRING, TYPE_STRING, TYPE_STRING, TYPE_STRING, TYPE_FLOAT], "ended": [TYPE_STRING,
	TYPE_STRING], "rift_announced": [TYPE_STRING, TYPE_STRING], "rift_accepted": [TYPE_INT], "rift_wave": [TYPE_STRING,
	TYPE_STRING], "rift_reward": [TYPE_INT, TYPE_DICTIONARY, TYPE_STRING]}

var active_id := ""
var active_kind := ""
var time_left := 0.0
## Configuration de la Faille (libellés lus par le HUD).
var cfg := {}
## Remote (NetSession) : achats demandés à l'hôte.
var remote: Object
## Emplacement du joueur de ce poste.
var my_slot := 0
## Pactes conclus par emplacement (coût du prochain, invite de l'autel), venus de l'état de l'emplacement.
var pacts := {}
var _stock: Array = []
var _poi: Area3D
var _portal: Area3D
var _accepted := false


func _init() -> void:
	cfg = GameData.get_domain("arena_waves").get("rift", {})


## Vrai si `kind` et `args` ont la forme attendue (message de l'hôte). Pure.
static func valid(kind: Variant, args: Variant) -> bool:
	if not (kind is String) or not KINDS.has(kind) or not (args is Array):
		return false
	var types: Array = KINDS[kind]
	if (args as Array).size() != types.size():
		return false
	for i in types.size():
		var t := typeof(args[i])
		if t != int(types[i]) and not (int(types[i]) == TYPE_FLOAT and t == TYPE_INT):
			return false
	return true


## Message de l'hôte (`valid` vérifié par l'appelant) : annonce, fin, Faille.
func apply(kind: String, args: Array) -> void:
	match kind:
		"announced":
			active_id = str(args[0])
			active_kind = str(args[3])
			time_left = float(args[4])
			event_announced.emit(active_id, str(args[1]), str(args[2]))
		"ended":
			var id := active_id
			active_id = ""
			active_kind = ""
			_stock = []
			event_ended.emit(id if id != "" else str(args[0]), str(args[1]))
		"rift_announced":
			_accepted = false
			rift_announced.emit(str(args[0]), str(args[1]))
		"rift_accepted":
			_accepted = true
			rift_accepted.emit(int(args[0]))
		"rift_wave":
			rift_wave_started.emit(str(args[0]), str(args[1]))
		"rift_reward":
			rift_rewarded.emit(int(args[0]), args[1], str(args[2]))


func _physics_process(delta: float) -> void:
	if active_id != "":
		time_left = maxf(time_left - delta, 0.0)


# --- Points d'intérêt (répliques) ---------------------------------------------------------------------

## Point d'intérêt répliqué créé par ReplicaWorld (autel, marchand ou portail de la Faille).
func attach_poi(node: Area3D, kind: String) -> void:
	if kind == "rift":
		_portal = node
	else:
		_poi = node


func poi() -> Area3D:
	return _poi if is_instance_valid(_poi) else null


func altar() -> Area3D:
	return poi() if active_kind == "altar" else null


func portal() -> Area3D:
	return _portal if is_instance_valid(_portal) else null


func portal_open() -> bool:
	return is_instance_valid(_portal) and not _accepted


## Voile tournant du portail de la Faille (même rendu que chez l'hôte : RiftDirector._portal_visual).
static func portal_visual() -> Node3D:
	var rd: Node = RiftDirector.new()
	rd.call("setup", null, "")
	var visual: Node3D = rd.call("_portal_visual")
	rd.free()
	return visual


## Interagir sur une réplique : rien ici (la trame du héros part à l'hôte, qui décide).
func noop(_hero: Node3D) -> void:
	pass


## Invites (texte du héros local), calculées ici avec la touche de CE poste.
func altar_prompt(_hero: Node3D) -> String:
	var cost := EventRules.pact_cost(int(pacts.get(my_slot, 0)), _altar_cfg())
	return tr("[%s]  −%d %% PV max  →  objet épique") % [Settings.binding_label("interact", "kb"), roundi(cost * 100.0)]


func merchant_prompt(_hero: Node3D) -> String:
	return tr("[%s]  Voir l'étal") % Settings.binding_label("interact", "kb")


func rift_prompt(_hero: Node3D) -> String:
	if _accepted:
		return tr("La Faille est ouverte")
	var rift_cfg: Dictionary = GameData.get_domain("arena_waves").get("rift", {})
	var gains: Dictionary = rift_cfg.get("reward", {})
	var rarity := str((GameData.get_domain("loot_items").get("rarities", {}).get(
		str(rift_cfg.get("reward_min_rarity", "rare")), {}) as Dictionary).get("label", "Rare"))
	return tr("[%s] Entrer : vague plus dure\n+%d or, %d poussière et choix %s ou mieux") % [
		Settings.binding_label("interact", "kb"), int(gains.get("gold", 0)), int(gains.get("rift_dust", 0)), rarity]


func _altar_cfg() -> Dictionary:
	return ((GameData.get_domain("events").get("events", {}) as Dictionary).get("autel_pacte", {}) as Dictionary)


# --- Étal du Marchand ---------------------------------------------------------------------------------

## Étal de ce joueur envoyé par l'hôte (à l'ouverture, puis après chaque achat). `open` : l'étal s'affiche.
func set_stock(stock: Array, open: bool) -> void:
	_stock = stock
	merchant_changed.emit()
	if open:
		merchant_requested.emit(my_slot)


func stock_of(slot: int) -> Array:
	return _stock if slot == my_slot else []


## Refus local (affichage) : déjà vendu, trop loin, or insuffisant (portefeuille miroir) ; l'hôte revalide.
func buy_refusal(hero: Node3D, index: int) -> String:
	if active_kind != "merchant":
		return tr("Le marchand est parti")
	if index < 0 or index >= _stock.size() or not (_stock[index] is Dictionary):
		return tr("Objet introuvable")
	var entry: Dictionary = _stock[index]
	if bool(entry.get("sold", false)):
		return tr("Déjà vendu")
	if is_instance_valid(_poi) and _poi.has_method("has_hero") and not bool(_poi.call("has_hero", hero)):
		return tr("Trop loin du marchand")
	var server: Node = get_parent().get_node_or_null("MatchServer") if get_parent() != null else null
	if server == null:
		return ""
	var purse: RefCounted = server.call("wallet", my_slot)
	return str(purse.call("refusal", {"gold": int(entry.get("price", 0))}))


## Achat demandé à l'hôte (avec l'identifiant de l'objet : il refuse si son étal a changé). Réponse : `buy_answered`.
func request_buy(hero: Node3D, index: int) -> Dictionary:
	var reason := buy_refusal(hero, index)
	if reason == "" and remote != null:
		var item: Dictionary = (_stock[index] as Dictionary).get("item", {})
		remote.call("send_request", "merchant_buy", {"index": index, "item": str(item.get("id", ""))})
		return {"ok": false, "reason": ""}
	return {"ok": false, "reason": reason}


func answer_buy(ok: bool, reason: String) -> void:
	buy_answered.emit(ok, reason)


# --- Interface du directeur de vagues (rien à décider chez l'invité) ----------------------------------

func clear(_why: String = "") -> void:
	pass


func on_wave_starting() -> bool:
	return false


func on_wave_cleared(_wave: int = 0, _boss_next: bool = false) -> String:
	return ""


func on_break_started(_wave: int, _boss_next: bool, _busy: bool) -> bool:
	return false


func break_time(base: float) -> float:
	return base


func spawn_mults() -> Dictionary:
	return {"health": 1.0, "damage": 1.0}


func color() -> Color:
	return Color(str(cfg.get("color", "#a45cff")))
