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
## Vrai chez l'invité réseau (`mirror`) : l'état vient de l'hôte, aucun décompte local.
var mirrored := false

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


## Nom du nœud des marques du Fantassin de l'emplacement `slot` sur un ennemi : « RustMarks » pour le joueur 1 (et hors
## partie), « RustMarks<emplacement> » sinon. Seule source de ce nom : le héros qui pose (`player.gd`), l'hôte qui les
## relève pour un invité (`mark_mirror.gd`) et les tests le lisent ici.
static func node_name_for(slot: int) -> String:
	return "RustMarks" if slot <= 1 else "RustMarks%d" % slot


## Pose sur `enemy` le nœud de marques `label_name` du Fantassin de l'emplacement `slot` (affiché si `visible_here`),
## juste au-dessus de sa barre de vie, et le renvoie. Utilisé par le héros (`player.gd > _rust_label`) et, chez
## l'invité réseau, par le miroir des marques (`replica_world.gd > show_marks`).
## Exemple : `RustMarks.attach(enemy, RustMarks.node_name_for(2), 2, true, 4.0)`.
static func attach(enemy: Node3D, label_name: String, slot: int, visible_here: bool, mark_duration: float) -> Label3D:
	var label: Label3D = (load("res://src/gameplay/player/rust_marks.gd") as GDScript).new()
	label.name = label_name
	label.set("owner_slot", slot)
	label.set("shown", visible_here)
	label.set("duration", mark_duration)
	var bar := enemy.get_node_or_null("HealthBar3D") as Node3D
	label.position = Vector3(0.0, (bar.position.y if bar else 2.0) + 0.2, 0.0)
	enemy.add_child(label)
	return label


## Invité réseau (plan multijoueur, 2026-11-22) : recopie l'état tenu par l'hôte (`posées`, `plafond`, `seuil`
## d'éclat). L'hôte fait tomber les marques ; ici, plus de décompte local (il les ferait tomber trop tôt quand un coup
## les rafraîchit sans en changer le nombre).
func mirror(marks: int, limit: int, burst_threshold: int) -> void:
	mirrored = true
	set_physics_process(false)
	state.set("max_marks", maxi(limit, 1))
	state.set("burst_at", burst_threshold if burst_threshold > 0 else maxi(limit, 1))
	state.set("count", clampi(marks, 0, maxi(limit, 1)))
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
	if mirrored:
		return
	if bool(state.call("tick", delta)):
		_refresh()


func _refresh() -> void:
	text = "◆".repeat(count) + "◇".repeat(maxi(max_marks - count, 0))
	# Marques au complet : la prochaine lame déclenche l'éclat de ferraille, le signe passe au blanc chaud
	modulate = Color(1.0, 0.85, 0.55) if count >= burst_at else Color(1.0, 0.55, 0.15)
	visible = shown and count > 0
