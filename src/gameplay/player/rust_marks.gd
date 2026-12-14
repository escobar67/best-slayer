extends Label3D
## Marques d'Emprise posées par le combo du Fantassin Consumé (passif « Emprise », ex-« Rouille mordante » ; les
## noms internes `rust_*` sont gardés pour ne casser ni les données ni le réseau).
## Affichées au-dessus de l'ennemi en losanges compacts (◆ posée, ◇ libre) pour ne pas recouvrir les chiffres de
## dégâts des ennemis voisins ; disparaissent après `duration` secondes sans nouveau coup.
## Depuis le 2026-11-25, l'ennemi marqué porte aussi l'Emprise sur le corps : fissures d'énergie turquoise qui
## s'étendent avec les marques et brume froide sur sa silhouette (surcouche `material_overlay`, shader
## `fx_emprise_overlay`, seulement chez le joueur qui voit ces marques). Présentation seulement (ADR-0005).
## Plan multijoueur E07 (GDD Héros & compétences CA-12) : un nœud PAR FANTASSIN sur l'ennemi (`player.gd >
## _rust_label`), l'état dans `state` (`rust_mark_state.gd`, logique pure) ; seules les marques du héros local sont
## affichées (`shown`), chacun ne voit que les siennes.

const RustMarkState := preload("res://src/gameplay/player/rust_mark_state.gd")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const OVERLAY_SHADER := preload("res://assets/shaders/fx_emprise_overlay.gdshader")
const NOISE_TEX := preload("res://assets/vfx/textures/fx_noise.png")
const HeroReadability := preload("res://src/vfx/hero_readability.gd")
## Taille d'un pixel de police des losanges (m) avant plafond.
const BASE_PIXEL_SIZE := 0.01
## Couleur du signe : turquoise de l'Emprise ; blanc froid quand la prochaine lame la fera éclater
const SIGN_COLOR := Color(0.3, 0.95, 0.88)
const SIGN_FULL := Color(0.85, 1.0, 1.0)

## État des marques du Fantassin propriétaire (compté au tick de simulation).
var state: RefCounted = RustMarkState.new()
## Emplacement du Fantassin qui a posé ces marques (0 = hors partie : tests, hub).
var owner_slot := 0
## Faux pour les marques d'un autre joueur que le joueur local : l'état vit, rien n'est affiché.
var shown := true
## Vrai chez l'invité réseau (`mirror`) : l'état vient de l'hôte, aucun décompte local.
var mirrored := false

## Surcouche de fissures posée sur les maillages de l'ennemi (une par ennemi marqué), et ces maillages
var _overlay: ShaderMaterial
var _overlay_meshes: Array[GeometryInstance3D] = []
var _overlay_amount := 0.0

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
	pixel_size = BASE_PIXEL_SIZE
	font_size = 24
	outline_size = 8
	modulate = SIGN_COLOR
	_refresh()


func _exit_tree() -> void:
	_clear_overlay()


## Audit AAA 2026-12-09 (constats 3 et 11) : les losanges d'un ennemi au premier plan ne remplissent plus l'écran
## devant le héros ; leur hauteur à l'écran est plafonnée par `feedback.json > hero_readability > marks_max_height_px`
## (px pour 1080 px de haut, 0 = sans plafond), comme les chiffres de dégâts. Présentation seulement.
func _process(_delta: float) -> void:
	if not visible or not is_inside_tree():
		return
	var cam := get_viewport().get_camera_3d() if get_viewport() != null else null
	if cam == null or cam.is_position_behind(global_position):
		return
	var fb := get_node_or_null(^"/root/Feedback")
	if fb == null:
		return
	var hr: Variant = (fb.get("cfg") as Dictionary).get("hero_readability", {})
	var cap := float((hr as Dictionary).get("marks_max_height_px", 0.0)) if hr is Dictionary else 0.0
	pixel_size = fb.capped_pixel_size(BASE_PIXEL_SIZE, font_size,
		HeroReadability.pixels_per_meter(cam, global_position), cam.get_viewport().get_visible_rect().size.y, cap)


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
	# Marques au complet : la prochaine lame fait éclater l'Emprise, le signe passe au blanc froid
	modulate = SIGN_FULL if count >= burst_at else SIGN_COLOR
	visible = shown and count > 0
	_update_overlay()


## Fissures de l'Emprise sur le corps de l'ennemi : posées à la première marque, étendues à chaque marque, retirées
## quand les marques tombent ou sont arrachées. Rien chez un autre joueur, ni en rendu « Classique ».
func _update_overlay() -> void:
	var enemy := get_parent() as Node3D
	if not (shown and count > 0 and enemy != null and is_inside_tree() and FantassinFx.enabled(self)):
		_clear_overlay()
		return
	var e: Dictionary = FantassinFx.cfg().get("emprise", {})
	if _overlay == null:
		_overlay = ShaderMaterial.new()
		_overlay.shader = OVERLAY_SHADER
		_overlay.set_shader_parameter("noise_tex", NOISE_TEX)
		_overlay.set_shader_parameter("crack_scale", float(e.get("overlay_crack_scale", 0.45)))
		_overlay.set_shader_parameter("vein_width", float(e.get("overlay_vein_width", 0.12)))
		_overlay.set_shader_parameter("vein_energy", float(e.get("overlay_vein_energy", 2.0)))
		_overlay.set_shader_parameter("mist_strength", float(e.get("overlay_mist", 1.4)))
		_overlay.set_shader_parameter("halo_strength", float(e.get("overlay_halo", 0.3)))
		# Chaque ennemi a son propre dessin de fissures
		_overlay.set_shader_parameter("seed", fposmod(float(enemy.get_instance_id() % 1000) * 0.137, 10.0))
		_overlay_amount = 0.0
		var limit := int(e.get("overlay_max_meshes", 12))
		for n in enemy.find_children("*", "GeometryInstance3D", true, false):
			var g := n as GeometryInstance3D
			if _overlay_meshes.size() >= limit:
				break
			# Seulement le corps : ni les textes, ni la barre de vie, ni une surcouche déjà posée par autre chose
			if g is Label3D or g is SpriteBase3D or g.material_overlay != null or not (g is MeshInstance3D):
				continue
			if (g as MeshInstance3D).mesh == null or _under_ui(g, enemy):
				continue
			g.material_overlay = _overlay
			_overlay_meshes.append(g)
	_overlay.set_shader_parameter("full", 1.0 if count >= burst_at else 0.0)
	var target := clampf(float(count) / float(maxi(max_marks, 1)), 0.0, 1.0)
	if is_equal_approx(target, _overlay_amount):
		return
	# Les fissures gagnent du terrain en un éclair plutôt que d'apparaître d'un coup
	var from := _overlay_amount
	_overlay_amount = target
	var mat := _overlay
	create_tween().tween_method(func(v: float) -> void: mat.set_shader_parameter("amount", v), from, target, 0.12)


## Vrai si `node` est la barre de vie de l'ennemi ou se trouve dessous (la surcouche ne doit pas la colorer).
static func _under_ui(node: Node, enemy: Node) -> bool:
	var n := node
	while n != null and n != enemy:
		if n.name == &"HealthBar3D":
			return true
		n = n.get_parent()
	return false


func _clear_overlay() -> void:
	for g in _overlay_meshes:
		if is_instance_valid(g) and g.material_overlay == _overlay:
			g.material_overlay = null
	_overlay_meshes.clear()
	_overlay = null
	_overlay_amount = 0.0
