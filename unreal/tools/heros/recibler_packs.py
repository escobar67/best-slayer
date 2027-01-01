"""Passe les gestes des packs Paragon (Greystone, Kwang) sur le Fantassin, dans un projet Unreal à part (BS_Packs).

Lancer, sans fenêtre (relançable : chaque étape refait ses propres assets) :
  UnrealEditor-Cmd.exe "<abs>/BS_Packs.uproject" -run=pythonscript -script="<abs>/unreal/tools/heros/recibler_packs.py" -unattended -stdout
Étape(s) par la variable d'environnement BS_ETAPE, séparées par des virgules :
  import   importe le Fantassin sans cape (unreal/tools/props/chr_fantassin_tripo_jeu.glb) au chemin /Game du jeu ;
  rigs     IK Rig des trois squelettes et IK Retargeter de chaque pack (chaînes déclarées une par une, relues dans rigs.json) ;
  recibler gestes de GESTES (BS_GESTES=nom,nom pour en choisir) vers /Game/BestSlayer/AnimationsParagon/essais/<pack>, puis relevé des poses ;
  appliquer  écrit dans ces gestes la main, l'avant-bras et le poing corrigés par controler_packs.py (Python ordinaire) ;
  releve   écrit les os et les poses de repos des trois squelettes (Saved/reciblage/releve.json).
Licence : les packs sont réservés aux produits Unreal. Aucun .uasset, .fbx ou .glb qui en sort n'entre dans le dépôt
(public) ; seuls ce script, les chiffres et les planches d'images y vont. Les fichiers des packs ne sont jamais modifiés.
"""
import json
import os
import sys

import unreal

TOOLS = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
# Héros visé. BS_HEROS=severe|demain_9|breche : essais à part (dossiers et réglages au nom du héros), GLB du jeu (BestSlayer/SourceArt) dans BS_HEROS_GLB
WHO = os.environ.get("BS_HEROS") or "fantassin"
MESH = {"fantassin": "SK_Fantassin", "severe": "SK_Severe", "demain_9": "SK_Demain9", "breche": "SK_Breche"}
# Ennemis et boss au corps humain : (modèle dans assets/models, maillage importé). Astrarique n'y est pas : il flotte, quatre bras, ni jambes ni tête.
MONSTRES = {"faucheur": ("enemies/enm_faucheur_tripo_rig", "SK_Faucheur"), "tank": ("enemies/enm_tank_tripo_rig", "SK_Tank"),
            "fissureur": ("enemies/enm_fissureur_tripo_rig", "SK_Fissureur"), "contremaitre": ("bosses/bos_contremaitre_robot", "SK_Contremaitre"),
            "grand_recycleur": ("bosses/bos_grand_recycleur_tripo", "SK_GrandRecycleur"),
            # animés entièrement à la main (gestes_petits.py, gestes_geants.py, gestes_rebuts.py) : import et cuisson seulement, aucun pack
            "tireur": ("enemies/enm_tireur_tripo_rig", "SK_Tireur"), "petard": ("enemies/enm_petard_tripo_rig", "SK_Petard"),
            "mere_crachat": ("bosses/bos_mere_crachat_tripo", "SK_MereCrachat"), "astrarique": ("bosses/bos_astrarique_tripo", "SK_Astrarique"),
            "bourdon": ("enemies/enm_bourdon", "SK_Bourdon"), "glaneur": ("enemies/enm_glaneur", "SK_Glaneur"), "arpenteur": ("enemies/enm_arpenteur", "SK_Arpenteur")}
# Squelettes simplifiés : bassin, puis chaînes (nom, premier os, dernier os, but IK). Mêmes noms que la table humaine ; une chaîne absente garde le repos.
# Un os de jambe sans pied n'a pas de but IK : le pied est tenu hors d'Unreal.
SIMPLES = {
    "tank": ("hips", [("Spine", "torso", "torso", ""), ("Head", "head", "head", ""), ("LeftArm", "arm_L", "arm_L", ""), ("RightArm", "arm_R", "forearm_R", ""),
                      ("LeftLeg", "thigh_L", "shin_L", ""), ("RightLeg", "thigh_R", "shin_R", "")]),
    "fissureur": ("body", [("Spine", "chest", "chest", ""), ("Head", "head", "head", ""), ("LeftArm", "arm_L", "forearm_L", ""), ("RightArm", "arm_R", "forearm_R", ""),
                           ("LeftLeg", "thigh_L", "shin_L", ""), ("RightLeg", "thigh_R", "shin_R", "")]),
    "grand_recycleur": ("hips", [("Spine", "chest", "chest", ""), ("LeftClavicle", "shoulder_L", "shoulder_L", ""), ("RightClavicle", "shoulder_R", "shoulder_R", ""),
                                 ("LeftArm", "arm_L", "fore_L", ""), ("RightArm", "arm_R", "fore_R", ""),
                                 ("LeftLeg", "thigh_L", "foot_L", "LeftFootIK"), ("RightLeg", "thigh_R", "foot_R", "RightFootIK")])}
MODEL = MONSTRES[WHO][0] if WHO in MONSTRES else "characters/chr_{}_tripo_jeu".format(WHO)
MESH = MONSTRES[WHO][1] if WHO in MONSTRES else MESH[WHO]
OTHER = WHO != "fantassin"
GLB = os.environ["BS_HEROS_GLB"] if OTHER else os.path.join(TOOLS, "props", "chr_fantassin_tripo_jeu.glb")
HERO = "/Game/BestSlayer/Models/" + MODEL
OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "reciblage", *([WHO] if OTHER else []))
ALL_PACKS = {
    "greystone": {"root": "/Game/ParagonGreystone/Characters/Heroes/Greystone", "mesh": "Meshes/Greystone"},
    "kwang": {"root": "/Game/ParagonKwang/Characters/Heroes/Kwang", "mesh": "Meshes/Kwang_GDC"},
    "gideon": {"root": "/Game/ParagonGideon/Characters/Heroes/Gideon", "mesh": "Meshes/Gideon"},
    "steel": {"root": "/Game/ParagonSteel/Characters/Heroes/Steel", "mesh": "Meshes/Steel"},
    "countess": {"root": "/Game/ParagonCountess/Characters/Heroes/Countess", "mesh": "Meshes/SM_Countess"},
    "riktor": {"root": "/Game/ParagonRiktor/Characters/Heroes/Riktor", "mesh": "Meshes/Riktor"},
    "sevarog": {"root": "/Game/ParagonSevarog/Characters/Heroes/Sevarog", "mesh": "Meshes/Sevarog"},
    "dramatic": {"root": "/Game/DramaticDeath", "mesh": "Demo/ControlRig/Characters/Mannequins/Meshes/SKM_Manny"},      # Darkania Works, CC-BY : à citer dans les crédits
}
PACKS = {k: ALL_PACKS[k] for k in {"severe": ("gideon",), "breche": ("steel",), "demain_9": ("greystone", "kwang", "gideon", "steel"), "faucheur": ("countess", "greystone"), "tank": ("steel",), "fissureur": ("steel",),
                                   "contremaitre": ("steel", "greystone", "riktor"), "grand_recycleur": ("steel", "sevarog")}.get(WHO, () if WHO in MONSTRES else ("greystone", "kwang"))}      # packs dont le héros prend ses gestes
if os.environ.get("BS_PACKS"):      # essai d'un pack de plus, sans refaire les autres
    PACKS = {k: ALL_PACKS[k] for k in os.environ["BS_PACKS"].split(",")}
LIB = unreal.EditorAssetLibrary


def write(name, data):
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, name), "w", encoding="utf-8") as handle:
        json.dump(data, handle, ensure_ascii=False, indent=1)


def importer():
    """Import du jeu (import_models.py : mêmes pipelines, mêmes noms), sans son main()."""
    path = os.path.join(TOOLS, "import_models.py")
    with open(path, encoding="utf-8") as handle:
        source = handle.read()
    head, _, tail = source.rpartition("\nmain()")
    if tail.strip():
        raise RuntimeError("import_models.py ne finit plus par main()")
    space = {"__file__": path, "__name__": "import_models"}
    exec(compile(head, path, "exec"), space)
    model = {"id": WHO, "tag": MESH[3:], "path": MODEL}
    space["import_glb"](GLB, HERO, model)
    unreal.log("BS renommages : {}".format(space["tidy_names"](model, HERO)))


def bones(mesh):
    """Os, parents et pose de repos (repère du composant, cm)."""
    pose = unreal.AnimPose()
    pose = unreal.AnimPoseExtensions.get_reference_pose(mesh.get_editor_property("skeleton"))
    names = [str(n) for n in unreal.AnimPoseExtensions.get_bone_names(pose)]
    out = {}
    for name in names:
        t = unreal.AnimPoseExtensions.get_ref_bone_pose(pose, name, unreal.AnimPoseSpaces.WORLD)
        p, q = t.translation, t.rotation
        out[name] = [round(v, 3) for v in (p.x, p.y, p.z)] + [round(v, 4) for v in (q.x, q.y, q.z, q.w)]
    return out


def releve():
    data, known = {}, os.path.join(OUT, "releve.json")
    if os.environ.get("BS_PACKS") and os.path.exists(known):
        with open(known, encoding="utf-8") as handle:
            data = json.load(handle)
    for name, mesh in [(WHO, HERO + "/" + MESH)] + [(k, "{}/{}".format(p["root"], p["mesh"])) for k, p in PACKS.items()]:
        asset = unreal.load_asset(mesh)
        b = asset.get_bounds()
        data[name] = {"mesh": mesh, "haut_cm": round(b.box_extent.z * 2, 1),
                      "materiaux": [str(m.get_editor_property("material_slot_name")) for m in asset.get_editor_property("materials")],
                      "os": bones(asset)}
        lib = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
        data[name]["sockets"] = [str(asset.get_socket_by_index(i).get_editor_property("socket_name")) + ">" + str(asset.get_socket_by_index(i).get_editor_property("bone_name")) for i in range(asset.num_sockets())]
        data[name]["arme"] = {str(o.get_editor_property("socket_name")): [str(o.get_editor_property("bone_name")), [round(v, 3) for v in o.get_editor_property("relative_location").to_tuple()]]
                              for o in (asset.get_socket_by_index(i) for i in range(asset.num_sockets())) if "weapon" in str(o.get_editor_property("socket_name")).lower() or "sword" in str(o.get_editor_property("socket_name")).lower()}
    write("releve.json", data)


RIGS = "/Game/BestSlayer/AnimationsParagon/rigs"
SOURCE, TARGET = unreal.RetargetSourceOrTarget.SOURCE, unreal.RetargetSourceOrTarget.TARGET


SUFFIX = "_" + WHO if OTHER else ""
OURS = ("IK_" + WHO,) + tuple("RTG_" + k + SUFFIX for k in PACKS) + (("IK_steel", "IK_dramatic") if WHO == "breche" else ("IK_countess",) if WHO == "severe" else ("IK_riktor",) if WHO == "contremaitre" else ("IK_sevarog",) if WHO == "grand_recycleur" else () if OTHER else ("IK_greystone", "IK_kwang"))


def fresh(name, factory, kind):
    """Asset de réglage, créé ou vidé : en ligne de commande, Unreal refuse d'effacer puis de recréer au même nom."""
    path = "{}/{}".format(RIGS, name)
    if not LIB.does_asset_exist(path):
        return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, RIGS, kind, factory())
    if name not in OURS:
        raise RuntimeError("{} n'est pas un réglage de ce script : pas de remise à zéro".format(path))
    asset = unreal.load_asset(path)
    if isinstance(asset, unreal.IKRigDefinition):
        control = unreal.IKRigController.get_controller(asset)
        for chain in [str(c.get_editor_property("chain_name")) for c in control.get_retarget_chains()]:
            control.remove_retarget_chain(chain)
        while control.get_num_solvers():
            control.remove_solver(0)
        for goal in [str(g.get_editor_property("goal_name")) for g in control.get_all_goals()]:
            control.remove_goal(goal)
    else:
        control = unreal.IKRetargeterController.get_controller(asset)
        for side in (SOURCE, TARGET):
            control.reset_retarget_pose(control.get_current_retarget_pose_name(side), [], side)
    return asset


def chain_table(hero):
    """Chaînes : (nom, premier os, dernier os, but IK). La définition automatique d'Unreal ne reconnaît pas les os
    « mixamorig_ » du Fantassin ; les mêmes noms des deux côtés suffisent à les apparier."""
    if hero and WHO in SIMPLES:
        return SIMPLES[WHO][1]
    m = "mixamorig_"
    rows = [("Spine", m + "Spine", m + "Spine2", "") if hero else ("Spine", "spine_01", "spine_05", ""),
            ("Neck", m + "Neck", m + "Neck", "") if hero else ("Neck", "neck_01", "neck_02", ""),
            ("Head", m + "Head", m + "Head", "") if hero else ("Head", "head", "head", "")]
    for side, s in (("Left", "l"), ("Right", "r")):
        h = m + side
        rows += [(side + "Clavicle", h + "Shoulder", h + "Shoulder", ""), (side + "Arm", h + "Arm", h + "Hand", side + "HandIK"),
                 (side + "Leg", h + "UpLeg", h + "Foot", side + "FootIK"), (side + "Toe", h + "ToeBase", h + "ToeBase", "")] if hero else [
                (side + "Clavicle", "clavicle_" + s, "clavicle_" + s, ""), (side + "Arm", "upperarm_" + s, "hand_" + s, side + "HandIK"),
                (side + "Leg", "thigh_" + s, "foot_" + s, side + "FootIK"), (side + "Toe", "ball_" + s, "ball_" + s, "")]
        for finger in ("Thumb", "Index", "Middle", "Ring", "Pinky"):
            rows.append((side + finger, "{}Hand{}1".format(h, finger), "{}Hand{}3".format(h, finger), "") if hero else
                        (side + finger, "{}_01_{}".format(finger.lower(), s), "{}_03_{}".format(finger.lower(), s), ""))
    return rows


def make_rig(name, mesh):
    hero = name == WHO
    rig = fresh("IK_" + name, unreal.IKRigDefinitionFactory, unreal.IKRigDefinition)
    control = unreal.IKRigController.get_controller(rig)
    control.set_skeletal_mesh(mesh)
    control.set_retarget_root(SIMPLES[WHO][0] if hero and WHO in SIMPLES else "mixamorig_Hips" if hero else "pelvis")
    made, known = [], bones(mesh)
    for chain, start, end, goal in chain_table(hero):
        if start not in known:                 # doigt absent du pack (Steel) : le héros garde le sien au repos
            continue
        while end not in known and end[-2:] > "01" or end not in known and end.rsplit("_", 1)[-1] in "lr":      # cou d'un seul os, doigt de deux
            stem = end.rsplit("_", 1) if end[-1] in "lr" else [end, ""]
            end = "{}{:02d}{}".format(stem[0][:-2], int(stem[0][-2:]) - 1, "_" + stem[1] if stem[1] else "")
        if goal:
            control.add_new_goal(goal, end)
        got = str(control.add_retarget_chain(chain, start, end, goal or "None"))
        made.append([got, str(control.get_retarget_chain_start_bone(got)), str(control.get_retarget_chain_end_bone(got)), str(control.get_retarget_chain_goal(got))])
        if made[-1][:3] != [chain, start, end]:
            raise RuntimeError("chaîne {} refusée : {}".format(chain, made[-1]))
    types = [str(t) for t in control.get_solver_types()]
    if hero:   # jambes seules : les bras gardent les angles du pack (la lame en dépend)
        limb = next(t for t in types if "Limb" in t)
        for side, start in [(c[:-3], first) for c, first, _, goal in chain_table(True) if c.endswith("Leg") and goal]:
            index = control.add_solver(limb)
            control.set_start_bone(start, index)
            control.connect_goal_to_solver(side + "FootIK", index)
    LIB.save_loaded_asset(rig)
    return rig, {"racine": str(control.get_retarget_root()), "chaines": made, "types_solveurs": types,
                 "solveurs": [str(control.get_solver_name(i)) for i in range(control.get_num_solvers())]}


def rigs():
    report = {}
    hero = unreal.load_asset(HERO + "/" + MESH)
    hero_rig, report[WHO] = make_rig(WHO, hero)
    for name, pack in PACKS.items():
        mesh = unreal.load_asset("{}/{}".format(pack["root"], pack["mesh"]))
        # Réglage du pack : fait une fois, puis repris tel quel par les autres héros
        ready = OTHER and "IK_" + name not in OURS and LIB.does_asset_exist("{}/IK_{}".format(RIGS, name))
        rig, report[name] = (unreal.load_asset("{}/IK_{}".format(RIGS, name)), {}) if ready else make_rig(name, mesh)
        asset = fresh("RTG_" + name + SUFFIX, unreal.IKRetargetFactory, unreal.IKRetargeter)
        control = unreal.IKRetargeterController.get_controller(asset)
        control.set_ik_rig(SOURCE, rig)
        control.set_ik_rig(TARGET, hero_rig)
        control.set_preview_mesh(SOURCE, mesh)
        control.set_preview_mesh(TARGET, hero)
        control.remove_all_ops()
        control.add_default_ops()
        control.add_retarget_op("/Script/IKRig.IKRetargetIKChainsOp")      # pieds posés où le pack les pose
        for i in range(control.get_num_retarget_ops()):    # le bassin du Fantassin est sa racine : cette opération le collerait au sol
            if str(control.get_op_name(i)) == "Root Motion":
                control.set_retarget_op_enabled(i, False)
        control.assign_ik_rig_to_all_ops(SOURCE, rig)
        control.assign_ik_rig_to_all_ops(TARGET, hero_rig)
        control.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
        report[name]["paires"] = {str(k): str(v) for k, v in control.get_chain_map().items()}
        report[name]["ops"] = [[str(control.get_op_name(i)), control.get_retarget_op_enabled(i)] for i in range(control.get_num_retarget_ops())]
        report[name]["types_ops"] = [str(t.get_editor_property("type_name")) if hasattr(t, "type_name") else str(t) for t in control.get_retarget_op_types()]
        write("rigs.json", report)
        control.auto_align_all_bones(TARGET, unreal.RetargetAutoAlignMethod.CHAIN_TO_CHAIN)
        LIB.save_loaded_asset(asset)
    write("rigs.json", report)


GESTES = {
    "riktor": """Idle Idle_Combat Jog_Fwd Ability_Hook_Start Ability_Hook_Cast Ability_Hook_Pull Ability_Hook_Targeting Ability_Lockdown Ability_ShockingPunch Ability_ShockingPunch_v3
        Ability_Ultimate Ability_Ultimate_Targeting_Pose PrimaryAttack_A_Slow PrimaryAttack_A_Slow_Recovery PrimaryAttack_B_Slow PrimaryAttack_B_Slow_Recovery PrimaryAttack_C_Slow PrimaryAttack_Air
        Bound Cast Death_Fwd Emote_Taunt_BellyLaugh_T1 HitReact_Front HitReact_Left KnockBack Jump_Start Jump_Apex Jump_Land_Additive Jump_Recovery LevelStart Sprint_Fwd Stun_Start Stun_Loop
        TravelMode_Start""".split(),
    "sevarog": """Idle Jog_Fwd Walk_Fwd Swing1_Slow Swing1_Return2Idle Swing2_Slow Swing2_Return2Idle Swing3_Slow Swing3_Return2Idle Swing1_Medium Swing2_Medium Swing3_Medium Swing_In_Air Ultimate_Swing_120fps
        Ultimate_Targeting Ultimate_Targeting_Loop Subjugation Soul_Siphon Soul_Siphon_Targeting Soul_Siphon_Targeting_Loop Bound Cast Death_front Hitreact_Front Hitreact_Left Knock_back LevelStart
        Stun_Start Stun_Loop Jump_Land Speedburst Stage_4 Victory_Emote""".split(),
    "countess": """Primary_Attack_A_Normal Primary_Attack_B_Normal Primary_Attack_Normal Primary_Attack_A_Slow Primary_Attack_B_Slow Primary_Attack_Slow
        Ability_E Ability_Q Ability_RMB Ability_R_target_transition Ability_Ultimate Attack_Melee_Air Cast Death Hitreact_Fwd Knock_Bwd LevelStart Jump_Start Jump_Land TravelMode_Start""".split(),
    "dramatic": ["SK_DramaticDeath_06", "SK_DramaticDeath_10"],
    "greystone": """Idle Jog_Fwd Jog_Fwd_Start Jog_Fwd_Stop TravelMode_Fwd TravelMode_Fwd_Start TravelMode_Fwd_Stop
        Attack_A_Fast Attack_A_Med Attack_A_Slow Attack_A_Slow_Recovery Attack_B_Fast Attack_B_Med Attack_B_Slow Attack_B_Slow_Recovery
        Attack_C_Fast Attack_C_Med Attack_C_Slow Attack_C_Slow_Recovery Attack_D_Fast Attack_D_Med Attack_D_Slow Attack_D_Slow_Recovery
        Attack_PrimaryA Attack_PrimaryB Attack_PrimaryC Attack_RMB RMB_Targeting Ability_E Ability_Q Ability_R Ability_Ultimate
        Ultimate_Entry Ultimate_Part1 Ultimate_Part2 Jump_Start Jump_Apex Jump_Fall Jump_Land Jump_Recovery Jump_Melee Bound Cast
        HitReact_Front HitReact_Back HitReact_Left HitReact_Right Death Stun_Start Stun_Idle Deflect_InPlace Emote_Master_SwordPlay_T3
        LevelStart""".split(),
    "kwang": """Idle Idle_TravelMode Ability_Q_Targeting Jump_Start Jump_Apex Jump_Land Sprint_Fwd Sprint_Fwd_Start Sprint_Fwd_Stop PrimaryAttack_A_Slow PrimaryAttack_A_Slow_Recovery PrimaryAttack_B_Slow
        PrimaryAttack_B_Slow_Recovery PrimaryAttack_C_Slow PrimaryAttack_C_Slow_Recovery PrimaryAttack_D_Slow PrimaryAttack_Air
        Ability_RMB Ability_R_Intro Ability_R Ability_Q_Throw Ability_Q_Catch Bound Knockback_Bwd Knockback_Fwd Hitreact_Fwd
        Hitreact_Bwd Hitreact_Left Hitreact_Right Death_Bwd LevelStart""".split(),
    "gideon": """Idle Idle_Relaxed TravelMode_Hover_Idle TravelMode_Hover_Fwd TravelMode_Sprint Travel_Mode_Start Travel_Mode_Fwd_Pivot180 Travel_Mode_Jump_Start
        Travel_Mode_Jump_Apex Travel_Mode_Jump_Fall_Loop Travel_Mode_Jump_Land Travel_Mode_Jump_Recover Travel_Mode_Land Jump_In_Place_Start Jump_In_Place_Apex Jump_In_Place_Recover
        Primary_Attack_A_Medium Primary_Attack_B_Medium Primary_Attack_C_Medium Burden Burden_Start Burden_Loop Burden_Fast Cast RMB_Intro RMB_Cast CosmicRift
        CosmicRift_Start CosmicRift_Execute Cosmic_Rift Cosmic_Rift_Intro Cosmic_Rift_Targeting Torn_Space Torn_Space_intro Torn_Space_v2 Torn_Space_Outro PortalBlast
        PortalBlast_Start PortalBlast_Loop portal_blast_fast BlackHole_Loop Blackhole_Start Bound HitReact_Front HitReact_Back HitReact_Left HitReact_Right Knock_Fwd Stun_Start
        Death_Back Death_Fwd LevelStart Emote_Master_Levitate_T3 Emote_Taunt_PraiseMe_T1 Recall UnderTow_Recall""".split(),
    "steel": """Steel_Idle Steel_Idle_Combat Steel_Jog_Fwd Steel_Jog_Fwd_Combat Steel_Run_Fwd Steel_Run_Fwd_Combat Steel_Sprint_Fwd Steel_Sprint_TravelMode Steel_Walk_Fwd_Combat
        Steel_Attack_Melee_A Steel_Attack_Melee_A_Fast Steel_Attack_Melee_A_Slow Steel_Attack_Melee_A_Normal_V1 Steel_Attack_Melee_A_Normal_V1_Recovery
        Steel_Attack_Melee_B Steel_Attack_Melee_B_Fast Steel_Attack_Melee_B_Slow Steel_Attack_Melee_B_Normal_V1 Steel_Attack_Melee_B_Normal_V1_Recovery
        Steel_Attack_Melee_C Steel_Attack_Melee_C_Fast Steel_Attack_Melee_C_Slow Steel_Attack_Melee_C_Normal_V1 Steel_Attack_Melee_C_Normal_V1_Recovery
        Steel_Attack_Melee_D_V1 Steel_Attack_Melee_D_Fast_V1 Steel_Attack_Melee_D_V1_Recovery Steel_Attack_Melee_Charge_A Steel_Attack_Melee_Charge_C Steel_Attack_GuardBreak_A
        Steel_Attack_Air_Light Steel_Attack_Air_Light_Slow Steel_Ability_Bash Steel_Ability_GroundSmah_Start Steel_Ability_GroundSmash_Loop Steel_Ability_GroundSmash_End
        Steel_Ability_CowCatcher_Start Steel_Ability_CowCatcher_Charge Steel_Ability_CowCatcher_End Steel_Ability_ShieldDive Steel_Ability_ShieldDive_Recover Steel_Ability_Block_Idle
        Steel_Ability_Shield_Throw Steel_Ability_Shield_Walk_Fwd Steel_Ability_Shield_Idle Steel_Ability_Ultimate_Intro Steel_Jump_Start Steel_Jump_Mid Steel_Jump_Fall Steel_Jump_Fall_Extended Steel_Jump_InPlace_Loop
        Steel_Jump_End Steel_HitReact_Front Steel_HitReact_Back Steel_HitReact_Cringe Steel_HitReact_Cringe_B Steel_HitReact_Left Steel_HitReact_Right Steel_KnockBack Steel_KnockBack_Bwd Steel_Knockdown_Enter Steel_Knockdown_Counter
        Steel_Death_A Steel_Death_B Bound Cast LevelStart Emote_Master_ShieldBang_T3""".split(),
}
ESSAIS = "/Game/BestSlayer/AnimationsParagon/essais" + SUFFIX
GARDE = "posture__idle_moulinet"      # geste du Fantassin dont on garde le poing droit fermé sur la fusée


def wanted(pack):
    only = [g for g in os.environ.get("BS_GESTES", "").split(",") if g]
    return [g for g in GESTES[pack] if not only or g in only]


def row(t):
    p, q = t.translation, t.rotation
    return [round(v, 3) for v in (p.x, p.y, p.z)] + [round(v, 6) for v in (q.x, q.y, q.z, q.w)]


def dump(sequence, mesh, names, space=None):
    """Poses image par image (repère du composant), os demandés."""
    options = unreal.AnimPoseEvaluationOptions()
    options.set_editor_property("optional_skeletal_mesh", mesh)
    keys = unreal.AnimationLibrary.get_num_keys(sequence)
    library, space = unreal.AnimPoseExtensions, space or unreal.AnimPoseSpaces.WORLD
    tracks = {n: [] for n in names}
    for frame in range(keys):
        pose = library.get_anim_pose_at_frame(sequence, frame, options)
        for n in names:
            tracks[n].append(row(library.get_bone_pose(pose, n, space)))
    return {"duree_s": round(sequence.get_play_length(), 4), "images": keys, "os": tracks}


SOURCE_BONES = ["root", "pelvis", "spine_01", "spine_03", "head", "neck_01"] + [b + s for s in ("_l", "_r") for b in (
    "upperarm", "lowerarm", "hand", "index_01", "middle_01", "pinky_01", "thigh", "calf", "foot", "ball")]


def recibler():
    """Reciblage par lot, puis relevé des poses (pack et Fantassin) dans Saved/reciblage/poses/<pack>__<geste>.json."""
    hero = unreal.load_asset(HERO + "/" + MESH)
    hero_bones = [str(n) for n in unreal.AnimPoseExtensions.get_bone_names(unreal.AnimPoseExtensions.get_reference_pose(hero.get_editor_property("skeleton")))]
    os.makedirs(os.path.join(OUT, "poses"), exist_ok=True)
    if not OTHER:
        grip = unreal.load_asset("{}/Animations/{}".format(HERO, GARDE))
        write("garde.json", dump(grip, hero, [b for b in hero_bones if "RightHand" in b], unreal.AnimPoseSpaces.LOCAL))
    for pack, info in PACKS.items():
        names = wanted(pack)
        if not names:
            continue
        mesh = unreal.load_asset("{}/{}".format(info["root"], info["mesh"]))
        inputs = unreal.IKRetargetBatchOperationInputs()
        inputs.set_editor_property("assets_to_retarget", [LIB.find_asset_data("{}/Animations/{}".format(info["root"], n)) for n in names])
        inputs.set_editor_property("source_mesh", mesh)
        inputs.set_editor_property("target_mesh", hero)
        inputs.set_editor_property("ik_retarget_asset", unreal.load_asset("{}/RTG_{}".format(RIGS, pack + SUFFIX)))
        inputs.set_editor_property("target_path", "{}/{}".format(ESSAIS, pack))
        inputs.set_editor_property("include_referenced_assets", False)
        inputs.set_editor_property("overwrite_existing_files", True)
        for result in unreal.IKRetargetBatchOperation.run_batch_retarget_with_results(inputs):
            if result.get_editor_property("reason"):
                unreal.log_warning("BS {} : {}".format(result.get_editor_property("source_asset").asset_name, result.get_editor_property("reason")))
        LIB.save_directory("{}/{}".format(ESSAIS, pack), only_if_is_dirty=False, recursive=True)
        weapon = {"greystone": ["sword_bottom", "sword_top"], "kwang": ["weapon_r"]}.get(pack, [])
        for n in names:
            source, target = unreal.load_asset("{}/Animations/{}".format(info["root"], n)), unreal.load_asset("{}/{}/{}".format(ESSAIS, pack, n))
            if not target:
                unreal.log_error("BS geste absent : {} {}".format(pack, n))
                continue
            write("poses/{}__{}.json".format(pack, n), {"pack": pack, "geste": n, "source": dump(source, mesh, SOURCE_BONES + weapon),
                                                        "cible": dump(target, hero, hero_bones)})


def appliquer():
    """Écrit dans les gestes d'essai les os corrigés hors d'Unreal (Saved/reciblage/corrige/*.json)."""
    folder = os.path.join(OUT, "corrige")
    only = [g for g in os.environ.get("BS_GESTES", "").split(",") if g]
    hero = unreal.load_asset(HERO + "/" + MESH)
    os.makedirs(os.path.join(OUT, "relu"), exist_ok=True)
    for name in sorted(os.listdir(folder)):
        if only and name[:-5].split("__")[1] not in only:
            continue
        with open(os.path.join(folder, name), encoding="utf-8") as handle:
            data = json.load(handle)
        sequence = unreal.load_asset("{}/{}/{}".format(ESSAIS, data["pack"], data["geste"]))
        control = sequence.get_editor_property("controller")
        control.open_bracket("Best Slayer : main et lame", False)
        for bone, keys in data["os_locaux"].items():
            done = control.set_bone_track_keys(bone, [unreal.Vector(*k[:3]) for k in keys], [unreal.Quat(*k[3:]) for k in keys], [unreal.Vector(1, 1, 1)] * len(keys), False)
            if not done:
                unreal.log_error("BS piste refusée : {} {}".format(name, bone))
        control.close_bracket(False)
        LIB.save_loaded_asset(sequence)
        write("relu/" + name, dump(sequence, hero, ["mixamorig_" + b for b in ("RightHand", "RightHandMiddle2", "RightForeArm", "LeftFoot", "RightFoot", "LeftToeBase", "Head")]))


CUITS = "/Game/BestSlayer/AnimationsParagon/" + WHO


def cuire():
    """Crée (ou réécrit) les gestes du jeu à partir de Saved/reciblage/cuit/*.json (controler_packs.py > cuire)."""
    folder = os.path.join(OUT, "cuit")
    hero = unreal.load_asset(HERO + "/" + MESH)
    os.makedirs(os.path.join(OUT, "relu_cuit"), exist_ok=True)
    for entry in sorted(os.listdir(folder)):
        with open(os.path.join(folder, entry), encoding="utf-8") as handle:
            data = json.load(handle)
        name, info, tracks = entry[:-5], data["info"], data["os_locaux"]
        path = CUITS + "/" + name
        # Toujours un clip vierge : un double d'un clip importé garde sa fiche FBX (module UnrealEd), et le jeu plante en la chargeant
        # hors de l'éditeur. La cadence de compression ne se règle pas en Python sur le clip : il naît avec celle des réglages.
        # À 30 images/s, la frappe perdrait une image sur deux, et un nombre impair d'images fait planter la compression.
        rate = unreal.FrameRate(info["images_par_s"], 1)
        unreal.get_default_object(unreal.AnimationSettings).set_editor_property("default_frame_rate", rate)
        if LIB.does_asset_exist(path):
            LIB.delete_asset(path)
        factory = unreal.AnimSequenceFactory()
        factory.set_editor_property("target_skeleton", hero.get_editor_property("skeleton"))
        factory.set_editor_property("preview_skeletal_mesh", hero)
        sequence = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, CUITS, unreal.AnimSequence, factory)
        control = sequence.get_editor_property("controller")
        count = len(next(iter(tracks.values())))
        control.open_bracket("Best Slayer : geste du jeu", False)
        control.set_frame_rate(rate, False)
        control.set_number_of_frames(unreal.FrameNumber(count - 1), False)
        for bone, keys in tracks.items():
            control.add_bone_curve(bone, False)
            sizes = data.get("tailles", {}).get(bone) or [1.0] * len(keys)
            if not control.set_bone_track_keys(bone, [unreal.Vector(*k[:3]) for k in keys], [unreal.Quat(*k[3:]) for k in keys], [unreal.Vector(s, s, s) for s in sizes], False):
                unreal.log_error("BS piste refusée : {} {}".format(name, bone))
        control.close_bracket(False)
        LIB.save_loaded_asset(sequence)
        write("relu_cuit/" + entry, dump(sequence, hero, [b for b in tracks if not b.startswith("mixamorig_") or b[10:] in ("Hips", "RightHand", "LeftHand", "RightHandMiddle2", "LeftFoot", "RightFoot", "Head")]))
        unreal.log("BS geste {} : {} images, {:.3f} s".format(name, count, sequence.get_play_length()))


STEPS = {"cuire": cuire, "import": importer, "releve": releve, "rigs": rigs, "recibler": recibler, "appliquer": appliquer}
for step in os.environ.get("BS_ETAPE", "import,releve,rigs,recibler").split(","):
    unreal.log("BS étape {}".format(step))
    STEPS[step.strip()]()
    unreal.log("BS étape {} finie".format(step))
