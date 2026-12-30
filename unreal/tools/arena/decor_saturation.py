"""Saturation du décor (équivalent de assets/shaders/decor_saturation.gdshaderinc), commune aux arènes.

Le décor perd ses couleurs au fil de la partie, pour que les coups et les annonces ressortent (arena_grade.json >
decor_desaturation). Une seule valeur, DecorSaturation, dans la collection MPC_BS_Decor : le jeu la fait baisser
(BSArenaFade.cpp), les matières du décor la lisent ici. Héros, ennemis, effets et interface n'y touchent pas.
1 = couleur d'origine : tant que le jeu ne la règle pas, l'image est la même qu'avant.
"""
import unreal

FOLDER = "/Game/BestSlayer/Materials"
NAME = "MPC_BS_Decor"
PARAMETER = "DecorSaturation"
CODE = "return lerp(dot(C, float3(0.2126, 0.7152, 0.0722)).xxx, C, Sat);"


def collection():
    """La collection, créée au premier passage puis gardée : la refaire changerait l'identifiant lu par les matières."""
    path = "{}/{}".format(FOLDER, NAME)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        found = unreal.load_asset(path)
    else:
        found = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            NAME, FOLDER, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    known = list(found.get_editor_property("scalar_parameters"))
    if not any(str(p.get_editor_property("parameter_name")) == PARAMETER for p in known):
        entry = unreal.CollectionScalarParameter()
        entry.set_editor_property("parameter_name", PARAMETER)
        entry.set_editor_property("default_value", 1.0)
        found.set_editor_property("scalar_parameters", known + [entry])
        unreal.EditorAssetLibrary.save_loaded_asset(found)
    return found


def fade(mat, color, report):
    """La couleur de base `color` (nœud à sortie float3) suivie de la saturation du décor ; `color` tel quel en cas d'échec."""
    mel = unreal.MaterialEditingLibrary
    try:
        read = mel.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, -150, -520)
        read.set_editor_property("collection", collection())
        read.set_editor_property("parameter_name", PARAMETER)
        node = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -50, -400)
        node.set_editor_property("description", "Saturation du décor")
        node.set_editor_property("code", CODE)
        node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        pins = []
        for name in ("C", "Sat"):
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        node.set_editor_property("inputs", pins)
        if mel.connect_material_expressions(color, "", node, "C") and mel.connect_material_expressions(read, "", node, "Sat"):
            return node
        report["errors"].append("{} : saturation du décor non branchée".format(mat.get_name()))
    except Exception as error:  # noqa: BLE001 — le décor garde alors sa couleur
        report["errors"].append("{} : saturation du décor impossible ({})".format(mat.get_name(), error))
    return color
