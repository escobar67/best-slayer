extends Node
## Apparition R1 du Grand Recycleur (choix de Juan David du 2026-12-10) : ses morceaux, posés dans l'arène depuis le
## début de la partie (src/levels/recycler_scraps.gd), s'arrachent du sol et volent jusqu'à lui pour l'assembler.
## Remplace la sortie de terre quand `bosses.json > <boss> > arrival > style` vaut "assemble" ET que l'arène a des
## morceaux (groupe `recycler_scraps`) ; sinon le boss sort de terre comme avant.
##
## Déroulé (secondes depuis l'apparition, bloc `arrival` du boss) :
##   1. 0 → `lift_t` : les morceaux tremblent et grincent (`porte_grincement`), étincelles ; la caméra cadre la place.
##   2. `lift_t` → `fly_end` : ils s'arrachent du sol l'un après l'autre (`stagger_s`) et volent en arc, aimantés, vers
##      leur place autour du boss (`slots`) ; ronflement d'aimant (`recycleur_envol`).
##   3. À chaque arrivée : choc métallique (`recycleur_emboite`), gerbe, petite secousse.
##   4. `join_t` : jet de vapeur (`recycleur_vapeur`), éclair, les morceaux disparaissent et le boss est là ; cri
##      (`roar_t`), secousse et coup de caméra ; carte-titre à `reveal_t`.
##
## Présentation seulement (ADR-0005) : le corps du boss est à sa place dès l'apparition (invulnérable en INTRO) ; seul
## le nœud visuel est caché puis montré. Les collisions des gros morceaux sont coupées dès le début de l'entrée (le
## corps du boss ne doit pas buter dedans) et reviennent à sa mort, quand ils retombent (`RecyclerScraps.scatter`).

signal revealed

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const RecyclerScraps := preload("res://src/levels/recycler_scraps.gd")
const INTRO_META := &"intro_focus"

var cfg := {}
var intro := 5.0
var t := 0.0
var done := false
var scraps: Node3D
var _boss: Node3D
var _model: Node3D
var _world: Node
var _rest := Transform3D.IDENTITY
var _spot := Vector3.ZERO
var _facing := Basis.IDENTITY
var _pieces: Array[Node3D] = []
var _homes: Array[Transform3D] = []
var _lifted: Array[bool] = []
var _snapped: Array[bool] = []
var _creaked := false
var _hummed := false
var _joined := false
var _roared := false
var _revealed := false
var _spark_left := 0.0
var _flash: OmniLight3D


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
	if not is_assemble(data) or scraps_in(boss.get_tree()) == null:
		return -1.0
	return float((data["arrival"] as Dictionary).get("reveal_t", 4.2))


## Instant d'envol du morceau `i` (pur).
static func lift_time(i: int, c: Dictionary) -> float:
	return float(c.get("lift_t", 0.8)) + float(c.get("stagger_s", 0.12)) * i


## Instant d'arrivée du morceau `i` (pur) : tous arrivés avant `join_t`.
static func land_time(i: int, count: int, c: Dictionary) -> float:
	var fly_end := float(c.get("fly_end", 3.0))
	var first := lift_time(0, c) + float(c.get("flight_min_s", 1.2))
	if count <= 1:
		return minf(first, fly_end)
	return lerpf(minf(first, fly_end), fly_end, float(i) / float(count - 1))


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
	scraps.call("set_solid", false)
	scraps.call("attach_boss", boss)
	for p: Node3D in scraps.call("all_pieces"):
		_pieces.append(p)
		_homes.append(p.global_transform)
		_lifted.append(false)
		_snapped.append(false)
		p.visible = true
	boss.set_meta(INTRO_META, self)
	_apply()


## Place d'arrivée du morceau `i` autour du boss (repère du boss) : `slots` pour les gros, couronne pour les petits.
func slot(i: int) -> Vector3:
	var slots: Array = cfg.get("slots", [])
	var local := Vector3.ZERO
	if i < slots.size():
		var s: Array = slots[i]
		local = Vector3(float(s[0]), float(s[1]), float(s[2]))
	else:
		var ring: Array = cfg.get("ring", [2.0, 1.4, 4.0])
		var k := i - slots.size()
		var a := TAU * float(k) / 7.0 + 0.6
		local = Vector3(cos(a) * float(ring[0]), lerpf(float(ring[1]), float(ring[2]), fposmod(float(k) * 0.37, 1.0)),
				sin(a) * float(ring[0]))
	return _spot + _facing * local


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
	if t >= intro:
		finish()


## Fin : le boss visible à son repère ; les morceaux restent cachés en lui jusqu'à sa mort.
func finish() -> void:
	if done:
		return
	done = true
	for p in _pieces:
		if is_instance_valid(p):
			p.visible = false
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
	if done or t >= float(cfg.get("roar_t", 3.8)):
		return null
	return _spot + Vector3.UP * float(cfg.get("aim_up_m", 2.4))


## Hauteur (m) du sujet à cadrer : large pendant le vol (on voit les morceaux arriver), serré à l'assemblage.
func focus_size_m() -> float:
	if done or t >= float(cfg.get("roar_t", 3.8)):
		return -1.0
	if t < float(cfg.get("fly_end", 3.0)):
		return float(cfg.get("frame_gather_m", 18.0))
	return float(cfg.get("frame_join_m", 9.0))


## Clip voulu : [nom, durée voulue (s), clé].
func clip_request() -> Array:
	var roar := float(cfg.get("roar_t", 3.8))
	if t >= roar:
		return ["intro", maxf(intro - roar, 0.6), "cri"]
	return ["idle", 2.4, "assemblage"]


## Grincement, envol, chocs d'emboîtement, vapeur et éclair, cri, carte-titre.
func _beats(delta: float) -> void:
	var lift := float(cfg.get("lift_t", 0.8))
	if not _creaked:
		_creaked = true
		Audio.play("porte_grincement", _spot)
	if t < lift:
		_spark_left -= delta
		if _spark_left <= 0.0:
			_spark_left = float(cfg.get("spark_every_s", 0.18))
			for i in _pieces.size():
				if i % 2 == int(t * 10.0) % 2 and is_instance_valid(_pieces[i]):
					FxBursts.emit(_world, FxBursts.SPARKS, _homes[i].origin + Vector3.UP * 0.6, Vector3.UP,
							Color(str(cfg.get("spark_color", "#FFB347"))), 4, 3.5, 0.5, 0.35)
	if not _hummed and t >= lift:
		_hummed = true
		Audio.play("recycleur_envol", _spot)
		_shake(float(cfg.get("lift_shake", 0.2)), Vector3.ZERO, 0.0)
	var big_n := int(cfg.get("big_count", 3))
	for i in _pieces.size():
		if not _snapped[i] and t >= land_time(i, _pieces.size(), cfg):
			_snapped[i] = true
			if i < big_n or i % 3 == 0:
				Audio.play("recycleur_emboite", slot(i))
			FxBursts.emit(_world, FxBursts.SPARKS, slot(i), (slot(i) - _spot).normalized(),
					Color(str(cfg.get("spark_color", "#FFB347"))), int(cfg.get("snap_sparks", 14)), 7.0, 0.7, 0.5)
			_shake(float(cfg.get("snap_shake", 0.12)) * (1.6 if i < big_n else 1.0), Vector3.ZERO, 0.0)
	if not _joined and t >= float(cfg.get("join_t", 3.2)):
		_joined = true
		Audio.play("recycleur_vapeur", _spot)
		FxBursts.emit(_world, FxBursts.SMOKE, _spot + Vector3.UP * 1.5, Vector3.UP, Color(str(cfg.get("steam_color",
				"#C9C4BC"))), int(cfg.get("steam_count", 26)), 3.5, 3.2, 1.6, 1.2)
		FxBursts.emit(_world, FxBursts.FLARE, _spot + Vector3.UP * 2.2, Vector3.UP, Color(str(cfg.get("glow_color",
				"#FF7A1F"))), 1, 0.0, 6.0, 0.35)
		_shake(float(cfg.get("join_shake", 0.45)), _spot, float(cfg.get("join_kick_m", 0.25)))
		if _world != null and _world.is_inside_tree():
			_flash = OmniLight3D.new()
			_flash.light_color = Color(str(cfg.get("glow_color", "#FF7A1F")))
			_flash.light_energy = float(cfg.get("flash_energy", 6.0))
			_flash.omni_range = float(cfg.get("flash_range", 12.0))
			_world.add_child(_flash)
			_flash.global_position = _spot + Vector3.UP * 2.0
	if is_instance_valid(_flash):
		_flash.light_energy = maxf(_flash.light_energy - delta * float(cfg.get("flash_energy", 6.0)) / 0.6, 0.0)
	if not _roared and t >= float(cfg.get("roar_t", 3.8)):
		_roared = true
		Audio.play("bos_grand_recycleur_intro", _spot)
		_shake(float(cfg.get("roar_shake", 0.6)), _spot, float(cfg.get("roar_kick_m", 0.3)))
	if not _revealed and t >= float(cfg.get("reveal_t", 4.2)):
		_revealed = true
		revealed.emit()


## Tremblement au sol, puis vol en arc de chaque morceau vers sa place ; cachés dans la vapeur à `join_t`.
func _fly() -> void:
	var join := float(cfg.get("join_t", 3.2))
	for i in _pieces.size():
		var p := _pieces[i]
		if not is_instance_valid(p):
			continue
		var home := _homes[i]
		var up := lift_time(i, cfg)
		if t < up:
			var amp := float(cfg.get("shake_m", 0.04)) * clampf(t / maxf(up, 0.01), 0.2, 1.0)
			var j := Vector3(sin(t * 53.0 + i), absf(sin(t * 41.0 + i * 2.0)), cos(t * 47.0 + i)) * amp
			p.global_transform = Transform3D(home.basis.rotated(Vector3.UP, sin(t * 37.0 + i) * amp * 0.5), home.origin + j)
			continue
		var land := land_time(i, _pieces.size(), cfg)
		var u := clampf((t - up) / maxf(land - up, 0.05), 0.0, 1.0)
		var e := u * u * (3.0 - 2.0 * u)
		var to := slot(i)
		var pos := RecyclerScraps.arc(home.origin, to, float(cfg.get("apex_m", 6.0)) * (1.0 - 0.4 * float(i % 2)), e)
		var spin := Basis(Vector3(0.3, 1.0, 0.2).normalized(), TAU * e * (1.0 + 0.5 * float(i % 3)))
		var shrink := lerpf(1.0, float(cfg.get("slot_scale", 0.8)), e)
		p.global_transform = Transform3D((spin * home.basis.orthonormalized()).scaled(home.basis.get_scale() * shrink), pos)
		p.visible = t < join


func _apply() -> void:
	if is_instance_valid(_model):
		_model.visible = t >= float(cfg.get("join_t", 3.2))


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
