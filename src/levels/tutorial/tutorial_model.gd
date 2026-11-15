extends RefCounted
## Checklist du tutoriel (GDD Tutoriel & accessibilité R1, `assets/data/tutorial.json`) : logique pure, testable.
## Les mêmes actions pour tous les héros ; changer de héros repart d'une checklist vide (`reset`).
## Exemple :
##   var m := TutorialModel.new(GameData.get_domain("tutorial"))
##   m.record("move", 1.5)       # mètres parcourus
##   m.record("jumped")          # renvoie true quand l'action vient d'être réussie
##   m.is_complete()

## Événements reconnus (signaux du héros et du mannequin, traduits par la scène du tutoriel).
const EVENTS := ["move", "jumped", "dashed", "dummy_hit", "combo_finisher", "skill_used", "ultimate_used"]

var goals: Array[Dictionary] = []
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


## Repart de zéro (changement de héros).
func reset() -> void:
	_progress.clear()
	_done.clear()


## Lignes affichées : « ✓ » ou « ○ » puis le libellé (traduit par `translate`, ex. `tr`).
func lines(translate: Callable) -> Array[String]:
	var out: Array[String] = []
	for g: Dictionary in goals:
		var mark := "✓" if is_done(str(g.get("id", ""))) else "○"
		out.append("%s  %s" % [mark, str(translate.call(str(g.get("label", ""))))])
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
