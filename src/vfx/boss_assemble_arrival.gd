extends Node
## Apparition R1 du Grand Recycleur (choix de Juan David du 2026-12-10) : ses morceaux, posés dans l'arène depuis le
## début de la partie (src/levels/recycler_scraps.gd : 3 épaves au sol, des débris dans toute l'aire de jeu et d'autres
## dans le décor), s'arrachent l'un après l'autre et volent jusqu'à lui ; chacun qui se pose le construit un peu plus.
## Remplace la sortie de terre quand `bosses.json > <boss> > arrival > style` vaut "assemble" ET que l'arène a des
## morceaux (groupe `recycler_scraps`) ; sinon le boss sort de terre comme avant.
##
## Refonte du 2026-12-12 (retours de Juan David) :
##   - « seuls 3-4 morceaux se rejoignent, puis le boss apparaît d'un coup » → TOUS les morceaux, un à un ;
##   - « il apparaît petit à petit, c'est pas très beau ; qu'il se construise vraiment comme un Lego » → le boss est
##     découpé en PIÈCES (groupes d'os, `lego > parts`, des pieds aux scies) ; chaque pièce apparaît d'un bloc, à sa
##     taille et à sa place, quand ses morceaux l'ont rejointe (assets/shaders/boss_lego_build.gdshader) ;
##   - « les rouages tournent alors qu'il n'est même pas présent ; qu'ils soient la dernière chose à s'activer » → les
##     scies sont les dernières pièces posées, immobiles ; puis gros plan sur elles, elles démarrent et montent en
##     régime ; à plein régime la caméra revient à la caméra de combat, cri, carte-titre, combat.
## Déroulé :
##   1. 0 → `lift_t` : les morceaux tremblent et grincent (`porte_grincement`), étincelles ; la caméra cadre la place.
##   2. Ils partent un à un, dans l'ordre du tour de l'arène, et volent `flight_s` en arc jusqu'à la pièce qu'ils forment.
##      Arrivées espacées de `snap_every_s` (resserré pour finir avant `build_end_t`).
##   3. À chaque arrivée : choc métallique (`recycleur_emboite`), gerbe, petite secousse d'écran et vibration de la
##      manette ; le morceau reste accroché ; au dernier morceau d'une pièce, la pièce tombe en place (soudure orange)
##      et ses morceaux s'y fondent.
##   4. Boss complet (`join_delay_s`) : vapeur, matière d'origine rendue ; gros plan sur les scies (`spin`), qui montent
##      de 0 au plein régime (son `rec_scies_loop` qui monte) ; retour à la caméra de jeu ; cri ; carte-titre.
##
## Présentation seulement (ADR-0005) : le corps du boss est à sa place dès l'apparition (invulnérable en INTRO pendant
## `intro_time`, que le calendrier ne dépasse jamais) ; seul le nœud visuel est construit. Les collisions des gros
## morceaux sont coupées dès le début de l'entrée et reviennent à sa mort, quand ils retombent (`RecyclerScraps.scatter`).

signal revealed

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const RecyclerScraps := preload("res://src/levels/recycler_scraps.gd")
const ShotRules := preload("res://src/gameplay/camera/shot_rules.gd")
const LEGO_SHADER := preload("res://assets/shaders/boss_lego_build.gdshader")
const INTRO_META := &"intro_focus"
const MAX_SEGS := 32
const MAX_PARTS := 24

var cfg := {}
var intro := 5.0
var t := 0.0
var done := false
var scraps: Node3D
## Nombre de morceaux posés sur le boss (0..n) et de pièces du boss formées (0..parts).
var landed := 0
var parts_built := 0
var _boss: Node3D
var _model: Node3D
var _skeleton: Skeleton3D
var _rouages: Node
var _world: Node
var _rest := Transform3D.IDENTITY
var _spot := Vector3.ZERO
var _facing := Basis.IDENTITY
## Morceaux dans l'ordre d'arrivée (tour de l'arène autour du boss), leurs places d'origine, leur direction, leur pièce.
var _pieces: Array[Node3D] = []
var _homes: Array[Transform3D] = []
var _dirs: Array[Vector3] = []
var _snapped: Array[bool] = []
var _creaked := false
var _hummed := false
var _joined := false
var _spun := false
var _roared := false
var _revealed := false
var _spark_left := 0.0
var _flash: OmniLight3D
## Pièces du boss : os de chacune (indices), segments d'os (os, pièce), instant de pose de chaque pièce.
var _part_bones: Array = []
var _segs: Array = []   # [os, pièce]
var _part_time: PackedFloat32Array = PackedFloat32Array()
var _build_mats: Array[ShaderMaterial] = []
var _saved_surfaces: Array = []   # [MeshInstance3D, surface, Material]
var _saved_overlays: Array = []   # [MeshInstance3D, Material]
## Gros plan sur les scies : caméra du plan, caméra de jeu, son de montée en régime.
var _cam: Camera3D
var _game_cam: Camera3D
var _shot := Transform3D.IDENTITY
var _spin_sound: AudioStreamPlayer
var _cinematic := true


## Vrai si ce boss s'assemble à partir de morceaux (`arrival.style` = "assemble").
static func is_assemble(boss_data: Dictionary) -> bool:
	var a: Variant = boss_data.get("arrival", {})
	return a is Dictionary and str((a as Dictionary).get("style", "")) == "assemble"


## Morceaux de l'arène, ou null (pas de morceaux : sortie de terre).
static func scraps_in(tree: SceneTree) -> Node3D:
	if tree == null:
		return null
	for n in tree.get_nodes_in_group(RecyclerScraps.GROUP):
		if is_instance_valid(n) and n.is_inside_tree() and not n.is_queued_for_deletion() \
				and not (n.call("all_pieces") as Array).is_empty():
			return n as Node3D
	return null


## Moment (s après l'apparition) de la carte-titre ; -1 si ce boss ne s'assemble pas ici.
static func planned_reveal(boss: Node) -> float:
	if boss == null or not boss.is_inside_tree():
		return -1.0
	var data: Dictionary = boss.get("boss")
	var s := scraps_in(boss.get_tree()) if is_assemble(data) else null
	if s == null:
		return -1.0
	return reveal_time((s.call("all_pieces") as Array).size(), data["arrival"])


## Écart (s) entre deux arrivées pour `count` morceaux : `snap_every_s`, resserré pour que le dernier se pose au plus
## tard à `build_end_t` (jamais sous `snap_min_s`). Pur.
##   snap_step(20, {lift_t 0.8, flight_s 1.3, snap_every_s 0.3, build_end_t 7.0}) → 0.257
static func snap_step(count: int, c: Dictionary) -> float:
	var every := float(c.get("snap_every_s", 0.3))
	if count <= 1:
		return every
	var first := float(c.get("lift_t", 0.8)) + float(c.get("flight_s", 1.3))
	var room := (float(c.get("build_end_t", 7.0)) - first) / float(count - 1)
	return maxf(minf(every, room), float(c.get("snap_min_s", 0.12)))


## Instant d'arrivée du `i`-ème morceau (ordre d'arrivée) sur `count` : un à un, à `snap_step` d'écart. Pur.
static func land_time(i: int, count: int, c: Dictionary) -> float:
	return float(c.get("lift_t", 0.8)) + float(c.get("flight_s", 1.3)) + snap_step(count, c) * float(i)


## Instant d'envol du `i`-ème morceau : `flight_s` avant son arrivée. Pur.
static func lift_time(i: int, count: int, c: Dictionary) -> float:
	return land_time(i, count, c) - float(c.get("flight_s", 1.3))


## Instant où le boss est complet (vapeur, matière rendue) : `join_delay_s` après le dernier morceau posé. Pur.
static func join_time(count: int, c: Dictionary) -> float:
	return land_time(maxi(count - 1, 0), count, c) + float(c.get("join_delay_s", 0.25))


## Début de la montée en régime des scies (après l'arrivée du gros plan). Pur.
static func spin_start(count: int, c: Dictionary) -> float:
	return join_time(count, c) + float((c.get("spin", {}) as Dictionary).get("in_s", 0.6))


## Scies à plein régime : la caméra repart vers la caméra de jeu. Pur.
static func spin_end(count: int, c: Dictionary) -> float:
	return spin_start(count, c) + float((c.get("spin", {}) as Dictionary).get("ramp_s", 2.2))


## Instant du cri : caméra de combat retrouvée. Pur.
static func roar_time(count: int, c: Dictionary) -> float:
	return spin_end(count, c) + float((c.get("spin", {}) as Dictionary).get("out_s", 0.5))


## Instant de la carte-titre. Pur.
static func reveal_time(count: int, c: Dictionary) -> float:
	return roar_time(count, c) + float(c.get("reveal_delay_s", 0.3))


## Régime des scies (0..1) à l'instant `time` : 0 avant `spin_start`, monte en accélérant (courbe `ramp_pow`), 1 à
## `spin_end` et après. Pur.
static func spin_power(time: float, count: int, c: Dictionary) -> float:
	var a := spin_start(count, c)
	var b := spin_end(count, c)
	if time <= a:
		return 0.0
	if time >= b:
		return 1.0
	return pow((time - a) / maxf(b - a, 0.01), float((c.get("spin", {}) as Dictionary).get("ramp_pow", 2.0)))


## Pièce du boss formée par le `i`-ème morceau sur `count`, pour `parts` pièces : parts égales, dans l'ordre (des pieds
## aux scies). Pur.
static func part_of_piece(i: int, count: int, parts: int) -> int:
	if count <= 0 or parts <= 0:
		return 0
	return clampi(int(floor(float(i) * float(parts) / float(count))), 0, parts - 1)


## Morceau (ordre d'arrivée) dont la pose fait apparaître la pièce `p` : le dernier de ses morceaux ; avec moins de
## morceaux que de pièces, plusieurs pièces apparaissent ensemble. Pur.
static func last_piece_of_part(p: int, count: int, parts: int) -> int:
	if count <= 0 or parts <= 0:
		return 0
	return clampi(int(ceil(float(p + 1) * float(count) / float(parts))) - 1, 0, count - 1)


## Ordre d'arrivée : indices de `homes` (positions) triés par angle autour de `spot`, en partant de `start_angle` ;
## les morceaux arrivent ainsi en faisant le tour de l'arène. Pur.
static func arrival_order(homes: Array, spot: Vector3, start_angle := 0.0) -> Array[int]:
	var keyed: Array = []
	for i in homes.size():
		var d: Vector3 = (homes[i] as Vector3) - spot
		keyed.append([fposmod(atan2(d.z, d.x) - start_angle, TAU), i])
	keyed.sort_custom(func(a: Array, b: Array) -> bool: return float(a[0]) < float(b[0]))
	var out: Array[int] = []
	for k: Array in keyed:
		out.append(int(k[1]))
	return out


## `model` : nœud visuel du boss (Model sous Body). `arrival` : `bosses.json > <boss> > arrival`.
func setup(boss: Node3D, model: Node3D, intro_s: float, arrival: Dictionary, the_scraps: Node3D) -> void:
	cfg = arrival
	intro = maxf(intro_s, 0.5)
	_boss = boss
	_model = model
	scraps = the_scraps
	_world = boss.get_parent()
	_rest = model.transform
	var parent := model.get_parent() as Node3D
	var rest_global := parent.global_transform * _rest
	_spot = rest_global.origin
	_facing = rest_global.basis.orthonormalized()
	var sk := model.find_children("*", "Skeleton3D", true, false)
	_skeleton = sk[0] as Skeleton3D if not sk.is_empty() else null
	_rouages = model.find_child("RouagesVivants", true, false)
	if _rouages != null:
		_rouages.set("power", 0.0)   # les scies ne tournent qu'une fois le boss entier
	scraps.call("set_solid", false)
	scraps.call("attach_boss", boss)
	var all: Array[Node3D] = scraps.call("all_pieces")
	var at: Array = []
	for p in all:
		at.append(p.global_position)
	# Premier arrivé : le morceau face au boss (côté où regarde le héros), puis le tour de l'arène
	var front := _facing * Vector3.BACK
	for i in arrival_order(at, _spot, atan2(front.z, front.x)):
		var p := all[i]
		_pieces.append(p)
		_homes.append(p.global_transform)
		var d := p.global_position - _spot
		d.y = 0.0
		_dirs.append(d.normalized() if d.length() > 0.1 else Vector3.FORWARD)
		_snapped.append(false)
		p.visible = true
	_setup_parts()
	_start_build()
	var settings := get_node_or_null(^"/root/Settings")
	if settings != null:
		_cinematic = ShotRules.mode_of((settings.get("gameplay") as Dictionary).get("cinematic_camera", "full")) != "off"
	boss.set_meta(INTRO_META, self)
	_apply()


## Nombre de pièces du boss (groupes d'os de `lego > parts` présents sur le squelette).
func part_count() -> int:
	return _part_bones.size()


## Centre (monde) de la pièce `p` : moyenne de ses os ; la place du boss sans squelette.
func part_center(p: int) -> Vector3:
	if _skeleton == null or p < 0 or p >= _part_bones.size():
		return _spot + Vector3.UP * float(cfg.get("body_height_m", 4.6)) * 0.5
	var sum := Vector3.ZERO
	var bones: PackedInt32Array = _part_bones[p]
	for b in bones:
		sum += _skeleton.global_transform * _skeleton.get_bone_global_pose(b).origin
	return sum / float(maxi(bones.size(), 1))


## Place d'arrivée du `i`-ème morceau : contre sa pièce, du côté d'où il vient.
func slot(i: int) -> Vector3:
	var p := part_of_piece(i, _pieces.size(), maxi(part_count(), 1))
	var dir: Vector3 = _dirs[i] if i < _dirs.size() else Vector3.FORWARD
	return part_center(p) + dir * float(cfg.get("slot_radius_m", 0.9))


func _process(delta: float) -> void:
	if done:
		return
	if not is_instance_valid(_boss) or bool(_boss.get("is_dead")):
		finish()
		return
	t += delta
	_beats(delta)
	_fly()
	_apply()
	_spin_up(delta)
	_closeup()
	if t >= intro:
		finish()


## Fin : le boss entier, matière d'origine, scies à plein régime, caméra de jeu ; les morceaux restent cachés en lui
## jusqu'à sa mort.
func finish() -> void:
	if done:
		return
	done = true
	for i in _pieces.size():
		var p := _pieces[i]
		if is_instance_valid(p):
			p.visible = false
			# Taille d'origine, au cœur du boss : à sa mort, ils jaillissent de lui (RecyclerScraps.scatter)
			p.global_transform = Transform3D(_homes[i].basis, _spot + Vector3.UP * 1.5)
	_end_build()
	if is_instance_valid(_rouages):
		_rouages.set("power", 1.0)
	_release_camera()
	if is_instance_valid(_spin_sound):
		_spin_sound.queue_free()
	if is_instance_valid(_model):
		_model.transform = _rest
		_model.visible = true
	if is_instance_valid(_boss) and _boss.has_meta(INTRO_META):
		_boss.remove_meta(INTRO_META)
	if is_instance_valid(_flash):
		_flash.queue_free()
	set_process(false)


func _exit_tree() -> void:
	if not done:
		finish()


## Point visé par la caméra de jeu : la place du boss, où convergent les morceaux ; null au cri.
func focus_point() -> Variant:
	if done or t >= roar_time(_pieces.size(), cfg):
		return null
	return _spot + Vector3.UP * float(cfg.get("aim_up_m", 2.4))


## Hauteur (m) du sujet à cadrer : large au début (on voit les morceaux partir de tous côtés), puis de plus en plus
## serré à mesure que le corps se forme, jusqu'à `frame_join_m` ; -1 au cri.
func focus_size_m() -> float:
	if done or t >= roar_time(_pieces.size(), cfg):
		return -1.0
	var share := float(parts_built) / float(maxi(part_count(), 1))
	return lerpf(float(cfg.get("frame_gather_m", 18.0)), float(cfg.get("frame_join_m", 9.0)), share)


## Clip voulu : [nom, durée voulue (s), clé].
func clip_request() -> Array:
	var roar := roar_time(_pieces.size(), cfg)
	if t >= roar:
		return ["intro", maxf(intro - roar, 0.6), "cri"]
	return ["idle", 2.4, "assemblage"]


## Grincement, envols, une arrivée à la fois (choc, gerbe, secousse, vibration), pièces qui se posent, vapeur, cri,
## carte-titre.
func _beats(delta: float) -> void:
	var n := _pieces.size()
	var lift := float(cfg.get("lift_t", 0.8))
	var color := Color(str(cfg.get("spark_color", "#FFB347")))
	if not _creaked:
		_creaked = true
		Audio.play("porte_grincement", _spot)
	# Étincelles sous les morceaux qui attendent encore leur tour
	_spark_left -= delta
	if _spark_left <= 0.0:
		_spark_left = float(cfg.get("spark_every_s", 0.18))
		var k := int(t * 10.0)
		for i in n:
			if (i + k) % 3 == 0 and t < lift_time(i, n, cfg) and is_instance_valid(_pieces[i]):
				FxBursts.emit(_world, FxBursts.SPARKS, _homes[i].origin + Vector3.UP * 0.6, Vector3.UP, color, 4, 3.5,
						0.5, 0.35)
	if not _hummed and t >= lift:
		_hummed = true
		Audio.play("recycleur_envol", _spot)
		_shake(float(cfg.get("lift_shake", 0.2)), Vector3.ZERO, 0.0)
	var parts := maxi(part_count(), 1)
	for i in n:
		if _snapped[i] or t < land_time(i, n, cfg):
			continue
		_snapped[i] = true
		landed += 1
		var at := slot(i)
		var big := _pieces[i] is StaticBody3D
		Audio.play("recycleur_emboite", at)
		FxBursts.emit(_world, FxBursts.SPARKS, at, _dirs[i], color, int(cfg.get("snap_sparks", 14)) * (2 if big else 1),
				7.0, 0.7, 0.5)
		# Petite vibration à chaque pièce posée : secousse d'écran (et donc manette, HeroCamera.add_shake → rumble)
		_shake(float(cfg.get("snap_shake_big" if big else "snap_shake", 0.16)), at, float(cfg.get("snap_kick_m", 0.06)))
		for p in part_count():
			if last_piece_of_part(p, n, parts) == i:
				_place_part(p)
	if not _joined and t >= join_time(n, cfg):
		_joined = true
		Audio.play("recycleur_vapeur", _spot)
		FxBursts.emit(_world, FxBursts.SMOKE, _spot + Vector3.UP * 1.5, Vector3.UP, Color(str(cfg.get("steam_color",
				"#C9C4BC"))), int(cfg.get("steam_count", 26)), 3.5, 3.2, 1.6, 1.2)
		FxBursts.emit(_world, FxBursts.FLARE, _spot + Vector3.UP * 2.2, Vector3.UP, Color(str(cfg.get("glow_color",
				"#FF7A1F"))), 1, 0.0, 6.0, 0.35)
		_shake(float(cfg.get("join_shake", 0.45)), _spot, float(cfg.get("join_kick_m", 0.25)))
		_end_build()
		if _world != null and _world.is_inside_tree():
			_flash = OmniLight3D.new()
			_flash.light_color = Color(str(cfg.get("glow_color", "#FF7A1F")))
			_flash.light_energy = float(cfg.get("flash_energy", 6.0))
			_flash.omni_range = float(cfg.get("flash_range", 12.0))
			_world.add_child(_flash)
			_flash.global_position = _spot + Vector3.UP * 2.0
	if is_instance_valid(_flash):
		_flash.light_energy = maxf(_flash.light_energy - delta * float(cfg.get("flash_energy", 6.0)) / 0.6, 0.0)
	if not _roared and t >= roar_time(n, cfg):
		_roared = true
		Audio.play("bos_grand_recycleur_intro", _spot)
		_shake(float(cfg.get("roar_shake", 0.6)), _spot, float(cfg.get("roar_kick_m", 0.3)))
	if not _revealed and t >= reveal_time(n, cfg):
		_revealed = true
		revealed.emit()


## Une pièce du boss se pose : elle apparaît d'un bloc, tombe en place, rougeoie ; choc plus fort.
func _place_part(p: int) -> void:
	parts_built += 1
	if p < _part_time.size():
		_part_time[p] = t
	var at := part_center(p)
	FxBursts.emit(_world, FxBursts.FLARE, at, Vector3.UP, Color(str(cfg.get("glow_color", "#FF7A1F"))), 1, 0.0,
			float(cfg.get("snap_flare_m", 1.6)) * 1.4, 0.22)
	FxBursts.emit(_world, FxBursts.SPARKS, at, Vector3.UP, Color(str(cfg.get("spark_color", "#FFB347"))),
			int(cfg.get("snap_sparks", 14)) * 2, 8.0, 0.8, 0.5)


## Tremblement au sol en attendant son tour, vol en arc vers sa pièce, accroché contre elle jusqu'à ce qu'elle se pose,
## puis il s'y fond (`absorb_s`).
func _fly() -> void:
	var n := _pieces.size()
	var parts := maxi(part_count(), 1)
	var absorb := maxf(float(cfg.get("absorb_s", 0.22)), 0.01)
	for i in n:
		var p := _pieces[i]
		if not is_instance_valid(p):
			continue
		var home := _homes[i]
		var up := lift_time(i, n, cfg)
		var land := land_time(i, n, cfg)
		if t < up:
			# Tremble de plus en plus à l'approche de son envol
			var near := clampf(1.0 - (up - t) / maxf(float(cfg.get("tremble_lead_s", 1.2)), 0.1), 0.15, 1.0)
			var amp := float(cfg.get("shake_m", 0.04)) * near
			var j := Vector3(sin(t * 53.0 + i), absf(sin(t * 41.0 + i * 2.0)), cos(t * 47.0 + i)) * amp
			p.global_transform = Transform3D(home.basis.rotated(Vector3.UP, sin(t * 37.0 + i) * amp * 0.5), home.origin + j)
			continue
		var to := slot(i)
		var sc0 := float(cfg.get("slot_scale", 0.85))
		if t < land:
			var u := clampf((t - up) / maxf(land - up, 0.05), 0.0, 1.0)
			var e := u * u * (3.0 - 2.0 * u)
			var apex := float(cfg.get("apex_m", 6.0)) * (1.0 - 0.4 * float(i % 2))
			var pos := RecyclerScraps.arc(home.origin, to, apex, e)
			var spin := Basis(Vector3(0.3, 1.0, 0.2).normalized(), TAU * e * (1.0 + 0.5 * float(i % 3)))
			var shrink := lerpf(1.0, sc0, e)
			p.global_transform = Transform3D((spin * home.basis.orthonormalized()).scaled(home.basis.get_scale() * shrink), pos)
			p.visible = true
			continue
		# Accroché contre sa pièce jusqu'à ce qu'elle se pose, puis il s'y fond
		var part := part_of_piece(i, n, parts)
		var placed_at := land_time(last_piece_of_part(part, n, parts), n, cfg)
		var k := clampf((t - placed_at) / absorb, 0.0, 1.0) if t >= placed_at else 0.0
		var sc := lerpf(sc0, 0.05, k * k)
		var inward := to.lerp(part_center(part), k)
		p.global_transform = Transform3D(home.basis.orthonormalized().scaled(home.basis.get_scale() * sc), inward)
		p.visible = k < 1.0


## Pièces du boss : affichées d'un bloc à leur pose, chute avec rebond (`lego.drop_s`), soudure qui refroidit.
func _apply() -> void:
	if not is_instance_valid(_model):
		return
	if _joined or _build_mats.is_empty():
		_model.visible = _joined or parts_built > 0 or _build_mats.is_empty() and landed > 0
		return
	_model.visible = parts_built > 0
	var lg: Dictionary = cfg.get("lego", {})
	var drop_s := maxf(float(lg.get("drop_s", 0.16)), 0.01)
	var heat_s := maxf(float(lg.get("heat_s", 0.6)), 0.01)
	var on := PackedFloat32Array()
	var drop := PackedFloat32Array()
	var heat := PackedFloat32Array()
	on.resize(MAX_PARTS)
	drop.resize(MAX_PARTS)
	heat.resize(MAX_PARTS)
	for p in mini(_part_time.size(), MAX_PARTS):
		var since := t - _part_time[p]
		if _part_time[p] < 0.0 or since < 0.0:
			continue
		on[p] = 1.0
		drop[p] = drop_curve(since / drop_s)
		heat[p] = clampf(1.0 - since / heat_s, 0.0, 1.0)
	var a := PackedVector3Array()
	var b := PackedVector3Array()
	for s: Array in _segs:
		var ends := _seg_ends(int(s[0]))
		a.append(ends[0])
		b.append(ends[1])
	for m in _build_mats:
		m.set_shader_parameter("part_on", on)
		m.set_shader_parameter("part_drop", drop)
		m.set_shader_parameter("part_heat", heat)
		m.set_shader_parameter("seg_a", a)
		m.set_shader_parameter("seg_b", b)


## Chute d'une pièce qui se pose (part de `drop_m` restante) à `u` = temps / `drop_s` : 1 → 0, petit rebond sous 0
## (enfoncée puis remontée), 0 au-delà de 1,4. Pur.
static func drop_curve(u: float) -> float:
	if u <= 0.0:
		return 1.0
	if u < 1.0:
		return (1.0 - u) * (1.0 - u)
	if u < 1.4:
		return -0.12 * sin((u - 1.0) / 0.4 * PI)
	return 0.0


## Bouts (monde) du segment de l'os `b` : de l'os à la moyenne de ses enfants ; un os sans enfant prolonge son parent
## de moitié.
func _seg_ends(b: int) -> Array:
	var xf := _skeleton.global_transform
	var a := xf * _skeleton.get_bone_global_pose(b).origin
	var kids := _skeleton.get_bone_children(b)
	if kids.is_empty():
		var parent := _skeleton.get_bone_parent(b)
		if parent < 0:
			return [a, a + Vector3.UP * 0.01]
		var pa := xf * _skeleton.get_bone_global_pose(parent).origin
		return [a, a + (a - pa) * 0.5]
	var sum := Vector3.ZERO
	for k in kids:
		sum += xf * _skeleton.get_bone_global_pose(k).origin
	return [a, sum / float(kids.size())]


## Lit `lego > parts` (listes de noms d'os, des pieds aux scies) ; les os absents du squelette sont ignorés.
func _setup_parts() -> void:
	if _skeleton == null:
		return
	var lg: Dictionary = cfg.get("lego", {})
	for names: Array in lg.get("parts", []):
		var bones := PackedInt32Array()
		for nm: Variant in names:
			var b := _skeleton.find_bone(str(nm))
			if b >= 0:
				bones.append(b)
		if not bones.is_empty() and _part_bones.size() < MAX_PARTS:
			for b in bones:
				if _segs.size() < MAX_SEGS:
					_segs.append([b, _part_bones.size()])
			_part_bones.append(bones)
	_part_time.resize(_part_bones.size())
	_part_time.fill(-1.0)


## Pose les matériaux de construction (pièces) et ôte le voile de lueur additif le temps de l'entrée.
func _start_build() -> void:
	if not is_instance_valid(_model) or _part_bones.is_empty():
		return
	var parts := PackedInt32Array()
	for s: Array in _segs:
		parts.append(int(s[1]))
	var lg: Dictionary = cfg.get("lego", {})
	for node: Node in _model.find_children("*", "MeshInstance3D", true, false):
		var mi := node as MeshInstance3D
		if mi.mesh == null:
			continue
		for s in mi.mesh.get_surface_count():
			var src: Material = mi.get_surface_override_material(s)
			_saved_surfaces.append([mi, s, src])
			if src == null:
				src = mi.mesh.surface_get_material(s)
			var m := make_material(src as BaseMaterial3D, lg)
			m.set_shader_parameter("seg_part", parts)
			m.set_shader_parameter("seg_count", _segs.size())
			mi.set_surface_override_material(s, m)
			_build_mats.append(m)
		if mi.material_overlay != null:
			_saved_overlays.append([mi, mi.material_overlay])
			mi.material_overlay = null


## Matériau de construction reprenant l'aspect de `src` (albédo, normales, rugosité, métal, liseré).
static func make_material(src: BaseMaterial3D, lg: Dictionary) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = LEGO_SHADER
	if src != null:
		m.set_shader_parameter("albedo_tex", src.albedo_texture)
		m.set_shader_parameter("use_tex", src.albedo_texture != null)
		m.set_shader_parameter("albedo_color", src.albedo_color)
		m.set_shader_parameter("use_normal", src.normal_enabled and src.normal_texture != null)
		m.set_shader_parameter("normal_tex", src.normal_texture)
		m.set_shader_parameter("normal_depth", src.normal_scale)
		m.set_shader_parameter("roughness", src.roughness)
		m.set_shader_parameter("metallic", src.metallic)
		m.set_shader_parameter("specular", src.metallic_specular)
		m.set_shader_parameter("rim", src.rim if src.rim_enabled else 0.0)
		m.set_shader_parameter("rim_tint", src.rim_tint)
	else:
		m.set_shader_parameter("use_tex", false)
	m.set_shader_parameter("drop_m", float(lg.get("drop_m", 0.7)))
	m.set_shader_parameter("hot_color", Color(str(lg.get("hot_color", "#FF8A2A"))))
	m.set_shader_parameter("hot_energy", float(lg.get("hot_energy", 3.0)))
	return m


## Rend au boss sa matière et son voile de lueur (une seule fois).
func _end_build() -> void:
	for e: Array in _saved_surfaces:
		if is_instance_valid(e[0]):
			(e[0] as MeshInstance3D).set_surface_override_material(int(e[1]), e[2])
	for e: Array in _saved_overlays:
		if is_instance_valid(e[0]):
			(e[0] as MeshInstance3D).material_overlay = e[1]
	_saved_surfaces.clear()
	_saved_overlays.clear()
	_build_mats.clear()


## Scies : immobiles pendant la construction, puis de 0 au plein régime ; le son monte avec elles.
func _spin_up(_delta: float) -> void:
	var n := _pieces.size()
	var k := spin_power(t, n, cfg)
	if is_instance_valid(_rouages):
		_rouages.set("power", k)
	var sp: Dictionary = cfg.get("spin", {})
	if not _spun and t >= spin_start(n, cfg):
		_spun = true
		var path := str(sp.get("sound", ""))
		if path != "" and ResourceLoader.exists(path):
			_spin_sound = AudioStreamPlayer.new()
			_spin_sound.stream = load(path)
			_spin_sound.bus = str(sp.get("bus", "Effets"))
			add_child(_spin_sound)
			_spin_sound.play()
	if is_instance_valid(_spin_sound):
		var pitch: Array = sp.get("pitch", [0.45, 1.0])
		_spin_sound.pitch_scale = lerpf(float(pitch[0]), float(pitch[1]), k)
		var vol: Array = sp.get("volume_db", [-18.0, -2.0])
		var fade := clampf((t - spin_end(n, cfg)) / maxf(float(sp.get("fade_s", 1.2)), 0.05), 0.0, 1.0)
		_spin_sound.volume_db = lerpf(float(vol[0]), float(vol[1]), k) - 40.0 * fade * fade


## Gros plan sur les scies (`spin`) : la caméra du plan quitte la caméra de jeu pendant `in_s`, tient pendant la
## montée en régime (léger travelling avant), puis revient sur la caméra de jeu pendant `out_s`. Héros local seulement ;
## coupé par Options > Jeu > « Plans cinématiques : désactivé ».
func _closeup() -> void:
	var n := _pieces.size()
	var start := join_time(n, cfg)
	var stop := roar_time(n, cfg)
	if not _cinematic or t < start:
		return
	if t >= stop:
		_release_camera()
		return
	if _cam == null:
		var vp := get_viewport()
		_game_cam = vp.get_camera_3d() if vp != null else null
		if _game_cam == null or _skeleton == null or _world == null or not _world.is_inside_tree():
			_cinematic = false
			return
		_cam = Camera3D.new()
		_cam.name = "GrosPlanScies"
		_world.add_child(_cam)
		_cam.global_transform = _game_cam.global_transform
		_cam.fov = _game_cam.fov
		_cam.make_current()
	var sp: Dictionary = cfg.get("spin", {})
	var target := _saws_center()
	var front := (_facing * Vector3.BACK)
	front.y = 0.0
	front = front.normalized() if front.length() > 0.01 else Vector3.BACK
	var side := front.cross(Vector3.UP).normalized()
	var a := spin_start(n, cfg)
	var b := spin_end(n, cfg)
	var push := clampf((t - a) / maxf(b - a, 0.01), 0.0, 1.0)
	var dist := lerpf(float(sp.get("dist_m", 4.2)), float(sp.get("dist_end_m", 3.2)), push)
	var pos := target + front * dist + side * float(sp.get("side_m", 1.0)) + Vector3.UP * float(sp.get("up_m", 0.4))
	pos = _clear_shot(target, pos)
	var shot := Transform3D(Basis.looking_at(target - pos, Vector3.UP), pos)
	var fov := float(sp.get("fov_deg", 50.0))
	var in_s := maxf(float(sp.get("in_s", 0.6)), 0.05)
	var out_s := maxf(float(sp.get("out_s", 0.5)), 0.05)
	var xf := shot
	var f := fov
	if t < start + in_s:
		var u := _ease((t - start) / in_s)
		xf = _game_cam.global_transform.interpolate_with(shot, u)
		f = lerpf(_game_cam.fov, fov, u)
	elif t > stop - out_s:
		var u := _ease((t - (stop - out_s)) / out_s)
		xf = shot.interpolate_with(_game_cam.global_transform, u)
		f = lerpf(fov, _game_cam.fov, u)
	_cam.global_transform = xf
	_cam.fov = f


## Milieu des scies (os `lego > saw_bones`, sinon le haut du boss).
func _saws_center() -> Vector3:
	var names: Array = (cfg.get("spin", {}) as Dictionary).get("bones", [])
	var sum := Vector3.ZERO
	var k := 0
	if _skeleton != null:
		for nm: Variant in names:
			var b := _skeleton.find_bone(str(nm))
			if b >= 0:
				sum += _skeleton.global_transform * _skeleton.get_bone_global_pose(b).origin
				k += 1
	return sum / float(k) if k > 0 else _spot + Vector3.UP * float(cfg.get("body_height_m", 4.6)) * 0.8


## Rapproche la caméra du plan si un mur la sépare des scies (calque du décor, corps du boss exclu).
func _clear_shot(target: Vector3, pos: Vector3) -> Vector3:
	if _world == null or not (_world is Node3D):
		return pos
	var space := (_world as Node3D).get_world_3d().direct_space_state
	var q := PhysicsRayQueryParameters3D.create(target, pos, 1)
	if _boss is CollisionObject3D:
		q.exclude = [(_boss as CollisionObject3D).get_rid()]
	var hit := space.intersect_ray(q)
	if hit.is_empty():
		return pos
	return (hit["position"] as Vector3).lerp(target, 0.15)


static func _ease(u: float) -> float:
	var k := clampf(u, 0.0, 1.0)
	return k * k * (3.0 - 2.0 * k)


func _release_camera() -> void:
	if _cam == null:
		return
	if is_instance_valid(_game_cam) and _game_cam.is_inside_tree():
		_game_cam.make_current()
	if is_instance_valid(_cam):
		_cam.queue_free()
	_cam = null


## Secousse (trauma) et coup de caméra directionnel depuis `from` (rien si `kick_m` vaut 0).
func _shake(trauma: float, from: Vector3, kick_m: float) -> void:
	var fb := get_node_or_null(^"/root/Feedback")
	if fb == null:
		return
	fb.call("shake", trauma)
	if kick_m <= 0.0:
		return
	var hero: Node3D = fb.call("local_hero")
	if hero != null and hero.has_method("add_kick_m"):
		hero.call("add_kick_m", kick_m, hero.global_position - from)
