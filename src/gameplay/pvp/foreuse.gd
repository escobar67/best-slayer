extends StaticBody3D
## Foreuse d'une équipe du Débordement (GDD multijoueur-pvp.md D2 R1, R3, R5 ; F-P9, F-P10) : la structure à défendre au
## fond de chaque moitié. Elle perd des PV quand sa moitié déborde (le directeur appelle `lose`) et sous les coups des
## héros adverses pendant une Brèche (`on_damage`, via `Combat.apply`) : 1 PV par coup (0,5 si un défenseur est proche),
## au plus 3 coups comptés par seconde et par héros. Ni ses alliés, ni les monstres ne la blessent. À 0 PV : `destroyed`.
##
## Collision : calque 1 (décor : on ne la traverse pas) et 4 (cible des requêtes de coups des héros). Elle n'est pas dans
## le groupe « enemy » : ni l'aide à la visée, ni l'XP, ni le compteur de vague ne la voient.
## Présentation : « La Remontée », un carottier gothique (`foreuse_look.gd`, modèle Blender) : la carotte monte avec la
## PRESSION de la moitié (`set_pressure`, poussée par le directeur), la coque s'abîme avec les PV. Machine identique pour
## les deux équipes (plus d'anneau de couleur d'équipe : la distinction passe par le HUD).

const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const ForeuseLook := preload("res://src/gameplay/pvp/foreuse_look.gd")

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
## Vrai si les Brèches sont ouvertes (fourni par le directeur) : seule fenêtre où un héros adverse peut la frapper
## (GDD D2 R5). Sans directeur (essai de la Foreuse seule) : toujours vrai.
var breach_open: Callable = func() -> bool: return true
## Couleur relative de l'équipe pour le joueur de ce poste (HUD, lots ultérieurs) : plus aucun effet sur la machine.
var ring_color := Color("#e8f6ff")
## Pression de la moitié : monstres vivants pondérés / seuil de débordement (≥ 1 = la moitié déborde).
var pressure := 0.0
## Présentation (carottier) ; null si le modèle manque.
var look: Node3D

var _limiter := Rules.HitLimiter.new()


## Prépare la Foreuse de `team` : rayon et hauteur de `layout`, PV de `deb.foreuse.health`.
func setup(team: String, layout: Dictionary, p_deb: Dictionary, _steel: Material = null, _rust: Material = null) -> void:
	pvp_team = team
	deb = p_deb
	max_health = float((deb.get("foreuse", {}) as Dictionary).get("health", 1200.0))
	health = max_health
	name = "Foreuse_" + team
	collision_layer = 1 | 4
	collision_mask = 0
	add_to_group("pvp_foreuse")
	var radius := float(layout.get("foreuse_radius", 3.0))
	var height := float(layout.get("foreuse_height", 4.0))
	# L'avant du modèle (+Z, ouvert entre deux étriers) regarde le centre de l'arène
	var yaw := -PI * 0.5 * Rules.side(team)
	var shape := CollisionShape3D.new()
	shape.name = "Couronne"
	var cyl := CylinderShape3D.new()
	cyl.radius = radius
	cyl.height = height
	shape.shape = cyl
	shape.position.y = height * 0.5
	add_child(shape)
	# Étriers : une boîte par contrefort (`layout.foreuse_stirrups`), dans le repère du modèle
	var st: Dictionary = layout.get("foreuse_stirrups", {})
	var size: Array = st.get("size", [1.2, 5.0, 0.7])
	var angles: Array = st.get("angles_deg", [])
	for i in angles.size():
		var a: Variant = angles[i]
		var cs := CollisionShape3D.new()
		cs.name = "Etrier%d" % i
		var box := BoxShape3D.new()
		box.size = Vector3(float(size[0]), float(size[1]), float(size[2]))
		cs.shape = box
		var ang := deg_to_rad(float(a)) + yaw
		cs.position = Vector3(cos(ang), 0.0, -sin(ang)) * float(st.get("radius", 3.6)) + Vector3(0, float(size[1]) * 0.5, 0)
		cs.rotation.y = ang
		add_child(cs)
	look = ForeuseLook.new()
	add_child(look)
	look.rotation.y = yaw
	if not look.build(deb.get("foreuse_look", {})):
		look.queue_free()
		look = null


## Pression de la moitié (monstres vivants pondérés / seuil de débordement), poussée par le directeur : la carotte
## monte avec elle. Exemple : 11 monstres pour un seuil de 22 → `set_pressure(0.5)`.
func set_pressure(p_ratio: float) -> void:
	pressure = maxf(p_ratio, 0.0)
	if look != null:
		look.set_pressure(pressure)


## Couleur relative de l'équipe (le directeur la pose) : gardée pour le HUD, sans effet sur la machine.
func set_ring_color(c: Color) -> void:
	ring_color = c


## Interface de combat (`Combat.apply`) : jamais invulnérable tant qu'elle tient ; équipe à part (« structure »).
func combat_profile() -> Dictionary:
	return {"armor": 0.0, "resist": {}, "invulnerable": false, "dead": is_dead, "team": "structure"}


## Seuls les coups d'un héros d'une AUTRE équipe de PvP comptent (les monstres et les alliés ne la blessent pas), et
## seulement Brèches ouvertes (GDD D2 R5 : hors Brèche, un coup à distance par-dessus le mur ne compte pas).
func incoming_multiplier(packet: RefCounted) -> float:
	var src := packet.get("source") as Node
	if not bool(breach_open.call()):
		return 0.0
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
	if look != null and before > health:
		look.hit()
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


func _process(_delta: float) -> void:
	if look == null:
		return
	look.set_health_ratio(ratio())
	if is_dead:
		look.collapse()
