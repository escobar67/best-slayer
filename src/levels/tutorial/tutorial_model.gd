extends RefCounted
## Checklist du tutoriel (GDD Tutoriel & accessibilité R1, `assets/data/tutorial.json`) : logique pure, testable.
## Les mêmes actions pour tous les héros ; changer de héros recharge la scène du tutoriel, donc un modèle neuf.
## Exemple :
##   var m := TutorialModel.new(GameData.get_domain("tutorial"))
##   m.record("move", 1.5)       # mètres parcourus
##   m.record("jumped")          # renvoie true quand l'action vient d'être réussie
##   m.is_complete()
##   m.current()                 # la consigne à afficher : première action pas encore réussie

## Événements reconnus (signaux du héros et du mannequin, traduits par la scène du tutoriel).
const EVENTS := ["move", "jumped", "dashed", "dummy_hit", "combo_finisher", "skill_used", "ultimate_used",
		"telegraph_dodged", "card_picked", "rift_opened"]

var goals: Array[Dictionary] = []
## Identifiant de la dernière action réussie (« » tant qu'aucune) : la scène la montre cochée un instant.
var last_done := ""
var _progress := {}
var _done := {}


func _init(config: Dictionary = {}) -> void:
	for g: Variant in config.get("checklist", []):
		if g is Dictionary and str((g as Dictionary).get("event", "")) in EVENTS:
			goals.append(g)


## Enregistre `amount` unités d'un événement ; renvoie vrai si au moins une action vient d'être réussie.
func record(event: String, amount := 1.0) -> bool:
	var newly := false
	for g: Dictionary in goals:
		var id := str(g.get("id", ""))
		if _done.has(id) or str(g.get("event", "")) != event:
			continue
		_progress[id] = float(_progress.get(id, 0.0)) + amount
		if float(_progress[id]) >= float(g.get("amount", 1.0)):
			_done[id] = true
			last_done = id
			newly = true
	return newly


func is_done(id: String) -> bool:
	return _done.has(id)


func done_count() -> int:
	return _done.size()


func total() -> int:
	return goals.size()


func is_complete() -> bool:
	return total() > 0 and done_count() == total()


## Première action pas encore réussie, dans l'ordre de la checklist ; {} quand tout est fait.
func current() -> Dictionary:
	for g: Dictionary in goals:
		if not is_done(str(g.get("id", ""))):
			return g
	return {}


## Action de la checklist par identifiant ; {} si inconnue.
func goal(id: String) -> Dictionary:
	for g: Dictionary in goals:
		if str(g.get("id", "")) == id:
			return g
	return {}


## Une ligne : « ✓ » ou « ○ » puis le libellé traduit.
func line(g: Dictionary, translate: Callable) -> String:
	var mark := "✓" if is_done(str(g.get("id", ""))) else "○"
	return "%s  %s" % [mark, str(translate.call(str(g.get("label", ""))))]


## Touches d'une action de la checklist (clé `actions` de la donnée), affichées à côté de la consigne.
## `binding` donne la touche d'une action : elles suivent le remappage.
static func goal_keys(g: Dictionary, binding: Callable) -> String:
	var keys: PackedStringArray = []
	for action: Variant in g.get("actions", []):
		keys.append(str(binding.call(str(action))))
	return " ".join(keys)


## Lignes affichées : « ✓ » ou « ○ » puis le libellé (traduit par `translate`, ex. `tr`).
func lines(translate: Callable) -> Array[String]:
	var out: Array[String] = []
	for g: Dictionary in goals:
		out.append(line(g, translate))
	return out


## Lignes du panneau de touches : [libellé traduit, touches]. `binding` donne la touche d'une action
## (ex. `Settings.binding_label(action, "kb")`) : les touches suivent le remappage.
static func key_rows(config: Dictionary, translate: Callable, binding: Callable) -> Array[PackedStringArray]:
	var out: Array[PackedStringArray] = []
	for row: Variant in config.get("keys", []):
		if not row is Dictionary:
			continue
		var r := row as Dictionary
		var keys: PackedStringArray = []
		if r.has("fixed"):
			keys.append(str(r["fixed"]))
		for action: Variant in r.get("actions", []):
			keys.append(str(binding.call(str(action))))
		out.append(PackedStringArray([str(translate.call(str(r.get("label", "")))), " ".join(keys)]))
	return out


## Vrai si le héros en `hero` est hors de la zone annoncée (centre `center`, rayon `radius` m, distance au sol) au
## moment de l'impact : l'attaque est esquivée (étape « télégraphe », 2026-12-02). Pure.
static func telegraph_dodged(center: Vector3, hero: Vector3, radius: float) -> bool:
	return Vector2(hero.x - center.x, hero.z - center.z).length() > radius


## Cartes d'exemple de l'autel (étape « cartes ») : pour chaque rareté de `rarities`, dans l'ordre, le premier objet
## de `items` de cette rareté. Rareté absente : sautée. Déterministe (pas de hasard au tutoriel). Pure.
static func sample_cards(items: Array, rarities: Array) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	for r: Variant in rarities:
		for item: Variant in items:
			if item is Dictionary and str((item as Dictionary).get("rarity", "")) == str(r):
				out.append(item)
				break
	return out


## Exercice du télégraphe (étape « télégraphe ») : une zone rouge s'annonce sous le héros pendant `windup` s, puis
## frappe ; `interval` s de calme entre deux annonces. Logique pure, la scène dessine et juge l'esquive.
## États : IDLE (calme, compte jusqu'à l'annonce) → WINDUP (zone posée, compte jusqu'à l'impact) → IDLE.
## `step(delta, active)` renvoie "announce" à la pose de la zone, "strike" à l'impact, "" sinon. Inactif : revient au
## calme et repart de zéro (une annonce en cours est annulée).
class Drill extends RefCounted:
	enum Phase { IDLE, WINDUP }
	var windup := 1.2
	var interval := 1.5
	var phase := Phase.IDLE
	var _t := 0.0

	func _init(cfg: Dictionary = {}) -> void:
		windup = float(cfg.get("windup", windup))
		interval = float(cfg.get("interval", interval))

	func step(delta: float, active: bool) -> String:
		if not active:
			phase = Phase.IDLE
			_t = 0.0
			return ""
		_t += delta
		if phase == Phase.IDLE and _t >= interval:
			phase = Phase.WINDUP
			_t = 0.0
			return "announce"
		if phase == Phase.WINDUP and _t >= windup:
			phase = Phase.IDLE
			_t = 0.0
			return "strike"
		return ""
