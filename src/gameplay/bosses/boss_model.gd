extends Node3D
## Modèle 3D riggé d'un boss (modèles des boss, 2026-11-18 ; tools/blender/build_bosses.py) — présentation seulement.
## Posé sous `Body` par boss_base.gd quand `bosses.json` > <boss> > `model` existe : cache les primitives de la scène
## (elles restent là pour le code de jeu qui les lit), instancie le GLB et joue ses clips d'après l'état du boss :
##   INTRO → intro ; CHOOSE / REPOSITION → idle ou move ; WINDUP → windup_<attaque>, étiré sur la durée de la
##   préparation (la pose maximale tombe pile à la fin) ; ACTIVE et RECOVER → attack_<attaque>, puis `recover` s'il
##   existe (Astrarique ouverte) ; TRANSITION → phase ; STUNNED → stunned ; mort → death (la dépouille survit au boss).
## Sons : à chaque clip lancé, l'événement `bos_<boss>_<clip>` s'il existe dans audio.json ; pas pendant `move`, qui
## joue `bos_<boss>_step` à intervalle `model.step_interval`.
## Ne lit que l'état public du boss ; ne décide rien (ADR-0005, ADR-0006).

const Toon := preload("res://src/core/toon.gd")
const RimFlash := preload("res://src/vfx/rim_flash.gd")
const GameData := preload("res://src/core/game_data.gd")
const BossArrival := preload("res://src/vfx/boss_arrival.gd")
const BossDoorArrival := preload("res://src/vfx/boss_door_arrival.gd")
const BossLeapArrival := preload("res://src/vfx/boss_leap_arrival.gd")
const BossRiftArrival := preload("res://src/vfx/boss_rift_arrival.gd")
const BossAssembleArrival := preload("res://src/vfx/boss_assemble_arrival.gd")
const ChaineVivante := preload("res://src/gameplay/bosses/chaine_vivante.gd")
const GrappinChaine := preload("res://src/gameplay/bosses/grappin_chaine.gd")
const ShockwaveFx := preload("res://src/vfx/shockwave_fx.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const BossShatter := preload("res://src/vfx/boss_shatter.gd")
const RouagesVivants := preload("res://src/gameplay/bosses/rouages_vivants.gd")
const BossSoundscape := preload("res://src/gameplay/bosses/boss_soundscape.gd")

## États de boss_base.gd (State).
enum { INTRO, CHOOSE, WINDUP, ACTIVE, RECOVER, TRANSITION, STUNNED, REPOSITION }
## Fondu entre deux clips (s), vitesse au-dessus de laquelle le boss « marche » (m/s).
const BLEND := 0.15
const MOVE_THRESHOLD := 0.4
## Délai minimal entre la fin d'une réaction `hit` et la suivante (s) : un combo ne fait pas bégayer le boss.
const HIT_COOLDOWN := 0.6
## Chocs de la dépouille par défaut (boss sans `model.death_impacts`) : la chute finale, en part du clip de mort.
const DEFAULT_IMPACTS := [{"t": 0.85, "power": 1.0}]

var boss: Node3D
var boss_id := ""
var cfg := {}
var player: AnimationPlayer
var current := ""
var _last_state := -1
var _last_attack := ""
var _last_health := -1.0
var _hit_lock := 0.0
var _step_left := 0.0
var _dead := false
var _glow_mats: Array = []
var _rouages: Node
## Présence sonore continue (boucles, voix au repos ; boss_soundscape.gd), null si le boss n'en a pas.
var soundscape: Node
var _glow_rest: Array = []
## Arrivée du boss (sortie de terre, grondement, impact) tant qu'elle se joue ; null ensuite ou si elle est coupée.
var arrival: Node
## Clé du dernier clip imposé par une entrée mise en scène (clip_request)
var _staged_key := ""


## Scène du modèle déclarée pour ce boss (null s'il n'en a pas ou si aucun fichier n'existe).
static func scene_for(model_cfg: Dictionary) -> PackedScene:
	var path := scene_path(model_cfg)
	return load(path) as PackedScene if path != "" else null


## Chemin du modèle à charger : `scene` (modèle Tripo, 2026-12-10) s'il existe, sinon `scene_repli` (ancien modèle
## riggé), sinon "". Le repli garde un boss affiché si le nouveau GLB manque ou est retiré.
static func scene_path(model_cfg: Dictionary) -> String:
	for key: String in ["scene", "scene_repli"]:
		var path := str(model_cfg.get(key, ""))
		if path != "" and ResourceLoader.exists(path):
			return path
	return ""


## Clip voulu (logique pure, testée). `has` : noms des clips du modèle ; `attack_done` : le clip d'attaque est fini.
## En récupération, le clip d'attaque va au bout avant de céder la place à `recover` ou `idle`.
## Renvoie "" seulement si le modèle n'a aucun clip utilisable (pas même `idle`) : l'appelant ne change alors rien.
static func clip_for(state: int, attack: String, speed: float, has: Array, playing: String, attack_done: bool) -> String:
	match state:
		INTRO:
			return _first(has, ["intro", "idle"])
		CHOOSE, REPOSITION:
			return _first(has, ["move", "idle"]) if speed > MOVE_THRESHOLD else "idle"
		WINDUP:
			return _first(has, ["windup_" + attack, "windup", "idle"])
		ACTIVE:
			return _first(has, ["attack_" + attack, "attack", "idle"])
		RECOVER:
			var atk := _first(has, ["attack_" + attack, "attack"])
			if atk != "" and (playing.begins_with("windup") or (playing == atk and not attack_done)):
				return atk
			return _first(has, ["recover", "idle"])
		TRANSITION:
			return _first(has, ["phase", "idle"])
		STUNNED:
			return _first(has, ["stunned", "idle"])
	return "idle"


static func _first(has: Array, wanted: Array) -> String:
	for clip: String in wanted:
		if has.has(clip):
			return clip
	return ""


## Clips prêtés (`model.clip_alias` : nom voulu -> clip existant) : une attaque neuve joue un clip du modèle tant que
## le GLB n'a pas le sien (Bélier du Contremaître → `move`, 2026-12-11). Un clip déjà présent n'est jamais remplacé.
## Renvoie les noms ajoutés.
static func add_clip_aliases(anim: AnimationPlayer, aliases: Dictionary) -> Array[String]:
	var added: Array[String] = []
	if anim == null:
		return added
	# Bibliothèque par défaut (« ») : le clip prêté garde un nom nu, comme ceux du GLB
	if not anim.has_animation_library(&""):
		anim.add_animation_library(&"", AnimationLibrary.new())
	var lib := anim.get_animation_library(&"")
	for wanted: String in aliases:
		var source := str(aliases[wanted])
		if wanted.begins_with("_") or anim.has_animation(wanted) or not anim.has_animation(source):
			continue
		# Copie : la boucle se règle par nom de clip, l'original garde la sienne
		lib.add_animation(wanted, anim.get_animation(source).duplicate() as Animation)
		added.append(wanted)
	return added


## Vrai si un coup reçu dans cet état joue `hit` (jamais pendant une préparation ou un coup : télégraphe lisible).
static func hit_allowed(state: int) -> bool:
	return state == CHOOSE or state == REPOSITION


## Branche le modèle sur `p_boss`. Renvoie les matériaux peints du modèle (flash de dégâts, liseré).
func setup(p_boss: Node3D, model_cfg: Dictionary) -> Array:
	boss = p_boss
	boss_id = str(boss.get("boss_id"))
	cfg = model_cfg
	var scene := scene_for(cfg)
	if scene == null:
		return []
	var body := get_parent()
	for mesh: Node in body.find_children("*", "MeshInstance3D", true, false):
		(mesh as MeshInstance3D).layers = 0   # primitives : gardées pour le code de jeu, jamais dessinées
	var model := scene.instantiate() as Node3D
	add_child(model)
	model.rotation.y = PI   # les modèles exportés regardent +Z ; l'avant des boss est −Z
	model.scale = Vector3.ONE * float(cfg.get("scale", 2.0))
	model.position.y = float(cfg.get("offset_y", 0.0))
	var mats: Array = Toon.stylize(model, look_options(cfg))
	for m: BaseMaterial3D in mats:
		if Toon.is_pbr(m) or m.has_meta(Toon.PBR_META):
			continue   # cartes cuites (pbr_bake.py) ou métal et rugosité réglés par les données (point 44)
		m.metallic *= 0.5
		m.roughness = maxf(m.roughness, 0.7)
	for mi: Node in model.find_children("*", "MeshInstance3D", true, false):
		var mesh_instance := mi as MeshInstance3D
		for i in mesh_instance.get_surface_override_material_count():
			var m := mesh_instance.get_surface_override_material(i) as BaseMaterial3D
			if m != null and not mats.has(m) and m.emission_enabled:
				# Éclat au repos réglé dans les données (model.glow), pas dans le GLB
				m.emission_energy_multiplier = float(cfg.get("glow", m.emission_energy_multiplier))
				_glow_mats.append(m)
				_glow_rest.append(m.emission_energy_multiplier)
	if _glow_mats.is_empty() and cfg.has("glow_tint"):
		_add_glow_overlay(model, mats)
	# Chaîne vivante du Contremaître robot (bosses.json > <boss> > chaine_vivante) : sans effet sur un GLB sans ces os
	var boss_cfg: Variant = boss.get("boss")
	if boss_cfg is Dictionary:
		var chaine := ChaineVivante.install(model, (boss_cfg as Dictionary).get("chaine_vivante", {}))
		# Grappin lancé avec cette même chaîne (bosses.json > <boss> > grappin_chaine)
		var spring: SkeletonModifier3D = chaine.get("simulator") if chaine != null else null
		GrappinChaine.install(model, (boss_cfg as Dictionary).get("grappin_chaine", {}), spring)
	# Rouages d'épaule du Grand Recycleur qui tournent tant qu'il vit (model.rouages_vivants)
	_rouages = RouagesVivants.install(model, cfg.get("rouages_vivants", {}))
	# Présence sonore du boss (audio.json > boss_soundscape, 2026-12-12 : « le boss ne fait aucun bruit »)
	soundscape = BossSoundscape.install(self, boss, boss_id, _rouages)
	player = model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	if player != null:
		add_clip_aliases(player, cfg.get("clip_alias", {}))
		var loops: Array = cfg.get("loops", [])
		for clip: String in player.get_animation_list():
			var looped := clip in ["idle", "move", "stunned", "recover"] or loops.has(clip)
			player.get_animation(clip).loop_mode = Animation.LOOP_LINEAR if looped else Animation.LOOP_NONE
		_play("idle")
	_last_health = float(boss.get("health"))
	_start_arrival.call_deferred()
	if boss.has_signal("died"):
		boss.connect("died", _on_died)
	return mats


func _process(delta: float) -> void:
	if _dead or player == null or not is_instance_valid(boss):
		return
	var state := int(boss.get("state"))
	var attack := str(boss.get("_attack"))
	var health := float(boss.get("health"))
	_hit_lock -= delta
	if health < _last_health and health > 0.0 and hit_allowed(state) and _hit_lock <= -HIT_COOLDOWN \
			and player.has_animation("hit"):
		_play("hit", 1.0, true)
		_hit_lock = player.get_animation("hit").length
	_last_health = health
	var changed := state != _last_state or attack != _last_attack
	_last_state = state
	_last_attack = attack
	_pulse_glow(state)
	if _hit_lock > 0.0 and hit_allowed(state):
		return
	var v: Vector3 = boss.get("velocity")
	var speed := Vector2(v.x, v.z).length()
	# Un clip d'attaque en boucle (charge, laser, tapis) ne finit jamais seul : la récupération le coupe
	var looping := current != "" and player.has_animation(current) \
			and player.get_animation(current).loop_mode != Animation.LOOP_NONE
	var done := not player.is_playing() or (state == RECOVER and looping)
	# Clip imposé par le script du boss (bond du Crapaud : `anim_clip`, joué en `anim_clip_time` s)
	var forced: Variant = boss.get("anim_clip")
	if forced is String and forced != "" and player.has_animation(forced):
		if forced != current:
			var secs := maxf(float(boss.get("anim_clip_time")), 0.1)
			_play(forced, player.get_animation(forced).length / secs, true)
		return
	var want := clip_for(state, attack, speed, player.get_animation_list(), current, done)
	if want == "":
		return
	if state == WINDUP:
		if changed or want != current:
			# La pose maximale tombe à la fin de la préparation, quelle que soit sa durée (phase, données)
			var seconds := maxf(float(boss.get("_windup")), 0.2)
			_play(want, player.get_animation(want).length / seconds, true)
	elif state == INTRO:
		var intro := maxf(float((boss.get("boss") as Dictionary).get("intro_time", 2.0)), 0.2)
		if is_instance_valid(arrival) and arrival.has_method("clip_request"):
			# Entrée mise en scène (porte de forge) : elle choisit le clip et sa durée ; une nouvelle clé le relance
			var req: Array = arrival.call("clip_request")
			if req.size() >= 3 and player.has_animation(str(req[0])) and str(req[2]) != _staged_key:
				_staged_key = str(req[2])
				_play(str(req[0]), player.get_animation(str(req[0])).length / maxf(float(req[1]), 0.1), true)
			return
		if is_instance_valid(arrival) and not bool(arrival.get("_revealed")):
			want = "idle"   # sous terre et pendant la sortie : le clip d'entrée part à l'impact
		elif is_instance_valid(arrival) and want != current:
			# Le clip d'entrée (rugissement) remplit le temps qui reste après l'impact
			var left := maxf(intro - float(arrival.get("t")), 0.4)
			_play(want, clampf(player.get_animation(want).length / left, 0.7, 1.6), true)
			return
		if want != current:
			_play(want, player.get_animation(want).length / intro, true)
	elif want != current:
		_play(want, 1.0, want.begins_with("attack") or want == "phase")
	elif want == "move":
		player.speed_scale = clampf(speed / maxf(float(boss.get("move_speed")), 0.1), 0.6, 1.6)
		_steps(delta)


## Lance l'arrivée du boss s'il vient d'apparaître (état INTRO) et si `feedback.json > boss_arrival` l'active.
func _start_arrival() -> void:
	if not is_instance_valid(boss) or not boss.is_inside_tree() or int(boss.get("state")) != INTRO:
		return
	var c: Dictionary = GameData.get_domain("feedback").get("boss_arrival", {})
	if not bool(c.get("enabled", true)):
		return
	# Entrée par la porte de forge (Contremaître, 2026-12-10) quand l'arène en a une ; sinon sortie de terre
	var data: Dictionary = boss.get("boss")
	var door := BossDoorArrival.door_for(data, get_tree())
	if door != null:
		arrival = BossDoorArrival.new()
		arrival.name = "Arrival"
		add_child(arrival)
		arrival.call("setup", boss, self, float(data.get("intro_time", 2.0)), data["arrival"], door)
		return
	# Morceaux de l'arène qui s'assemblent (Grand Recycleur, apparition R1 du 2026-12-11), s'ils sont posés
	var scraps: Node3D = BossAssembleArrival.scraps_in(get_tree()) if BossAssembleArrival.is_assemble(data) else null
	if scraps != null:
		arrival = BossAssembleArrival.new()
		arrival.name = "Arrival"
		add_child(arrival)
		arrival.call("setup", boss, self, float(data.get("intro_time", 2.0)), data["arrival"], scraps)
		return
	# Très grande Faille (Astrarique, apparition A2 du 2026-12-11) : elle sort d'une Faille ouverte face au héros
	if BossRiftArrival.is_rift(data):
		arrival = BossRiftArrival.new()
		arrival.name = "Arrival"
		add_child(arrival)
		arrival.call("setup", boss, self, float(data.get("intro_time", 2.0)), data["arrival"])
		return
	# Saut géant (Mère-Crachat, apparition M2 du 2026-12-11) : elle retombe du ciel à sa place
	if BossLeapArrival.is_leap(data):
		arrival = BossLeapArrival.new()
		arrival.name = "Arrival"
		add_child(arrival)
		arrival.call("setup", boss, self, float(data.get("intro_time", 2.0)), data["arrival"])
		return
	var color := str(cfg.get("telegraph", ""))
	arrival = BossArrival.new()
	arrival.name = "Arrival"
	add_child(arrival)
	arrival.call("setup", boss, self, float(cfg.get("scale", 2.0)),
			float((boss.get("boss") as Dictionary).get("intro_time", 2.0)), c,
			Color(color) if color != "" else Color("#E0331F"))


## Options de rendu du modèle (Toon.stylize) lues dans `bosses.json > <boss> > model` : brightness, rim, rim_tint,
## tint, saturation, specular (reflet des cartes cuites), roughness_scale, materials. Les clés absentes gardent le
## rendu habituel des boss. Statique et pure.
##   look_options({"rim": 0.1})["rim"]   # → 0.1
static func look_options(model_cfg: Dictionary) -> Dictionary:
	var o := {"outline": 0.0, "brightness": float(model_cfg.get("brightness", 1.0)),
		"rim": float(model_cfg.get("rim", 0.3)), "rim_tint": float(model_cfg.get("rim_tint", 0.2)),
		"materials": model_cfg.get("materials", {})}
	for key: String in ["tint", "saturation", "specular", "roughness_scale"]:
		if model_cfg.has(key):
			o[key] = model_cfg[key]
	return o


## L'éclat du matériau « lueur » (yeux, gueule, cœur) monte pendant la préparation d'une attaque.
## Modèle sans carte de lueur (Tripo, 2026-12-10) : une couche additive (`material_overlay`) redessine le boss avec
## sa propre couleur teintée par `model.glow_tint`. Son éclat suit `_pulse_glow` comme une lueur peinte (repos
## `glow`, monte pendant la préparation, baisse étourdi) sans toucher au matériau du corps (flash de dégâts).
func _add_glow_overlay(model: Node3D, mats: Array) -> void:
	var overlay := StandardMaterial3D.new()
	overlay.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	overlay.albedo_color = Color.BLACK
	overlay.metallic_specular = 0.0
	overlay.roughness = 1.0
	overlay.emission_enabled = true
	overlay.emission = Color(str(cfg["glow_tint"]))
	# Teinte × texture : en mode ADD (défaut), Godot ajoutait toute la texture d'albédo en lumière, d'où des boss Tripo
	# délavés, « super lumineux » (retour de Juan David, 2026-12-10)
	overlay.emission_operator = BaseMaterial3D.EMISSION_OP_MULTIPLY
	overlay.emission_energy_multiplier = float(cfg.get("glow", 1.0))
	# Carte de lueur peinte dans le GLB (four du Recycleur, anime_boss_tripo.py > GLOW_ZONES) : c'est elle que le voile
	# allume, à la place de toute la texture ; la matière peinte l'éteint pour ne pas la compter deux fois
	for m: BaseMaterial3D in mats:
		if m.emission_texture != null and float(m.get_meta(Toon.GLOW_META, 0.0)) > 0.0:
			overlay.emission_texture = m.emission_texture
			m.emission_texture = null
			m.emission = Color.BLACK
			m.emission_energy_multiplier = 0.0
			m.set_meta(Toon.GLOW_META, 0.0)
	for m: BaseMaterial3D in mats:
		if overlay.emission_texture != null:
			break
		if m.albedo_texture != null:
			overlay.emission_texture = m.albedo_texture
	for mi: Node in model.find_children("*", "MeshInstance3D", true, false):
		(mi as MeshInstance3D).material_overlay = overlay
	_glow_mats.append(overlay)
	_glow_rest.append(overlay.emission_energy_multiplier)


func _pulse_glow(state: int) -> void:
	var boost := 1.0
	if state == WINDUP:
		var total := maxf(float(boss.get("_windup")), 0.05)
		boost = 1.0 + float(cfg.get("glow_boost", 1.5)) * clampf(float(boss.get("_state_time")) / total, 0.0, 1.0)
	elif state == STUNNED:
		boost = 0.35
	for i in _glow_mats.size():
		(_glow_mats[i] as BaseMaterial3D).emission_energy_multiplier = float(_glow_rest[i]) * boost


func _steps(delta: float) -> void:
	var interval := float(cfg.get("step_interval", 0.0))
	if interval <= 0.0:
		return
	_step_left -= delta * player.speed_scale
	if _step_left <= 0.0:
		_step_left = interval
		Audio.play("bos_%s_step" % boss_id, global_position)


func _play(clip: String, rate := 1.0, restart := false) -> void:
	if player == null or not player.has_animation(clip):
		return
	if clip == current and not restart:
		player.speed_scale = rate
		return
	player.play(clip, BLEND)
	if restart:
		player.seek(0.0, true)
	player.speed_scale = rate
	current = clip
	if clip != "move" and clip != "idle":
		Audio.play("bos_%s_%s" % [boss_id, clip], global_position)
	if clip == "intro" or clip == "phase":
		Audio.play_voice("boss_" + clip, global_position, boss_id)   # réplique (R10, vide tant qu'aucune voix n'est livrée)


# --- Mort : la dépouille joue `death`, s'écrase lourdement et reste au sol ----------------------------------------------
# Retour de Juan David (2026-12-10) : « une véritable animation de mort qui fait du bruit lorsqu'ils s'écrasent, qu'on
# sente qu'ils sont lourds [...] une satisfaction auditive et visuelle ». La dépouille ne s'enfonce plus : elle reste
# jusqu'à la fin de la scène. À chaque choc du clip (`model.death_impacts`, part du clip et force) : fracas, secousse,
# poussière et éclats ; au dernier, grondement, vague de poussière au sol et gerbe dorée de victoire.

func _on_died(_boss: Node3D) -> void:
	if _dead or player == null:
		return
	_dead = true
	if _rouages != null and is_instance_valid(_rouages):
		_rouages.call("stop")
	if soundscape != null and is_instance_valid(soundscape):
		soundscape.call("fade_out", 1.5)
	for i in _glow_mats.size():
		var m := _glow_mats[i] as BaseMaterial3D
		create_tween().tween_property(m, "emission_energy_multiplier", 0.0, 1.2)
	# Transformée sans l'échelle ni le cisaillement du corps : un boss tué en pleine préparation (corps gonflé par son
	# script) ne laisse pas une dépouille agrandie
	_make_corpse.call_deferred(Transform3D(global_basis.orthonormalized(), global_position))


func _make_corpse(xf: Transform3D) -> void:
	var world := boss.get_parent() if is_instance_valid(boss) else null
	if world == null or not world.is_inside_tree():
		return
	# Même nœud que les dépouilles des ennemis : jamais parmi les enfants du gestionnaire de vagues
	var holder := world.get_node_or_null("Depouilles")
	if holder == null:
		holder = Node3D.new()
		holder.name = "Depouilles"
		world.add_child(holder)
		world.move_child(holder, 0)
	reparent(holder, false)
	global_transform = xf
	_play("death", 1.0, true)
	var length := player.get_animation("death").length if player.has_animation("death") else 0.5
	# Pendant la chute, l'écran de fin (boss final) attend (hud.gd > _on_victory)
	add_to_group("boss_corpse_falling")
	get_tree().create_timer(length + 0.5, false).timeout.connect(func() -> void:
		if is_inside_tree():
			remove_from_group("boss_corpse_falling"))
	# Mort en éclats (model.shatter, Astrarique) : le spasme du clip, puis l'éclatement au temps `at_s`. Les morceaux
	# restent au sol : plus d'enfoncement (Juan David, 2026-12-10)
	var shatter_cfg: Dictionary = cfg.get("shatter", {})
	var shatter: Node = BossShatter.install(self, shatter_cfg) \
			if not shatter_cfg.is_empty() and bool(shatter_cfg.get("enabled", true)) else null
	if shatter != null:
		# Débris et corps posés (jamais d'enfoncement), puis évaporés si shatter.vanish (Juan David, 2026-12-11)
		shatter.set("ground_y", xf.origin.y)
		var keep := bool(shatter.get("cfg")["keep_body"])
		get_tree().create_timer(float(shatter.get("cfg")["at_s"]), false).timeout.connect(func() -> void:
			if is_inside_tree():
				if not keep:
					player.pause()   # pose figée au sommet du spasme : les morceaux partent de là
				shatter.call("burst"))
	# Chocs : `t` = fraction du clip death, ou `at_s` = secondes depuis la mort ; le plus tardif est le choc final
	var impacts: Array = cfg.get("death_impacts", DEFAULT_IMPACTS)
	var times: Array[float] = []
	for hit: Dictionary in impacts:
		times.append(float(hit["at_s"]) if hit.has("at_s") else length * float(hit.get("t", 0.85)))
	var last: float = times.max() if not times.is_empty() else 0.0
	for i in impacts.size():
		get_tree().create_timer(times[i], false).timeout.connect(
				_death_impact.bind(float(impacts[i].get("power", 1.0)), is_equal_approx(times[i], last)))


## Choc de la dépouille au sol, de force `power` (0..1) ; `final` = le dernier (le corps est à terre). Présentation.
func _death_impact(power: float, final: bool) -> void:
	if not is_inside_tree():
		return
	var show: Dictionary = GameData.get_domain("feedback").get("boss_death", {})
	var size := float(cfg.get("scale", 2.0))
	var at := Vector3(global_position.x, 0.05, global_position.z)
	var world := get_parent()
	Audio.play(str(show.get("fall_sound", "boss_corpse_fall")), at)
	for node in get_tree().get_nodes_in_group("player"):
		if node.has_method("add_shake"):
			node.call("add_shake", float(show.get("shake", 0.9)) * power)
	var dust := Color(str(show.get("dust_color", "#6E655C")))
	FxBursts.emit(world, FxBursts.SMOKE, at + Vector3(0.0, 0.4, 0.0), Vector3.UP, dust, 10, 1.6 * power, 2.2 * size * 0.5,
			1.4)
	FxBursts.emit(world, FxBursts.DEBRIS, at + Vector3(0.0, 0.3, 0.0), Vector3.UP, dust.darkened(0.3), 14, 1.2 * power, 1.4,
			1.0)
	if not final:
		return
	Audio.play(str(show.get("rumble_sound", "boss_corpse_rumble")), at)
	# Vague de poussière qui court au sol depuis la dépouille (visuelle seulement : aucun dégât)
	var reach := float(show.get("dust_wave_m", 4.5)) * size
	var wave := ShockwaveFx.make(world, at, reach, 1.0 * size * 0.5, 0.25, dust.darkened(0.7))
	var span := float(show.get("dust_wave_s", 0.7))
	var tw := wave.create_tween()
	tw.tween_method(func(k: float) -> void: ShockwaveFx.advance(wave, lerpf(0.5, reach, k), k, 0.016), 0.0, 1.0, span)
	tw.tween_callback(wave.queue_free)
	# Récompense : gerbe dorée et carillon, un instant après le fracas
	var gold := Color(str(show.get("reward_color", "#FFC94A")))
	var delay := float(show.get("reward_delay_s", 0.45))
	get_tree().create_timer(delay, false).timeout.connect(func() -> void:
		if not is_inside_tree():
			return
		Audio.play(str(show.get("reward_sound", "boss_victory")), null)
		FxBursts.emit(world, FxBursts.FLARE, at + Vector3(0.0, 1.5 * size * 0.5, 0.0), Vector3.UP, gold, 2, 1.0,
				4.0 * size * 0.5, 1.6)
		FxBursts.emit(world, FxBursts.EMBERS, at + Vector3(0.0, 1.0, 0.0), Vector3.UP, gold, 20, 2.2, 1.6, 1.8))


# --- Outil de capture (tools/qa/capture_boss_modeles.gd) --------------------------------------------------------------

## Clips à photographier : préparations, coups, étourdi, mort.
func capture_clips() -> Array:
	var out: Array = []
	if player == null:
		return out
	for clip: String in player.get_animation_list():
		if clip.begins_with("windup_") or clip.begins_with("attack_") or clip in ["stunned", "death", "recover"]:
			out.append(clip)
	out.sort()
	return out


## Fige le modèle sur la pose clé de `clip` : fin d'une préparation, impact d'un coup, milieu sinon.
func pose_for_capture(clip: String) -> void:
	if player == null or not player.has_animation(clip):
		return
	set_process(false)
	var length := player.get_animation(clip).length
	var at := length if clip.begins_with("windup_") or clip == "death" else length * (0.2 if clip.begins_with("attack_") else 0.5)
	player.play(clip, 0.0)
	player.seek(at, true)
	player.pause()
