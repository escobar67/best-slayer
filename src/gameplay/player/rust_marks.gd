extends Label3D
## Marques de Rouille posées par le combo du Fantassin (passif « Rouille mordante »).
## Affichées au-dessus de l'ennemi en losanges compacts (◆ posée, ◇ libre) pour ne pas recouvrir les chiffres de
## dégâts des ennemis voisins ; disparaissent après `duration` secondes sans nouveau coup.
## Plan multijoueur E07 (GDD Héros & compétences CA-12) : un nœud PAR FANTASSIN sur l'ennemi (`player.gd >
## _rust_label`), l'état dans `state` (`rust_mark_state.gd`, logique pure) ; seules les marques du héros local sont
## affichées (`shown`), chacun ne voit que les siennes.

const RustMarkState := preload("res://src/gameplay/player/rust_mark_state.gd")

## État des marques du Fantassin propriétaire (compté au tick de simulation).
var state: RefCounted = RustMarkState.new()
## Emplacement du Fantassin qui a posé ces marques (0 = hors partie : tests, hub).
var owner_slot := 0
## Faux pour les marques d'un autre joueur que le joueur local : l'état vit, rien n'est affiché.
var shown := true

var count: int:
	get:
		return int(state.get("count"))
var max_marks: int:
	get:
		return int(state.get("max_marks"))
var duration: float:
	get:
		return float(state.get("duration"))
	set(value):
		state.set("duration", value)
## Nombre de marques à partir duquel la lame déclenche l'éclat de ferraille (le signe passe au blanc chaud).
var burst_at: int:
	get:
		return int(state.get("burst_at"))


func _ready() -> void:
	billboard = BaseMaterial3D.BILLBOARD_ENABLED
	no_depth_test = true
	pixel_size = 0.01
	font_size = 24
	outline_size = 8
	modulate = Color(1.0, 0.55, 0.15)
	_refresh()


func add_mark(limit: int, burst_threshold: int = -1) -> void:
	state.call("add_mark", limit, burst_threshold)
	_refresh()


func take_all() -> int:
	var n := int(state.call("take_all"))
	_refresh()
	return n


## Durée des marques comptée au tick de simulation (60 Hz), pas à l'image affichée (audit 2026-11-13) : l'arrachement
## par la lame en dépend, il ne doit pas changer avec la fréquence d'images.
func _physics_process(delta: float) -> void:
	if bool(state.call("tick", delta)):
		_refresh()


func _refresh() -> void:
	text = "◆".repeat(count) + "◇".repeat(maxi(max_marks - count, 0))
	# Marques au complet : la prochaine lame déclenche l'éclat de ferraille, le signe passe au blanc chaud
	modulate = Color(1.0, 0.85, 0.55) if count >= burst_at else Color(1.0, 0.55, 0.15)
	visible = shown and count > 0
