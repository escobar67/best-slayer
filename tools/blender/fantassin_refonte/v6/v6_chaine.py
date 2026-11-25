
import bpy,os,json
D=r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v6\scripts"
def L(n):
    g={}; p=D+"\\"+n; exec(compile(open(p,encoding='utf-8').read(),p,'exec'),g); return g
def chaine(sculpt=True,cuire=True,peindre=True,nom='p',cams=('splash','face','34'),size=700):
    S=L('v6_sculpt.py'); B=L('v6_bake.py'); Pn=L('v6_peinture.py'); R={}
    if sculpt:
        if os.path.exists(S['W6']+r"\sculpt_log.json"): os.remove(S['W6']+r"\sculpt_log.json")
        R['zones']=S['tete_zones'](3); R['b1']=S['serie']('b1_secondaire',S['B1']); R['fiss']=S['serie_fissures']()
    if cuire: R['hi']=B['tete_hi'](); R['lo']=B['tete_lo'](); R['uv']=B['tete_uv'](); R['cuire']=B['cuire']()
    if peindre: R['peint']=Pn['peindre']()
    mat=Pn['materiau']()
    for k in ('albedo','normal','orm','emission'): bpy.data.images['chr_fantassin_v6_tete_'+k].reload() if False else None
    R['fin']=B['tete_fin'](mat); B['studio_tete'](); vis={'TETE6_FIN'}
    if 'Cheveux6' in bpy.data.objects: vis.add('Cheveux6')
    R['planche']=S['planche'](nom,vis,cams=cams,engine='BLENDER_EEVEE_NEXT',size=size); bpy.ops.wm.save_mainfile(); return R
