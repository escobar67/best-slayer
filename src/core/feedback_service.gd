extends Node
## Feedback visuel local (autoload « Feedback », ADR-0005, GDD Feedback & juice).
## Purement présentation : n'écrit JAMAIS dans la simulation, ne touche pas Engine.time_scale et ne consomme aucun
## flux de hasard de gameplay. Les décisions (cumul des arrêts, trauma) vivent dans des modèles purs testés :
##   - HitstopModel (R6, F3) : arrêts prolongés au plus long, plafond glissant 120 ms/s ;
##   - ShakeModel (R7, F2)   : trauma plafonné à 1, s'atténue au carré, roulis ≤ 2°.
##   - DamageNumberModel (R2, R5) : couleurs par type, regroupement des chiffres.
##   - ReadabilityModel (R3, R4, F1) : budget de lisibilité par priorité (P1 jamais réduit).
##
## Exemple :
##   Feedback.hitstop(Feedback.ms("heavy"), [hero_body, enemy_body])   # une Camera3D est ignorée
##   Feedback.shake(Feedback.trauma("explosion"), self)   # ignoré si `self` est un héros non local (R9)

const GameData := preload("res://src/core/game_data.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Fx := preload("res://src/core/fx.gd")
const HitstopModel := preload("res://src/core/feedback/hitstop_model.gd")
const ShakeModel := preload("res://src/core/feedback/shake_model.gd")
const DamageNumberModel := preload("res://src/core/feedback/damage_number_model.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const ReadabilityModel := preload("res://src/core/feedback/readability_model.gd")
const NumberLayout := preload("res://src/core/feedback/number_layout.gd")
const HeroReadability := preload("res://src/vfx/hero_readability.gd")
const FlashGate := preload("res://src/core/feedback/flash_gate.gd")
const SparkModel := preload("res://src/core/feedback/spark_model.gd")
const ImpactSparks := preload("res://src/vfx/impact_sparks.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const HitImpact := preload("res://src/vfx/hit_impact.gd")
const FxFlipbooks := preload("res://src/vfx/aaa/fx_flipbooks.gd")
const FxFreeze := preload("res://src/vfx/aaa/fx_freeze.gd")
const HitRecoilModel := preload("res://src/core/feedback/hit_recoil_model.gd")
const HapticsModel := preload("res://src/core/feedback/haptics_model.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

## Contenu de assets/data/feedback.json (lecture seule).
var cfg := {}
## Arrêt sur image actif (réglage « Arrêt sur image », options > jeu).
var enabled := true
var _hitstop: RefCounted
var _roll: RefCounted
## node_id -> {node, local: Transform3D}
var _frozen := {}
## node_id -> {node, offset (repère du parent), shown (décalage encore appliqué), t, dur} : retour en douceur d'un
## corps libéré (audit 2026-12-04 point 33, feedback.json > hitstop_return).
var _returning := {}
var _roll_camera: Camera3D = null
var _numbers: RefCounted
## target_id -> Label3D du chiffre ouvert (regroupement R5)
var _labels := {}
## Chiffres encore à l'écran (tous, pas seulement le dernier par cible) : placement sans recouvrement (chantier
## « voir son héros dans la mêlée », 2026-11-23, `NumberLayout`).
## Tableau non typé : un chiffre libéré par son animation y reste jusqu'au prochain tri (`is_instance_valid` d'abord).
var _live_labels: Array = []
var _readability: RefCounted
var _flash_gate: RefCounted
## Réglages d'accessibilité lus dans Settings.gameplay (clés facultatives : « photosensitive », « number_size »).
var photosensitive := false
var number_size := 1.0
## Émetteur de Combat sur lequel Feedback est branché (voir `_bind_combat_events`).
var _bound_events: RefCounted
## Dernière mise à mort par un héros (fin de vague, `wave_finale`) : {t_ms, victim, pos, killer}.
var _last_kill := {}
## Vibrations de la manette (Options > Vibrations, 0..1 ; 0 = coupé) et manette qui joue : la dernière qui a servi,
## -1 quand le joueur est revenu au clavier et à la souris (une manette branchée mais posée ne vibre pas).
var vibration := 1.0
var pad_device := -1
var _haptics: RefCounted


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	cfg = GameData.get_domain("feedback")
	_bind_combat_events()
	_hitstop = HitstopModel.new(int(cfg.get("hitstop_budget_ms_per_s", 120)))
	_roll = ShakeModel.new(float(cfg.get("shake_max_offset", 0.35)), float(cfg.get("shake_max_roll_deg", 2.0)),
			float(cfg.get("shake_decay_per_s", 2.5)))
	_numbers = DamageNumberModel.new(float(_ncfg().get("merge_window_s", 0.25)), float(_ncfg().get("merge_max_s", 0.0)),
		float(_ncfg().get("stack_merge_s", 0.0)))
	_readability = ReadabilityModel.new(cfg.get("readability", {}))
	var f: Dictionary = cfg.get("flash", {})
	_flash_gate = FlashGate.new(false, int(f.get("photosensitive_max_per_s", 3)), float(f.get("photosensitive_enemy_mix", 0.45)))
	_haptics = HapticsModel.new(cfg.get("haptics", {}))
	_connect_settings.call_deferred()


## Retient la manette qui joue (`pad_device`) : un bouton ou un stick franchement poussé la choisit, une touche ou un
## clic de souris la quitte (et coupe une vibration en cours).
func _input(event: InputEvent) -> void:
	if event is InputEventJoypadButton or (event is InputEventJoypadMotion \
			and absf((event as InputEventJoypadMotion).axis_value) >= 0.5):
		pad_device = event.device
	elif pad_device >= 0 and (event is InputEventKey or event is InputEventMouseButton):
		Input.stop_joy_vibration(pad_device)
		_haptics.reset()
		pad_device = -1


## Fait vibrer la manette du joueur LOCAL pour un trauma `trauma` (0..1, celui de la secousse d'écran) : appelé par la
## caméra du héros local à chaque secousse (`hero_camera.gd > add_shake`), donc coups portés, finishers, coups reçus,
## explosions et ultimes vibrent avec la force de leur secousse. Sans effet au clavier, à 0 dans les options ou sous
## `feedback.json > haptics > min_trauma`. Présentation locale seulement (ADR-0005).
##   Feedback.rumble(Feedback.trauma("finisher"))
func rumble(trauma: float) -> void:
	if pad_device < 0 or _haptics == null:
		return
	var p: Dictionary = _haptics.request(Time.get_ticks_msec() / 1000.0, trauma, vibration)
	if not p.is_empty():
		Input.start_joy_vibration(pad_device, float(p["weak"]), float(p["strong"]), float(p["duration_s"]))


## Écouteur Feedback (GDD Combat R11) : chiffre de dégâts au-dessus de toute cible qui expose un ancrage.
func _on_damage_taken(packet: RefCounted, target: Object) -> void:
	if not is_instance_valid(target) or not target.has_method("damage_number_anchor"):
		return
	# Chiffres colorés par type et regroupés (story feedback-002) ; « raw » = dégâts avant armure pour le gris « réduit »
	var raw := DamageNumberModel.raw_damage(float(packet.base), float(packet.damage_stat),
		bool(packet.is_crit), float(packet.crit_damage))
	# Coup absorbé au seuil de phase d'un boss : impact sans chiffre « 0 ». Coup d'un AUTRE joueur : impact sans chiffre
	# (chacun ne voit que ses propres dégâts, décision de Juan David du 2026-12-04, après le test coop à 3).
	if int(packet.final_damage) > 0 and shows_number_for(attacker_slot(packet), local_slot(target as Node)):
		number(target as Node3D, target.call("damage_number_anchor"), float(packet.final_damage), str(packet.type), bool(packet.is_crit), raw)
	_sparks(packet, target as Node3D)
	_hit_react(packet, target as Node3D)
	_hit_recoil(packet, target as Node3D)
	if impact_style() == "riche":
		_impact(packet, target as Node3D)
	else:
		_slash(packet, target as Node3D)


## Invité d'une partie de Débordement en ligne (ADR-0015 point 7 ; lot 10, juge P1-3) : le coup que SON héros vient de
## porter sur un héros adverse reçoit un retour local immédiat, sans attendre la confirmation de l'hôte (un aller-retour
## plus tard) : éclat court, son, micro arrêt sur image du héros local seulement. Rien n'est appliqué : PV, chiffres de
## dégâts, recul et réaction de la cible restent ceux de l'hôte. Coup refusé par l'hôte : rien n'est annulé à l'écran
## (l'effet est court). Réglages : `pvp.json > combat > predicted_hit` ; clé absente ou `enabled` faux : aucun retour.
func _on_hit_predicted(packet: RefCounted, target: Object) -> void:
	var c: Dictionary = (GameData.get_domain("pvp").get("combat", {}) as Dictionary).get("predicted_hit", {})
	if not enabled or not bool(c.get("enabled", false)) or not predicted_hit_shown(packet, target, local_hero()):
		return
	var node := target as Node3D
	var tick := Engine.get_physics_frames()
	if tick - int(node.get_meta(&"predicted_hit_tick", -1000000)) < int(c.get("every_ticks", 12)):
		return   # un coup, plusieurs ticks actifs : un seul retour
	node.set_meta(&"predicted_hit_tick", tick)
	var at: Vector3 = node.global_position + Vector3(0.0, float(c.get("height_m", 1.1)), 0.0)
	var dir: Vector3 = SparkModel.direction(packet.origin, node.global_position)
	ImpactSparks.spawn(node.get_parent(), at, dir, Color(str(c.get("color", "#FFF4DE"))), int(c.get("count", 6)),
		float(c.get("speed", 6.0)), float(c.get("life_s", 0.18)), float(c.get("size", 0.8)))
	if str(c.get("sound", "")) != "":
		Audio.play(str(c["sound"]), at)
	var hero := packet.get("source") as Node
	if hero != null and hero.get("body") is Node3D:
		hitstop(int(c.get("hitstop_ms", 0)), [hero.get("body")])


## Vrai si le coup prédit `packet` sur `target` mérite le retour local de `_on_hit_predicted` : porté par le héros local
## `local`, sur un héros vivant d'une autre équipe de PvP, fenêtre de duel ouverte, cible ni invulnérable ni coupée
## d'après ce que l'invité en sait. Pure (testée seule).
static func predicted_hit_shown(packet: RefCounted, target: Object, local: Object) -> bool:
	if local == null or target == null or not is_instance_valid(target) or packet.get("source") != local \
			or not (target is Node3D) or not (target as Node3D).is_inside_tree():
		return false
	if not PvpHeroCombat.is_duel(packet, target):
		return false
	return target.get("_dead") != true and target.get("_net_invulnerable") != true and target.get("net_absent") != true


## Emplacement du héros qui a porté le coup `packet` : celui de `source` si c'est un héros, sinon `attacker_slot`
## (coup reçu du réseau chez l'invité) ; 0 si ce n'est pas un héros ou s'il est inconnu.
static func attacker_slot(packet: RefCounted) -> int:
	var src: Variant = packet.get("source")
	if src is Node and is_instance_valid(src) and (src as Node).is_in_group("player"):
		var slot: Variant = (src as Node).get("slot")
		if slot != null and int(slot) >= 1:
			return int(slot)
	var given: Variant = packet.get("attacker_slot")
	return int(given) if given != null else 0


## Vrai si ce poste affiche le chiffre d'un coup du héros `attacker` (0 = pas un héros : coups des ennemis, pièges,
## explosions, toujours affichés) quand le héros local est `local`. Pure.
static func shows_number_for(attacker: int, local: int) -> bool:
	return attacker <= 0 or attacker == local


## Réaction du corps touché (chantier « attaques AAA », 2026-11-23) : l'ennemi frappé par un héros bascule un court
## instant dans le sens du coup puis se redresse avec un léger rebond. Donne du poids au coup sans toucher à la
## simulation : seule l'inclinaison du nœud visuel `body` change (ADR-0005), jamais la position ni la collision.
## Réglages : feedback.json > hit_react (angles en radians ; clé absente = pas de réaction). Pas sur les boss.
func _hit_react(packet: RefCounted, target: Node3D) -> void:
	var c: Dictionary = cfg.get("hit_react", {})
	if c.is_empty() or target == null or not target.is_inside_tree() or target.is_in_group("player") or target.is_in_group("boss"):
		return
	if bool(packet.soft) or str(packet.team) != "hero" or int(packet.final_damage) <= 0:
		return
	var body := target.get("body") as Node3D
	if body == null:
		return
	var heavy := bool(packet.is_crit) or bool(packet.empowered) \
		or str(packet.tag) in ((cfg.get("impact", {}) as Dictionary).get("heavy_tags", []) as Array)
	var amp := float(c.get("area" if bool(packet.area) else ("heavy" if heavy else "light"), 0.15))
	var local := body.global_basis.inverse() * SparkModel.direction(packet.origin, target.global_position)
	var lean := Vector2(local.z, -local.x).normalized() * amp if Vector2(local.z, local.x).length() > 0.01 else Vector2(amp, 0.0)
	if target.has_meta(&"hit_react_tween"):
		var old: Variant = target.get_meta(&"hit_react_tween")
		if old is Tween and (old as Tween).is_valid():
			(old as Tween).kill()
	var tw := body.create_tween()
	target.set_meta(&"hit_react_tween", tw)
	tw.tween_property(body, "rotation:x", lean.x, float(c.get("in_s", 0.04))).set_ease(Tween.EASE_OUT)
	tw.parallel().tween_property(body, "rotation:z", lean.y, float(c.get("in_s", 0.04))).set_ease(Tween.EASE_OUT)
	tw.tween_property(body, "rotation:x", 0.0, float(c.get("back_s", 0.26))).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	tw.parallel().tween_property(body, "rotation:z", 0.0, float(c.get("back_s", 0.26))).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)


## Impact commun (2026-11-26) : léger recul du corps visuel d'un ennemi touché par un héros, dans le sens du coup,
## puis retour. S'ajoute au flash (`flash`, `rim`), à la bascule (`hit_react`) et à la particule (`sparks`).
## Présentation seule (ADR-0005) : seule `body.position` bouge, jamais la position simulée ni la collision.
## Pendant un arrêt sur image, le corps est en `top_level` : on n'y écrit pas (sa position serait celle du monde).
## Réglages : feedback.json > hit_common > recoil (clé absente = pas de recul). Pas sur les boss.
func _hit_recoil(packet: RefCounted, target: Node3D) -> void:
	var c: Dictionary = (cfg.get("hit_common", {}) as Dictionary).get("recoil", {})
	if c.is_empty() or target == null or not target.is_inside_tree() or target.is_in_group("player") or target.is_in_group("boss"):
		return
	if bool(packet.soft) or str(packet.team) != "hero" or int(packet.final_damage) <= 0:
		return
	var body := target.get("body") as Node3D
	if body == null:
		return
	var heavy := bool(packet.is_crit) or bool(packet.empowered) \
		or str(packet.tag) in ((cfg.get("impact", {}) as Dictionary).get("heavy_tags", []) as Array)
	var world := HitRecoilModel.offset(c, packet.origin, target.global_position, heavy, bool(packet.area),
			bool(target.get("is_elite")))
	if world == Vector3.ZERO:
		return
	if target.has_meta(&"hit_recoil_tween"):
		var old: Variant = target.get_meta(&"hit_recoil_tween")
		if old is Tween and (old as Tween).is_valid():
			(old as Tween).kill()
	var local := target.global_basis.inverse() * world
	var start := body.position if not body.top_level else Vector3.ZERO
	var set_pos := func(v: Vector3) -> void:
		if is_instance_valid(body) and not body.top_level:
			body.position = v
	var tw := body.create_tween()
	target.set_meta(&"hit_recoil_tween", tw)
	tw.tween_method(set_pos, start, local, float(c.get("in_s", 0.04))).set_ease(Tween.EASE_OUT)
	tw.tween_method(set_pos, local, Vector3.ZERO, float(c.get("back_s", 0.16))).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)


## Style des impacts de coups : « riche » (éclat, entaille, onde, lumière — 2026-11-22) ou « classique » (trait seul,
## version du 2026-11-15, gardée pour comparer). Réglage : feedback.json > impact > style.
## Le réglage vidéo « Rendu : Classique » force aussi le style classique.
func impact_style() -> String:
	if _video_int("render_look", 1) == 0:
		return "classique"
	return str((cfg.get("impact", {}) as Dictionary).get("style", "classique"))


## Qualité des effets coûteux (options vidéo) : 0 bas, 1 moyen, 2 haut. Sans service de réglages : haut.
func fx_quality() -> int:
	return clampi(_video_int("fx_quality", 2), 0, 2)


func _video_int(key: String, fallback: int) -> int:
	if not is_inside_tree():
		return fallback   # service créé hors de l'arbre (tests) : pas de chemin absolu possible
	var settings := get_node_or_null("/root/Settings")
	var v: Variant = settings.get("video") if settings != null else null
	return int((v as Dictionary).get(key, fallback)) if v is Dictionary else fallback


## Impact riche d'un coup du héros (graphismes du 2026-11-22, P3) : éclat en étoile, entaille en croissant, onde de
## choc et lumière brève (`src/vfx/hit_impact.gd`). Couleur : celle du type de dégâts, ou l'énergie du héros pour un
## coup physique. Les coups de zone n'ont ni entaille ni lumière en qualité basse.
func _impact(packet: RefCounted, target: Node3D) -> void:
	var c: Dictionary = cfg.get("impact", {})
	if c.is_empty() or target == null or not target.is_inside_tree() or target.is_in_group("player"):
		return
	if bool(packet.soft) or str(packet.team) != "hero" or int(packet.final_damage) <= 0:
		return
	var heavy := bool(packet.is_crit) or bool(packet.empowered) or str(packet.tag) in (c.get("heavy_tags", []) as Array)
	var strength := HitImpact.AREA if bool(packet.area) else (HitImpact.HEAVY if heavy else HitImpact.LIGHT)
	var scale := register_effect(ReadabilityModel.P3, float((c.get("light", {}) as Dictionary).get("life_s", 0.14)))
	if scale <= 0.0:
		return
	var dir := SparkModel.direction(packet.origin, target.global_position)
	var at := SparkModel.impact_point(target.global_position, target.call("damage_number_anchor"), dir)
	# Palier visible (2026-12-03) : un critique ou un finisher a sa propre gerbe (impact > aaa > crit / finisher)
	var tier := "crit" if bool(packet.is_crit) else ("finisher" if str(packet.tag) == "finisher" else "")
	# Mode photosensible lu sur la porte des flashs (FlashGate) : éclat réduit, pas de lumière (impact > photosensitive)
	var photo := bool(_flash_gate.get("photosensitive")) if _flash_gate != null else photosensitive
	HitImpact.spawn(target.get_parent(), at, dir, impact_color(packet), strength, c, fx_quality(), scale, tier, photo)
	# Signature de l'élément (audit AAA 2026-12-09, constat 16) : éclair bleu de la foudre, flamme orange du feu,
	# vortex violet de la Faille, par-dessus l'impact (`flipbooks > element_effects`) ; suit le gel du coup
	var elem := FxFlipbooks.element_effect(str(packet.type))
	if elem != "":
		FxFlipbooks.play(target.get_parent(), elem, at, dir, impact_color(packet), scale, fx_quality(), photo)


## Couleur d'un impact : type de dégâts (feu orange, foudre bleue, Faille violette), ou énergie du héros qui frappe
## pour un coup physique (turquoise du Fantassin… : feedback.json > impact > hero_colors).
func impact_color(packet: RefCounted) -> Color:
	var colors: Dictionary = (cfg.get("sparks", {}) as Dictionary).get("colors", {})
	var type := str(packet.type)
	if type != "physique" and colors.has(type):
		return Color(str(colors[type]))
	var src: Variant = packet.source
	if src is Object and is_instance_valid(src):
		var heroes: Dictionary = (cfg.get("impact", {}) as Dictionary).get("hero_colors", {})
		var id := str((src as Object).get("hero_id"))
		if heroes.has(id):
			return Color(str(heroes[id]))
	return Color(str(colors.get("physique", "#FFE9C4")))


## Entaille d'impact (visuels du combat 2026-11-15, P3) : trait chauffé à blanc qui barre le point d'impact d'un coup
## direct du héros (pas les zones ni les dégâts sur la durée), plus long et plus large en critique. Réglages :
## feedback.json > slash. Donne une forme au coup, là où il n'y avait que des étincelles.
func _slash(packet: RefCounted, target: Node3D) -> void:
	var c: Dictionary = cfg.get("slash", {})
	if c.is_empty() or target == null or not target.is_inside_tree() or target.is_in_group("player"):
		return
	if bool(packet.area) or bool(packet.soft) or str(packet.team) != "hero" or int(packet.final_damage) <= 0:
		return
	var life := float(c.get("life_s", 0.12))
	var scale := register_effect(ReadabilityModel.P3, life)
	if scale <= 0.0:
		return
	var crit := float(c.get("crit_mult", 1.5)) if bool(packet.is_crit) else 1.0
	var dir := SparkModel.direction(packet.origin, target.global_position)
	var at := SparkModel.impact_point(target.global_position, target.call("damage_number_anchor"), dir)
	var side := dir.cross(Vector3.UP)
	side = side.normalized() if side.length() > 0.01 else Vector3.RIGHT
	# Légère diagonale (coup porté de haut en bas), sens alterné d'un coup à l'autre (hachage, pas de hasard de jeu)
	var tilt := float(c.get("tilt", 0.45)) * (1.0 if (int(packet.final_damage) + Engine.get_physics_frames()) % 2 == 0 else -1.0)
	var half := (side + Vector3.UP * tilt).normalized() * float(c.get("length", 0.9)) * 0.5 * crit * scale
	var colors: Dictionary = (cfg.get("sparks", {}) as Dictionary).get("colors", {})
	var color := Color(str(colors.get(str(packet.type), c.get("color", "#FFE9C4"))))
	Fx.streak(target.get_parent(), at - half, at + half, color, float(c.get("width", 0.07)) * crit, life * crit)


## Mort d'un ennemi (visuels du combat 2026-11-15, P3) : gerbe d'étincelles vers le haut à la couleur du corps et
## impact au sol sans anneau (Fx.ground_hit). Avant, le corps se contentait de rétrécir. Réglages : feedback.json > death_burst.
func _on_killed(victim: Object, _killer: Object) -> void:
	if victim is Node3D and _killer is Node and is_instance_valid(_killer) and (_killer as Node).is_in_group("player") \
			and not (victim as Node).is_in_group("player") and not (victim as Node).is_in_group("boss"):
		_last_kill = {"t_ms": Time.get_ticks_msec(), "victim": victim, "pos": (victim as Node3D).global_position,
			"killer": _killer}
	var c: Dictionary = cfg.get("death_burst", {})
	if c.is_empty() or not (victim is Node3D) or not (victim as Node3D).is_inside_tree():
		return
	var v := victim as Node3D
	if v.is_in_group("player") or v.is_in_group("boss"):
		return
	var life := float(c.get("life_s", 0.45))
	var scale := register_effect(ReadabilityModel.P3, life)
	if scale <= 0.0:
		return
	var parent := v.get_parent()
	var pos := v.global_position
	var body: Variant = v.get("_base_color")
	var tint := Color(str(c.get("color", "#FFE9C4")))
	if body is Color:
		tint = (body as Color).lerp(Color.WHITE, float(c.get("white_mix", 0.45)))
	var size := float(v.get("_visual_scale")) if v.get("_visual_scale") != null else 1.0
	var elite := bool(v.get("is_elite"))
	var mult := float(c.get("elite_mult", 1.6)) if elite else 1.0
	# Gerbe GPU du réservoir partagé (audit point 49, 2026-12-04) : avant, un nœud ImpactSparks par mort recalculait son
	# maillage à chaque image, hors plafond (30 morts = 30 nœuds). Le réservoir borne les émetteurs (POOL_MAX) ; une
	# gerbe demandée quand tous sont occupés est omise. Vitesse ramenée à l'échelle des préréglages (÷ 9, comme
	# FantassinFx._spark), vie rapportée à celle des étincelles du réservoir.
	var life_mult := life / float((FxBursts.PRESETS[FxBursts.SPARKS] as Dictionary)["life"])
	FxBursts.emit(parent, FxBursts.SPARKS, pos + Vector3(0.0, 0.9 * size, 0.0), Vector3.UP, tint,
		roundi(float(c.get("sparks", 16)) * mult * scale), float(c.get("speed", 7.5)) / 9.0,
		float(c.get("spark_size", 1.3)), life_mult)
	# Planches animées (audit AAA 2026-12-09, constat 16) : éclatement du corps, fumée qui se déchire, poussière au sol
	var photo := bool(_flash_gate.get("photosensitive")) if _flash_gate != null else photosensitive
	FxFlipbooks.play(parent, "death", pos + Vector3(0.0, 0.9 * size, 0.0), Vector3.UP, tint, scale, fx_quality(), photo,
		size * mult)
	# Plus d'anneau blanc ni de fissures (2026-11-25, retour de Juan David) : onde d'air, poussière, lueur douce
	Fx.ground_hit(parent, pos, float(c.get("ring", 1.6)) * size * mult, tint, float(c.get("ground_s", 0.35)))


## Mise à mort qui vide la vague (audit AAA 2026-12-09, levier « impact », palier lourd) : appelée à la fin d'une
## vague (`wave_manager.gd > _end_wave`, ou passage en pause chez l'invité). Si un héros vient de tuer le dernier
## ennemi (moins de `feedback.json > last_kill > window_s`), le coup final se ponctue : arrêt sur image long du héros et
## de la victime, forte secousse (donc vibration), coup de caméra, onde au sol et éclatement agrandis. Une vague finie au
## chronomètre n'a pas de mise à mort récente : rien. Jamais `Engine.time_scale` (ADR-0005, coop). Renvoie vrai si la
## ponctuation a été jouée.
##   Feedback.wave_finale()
func wave_finale() -> bool:
	var c: Dictionary = cfg.get("last_kill", {})
	if c.is_empty() or not bool(c.get("enabled", true)) or _last_kill.is_empty():
		return false
	var kill := _last_kill
	_last_kill = {}
	if not is_finale_recent(int(kill["t_ms"]), Time.get_ticks_msec(), float(c.get("window_s", 0.35))):
		return false
	var hero := local_hero()
	var killer: Variant = kill.get("killer")
	var mine: bool = hero != null and is_instance_valid(killer) and killer == hero
	var pos: Vector3 = kill["pos"]
	var nodes: Array = []
	var victim: Variant = kill.get("victim")
	if is_instance_valid(victim) and (victim as Node3D).get("body") is Node3D:
		nodes.append((victim as Node3D).get("body"))
	if mine and hero.get("body") is Node3D:
		nodes.append(hero.get("body"))
	hitstop(int(c.get("hitstop_ms", 150)), nodes)
	# Un coéquipier a vidé la vague : l'écran local ne reçoit qu'une part de la secousse, sans coup de caméra
	shake(float(c.get("trauma", 0.75)) * (1.0 if mine else float(c.get("ally_share", 0.4))))
	if mine and hero.has_method("add_kick"):
		hero.call("add_kick", "finisher", pos - hero.global_position)
	var parent: Node = (victim as Node).get_parent() if is_instance_valid(victim) else (hero.get_parent() if hero else null)
	if parent == null or not parent.is_inside_tree():
		return true
	var tint := Color(str(c.get("color", "#FFE9C4")))
	var scale := register_effect(ReadabilityModel.P2, float(c.get("ground_s", 0.5)))
	if scale > 0.0:
		Fx.ground_hit(parent, pos, float(c.get("ring_m", 3.2)), tint, float(c.get("ground_s", 0.5)))
		var photo := bool(_flash_gate.get("photosensitive")) if _flash_gate != null else photosensitive
		FxFlipbooks.play(parent, "death", pos + Vector3(0.0, 0.9, 0.0), Vector3.UP, tint, scale, fx_quality(), photo,
			float(c.get("burst_mult", 2.0)))
	return true


## Vrai si une mise à mort à `kill_ms` est assez récente à `now_ms` pour ponctuer la fin de vague. Pure.
##   is_finale_recent(1000, 1200, 0.35)  # → true
static func is_finale_recent(kill_ms: int, now_ms: int, window_s: float) -> bool:
	return now_ms >= kill_ms and float(now_ms - kill_ms) <= window_s * 1000.0


## Étincelles d'impact (P4, coupées par le budget de lisibilité) : jaillissent du corps touché, dans le sens du coup.
func _sparks(packet: RefCounted, target: Node3D) -> void:
	var s: Dictionary = cfg.get("sparks", {})
	if s.is_empty() or target == null or not target.is_inside_tree() or bool(packet.soft) or int(packet.final_damage) <= 0:
		return
	var dir := SparkModel.direction(packet.origin, target.global_position)
	var at := SparkModel.impact_point(target.global_position, target.call("damage_number_anchor"), dir)
	var throw := func() -> void:
		# Impact commun (2026-11-26) : la particule courte d'un coup passe en P3 (réduite plus tard que l'ambiance)
		var priority := HitRecoilModel.particle_priority(cfg.get("hit_common", {}))
		var scale := register_effect(priority, float(s.get("life_s", 0.26)))
		var plan := SparkModel.plan(s, str(packet.type), bool(packet.is_crit), str(packet.tag), target.is_in_group("player"), scale)
		if int(plan["count"]) <= 0:
			return
		ImpactSparks.spawn(target.get_parent(), at, dir, plan["color"], int(plan["count"]), float(plan["speed"]),
			float(plan["life"]), float(plan["size"]))
	# Un seul jet d'étincelles par coup (2026-12-03) : en style riche, le coup du héros sur un ennemi a déjà la gerbe GPU
	# de HitImpact ; la gerbe CPU reste pour le héros blessé (hero_hurt) et le style classique. `sparks.hero_hits`.
	if not bool(s.get("hero_hits", true)) and str(packet.team) == "hero" and not target.is_in_group("player") \
			and impact_style() == "riche":
		# Secours : `_impact` passe juste après ; si HitImpact n'a lancé aucune gerbe GPU à ce point (impact > aaa vide,
		# budget P3 épuisé, réservoir plein), la gerbe CPU part en fin d'image, sinon rien (pas de doublon)
		(func() -> void:
			if is_instance_valid(target) and target.is_inside_tree() and not HitImpact.sparks_emitted_at(at):
				throw.call()).call_deferred()
		return
	throw.call()


func _connect_settings() -> void:
	var settings := get_node_or_null("/root/Settings")
	if settings == null:
		return
	if settings.has_signal("gameplay_changed") and not settings.is_connected("gameplay_changed", apply_settings):
		settings.connect("gameplay_changed", apply_settings)
	apply_settings()


## Relit les réglages d'accessibilité (R8). Les clés absentes gardent leur valeur par défaut.
func apply_settings() -> void:
	var settings := get_node_or_null("/root/Settings")
	var g: Dictionary = settings.get("gameplay") if settings != null and settings.get("gameplay") is Dictionary else {}
	set_accessibility(bool(g.get("photosensitive", false)), float(g.get("number_size", 1.0)))
	if g.has("hitstop"):
		enabled = bool(g["hitstop"])
	vibration = clampf(float(g.get("vibration", 1.0)), 0.0, 1.0)


## Applique les options d'accessibilité : mode photosensibilité, taille des chiffres (0,5 – 2,0).
func set_accessibility(photo: bool, size: float) -> void:
	photosensitive = photo
	number_size = clampf(size, 0.5, 2.0)
	_flash_gate.photosensitive = photo


## Intensité (0..1) d'un flash demandé maintenant ; 0 = ne pas flasher (mode photosensibilité : ≤ 3/s, jamais
## plein écran). Exemple : `var k := Feedback.flash_strength(); if k > 0.0: mat.albedo_color = base.lerp(blanc, k)`
func flash_strength(fullscreen := false) -> float:
	return _flash_gate.request(Time.get_ticks_msec() / 1000.0, fullscreen)


## Durée du flash blanc d'un ennemi touché (s).
func enemy_flash_time() -> float:
	return float((cfg.get("flash", {}) as Dictionary).get("enemy_s", 0.15))


## Déclare un effet visuel de priorité `priority` (1 télégraphe … 4 ambiance) qui vivra `duration_s` ; renvoie
## l'échelle à lui appliquer (1 normal, 0,5 réduit, 0 = ne pas l'afficher). F1 : P1 jamais réduit.
##   var s := Feedback.register_effect(3, 0.3)
func register_effect(priority: int, duration_s: float) -> float:
	if _readability == null:
		return 1.0
	return _readability.register(priority, Time.get_ticks_msec() / 1000.0, duration_s)


## Niveau de réduction courant (0 normal, 1 ambiance réduite, 2 surcharge).
func readability_level() -> int:
	return _readability.update(Time.get_ticks_msec() / 1000.0) if _readability != null else 0


## Durée d'arrêt (ms) d'un type de coup : "hit", "heavy", "hurt", "ultimate".
func ms(kind: String) -> int:
	return int((cfg.get("hitstop_ms", {}) as Dictionary).get(kind, 45))


## Trauma d'un type d'événement : "hit", "finisher", "explosion", "hurt", "save".
func trauma(kind: String) -> float:
	return float((cfg.get("shake", {}) as Dictionary).get(kind, 0.25))


## Fige l'affichage de `nodes` (Node3D visuels : corps du héros avec son arme, corps des cibles) pendant `duration_ms`.
## La simulation continue : seuls les transforms affichés sont gelés (top_level), puis restaurés en douceur
## (`step_returns`). La caméra n'est JAMAIS figée (audit 2026-12-04 point 33) : une Camera3D passée est ignorée, la
## visée à la souris reste immédiate. `exempt` : gel hors budget (coup décisif d'une manche PvP, un par manche) : le
## budget glissant est remis à zéro avant la demande, pour que les coups d'avant ne rognent pas ce moment.
func hitstop(duration_ms: int, nodes: Array, exempt := false) -> void:
	if not enabled or duration_ms <= 0:
		return
	if exempt:
		_hitstop.reset()
	var now := Time.get_ticks_msec()
	_hitstop.request(now, duration_ms)
	if not _hitstop.is_frozen(now):
		return  # budget épuisé et aucun gel en cours
	for n in nodes:
		var node := n as Node3D
		if node == null or not is_instance_valid(node) or node is Camera3D or _frozen.has(node.get_instance_id()):
			continue
		var glob := node.global_transform
		_cancel_return(node)   # regelé pendant son retour : on fige la pose affichée, sans le décalage résiduel
		var local := node.transform
		node.top_level = true
		node.global_transform = glob
		_frozen[node.get_instance_id()] = {"node": node, "local": local, "glob": glob, "t": 0.0,
			"mixers": _pause_mixers(node), "shake": not _is_hero_node(node)}


## Audit AAA 2026-12-09, constat 2 : la pose s'arrête net pendant le gel. Les `AnimationMixer` (AnimationPlayer,
## AnimationTree) sous `node` passent en mode manuel : ils n'avancent plus, quel que soit le `speed_scale` que leur
## animateur réécrit chaque image ; leur mode d'avant est rendu à la libération. Renvoie [[mixer, mode], …].
func _pause_mixers(node: Node) -> Array:
	var out: Array = []
	if not bool(_freeze_cfg().get("animations", true)):
		return out
	for m: Node in node.find_children("*", "AnimationMixer", true, false):
		var mixer := m as AnimationMixer
		out.append([mixer, mixer.callback_mode_process])
		mixer.callback_mode_process = AnimationMixer.ANIMATION_CALLBACK_MODE_PROCESS_MANUAL
	return out


func _resume_mixers(entry: Dictionary) -> void:
	for pair: Array in entry.get("mixers", []):
		if is_instance_valid(pair[0]):
			(pair[0] as AnimationMixer).callback_mode_process = int(pair[1]) as AnimationMixer.AnimationCallbackModeProcess


## Corps d'un héros (un ancêtre est dans le groupe « player ») : il ne tremble pas, seule la cible encaisse.
static func _is_hero_node(node: Node) -> bool:
	var n := node
	while n != null:
		if n.is_in_group("player"):
			return true
		n = n.get_parent()
	return false


## `feedback.json > hitstop_freeze` ({animations, shake_m, shake_hz}).
func _freeze_cfg() -> Dictionary:
	var c: Variant = cfg.get("hitstop_freeze", {})
	return c if c is Dictionary else {}


## Tremblement de la cible figée (audit AAA 2026-12-09) : `shake_m` m au plus, à `shake_hz` Hz, autour de la pose
## affichée ; déterministe (pas de hasard), le héros ne tremble jamais.
func step_freeze_shake(delta: float) -> void:
	var fc := _freeze_cfg()
	var amp := float(fc.get("shake_m", 0.0))
	var hz := float(fc.get("shake_hz", 30.0))
	for id in _frozen.keys():
		var entry: Dictionary = _frozen[id]
		if not bool(entry.get("shake", false)) or amp <= 0.0 or not is_instance_valid(entry["node"]):
			continue
		entry["t"] = float(entry["t"]) + delta
		var ph := float(entry["t"]) * TAU * hz
		var off := Vector3(sin(ph), 0.0, sin(ph * 1.7 + 1.0)).limit_length(1.0) * amp
		var node := entry["node"] as Node3D
		node.global_position = (entry["glob"] as Transform3D).origin + off


## Variante en ticks de simulation (Combat F9) : convertie à 60 Hz.
func hitstop_ticks(ticks: int, nodes: Array) -> void:
	hitstop(int(round(ticks * 1000.0 / 60.0)), nodes)


## Ajoute du trauma à l'écran LOCAL. `source` = nœud qui cause l'effet : si c'est un héros qui n'est pas le
## héros local (coéquipier), mon écran ne tremble pas (R9).
func shake(amount: float, source: Node = null) -> void:
	var hero := local_hero()
	if hero == null or amount <= 0.0:
		return
	if source != null and source != hero and source.is_in_group("player"):
		return
	if hero.has_method("add_shake"):
		hero.call("add_shake", amount)


## Secousse d'un gros impact ennemi PROCHE (2026-11-26, caméra « point 5 ») : `kind` = clé de
## feedback.json > shake_near ({trauma, radius_m}) ; le trauma baisse avec la distance au héros local et s'annule au
## rayon. Un coup qui touche le héros secoue déjà par `hurt` : ceci donne du poids aux coups qui le frôlent.
##   Feedback.shake_near("tank_slam", global_position)
func shake_near(kind: String, at: Vector3) -> void:
	var hero := local_hero()
	var c: Dictionary = (cfg.get("shake_near", {}) as Dictionary).get(kind, {})
	if hero == null or c.is_empty():
		return
	shake(near_trauma(float(c.get("trauma", 0.0)), float(c.get("radius_m", 8.0)), hero.global_position.distance_to(at)))


## F2 bis — trauma d'un impact à `distance` m : `trauma × (1 − d / rayon)²`, 0 au-delà du rayon.
##   near_trauma(0.4, 10.0, 5.0)  # → 0.1
static func near_trauma(trauma: float, radius: float, distance: float) -> float:
	if radius <= 0.0 or distance >= radius:
		return 0.0
	var k := 1.0 - distance / radius
	return trauma * k * k


## Héros contrôlé sur cette machine (le premier du groupe « player » en solo). `is_local` est une propriété du héros
## (player.gd), pas une méthode : l'ancien test `has_method("is_local")` renvoyait toujours le premier héros.
func local_hero() -> Node3D:
	for h in get_tree().get_nodes_in_group("player"):
		if not _usable(h):
			continue
		var local: Variant = h.get("is_local")
		if local == null or bool(local):
			return h as Node3D
	return null


## Héros local de la scène de `node` (HUD, écran d'amélioration…) : parmi les héros locaux, celui qui partage
## l'ancêtre commun le plus proche avec `node`. Une arène précédente pas encore libérée (tests, rechargement) ne
## capte donc jamais l'interface de la nouvelle. Sans `node` : `local_hero()`. Appelé à la préparation, pas à chaque image.
## Exemple : `_player = Feedback.local_hero_near(self)`
func local_hero_near(node: Node) -> Node3D:
	var locals: Array[Node3D] = []
	for h in get_tree().get_nodes_in_group("player"):
		var local: Variant = h.get("is_local")
		if _usable(h) and (local == null or bool(local)):
			locals.append(h as Node3D)
	if locals.is_empty():
		return null
	var scope := node.get_parent() if node != null else null
	while scope != null:
		for h in locals:
			if scope.is_ancestor_of(h):
				return h
		scope = scope.get_parent()
	return locals[0]


## Héros encore utilisable : valide et ni lui ni un ancêtre n'est en attente de libération.
static func _usable(h: Node) -> bool:
	if not is_instance_valid(h):
		return false
	var n := h
	while n != null:
		if n.is_queued_for_deletion():
			return false
		n = n.get_parent()
	return true


## Emplacement de joueur du héros local (portefeuille, relances, offres affichés par l'interface de ce poste) :
## sa propriété `slot` attribuée par MatchServer, 1 en solo, avant l'inscription ou sans héros (plan multijoueur E03b).
## Hors solo, sans héros local (le joueur a quitté la partie) : 0, jamais l'emplacement 1 d'un autre joueur (relecture
## G1 de E06) ; les écrans refusent alors toute demande.
## `node` : interface qui demande (voir `local_hero_near`).
func local_slot(node: Node = null) -> int:
	var hero := local_hero_near(node) if node != null else local_hero()
	if hero == null:
		var server := _match_server_near(node)
		return 0 if server != null and server.has_method("is_solo") and not bool(server.call("is_solo")) else 1
	var own: Variant = hero.get("slot")
	return int(own) if own != null and int(own) >= 1 else 1


## Serveur de partie (groupe « match_server ») de la scène de `node`, ou le premier ; null s'il n'y en a pas.
func _match_server_near(node: Node) -> Node:
	var servers := get_tree().get_nodes_in_group(&"match_server")
	if servers.is_empty():
		return null
	var scope := node.get_parent() if node != null else null
	while scope != null:
		for s in servers:
			if scope.is_ancestor_of(s):
				return s
		scope = scope.get_parent()
	return servers[0]


func _ncfg() -> Dictionary:
	return cfg.get("numbers", {})


## Fenêtre de regroupement courante (R5 ; élargie quand l'écran est surchargé, F1).
func merge_window() -> float:
	var normal := float(_ncfg().get("merge_window_s", 0.25))
	if _readability == null:
		return normal
	return _readability.merge_window(normal, float(_ncfg().get("merge_window_overload_s", 0.5)))


## Chiffre de dégâts au-dessus de `target` (R2, R5). `type` : physique/feu/foudre/faille ; `raw` = dégâts bruts
## avant armure et résistances (0 = inconnu) pour griser les coups fortement réduits. Plusieurs coups sur la même cible
## en moins de `merge_window()` s'additionnent dans un seul chiffre qui grossit.
##   Feedback.number(enemy, enemy.global_position + Vector3.UP * 2.0, 22.0, "feu", false, 30.0)
func number(target: Node3D, pos: Vector3, amount: float, type := "physique", crit := false, raw := 0.0) -> void:
	if target == null or not is_instance_valid(target) or not target.is_inside_tree():
		return
	var n := _ncfg()
	var now_s := Time.get_ticks_msec() / 1000.0
	_numbers.window_s = merge_window()
	var id := target.get_instance_id()
	var r: Dictionary = _numbers.add(id, now_s, amount, crit)
	var reduced := DamageNumberModel.is_reduced(amount, raw, float(n.get("reduced_ratio", 0.5)))
	var color := DamageNumberModel.color_for(type, bool(r["crit"]), reduced, n.get("colors", {}))
	var text := DamageNumberModel.text_for(float(r["total"]), bool(r["crit"]))
	var label: Label3D = _labels.get(id) as Label3D if _labels.has(id) and is_instance_valid(_labels[id]) else null
	if bool(r["merge"]) and label != null:
		label.text = text
		label.set_meta(&"amount", float(r["total"]))
		label.modulate = color
		label.font_size = _font_size(bool(r["crit"]))
		label.outline_size = _outline_px(bool(r["crit"]))
		var grow := minf(1.0 + float(n.get("merge_grow_per_hit", 0.08)) * (int(r["hits"]) - 1),
				float(n.get("merge_grow_max", 1.6)))
		_animate_number(label, grow, true, bool(r["crit"]))
		return
	if not _make_room_for_number(float(r["total"]), n):
		_labels.erase(id)   # le coup suivant sur cette cible ne s'ajoute pas à un chiffre qui n'existe pas
		return
	if register_effect(3, _number_life(bool(r["crit"]))) <= 0.0:
		return
	label = Label3D.new()
	label.font = UiFonts.number()   # chiffres Inter de même largeur : le total fusionné ne « danse » pas
	label.text = text
	label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	label.no_depth_test = true
	label.pixel_size = NUMBER_PIXEL_SIZE
	label.font_size = _font_size(bool(r["crit"]))
	label.outline_size = _outline_px(bool(r["crit"]))   # numbers.outline_px / crit_outline_px (fin : épais, il bouche)
	label.modulate = color
	label.outline_modulate = Color(0.0, 0.0, 0.0)
	label.render_priority = 20
	label.outline_render_priority = 19
	var parent := target.get_parent() if target.get_parent() != null else get_tree().current_scene
	parent.add_child(label)
	label.global_position = _number_position(label, pos, id)
	_cap_number_size(label, get_viewport().get_camera_3d() if get_viewport() != null else null)
	_live_labels.append(label)
	label.set_meta(&"amount", float(r["total"]))
	label.set_meta(&"target_id", id)
	label.set_meta("base_y", label.position.y)
	_fade_numbers_over_hero(0.0)
	_labels[id] = label
	_animate_number(label, 1.0, false, bool(r["crit"]))
	_numbers.prune(now_s)
	if _labels.size() > 64:
		for k in _labels.keys():
			if not is_instance_valid(_labels[k]):
				_labels.erase(k)


## Audit AAA 2026-12-09, constat 11 : au plus `numbers.max_on_screen` chiffres à la fois, les plus gros gardés.
## Un nouveau chiffre plus gros que le plus petit affiché le remplace (fondu de `evict_fade_s`) ; sinon il n'apparaît
## pas (false). Les chiffres qui s'effacent déjà (alpha < 0,15) ne comptent pas.
func _make_room_for_number(amount: float, n: Dictionary) -> bool:
	var live: Array[Label3D] = []
	for v: Variant in _live_labels:
		if is_instance_valid(v) and not (v as Node).is_queued_for_deletion() and not (v as Node).has_meta(&"evicted") \
				and (v as Label3D).modulate.a >= 0.15:
			live.append(v as Label3D)
	var amounts: Array = live.map(func(l: Label3D) -> float: return float(l.get_meta(&"amount", 0.0)))
	var slot := DamageNumberModel.cap_slot(amounts, amount, int(n.get("max_on_screen", 0)))
	if slot == -2:
		return false
	if slot >= 0:
		_evict_number(live[slot], float(n.get("evict_fade_s", 0.08)))
	return true


## Retire un chiffre qui cède sa place : il ne reçoit plus de coups (sa cible en fera naître un nouveau) et s'efface vite.
func _evict_number(label: Label3D, fade_s: float) -> void:
	label.set_meta(&"evicted", true)
	_live_labels.erase(label)
	var id := int(label.get_meta(&"target_id", 0))
	if _labels.get(id) == label:
		_labels.erase(id)
	if label.has_meta("tween"):
		var old: Tween = label.get_meta("tween")
		if old != null and old.is_valid():
			old.kill()
	var tween := label.create_tween().set_parallel()
	label.set_meta("tween", tween)
	tween.tween_property(label, "modulate:a", 0.0, fade_s)
	tween.tween_property(label, "outline_modulate:a", 0.0, fade_s)
	tween.chain().tween_callback(label.queue_free)


## Position d'un nouveau chiffre né en `pos`. Aides de lisibilité actives (`hero_readability.numbers.layout`) : place
## libre à l'écran face aux chiffres encore visibles et au héros local (`NumberLayout`) ; sinon l'ancien décalage fixe
## par cible. Aucun tirage.
func _number_position(label: Label3D, pos: Vector3, id: int) -> Vector3:
	var hr := HeroReadability.config(get_tree())
	var cam := get_viewport().get_camera_3d() if get_viewport() != null else null
	var nc: Dictionary = hr.get("numbers", {}) if hr.get("numbers") is Dictionary else {}
	if not bool(hr.get("enabled", false)) or not bool(nc.get("layout", true)) or cam == null \
			or cam.is_position_behind(pos):
		# Décalage déterministe par cible (aucun tirage) pour que deux chiffres voisins ne se superposent pas.
		var j := float(id % 7 - 3) * 0.09
		return pos + Vector3(j, 0.0, -j * 0.5)
	var occupied: Array[Rect2] = []
	var hero := local_hero()
	if hero != null:
		var hc: Dictionary = hr.get("hero", {}) if hr.get("hero") is Dictionary else {}
		var r := HeroReadability.hero_screen_rect(cam, hero, float(hc.get("height_m", 1.9)), float(hc.get("width_m", 0.9)))
		if r.has_area():
			occupied.append(r.grow(float(nc.get("hero_margin_px", 6.0))))
	var rise_m := number_rise()
	var keep: Array = []
	for v: Variant in _live_labels:
		if not is_instance_valid(v) or (v as Node).is_queued_for_deletion():
			continue
		var l := v as Label3D
		keep.append(l)
		if l.modulate.a < 0.15 or cam.is_position_behind(l.global_position):
			continue
		var l_ppm := HeroReadability.pixels_per_meter(cam, l.global_position)
		# Montée qui reste à ce chiffre (un chiffre regroupé ne monte plus : son animation de montée a été coupée)
		var left_m := 0.0 if l.has_meta(&"merged") else maxf(float(l.get_meta(&"base_y", l.position.y)) + rise_m - l.position.y, 0.0)
		occupied.append(NumberLayout.sweep(NumberLayout.label_rect(cam.unproject_position(l.global_position), l.text,
			l.font_size, l.pixel_size, l.scale.y, l_ppm), left_m * l_ppm))
	_live_labels = keep
	var ppm := HeroReadability.pixels_per_meter(cam, pos)
	var size := NumberLayout.label_rect(Vector2.ZERO, label.text, label.font_size, label.pixel_size, 1.0, ppm).size
	var off := NumberLayout.place(cam.unproject_position(pos), size, occupied, float(nc.get("gap_px", 4.0)),
		rise_m * ppm, float(nc.get("max_up_px", INF)), float(nc.get("max_side_px", INF)))
	var basis := cam.global_basis
	return pos + basis.x * (off.x / ppm) - basis.y * (off.y / ppm)


## Montée d'un chiffre (m) : `numbers.rise_m`, ou `hero_readability.numbers.rise_m` quand le placement sans
## recouvrement est actif (une montée courte garde les chiffres près de leur cible).
func number_rise() -> float:
	var base := float(_ncfg().get("rise_m", 1.0))
	var hr := HeroReadability.config(get_tree())
	var nc: Dictionary = hr.get("numbers", {}) if hr.get("numbers") is Dictionary else {}
	if bool(hr.get("enabled", false)) and bool(nc.get("layout", true)):
		return float(nc.get("rise_m", base))
	return base


## Taille d'un pixel de police des chiffres (m) avant plafond.
const NUMBER_PIXEL_SIZE := 0.012


## Audit AAA 2026-12-09 (constats 3 et 11) : taille de pixel d'un chiffre pour que sa hauteur à l'écran ne dépasse pas
## `max_px_1080` px sur un écran de 1080 px de haut (proportionnel à `viewport_h`). `ppm` = pixels par mètre à sa
## profondeur. 0 = sans plafond. Un chiffre lointain garde `base_px` ; un chiffre né au premier plan rapetisse.
##   capped_pixel_size(0.012, 42, 400.0, 1080.0, 56.0)  # → 0.00333 (56 px au lieu de 202)
static func capped_pixel_size(base_px: float, font_size: int, ppm: float, viewport_h: float, max_px_1080: float) -> float:
	if max_px_1080 <= 0.0 or ppm <= 0.0 or font_size <= 0:
		return base_px
	var max_px := max_px_1080 * viewport_h / 1080.0
	return minf(base_px, max_px / (float(font_size) * ppm))


func _cap_number_size(label: Label3D, cam: Camera3D) -> void:
	if cam == null or not is_instance_valid(label) or not label.is_inside_tree() or cam.is_position_behind(label.global_position):
		return
	# Le plafond suit la police : un critique ou un réglage « grands chiffres » reste plus grand dans la même proportion
	var n := _ncfg()
	var cap := float(n.get("max_height_px", 0.0)) * float(label.font_size) / maxf(float(n.get("font", 42)), 1.0)
	label.pixel_size = capped_pixel_size(NUMBER_PIXEL_SIZE, label.font_size,
		HeroReadability.pixels_per_meter(cam, label.global_position), cam.get_viewport().get_visible_rect().size.y, cap)


func _cap_number_sizes() -> void:
	if _live_labels.is_empty() or get_viewport() == null:
		return
	var cam := get_viewport().get_camera_3d()
	for v: Variant in _live_labels:
		if is_instance_valid(v):
			_cap_number_size(v as Label3D, cam)


func _font_size(crit: bool) -> int:
	var n := _ncfg()
	return int(round(float(n.get("crit_font" if crit else "font", 64 if crit else 42)) * number_scale()))


## Facteur de taille des chiffres (réglage d'accessibilité, 1,0 par défaut).
func number_scale() -> float:
	return number_size


## Épaisseur du contour noir d'un chiffre (px) : numbers.outline_px, ou crit_outline_px pour un critique.
func _outline_px(crit: bool) -> int:
	var n := _ncfg()
	return int(n.get("crit_outline_px", 14)) if crit else int(n.get("outline_px", 10))


## Durée d'un chiffre (s) : numbers.life_s, ou crit_life_s (un critique reste un peu plus longtemps).
func _number_life(crit: bool) -> float:
	var n := _ncfg()
	return float(n.get("crit_life_s", n.get("life_s", 0.6))) if crit else float(n.get("life_s", 0.6))


## Courbe de tween nommée dans le JSON (« back », « elastic », « cubic », « quad », « sine », sinon linéaire).
static func _trans(trans_name: String) -> Tween.TransitionType:
	match trans_name:
		"back": return Tween.TRANS_BACK
		"elastic": return Tween.TRANS_ELASTIC
		"cubic": return Tween.TRANS_CUBIC
		"quad": return Tween.TRANS_QUAD
		"sine": return Tween.TRANS_SINE
	return Tween.TRANS_LINEAR


## Anime un chiffre : montée et fondu ; pop d'échelle quand il est regroupé (`merged`) ou, à sa naissance, quand c'est
## un critique (numbers.crit_pop : de `from` à 1 en `s` secondes, courbe `trans`).
func _animate_number(label: Label3D, grow: float, merged: bool, crit := false) -> void:
	var n := _ncfg()
	var life := _number_life(crit)
	if label.has_meta("tween"):
		var old: Tween = label.get_meta("tween")
		if old != null and old.is_valid():
			old.kill()
	label.modulate.a = 1.0
	label.outline_modulate.a = 1.0
	var tween := label.create_tween().set_parallel()
	label.set_meta("tween", tween)
	if merged:
		label.set_meta(&"merged", true)   # sa montée est coupée : le placement des chiffres suivants en tient compte
		label.scale = Vector3.ONE * grow * 1.25
		tween.tween_property(label, "scale", Vector3.ONE * grow, 0.12).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	else:
		tween.tween_property(label, "position:y", float(label.get_meta("base_y")) + number_rise(), life) \
				.set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
		var pop: Dictionary = n.get("crit_pop", {}) if n.get("crit_pop") is Dictionary else {}
		if crit and not pop.is_empty():
			label.scale = Vector3.ONE * grow * float(pop.get("from", 1.8))
			tween.tween_property(label, "scale", Vector3.ONE * grow, float(pop.get("s", 0.14))) \
					.set_trans(_trans(str(pop.get("trans", "back")))).set_ease(Tween.EASE_OUT)
	tween.tween_property(label, "modulate:a", 0.0, life * 0.5).set_delay(life * 0.5)
	tween.tween_property(label, "outline_modulate:a", 0.0, life * 0.5).set_delay(life * 0.5)
	tween.chain().tween_callback(label.queue_free)


func is_frozen() -> bool:
	return _hitstop.is_frozen(Time.get_ticks_msec())


## Branche Feedback sur l'émetteur d'événements courant de Combat. L'émetteur est une variable statique : s'il est
## recréé (script de Combat déchargé puis rechargé, vu sur la CI du 2026-12-02), Feedback se rebranche à l'image suivante
## au lieu de rester muet (plus de chiffres, d'étincelles ni de recul).
func _bind_combat_events() -> void:
	var ev: RefCounted = Combat.events()
	if ev == _bound_events and ev.damage_taken.is_connected(_on_damage_taken) and ev.killed.is_connected(_on_killed):
		return
	if _bound_events != null and _bound_events != ev:
		if _bound_events.damage_taken.is_connected(_on_damage_taken):
			_bound_events.damage_taken.disconnect(_on_damage_taken)
		if _bound_events.killed.is_connected(_on_killed):
			_bound_events.killed.disconnect(_on_killed)
	_bound_events = ev
	if not ev.damage_taken.is_connected(_on_damage_taken):
		ev.damage_taken.connect(_on_damage_taken)
	if not ev.killed.is_connected(_on_killed):
		ev.killed.connect(_on_killed)
	if not ev.hit_predicted.is_connected(_on_hit_predicted):
		ev.hit_predicted.connect(_on_hit_predicted)


## Rebranchement aussi au pas physique : plusieurs pas physiques peuvent passer sans image de rendu (chargement
## d'une arène), et un coup porté entre-temps sur un émetteur recréé restait sans retour (recul absent sur la CI
## après heroes_models_anim_test, 2026-12-02 puis 2026-12-10).
func _physics_process(_delta: float) -> void:
	_bind_combat_events()


func _process(_delta: float) -> void:
	_bind_combat_events()
	_fade_numbers_over_hero(_delta)
	_cap_number_sizes()
	var now := Time.get_ticks_msec()
	# Particules des effets figées pendant l'arrêt sur image (constat 16 ; rien à faire tant que l'état ne change pas)
	FxFreeze.update(get_tree(), enabled and _hitstop.is_frozen(now), _freeze_cfg())
	FxFlipbooks.set_hero(local_hero())   # effets du héros estompés devant lui (règle des 50 %, constat 16)
	if not _frozen.is_empty() and not _hitstop.is_frozen(now):
		release_all()
	elif not _frozen.is_empty():
		step_freeze_shake(_delta)
	step_returns(_delta)
	_apply_roll(now)


## Roulis de caméra (F2, ≤ 2°) dérivé du trauma du héros local ; le héros garde les décalages h/v.

## Chiffres de dégâts qui passent sur le héros local : presque transparents tant qu'ils le recouvrent
## (`feedback.json > hero_readability > numbers > over_hero_transparency`, fondu `over_hero_fade_per_s`).
## Présentation locale (ADR-0005) : chaque poste estompe les chiffres sur SON héros.
func _fade_numbers_over_hero(delta: float) -> void:
	if _live_labels.is_empty():
		return
	var hr := HeroReadability.config(get_tree())
	var nc: Dictionary = hr.get("numbers", {}) if hr.get("numbers") is Dictionary else {}
	var over := float(nc.get("over_hero_transparency", 0.0))
	var cam := get_viewport().get_camera_3d() if get_viewport() != null else null
	var hero := local_hero()
	var rect := Rect2()
	if bool(hr.get("enabled", false)) and over > 0.0 and cam != null and hero != null:
		var hc: Dictionary = hr.get("hero", {}) if hr.get("hero") is Dictionary else {}
		rect = HeroReadability.hero_screen_rect(cam, hero, float(hc.get("height_m", 1.9)), float(hc.get("width_m", 0.9)))
	var step := float(nc.get("over_hero_fade_per_s", 6.0)) * delta
	for v: Variant in _live_labels:
		if not is_instance_valid(v):
			continue
		var l := v as Label3D
		var target := 0.0
		if rect.has_area() and not cam.is_position_behind(l.global_position):
			var lr := NumberLayout.label_rect(cam.unproject_position(l.global_position), l.text, l.font_size,
				l.pixel_size, l.scale.y, HeroReadability.pixels_per_meter(cam, l.global_position))
			target = NumberLayout.over_hero_transparency(lr, rect, over)
		# Un chiffre qui naît sur le héros est transparent tout de suite (le fondu ne vaut que pour les suivants)
		if not l.has_meta(&"over_hero_seen"):
			l.set_meta(&"over_hero_seen", true)
			l.transparency = target
		else:
			l.transparency = move_toward(l.transparency, target, step)

func _apply_roll(now: int) -> void:
	var hero := local_hero()
	if hero == null or not ("_shake" in hero) or not ("camera" in hero):
		return
	var cam := hero.get("camera") as Camera3D
	# La caméra roule aussi pendant un arrêt sur image (2026-12-03) : c'est l'image d'impact. Elle n'est jamais figée
	# (audit 2026-12-04 point 33) : elle suit la visée pendant le gel.
	if cam == null or not is_instance_valid(cam):
		return
	_roll_camera = cam
	_roll.trauma = clampf(float(hero.get("_shake")), 0.0, 1.0)
	var strength := float(hero.get("shake_strength")) / maxf(float(cfg.get("shake_max_offset", 0.35)), 0.001)
	cam.rotation_degrees.z = _roll.offset(now / 1000.0, strength).z


## Libère tout (fin d'un arrêt ; `smooth` = false : changement de scène, retour sec).
## Le corps reste d'abord là où il était affiché, puis rejoint son repère en `hitstop_return > s` secondes
## (audit 2026-12-04 point 33 : plus de saut). Au-delà de `max_m` (réapparition, téléporteur), retour sec.
func release_all(smooth := true) -> void:
	var rc: Dictionary = cfg.get("hitstop_return", {}) if cfg.get("hitstop_return") is Dictionary else {}
	var dur := float(rc.get("s", 0.0)) if smooth else 0.0
	var max_m := float(rc.get("max_m", 1.5))
	for id in _frozen.keys():
		var entry: Dictionary = _frozen[id]
		if not is_instance_valid(entry["node"]):
			continue
		var node := entry["node"] as Node3D
		_resume_mixers(entry)
		var shown := (entry["glob"] as Transform3D).origin if entry.has("glob") else node.global_position
		node.top_level = false
		node.transform = entry["local"]
		var gap := shown - node.global_position
		if dur <= 0.0 or gap.length() > max_m or gap.is_zero_approx():
			continue
		var parent := node.get_parent() as Node3D
		var offset := parent.global_transform.basis.inverse() * gap if parent != null else gap
		node.position += offset
		_returning[id] = {"node": node, "offset": offset, "shown": offset, "t": 0.0, "dur": dur}
	_frozen.clear()
	if not smooth:
		for id in _returning.keys():
			_cancel_return(_returning[id]["node"])


## Fait avancer le retour en douceur des corps libérés (ease-out quadratique). Additif : n'écrase pas les autres
## décalages visuels du corps (recul, accroupi) écrits pendant le retour.
func step_returns(delta: float) -> void:
	for id in _returning.keys():
		var r: Dictionary = _returning[id]
		var node: Node3D = r["node"] if is_instance_valid(r["node"]) else null
		if node == null:
			_returning.erase(id)
			continue
		r["t"] = float(r["t"]) + delta
		var x := clampf(float(r["t"]) / maxf(float(r["dur"]), 0.001), 0.0, 1.0)
		var now_off: Vector3 = (r["offset"] as Vector3) * (1.0 - x) * (1.0 - x)
		node.position += now_off - (r["shown"] as Vector3)
		r["shown"] = now_off
		if x >= 1.0:
			_returning.erase(id)


func _cancel_return(node: Node3D) -> void:
	var id := node.get_instance_id()
	if not _returning.has(id):
		return
	if is_instance_valid(node):
		node.position -= _returning[id]["shown"] as Vector3
	_returning.erase(id)
