extends OmniLight3D
## Lumière tenue du Sceau de braise de Sévère (clic droit ; demande de Juan David du 2026-12-08 : « la lumière doit être
## en rapport avec ce qui se passe à l'écran, pas juste un truc qui s'allume »). Elle vit avec la tache de braise posée
## au sol et suit ce qu'on y voit :
##   - à la pose, elle jaillit avec la colonne de feu (`cast_kick`) puis retombe sur la lueur des braises ;
##   - entre deux pulsations, elle vacille comme les flammes basses (bruit lisse, `flicker`, `flicker_hz`) ;
##   - à chaque pulsation, elle claque avec les langues de feu (`pulse_kick`, retombée en `pulse_decay_s`) ;
##   - elle chauffe à chaque pulsation tombée (`energy_per_pulse`) : comme la détonation, qui grandit avec elles ;
##   - quand le sceau s'éteint, elle refroidit avec la tache (`fade`).
## Visuel local (ADR-0005) : ne décide rien. Réglages : `heroes/severe.json > vfx > seal_light`.
##
## Exemple :
##   var light := SealLight.new()
##   light.setup({"energy": 1.2, "pulse_kick": 3.0}, 3.6, false)
##   zone.add_child(light)          # puis light.kick() à chaque pulsation, light.fade(0.6) à la fin

## Réglages (`vfx > seal_light`)
var cfg: Dictionary = {}
## Pulsations déjà tombées (la lumière monte avec elles)
var heat := 0
var _kick := 0.0
var _t := 0.0
var _fading := -1.0
var _fade_s := 0.6
var _photo := false
var _phase := 0.0


## Prépare la lumière pour un sceau de rayon `radius` (m). `photo` : mode photosensible (ni vacillement ni claquement
## fort, `photo_mult` sur les à-coups).
func setup(c: Dictionary, radius: float, photo: bool) -> void:
	cfg = c
	_photo = photo
	omni_range = radius * float(cfg.get("range_mult", 2.2))
	omni_attenuation = float(cfg.get("attenuation", 1.2))
	light_specular = float(cfg.get("specular", 0.8))
	shadow_enabled = false
	_kick = float(cfg.get("cast_kick", 3.0)) * _kick_mult()
	_phase = float(get_instance_id() % 97) * 0.37
	light_energy = energy_at(0.0)


## À-coup d'une pulsation : la lumière claque puis retombe, et chauffe d'un cran.
func kick() -> void:
	heat += 1
	_kick = maxf(_kick, float(cfg.get("pulse_kick", 3.0)) * _kick_mult())


## Extinction en `seconds` s (le sceau refroidit), puis libération.
func fade(seconds: float) -> void:
	_fade_s = maxf(seconds, 0.05)
	_fading = 0.0


func _process(delta: float) -> void:
	_t += delta
	# Retombée exponentielle : à `pulse_decay_s`, il reste un tiers de l'à-coup
	_kick *= exp(-delta / maxf(float(cfg.get("pulse_decay_s", 0.22)), 0.02))
	var e := energy_at(_t)
	if _fading >= 0.0:
		_fading += delta
		e *= clampf(1.0 - _fading / _fade_s, 0.0, 1.0)
		if _fading >= _fade_s:
			queue_free()
	light_energy = e


## Énergie à l'instant `t` (s) : lueur de base + chaleur des pulsations tombées + à-coup en cours, × vacillement. Pure
## vis-à-vis de la scène (lit seulement l'état de la lumière).
func energy_at(t: float) -> float:
	var base := float(cfg.get("energy", 1.2)) + float(cfg.get("energy_per_pulse", 0.35)) * float(heat)
	var flicker := 0.0 if _photo else float(cfg.get("flicker", 0.25))
	var hz := float(cfg.get("flicker_hz", 9.0))
	# Deux sinus désaccordés : un vacillement de feu, sans motif régulier visible
	var wobble := 0.5 * sin(t * hz + _phase) + 0.5 * sin(t * hz * 1.73 + _phase * 2.1)
	return maxf(base * (1.0 + flicker * wobble * 0.5) + _kick, 0.0)


func _kick_mult() -> float:
	return float(cfg.get("photo_mult", 0.35)) if _photo else 1.0
