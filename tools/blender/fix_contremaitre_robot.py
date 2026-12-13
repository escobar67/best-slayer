"""Correction du GLB Tripo « steampunk robot » pour le Contremaître (2026-12-09).

Brut : /mnt/project-files/robot-steampunk/steampunk robot brut.glb (31 Mo, non versionné).
Défauts corrigés : tête du marteau et chaîne pesées sur les os des doigts (reportés sur les mains, os gardés pour les
clips Mixamo) ; chaîne sans os (5 os chaine_1..chaine_4, crochet sous mixamorig:LeftHand, un maillon = un os) ;
poids lissés sur des pièces de métal (île à >= 60 % sur un os = rigide sur cet os, sinon poids < 5 % supprimés, 4 max) ;
taille 0,84 m -> 2,988 m (hauteur de bos_contremaitre_rig.glb, x2,1 en jeu) ; textures 4K (dont un PNG de 21,6 Mo) ->
2K JPEG ; hiérarchie aplatie (Armature à l'identité).
Usage : python3 tools/blender/fix_contremaitre_robot.py -- <brut.glb> assets/models/bosses/bos_contremaitre_robot.glb
(bpy 5.3 en pip ; coordonnées de la chaîne mesurées sur ce brut précis).
"""
import sys
import bpy,numpy as np,mathutils,os

def islands(co, tris):
  """co: (n,3) positions, tris: (m,3) vertex idx. Union by shared edges + identical position."""
  n=len(co); par=np.arange(n)
  def f(x):
    r=x
    while par[r]!=r: r=par[r]
    while par[x]!=r: par[x],x=r,par[x]
    return r
  key={}
  for i,t in enumerate(map(tuple,np.round(co,5).tolist())):
    if t in key:
      a,b=f(i),f(key[t])
      if a!=b: par[a]=b
    else: key[t]=i
  for a,b in np.r_[tris[:,[0,1]],tris[:,[1,2]]]:
    ra,rb=f(a),f(b)
    if ra!=rb: par[ra]=rb
  r=np.array([f(i) for i in range(n)]); u,inv=np.unique(r,return_inverse=True); return inv

src,dst=sys.argv[-2],sys.argv[-1]
H_CIBLE=2.988            # hauteur du GLB actuel du Contremaître (×2,1 en jeu = 6,3 m)
SEUIL=0.05; RIGIDE=0.6
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)
arm=[o for o in bpy.data.objects if o.type=='ARMATURE'][0]
me=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith('tripo')][0]
me.name='contremaitre_robot'; arm.name='Armature'
# 1. aplatir la hiérarchie et mettre à l'échelle
for o in (arm,me):
  mw=o.matrix_world.copy(); o.parent=None; o.matrix_world=mw
me.parent=arm; me.matrix_parent_inverse=arm.matrix_world.inverted()
for o in list(bpy.data.objects):
  if o not in (arm,me): bpy.data.objects.remove(o,do_unlink=True)
zs=[(me.matrix_world@v.co).z for v in me.data.vertices]; k=H_CIBLE/(max(zs)-min(zs))
print('facteur',k,'hauteur brute',max(zs)-min(zs))
arm.scale=arm.scale*k; arm.location=arm.location*k
bpy.context.view_layer.update()
for o in (arm,me):
  bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active=o
  bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
me.parent=arm; me.matrix_parent_inverse=mathutils.Matrix()
mod=[m for m in me.modifiers if m.type=='ARMATURE'][0]; mod.object=arm
m=me.data; nv=len(m.vertices)
co=np.array([v.co[:] for v in m.vertices]); m.calc_loop_triangles(); tr=np.array([t.vertices[:] for t in m.loop_triangles])
isl=islands(co,tr)
# 2. matrice des poids
G={g.name:g.index for g in me.vertex_groups}
for b in arm.data.bones:
  if b.name not in G: G[b.name]=me.vertex_groups.new(name=b.name).index
names=[None]*len(me.vertex_groups)
for n,i in G.items(): names[i]=n
Wm=np.zeros((nv,len(names)))
for v in m.vertices:
  for g in v.groups: Wm[v.index,g.group]+=g.weight
def col(n): return G['mixamorig:'+n]
# doigts -> main
for side in ('Left','Right'):
  for f in ('Thumb','Index','Middle','Ring','Pinky'):
    for i in range(1,5):
      c=col(f'{side}Hand{f}{i}'); Wm[:,col(side+'Hand')]+=Wm[:,c]; Wm[:,c]=0
# 3. os de la chaîne (sous la main gauche)
bpy.ops.object.select_all(action='DESELECT'); arm.select_set(True); bpy.context.view_layer.objects.active=arm
bpy.ops.object.mode_set(mode='EDIT'); eb=arm.data.edit_bones
lh=eb['mixamorig:LeftHand']
# axe de la chaîne mesuré sur le brut (x 0,445, y -0,072 ; maillons z 0,58 -> 0,27 ; crochet jusqu'à 0,12)
ax=mathutils.Vector((0.4455,-0.0715,0))*k
zz=[0.582,0.505,0.428,0.351,0.272,0.120]
NOMS=['chaine_1','chaine_2','chaine_3','chaine_4','crochet']
prev=lh
for i,n in enumerate(NOMS):
  b=eb.new(n); b.head=ax+mathutils.Vector((0,0,zz[i]*k)); b.tail=ax+mathutils.Vector((0,0,zz[i+1]*k)); b.roll=0
  b.parent=prev; b.use_connect=(i>0); prev=b
bpy.ops.object.mode_set(mode='OBJECT')
for n in NOMS: G[n]=me.vertex_groups.new(name=n).index; names.append(n)
Wm=np.c_[Wm,np.zeros((nv,len(NOMS)))]
raw=co/k
chaine_isl=[i for i in range(isl.max()+1) if raw[isl==i,0].min()>0.34 and raw[isl==i,2].max()<0.56]
print('îles chaîne',len(chaine_isl))
for i in chaine_isl:
  sel=isl==i; zc=raw[sel,2].mean(); j=4 if raw[sel,2].min()<0.28 else min(3,int((0.582-zc)/0.077))
  Wm[sel,:]=0; Wm[sel,G[NOMS[j]]]=1
chaine=np.isin(isl,chaine_isl)
# 4. métal rigide par île, sinon nettoyage
nr=0
for i in range(isl.max()+1):
  if i in chaine_isl: continue
  sel=isl==i; mass=Wm[sel].sum(0); top=mass.argmax()
  if mass[top]/mass.sum()>=RIGIDE: Wm[sel,:]=0; Wm[sel,top]=1; nr+=1
print('îles rigidifiées',nr,'/',isl.max()+1-len(chaine_isl))
Wm[Wm<SEUIL]=0
o=np.argsort(-Wm,1)[:,4:]; np.put_along_axis(Wm,o,0,1)
Wm/=Wm.sum(1,keepdims=True)
# réécrire
for g in me.vertex_groups: g.remove(list(range(nv)))
for gi in range(Wm.shape[1]):
  vs=np.nonzero(Wm[:,gi])[0]
  for v in vs: me.vertex_groups[gi].add([int(v)],float(Wm[v,gi]),'REPLACE')
for gi in sorted([gi for gi in range(Wm.shape[1]) if not Wm[:,gi].any()],reverse=True):
  pass
print('influences/sommet',np.bincount((Wm>0).sum(1)),'poids<5%',((Wm>0)&(Wm<SEUIL)).sum())
# 5. textures 2K
for im in bpy.data.images:
  if im.size[0]>2048: im.scale(2048,2048)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.export_scene.gltf(filepath=dst,export_format='GLB',export_image_format='JPEG',export_jpeg_quality=90,export_skins=True,export_animations=False,export_yup=True,export_apply=False)
print('écrit',dst,os.path.getsize(dst)/1e6,'Mo')
