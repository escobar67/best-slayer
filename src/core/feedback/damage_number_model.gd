extends RefCounted
## Chiffres de dégâts — logique pure (GDD Feedback & juice R2, R5).
##   - couleur par type : blanc physique, orange feu, bleu foudre, violet faille ; jaune + « ! » en critique ;
##     gris si fortement réduit (armure, bouclier : dégâts finaux < reduced_ratio × dégâts bruts) ;
##   - regroupement : plusieurs coups sur la même cible en moins de `window_s` s'additionnent dans un seul chiffre ;
##     un chiffre ne regroupe pas plus de `max_span_s` secondes de coups (0 : sans limite), sinon une cible frappée sans
##     pause (boss en coop) gardait un seul chiffre qui grossissait sans fin (retour du test coop du 2026-12-03) ;
##   - empilement (audit point 35, 2026-12-04) : un coup qui arrive moins de `stack_s` secondes après le PREMIER coup du
##     chiffre s'y ajoute aussi, même après une pause plus longue que `window_s` (cadence d'attaque de 0,3 s) : on
##     fusionne au lieu de faire naître un second chiffre que le placement poussait loin de sa cible. 0 = sans effet.
##
## Exemple :
##   var m := DamageNumberModel.new(0.25)
##   m.add(cible_id, 1.00, 12.0)  # -> {"merge": false, "total": 12, "hits": 1}
##   m.add(cible_id, 1.10, 8.0)   # -> {"merge": true,  "total": 20, "hits": 2}

const DEFAULT_COLORS := {
	"physique": "#FFFFFF", "feu": "#FF8A1F", "foudre": "#3FA8FF", "faille": "#9B4DFF",
	"crit": "#FFD933", "reduced": "#9AA0A6",
}

var window_s := 0.25
## Durée maximale (s) entre le premier coup d'un chiffre et un coup qui s'y ajoute ; 0 = sans limite.
var max_span_s := 0.0
## Fenêtre d'empilement (s), comptée depuis le premier coup du chiffre ; 0 = seule `window_s` compte.
var stack_s := 0.0
## target_id -> {"total": float, "hits": int, "last": float, "first": float, "crit": bool}
var _open := {}


func _init(window := 0.25, max_span := 0.0, stack := 0.0) -> void:
	window_s = window
	max_span_s = max_span
	stack_s = stack


## Enregistre un coup ; renvoie {"merge": bool, "total": float, "hits": int, "crit": bool}.
## « merge » = vrai si le coup s'ajoute au chiffre déjà affiché de cette cible.
func add(target_id: int, now_s: float, amount: float, crit := false) -> Dictionary:
	var e: Dictionary = _open.get(target_id, {})
	if not e.is_empty() and _open_for(e, now_s) \
			and (max_span_s <= 0.0 or now_s - float(e["first"]) < max_span_s):
		e["total"] = float(e["total"]) + amount
		e["hits"] = int(e["hits"]) + 1
		e["last"] = now_s
		e["crit"] = bool(e["crit"]) or crit
		return {"merge": true, "total": e["total"], "hits": e["hits"], "crit": e["crit"]}
	_open[target_id] = {"total": amount, "hits": 1, "last": now_s, "first": now_s, "crit": crit}
	return {"merge": false, "total": amount, "hits": 1, "crit": crit}


## Plafond du nombre de chiffres visibles (audit AAA 2026-12-09, constat 11 : « 36 12 36 48 30 » au centre de l'écran).
## `live` = montants des chiffres encore à l'écran, `amount` = le nouveau, `max_count` = plafond (0 : sans plafond).
## Renvoie -1 s'il reste de la place ; l'index du plus petit chiffre de `live` s'il doit céder sa place au nouveau,
## plus gros ; -2 si le nouveau ne dépasse aucun chiffre affiché : il n'apparaît pas (à égalité, l'ancien reste).
##   cap_slot([10.0, 30.0], 50.0, 2)  # -> 0 (le 10 cède sa place)
##   cap_slot([10.0, 30.0], 5.0, 2)   # -> -2
static func cap_slot(live: Array, amount: float, max_count: int) -> int:
	if max_count <= 0 or live.size() < max_count:
		return -1
	var smallest := 0
	for i in live.size():
		if float(live[i]) < float(live[smallest]):
			smallest = i
	return smallest if amount > float(live[smallest]) else -2


## Oublie les chiffres fermés (appel périodique, évite la croissance du dictionnaire).
func prune(now_s: float) -> void:
	for id in _open.keys():
		if not _open_for(_open[id], now_s):
			_open.erase(id)


## Vrai si le chiffre `e` accepte encore un coup à `now_s` : moins de `window_s` depuis le dernier coup, ou moins de
## `stack_s` depuis le premier (empilement).
func _open_for(e: Dictionary, now_s: float) -> bool:
	return now_s - float(e["last"]) < window_s or now_s - float(e["first"]) < stack_s


func open_count() -> int:
	return _open.size()


## Dégâts bruts avant résistance et armure (mêmes étapes que CombatMath F1).
static func raw_damage(base: float, damage_stat: float, crit: bool, crit_damage: float) -> float:
	return base * damage_stat * (crit_damage if crit else 1.0)


## Vrai si les dégâts finaux sont « fortement réduits » (< ratio × bruts).
static func is_reduced(final: float, raw: float, ratio := 0.5) -> bool:
	return raw > 0.0 and final < raw * ratio


## Couleur d'un chiffre. Priorité : critique > réduit > type. `colors` = feedback.json → numbers.colors.
static func color_for(type: String, crit: bool, reduced: bool, colors: Dictionary = {}) -> Color:
	var key := "crit" if crit else ("reduced" if reduced else type)
	var hex := str(colors.get(key, DEFAULT_COLORS.get(key, DEFAULT_COLORS["physique"])))
	return Color.html(hex)


## Texte affiché : « 22 », critique « 44! ».
static func text_for(total: float, crit: bool) -> String:
	return ("%d!" if crit else "%d") % roundi(total)
