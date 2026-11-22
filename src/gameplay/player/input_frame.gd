extends RefCounted
## Paquet d'entrées d'un tick (ADR-0010) : tout ce que la simulation du héros a le droit de savoir des entrées.
## Produit par LocalInput (héros local) ou reçu du réseau / d'un rejeu. Sérialisable.

const JUMP := 1
const DASH := 2
const ATTACK := 4
const SKILL := 8
const ULTIMATE := 16
## Interagir (Autel, Marchand, Faille : plan multijoueur E06b). Lu par le point d'intérêt où se tient le héros, dans la
## trame de CE héros : c'est toujours le joueur qui appuie qui déclenche, pour son emplacement. Les bots ne l'envoient pas.
const INTERACT := 32

var tick := 0
## Direction voulue (x = droite, y = arrière), longueur ≤ 1
var move := Vector2.ZERO
## Lacet de la caméra (radians) : sert à orienter le déplacement
var yaw := 0.0
## Fronts montants des boutons (bits JUMP…INTERACT)
var buttons := 0
## Boutons tenus enfoncés à ce tick (mêmes bits) : clics maintenus des combos chargés (2026-11-14)
var held := 0
## Tick d'origine d'une trame renumérotée par le serveur (`MatchServer.sanitize_frame`) : le compteur de l'invité, renvoyé
## dans l'accusé de prédiction (plan multijoueur E19). −1 : trame locale. Hors paquet réseau et hors `to_dict`.
var origin := -1


static func make(p_tick: int, p_move: Vector2, p_yaw: float, p_buttons: int, p_held := 0) -> RefCounted:
	var f: RefCounted = load("res://src/gameplay/player/input_frame.gd").new()
	f.tick = p_tick
	f.move = p_move.limit_length(1.0)
	f.yaw = p_yaw
	f.buttons = p_buttons
	f.held = p_held
	return f


func has(button: int) -> bool:
	return buttons & button != 0


## Vrai si `button` est tenu enfoncé à ce tick.
func is_held(button: int) -> bool:
	return held & button != 0


func to_dict() -> Dictionary:
	return {"t": tick, "mx": move.x, "my": move.y, "yaw": yaw, "b": buttons, "h": held}


static func from_dict(d: Dictionary) -> RefCounted:
	return make(int(d.get("t", 0)), Vector2(float(d.get("mx", 0.0)), float(d.get("my", 0.0))),
		float(d.get("yaw", 0.0)), int(d.get("b", 0)), int(d.get("h", 0)))
