extends RefCounted
## Modèle pur de l'écran d'amélioration (GDD Écran d'amélioration R1, R2, R3, R5, R7, R9, R10).
## Aucune dépendance au moteur de scène : file des offres en attente, titre « Niveau 7 (1/2) », politique d'ouverture
## (solo / multijoueur), demande au serveur en attente de confirmation (un seul envoi à la fois), sélection au clavier
## et à la manette, textes des cartes (exemplaires, étiquettes, effets d'un Unique) et durée des décisions.
## La couche d'affichage (`levelup_ui.gd`) ne fait que lire ce modèle et appeler le serveur.

const KIND_LEVEL := "level"
const KIND_BOSS := "boss"
const UNIQUE_RARITY := "unique"
const RARITY_ORDER: Array[String] = ["commun", "rare", "super_rare", "epique", "legendaire", "unique"]

## Étiquettes de carte (GDD R2) déduites des stats et de l'effet spécial de l'objet (mots entiers séparés par « _ »).
## Ordre = ordre d'affichage.
## Textes d'interface seulement (aucune valeur d'équilibrage).
## Clés de traduction des étiquettes de pièce de kit (assets/i18n/fr.po).
const KIT_TAG_KEYS := {"attack": "tag.kit_attack", "skill": "tag.kit_skill", "ultimate": "tag.kit_ultimate",
	"passive": "tag.kit_passive"}
const TAG_RULES: Array[Dictionary] = [
	{"tag": "Feu", "match": ["burn", "fire", "braise", "blast"]},
	{"tag": "Foudre", "match": ["lightning", "shock", "chain", "overcharge"]},
	{"tag": "Faille", "match": ["rift", "void", "faille", "echo"]},
	{"tag": "Compétence", "match": ["skill", "ult", "seisme", "rempart", "ram"]},
	{"tag": "Défense", "match": ["health", "armor", "heal", "guard", "vampire", "breath"]},
	{"tag": "Critique", "match": ["crit"]},
	{"tag": "Mobilité", "match": ["move", "dash", "runner"]},
	{"tag": "Attaque", "match": ["damage", "attack", "blade", "crescent", "recall", "boomerang", "finisher"]},
	{"tag": "Butin", "match": ["luck", "xp", "pickup", "gold"]},
]

## Une entrée de la file : {"kind": "level"|"boss", "level": int}
var _queue: Array[Dictionary] = []
## Offres de la série en cours (pour « (1/2) ») : remis à zéro quand la file se vide.
var _batch_total := 0
var _batch_done := 0
## Offre affichée (null si aucune) : {"kind", "level", "id", "items"}
var current: Dictionary = {}

## Demande envoyée au serveur et pas encore confirmée : "" | "choice" | "reroll"
var pending_request := ""
var _request_sent_ms := 0
## Dernière latence mesurée entre l'envoi et la confirmation (ms), -1 si aucune.
var last_latency_ms := -1

## Carte sélectionnée (clavier / manette)
var selected := 0

## Durées de décision (ouverture → choix), en secondes : moyenne cible 2 – 5 s (GDD Overview).
var decision_seconds: Array[float] = []
var _opened_ms := 0


# --- File d'offres (R7) -----------------------------------------------------------------------

## Ajoute une offre à la file. Les récompenses de boss passent devant les montées de niveau (comportement existant).
func enqueue(kind: String, level: int = 0) -> void:
	var entry := {"kind": kind, "level": level}
	if kind == KIND_BOSS:
		var at := 0
		while at < _queue.size() and str(_queue[at]["kind"]) == KIND_BOSS:
			at += 1
		_queue.insert(at, entry)
	else:
		_queue.append(entry)
	_batch_total += 1


## Offres en attente, sans compter celle qui est affichée.
func pending_count() -> int:
	return _queue.size()


func is_open() -> bool:
	return not current.is_empty()


## Retire l'offre suivante de la file et la rend courante. Renvoie l'entrée ({} si la file est vide).
func open_next(now_ms: int) -> Dictionary:
	if _queue.is_empty():
		return {}
	current = _queue.pop_front()
	# Une offre remise en attente garde son id et ses objets (déjà tirés par le serveur : pas de nouveau tirage)
	if not current.has("id"):
		current["items"] = []
		current["id"] = -1
	selected = 0
	pending_request = ""
	_opened_ms = now_ms
	return current


## L'offre courante a reçu ses objets du serveur (id d'offre + objets tirés).
func set_items(offer_id: int, items: Array) -> void:
	if current.is_empty():
		return
	current["id"] = offer_id
	current["items"] = items
	selected = clampi(selected, 0, maxi(items.size() - 1, 0))


## Ferme l'offre courante après un choix confirmé ; renvoie vrai s'il en reste une à ouvrir.
func close_current(now_ms: int, chosen: bool = true) -> bool:
	if current.is_empty():
		return not _queue.is_empty()
	if chosen:
		_batch_done += 1
		decision_seconds.append(float(now_ms - _opened_ms) / 1000.0)
	current = {}
	pending_request = ""
	if _queue.is_empty():
		_batch_total = 0
		_batch_done = 0
	return not _queue.is_empty()


## Multijoueur : fermer sans choisir remet l'offre en tête de file (R6 : pas de refus, l'offre reste due), avec son id
## et ses objets : la rouvrir montre les mêmes cartes. Refusé pendant qu'une demande attend sa confirmation.
func shelve_current() -> bool:
	if current.is_empty() or pending_request != "":
		return false
	_queue.push_front(current.duplicate())
	current = {}
	return true


## L'offre courante a-t-elle déjà ses objets (tirés par le serveur) ?
func has_items() -> bool:
	return is_open() and int(current.get("id", -1)) >= 0


## Fin de partie pendant une offre (Edge Cases) : tout est abandonné sans choix.
func clear() -> void:
	_queue.clear()
	current = {}
	pending_request = ""
	_batch_total = 0
	_batch_done = 0


## Titre : « NIVEAU 7 », « NIVEAU 7  (1/2) », « RÉCOMPENSE DU BOSS ! ».
func title() -> String:
	if current.is_empty():
		return ""
	var base := "RÉCOMPENSE DU BOSS !" if str(current["kind"]) == KIND_BOSS else "NIVEAU %d !" % int(current["level"])
	if _batch_total > 1:
		base += "  (%d/%d)" % [_batch_done + 1, _batch_total]
	return base


# --- Ouverture (R1) ---------------------------------------------------------------------------

## Solo : ouverture immédiate (avec pause). Multijoueur : l'offre attend l'action `open_offer` ou la mort du héros.
static func should_auto_open(solo: bool, hero_dead: bool) -> bool:
	return solo or hero_dead


## La pause n'existe qu'en solo (ADR-0011).
static func should_pause(solo: bool) -> bool:
	return solo


# --- Demandes au serveur (R10) ----------------------------------------------------------------

## Peut-on envoyer une demande ? Une seule à la fois, et seulement quand l'offre a ses objets.
func can_send() -> bool:
	return is_open() and pending_request == "" and int(current.get("id", -1)) >= 0


## Marque une demande comme envoyée. Renvoie false (rien n'est envoyé) si une autre attend déjà sa confirmation.
func begin_request(kind: String, now_ms: int) -> bool:
	if not can_send():
		return false
	pending_request = kind
	_request_sent_ms = now_ms
	return true


## Confirmation (ou refus) du serveur : libère l'envoi et mesure la latence.
func end_request(now_ms: int) -> void:
	if pending_request == "":
		return
	last_latency_ms = now_ms - _request_sent_ms
	pending_request = ""


# --- Sélection clavier / manette (R9) ---------------------------------------------------------

## Déplace la sélection de `step` (−1 gauche, +1 droite), bornée aux cartes présentes (pas de bouclage).
func move_selection(step: int) -> int:
	var n := (current.get("items", []) as Array).size()
	if n <= 0:
		selected = 0
	else:
		selected = clampi(selected + step, 0, n - 1)
	return selected


# --- Textes des cartes (R2, R3) ----------------------------------------------------------------

## « Nouveau » ou « ×2 → ×3 » selon les exemplaires déjà possédés.
static func owned_text(owned: int) -> String:
	if owned <= 0:
		return "Nouveau"
	return "×%d → ×%d" % [owned, owned + 1]


static func is_unique(item: Dictionary) -> bool:
	return str(item.get("rarity", "")) == UNIQUE_RARITY


## Étiquettes d'un objet (au plus `max_tags`), dans l'ordre de TAG_RULES.
static func tags_for(item: Dictionary, max_tags: int = 3) -> Array[String]:
	# Augment de kit : la carte nomme la pièce du kit qu'elle modifie (GDD Héros R8), rien d'autre
	var piece := str(item.get("kit", ""))
	if item.has("hero") and KIT_TAG_KEYS.has(piece):
		var kit_tags: Array[String] = [str(TranslationServer.translate(KIT_TAG_KEYS[piece]))]
		return kit_tags
	var keys: Array[String] = []
	for key: String in (item.get("stats", {}) as Dictionary):
		keys.append(key.to_lower())
	var special := str(item.get("special", "")).to_lower()
	if special != "":
		keys.append(special)
	var out: Array[String] = []
	for rule: Dictionary in TAG_RULES:
		if out.size() >= max_tags:
			break
		for key in keys:
			var hit := false
			for token in key.split("_", false):
				if token in rule["match"]:
					hit = true
					break
			if hit:
				out.append(str(rule["tag"]))
				break
	return out


## Liste complète des effets d'un objet, une ligne par effet (R3 : un Unique liste tous ses effets générés).
static func effect_lines(item: Dictionary) -> Array[String]:
	var out: Array[String] = []
	for line in str(item.get("description", "")).split("\n", false):
		var t := line.strip_edges()
		if t != "":
			out.append(t)
	return out


## Rang de rareté (0 commun … 5 unique) : sert à la forme du cadre et au son d'éclat croissant.
static func rarity_rank(rarity: String) -> int:
	return maxi(RARITY_ORDER.find(rarity), 0)


## Meilleure rareté de l'offre (pour l'éclat sonore à l'ouverture).
static func best_rarity_rank(items: Array) -> int:
	var best := 0
	for item: Dictionary in items:
		best = maxi(best, rarity_rank(str(item.get("rarity", ""))))
	return best


## Moyenne des durées de décision (s), 0 si aucune.
func average_decision_seconds() -> float:
	if decision_seconds.is_empty():
		return 0.0
	var total := 0.0
	for s in decision_seconds:
		total += s
	return total / float(decision_seconds.size())
