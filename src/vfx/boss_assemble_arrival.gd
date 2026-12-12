extends Node
## Apparition R1 du Grand Recycleur (choix de Juan David du 2026-12-10) : ses morceaux, posés dans l'arène depuis le
## début de la partie (src/levels/recycler_scraps.gd : 3 épaves au sol, des débris dans toute l'aire de jeu et d'autres
## dans le décor), s'arrachent l'un après l'autre et volent jusqu'à lui ; chacun qui se pose le construit un peu plus.
## Remplace la sortie de terre quand `bosses.json > <boss> > arrival > style` vaut "assemble" ET que l'arène a des
## morceaux (groupe `recycler_scraps`) ; sinon le boss sort de terre comme avant.
##
## Refonte du 2026-12-12 (retour de Juan David : « seuls 3-4 morceaux se rejoignent, puis le boss apparaît d'un
## coup ») : avant, tous les morceaux partaient presque ensemble, s'entassaient en ~1 s autour du boss (les lointains
## hors du cadre), puis disparaissaient dans la vapeur et le modèle entier surgissait. Désormais :
##   1. 0 → `lift_t` : les morceaux tremblent et grincent (`porte_grincement`), étincelles ; la caméra cadre la place.
##   2. Ils partent un à un, dans l'ordre du tour de l'arène (angle autour du boss), et volent `flight_s` en arc.
##      Les arrivées sont espacées de `snap_every_s` (resserré si besoin pour finir avant `build_end_t`).
##   3. À chaque arrivée : choc métallique (`recycleur_emboite`), gerbe, petite secousse d'écran et vibration de la
##      manette (Feedback.shake → rumble) ; le morceau s'enfonce dans le corps, qui se forme des pieds vers la tête
##      (dissolution inversée d'enemy_dissolve.gd, liseré de métal en fusion) : k morceaux posés sur n = k/n du corps.
##   4. Le dernier posé : jet de vapeur (`recycleur_vapeur`), éclair, le boss retrouve sa matière ; cri, carte-titre.
##
## Présentation seulement (ADR-0005) : le corps du boss est à sa place dès l'apparition (invulnérable en INTRO pendant
## `intro_time`, que le calendrier ne dépasse jamais) ; seul le nœud visuel est construit. Les collisions des gros
## morceaux sont coupées dès le début de l'entrée et reviennent à sa mort, quand ils retombent (`RecyclerScraps.scatter`).

signal revealed

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const RecyclerScraps := preload("res://src/levels/recycler_scraps.gd")
const EnemyDissolve := preload("res://src/vfx/enemy_dissolve.gd")
const GameData := preload("res://src/core/game_data.gd")
const INTRO_META := &"intro_focus"

var cfg := {}
var intro := 5.0
var t := 0.0
var done := false
var scraps: Node3D
## Nombre de morceaux posés sur le boss (0..n).
var landed := 0
var _boss: Node3D
var _model: Node3D
var _skeleton: Skeleton3D
var _world: Node
var _rest := Transform3D.IDENTITY
var _spot := Vector3.ZERO
var _facing := Basis.IDENTITY
## Morceaux dans l'ordre d'arrivée (tour de l'arène autour du boss), leurs places d'origine et d'arrivée.
var _pieces: Array[Node3D] = []
var _homes: Array[Transform3D] = []
var _dirs: Array[Vector3] = []
var _snapped: Array[bool] = []
var _creaked := false
var _hummed := false
var _joined := false
var _roared := false
var _revealed := false
var _spark_left := 0.0
var _flash: OmniLight3D
## Construction du corps : matériaux de dissolution, matériaux d'origine (surface → matériau), voiles de lueur ôtés.
var _build_mats: Array[ShaderMaterial] = []
var _saved_surfaces: Array = []   # [MeshInstance3D, surface, Material]
var _saved_overlays: Array = []   # [MeshInstance3D, Material]
var _built := 0.0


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


## Instant où le boss est complet (vapeur, éclair) : `join_delay_s` après le dernier morceau posé. Pur.
static func join_time(count: int, c: Dictionary) -> float:
	return land_time(maxi(count - 1, 0), count, c) + float(c.get("join_delay_s", 0.25))


## Instant du cri. Pur.
static func roar_time(count: int, c: Dictionary) -> float:
	return join_time(count, c) + float(c.get("roar_delay_s", 0.45))


## Instant de la carte-titre. Pur.
static func reveal_time(count: int, c: Dictionary) -> float:
	return join_time(count, c) + float(c.get("reveal_delay_s", 0.75))


## Part du corps formée quand `k` morceaux sur `count` sont posés (0 = rien, 1 = complet). Pur.
static func built_share(k: int, count: int) -> float:
	return 1.0 if count <= 0 else clampf(float(k) / float(count), 0.0, 1.0)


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
	_start_build()
	boss.set_meta(INTRO_META, self)
	_apply(0.0)


## Place d'arrivée du `i`-ème morceau : contre le corps, du côté d'où il vient, à la hauteur où le corps se forme.
func slot(i: int) -> Vector3:
	var n := maxi(_pieces.size(), 1)
	var h := float(cfg.get("body_height_m", 5.0)) * lerpf(0.12, 0.95, float(i) / float(maxi(n - 1, 1)))
	var dir: Vector3 = _dirs[i] if i < _dirs.size() else Vector3.FORWARD
	return _spot + dir * float(cfg.get("slot_radius_m", 1.2)) + Vector3.UP * h


func _process(delta: float) -> void:
	if done:
		return
	if not is_instance_valid(_boss) or bool(_boss.get("is_dead")):
		finish()
		return
	t += delta
	_beats(delta)
	_fly()
	_apply(delta)
	if t >= intro:
		finish()


## Fin : le boss entier, matière d'origine, à son repère ; les morceaux restent cachés en lui jusqu'à sa mort.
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


## Point visé par la caméra : la place du boss, où convergent les morceaux ; null au cri.
func focus_point() -> Variant:
	if done or t >= roar_time(_pieces.size(), cfg):
		return null
	return _spot + Vector3.UP * float(cfg.get("aim_up_m", 2.4))


## Hauteur (m) du sujet à cadrer : large au début (on voit les morceaux partir de tous côtés), puis de plus en plus
## serré à mesure que le corps se forme, jusqu'à `frame_join_m` au dernier morceau ; -1 au cri.
func focus_size_m() -> float:
	if done or t >= roar_time(_pieces.size(), cfg):
		return -1.0
	return lerpf(float(cfg.get("frame_gather_m", 18.0)), float(cfg.get("frame_join_m", 9.0)),
			built_share(landed, _pieces.size()))


## Clip voulu : [nom, durée voulue (s), clé].
func clip_request() -> Array:
	var roar := roar_time(_pieces.size(), cfg)
	if t >= roar:
		return ["intro", maxf(intro - roar, 0.6), "cri"]
	return ["idle", 2.4, "assemblage"]


## Grincement, envols, une arrivée à la fois (choc, gerbe, secousse, vibration), vapeur et éclair, cri, carte-titre.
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
	var big_n := int(cfg.get("big_count", 3))
	for i in n:
		if _snapped[i] or t < land_time(i, n, cfg):
			continue
		_snapped[i] = true
		landed += 1
		var at := slot(i)
		var big := _pieces[i] is StaticBody3D and big_n > 0
		Audio.play("recycleur_emboite", at)
		FxBursts.emit(_world, FxBursts.SPARKS, at, _dirs[i], color, int(cfg.get("snap_sparks", 14)) * (2 if big else 1),
				7.0, 0.7, 0.5)
		FxBursts.emit(_world, FxBursts.FLARE, at, _dirs[i], Color(str(cfg.get("glow_color", "#FF7A1F"))), 1, 0.0,
				float(cfg.get("snap_flare_m", 1.6)) * (1.6 if big else 1.0), 0.18)
		# Petite vibration à chaque pièce posée : secousse d'écran (et donc manette, HeroCamera.add_shake → rumble)
		_shake(float(cfg.get("snap_shake_big" if big else "snap_shake", 0.16)), at,
				float(cfg.get("snap_kick_m", 0.06)))
	var join := join_time(n, cfg)
	if not _joined and t >= join:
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


## Tremblement au sol en attendant son tour, vol en arc vers sa place, puis il s'enfonce dans le corps (`absorb_s`).
func _fly() -> void:
	var n := _pieces.size()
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
		if t < land:
			var u := clampf((t - up) / maxf(land - up, 0.05), 0.0, 1.0)
			var e := u * u * (3.0 - 2.0 * u)
			var apex := float(cfg.get("apex_m", 6.0)) * (1.0 - 0.4 * float(i % 2))
			var pos := RecyclerScraps.arc(home.origin, to, apex, e)
			var spin := Basis(Vector3(0.3, 1.0, 0.2).normalized(), TAU * e * (1.0 + 0.5 * float(i % 3)))
			var shrink := lerpf(1.0, float(cfg.get("slot_scale", 0.85)), e)
			p.global_transform = Transform3D((spin * home.basis.orthonormalized()).scaled(home.basis.get_scale() * shrink), pos)
			p.visible = true
			continue
		# Posé : il s'enfonce dans le corps et disparaît
		var k := clampf((t - land) / absorb, 0.0, 1.0)
		var sc := lerpf(float(cfg.get("slot_scale", 0.85)), 0.05, k * k)
		var inward := to.lerp(_spot + Vector3.UP * (to.y - _spot.y), k * 0.6)
		p.global_transform = Transform3D(home.basis.orthonormalized().scaled(home.basis.get_scale() * sc), inward)
		p.visible = k < 1.0


## Corps du boss : caché tant qu'aucun morceau n'est posé, puis formé à mesure (`built_share`), adouci sur `grow_s`.
func _apply(delta: float) -> void:
	if not is_instance_valid(_model):
		return
	if _joined:
		_model.visible = true
		return
	var target := built_share(landed, _pieces.size())
	var grow := maxf(float(cfg.get("grow_s", 0.2)), 0.01)
	_built = move_toward(_built, target, delta / grow * maxf(target - _built, 0.05)) if delta > 0.0 else target
	_model.visible = landed > 0
	if _build_mats.is_empty():
		return
	EnemyDissolve.set_progress(_build_mats, 1.0 - _built)
	if _skeleton != null and is_instance_valid(_skeleton):
		EnemyDissolve.set_axis(_build_mats, EnemyDissolve.body_axis(_skeleton, _model.global_position))


## Pose les matériaux de construction (dissolution inversée) et ôte le voile de lueur additif le temps de l'entrée.
func _start_build() -> void:
	if not is_instance_valid(_model):
		return
	for node: Node in _model.find_children("*", "MeshInstance3D", true, false):
		var mi := node as MeshInstance3D
		if mi.mesh == null or not mi.visible:
			continue
		for s in mi.mesh.get_surface_count():
			_saved_surfaces.append([mi, s, mi.get_surface_override_material(s)])
		if mi.material_overlay != null:
			_saved_overlays.append([mi, mi.material_overlay])
			mi.material_overlay = null
	var dcfg := EnemyDissolve.config(GameData.get_domain("feedback"))
	var b: Variant = cfg.get("build", {})
	if b is Dictionary:
		for key: String in b:
			if not key.begins_with("_"):
				dcfg[key] = b[key]
	_build_mats = EnemyDissolve.apply(_model, dcfg, Color(str(dcfg.get("edge_color", "#FF8A2A"))),
			EnemyDissolve.seed_for(_boss.get_instance_id()))
	EnemyDissolve.set_progress(_build_mats, 1.0)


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
