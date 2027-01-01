"""Exécute sur le processeur les nœuds HLSL écrits par check_fonderie.py, pour les voir sans Unreal :

  python3 check_fonderie.py /tmp/hlsl && python3 hlsl_view.py /tmp/hlsl <dossier> [sol]     # sol : les deux vues de la caméra seulement

Images : ciel (équirectangulaire), sol vu de dessus (48 × 48 m), sol vu par la caméra de jeu avec et sans parallaxe, pan de mur (8 × 8 m), flamme, vapeur, gueule du four.
"""
import math
import os
import sys

import numpy as np
import slangpy as spy
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import fonderie_look as look   # noqa: E402

REPO = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
SRC, OUT = sys.argv[1], sys.argv[2]
with open(os.path.join(SRC, "M_vue.frag.hlsl"), "w", encoding="utf-8") as vue:   # direction de la caméra, pixel par pixel
    vue.write("float3 Custom(float3 V)\n{\nreturn V;\n}\nfloat4 main(float4 v0 : TEXCOORD0) : SV_Target { return float4(Custom(v0.xyz), 1.0); }\n")
dev = spy.create_device(type=spy.DeviceType.cpu)


def load(path, srgb):
    a = np.asarray(Image.open(path).convert("RGB").resize((1024, 1024)), np.float32) / 255.0
    if srgb:
        a = np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)
    a = np.concatenate((a, np.ones_like(a[..., :1])), -1).astype(np.float32)
    return a


NOISE = load(os.path.join(REPO, "unreal", "BestSlayer", "SourceAssets", "Fonderie", "bruit_fonderie.png"), False)
USURE = {name: load(os.path.join(REPO, "unreal", "BestSlayer", "SourceAssets", "Usure", png + ".png"), False)
         for name, png in (("UsureRelief", "relief"), ("UsureTaches", "taches"), ("UsureCasse", "casse"), ("UsureGravats", "gravats"))}
TEXEL = """
struct FTex { StructuredBuffer<float4> data; };
struct FNone { int unused; };
float4 lire(StructuredBuffer<float4> b, float2 uv)
{
    float2 p = frac(uv) * 1024.0 - 0.5; float2 i = floor(p); float2 f = p - i;
    int2 a = (int2(i) + 1024) % 1024; int2 c = (a + 1) % 1024;
    return lerp(lerp(b[a.y * 1024 + a.x], b[a.y * 1024 + c.x], f.x), lerp(b[c.y * 1024 + a.x], b[c.y * 1024 + c.x], f.x), f.y);
}
#define Texture2DSample(T, S, U) lire(T, U)
"""


def run(name, args, textures, w, h):
    """args : code HLSL des entrées en fonction de `uv` (0..1, v vers le bas)."""
    text = open(os.path.join(SRC, name + ".frag.hlsl"), encoding="utf-8").read()
    body = text[text.index("Custom("):text.index("\nfloat4 main(")]
    kind = text[:text.index("Custom(")].split()[-1]
    decl = "".join("StructuredBuffer<float4> {0};\n#define {0}Sampler 0\n".format(k) for k in textures)
    names = [p.split() for p in body[7:body.index(")")].split(", ") if p]
    code = TEXEL + decl + "RWStructuredBuffer<float4> res;\n" + kind + " " + body + """
[shader("compute")] [numthreads(1, 1, 1)] void calcul(uint3 id : SV_DispatchThreadID)
{{
    float2 uv = (float2(id.xy) + 0.5) / float2({w}, {h});
    {sets}
    float3 o = float3(Custom({call}));
    res[id.y * {w} + id.x] = float4(o, 1.0);
}}
""".format(w=w, h=h, call=", ".join(n for _, n in names), sets="\n    ".join("{} {} = {};".format(k, n, args.get(n, "1.0")) for k, n in names))
    module = dev.load_module_from_source("{}_{}".format(name, abs(hash(code))), code)
    prog = dev.create_compute_kernel(dev.link_program([module], [module.entry_point("calcul")]))
    usage = spy.BufferUsage.shader_resource | spy.BufferUsage.unordered_access
    res = dev.create_buffer(element_count=w * h, struct_size=16, usage=usage)
    binds = {"res": res}
    for k, a in textures.items():
        binds[k] = dev.create_buffer(struct_size=16, element_count=1024 * 1024, usage=usage, data=a.reshape(-1, 4).copy())
    prog.dispatch(thread_count=[w, h, 1], vars=binds)
    return res.to_numpy().view(np.float32).reshape(h, w, 4)[..., :3]


def save(name, img, gain=1.0):
    img = np.clip(img * gain, 0, 1)
    img = np.where(img <= 0.0031308, img * 12.92, 1.055 * np.maximum(img, 1e-9) ** (1 / 2.4) - 0.055)
    Image.fromarray((img * 255 + 0.5).astype(np.uint8)).save(os.path.join(OUT, name + ".png"))
    print(name, "moyenne", img.mean((0, 1)).round(3))


def floor_camera(args, maps, normal, w=1280, h=720, gain=9.0):
    """Sol vu à l'épaule (hero_controller.json > camera : 3,9 m, pivot 1,6 m, −10°, puis tête baissée à −35°), éclairé par une
    lune rasante : `plat` coupe la parallaxe, `relief` la garde. Sert à juger le creux, pas les couleurs du jeu."""
    normal = normal.copy()
    normal[..., 1] = 1.0 - normal[..., 1]   # flip_green_channel à l'import
    for name, pitch, height, fov in (("jeu", 10.0, 2.3, 75.0), ("bas", 35.0, 2.3, 60.0)):
        t, a = math.tan(math.radians(fov / 2)), math.radians(pitch)
        up = (np.arange(h) + 0.5) / h
        ray = "float3({ca} + (0.5 - uv.y) * {ty} * {sa}, (uv.x - 0.5) * {tx}, -{sa} + (0.5 - uv.y) * {ty} * {ca})".format(
            ca=math.cos(a), sa=math.sin(a), tx=2 * t, ty=2 * t * h / w)
        hit = "({r} * ({h} / max(-({r}).z, 1e-3)) + float3(3.0, 4.0, 0.0))".format(r=ray, h=height)
        shot = dict(args, CamVec="-normalize({})".format(ray), Pos="float3({}.xy * 100.0, 0.0)".format(hit), Uv0="({}).yx".format(hit),
                    Uv2="float2(1.0, frac(sin(dot(floor(({}).xy / 2.4), float2(12.9, 78.2))) * 43758.5))".format(hit))
        horizon = (math.sin(a) - (0.5 - up) * 2 * t * h / w * math.cos(a)) > 0.06
        for mode, cam in (("plat", "float3(0.0, 0.0, 1.0)"), ("relief", shot["CamVec"])):
            view = dict(shot, CamVec=cam)
            col = run("M_FonderieKit_Dalle_couleur", view, maps, w, h)
            nrm = run("M_FonderieKit_Dalle_normale", view, dict(maps, Normale=normal), w, h)
            rough = run("M_FonderieKit_Dalle_rugosite", view, maps, w, h)[..., :1]
            n = np.stack((nrm[..., 1], nrm[..., 0], nrm[..., 2]), -1)   # tangente = Y, bitangente = X
            sun = np.array((0.62, -0.55, 0.56)); sun /= np.linalg.norm(sun)
            v = run("M_vue", {"V": shot["CamVec"]}, {}, w, h)
            half = v + sun
            half /= np.linalg.norm(half, axis=-1, keepdims=True)
            power = 2.0 / np.maximum(rough ** 4, 1e-3)
            light = col * (0.35 + 1.6 * np.maximum((n * sun).sum(-1, keepdims=True), 0)) + 0.012 * np.maximum((n * half).sum(-1, keepdims=True), 0) ** power
            save("hlsl_sol_{}_{}".format(name, mode), light * horizon[:, None, None], gain)


def main():
    os.makedirs(OUT, exist_ok=True)
    pi = math.pi
    only_floor = sys.argv[3:] == ["sol"]
    cam = "-float3(cos((0.5 - uv.y) * {0}) * cos((uv.x - 0.5) * {1}), cos((0.5 - uv.y) * {0}) * sin((uv.x - 0.5) * {1}), sin((0.5 - uv.y) * {0}))".format(pi, 2 * pi)
    if not only_floor:
        sky = run("M_FonderieKit_Ciel_lumiere", {"CamVec": cam, "TimeS": "0.0"}, {}, 1024, 512)
        save("hlsl_ciel", sky)
        np.save(os.path.join(OUT, "ciel.npy"), sky)
    pbr = lambda n, k: load(os.path.join(REPO, "assets", "textures", "pbr", n, k + ".jpg"), k == "albedo")
    f = look.FLOOR["tex"]
    fa = {"Uv0": "uv * 48.0", "Uv1": "float2(1.0, 1.0)", "Pos": "float3((0.5 - uv.y) * 4800.0, (uv.x - 0.5) * 4800.0, 0.0)", "Joint": "0.0", "UsureOn": "1.0",
          "Uv2": "float2(1.0, frac(sin(dot(floor(uv * 20.0), float2(12.9, 78.2))) * 43758.5))"}
    maps = {**USURE, "Bruit": NOISE, "Albedo": pbr(f, "albedo"), "Rugosite": pbr(f, "rough")}
    fa.update(CamVec="float3(0.0, 0.0, 1.0)", VN="float3(0.0, 0.0, 1.0)")
    maps["Hauteur"] = pbr(f, "height")
    save("hlsl_sol", run("M_FonderieKit_Dalle_couleur", fa, maps, 960, 960), 6.0)
    save("hlsl_sol_rugosite", np.repeat(run("M_FonderieKit_Dalle_rugosite", fa, maps, 960, 960)[..., :1], 3, -1) ** 2.2)
    floor_camera(fa, maps, pbr(f, "normal"))
    if only_floor:
        return
    for slot in ("Pierre", "PierreAppareil", "PierreLointaine", "Rouille", "Acier", "Cuivre"):
        s = look.SURFACES[slot]
        v = lambda t, a: "float4({}, {}, {}, {})".format(*t, a)
        args = {"Uv0": "uv * 8.0", "Uv1": "float2(1.0, uv.x > 0.9 ? 0.3 : 1.0)", "Uv2": "float2(saturate(1.3 - uv.y), 0.5)", "VN": "float3(1.0, 0.0, 0.0)",
                "Pos": "float3(2400.0, uv.x * 800.0, (1.0 - uv.y) * 800.0)", "Moyenne": v(look.TEXTURES[s["tex"]][0], 0), "Teinte": v(s["albedo"], 0),
                "Usure": v(*s["wear"]), "Salete": v(*s["dirt"]), "Reglages": "float4({}, {}, {}, {})".format(s["tile"], s["sat"], s["streak"], s["normal"]),
                "Matiere": "float4({}, {}, {}, {})".format(*s["rough"], s["metal"], s["course"]), "UsureOn": "1.0",
                "Abime": "float4({}, {}, {}, {})".format(*look.damage(slot))}
        save("hlsl_" + slot.lower(), run("M_FonderieKit_couleur", args, {**USURE, "Bruit": NOISE, "Albedo": pbr(s["tex"], "albedo"), "Rugosite": pbr(s["tex"], "rough")}, 640, 640), 2.0)
    fx = {"Uv0": "uv", "TimeS": "3.0", "Rnd": "0.37"}
    save("hlsl_flamme", run("M_FonderieKit_Flamme_lumiere", fx, {"Bruit": NOISE}, 384, 512), 0.4)
    save("hlsl_vapeur", run("M_FonderieKit_Vapeur_opacite", fx, {"Bruit": NOISE}, 384, 512))
    save("hlsl_gueule", run("M_FonderieKit_Gueule_lumiere", fx, {"Bruit": NOISE}, 512, 384), 0.3)


if __name__ == "__main__":
    main()
