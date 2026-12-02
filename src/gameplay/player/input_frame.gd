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
## Visée (viseur fixe, décision de Juan David du 2026-12-02) : direction du point visé par le centre de l'écran, vue
## depuis la poitrine du héros (parallaxe de la caméra à l'épaule corrigée). Lacet en radians (même convention que
## `yaw`) et tangage en radians (positif = vers le haut). Sans visée (bots, rejeux, anciennes trames) : `aim_yaw` vaut NAN
## et `aim_pitch` 0 ; le héros vise alors comme avant, à l'horizontale dans l'axe de son pivot de caméra.
var aim_yaw := NAN
var aim_pitch := 0.0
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


## Pose la visée de la trame (voir `aim_yaw`, `aim_pitch`) et la renvoie.
func with_aim(p_aim_yaw: float, p_aim_pitch: float) -> RefCounted:
	aim_yaw = p_aim_yaw
	aim_pitch = p_aim_pitch
	return self


## Vrai si la trame porte une visée (viseur fixe) ; faux pour une trame de bot ou de rejeu.
func has_aim() -> bool:
	return is_finite(aim_yaw)


func has(button: int) -> bool:
	return buttons & button != 0


## Vrai si `button` est tenu enfoncé à ce tick.
func is_held(button: int) -> bool:
	return held & button != 0


func to_dict() -> Dictionary:
	var d := {"t": tick, "mx": move.x, "my": move.y, "yaw": yaw, "b": buttons, "h": held}
	if has_aim():
		d["ay"] = aim_yaw
		d["ap"] = aim_pitch
	return d


static func from_dict(d: Dictionary) -> RefCounted:
	var f: RefCounted = make(int(d.get("t", 0)), Vector2(float(d.get("mx", 0.0)), float(d.get("my", 0.0))),
		float(d.get("yaw", 0.0)), int(d.get("b", 0)), int(d.get("h", 0)))
	return f.call("with_aim", float(d.get("ay", NAN)), float(d.get("ap", 0.0)))
