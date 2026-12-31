extends Node
## Écrit les valeurs de référence du VRAI jeu Godot pour les cartes du Débordement
## (Private/PvP/Tests/BSCartesGolden.h) : offres de niveau entières (pvp_items.gd > roll_level_offer : attaque,
## défense, augment de kit, carte spéciale, protection contre la malchance, repli sans spéciale), prises rognées aux
## plafonds (clamp_to_caps), et règles chiffrées de trois objets (pvp_item_behaviors.gd : Sceau de l'ultime, Poche
## profonde, Coup de grâce). Données : assets/data/pvp_items.json tel quel (sans les réglages d'Unreal).
## Lancer depuis la racine du dépôt :
##   godot --headless --path . unreal/tools/cloud-tests/modules/cartes_golden.tscn -- <fichier de sortie>

const PvpItems := preload("res://src/gameplay/items/pvp_items.gd")
const Behaviors := preload("res://src/gameplay/items/pvp_item_behaviors.gd")
const GameRng := preload("res://src/core/game_rng.gd")
const Lobby := preload("res://src/ui/pvp_lobby_model.gd")
const EndModel := preload("res://src/ui/pvp_end_model.gd")

## Augments de kit fictifs (seules l'id et la rareté comptent) : un « epique » ne doit jamais sortir.
const KIT := [["kit_c1", "commun"], ["kit_c2", "commun"], ["kit_r1", "rare"], ["kit_s1", "super_rare"], ["kit_e1", "epique"]]
const SEEDS := [1, 7, 42, 2026, -5, 99991]
const OFFERS := 30

var lines: PackedStringArray = []


func _ready() -> void:
	var out := "unreal/BestSlayer/Source/BestSlayer/Private/PvP/Tests/BSCartesGolden.h"
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		out = args[0]
	var cat := PvpItems.catalog()
	lines.append("#pragma once")
	lines.append("")
	lines.append("// Généré par unreal/tools/cloud-tests/modules/cartes_golden.golden.gd avec Godot %s : ne pas modifier à la main." % Engine.get_version_info()["string"])
	lines.append("")
	lines.append("namespace BSCartesGolden")
	lines.append("{")
	lines.append("/**")
	lines.append(" * Une suite de 30 offres de niveau sur un flux GameRng(Seed). Offres séparées par « ; » : « id/rareté » ×3 (« * » après")
	lines.append(" * la 3e si c'est une vraie carte spéciale), « | », puis la prise : « id=stat:valeur… » (carte de base rognée),")
	lines.append(" * « +id » (spéciale) ou « kit ». Règle du joueur : il prend la carte (n + Seed) % 3, jamais une spéciale au maximum.")
	lines.append(" * Mauvaise série : +1 quand la carte d'attaque est commune, sinon 0. Sans spéciale : +1, sinon 0.")
	lines.append(" * Full : le joueur possède déjà tous les objets spéciaux au maximum (la 3e carte devient une carte de base).")
	lines.append(" */")
	lines.append("struct FRun { const char* Seed; int TeamSize; double KitChance; int PityAfter; int Full; const char* Offers; };")
	lines.append("inline const char* const Kit[][2] = {")
	for k in KIT:
		lines.append("\t{\"%s\", \"%s\"}," % [k[0], k[1]])
	lines.append("};")
	lines.append("inline const FRun Runs[] = {")
	for s: int in SEEDS:
		for team in [1, 2]:
			for kit_chance in [0.0, 0.45]:
				for pity_after in [0, 3]:
					lines.append("\t{\"%d\", %d, %s, %d, 0, \"%s\"}," % [s, team, _num(kit_chance), pity_after, _run(cat, s, team, kit_chance, pity_after, false)])
		lines.append("\t{\"%d\", 2, %s, 3, 1, \"%s\"}," % [s, _num(0.45), _run(cat, s, 2, 0.45, 3, true)])
	lines.append("};")
	lines.append("")
	lines.append("/** Fn(In) = Out : seal(monstres, héros), purse(vague, élite), reap(sorte 0 monstre 1 élite 2 boss 3 héros). */")
	lines.append("struct FRule { const char* Fn; double A; double B; double Out; };")
	lines.append("inline const FRule Rules[] = {")
	var items: Dictionary = cat["items"]
	var seal: Dictionary = (items["sceau_ultime"] as Dictionary)["params"]
	var purse: Dictionary = (items["poche_profonde"] as Dictionary)["params"]
	var reap: Dictionary = (items["coup_de_grace"] as Dictionary)["params"]
	for m in 13:
		for h in 5:
			lines.append("\t{\"seal\", %d, %d, %s}," % [m, h, _num(Behaviors.seal_share(m, h, seal))])
	for w in range(-2, 41):
		for e in [false, true]:
			lines.append("\t{\"purse\", %d, %d, %s}," % [w, int(e), _num(Behaviors.purse_gold(w, e, purse))])
	var kinds := ["monster", "elite", "boss", "hero"]
	for k in kinds.size():
		lines.append("\t{\"reap\", %d, 0, %s}," % [k, _num(Behaviors.execute_threshold(kinds[k], float(reap["execute_below"]),
			float(reap["elite_below"]), float(reap["hero_below"])))])
	lines.append("};")
	_lobby()
	_end()
	lines.append("}")
	var f := FileAccess.open(out, FileAccess.WRITE)
	f.store_string("\n".join(lines) + "\n")
	f.close()
	print("BSCartesGolden écrit : ", out, " (", SEEDS.size() * 9, " suites)")
	get_tree().quit(0)


func _run(cat: Dictionary, s: int, team: int, kit_chance: float, pity_after: int, full: bool) -> String:
	var rng = GameRng.new(s)
	var owned := {}
	if full:
		for id: String in (cat["items"] as Dictionary):
			owned[id] = int(((cat["items"] as Dictionary)[id] as Dictionary).get("copies", 1))
	var picked: Array = []
	var pity := 0
	var misses := 0
	var kit: Array = []
	for k in KIT:
		kit.append({"id": k[0], "rarity": k[1]})
	var offers: PackedStringArray = []
	for n in OFFERS:
		var ctx := {"team_size": team, "pity_misses": pity, "pity_after": pity_after, "special_misses": misses,
			"kit_items": kit, "kit_chance": kit_chance}
		var r: Dictionary = PvpItems.roll_level_offer(rng, owned, picked, ctx, cat)
		var items: Array = r["items"]
		var parts: PackedStringArray = []
		for it: Dictionary in items:
			parts.append("%s/%s" % [it["id"], it.get("rarity", "")])
		var text := ",".join(parts) + ("*" if bool(r["special"]) else "")
		var took := ""
		if not items.is_empty():
			var c: Dictionary = items[(n + absi(s)) % items.size()]
			if bool(c.get("pvp_base", false)):
				var clamped := PvpItems.clamp_to_caps(c, picked, cat)
				picked.append(clamped)
				var st: PackedStringArray = []
				var stats: Dictionary = clamped.get("stats", {})
				var keys := stats.keys()
				keys.sort()
				for k: String in keys:
					st.append("%s:%s" % [k, _num(float(stats[k]))])
				took = "%s=%s" % [c["id"], ",".join(st)]
			elif bool(c.get("pvp", false)):
				owned[str(c["id"])] = int(owned.get(str(c["id"]), 0)) + 1
				took = "+" + str(c["id"])
			else:
				took = "kit"
		offers.append(text + "|" + took)
		pity = pity + 1 if not items.is_empty() and str((items[0] as Dictionary).get("rarity", "")) == "commun" else 0
		misses = 0 if bool(r["special"]) else misses + 1
	return ";".join(offers)


# --- Salon (pvp_lobby_model.gd) : bots « aléatoire » tirés d'après la graine, choix qui défilent ---------------------

func _lobby() -> void:
	lines.append("")
	lines.append("/** Salon : Choices (emplacements 1 à 4, « random » pour un bot au hasard), graine → héros des 4 emplacements. */")
	lines.append("struct FLobby { const char* Seed; const char* Heroes; const char* Choices; const char* Roster; };")
	lines.append("inline const FLobby Lobbies[] = {")
	var lists := [["fantassin", "severe", "demain_9", "breche"], ["fantassin", "severe", "demain_9"], ["breche", "fantassin", "severe", "demain_9", "soigneur"], ["severe"]]
	var picks := [["fantassin", "random", "random", "random"], ["severe", "random", "severe", "random"], ["breche", "fantassin", "random", "demain_9"],
		["demain_9", "random", "random", "breche"], ["fantassin", "severe", "demain_9", "breche"]]
	var seeds := [0, 1, 2, 3, 7, 42, 1234, 99999, -1, -987654321, 2147483647, 2147483648, 9007199254740993, -9223372036854775807]
	for x in range(1, 41):
		seeds.append(x * 7919 + x * x * 104729)
	for heroes: Array in lists:
		for c: Array in picks:
			for sd: int in seeds:
				var choices := {1: c[0], 2: c[1], 3: c[2], 4: c[3]}
				var roster: PackedStringArray = []
				for p: Dictionary in Lobby.resolve(choices, sd, heroes):
					roster.append(str(p["hero_id"]))
				lines.append("\t{\"%d\", \"%s\", \"%s\", \"%s\"}," % [sd, ",".join(heroes), ",".join(c), ",".join(roster)])
	lines.append("};")
	lines.append("/** Choix suivant (Step 1) ou précédent (−1) d'un emplacement ; Playable vide : tous les héros. */")
	lines.append("struct FCycle { const char* Current; int Slot; int Step; const char* Heroes; const char* Playable; const char* Out; };")
	lines.append("inline const FCycle Cycles[] = {")
	var heroes4 := ["fantassin", "severe", "demain_9", "breche"]
	for playable: Array in [[], ["fantassin", "breche"]]:
		for slot in [1, 2, 3, 4]:
			for step in [1, -1, 2]:
				for cur in ["fantassin", "severe", "demain_9", "breche", "random", "", "inconnu"]:
					var nxt: Dictionary = Lobby.cycle({slot: cur}, slot, step, heroes4, playable)
					lines.append("\t{\"%s\", %d, %d, \"%s\", \"%s\", \"%s\"}," % [cur, slot, step, ",".join(heroes4), ",".join(playable), str(nxt[slot])])
	lines.append("};")


# --- Écran de fin (pvp_end_model.gd) : pourcentages des Fanaux, raison, meilleures valeurs -------------------------

func _end() -> void:
	lines.append("")
	lines.append("struct FFanal { double A; double B; const char* OutA; const char* OutB; };")
	lines.append("inline const FFanal Fanals[] = {")
	var ratios := [0.0, 0.001, 0.004, 0.005, 0.006, 0.01, 0.0149, 0.25, 0.5, 0.6201, 0.6249, 0.62, 0.6239, 0.994, 0.995, 0.996, 1.0, 1.2, -0.1]
	for a: float in ratios:
		for b: float in ratios:
			var t: Array = EndModel.fanal_texts(a, b)
			lines.append("\t{%s, %s, \"%s\", \"%s\"}," % [_num(a), _num(b), t[0], t[1]])
	lines.append("};")
	lines.append("/** Résultat (0 gagné, 1 perdu, 2 égalité) et raison du directeur → clé du texte. */")
	lines.append("struct FReason { int Result; const char* Reason; const char* Key; const char* Title; };")
	lines.append("inline const FReason Reasons[] = {")
	var results := ["won", "lost", "draw"]
	for r in results.size():
		for reason in ["fanal", "timeout", "abandon", "abandoned", "", "autre"]:
			lines.append("\t{%d, \"%s\", \"%s\", \"%s\"}," % [r, reason, EndModel.reason_key(results[r], reason), EndModel.title_key(results[r])])
	lines.append("};")
	lines.append("/** Gagnant (\"\" égalité, rouge, bleu) et équipe du poste → 0 gagné, 1 perdu, 2 égalité. */")
	lines.append("struct FResult { const char* Winner; const char* Local; int Result; };")
	lines.append("inline const FResult Results[] = {")
	for w in ["", "rouge", "bleu"]:
		for l in ["rouge", "bleu"]:
			lines.append("\t{\"%s\", \"%s\", %d}," % [w, l, results.find(EndModel.result(w, l))])
	lines.append("};")
	lines.append("/** Tableau de fin : 4 joueurs × 5 colonnes (dégâts aux héros, K.O., K.O. subis, dégâts au Fanal, monstres) → meilleure valeur par colonne (−1 : aucune). */")
	lines.append("struct FBest { int Values[4][5]; int Best[5]; };")
	lines.append("inline const FBest Bests[] = {")
	var cols: Array = EndModel.COLUMNS
	var g := 12345
	for n in 160:
		var players: Array = []
		var rows: PackedStringArray = []
		for p in 4:
			var row := {}
			var vals: PackedStringArray = []
			for col: String in cols:
				g = (g * 1103515245 + 12345) % 2147483648
				var v := 0 if (g >> 8) % 3 == 0 and n % 4 != 0 else (g >> 4) % (6 if n % 2 == 0 else 400)
				if n % 9 == 0:
					v = 0
				row[col] = v
				vals.append(str(v))
			players.append(row)
			rows.append("{" + ", ".join(vals) + "}")
		var best: Dictionary = EndModel.best_values(players)
		var bv: PackedStringArray = []
		for col: String in cols:
			bv.append(str(int(best.get(col, -1))))
		lines.append("\t{{%s}, {%s}}," % [", ".join(rows), ", ".join(bv)])
	lines.append("};")


func _num(v: float) -> String:
	return "%.6f" % v
