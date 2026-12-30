extends Node
## Sons (autoload « Audio », GDD Sons & musique, ADR-0013) — service local, purement présentation.
## Joue des événements nommés (assets/data/audio.json) : une variante tirée parmi `files` (jamais deux fois la même
## d'affilée), avec variations de hauteur et de volume. Les décisions de voix (limite de 48, 4 instances par son,
## priorités, vol de voix ; P1 jamais coupé) sont prises par le modèle pur `audio_voice_model.gd`.
## Le hasard des variations vient de Rng.cosmetic() : aucun flux de gameplay n'avance.
##
## Exemple : `Audio.play("explosion", global_position)` ; `Audio.play("card_pick")` (son d'interface, non spatialisé).

const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const VoiceModel := preload("res://src/core/audio_voice_model.gd")
const SFX_DIR := "res://assets/audio/sfx/"
const LOCAL_AUDIO := "res://tools/audio/SFX/.integration/"
## Dossier posé à côté de l'exécutable d'une build privée pour amis (musiques sous droits non acquis).
const PRIVATE_AUDIO_DIR := "audio-prive"

var cfg := {}
## Décisions de voix (limites, priorités) — modèle pur
var voices: RefCounted
var _streams := {}  # événement -> Array[AudioStream] (variantes)
var _last_variant := {}
var _players := {}  # id de voix -> lecteur
## Réservoir (audit point 48) : lecteurs arrêtés prêts à resservir, au plus `max_voices` lecteurs au total
var _free_2d: Array[AudioStreamPlayer] = []
var _free_3d: Array[AudioStreamPlayer3D] = []
## Lecteurs réellement instanciés depuis le départ (mesure du réservoir, lue par les tests)
var players_created := 0
var _cosmetic: RandomNumberGenerator
var _ambience: AudioStreamPlayer   # boucle d'ambiance de l'arène (play_ambience), null hors arène
var _ambience_event := ""
var _last_voice_ms := -1   # départ de la dernière réplique parlée (play_voice)
var _last_p1_ms := -1      # départ du dernier son P1 (télégraphe), pour la garde des répliques


func _ready() -> void:
	process_mode = Node.PROCESS_MODE_ALWAYS
	cfg = GameData.get_domain("audio")
	_cosmetic = Rng.cosmetic()
	voices = VoiceModel.new(int(cfg.get("max_voices", 48)), int(cfg.get("max_per_sound", 4)))
	_ensure_buses()
	_connect_combat_events()
	var events: Dictionary = cfg.get("events", {})
	for id: String in events:
		var ev: Dictionary = events[id]
		var local := local_wav("sfx/" + id + ".wav")
		if local != null:
			_streams[id] = [local]
			continue
		if bool(ev.get("local_only", false)):
			continue
		var names: Array = ev.get("files", [ev.get("file", "")])
		var list: Array = []
		for file_name: Variant in names:
			var path := SFX_DIR + str(file_name)
			if ResourceLoader.exists(path):
				list.append(load(path))
		if not list.is_empty():
			_streams[id] = list


## Les prises sous licence peuvent être essayées dans l'éditeur depuis le dossier local ignoré. Dans un .exe, seule
## une build privée pour amis en a : le dossier `audio-prive/` posé à côté de l'exécutable (build_alpha.sh
## --audio-prive, page itch.io protégée par mot de passe). Jamais dans le pck ; sans ce dossier, rien ne change.
static func local_wav(relative: String) -> AudioStreamWAV:
	var path := local_wav_path(OS.has_feature("editor"), OS.get_executable_path(), relative)
	return AudioStreamWAV.load_from_file(path) if path != "" and FileAccess.file_exists(path) else null


## Chemin d'une prise locale. Éditeur : dossier local ignoré du projet. Exécutable : `<dossier de l'exe>/audio-prive/`.
## Pure. Exemple : local_wav_path(false, "C:/Jeux/BS/BestSlayer.exe", "music/home.wav")
##   → "C:/Jeux/BS/audio-prive/music/home.wav"
static func local_wav_path(editor: bool, exe_path: String, relative: String) -> String:
	if relative == "" or relative.begins_with("/") or ".." in relative:
		return ""
	if editor:
		return ProjectSettings.globalize_path(LOCAL_AUDIO + relative)
	if exe_path == "":
		return ""
	return exe_path.get_base_dir().path_join(PRIVATE_AUDIO_DIR).path_join(relative)


## Les bus viennent de `res://default_bus_layout.tres` (Général ← Musique, Effets ← Ambiance, Voix, Interface ; compresseur puis
## limiteur sur Général, réverbération d'arène sur Effets — audit point 65). Repli : un bus déclaré dans `audio.json` mais absent du fichier est créé ici, envoyé vers Master.
## Le volume des bus appartient aux réglages du joueur (Settings.apply_audio) : il n'est jamais écrit ici.
func _ensure_buses() -> void:
	var buses: Dictionary = cfg.get("buses", {})
	for bus_name: String in buses:
		if AudioServer.get_bus_index(bus_name) == -1:
			AudioServer.add_bus()
			var idx := AudioServer.bus_count - 1
			AudioServer.set_bus_name(idx, bus_name)
			AudioServer.set_bus_send(idx, "Master")


## Bus réel d'un événement (`audio.json` → `events.<id>.bus`) : lui-même s'il existe, sinon Master. Une réplique
## déclarée `"bus": "Voix"` joue sur le bus Voix (audit point 65 ; aucune voix produite à ce jour, voir `_doc_voix`).
## Exemple : `AudioService.resolve_bus("Voix")` → "Voix" ; `resolve_bus("Inconnu")` → "Master".
static func resolve_bus(bus_name: String) -> String:
	return bus_name if bus_name != "" and AudioServer.get_bus_index(bus_name) != -1 else "Master"


## Clés d'un réglage de réverbération d'arène (`arena_maps.json` → `maps.<id>.reverb`) recopiées sur l'effet.
const REVERB_KEYS: Array[String] = ["room_size", "damping", "spread", "hipass", "dry", "wet", "predelay_msec",
	"predelay_feedback"]


## Réverbération de l'arène (audit point 65, 2026-12-04) : règle la réverbération du bus `bus_name` (Effets, effet
## désactivé dans `default_bus_layout.tres`) avec `settings` (`MapCatalog.reverb`) et l'active ; un réglage vide la
## coupe (hub, menus). Appelée au chargement de l'arène et à sa sortie (WaveManager). Renvoie l'effet réglé (null :
## bus ou effet absent).
## Exemple : `Audio.set_arena_reverb({"room_size": 0.8, "wet": 0.18})` ; `Audio.set_arena_reverb({})` → coupée.
func set_arena_reverb(settings: Dictionary, bus_name := "Effets") -> AudioEffectReverb:
	var bus := AudioServer.get_bus_index(bus_name)
	if bus < 0:
		return null
	for i in AudioServer.get_bus_effect_count(bus):
		var fx := AudioServer.get_bus_effect(bus, i)
		if fx is AudioEffectReverb:
			for k: String in REVERB_KEYS:
				if settings.has(k):
					fx.set(k, float(settings[k]))
			AudioServer.set_bus_effect_enabled(bus, i, not settings.is_empty())
			return fx as AudioEffectReverb
	return null


## Compensation de mixage d'un bus en dB (`audio.json` → `buses`), ajoutée au volume de chaque son qui y joue.
## Exemple : `Audio.bus_trim_db("Musique")` → −6.0. Avant, elle était écrite sur le bus puis écrasée par les réglages.
func bus_trim_db(bus_name: String) -> float:
	return float((cfg.get("buses", {}) as Dictionary).get(bus_name, 0.0))


## Écouteurs Sons (GDD Combat R11, Sons R5 « mêmes déclencheurs que le Feedback ») : la table `combat_events` de
## audio.json relie un signal de `Combat.events()` à un son ; `damage_types` donne la « couleur » d'un type de dégâts
## (feu, foudre, faille) à l'impact sur un ennemi. Un nom vide = pas de son (fichier encore à produire).
func _connect_combat_events() -> void:
	var bus: RefCounted = Combat.events()
	bus.killed.connect(func(victim: Object, _killer: Object) -> void: _on_combat("killed", victim))
	bus.projectile_reflected.connect(func(projectile: Object, _by: Object) -> void: _on_combat("projectile_reflected", projectile))
	bus.crit.connect(func(_packet: RefCounted, target: Object) -> void: _on_combat("crit", target))
	bus.damage_taken.connect(_on_damage_taken)


## Son associé à un signal de combat (`audio.json` → `combat_events`), joué à la position de `subject`.
## Les héros n'ont pas de son de mort d'ennemi ; un ennemi meurt avec le son de son type (`death_event`).
func _on_combat(signal_name: String, subject: Object) -> void:
	var event := str((cfg.get("combat_events", {}) as Dictionary).get(signal_name, ""))
	if event == "" or not is_instance_valid(subject) or not subject is Node3D:
		return
	if signal_name == "killed":
		if (subject as Node).is_in_group("player"):
			return
		event = death_event(cfg, str(subject.get("enemy_id")) if "enemy_id" in subject else "")
	play(event, (subject as Node3D).global_position)


## Son de mort d'un ennemi (audit AAA 2026-12-09, constat 15) : celui de son type (`audio.json > enemy_deaths`), sinon
## le générique `combat_events.killed` (« enemy_die »). Statique et pure pour être testée sans lecteur audio.
##   AudioService.death_event(cfg, "tank")      # → "enemy_tank_death"
##   AudioService.death_event(cfg, "inconnu")   # → "enemy_die"
static func death_event(config: Dictionary, enemy_id: String) -> String:
	var ev := str((config.get("enemy_deaths", {}) as Dictionary).get(enemy_id, ""))
	if ev != "" and (config.get("events", {}) as Dictionary).has(ev):
		return ev
	return str((config.get("combat_events", {}) as Dictionary).get("killed", ""))


## Vocalisation d'un type d'ennemi jouée avec sa préparation d'attaque (`audio.json > enemy_vocals`, constat 15).
## "" si le type n'en a pas ou si l'événement n'est pas déclaré. Statique et pure.
##   AudioService.vocal_event(cfg, "faucheur")   # → "enemy_faucheur_voc"
static func vocal_event(config: Dictionary, enemy_id: String) -> String:
	var ev := str((config.get("enemy_vocals", {}) as Dictionary).get(enemy_id, ""))
	return ev if ev != "" and (config.get("events", {}) as Dictionary).has(ev) else ""


func _on_damage_taken(packet: RefCounted, target: Object) -> void:
	if not is_instance_valid(target) or not target is Node3D or (target as Node).is_in_group("player"):
		return
	var event := str((cfg.get("damage_types", {}) as Dictionary).get(str(packet.type), ""))
	if event != "" and int(packet.final_damage) > 0:
		play(event, (target as Node3D).global_position)
	for layer: String in impact_layers(cfg, packet, target):
		play(layer, (target as Node3D).global_position)


## Couches du son d'impact d'un ennemi touché (audio.json > enemy_impacts, 2026-11-26) : [« claque », « masse »] du
## type de la cible. Vide pour un boss, un coup sans dégâts, des dégâts sur la durée (`soft`) ou un coup qui ne vient
## pas d'un héros. Statique et pure pour être testée sans lecteur audio.
##   AudioService.impact_layers(cfg, packet, faucheur)  # → ["imp_faucheur_claque", "imp_faucheur_masse"]
static func impact_layers(config: Dictionary, packet: RefCounted, target: Object) -> Array:
	if not is_instance_valid(target) or not target is Node or (target as Node).is_in_group("player"):
		return []
	if bool(packet.soft) or str(packet.team) != "hero" or int(packet.final_damage) <= 0:
		return []
	# Boss (2026-12-12) : sa propre matière sonore (tôle, fonte, cristal de Faille, chair molle), `boss_impacts`
	if (target as Node).is_in_group("boss"):
		var bid := str(target.get("boss_id")) if "boss_id" in target else ""
		return (config.get("boss_impacts", {}) as Dictionary).get(bid, []) as Array
	return (config.get("enemy_impacts", {}) as Dictionary).get(str(target.get("enemy_id")), []) as Array


## Son de préparation d'un type d'ennemi (audio.json > enemy_telegraphs, GDD Sons & musique R6, CA-06 ; 2026-12-02) :
## chaque type a le sien pour qu'on sache à l'oreille qui va frapper. Un type absent de la table, ou dont l'événement
## n'est pas déclaré, garde le « telegraph » générique. Statique et pure pour être testée sans lecteur audio.
##   AudioService.telegraph_event(cfg, "tank")   # → "telegraph_tank"
static func telegraph_event(config: Dictionary, enemy_id: String) -> String:
	var ev := str((config.get("enemy_telegraphs", {}) as Dictionary).get(enemy_id, ""))
	return ev if ev != "" and (config.get("events", {}) as Dictionary).has(ev) else "telegraph"


## Joue la préparation d'attaque d'un ennemi (son de priorité 1, jamais coupé) et la vocalisation de son type
## (priorité 3, constat 15), s'il en a une. `with_vocal = false` : la préparation seule (les tics répétés de la
## minuterie du Pétard, dont la mèche ne s'allume qu'une fois ; 2026-12-10).
## Exemple : `Audio.play_telegraph(enemy_id, global_position)` au passage en phase WINDUP.
func play_telegraph(enemy_id: String, at: Vector3, with_vocal := true) -> void:
	play(telegraph_event(cfg, enemy_id), at)
	var voc := vocal_event(cfg, enemy_id) if with_vocal else ""
	if voc != "":
		play(voc, at)


## Son de préparation propre à un boss (2026-12-12, « l'Astrarique fait le même bruit que tous les monstres ») :
## `audio.json > boss_telegraphs > <boss_id>`, sinon le « telegraph » commun. Statique et pure.
##   AudioService.boss_telegraph_event(cfg, "astrarique")   # → "telegraph_astrarique"
static func boss_telegraph_event(config: Dictionary, boss_id: String) -> String:
	var ev := str((config.get("boss_telegraphs", {}) as Dictionary).get(boss_id, ""))
	return ev if ev != "" and (config.get("events", {}) as Dictionary).has(ev) else "telegraph"


## Voix d'un boss (croassement, soupape, plainte de Faille) : `audio.json > boss_vocals > <boss_id>`, "" sinon. Pure.
static func boss_vocal_event(config: Dictionary, boss_id: String) -> String:
	var ev := str((config.get("boss_vocals", {}) as Dictionary).get(boss_id, ""))
	return ev if ev != "" and (config.get("events", {}) as Dictionary).has(ev) else ""


## Joue la préparation d'attaque d'un boss (la sienne, priorité 1) et sa voix.
## Exemple : `Audio.play_boss_telegraph(boss_id, global_position)` au passage en WINDUP.
func play_boss_telegraph(boss_id: String, at: Vector3) -> void:
	play(boss_telegraph_event(cfg, boss_id), at)
	play_boss_vocal(boss_id, at)


## Joue la voix d'un boss s'il en a une (préparation, ou de temps en temps au repos : boss_soundscape.gd).
func play_boss_vocal(boss_id: String, at: Vector3) -> void:
	var voc := boss_vocal_event(cfg, boss_id)
	if voc != "":
		play(voc, at)


## Son de tir d'un ennemi à distance (`audio.json > enemy_shots`, 2026-12-10 : canon métallique du Tireur).
## "" si le type n'en a pas ou si l'événement n'est pas déclaré. Statique et pure.
##   AudioService.shot_event(cfg, "tireur")   # → "enemy_tireur_shot"
static func shot_event(config: Dictionary, enemy_id: String) -> String:
	var ev := str((config.get("enemy_shots", {}) as Dictionary).get(enemy_id, ""))
	return ev if ev != "" and (config.get("events", {}) as Dictionary).has(ev) else ""


## Joue le tir d'un ennemi à distance au départ de son projectile (rien si son type n'en a pas).
## Exemple : `Audio.play_enemy_shot(enemy_id, projectile.global_position)`.
func play_enemy_shot(enemy_id: String, at: Vector3) -> void:
	var ev := shot_event(cfg, enemy_id)
	if ev != "":
		play(ev, at)


# --- Ambiance d'arène (constat 15) ------------------------------------------------------------------------------------

## Lance en fondu la boucle d'ambiance `event_id` (`audio.json` → événement `amb_<arène>`, bus Ambiance), à la place de
## celle qui jouait. "" ou un événement inconnu : coupe l'ambiance en cours. Rien sans écran (serveur dédié, tests).
## Exemple : `Audio.play_ambience(MapCatalog.ambience(maps, map_id))` au chargement de l'arène.
func play_ambience(event_id: String) -> void:
	if event_id == _ambience_event and _ambience != null:
		return
	stop_ambience()
	if event_id == "" or DisplayServer.get_name() == "headless" or not _streams.has(event_id):
		return
	var ev: Dictionary = cfg["events"][event_id]
	var stream: AudioStream = (_streams[event_id] as Array)[0]
	if "loop" in stream:
		stream.set("loop", bool(ev.get("loop", true)))
	_ambience = AudioStreamPlayer.new()
	_ambience.stream = stream
	_ambience.bus = resolve_bus(str(ev.get("bus", "")))
	_ambience.volume_db = -60.0
	_ambience_event = event_id
	add_child(_ambience)
	_ambience.play()
	var target := float(ev.get("volume_db", 0.0)) + bus_trim_db(str(ev.get("bus", "")))
	_ambience.create_tween().tween_property(_ambience, "volume_db", target, ambience_fade_s())


## Coupe l'ambiance en cours en fondu (sortie de l'arène). Sans effet s'il n'y en a pas.
## Exemple : `tree_exiting.connect(Audio.stop_ambience, CONNECT_ONE_SHOT)`.
func stop_ambience() -> void:
	_ambience_event = ""
	if _ambience == null:
		return
	var old := _ambience
	_ambience = null
	if not is_instance_valid(old):
		return
	var tw := old.create_tween()
	tw.tween_property(old, "volume_db", -60.0, ambience_fade_s())
	tw.tween_callback(old.queue_free)


## Événement d'ambiance en cours ("" si aucune).
func ambience_event() -> String:
	return _ambience_event


## Durée des fondus d'ambiance en secondes (`audio.json > ambience_fade_s`).
func ambience_fade_s() -> float:
	return maxf(float(cfg.get("ambience_fade_s", 2.5)), 0.01)


# --- Répliques parlées (GDD Sons & musique R10, constat 15) -----------------------------------------------------------

## Événement d'une réplique (`audio.json > voice_events`) : « <clé>_<id> » s'il est déclaré dans la table (héros ou
## boss précis), sinon la clé seule ; "" si aucune réplique n'est produite. Statique et pure.
##   AudioService.voice_event(cfg, "boss_intro", "contremaitre")   # → "" tant qu'aucune voix n'est livrée
static func voice_event(config: Dictionary, key: String, who := "") -> String:
	var table: Dictionary = config.get("voice_events", {})
	var events: Dictionary = config.get("events", {})
	for k: String in ([key + "_" + who] if who != "" else []) + [key]:
		var ev := str(table.get(k, ""))
		if ev != "" and events.has(ev):
			return ev
	return ""


## Une réplique peut-elle partir ? (R10 : au plus une toutes les `gap_ms`, jamais pendant un télégraphe P1 parti il y
## a moins de `guard_ms`.) `last_voice_ms` / `last_p1_ms` < 0 : jamais. Statique et pure.
##   AudioService.voice_allowed(10000, 1000, -1, 8000, 1000)   # → true
static func voice_allowed(now_ms: int, last_voice_ms: int, last_p1_ms: int, gap_ms: int, guard_ms: int) -> bool:
	if last_voice_ms >= 0 and now_ms - last_voice_ms < gap_ms:
		return false
	return last_p1_ms < 0 or now_ms - last_p1_ms >= guard_ms


## Joue la réplique du moment `key` (hero_ult, hero_death, hero_level_up, boss_intro, boss_phase) pour `who` (id du
## héros ou du boss), sur le bus Voix. Sans effet tant que `voice_events` est vide.
## Exemple : `Audio.play_voice("boss_intro", global_position, boss_id)`.
func play_voice(key: String, at: Variant = null, who := "") -> void:
	var ev := voice_event(cfg, key, who)
	if ev == "":
		return
	var now := Time.get_ticks_msec()
	if not voice_allowed(now, _last_voice_ms, _last_p1_ms, int(float(cfg.get("voice_min_gap_s", 8.0)) * 1000.0),
			int(float(cfg.get("voice_telegraph_guard_s", 1.0)) * 1000.0)):
		return
	_last_voice_ms = now
	play(ev, at)


## Joue un événement. `at` = position 3D (ignorée pour les sons d'interface ou si null).
## Un même son déclenché deux fois pour le même coup (appel direct + écouteur) n'est joué qu'une fois (`dedup_ms`).
## `gain_db` : force de cette occurrence, ajoutée au volume de l'événement (un pas de marche est moins fort qu'un
## pas de course) ; `pitch` : hauteur de cette occurrence, multipliée à celle de l'événement (combo qui monte).
func play(event_id: String, at: Variant = null, gain_db := 0.0, pitch := 1.0) -> void:
	if DisplayServer.get_name() == "headless" or not _streams.has(event_id):
		return
	var ev: Dictionary = cfg["events"][event_id]
	var now := Time.get_ticks_msec()
	if voices.is_duplicate(event_id, at, now, int(cfg.get("dedup_ms", 40)), float(cfg.get("dedup_radius_m", 1.5))):
		return
	var decision: Dictionary = voices.request(event_id, int(ev.get("priority", 3)), now)
	if not decision["ok"]:
		return
	for id: int in decision["stop"]:
		_stop(id)
	voices.note_started(event_id, at, now)
	if int(ev.get("priority", 3)) == VoiceModel.P1:
		_last_p1_ms = now   # R10 : pas de réplique parlée sur un télégraphe (play_voice)
	var stream := _pick_variant(event_id)
	# Ducking (R2) : un télégraphe de boss baisse la musique et les P4 pendant sa durée
	if VoiceModel.ducks(ev.get("duck", false), get_tree().get_first_node_in_group("boss") != null):
		var hold := maxf(stream.get_length(), float(cfg.get("duck_hold_s", 1.0)))
		voices.start_duck(now, int(hold * 1000.0))
	var player := _make_player(ev, stream, at)
	if int(ev.get("priority", 3)) >= 4:
		player.set("volume_db", float(player.get("volume_db")) + duck_db())
	if pitch != 1.0:
		player.set("pitch_scale", float(player.get("pitch_scale")) * maxf(pitch, 0.05))
	if gain_db != 0.0:
		player.set("volume_db", float(player.get("volume_db")) + gain_db)
	var id := int(decision["id"])
	_players[id] = player
	player.connect("finished", _on_finished.bind(id))
	player.call("play")
	# Coupe courte (couches d'impact, 2026-11-26) : `length_s` puis fondu `fade_s`, pour n'utiliser que l'attaque
	# d'un fichier long sans en produire un nouveau
	var length := float(ev.get("length_s", 0.0))
	if length > 0.0:
		var tw := player.create_tween()
		player.set_meta(&"cut_tween", tw)
		tw.tween_interval(length)
		tw.tween_property(player, "volume_db", -60.0, maxf(float(ev.get("fade_s", 0.05)), 0.01))
		tw.tween_callback(_stop.bind(id))


func _make_player(ev: Dictionary, stream: AudioStream, at: Variant) -> Node:
	var player: Node
	var ui := bool(ev.get("ui", false)) or at == null
	if ui:
		var p2: AudioStreamPlayer = _free_2d.pop_back() if not _free_2d.is_empty() else null
		if p2 == null:
			p2 = AudioStreamPlayer.new()
			players_created += 1
		p2.stream = stream
		player = p2
	else:
		# F2 : atténuation calculée au départ du son par le modèle (plein ≤ 5 m, silence ≥ 40 m, plancher P1) ;
		# le lecteur 3D garde la direction (panoramique) sans ajouter sa propre atténuation.
		var p3: AudioStreamPlayer3D = _free_3d.pop_back() if not _free_3d.is_empty() else null
		if p3 == null:
			p3 = AudioStreamPlayer3D.new()
			p3.attenuation_model = AudioStreamPlayer3D.ATTENUATION_DISABLED
			p3.process_mode = Node.PROCESS_MODE_PAUSABLE  # pause solo : les effets du monde se figent (Edge Cases)
			players_created += 1
		p3.stream = stream
		player = p3
	var v: Dictionary = VoiceModel.variation(_u(), _u(), pitch_var_of(cfg, ev),
		float(cfg.get("volume_variation_db", 2.0)))
	var bus := str(ev.get("bus", ""))
	var distance_db := 0.0 if ui else distance_floor_db(_distance_db(at as Vector3, int(ev.get("priority", 3))), ev)
	player.set("pitch_scale", float(v["pitch"]) * float(ev.get("pitch", 1.0)))   # « pitch » : transposition fixe
	player.set("volume_db", float(ev.get("volume_db", 0.0)) + bus_trim_db(bus) + float(v["volume_db"]) + distance_db)
	player.set("bus", resolve_bus(bus))
	if player.get_parent() == null:
		add_child(player)
	if not ui:
		(player as Node3D).global_position = at
	return player


## Plancher d'atténuation d'un événement (`floor_db` dans audio.json, dB ≤ 0) : un son de mise en scène vu de loin
## par la caméra (coups de la porte de forge, ~40 m) reste fort tout en gardant sa direction. Statique et pure.
##   AudioService.distance_floor_db(-80.0, {"floor_db": -3.0})   # → -3.0
static func distance_floor_db(distance_db: float, ev: Dictionary) -> float:
	return maxf(distance_db, float(ev["floor_db"])) if ev.has("floor_db") else distance_db


## Variation de hauteur d'un événement (± fraction, audit point 28, 2026-12-04) : `pitch_var` de l'événement dans
## audio.json, sinon `pitch_variation` global. Hasard cosmétique seulement (aucun flux de gameplay). Statique et pure.
##   AudioService.event_pitch_var(cfg, "hit")   # → 0.09
static func event_pitch_var(config: Dictionary, event_id: String) -> float:
	return pitch_var_of(config, (config.get("events", {}) as Dictionary).get(event_id, {}))


## Même lecture à partir de l'entrée de l'événement déjà extraite d'audio.json.
static func pitch_var_of(config: Dictionary, ev: Dictionary) -> float:
	return float(ev.get("pitch_var", config.get("pitch_variation", 0.05)))


## Atténuation de ducking en cours (dB, ≤ 0) : appliquée par MusicService à la musique et ici aux sons P4.
## Exemple : `Music` ajoute `Audio.duck_db()` au volume de ses couches.
func duck_db() -> float:
	return voices.duck_db(Time.get_ticks_msec(), float(cfg.get("duck_db", -4.0))) if voices != null else 0.0


## Atténuation F2 selon la distance à l'auditeur (la caméra de jeu ; 0 m s'il n'y en a pas).
func _distance_db(at: Vector3, priority: int) -> float:
	var cam := get_viewport().get_camera_3d() if get_viewport() else null
	var d := cam.global_position.distance_to(at) if cam != null else 0.0
	var s: Dictionary = cfg.get("spatial", {})
	return VoiceModel.attenuation_db(d, priority, float(s.get("full_m", 5.0)), float(s.get("silent_m", 40.0)),
		float(s.get("p1_floor_db", -18.0)))


## Tirage cosmétique dans [−1, 1] (seul point de hasard du service).
func _u() -> float:
	return _cosmetic.randf_range(-1.0, 1.0)


## Variante au hasard (cosmétique), jamais la même que la précédente quand il y en a plusieurs.
func _pick_variant(event_id: String) -> AudioStream:
	var list: Array = _streams[event_id]
	var i := VoiceModel.pick_variant(list.size(), int(_last_variant.get(event_id, -1)), (_u() + 1.0) * 0.5)
	_last_variant[event_id] = i
	return list[i]


## Nombre de variantes chargées pour un événement (0 si absent).
func variant_count(event_id: String) -> int:
	return (_streams.get(event_id, []) as Array).size()


func _on_finished(id: int) -> void:
	_stop(id)


func _stop(id: int) -> void:
	var p: Node = _players.get(id)
	_players.erase(id)
	voices.release(id)
	if is_instance_valid(p):
		_release_player(p)


## Rend un lecteur au réservoir (arrêté, coupe courte annulée, signal détaché) ; détruit au-delà de `max_voices`.
func _release_player(p: Node) -> void:
	if p.has_meta(&"cut_tween"):
		var tw: Tween = p.get_meta(&"cut_tween")
		if tw != null and tw.is_valid():
			tw.kill()
		p.remove_meta(&"cut_tween")
	for c: Dictionary in p.get_signal_connection_list(&"finished"):
		p.disconnect(&"finished", c["callable"])
	p.call("stop")
	p.set("stream", null)
	if _free_2d.size() + _free_3d.size() + _players.size() >= int(cfg.get("max_voices", 48)) \
			or p.is_queued_for_deletion():
		p.queue_free()
	elif p is AudioStreamPlayer3D:
		_free_3d.append(p)
	else:
		_free_2d.append(p)


## Voix actives (sons en cours).
func voice_count() -> int:
	return voices.count()
