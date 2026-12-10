extends RefCounted
## Mode Entraînement (outil de test du créateur, façon « Practice Tool ») : arène sans vagues, boss invoqués à la
## demande, héros renforcé à volonté. Demande de Juan David du 2026-12-10 : voir les boss sans jouer 20 manches.
##
## OUTIL DE DÉVELOPPEMENT, PAS DU JEU : disponible seulement quand le jeu tourne depuis l'éditeur Godot (fonctionnalité
## « editor »), jamais dans une version exportée, debug ou release. Les multiplicateurs ci-dessous ne sont pas de
## l'équilibrage : ce sont des tricheries de test, posées sur le bloc de stats du héros (source `practice`) par les
## mêmes modificateurs que les objets. Les dégâts restent calculés par Combat ; aucune valeur de données n'est touchée.

## Source des modificateurs de triche dans le bloc de stats du héros (retirée d'un coup par `remove_source`).
const SOURCE := "practice"

## Boss invocables : identifiant → scène. Les trois premiers sont ceux de la partie (`wave_manager.gd > BOSSES`) ;
## l'Astrarique est la rencontre de la Cour des Astres Morts, absente des vagues.
const BOSSES := {
	"contremaitre": "res://src/gameplay/bosses/contremaitre.tscn",
	"mere_crachat": "res://src/gameplay/bosses/mere_crachat.tscn",
	"grand_recycleur": "res://src/gameplay/bosses/grand_recycleur.tscn",
	"astrarique": "res://src/gameplay/bosses/astrarique.tscn",
}
## Ordre d'affichage des boss dans le panneau.
const BOSS_ORDER: Array[String] = ["contremaitre", "mere_crachat", "grand_recycleur", "astrarique"]

## Vies de l'Entraînement (`solo_respawns` du serveur) : assez pour ne jamais finir la séance en mourant.
const RESPAWNS := 999

## Paliers du bouton « Dégâts » (multiplicateur des dégâts d'attaque et de compétence), parcourus en boucle.
const DAMAGE_STEPS: Array[float] = [1.0, 3.0, 10.0]
## « Recharges rapides » : multiplicateur des recharges (le bloc de stats les borne à 0,3 au plus bas).
const FAST_COOLDOWN_MULT := 0.3
## Stats de recharge touchées par « Recharges rapides ».
const COOLDOWN_STATS: Array[StringName] = [&"skill_cooldown_mult", &"dash_cooldown_mult", &"attack_cooldown_mult"]
## Stats de dégâts touchées par le palier de dégâts.
const DAMAGE_STATS: Array[StringName] = [&"damage_mult", &"skill_damage_mult"]


## Vrai si le mode Entraînement peut exister sur ce poste : seulement depuis l'éditeur (`OS.has_feature("editor")`).
## `is_editor` est injecté pour les tests. Exemple : `PracticeRules.available(OS.has_feature("editor"))`.
static func available(is_editor: bool) -> bool:
	return is_editor


## Scène du boss `boss_id`, ou "" s'il n'est pas invocable.
static func boss_scene(boss_id: String) -> String:
	return str(BOSSES.get(boss_id, ""))


## Palier de dégâts suivant `current` dans `DAMAGE_STEPS` (retour à ×1 après le dernier, ×1 si inconnu).
static func next_damage_step(current: float) -> float:
	var i := DAMAGE_STEPS.find(current)
	return DAMAGE_STEPS[(i + 1) % DAMAGE_STEPS.size()] if i >= 0 else DAMAGE_STEPS[0]


## Modificateurs de triche à poser sur le bloc de stats : liste de `{stat, layer, value}` (couche « mult »).
## Rien à ×1 sans recharges rapides. Exemple : `cheat_modifiers(3.0, true)` → dégâts ×3 et recharges ×0,3.
static func cheat_modifiers(damage_mult: float, fast_cooldowns: bool) -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	if damage_mult != 1.0:
		for s in DAMAGE_STATS:
			out.append({"stat": s, "layer": "mult", "value": damage_mult})
	if fast_cooldowns:
		for s in COOLDOWN_STATS:
			out.append({"stat": s, "layer": "mult", "value": FAST_COOLDOWN_MULT})
	return out


## Pose les tricheries sur `block` (bloc de stats du héros) à la place des précédentes. Stat absente du bloc : ignorée.
static func apply(block: RefCounted, damage_mult: float, fast_cooldowns: bool) -> void:
	block.call("remove_source", SOURCE)
	for m: Dictionary in cheat_modifiers(damage_mult, fast_cooldowns):
		if bool(block.call("has_stat", m["stat"])):
			block.call("add_modifier", m["stat"], str(m["layer"]), float(m["value"]), SOURCE)


## XP qui manque au héros pour passer exactement au niveau suivant (≥ 1).
static func xp_to_next_level(xp: int, needed: int) -> int:
	return maxi(needed - xp, 1)
