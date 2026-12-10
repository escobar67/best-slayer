extends RefCounted
## Ressources à préparer avant l'entrée des boss, pour que leur arrivée ne fige pas la partie.
##
## Mesure du 2026-12-04 (`tools/perf/mesure_arrivee_boss.gd`) : à froid, la scène d'un boss coûte 75 à 330 ms à
## charger et son modèle 3D (`bos_<id>_rig.glb`, chargé par `BossModel.scene_for` dans `_ready`) environ 5 ms. La
## scène était déjà chargée en tâche de fond sur le PC ; le modèle ne l'était pas. Ce module liste les deux.
## `WaveManager` les demande en tâche de fond au début de la partie et garde une référence sur chacun.
## Sans écran (`--headless`), rien ne se charge en tâche de fond (`LoadPolicy`) : l'à-coup y reste.
##
## Exemple : for path in BossPreload.paths(WaveManager.BOSSES, GameData.get_domain("bosses")): …


## Chemins à précharger : la scène de chaque boss de `scenes` (id -> chemin .tscn), suivie du modèle déclaré
## dans `bosses_data` (`<id>.model.scene`, données `assets/data/bosses.json`). Sans doublon, dans l'ordre des boss.
## Un boss sans modèle déclaré ne donne que sa scène. Les fichiers absents ne sont pas filtrés ici (l'appelant teste).
static func paths(scenes: Dictionary, bosses_data: Dictionary) -> Array[String]:
	var out: Array[String] = []
	for id: String in scenes:
		_add(out, str(scenes[id]))
		_add(out, model_path(id, bosses_data))
	return out


## Modèles 3D de tous les boss déclarés dans `bosses_data`, sans doublon, dans l'ordre des données. Sert à l'invité
## réseau (`ReplicaWorld.prewarm`) qui garde une référence sur chacun pour toute la partie.
static func model_paths(bosses_data: Dictionary) -> Array[String]:
	var out: Array[String] = []
	for id: Variant in bosses_data:
		_add(out, model_path(str(id), bosses_data))
	return out


## Chemin du modèle 3D déclaré pour le boss `id` dans `bosses_data`, ou "" s'il n'en a pas.
static func model_path(id: String, bosses_data: Dictionary) -> String:
	var entry: Variant = bosses_data.get(id, {})
	if not entry is Dictionary:
		return ""
	var model: Variant = (entry as Dictionary).get("model", {})
	if not model is Dictionary:
		return ""
	# Repli (ancien GLB) seulement si le modèle déclaré n'existe pas ; sinon le chemin déclaré, tel quel
	var path := str((model as Dictionary).get("scene", ""))
	var fallback := str((model as Dictionary).get("scene_repli", ""))
	if fallback != "" and (path == "" or not ResourceLoader.exists(path)):
		return fallback
	return path


static func _add(out: Array[String], path: String) -> void:
	if path != "" and not out.has(path):
		out.append(path)
