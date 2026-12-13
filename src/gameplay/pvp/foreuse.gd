extends StaticBody3D
## Foreuse d'une équipe du Débordement (GDD multijoueur-pvp.md D2 R1, R3, R5 ; F-P9, F-P10) : la structure à défendre au
## fond de chaque moitié. Elle perd des PV quand sa moitié déborde (le directeur appelle `lose`) et sous les coups des
## héros adverses pendant une Brèche (`on_damage`, via `Combat.apply`) : 1 PV par coup (0,5 si un défenseur est proche),
## au plus 3 coups comptés par seconde et par héros. Ni ses alliés, ni les monstres ne la blessent. À 0 PV : `destroyed`.
##
## Collision : calque 1 (décor : on ne la traverse pas) et 4 (cible des requêtes de coups des héros). Elle n'est pas dans
## le groupe « enemy » : ni l'aide à la visée, ni l'XP, ni le compteur de vague ne la voient.
## Présentation : socle octogonal, quatre jambes, mèche conique qui tourne (plus vite quand la moitié déborde), anneau
## lumineux à la couleur relative de l'équipe (clair = la mienne, rose = l'adverse ; GDD D6 option A).

const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")

signal health_changed(team: String, hp: float, max_hp: float)
signal hit_by_hero(team: String, attacker: Node)
signal destroyed(team: String)

## Équipe propriétaire (« rouge » ou « bleu »).
var pvp_team := ""
var max_health := 1200.0
var health := 1200.0
## Vrai quand la Foreuse est à 0.
var is_dead := false
## Réglages du mode (`pvp.json > modes.debordement`).
var deb: Dictionary = {}
## Horloge de partie (s) fournie par le directeur, pour la coque d'ouverture et le plafond de coups.
var clock: Callable = func() -> float: return 0.0
## Vrai si un défenseur vivant de l'équipe est à moins de `defended_radius` m (fourni par le directeur).
var defended: Callable = func() -> bool: return false
## Couleur de l'anneau (relative au joueur de ce poste).
var ring_color := Color("#e8f6ff")
## Vitesse de la mèche (tours par seconde) : 0,25 au repos, jusqu'à 1,5 quand la moitié déborde.
var spin := 0.25

var _limiter := Rules.HitLimiter.new()
var _bit: Node3D
var _ring_mat: StandardMaterial3D
var _flash := 0.0


## Prépare la Foreuse de `team` : rayon et hauteur de `layout`, PV de `deb.foreuse.health`.
func setup(team: String, layout: Dictionary, p_deb: Dictionary, steel: Material = null, rust: Material = null) -> void:
	pvp_team = team
	deb = p_deb
	max_health = float((deb.get("foreuse", {}) as Dictionary).get("health", 1200.0))
	health = max_health
	name = "Foreuse_" + team
	collision_layer = 1 | 4
	collision_mask = 0
	add_to_group("pvp_foreuse")
	var radius := float(layout.get("foreuse_radius", 2.0))
	var height := float(layout.get("foreuse_height", 5.5))
	var shape := CollisionShape3D.new()
	var cyl := CylinderShape3D.new()
	cyl.radius = radius
	cyl.height = height
	shape.shape = cyl
	shape.position.y = height * 0.5
	add_child(shape)
	_build_look(radius, height, steel, rust)


## Couleur relative de l'anneau (le directeur la pose selon l'équipe du joueur de ce poste).
func set_ring_color(c: Color) -> void:
	ring_color = c
	if _ring_mat != null:
		_ring_mat.albedo_color = c
		_ring_mat.emission = c


## Interface de combat (`Combat.apply`) : jamais invulnérable tant qu'elle tient ; équipe à part (« structure »).
func combat_profile() -> Dictionary:
	return {"armor": 0.0, "resist": {}, "invulnerable": false, "dead": is_dead, "team": "structure"}


## Seuls les coups d'un héros d'une AUTRE équipe de PvP comptent (les monstres et les alliés ne la blessent pas).
func incoming_multiplier(packet: RefCounted) -> float:
	var src := packet.get("source") as Node
	if src == null or not is_instance_valid(src) or src.get("pvp_team") == null:
		return 0.0
	var team := str(src.get("pvp_team"))
	return 1.0 if team != "" and team != pvp_team else 0.0


## Coup d'un héros adverse (après `incoming_multiplier`) : F-P10, indépendant du build. Le paquet garde comme dégâts
## les PV vraiment retirés (0 si le plafond de coups est atteint).
func on_damage(_amount: int, packet: RefCounted) -> void:
	var src := packet.get("source") as Node
	var t := float(clock.call())
	var per_s := int((deb.get("foreuse", {}) as Dictionary).get("hits_per_s", 3))
	if is_dead or src == null or not _limiter.admit(src.get_instance_id(), t, per_s):
		packet.set("final_damage", 0)
		return
	var before := health
	lose(Rules.hero_hit_loss(bool(defended.call()), deb), t)
	packet.set("final_damage", 1 if before > health else 0)
	_flash = 1.0
	hit_by_hero.emit(pvp_team, src)


## Retire `amount` PV (coque d'ouverture comprise) au temps de partie `t`.
func lose(amount: float, t: float) -> void:
	if is_dead or amount <= 0.0:
		return
	health = Rules.apply_loss(health, amount, max_health, t, deb)
	health_changed.emit(pvp_team, health, max_health)
	if health <= 0.0:
		is_dead = true
		destroyed.emit(pvp_team)


## Répare `ratio` × PV max (récompense du boss commun), dans la limite du maximum.
func repair(ratio: float) -> void:
	if is_dead:
		return
	health = minf(max_health, health + ratio * max_health)
	health_changed.emit(pvp_team, health, max_health)


func ratio() -> float:
	return health / max_health if max_health > 0.0 else 0.0


func _process(delta: float) -> void:
	if _bit != null:
		_bit.rotate_y(TAU * spin * delta)
	if _ring_mat != null:
		_flash = maxf(0.0, _flash - delta * 4.0)
		_ring_mat.emission_energy_multiplier = 2.0 + 4.0 * _flash + 1.5 * (1.0 - ratio())


func _build_look(radius: float, height: float, steel: Material, rust: Material) -> void:
	var dark := StandardMaterial3D.new()
	dark.albedo_color = Color("#2a2e34")
	dark.roughness = 0.8
	dark.metallic = 0.5
	var steel_m := steel if steel != null else dark
	var rust_m := rust if rust != null else dark
	var base := MeshInstance3D.new()
	var bm := CylinderMesh.new()
	bm.radial_segments = 8
	bm.top_radius = radius * 1.05
	bm.bottom_radius = radius * 1.2
	bm.height = 0.8
	base.mesh = bm
	base.position.y = 0.4
	base.material_override = steel_m
	add_child(base)
	for i in 4:
		var leg := MeshInstance3D.new()
		var lm := BoxMesh.new()
		lm.size = Vector3(0.35, height - 0.6, 0.35)
		leg.mesh = lm
		var a := TAU * (float(i) + 0.5) / 4.0
		leg.position = Vector3(cos(a) * radius * 0.85, 0.8 + (height - 0.6) * 0.5 - 0.4, sin(a) * radius * 0.85)
		leg.material_override = rust_m
		add_child(leg)
	var cap := MeshInstance3D.new()
	var cm := CylinderMesh.new()
	cm.radial_segments = 8
	cm.top_radius = radius * 0.7
	cm.bottom_radius = radius * 0.95
	cm.height = 0.6
	cap.mesh = cm
	cap.position.y = height - 0.3
	cap.material_override = steel_m
	add_child(cap)
	_bit = Node3D.new()
	_bit.position.y = 0.8
	add_child(_bit)
	var cone := MeshInstance3D.new()
	var co := CylinderMesh.new()
	co.radial_segments = 6
	co.top_radius = radius * 0.55
	co.bottom_radius = 0.05
	co.height = height - 1.6
	cone.mesh = co
	cone.position.y = (height - 1.6) * 0.5
	cone.material_override = rust_m
	_bit.add_child(cone)
	for i in 3:
		var fin := MeshInstance3D.new()
		var fm := BoxMesh.new()
		fm.size = Vector3(0.1, height - 1.8, radius * 0.9)
		fin.mesh = fm
		fin.position.y = (height - 1.8) * 0.5 + 0.2
		fin.rotation.y = TAU * float(i) / 3.0
		fin.material_override = steel_m
		_bit.add_child(fin)
	_ring_mat = StandardMaterial3D.new()
	_ring_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_ring_mat.emission_enabled = true
	_ring_mat.albedo_color = ring_color
	_ring_mat.emission = ring_color
	_ring_mat.emission_energy_multiplier = 2.0
	var ring := MeshInstance3D.new()
	var tm := CylinderMesh.new()
	tm.top_radius = radius * 1.06
	tm.bottom_radius = radius * 1.06
	tm.height = 0.22
	tm.radial_segments = 16
	ring.mesh = tm
	ring.position.y = height - 0.75
	ring.material_override = _ring_mat
	ring.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(ring)
