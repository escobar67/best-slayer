extends GdUnitTestSuite
## Mobilier du Débordement (lot 4, 2026-12-16) : matières en textures CC0 désaturées (plus d'aplats), aucun blanc pur
## dans les réglages, formes d'équipe distinctes (écusson / losange) pour la lecture en daltonisme.

const PvpFurniture := preload("res://src/levels/pvp/pvp_furniture.gd")
const DebordementLayout := preload("res://src/levels/pvp/debordement_layout.gd")
const Ramparts := preload("res://src/levels/pvp/debordement_ramparts.gd")
const DebordementArena := preload("res://src/levels/pvp/debordement_arena.gd")
const GameData := preload("res://src/core/game_data.gd")
const HeroCamera := preload("res://src/gameplay/player/hero_camera.gd")
## Valeur (max des canaux) au-delà de laquelle une couleur peu saturée compte comme un blanc pur.
const WHITE_VALUE := 0.9
const WHITE_SATURATION := 0.12
## Saturation maximale d'une grande surface du mobilier (DA § 4 : décor désaturé).
const MAX_SURFACE_SATURATION := 0.35


func before() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()


func _layout_cfg() -> Dictionary:
	return GameData.get_domain("arena_debordement").get("layout", {})


func _built() -> Node3D:
	var l: Node3D = auto_free(DebordementLayout.new())
	add_child(l)
	l.call("build", _layout_cfg(), (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {}), 30.0, {})
	return l


func _meshes(n: Node, out: Array[MeshInstance3D]) -> void:
	if n.is_in_group("pvp_fanal"):
		return   # le Fanal a ses propres matières (fanal_look_test.gd)
	if n is MeshInstance3D:
		out.append(n)
	for c in n.get_children():
		_meshes(c, out)


func test_every_furniture_mesh_wears_a_textured_material_not_a_flat_colour() -> void:
	var meshes: Array[MeshInstance3D] = []
	_meshes(_built(), meshes)
	assert_int(meshes.size()).is_greater(100)
	var flat: Array[String] = []
	for mi in meshes:
		var m := mi.material_override
		if m is ShaderMaterial and (m as ShaderMaterial).get_shader_parameter("albedo_tex") != null:
			continue
		if m is StandardMaterial3D and ((m as StandardMaterial3D).albedo_texture != null or (m as StandardMaterial3D).emission_enabled):
			continue   # rideau de brume (texture) et filets lumineux (émission), jamais une grande surface
		flat.append(str(mi.get_path()))
	assert_array(flat).is_empty()


func test_furniture_surfaces_are_desaturated_and_no_setting_is_pure_white() -> void:
	var layout := _layout_cfg()
	var mats: Dictionary = layout.get("materials", {})
	assert_array(mats.keys()).contains(["fer", "plaque", "pierre"])
	for key: String in mats:
		var p: Dictionary = mats[key]
		assert_float(float(p.get("saturation", 1.0))).is_less_equal(MAX_SURFACE_SATURATION)
		assert_bool(ResourceLoader.exists("res://assets/textures/pbr/%s/albedo.jpg" % str(p.get("tex", "")))).is_true()
	var colours: Array[Color] = [Color(str(layout.get("breach_color", "#ffffff")))]
	for key: String in mats:
		colours.append(Color(str((mats[key] as Dictionary).get("tint", "#ffffff"))))
	var deb: Dictionary = (GameData.get_domain("pvp").get("modes", {}) as Dictionary).get("debordement", {})
	colours.append(Color(str(((deb.get("curses", {}) as Dictionary).get("curse_fog", {}) as Dictionary).get("look", {}).get("color", "#ffffff"))))
	colours.append(Color(str((deb.get("fanal_look", {}) as Dictionary).get("rim_color", "#ffffff"))))
	colours.append(Color(str((deb.get("fanal_look", {}) as Dictionary).get("flame_light_color", "#ffffff"))))
	for c in colours:
		assert_bool(c.v >= WHITE_VALUE and c.s <= WHITE_SATURATION) \
			.override_failure_message("blanc pur dans les réglages : #%s" % c.to_html(false)).is_false()


func test_team_shapes_differ_ally_shield_enemy_lozenge() -> void:
	var shield := PvpFurniture.shape_points(true)
	var lozenge := PvpFurniture.shape_points(false)
	assert_int(shield.size()).is_equal(7)
	assert_int(lozenge.size()).is_equal(4)
	# l'écusson a un chef plat (deux sommets au plus haut), le losange une pointe : lisibles sans la couleur
	var top := func(pts: PackedVector2Array) -> int:
		var best := -INF
		for p in pts:
			best = maxf(best, p.y)
		var n := 0
		for p in pts:
			if is_equal_approx(p.y, best):
				n += 1
		return n
	assert_int(top.call(shield)).is_equal(2)
	assert_int(top.call(lozenge)).is_equal(1)
	var mesh := PvpFurniture.extrude(shield, 0.2)
	assert_float(mesh.get_aabb().size.z).is_equal_approx(0.2, 0.001)


func test_each_half_shows_its_team_shape_and_swaps_with_the_local_team() -> void:
	var l := _built()
	l.call("set_team_view", "rouge", Color("#BCD0E6"), Color("#E8A25A"))
	var red: Array = l.call("emblems_of", "rouge")
	var blue: Array = l.call("emblems_of", "bleu")
	# deux étendards par Fanal et une plaque par face de Brèche du mur droit
	assert_int(red.size()).is_greater_equal(3)
	assert_int(blue.size()).is_greater_equal(3)
	for e: Node3D in red:
		assert_bool(bool(e.get_meta("ally"))).is_true()
	for e: Node3D in blue:
		assert_bool(bool(e.get_meta("ally"))).is_false()
	l.call("set_team_view", "bleu", Color("#BCD0E6"), Color("#E8A25A"))
	for e: Node3D in l.call("emblems_of", "bleu"):
		assert_bool(bool(e.get_meta("ally"))).is_true()
	for e: Node3D in l.call("emblems_of", "rouge"):
		assert_bool(bool(e.get_meta("ally"))).is_false()


func test_pit_parapet_has_piers_so_it_does_not_read_as_a_flat_ring() -> void:
	var l := _built()
	var tall := 0
	var meshes: Array[MeshInstance3D] = []
	_meshes(l, meshes)
	var pit := float(_layout_cfg().get("pit_radius", 11.0))
	for mi in meshes:
		var p := mi.global_position
		if absf(Vector2(p.x, p.z).length() - pit) < 0.3 and mi.get_aabb().size.y >= 1.2:
			tall += 1
	assert_int(tall).is_greater_equal(8)


func test_floor_overlay_keeps_the_centre_of_each_half_dry_and_calm() -> void:
	var Terrain: GDScript = load("res://src/levels/fonderie/fonderie_terrain.gd")
	var data: Dictionary = Terrain.call("overlaid", GameData.get_domain("arena_fonderie"), GameData.get_domain("arena_debordement"))
	var fl: Dictionary = data.get("floor", {})
	var fanal_x := float(_layout_cfg().get("fanal_x", 24.0))
	# l'eau ne commence qu'au-delà des Fanaux : tout l'espace de combat reste mat (DA § 6)
	assert_float(float(fl.get("wet_inner", 0.0))).is_greater_equal(fanal_x)
	assert_float(float(fl.get("contrast_inner", 0.0))).is_greater_equal(fanal_x - 5.0)
	assert_str(str(fl.get("stone", ""))).is_not_empty()   # les clés de La Fonderie restent


func test_camera_shake_offset_is_cut_short_in_front_of_a_wall() -> void:
	assert_vector(HeroCamera.limit_offset(Vector2(0.35, 0.0), INF, 0.25)).is_equal(Vector2(0.35, 0.0))
	assert_vector(HeroCamera.limit_offset(Vector2(0.35, 0.0), 0.3, 0.25)).is_equal_approx(Vector2(0.05, 0.0), Vector2(0.001, 0.001))
	assert_vector(HeroCamera.limit_offset(Vector2(0.0, -0.3), 0.1, 0.25)).is_equal(Vector2.ZERO)


## Régression 2026-12-17 : le shader centrait la texture sur un gris fixe de 0,4 ; le fer forgé (gris moyen ≈ 0,12)
## sortait à 30 % de sa teinte, noir sans matière. Le gris moyen de chaque albédo est mesuré et passé au shader.
func test_each_family_centres_its_texture_on_the_texture_own_mean_value() -> void:
	var mats: Dictionary = _layout_cfg().get("materials", {})
	for key: String in ["fer", "plaque", "pierre"]:
		var m := PvpFurniture.material(key, mats)
		var tex := m.get_shader_parameter("albedo_tex") as Texture2D
		assert_object(tex).is_not_null()
		var img := tex.get_image()
		if img.is_compressed():
			img.decompress()
		img.convert(Image.FORMAT_RGB8)
		img.resize(8, 8, Image.INTERPOLATE_BILINEAR)
		var mean := 0.0
		for y in 8:
			for x in 8:
				var c := img.get_pixel(x, y).srgb_to_linear()
				mean += (c.r * 0.299 + c.g * 0.587 + c.b * 0.114) / 64.0
		var mid: Variant = m.get_shader_parameter("lum_mid")
		assert_bool(mid is float).override_failure_message("%s : pas de gris moyen passé au shader" % key).is_true()
		if mid is float:
			assert_float(float(mid)).override_failure_message("%s : gris moyen %.3f, texture %.3f" % [key, mid, mean]) \
				.is_between(mean * 0.75, mean * 1.33)


# --- Juge extérieur du 2026-12-18 : bannières, remparts, ligne médiane, décor apaisé ------------------------------

func test_team_marks_are_cloth_banners_with_a_scanned_wool_texture() -> void:
	var b: Node3D = auto_free(PvpFurniture.emblem(false, Color("#E8A25A"), 1.2, _layout_cfg()))
	var cloth := b.get_node("Drap") as MeshInstance3D
	var m := cloth.material_override as ShaderMaterial
	assert_object(m.get_shader_parameter("albedo_tex")).is_not_null()
	assert_object(m.get_shader_parameter("cloth_normal")).is_not_null()
	assert_bool(bool(m.get_shader_parameter("ally"))).is_false()
	# le drap pend sous la hampe (origine = haut), plus haut que large
	var aabb := cloth.transform * cloth.get_aabb()
	assert_float(aabb.end.y).is_less_equal(0.0)
	assert_float(aabb.size.y).is_greater(aabb.size.x)
	# grande surface éteinte : le drap est bien plus sombre que la broderie
	var tint: Color = m.get_shader_parameter("cloth_tint")
	assert_float(tint.get_luminance()).is_less(Color("#E8A25A").get_luminance() * 0.6)


func test_banner_pairs_read_by_value_without_glowing() -> void:
	# Arrange (juge v2 : bouclier pâle sur drap bleu-nuit, losange bronze sur drap brun ; broderie à peine lumineuse)
	var cfg := _layout_cfg()
	var em: Dictionary = cfg["emblem"]
	# Act
	var mine: Node3D = auto_free(PvpFurniture.emblem(true, Color("#BCD0E6"), 1.2, cfg))
	var theirs: Node3D = auto_free(PvpFurniture.emblem(false, Color("#E8A25A"), 1.2, cfg))
	# Assert
	for pair: Array in [[mine, "ally"], [theirs, "enemy"]]:
		var m := ((pair[0] as Node3D).get_node("Drap") as MeshInstance3D).material_override as ShaderMaterial
		var cloth: Color = m.get_shader_parameter("cloth_tint")
		var charge: Color = m.get_shader_parameter("charge_color")
		assert_str(cloth.to_html(false)).is_equal(Color(str(em["cloth"][pair[1]])).to_html(false))
		assert_str(charge.to_html(false)).is_equal(Color(str(em["charge"][pair[1]])).to_html(false))
		assert_float(charge.get_luminance() - cloth.get_luminance()).is_greater(0.15)
		assert_float(float(m.get_shader_parameter("charge_glow"))).is_less_equal(0.4)


func test_each_tower_carries_its_own_team_banners() -> void:
	var l := _built()
	l.call("set_team_view", "bleu", Color("#BCD0E6"), Color("#E8A25A"))
	for team: String in ["rouge", "bleu"]:
		var slots := l.find_children("BanniereTour_%s*" % team, "Node3D", false, false)
		assert_int(slots.size()).is_equal(2)
		var f: Node3D = (l.get("fanaux") as Dictionary)[team]
		for s: Node3D in slots:
			# près de sa tour, du côté du centre de l'arène
			assert_float(Vector2(s.position.x - f.position.x, s.position.z).length()).is_less(5.5)
			assert_float(absf(s.position.x)).is_less(absf(f.position.x))
			assert_bool(bool((s.get_child(0) as Node3D).get_meta("ally"))).is_equal(team == "bleu")


func test_ramparts_get_buttresses_and_half_banners_without_entering_the_court() -> void:
	var holder: Node3D = auto_free(Node3D.new())
	add_child(holder)
	var stone := StandardMaterial3D.new()
	var cfg: Dictionary = _layout_cfg().get("ramparts", {})
	var slots: Array[Dictionary] = Ramparts.build(holder, 30.0, 6, stone, cfg)
	# 5 piliers intérieurs par côté, moins les deux du mur central
	assert_int(slots.size()).is_equal(18)
	for sl: Dictionary in slots:
		var p: Vector3 = sl["pos"]
		assert_float(maxf(absf(p.x), absf(p.z))).is_greater_equal(30.0)
	for mi: MeshInstance3D in holder.find_children("*", "MeshInstance3D", true, false):
		var bb := mi.global_transform * mi.get_aabb()
		# rien ne dépasse dans la cour de 60 m (tout reste derrière la face du muret)
		var inner := AABB(Vector3(-29.99, -1.0, -29.99), Vector3(59.98, 20.0, 59.98))
		var cut := bb.intersection(inner)
		assert_float(cut.get_volume()).is_less(0.001)


func test_centre_line_runs_straight_on_both_sides_of_the_wall() -> void:
	var l := _built()
	var lines := l.find_children("LigneMediane*", "MeshInstance3D", false, false)
	assert_int(lines.size()).is_equal(4)
	for mi: MeshInstance3D in lines:
		assert_float(mi.get_aabb().size.y).is_less(0.05)
		assert_float(mi.get_aabb().size.z).is_greater(10.0)


func test_tame_decor_cuts_steam_near_the_fanaux_and_halves_the_forges() -> void:
	var decor: Node3D = auto_free(Node3D.new())
	decor.set_script(load("res://src/levels/fonderie/fonderie_decor.gd"))
	add_child(decor)
	var near := 0
	var far := 0
	for ps: CPUParticles3D in decor.find_children("*", "CPUParticles3D", true, false):
		if (ps.mesh as QuadMesh) != null and (ps.mesh as QuadMesh).material == decor.call("_steam_material"):
			if Vector2(absf(ps.global_position.x) - 24.0, ps.global_position.z).length() < 12.0:
				near += 1
			else:
				far += 1
	var lights := decor.get_node("Forges").find_children("Brasero*", "OmniLight3D", true, false)
	assert_int(lights.size()).is_greater(0)
	var before_e := float((lights[0] as OmniLight3D).get_meta(&"base_energy"))
	var cut := DebordementArena.tame_decor(decor, {"steam_clear_m": 12.0, "forge_mult": 0.5}, 24.0)
	assert_int(near).is_greater(0)
	assert_int(cut).is_equal(near)
	assert_int(far).is_greater(0)
	assert_float(float((lights[0] as OmniLight3D).get_meta(&"base_energy"))).is_equal_approx(before_e * 0.5, 0.001)
