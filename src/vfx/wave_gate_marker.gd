extends Node3D
## Porte de vague à l'écran (GDD Vagues & apparitions R9b, 2026-12-02) : arche lumineuse dressée au bord de l'arène,
## tournée vers le centre, voile qui la remplit et chevrons au sol qui défilent vers l'intérieur (« ils sortent d'ici,
## ils viennent vers toi »). Doublon de forme du code couleur : une porte et des flèches, jamais une colonne (les
## balises d'événement) ni un disque (les télégraphes).
##
## Trois temps, pilotés par WaveManager : `announce()` pendant la pause qui précède la vague (vif, pulsé), `open()`
## pendant la vague tant que la file d'apparition n'est pas vide (plus discret), `close()` (fondu puis libération).
## Présentation seulement : aucun hasard, aucun état de partie ; le nœud est dans le groupe `wave_gate` (flèches du
## HUD, `hud_gates.gd`). Réglages : `arena_waves.json > gates > look`.
##
## Son jumeau de chaque temps (2026-12-02) : `announce()` joue `gate_announce` (tambour de guerre et pierre, P1 :
## audible hors champ, il dit d'où vient la vague), `open()` joue `gate_open` (herse qui claque), à la position de la
## porte. Une seule fois par temps, chez l'hôte comme chez l'invité (`WaveManager.mirror_gates` passe par les mêmes
## appels). Événements nommés par `look.sound_announce` et `look.sound_open` (absent ou vide = muet), réglés dans
## `audio.json`.

const GATE_SHADER := preload("res://assets/shaders/fx_wave_gate.gdshader")
const FxPortal := preload("res://src/vfx/aaa/fx_portal.gd")

## Réglages d'aspect (`gates.look`) : width, height, frame, chevrons, chevron_size, chevron_gap, energy_announce,
## energy_open, fade, light_energy, light_range, stone, stone_color, ground_reach, stone_hidden (vrai quand la carte a des portails bâtis : pas d'encadrement de pierre qui apparaît).
var look := {}
var color := Color(0.88, 0.2, 0.12)
## Vrai pendant l'annonce (avant la vague) : les flèches du HUD ne montrent que ces portes-là et la vague en cours.
var announcing := false

var _frame_mat: ShaderMaterial
var _veil_mat: ShaderMaterial
## Déchirure (`look.style` = "tear", avis extérieur du 2026-12-05) : fente verticale qui s'ouvre en `look.open_time` s,
## à la place de l'arche et du voile. `_open` va de 0 (fermée) à 1 (ouverte). Depuis le 2026-12-10 (audit AAA, constat
## 16, « trop primaire ») : portail en couches `fx_portal.gd` (fissure qui se déchire, lisière incandescente,
## distorsion, aspiration, éclairs, sol fendu, lumière qui pulse, flash et gerbe à chaque ennemi qui sort, implosion à
## la fermeture), réglé par `look.fx`.
var _tear: Node3D
var _tear_energy := 0.0
var _open := 0.0
var _ground_mat: ShaderMaterial
## Sons demandés par la porte, dans l'ordre (`gate_announce`, `gate_open`). Sert aux tests seulement : le service
## Audio est muet sans écran, cette liste prouve quel son part et combien de fois.
var played: PackedStringArray = []
## Encadrement de pierre (matière du décor, éclairée) : la porte a une épaisseur et une matière, le rouge ne tient que
## l'arête intérieure (relecture DA du 2026-12-02 : « tube rouge plat, rendu de prototype »).
var _stone_mat: StandardMaterial3D
var _chevrons: Array[MeshInstance3D] = []
var _light: OmniLight3D
var _energy := 0.0
var _target := 0.0
var _time := 0.0
var _closing := false


## Construit la porte au point `pos` (au sol), tournée vers `face_to` (le centre de l'arène).
func setup(pos: Vector3, face_to: Vector3, gate_color: Color, look_cfg: Dictionary) -> void:
	look = look_cfg
	color = gate_color
	position = Vector3(pos.x, 0.0, pos.z)
	var inward := Vector3(face_to.x - pos.x, 0.0, face_to.z - pos.z)
	if inward.length() > 0.01:
		# -Z local vers le centre : les chevrons avancent sur -Z, l'arche est dans le plan XY
		rotation.y = atan2(-inward.x, -inward.z)
	# échelle de la porte (`gates.look.scale`, 0,7 depuis le 2026-12-05) : mesures et lueur au sol en repère local
	scale = Vector3.ONE * maxf(float(look.get("scale", 1.0)), 0.1)
	add_to_group(&"wave_gate")
	_build()


func _build() -> void:
	var width := float(look.get("width", 3.6))
	var height := float(look.get("height", 4.6))
	var frame := float(look.get("frame", 0.24))
	var stone := float(look.get("stone", 0.7))
	_frame_mat = _gate_material(0, height)
	_veil_mat = _gate_material(1, height)
	_ground_mat = _gate_material(2, height)
	_stone_mat = StandardMaterial3D.new()
	_stone_mat.albedo_color = Color(str(look.get("stone_color", "#3a4048")))
	_stone_mat.roughness = 0.9
	_stone_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	_stone_mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	var tear := is_tear()
	if tear:
		_build_tear()
		return
	# Porte bâtie dans le décor (`wave_gate_portal.gd`, 2026-12-03) : la pierre est déjà là, pas d'encadrement fantôme
	if not tear and not bool(look.get("stone_hidden", false)):
		var stone_arch := MeshInstance3D.new()
		stone_arch.name = "Stone"
		stone_arch.mesh = _arch_mesh(width + stone, height + stone * 0.5, stone)
		stone_arch.material_override = _stone_mat
		stone_arch.position.z = 0.06   # juste derrière l'arête rouge
		stone_arch.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(stone_arch)
	if not tear:
		var arch := MeshInstance3D.new()
		arch.name = "Arch"
		arch.mesh = _arch_mesh(width, height, frame)
		arch.material_override = _frame_mat
		arch.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(arch)
	# lueur au sol devant la porte : dégradé doux sans bord (un télégraphe, lui, a un bord net)
	var ground := MeshInstance3D.new()
	ground.name = "GroundGlow"
	var plane := PlaneMesh.new()
	var reach := float(look.get("ground_reach", 4.0))
	plane.size = Vector2(width * 1.3, reach)
	ground.mesh = plane
	ground.material_override = _ground_mat
	ground.position = Vector3(0.0, 0.03, -reach * 0.5)
	ground.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(ground)
	if not tear:
		var veil := MeshInstance3D.new()
		veil.name = "Veil"
		veil.mesh = _veil_mesh(width - frame, height - frame)
		veil.material_override = _veil_mat
		veil.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(veil)
	# lueur rouge au pied de la porte : elle éclaire le sol et les murs proches et accroche l'œil de loin
	_light = OmniLight3D.new()
	_light.name = "Glow"
	_light.light_color = color
	_light.omni_range = float(look.get("light_range", 7.0))
	_light.shadow_enabled = false
	_light.position = Vector3(0.0, 1.2, -0.8)
	add_child(_light)
	var size := float(look.get("chevron_size", 1.3))
	var gap := float(look.get("chevron_gap", 1.5))
	for i in int(look.get("chevrons", 3)):
		var chev := MeshInstance3D.new()
		chev.name = "Chevron%d" % i
		chev.mesh = _chevron_mesh(size, size * 0.26)
		var mat := StandardMaterial3D.new()
		mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		mat.cull_mode = BaseMaterial3D.CULL_DISABLED
		mat.albedo_color = Color(color, 0.0)
		chev.material_override = mat
		chev.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		chev.position = Vector3(0.0, 0.04, -(1.2 + i * gap))
		add_child(chev)
		_chevrons.append(chev)
	_apply()


## Déchirure : le portail en couches remplace l'arche, le voile, la lueur au sol et les chevrons (ses veines au sol
## portent vers le centre de l'arène). Mesures de `look` (tear_height, tear_width × tear_open, tear_lift) reprises dans
## `look.fx` si elles n'y sont pas.
func _build_tear() -> void:
	var fx_cfg: Dictionary = (look.get("fx", {}) as Dictionary).duplicate() if look.get("fx") is Dictionary else {}
	if not fx_cfg.has("length"):
		fx_cfg["length"] = float(look.get("tear_height", 4.0))
	if not fx_cfg.has("half_width"):
		fx_cfg["half_width"] = float(look.get("tear_width", 2.5)) * float(look.get("tear_open", 0.34)) * 0.5
	if not fx_cfg.has("lift"):
		fx_cfg["lift"] = float(look.get("tear_lift", 0.15))
	var fx := FxPortal.new()
	fx.configure(fx_cfg, color, FxPortal.SHAPE_TEAR)
	fx.name = "Tear"
	fx.watch_spawns = true
	add_child(fx)
	_tear = fx


## Vrai si la porte est une déchirure (`look.style` = "tear") plutôt qu'une arche.
func is_tear() -> bool:
	return str(look.get("style", "arch")) == "tear"


## Ouverture de la déchirure, de 0 (fermée) à 1 (ouverte) ; toujours 1 pour une arche.
func opening() -> float:
	return _open if is_tear() else 1.0


## Pendant la pause qui précède la vague : la porte s'allume, vive et pulsée. `with_sound` faux : porte tirée au
## moment même où la vague part (reprise d'une partie suspendue qui saute la pause), `open()` suit et joue seul.
func announce(with_sound := true) -> void:
	if announcing and not _closing:
		return   # déjà annoncée : pas de second son
	announcing = true
	_closing = false
	_target = float(look.get("energy_announce", 1.0))
	if with_sound:
		_play(str(look.get("sound_announce", "")))


## Pendant la vague : la porte reste ouverte, plus discrète, tant que des ennemis doivent en sortir.
func open() -> void:
	var was_open := not announcing and not _closing and _target > 0.0
	announcing = false
	_closing = false
	_target = float(look.get("energy_open", 0.55))
	if not was_open:
		_play(str(look.get("sound_open", "")))


## Fermeture : fondu puis libération du nœud.
func close() -> void:
	announcing = false
	_closing = true
	_target = 0.0
	remove_from_group(&"wave_gate")


## Son du temps qui commence, à la position de la porte (présentation seulement ; `Audio` est muet sans écran).
func _play(event_id: String) -> void:
	if event_id == "":
		return
	played.append(event_id)
	var audio := get_node_or_null(^"/root/Audio")
	if audio != null:
		audio.call("play", event_id, global_position if is_inside_tree() else position)


## Couleur de la porte (vague de Faille : violet), appliquée aux trois éléments.
func set_color(c: Color) -> void:
	color = c
	_frame_mat.set_shader_parameter("color", Color(c, 1.0))
	_veil_mat.set_shader_parameter("color", Color(c, 1.0))
	_ground_mat.set_shader_parameter("color", Color(c, 1.0))
	if _tear != null:
		_tear.call("set_color", c)
	if _light != null:
		_light.light_color = c


func _process(delta: float) -> void:
	_time += delta
	var fade := maxf(float(look.get("fade", 0.35)), 0.01)
	_energy = move_toward(_energy, _target, delta / fade * maxf(float(look.get("energy_announce", 1.0)), 0.01))
	if is_tear():
		# s'ouvre en open_time s, se referme en close_time s (la lueur s'éteint avec elle)
		var goal := 0.0 if _closing else 1.0
		var t := float(look.get("close_time", 0.5)) if _closing else float(look.get("open_time", 1.0))
		_open = move_toward(_open, goal, delta / maxf(t, 0.01))
	_apply()
	if is_tear():
		# énergie de la fente : pleine pendant l'annonce, `look.fx.energy_open` pendant la vague, suit la fermeture
		var fx_cfg: Dictionary = look.get("fx", {}) if look.get("fx") is Dictionary else {}
		var goal_e := _open if _closing else (1.0 if announcing else float(fx_cfg.get("energy_open", 0.85)))
		_tear_energy = goal_e if _closing else move_toward(_tear_energy, goal_e, delta * 2.0)
		_tear.call("drive", _open, _tear_energy)
		if _closing and _open <= 0.0 and bool(_tear.call("finished")):
			queue_free()
		return
	if _closing and _energy <= 0.0:
		queue_free()


func _apply() -> void:
	if _tear != null:
		return
	_frame_mat.set_shader_parameter("energy", _energy)
	_veil_mat.set_shader_parameter("energy", _energy)
	_ground_mat.set_shader_parameter("energy", _energy)
	_stone_mat.albedo_color.a = clampf(_energy * 1.6, 0.0, 1.0)   # la pierre apparaît plus vite que la lueur
	_light.light_energy = float(look.get("light_energy", 2.0)) * _energy
	_light.visible = _energy > 0.01
	# chevrons : une vague de lumière qui part de la porte et avance vers l'arène
	var n := _chevrons.size()
	for i in n:
		var phase := fposmod(_time * 1.6 - float(i) / maxf(n, 1), 1.0)
		var a := (0.3 + 0.7 * pow(1.0 - phase, 2.0)) * clampf(_energy, 0.0, 1.0)
		(_chevrons[i].material_override as StandardMaterial3D).albedo_color = Color(color, a * 0.85)


## `part` : 0 = arête rouge de l'arche, 1 = voile, 2 = lueur au sol (voir fx_wave_gate.gdshader).
func _gate_material(part: int, height: float) -> ShaderMaterial:
	var mat := ShaderMaterial.new()
	mat.shader = GATE_SHADER
	mat.set_shader_parameter("color", Color(color, 1.0))
	mat.set_shader_parameter("height", height)
	mat.set_shader_parameter("part", part)
	mat.set_shader_parameter("reach", float(look.get("ground_reach", 4.0)))
	mat.set_shader_parameter("energy", 0.0)
	return mat


## Arche en ruban plat (plan XY local) : deux montants verticaux et un arc en plein cintre, largeur de bande `frame`.
static func _arch_mesh(width: float, height: float, frame: float) -> ArrayMesh:
	var half := width * 0.5
	var spring := height - half                 # naissance de l'arc
	var path: Array[Vector2] = [Vector2(-half, 0.0), Vector2(-half, spring)]
	var steps := 16
	for k in range(1, steps):
		var ang := PI - PI * k / steps
		path.append(Vector2(cos(ang) * half, spring + sin(ang) * half))
	path.append(Vector2(half, spring))
	path.append(Vector2(half, 0.0))
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in path.size() - 1:
		var a := path[i]
		var b := path[i + 1]
		var n := (b - a).normalized().orthogonal() * frame * 0.5
		var quad := [a - n, b - n, b + n, a + n]
		for idx: int in [0, 1, 2, 0, 2, 3]:
			var p: Vector2 = quad[idx]
			st.add_vertex(Vector3(p.x, maxf(p.y, 0.0), 0.0))
	return st.commit()


## Voile : l'intérieur de l'arche (rectangle + demi-disque), en éventail depuis le pied.
static func _veil_mesh(width: float, height: float) -> ArrayMesh:
	var half := width * 0.5
	var spring := height - half
	var outline: Array[Vector2] = [Vector2(-half, 0.0), Vector2(-half, spring)]
	var steps := 16
	for k in range(1, steps):
		var ang := PI - PI * k / steps
		outline.append(Vector2(cos(ang) * half, spring + sin(ang) * half))
	outline.append(Vector2(half, spring))
	outline.append(Vector2(half, 0.0))
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var center := Vector2(0.0, 0.0)
	for i in outline.size() - 1:
		for p: Vector2 in [center, outline[i], outline[i + 1]]:
			st.add_vertex(Vector3(p.x, p.y, 0.0))
	return st.commit()


## Chevron au sol (plan XZ local) pointant vers -Z : un V de largeur `size`, bras d'épaisseur `arm`.
static func _chevron_mesh(size: float, arm: float) -> ArrayMesh:
	var h := size * 0.5
	var tip := Vector2(0.0, -h * 0.8)
	var outer := [Vector2(-h, h * 0.4), tip, Vector2(h, h * 0.4)]
	var inner := [Vector2(-h, h * 0.4 + arm * 1.4), tip + Vector2(0.0, arm * 1.6), Vector2(h, h * 0.4 + arm * 1.4)]
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for i in 2:
		var q := [outer[i], outer[i + 1], inner[i + 1], inner[i]]
		for idx: int in [0, 1, 2, 0, 2, 3]:
			var p: Vector2 = q[idx]
			st.add_vertex(Vector3(p.x, 0.0, p.y))
	return st.commit()
