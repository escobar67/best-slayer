"""Le matériau maître sans Unreal : un faux module `unreal` note les nœuds que crée setup_materials.py, puis le graphe est
réécrit en un seul pixel shader, que Slang (pip install slangpy) compile et mesure.

Ce que cela prouve : tout est branché, le HLSL compile, le nombre d'instructions et de lectures. Ce que seul l'éditeur prouve : les
noms de l'API d'Unreal et le coût exact du maître (relevé par setup_materials.py dans materiaux-modeles.json > masters > cout).
"""
import ctypes
import glob
import os
import re
import struct
import sys
import types

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.dirname(HERE)
WIDTH = {"CMOT_FLOAT1": 1, "CMOT_FLOAT2": 2, "CMOT_FLOAT3": 3, "CMOT_FLOAT4": 4}


class Obj:
    def __init__(self, cls="Obj", name=""):
        self.cls, self.name, self.props, self.links, self.pins = cls, name, {}, {}, {}

    def set_editor_property(self, key, value):
        self.props[key] = value

    def get_path_name(self):
        return self.name


class Names(types.ModuleType):
    def __getattr__(self, key):
        return Names(key)

    def __call__(self, *_a, **_k):
        return Obj(self.__name__)


def masters(then=None):
    """{nom du maître: Obj avec .nodes et .pins (propriété → nœud)} tel que setup_materials.py les construit.
    then(espace de noms du script, faux moteur) : suite à jouer avant de rendre le faux moteur."""
    made, assets = {}, {}
    u = Names("unreal")

    def create_asset(name, root, _cls, _factory):
        mat = Obj("Material", root + "/" + name)
        mat.nodes = []
        assets[mat.name] = made[name] = mat
        return mat

    def create_expression(mat, cls, _x, _y):
        e = Obj(cls.__name__.replace("MaterialExpression", ""))
        mat.nodes.append(e)
        return e

    def connect(src, out, dst, pin):
        dst.links[pin or "A"] = (src, out)
        return True

    def connect_property(src, out, prop):
        owner = next(m for m in made.values() if any(n is src for n in m.nodes))
        owner.pins[prop.__name__] = (src, out)
        return True

    def clear(mat):
        mat.nodes, mat.pins = [], {}
    class Texture2D(Obj):
        pass

    def import_tasks(tasks):
        for t in tasks:
            path = "{}/{}".format(t.props["destination_path"], t.props["destination_name"])
            assets[path] = Texture2D("Texture2D", path)
    u.Texture2D, u.AssetImportTask = Texture2D, lambda: Obj("AssetImportTask")
    u.AssetToolsHelpers = types.SimpleNamespace(get_asset_tools=lambda: types.SimpleNamespace(create_asset=create_asset, import_asset_tasks=import_tasks))
    u.MaterialEditingLibrary = types.SimpleNamespace(
        create_material_expression=create_expression, connect_material_expressions=connect, connect_material_property=connect_property,
        recompile_material=lambda m: None, get_statistics=lambda m: u.cost(m), set_material_usage=lambda *a: None, delete_all_material_expressions=clear)
    u.EditorAssetLibrary = types.SimpleNamespace(does_asset_exist=lambda p: p in assets, save_loaded_asset=lambda *a, **k: True,
                                                 duplicate_asset=lambda a, b: assets.setdefault(b, Obj("Texture2D", b)),
                                                 get_metadata_tag=lambda o, k: o.props.get("tag " + k, ""),
                                                 set_metadata_tag=lambda o, k, v: o.props.__setitem__("tag " + k, v))
    u.load_asset = lambda path: assets.get(path) or Obj("Texture2D", path)
    u.LinearColor = lambda *a: a
    path = os.path.join(TOOLS, "setup_materials.py")
    with open(path, encoding="utf-8") as f:
        source = f.read().rsplit("\nmain()", 1)[0]
    u.Material = Obj
    kept = sys.modules.get("unreal")
    sys.modules["unreal"] = u
    if TOOLS not in sys.path:
        sys.path.insert(0, TOOLS)
    space = {"__file__": path, "__name__": "setup_materials"}
    try:
        exec(compile(source, path, "exec"), space)
        space["build_master"](space["MASTER"], False)
        space["build_master"](space["MASTER_TWO_SIDED"], True)
        space["build_master"](space["MASTER_BUILD"], True, True)
        space["build_master"](space["MASTER_DISSOLVE"], True, dissolve=True)
        space["build_master"](space["MASTER_PLAIN"], False, plain=True)
        space["build_master"](space["MASTER_PLAIN_TWO_SIDED"], True, plain=True)
        space["build_master"]("sans_matiere", False, near=False)
        if then:
            then(space, u)
    finally:
        if kept:
            sys.modules["unreal"] = kept
        else:
            del sys.modules["unreal"]
    return made


def shader(mat, qualite="Default", loin=False):
    """Pixel shader HLSL équivalent au graphe, au niveau de qualité voulu (Default, Medium, Low). Noise d'Unreal est remplacé par une valeur :
    son coût n'est pas compté. loin : chaque sortie anticipée est prise, comme sur un corps éloigné sans pièces posées."""
    lines, functions, uniforms, textures, known = [], [], [], [], {}
    inputs = {"PreSkinnedPosition": "i.q", "PreSkinnedNormal": "i.nq", "WorldPosition": "i.p", "VertexNormalWS": "i.n"}

    def cast(ref, width):
        name, w = ref
        if w == width:
            return name
        if w == 1:
            return "{}({})".format("float" + str(width), ", ".join([name] * width))
        return name + "." + "xyzw"[:width]

    def value(link):
        node, out = link
        if id(node) not in known:
            known[id(node)] = emit(node)
        name, w = known[id(node)]
        if out in ("R", "G", "B", "A") and w == 4:
            return name + "." + {"R": "x", "G": "y", "B": "z", "A": "w"}[out], 1
        if node.cls in ("TextureSampleParameter2D", "VectorParameter") and out in ("", "RGB"):
            return name + ".xyz", 3
        return name, w

    def emit(node):
        p, cls = node.props, node.cls
        if cls == "QualitySwitch":
            return value(node.links.get(qualite) or node.links["Default"])
        get = {k: value(v) for k, v in node.links.items()}
        if cls == "ScalarParameter":
            uniforms.append("float u_{};".format(p["parameter_name"]))
            return "u_" + p["parameter_name"], 1
        if cls == "VectorParameter":
            uniforms.append("float4 u_{};".format(p["parameter_name"]))
            return "u_" + p["parameter_name"], 4
        if cls == "Constant":
            return "{:.4f}".format(p["r"]), 1
        if cls == "TextureObjectParameter":
            textures.append(p["parameter_name"])
            return "t_" + p["parameter_name"], 0
        if cls == "TextureCoordinate":
            return "i.uv", 2
        if cls in inputs:
            return inputs[cls], 3
        if cls == "VertexInterpolator":
            return get["A"]
        if cls == "TextureSampleParameter2D":
            textures.append(p["parameter_name"])
            text, w = "t_{0}.Sample(s_{0}, i.uv)".format(p["parameter_name"]), 4
            if p["parameter_name"] == "Normal":
                text = "deballer({})".format(text)
        elif cls == "ComponentMask":
            part = "".join(c for c, k in zip("xyzw", "rgba") if p.get(k))
            text, w = get["A"][0] + "." + part[:get["A"][1]], len(part)
        elif cls in ("Multiply", "Add", "Max", "LinearInterpolate"):
            a, b = get.get("A", ("1.0", 1)), get.get("B", (str(p.get("const_b", 1.0)), 1))
            w = max(a[1], b[1])
            text = {"Multiply": "{} * {}", "Add": "{} + {}", "Max": "max({}, {})"}.get(cls, "lerp({}, {}, " + (get["Alpha"][0] if cls[0] == "L" else "") + ")").format(cast(a, w), cast(b, w))
        elif cls == "Custom":
            w, args, params = WIDTH[p["output_type"].__name__], [], []
            code = re.sub(r"\[branch\] if \((.*return .*)$", r"if (true || \1", p["code"], flags=re.M) if loin else p["code"]
            for pin in p["inputs"]:
                key = pin.props["input_name"]
                name, wide = get[key]
                if wide == 0:
                    params += ["Texture2D {0}, SamplerState {0}Sampler".format(key)]
                    args += [name, "s_" + name[2:]]
                else:
                    params.append("float{} {}".format("" if wide == 1 else wide, key))
                    args.append(name)
            functions.append("float{} F{}({})\n{{\n{}\n}}\n".format("" if w == 1 else w, len(functions), ", ".join(params), code))
            text = "F{}({})".format(len(functions) - 1, ", ".join(args))
        elif cls in ("DDX", "DDY"):
            (name, w), text = get["A"], ""
            text = "{}({})".format(cls.lower(), name)
        elif cls == "Transform":
            text, w = "float3(dot({0}, i.t), dot({0}, i.b), dot({0}, i.n))".format(get["A"][0]), 3
        elif cls == "TransformPosition":
            text, w = get["A"][0] + " - i.cam", 3
        elif cls == "OneMinus":
            text, w = "1.0 - " + get["A"][0], get["A"][1]
        elif cls == "Clamp":
            text, w = "saturate({})".format(get["A"][0]), get["A"][1]
        elif cls == "Fresnel":
            text, w = "pow(max(1.0 - saturate(dot(i.n, i.v)), 0.0001), {})".format(get["ExponentIn"][0] if "ExponentIn" in get else node.props["exponent"]), 1
        elif cls == "Noise":
            text, w = "i.bruit", 1
        elif cls == "TwoSidedSign":
            text, w = "i.cote", 1
        else:
            raise RuntimeError("nœud inconnu du contrôle : " + cls)
        var = "v{}".format(len(lines))
        lines.append("\tfloat{} {} = {};".format("" if w == 1 else w, var, text))
        return var, w
    total = []
    for prop, link in mat.pins.items():
        name, w = value(link)
        total.append(cast((name, w), 3) if w != 1 else "float3({0}, 0.0, 0.0)".format(name))
    uniforms = sorted(set(uniforms))
    outs = "".join("\tr.o{} = float4({}, 1.0);\n".format(i, t) for i, t in enumerate(total))
    return ("cbuffer Reglages {{\n{}\n}};\n{}\nfloat4 deballer(float4 t) {{ float2 n = t.xy * 2.0 - 1.0; return float4(n, sqrt(saturate(1.0 - dot(n, n))), 1.0); }}\n"
            "static struct {{ float4 SvPosition; }} Parameters;\nstatic struct {{ float StateFrameIndexMod8; float3 ViewForward, ViewUp, ViewRight; }} View;\n"
            "struct Entree {{ float3 q : A0; float3 nq : A1; float3 p : A2; float3 n : A3; float3 t : A4; float3 b : A5; float3 v : A6; float2 uv : A7; float bruit : A8; float cote : A9; float3 cam : A10; }};\n"
            "struct Sortie {{ {} }};\n{}\n[shader(\"pixel\")]\nSortie main(Entree i)\n{{\n{}\n\tSortie r;\n{}\treturn r;\n}}\n").format(
        "\n".join(uniforms), "\n".join("Texture2D t_{0}; SamplerState s_{0};".format(t) for t in dict.fromkeys(textures)),
        " ".join("float4 o{0} : SV_Target{0};".format(i) for i in range(len(total))), "\n".join(functions), "\n".join(lines), outs)


def compiler():
    """Bibliothèque de Slang fournie par slangpy, ou None."""
    try:
        import slangpy
    except ImportError:
        return None
    found = glob.glob(os.path.join(os.path.dirname(slangpy.__file__), "*slang-compiler.*")) + glob.glob(os.path.join(os.path.dirname(slangpy.__file__), "slang*.dll"))
    return ctypes.CDLL(found[0]) if found else None


def measure(lib, source):
    """Compile en SPIR-V : (instructions de calcul, lectures de texture écrites) ; lève RuntimeError avec le message du compilateur."""
    p = ctypes.c_void_p
    for name, back, take in (("spCreateSession", p, [ctypes.c_char_p]), ("spCreateCompileRequest", p, [p]), ("spGetDiagnosticOutput", ctypes.c_char_p, [p]),
                             ("spGetEntryPointCode", p, [p, ctypes.c_int, ctypes.POINTER(ctypes.c_size_t)]), ("spCompile", ctypes.c_int, [p]),
                             ("spSetCodeGenTarget", None, [p, ctypes.c_int]), ("spAddTranslationUnit", ctypes.c_int, [p, ctypes.c_int, ctypes.c_char_p]),
                             ("spAddTranslationUnitSourceString", None, [p, ctypes.c_int, ctypes.c_char_p, ctypes.c_char_p]),
                             ("spAddEntryPoint", ctypes.c_int, [p, ctypes.c_int, ctypes.c_char_p, ctypes.c_int]), ("spSetOptimizationLevel", None, [p, ctypes.c_int])):
        f = getattr(lib, name)
        f.restype, f.argtypes = back, take
    hlsl, spirv, fragment = 2, 6, 5
    if not hasattr(lib, "session"):
        lib.session = lib.spCreateSession(None)
    r = lib.spCreateCompileRequest(lib.session)
    lib.spSetCodeGenTarget(r, spirv)
    lib.spSetOptimizationLevel(r, 2)
    unit = lib.spAddTranslationUnit(r, hlsl, b"m")
    lib.spAddTranslationUnitSourceString(r, unit, b"m.hlsl", source.encode())
    lib.spAddEntryPoint(r, unit, b"main", fragment)
    if lib.spCompile(r) != 0:
        raise RuntimeError(lib.spGetDiagnosticOutput(r).decode("utf-8", "replace")[:900])
    size = ctypes.c_size_t()
    code = ctypes.string_at(lib.spGetEntryPointCode(r, 0, ctypes.byref(size)), size.value)
    words = struct.unpack("<{}I".format(len(code) // 4), code)
    at, math, reads = 5, 0, 0
    while at < len(words):
        op, length = words[at] & 0xFFFF, words[at] >> 16
        if 87 <= op <= 97:
            reads += 1
        # Calculs seulement : conversions, arithmétique, comparaisons, fonctions étendues, dérivées, sauts conditionnels
        if op == 12 or 109 <= op <= 215 or op in (245, 250):
            math += 1
        at += max(length, 1)
    return math, reads
