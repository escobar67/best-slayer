extends Node
## Présentation des coups du héros : épée d'énergie du Fantassin (lame, rallonge, pulsations), auras des armes du
## roster, sens des entailles et effets tracés à chaque coup (`show_sword_arc` : arcs, entailles, éclats, comète de
## Sévère, coups de pied de Demain-9). Présentation seulement (ADR-0005) : aucune règle de jeu ici ; les effets lisent
## l'état du coup en cours sur le héros (`_attack_dir`, `_combo_step`, `_special_kind`…), aux mêmes instants qu'avant.
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24). Le héros garde des relais
## fins (`_pulse_sword`, `_show_sword_arc`, `_sword_mesh`, `_sword_extension`) pour le kit, les tests et les outils.
##
## Exemple (fait par `player.gd`) :
##   var fx := HeroHitPresent.new(hero)   # dès la création du héros
##   hero.add_child(fx)                    # dans `_ready`
##   fx.fit_sword(model)                   # Fantassin ; `attach_weapon_auras(visual)` pour le roster
##   fx.play_slash(); fx.show_sword_arc()  # au départ du coup, puis au premier tick actif

const Fx := preload("res://src/core/fx.gd")
const ObsidianShard := preload("res://src/vfx/obsidian_shard.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const HeroLight := preload("res://src/vfx/hero_light.gd")
const ImpactSparks := preload("res://src/vfx/impact_sparks.gd")
const SwordArc := preload("res://src/vfx/sword_arc.gd")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const SevereFx := preload("res://src/vfx/severe_fx.gd")
const BrecheFx := preload("res://src/vfx/breche_fx.gd")
const DemainFx := preload("res://src/vfx/demain_fx.gd")
const BladeHeat := preload("res://src/vfx/blade_heat.gd")
const EnergyDraw := preload("res://src/vfx/energy_draw.gd")
const GroundScars := preload("res://src/vfx/ground_scars.gd")
const WeaponAura := preload("res://src/vfx/weapon_aura.gd")
const SWORD_MODEL := preload("res://assets/models/weapons/wpn_epee_fantassin.glb")
const ENERGY_BLADE_SHADER := preload("res://assets/shaders/energy_blade.gdshader")
## Énergie bleue de l'épée du Fantassin (trace des coups, aura de la lame)
const SWORD_ENERGY := Color(0.22, 0.72, 1.0)

## Le héros (`player.gd`) : fiche (`hero`), stats et état du coup en cours, lus à chaque appel.
var _h: CharacterBody3D
var _sword_energy: StandardMaterial3D
var _weapon_aura: ShaderMaterial
var _sword_pulse: Tween
var _sword_glow_rest := 0.7
## Lame d'acier de l'épée du Fantassin (null pour les autres héros).
var sword_mesh: MeshInstance3D
## Rallonge d'énergie au bout de l'épée (augment et forge « Rallonge d'énergie »).
var sword_extension: MeshInstance3D
var _extension_aura: ShaderMaterial
## Largeur de la rallonge à sa base (repère de l'épée) : largeur de la lame là où sa pointe commence.
var _extension_width := 0.0
## Milieu de la lame (x local) là où la rallonge commence : elle y est posée, puis penche vers la pointe.
var _extension_base_x := 0.0
## Sens de l'entaille du coup en cours (1 ou −1, alterné à chaque coup du combo).
var _slash_side := 1.0
## Montée en puissance de la lame au fil du combo (Fantassin) ; null si coupée ou pour un autre héros.
var blade_heat: Node


func _init(host: CharacterBody3D = null) -> void:
	name = "HeroHitPresent"
	_h = host


## Remplace la lame du modèle animé par l'épée d'énergie (`wpn_epee_fantassin.glb`, même attache de main droite :
## +Y vers la pointe, poignée à l'origine), à l'échelle de `weapon.scale` (plus fine que le modèle source), avec un
## liseré et un reflet bleus, et la rallonge d'énergie qui suit `sword_reach_mult`.
## `weapon.model_blade` (2026-11-27, modèle v22) : garde l'épée du modèle animé (sa matière, à `model_glow_rest`) au
## lieu de la remplacer ; pulsations, aura et rallonge d'énergie restent les mêmes.
func fit_sword(model: Node) -> void:
	var weapon: Dictionary = _h.hero.get("weapon", {})
	var size: Array = weapon.get("scale", [1.0, 1.0, 1.0])
	var keep := bool(weapon.get("model_blade", false))
	_sword_glow_rest = float(weapon.get("model_glow_rest" if keep else "glow_rest", _sword_glow_rest))
	var source := SWORD_MODEL.instantiate()
	var blade := source.find_child("Epee", true, false) as MeshInstance3D
	if blade == null and source is MeshInstance3D:
		blade = source as MeshInstance3D
	for mi: MeshInstance3D in model.find_children("Epee*", "MeshInstance3D", true, false):
		if blade == null:
			break
		var base := mi.get_active_material(0) as StandardMaterial3D
		if not keep or base == null:
			mi.mesh = blade.mesh
			mi.scale = Vector3(float(size[0]), float(size[1]), float(size[2]))
			for surface in mi.get_surface_override_material_count():
				mi.set_surface_override_material(surface, null)
			base = blade.mesh.surface_get_material(0) as StandardMaterial3D
		_sword_energy = base.duplicate() as StandardMaterial3D
		_sword_energy.emission_energy_multiplier = _sword_glow_rest
		mi.set_surface_override_material(0, _sword_energy)
		_weapon_aura = WeaponAura.attach(mi, WeaponAura.BLADE)
		sword_mesh = mi
		# L'épée compte comme une partie du héros pour le contour et la silhouette (2026-11-23) : sans cela, elle
		# n'écrit pas le stencil du héros et la silhouette vue à travers les obstacles dessinait le bras par-dessus
		# la lame quand l'épée passait devant lui (« on voit à travers l'épée »).
		_h._model_mats.append(_sword_energy)
	source.free()
	var heat_cfg: Dictionary = FantassinFx.cfg().get("blade_heat", {})
	if sword_mesh != null and _sword_energy != null and bool(heat_cfg.get("enabled", false)):
		blade_heat = BladeHeat.new()
		blade_heat.name = "BladeHeat"
		add_child(blade_heat)
		blade_heat.call("setup", sword_mesh, _sword_energy, _weapon_aura, _sword_glow_rest, heat_cfg)
	update_sword_extension()
	if blade_heat != null:
		blade_heat.call("add_aura", _extension_aura)


## Rallonge d'énergie : lame de lumière fine qui prolonge la lame d'acier, d'autant plus longue que la portée du
## combo a augmenté (`sword_reach_mult`). Elle part de l'endroit où la pointe d'acier commence à s'effiler, avec la
## largeur et l'épaisseur de la lame à cet endroit, et s'effile jusqu'au nouveau bout : la silhouette de l'épée
## s'allonge, sans marche d'épaisseur (avant le 2026-11-14 : pyramide plus large que la pointe, « flèche »).
## Lame à pointe en biseau (épée du splash art, 2026-11-23) : la rallonge part du milieu de la lame à sa base et penche
## jusqu'à finir dans l'axe de la pointe d'acier (`lean` du shader), au lieu de sortir du milieu du biseau.
## Invisible sans bonus de portée. Présentation seulement.
func update_sword_extension() -> void:
	if sword_mesh == null or not is_instance_valid(sword_mesh):
		return
	var weapon: Dictionary = _h.hero.get("weapon", {})
	var reach_mult: float = _h.stat("sword_reach_mult") if _h.stat_block != null else 1.0
	var world_length := HeroKit.energy_extension_length(reach_mult, _h.attack_range,
		float(weapon.get("extension_per_reach", 0.45)))
	var box := sword_mesh.mesh.get_aabb()
	# borné sous la pointe : la rallonge garde une base posée sur l'acier (fondu d'entrée du shader)
	var base := lerpf(box.position.y, box.end.y, clampf(float(weapon.get("extension_from", 0.8)), 0.0, 0.98))
	if sword_extension == null:
		var section := _blade_section(sword_mesh.mesh, base, box.size.y * 0.02)
		sword_extension = MeshInstance3D.new()
		sword_extension.name = "RallongeEnergie"
		sword_extension.mesh = _energy_blade_mesh(section.y / maxf(section.x, 0.001))
		_extension_aura = ShaderMaterial.new()
		_extension_aura.shader = ENERGY_BLADE_SHADER
		_extension_aura.set_shader_parameter("color", SWORD_ENERGY)
		_extension_aura.set_meta("rest", 1.0)
		sword_extension.material_override = _extension_aura
		sword_extension.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		_extension_width = section.x * float(weapon.get("extension_width_ratio", 1.0))
		_extension_base_x = _blade_middle_x(sword_mesh.mesh, base, box.size.y * 0.02)
		var tip_x := _blade_middle_x(sword_mesh.mesh, box.end.y, box.size.y * 0.02)
		_extension_aura.set_shader_parameter("lean", (tip_x - _extension_base_x) / maxf(_extension_width, 0.001))
		sword_extension.extra_cull_margin = absf(tip_x - _extension_base_x)
		sword_mesh.add_child(sword_extension)
	var local_length := world_length / maxf(sword_mesh.global_basis.get_scale().y, 0.001)
	var overlap := box.end.y - base
	sword_extension.visible = world_length > 0.01
	sword_extension.scale = Vector3(_extension_width, overlap + maxf(local_length, 0.001), _extension_width)
	sword_extension.position = Vector3(_extension_base_x, base, 0.0)
	_extension_aura.set_shader_parameter("overlap", overlap / (overlap + maxf(local_length, 0.001)))


## Largeur (x) et épaisseur (z) de la lame à la hauteur `y` du maillage de l'épée (repère local), mesurées sur les
## sommets à ± `band` de cette hauteur.
static func _blade_section(mesh: Mesh, y: float, band: float) -> Vector2:
	var lo := Vector2(INF, INF)
	var hi := Vector2(-INF, -INF)
	for surface in mesh.get_surface_count():
		var arrays := mesh.surface_get_arrays(surface)
		if arrays.size() <= Mesh.ARRAY_VERTEX or not (arrays[Mesh.ARRAY_VERTEX] is PackedVector3Array):
			continue
		for v: Vector3 in arrays[Mesh.ARRAY_VERTEX]:
			if absf(v.y - y) <= band:
				lo = Vector2(minf(lo.x, v.x), minf(lo.y, v.z))
				hi = Vector2(maxf(hi.x, v.x), maxf(hi.y, v.z))
	return (hi - lo) if hi.x > lo.x else Vector2(0.1, 0.03)


## Milieu de la lame en largeur (x) à la hauteur `y` du maillage de l'épée, mesuré sur les sommets à ± `band` ;
## 0 si aucun sommet n'y tombe. Vaut 0 pour une lame symétrique, se décale vers la pointe pour une lame en biseau.
static func _blade_middle_x(mesh: Mesh, y: float, band: float) -> float:
	var lo := INF
	var hi := -INF
	for surface in mesh.get_surface_count():
		var arrays := mesh.surface_get_arrays(surface)
		if arrays.size() <= Mesh.ARRAY_VERTEX or not (arrays[Mesh.ARRAY_VERTEX] is PackedVector3Array):
			continue
		for v: Vector3 in arrays[Mesh.ARRAY_VERTEX]:
			if absf(v.y - y) <= band:
				lo = minf(lo, v.x)
				hi = maxf(hi, v.x)
	return (lo + hi) * 0.5 if hi >= lo else 0.0


## Deux rubans croisés de hauteur 1 (base en y = 0) : le large dans le plan de la lame, l'étroit dans son épaisseur
## (`thickness` = épaisseur / largeur). UV.x en travers, UV.y de la base au bout (energy_blade.gdshader).
static func _energy_blade_mesh(thickness: float) -> ArrayMesh:
	var verts := PackedVector3Array()
	var uvs := PackedVector2Array()
	for side: Vector3 in [Vector3(0.5, 0.0, 0.0), Vector3(0.0, 0.0, 0.5 * thickness)]:
		for corner: Vector2 in [Vector2(0, 0), Vector2(1, 0), Vector2(1, 1), Vector2(0, 0), Vector2(1, 1), Vector2(0, 1)]:
			verts.append(side * (corner.x * 2.0 - 1.0) + Vector3(0.0, corner.y, 0.0))
			uvs.append(corner)
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_TEX_UV] = uvs
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


## Auras des armes des héros du roster : voile violet des remparts de Brèche, flammes des croissants de Sévère.
func attach_weapon_auras(visual: Node3D) -> void:
	match _h.hero_id:
		"breche":
			for wall_name in ["RempartL", "RempartR"]:
				var wall := visual.find_child(wall_name, true, false) as MeshInstance3D
				if wall != null:
					var stone := wall.get_surface_override_material(0) as BaseMaterial3D
					if stone != null:
						stone.albedo_color = Color(0.8, 0.78, 0.76)  # l'ivoire garde son relief sous l'éclairage de l'arène
					var aura := WeaponAura.attach(wall, WeaponAura.RAMPART)
					if _weapon_aura == null:
						_weapon_aura = aura
					else:
						wall.get_node("Aura").material_override = _weapon_aura
		"severe":
			# éclats d'obsidienne fins à la place des cornes du modèle ; lueur de braise collée à la pierre
			var shape: Dictionary = _h.hero.get("crescent_shape", {})
			var pieces := visual.find_children("Fragment*", "MeshInstance3D", true, false)
			for i in pieces.size():
				var piece := pieces[i] as MeshInstance3D
				piece.mesh = ObsidianShard.build(i, shape)
				piece.material_override = null
				for surface in piece.get_surface_override_material_count():
					piece.set_surface_override_material(surface, null)
				var glow := WeaponAura.attach(piece, WeaponAura.OBSIDIAN)
				if _weapon_aura == null:
					_weapon_aura = glow
				else:
					piece.get_node("Aura").material_override = _weapon_aura


## Montée brève de l'éclat de l'épée sur un coup. Retenue (`feedback.json > hero_light`, 2026-12-08) : la lumière du
## coup vient de la traîne et de l'impact, pas de l'arme qui s'allumait à 3,7-5,8 à chaque coup.
func pulse_sword(strength: float) -> void:
	if blade_heat != null and _h._special_kind == "" and float(blade_heat.get("heat")) > 0.15:
		return   # la lame monte déjà avec le combo : pas de second éclat par-dessus ; un coup spécial garde le sien
	var aura_peak := HeroLight.aura_peak(_h._hero_light(), 0.6 + strength * 0.42)
	WeaponAura.pulse(_h, _weapon_aura, aura_peak, 0.34)
	if sword_extension != null and sword_extension.visible:
		WeaponAura.pulse(_h, _extension_aura, aura_peak, 0.34)
	if _sword_energy == null:
		return
	if _sword_pulse:
		_sword_pulse.kill()
	_sword_energy.emission_energy_multiplier = HeroLight.weapon_emission(_h._hero_light(), _sword_glow_rest, strength)
	_sword_pulse = _h.create_tween()
	_sword_pulse.tween_property(_sword_energy, "emission_energy_multiplier", _sword_glow_rest, 0.3)


## Mémorise le sens du coup ; l'arc est affiché au premier tick actif (synchro avec l'impact de l'animation).
func play_slash() -> void:
	_slash_side = 1.0 if _h._combo_step % 2 == 0 else -1.0


## Effets du coup en cours, au premier tick actif : arc, entaille ou effet propre au héros, pulsation de l'arme, souffle.
func show_sword_arc() -> void:
	var origin := _h.global_position + Vector3(0.0, 1.0, 0.0)
	var accent: Color = Roster.COLORS[_h.hero_id]
	if _h.hero_id != "fantassin":
		var side := Vector3(_h._attack_dir.z, 0.0, -_h._attack_dir.x)
		var hl: Dictionary = _h._hero_light()
		WeaponAura.pulse(_h, _weapon_aura, float(hl.get("swing_aura_peak_finisher", 2.6)) if _h._is_finisher() \
			else float(hl.get("swing_aura_peak", 1.9)), 0.4)
		match _h.hero_id:
			"breche":
				if BrecheFx.enabled(_h):
					BrecheFx.swing(_h.get_parent(), _h.global_position + _h._attack_dir * 1.5, _h._attack_dir, _h._is_finisher())
				else:
					for sign_side in [-1.0, 1.0]:
						Fx.beam(_h.get_parent(), origin + side * sign_side * 0.8, origin + _h._attack_dir * 2.0 + side * sign_side * 0.5, Color(accent, 0.9), 0.24)
					Fx.ground_hit(_h.get_parent(), _h.global_position + _h._attack_dir * 1.5, 1.5 if _h._is_finisher() else 0.85, Color(accent, 0.8))
			"severe":
				if SevereFx.enabled(_h) and SevereFx.aaa() and _h._special_kind == "dash":
					# Attaque en dash : comète de feu sur la longueur de la ruée (vitesse × durée)
					SevereFx.comet(_h.get_parent(), _h, origin + Vector3.UP * 0.1, _h._attack_dir,
						float(_h._strike_cfg.get("strike_speed", 20.0)) * float(_h._strike_cfg.get("strike_ticks", 9)) \
						/ float(Engine.physics_ticks_per_second))
				elif SevereFx.enabled(_h):
					SevereFx.cast_flick(_h.get_parent(), origin + Vector3.UP * 0.2, _h._attack_dir, _h._is_finisher())
				else:
					Fx.beam(_h.get_parent(), origin, origin + _h._attack_dir * (2.6 if _h._is_finisher() else 1.8), Color(accent, 0.9), 0.2, 0.25)
					Fx.ground_hit(_h.get_parent(), _h.global_position + _h._attack_dir * 1.8, 1.3 if _h._is_finisher() else 0.7, Color(1.0, 0.25, 0.06, 0.9))
			"demain_9":
				if _h._is_finisher():
					GroundScars.cut(_h.get_parent(), _h.global_position + _h._attack_dir * 0.4, _h._attack_dir, "demain_finisher")
				if DemainFx.enabled(_h):
					DemainFx.kick(_h.get_parent(), _h, origin, _h._attack_dir, _slash_side, _h._combo_step, _h._is_finisher(),
						_h._special_kind)
					return
				var shoe_light := Color(0.74, 0.96, 0.30)
				if _h._is_finisher() or _h._combo_step == 1:
					SwordArc.spawn(_h.get_parent(), origin - Vector3.UP * 0.28, _h._attack_dir,
						1.85, 62.0 if _h._is_finisher() else 41.0, _slash_side, -12.0, 0.22, 0.17, shoe_light)
				else:
					Fx.beam(_h.get_parent(), origin - Vector3.UP * 0.58 + side * 0.22,
						origin + _h._attack_dir * 1.65 - Vector3.UP * 0.25, Color(shoe_light, 0.82), 0.13, 0.15)
		return
	var release: bool = _h._is_finisher() and _h._special_kind != "dash"
	if blade_heat != null and _h._special_kind == "":
		if _sword_pulse:
			_sword_pulse.kill()   # un éclat encore en train de retomber ne se dispute pas la lame
		blade_heat.call("strike", _h._combo_step, release)
	pulse_sword(5.8 if _h._return_cut else (4.8 if _h._is_finisher() else 3.7))
	# Souffle de la lame, au moment où l'entaille se trace (le son du coup qui touche est joué à l'impact)
	var swing: String = _h._attack_sfx("thrust" if _h._special_kind == "charge" else ("spin" if _h._variant == "pause" else \
		("finisher" if _h._is_finisher() and _h._special_kind != "dash" else "swing")))
	if swing != "":
		Audio.play(swing, _h.global_position, 0.0, _build_up("swing_pitch"))
	if FantassinFx.enabled(_h):
		_fantassin_slash_fx(origin)
		return
	# Éclats d'énergie arrachés à la lame dans le sens du coup
	var sweep := Vector3(_h._attack_dir.z, 0.0, -_h._attack_dir.x) * _slash_side
	ImpactSparks.spawn(_h.get_parent(), origin + _h._attack_dir * _h.attack_range * 0.7 + Vector3.UP * 0.1,
			(_h._attack_dir + sweep * 0.8).normalized(), SWORD_ENERGY.lightened(0.35), 9 if _h._is_finisher() else 5, 6.5, 0.24, 0.8)
	if _h._special_kind == "dash":
		SwordArc.spawn(_h.get_parent(), origin, _h._attack_dir, 2.4, 55.0, 1.0, -8.0,
				1.08 if _h._return_cut else 0.7, 0.32 if _h._return_cut else 0.22, SWORD_ENERGY)
	elif _h._is_finisher():
		SwordArc.spawn(_h.get_parent(), origin + Vector3(0, 0.2, 0), _h._attack_dir, _h.melee_reach() + 0.6, 75.0, 1.0, 30.0, 1.3, 0.32, SWORD_ENERGY)
	else:
		SwordArc.spawn(_h.get_parent(), origin, _h._attack_dir, _h.melee_reach(), _h.attack_half_angle_deg, _slash_side,
				24.0 * _slash_side, 1.14 if _h._return_cut else 0.9, 0.32 if _h._return_cut else 0.27, SWORD_ENERGY)


## Valeur du coup en cours dans une liste de `vfx > blade_heat` (« build_up », « swing_pitch ») : 1 hors combo simple.
func _build_up(key: String) -> float:
	var list: Array = (FantassinFx.cfg().get("blade_heat", {}) as Dictionary).get(key, [])
	if blade_heat == null or list.is_empty() or _h._special_kind != "" or _h._combo_step < 0:
		return 1.0
	return float(list[mini(_h._combo_step, list.size() - 1)])


## Énergie aspirée dans l'arme pendant la préparation de l'ultime (`energy_draw.gd`) : l'épée du Fantassin, les remparts
## de Brèche, le point où les lames de Sévère se rassemblent au-dessus d'elle, la poitrine de Demain-9. La durée est celle de la préparation, inchangée.
func draw_ultimate_energy(duration: float) -> void:
	var visual := _h.get_node_or_null("Body/Model") as Node3D
	if visual == null:
		return
	if _h.hero_id == "fantassin" and sword_mesh != null and is_instance_valid(sword_mesh):
		var box := sword_mesh.mesh.get_aabb()
		EnergyDraw.spawn(_h.get_parent(), sword_mesh, Vector3(box.get_center().x, lerpf(box.position.y, box.end.y, 0.6), 0.0),
			FantassinFx.ENERGY, duration)
		if blade_heat != null:
			blade_heat.call("charge", 1.0, duration)
		return
	if _h.hero_id == "breche":   # ses deux armes : chaque rempart prend sa moitié
		var walls := [visual.find_child("RempartL", true, false), visual.find_child("RempartR", true, false)]
		if not null in walls:
			for i in 2:
				var mi := walls[i] as MeshInstance3D
				EnergyDraw.spawn(_h.get_parent(), walls[i] as Node3D, _outer_face(mi) if mi != null else Vector3.ZERO,
					Roster.COLORS[_h.hero_id], duration, 0.6, 1.9 * i)
			return
	var height: float = {"breche": 1.25, "severe": 2.35, "demain_9": 1.15}.get(_h.hero_id, 1.2)
	# Repère du modèle, pas du héros : Demain-9 et Sévère s'élèvent pendant la préparation
	var at := visual.global_transform.affine_inverse() * (visual.global_position + Vector3.UP * height)
	EnergyDraw.spawn(_h.get_parent(), visual, at, Roster.COLORS[_h.hero_id], duration)


## Milieu de la face extérieure d'un rempart, dans son repère : là où brille sa gemme. Le centre de sa boîte serait dans
## le creux, entre la coque et le dos de Brèche.
func _outer_face(wall: MeshInstance3D) -> Vector3:
	var box := wall.get_aabb()
	var out := wall.global_transform * box.get_center() - _h.global_position
	out.y = 0.0
	if out.length() < 0.05:
		return box.get_center()
	var local := (wall.global_basis.inverse() * out).normalized()
	return box.get_center() + local * box.size.dot(local.abs()) * 0.42


## Effets du Fantassin refaits le 2026-11-22 (`src/vfx/fantassin_fx.gd`) : entaille qui se trace, finisher qui fend
## la dalle. Le rendu « Classique » des options garde l'ancien arc (`SwordArc`) pour comparer.
func _fantassin_slash_fx(origin: Vector3) -> void:
	var tilts: Array = FantassinFx.cfg().get("tilt_deg", [22.0, -18.0, 72.0])
	if _h._special_kind == "charge":
		var reach := float(_h._strike_cfg.get("strike_speed", 26.0)) * float(_h._strike_cfg.get("strike_ticks", 10)) / 60.0
		FantassinFx.thrust(_h.get_parent(), _h.global_position, _h._attack_dir, reach, clampf(reach / 6.0, 0.0, 1.0))
	elif _h._special_kind == "dash":
		FantassinFx.slash(_h.get_parent(), origin, _h._attack_dir, 2.4, 60.0, 1.0, -8.0, FantassinFx.DASH)
	elif _h._variant == "pause":
		pass   # Moulinet : ses entailles en tour complet sont tracées au premier tick actif du coup
	elif _h._is_finisher():
		# Revue AAA (2026-11-25) : finisher moins haut (il occupait plus de 40 % de la hauteur de l'écran)
		var fin: Dictionary = FantassinFx.cfg().get("finisher", {})
		FantassinFx.slash(_h.get_parent(), origin + Vector3(0.0, 0.25, 0.0), _h._attack_dir,
			_h.melee_reach() + float(fin.get("slash_radius_add", 0.5)), float(fin.get("slash_half_deg", 80.0)), 1.0,
			float(tilts[2]), FantassinFx.FINISHER, _h.stat("sword_reach_mult"), _build_up("build_up"))
		FantassinFx.finisher_impact(_h.get_parent(), _h.global_position, _h._attack_dir, _h.melee_reach())
	else:
		FantassinFx.slash(_h.get_parent(), origin, _h._attack_dir, _h.melee_reach(), _h.attack_half_angle_deg, _slash_side,
			float(tilts[_h._combo_step % 2]) * _slash_side, FantassinFx.COMBO, _h.stat("sword_reach_mult"), _build_up("build_up"))
