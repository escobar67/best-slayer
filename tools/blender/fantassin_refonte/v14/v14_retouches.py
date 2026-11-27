"""Tete v14 : retouche hors forme du visage : oeil sain eclairci (texture du globe, forme intouchee).
Essai abandonne : nettoyer la frontiere sain / consume pres du nez en ramenant les texels flous vers la peau ou le consume les plus
proches creait des pastilles de peau dans les ombres du consume (texels sombres = ni l'un ni l'autre). L'albedo du visage reste celui de la v13."""
import bpy, numpy as np
import v14pc as K, v14_peinture as PE
SRC13 = K.D9[:-2] + r'13\tex13'
def sm(a, b, x): t = np.clip((np.asarray(x, 'f8') - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
def oeil(gain=1.45, plancher=0.035, emission=0.30):
    a = K.img(SRC13 + r'\chr_fantassin_v13_oeil13_r.png')[..., :3]; lum = a.max(2, keepdims=True); k = 1 + (gain - 1) * (1 - sm(0.45, 0.8, lum))     # le blanc ne bouge pas
    b = np.clip(a * k + plancher * (1 - sm(0.2, 0.5, lum)), 0, 1); K.save(b, K.T9D + r'\chr_fantassin_v14_oeil13_r.png')
    o = bpy.data.objects['OEIL13_R']; m = bpy.data.materials.get('M14_OEIL_R') or bpy.data.materials.new('M14_OEIL_R'); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial'); bs = nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(bs.outputs[0], out.inputs[0]); t = nt.nodes.new('ShaderNodeTexImage'); t.extension = 'EXTEND'
    old = bpy.data.images.get('v14_oeil_r')
    if old: bpy.data.images.remove(old)
    im = bpy.data.images.load(K.T9D + r'\chr_fantassin_v14_oeil13_r.png'); im.name = 'v14_oeil_r'; t.image = im
    nt.links.new(t.outputs[0], bs.inputs['Base Color']); nt.links.new(t.outputs[0], bs.inputs['Emission Color']); bs.inputs['Emission Strength'].default_value = emission
    bs.inputs['Roughness'].default_value = 0.6; bs.inputs['Specular IOR Level'].default_value = 0.05; o.data.materials.clear(); o.data.materials.append(m)
    return dict(moyenne_avant=round(float(a.mean()), 3), moyenne_apres=round(float(b.mean()), 3))
