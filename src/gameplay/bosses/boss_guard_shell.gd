extends MeshInstance3D
## Coque de garde visible autour d'un boss fermé (Astrarique ; demande de Juan David du 2026-12-10 : l'état fermé doit
## se voir « sur le personnage aussi »). Dôme violet de la Faille, net sur le pourtour (`boss_guard_shell.gdshader`) :
## présent quand le boss est fermé, il s'efface quand il s'ouvre (récupération, Étourdi) avec un éclat d'ouverture, et
## s'illumine à chaque coup encaissé fermé. Lit l'état du boss à chaque image : marche aussi chez l'invité (l'état est
## répliqué). Présentation seulement : les dégâts réduits sont appliqués par le boss (`BossGuard.damage_mult`).
## Réglages : `bosses.json > <boss> > guard` (shell_color, shell_size, shell_y, shell_fade_s, shell_energy,
## shell_hit_flash_s, open_burst).
##
## Exemple : var shell := BossGuardShell.new(); boss.add_child(shell); shell.setup(boss, boss.boss.get("guard", {}))

const BossGuard := preload("res://src/gameplay/bosses/boss_guard.gd")
const SHADER := preload("res://assets/shaders/boss_guard_shell.gdshader")

var _boss: Node3D
var _cfg := {}
var _mat: ShaderMaterial
var _alpha := 0.0
var _flash := 0.0
var _was_closed := true
var _last_health := 0.0


## Branche la coque sur `boss` (un `boss_base.gd`) avec les réglages `guard_cfg`.
func setup(boss: Node3D, guard_cfg: Dictionary) -> void:
	_boss = boss
	_cfg = guard_cfg
	name = "GuardShell"
	var sphere := SphereMesh.new()
	sphere.radius = 1.0
	sphere.height = 2.0
	sphere.radial_segments = 48
	sphere.rings = 24
	mesh = sphere
	var size: Array = _cfg.get("shell_size", [5.6, 6.8, 5.6])
	scale = Vector3(float(size[0]), float(size[1]), float(size[2])) * 0.5
	position = Vector3(0.0, float(_cfg.get("shell_y", 2.9)), 0.0)
	cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_mat = ShaderMaterial.new()
	_mat.shader = SHADER
	_mat.set_shader_parameter("color", Color(str(_cfg.get("shell_color", "#A45CFF"))))
	_mat.set_shader_parameter("energy", float(_cfg.get("shell_energy", 1.2)))
	_mat.set_shader_parameter("alpha", 0.0)
	material_override = _mat
	_last_health = float(boss.get("health"))


func _process(delta: float) -> void:
	if not is_instance_valid(_boss):
		return
	var dead := bool(_boss.get("is_dead"))
	var closed := not dead and BossGuard.is_closed(int(_boss.get("state")))
	var staged := _boss.has_meta(&"intro_focus")
	if staged:
		closed = false   # entrée mise en scène (Faille géante…) : pas de dôme sur une place encore vide
	if _was_closed and not closed and not dead and not staged:
		_flash = maxf(_flash, float(_cfg.get("open_burst", 1.6)))   # elle s'ouvre : éclat bref, puis la coque s'efface
	_was_closed = closed or staged
	var health := float(_boss.get("health"))
	if closed and health < _last_health - 0.001:
		_flash = maxf(_flash, 1.0)   # coup encaissé fermé : la coque s'illumine
	_last_health = health
	_alpha = BossGuard.approach(_alpha, 1.0 if closed else 0.0, delta, float(_cfg.get("shell_fade_s", 0.25)))
	_flash = maxf(_flash - delta / maxf(float(_cfg.get("shell_hit_flash_s", 0.3)), 0.01), 0.0)
	visible = _alpha > 0.001 or _flash > 0.001
	_mat.set_shader_parameter("alpha", maxf(_alpha, minf(_flash, 1.0) * 0.6))
	_mat.set_shader_parameter("flash", _flash)
