extends RefCounted
## Marques de Rouille d'un invité Fantassin (plan multijoueur, 2026-11-22 ; GDD Héros & compétences CA-12, GDD
## Multijoueur PVE règle commune 1) : l'hôte tient les marques que CHAQUE Fantassin pose (un nœud par héros sur
## l'ennemi, `player.gd > _rust_label`) ; l'invité ne voit que les siennes. L'hôte envoie à chaque invité Fantassin les
## CHANGEMENTS de ses marques (au rythme des instantanés, message fiable), l'invité les recopie sur ses répliques
## (`rust_marks.gd > mirror`). Fonctions pures, testées seules (`tests/unit/net/mark_mirror_test.gd`).
##
## Paquet : PackedInt32Array plat [id réseau, posées, plafond, seuil d'éclat, ...] ; une marque disparue part à 0.
## Exemple :
##   var now := MarkMirror.collect(enemies, MarkMirror.path_for(2), Callable(replicator, "ref_of"))   # {17: Vector3i(2, 3, 3)}
##   var packet := MarkMirror.diff(sent, now)                        # [17, 2, 3, 3]
##   MarkMirror.decode(packet)                                       # [[17, 2, 3, 3]]

const RustMarks := preload("res://src/gameplay/player/rust_marks.gd")

## Entrées au plus dans un paquet (au-delà : paquet refusé chez l'invité ; l'hôte n'en a jamais autant à la fois).
const MAX_ENTRIES := 256
## Plafond de marques accepté chez l'invité (3 de base, plus les augments : très au-dessus).
const MAX_MARKS := 32


## Chemin du nœud des marques du Fantassin de `slot` sur un ennemi (à garder en cache : un par emplacement).
static func path_for(slot: int) -> NodePath:
	return NodePath(RustMarks.node_name_for(slot))


## Hôte : marques posées sur chacun des `enemies` par le Fantassin dont le nœud de marques est `path` (`path_for`) :
## {id réseau: Vector3i(posées, plafond, seuil d'éclat)}. Un ennemi sans id réseau (`ref_of` renvoie ≤ 0), mort, ou sans
## marque posée n'y figure pas.
static func collect(enemies: Array, path: NodePath, ref_of: Callable) -> Dictionary:
	var out := {}
	for e: Variant in enemies:
		if not is_instance_valid(e) or not (e is Node) or (e as Node).get("is_dead") == true:
			continue
		var label := (e as Node).get_node_or_null(path)
		if label == null or int(label.get("count")) <= 0:
			continue
		var id := int(ref_of.call(e))
		if id > 0:
			out[id] = Vector3i(int(label.get("count")), int(label.get("max_marks")), int(label.get("burst_at")))
	return out


## Changements de `before` à `after` (formes de `collect`), en paquet plat ; vide si rien n'a changé.
static func diff(before: Dictionary, after: Dictionary) -> PackedInt32Array:
	var out := PackedInt32Array()
	for id: int in after:
		var v: Vector3i = after[id]
		if not before.has(id) or before[id] != v:
			out.append_array([id, v.x, v.y, v.z])
	for id: int in before:
		if not after.has(id):
			out.append_array([id, 0, 0, 0])
	return out


## Invité : paquet décodé en [[id, posées, plafond, seuil], ...], ou [] s'il est invalide (taille, id, bornes).
static func decode(packet: PackedInt32Array) -> Array:
	if packet.size() % 4 != 0 or packet.size() > MAX_ENTRIES * 4:
		return []
	var out: Array = []
	for i in range(0, packet.size(), 4):
		var id := packet[i]
		var count := packet[i + 1]
		var limit := packet[i + 2]
		var burst := packet[i + 3]
		if id <= 0 or count < 0 or count > MAX_MARKS or limit < 0 or limit > MAX_MARKS or burst < 0 or burst > MAX_MARKS:
			return []
		out.append([id, count, limit, burst])
	return out
