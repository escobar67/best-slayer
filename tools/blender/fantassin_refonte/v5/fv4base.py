import os

import bpy, bmesh, json, math, numpy as np
from mathutils import Vector, Matrix, Quaternion
W=r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v5"
S=1.053
OLD=json.loads("""{"Hips":[[1.0,0.0,0.0],[0.0,-0.0,-1.0],[0.0,1.0,-0.0]],"LeftUpLeg":[[-0.9934,0.1147,-0.0],[0.0086,0.0745,-0.9972],[-0.1144,-0.9906,-0.075]],"LeftLeg":[[-0.9999,0.0123,-0.0007],[0.0009,0.0157,-0.9999],[-0.0122,-0.9998,-0.0157]],"LeftFoot":[[-0.9973,0.0638,0.0369],[-0.0725,-0.7581,-0.6481],[-0.0134,-0.649,0.7607]],"LeftToeBase":[[-0.9967,0.0807,-0.0037],[-0.0806,-0.9967,-0.0015],[-0.0038,-0.0012,1.0]],"RightUpLeg":[[-0.9934,-0.1148,-0.0],[-0.0071,0.0616,-0.9981],[0.1146,-0.9915,-0.062]],"RightLeg":[[-0.9999,-0.0123,0.0004],[-0.0008,0.0326,-0.9995],[0.0122,-0.9994,-0.0326]],"RightFoot":[[-0.9974,-0.0632,-0.0341],[0.0703,-0.7637,-0.6418],[0.0145,-0.6425,0.7661]],"RightToeBase":[[-0.9969,-0.0785,0.0047],[0.0784,-0.9969,-0.0017],[0.0048,-0.0013,1.0]],"Spine":[[1.0,-0.0,0.0],[0.0,0.0592,-0.9982],[-0.0,0.9982,0.0592]],"Spine1":[[1.0,-0.0,0.0],[0.0,0.0592,-0.9982],[0.0,0.9982,0.0592]],"Spine2":[[1.0,0.0,0.0],[0.0,0.0592,-0.9982],[-0.0,0.9982,0.0592]],"LeftShoulder":[[0.0817,0.9001,-0.428],[0.994,-0.1047,-0.0305],[-0.0722,-0.423,-0.9033]],"LeftArm":[[-0.0774,0.9953,0.0581],[0.9169,0.0939,-0.3879],[-0.3915,0.0233,-0.9199]],"LeftForeArm":[[-0.0015,1.0,0.0056],[0.9214,0.0036,-0.3886],[-0.3886,0.0046,-0.9214]],"LeftHand":[[0.0507,0.9933,0.1038],[0.9203,-0.0061,-0.3911],[-0.3878,0.1153,-0.9145]],"Neck":[[1.0,-0.0,-0.0],[-0.0,-0.0,-1.0],[0.0,1.0,-0.0]],"Head":[[1.0,-0.0,-0.0],[-0.0,-0.0,-1.0],[0.0,1.0,-0.0]],"RightShoulder":[[-0.1484,-0.8992,0.4115],[-0.9876,0.1132,-0.1088],[0.0513,-0.4226,-0.9049]],"RightArm":[[-0.0092,-0.9997,-0.0218],[-0.9706,0.0036,0.2406],[-0.2405,0.0234,-0.9704]],"RightForeArm":[[-0.0048,-1.0,-0.0036],[-0.9706,0.0038,0.2406],[-0.2406,0.0046,-0.9706]],"RightHand":[[0.0649,-0.9977,-0.0185],[-0.9685,-0.0674,0.2396],[-0.2403,0.0023,-0.9707]]}""")
OLD={k:Matrix(v) for k,v in OLD.items()}
def swing(a,b):
    a=Vector(a).normalized(); b=Vector(b).normalized()
    return a.rotation_difference(b).to_matrix()
def ortho(M):
    return M.to_quaternion().to_matrix()
def obj(n): return bpy.data.objects[n]
def act(o):
    bpy.ops.object.mode_set(mode='OBJECT') if bpy.context.object and bpy.context.object.mode!='OBJECT' else None
    bpy.ops.object.select_all(action='DESELECT'); o.hide_viewport=False; o.hide_set(False); o.select_set(True); bpy.context.view_layer.objects.active=o
def check(o):
    """Controle maillage: renvoie un dict de compteurs."""
    bm=bmesh.new(); bm.from_mesh(o.data); bm.normal_update()
    r=dict(verts=len(bm.verts),faces=len(bm.faces),tris=sum(len(f.verts)-2 for f in bm.faces),
        non_manifold=sum(1 for e in bm.edges if not e.is_manifold and not e.is_boundary),
        bord=sum(1 for e in bm.edges if e.is_boundary),
        fil=sum(1 for e in bm.edges if e.is_wire),
        isoles=sum(1 for v in bm.verts if not v.link_edges),
        degen=sum(1 for f in bm.faces if f.calc_area()<1e-10),
        doubles=len(bmesh.ops.find_doubles(bm,verts=bm.verts,dist=1e-6)['targetmap']))
    bm.free(); return r

def reperes():
    d=json.load(open(W+r"\corps_reperes.json")); return d['J'],d['C']
def joints():
    """Positions des articulations dans la pose A du corps (monde Blender)."""
    J,C=reperes(); P={}
    P['Hips']=(0,-0.01,0.985); P['Spine']=(0,-0.015,1.075); P['Spine1']=(0,-0.02,1.185); P['Spine2']=(0,-0.015,1.305)
    P['Neck']=(0,0.0,1.492); P['Head']=(0,-0.018,1.592); P['HeadTop_End']=(0,-0.018,1.80)
    def side(n,p,sx): P[('Left' if sx>0 else 'Right')+n]=(p[0]*sx,p[1],p[2])
    for sx in (1,-1):
        side('UpLeg',(0.098,-0.012,0.945),sx); side('Leg',(0.146,0.020,0.488),sx); side('Foot',(0.181,0.058,0.085),sx)
        side('ToeBase',(0.218,-0.066,0.020),sx); side('Toe_End',(0.234,-0.145,0.020),sx)
        side('Shoulder',(0.030,-0.010,1.455),sx); side('Arm',(0.182,0.005,1.428),sx); side('ForeArm',(0.310,0.001,1.148),sx)
        w=Vector(J['9_12']); side('Hand',w,sx)
        fing=dict(Index=('9_76','76_77','77_78','79'),Middle=('9_72','72_73','73_74','75'),Ring=('9_68','68_69','69_70','71'),Pinky=('9_64','64_65','65_66','67'))
        for f,(a,b,c,t) in fing.items():
            pa,pb,pc,pt=Vector(J[a]),Vector(J[b]),Vector(J[c]),Vector(C[t])
            pa=pa+(w-pa).normalized()*0.012   # MCP un peu dans la paume
            pt=pc+(pt-pc).normalized()*((pt-pc).length+0.004)
            for i,p in enumerate((pa,pb,pc,pt)): side('Hand%s%d'%(f,i+1),p,sx)
        t2=Vector(J['9_80']); t3=Vector(J['81_82']); t4=Vector(C['83']); t1=w.lerp(t2,0.30)+Vector((0,-0.012,0))
        t4=t3+(t4-t3).normalized()*((t4-t3).length+0.006)
        for i,p in enumerate((t1,t2,t3,t4)): side('HandThumb%d'%(i+1),p,sx)
    P={k:Vector(v) for k,v in P.items()}
    if WARP_ON:
        ks=list(P); A=warp(np.array([P[k][:] for k in ks])); P={k:Vector(a) for k,a in zip(ks,A)}
    return P
HIER=[('Hips',None),('Spine','Hips'),('Spine1','Spine'),('Spine2','Spine1'),('Neck','Spine2'),('Head','Neck'),('HeadTop_End','Head')]
for _s in ('Left','Right'):
    HIER+=[(_s+'Shoulder','Spine2'),(_s+'Arm',_s+'Shoulder'),(_s+'ForeArm',_s+'Arm'),(_s+'Hand',_s+'ForeArm')]
    for _f in ('Thumb','Index','Middle','Ring','Pinky'):
        HIER+=[(_s+'Hand%s%d'%(_f,i),(_s+'Hand') if i==1 else _s+'Hand%s%d'%(_f,i-1)) for i in (1,2,3,4)]
    HIER+=[(_s+'UpLeg','Hips'),(_s+'Leg',_s+'UpLeg'),(_s+'Foot',_s+'Leg'),(_s+'ToeBase',_s+'Foot'),(_s+'Toe_End',_s+'ToeBase')]
CHILD={'Hips':'Spine','Spine':'Spine1','Spine1':'Spine2','Spine2':'Neck','Neck':'Head','Head':'HeadTop_End'}
for _s in ('Left','Right'):
    CHILD.update({_s+'Shoulder':_s+'Arm',_s+'Arm':_s+'ForeArm',_s+'ForeArm':_s+'Hand',_s+'Hand':_s+'HandMiddle1',_s+'UpLeg':_s+'Leg',_s+'Leg':_s+'Foot',_s+'Foot':_s+'ToeBase',_s+'ToeBase':_s+'Toe_End'})
    for _f in ('Thumb','Index','Middle','Ring','Pinky'):
        for i in (1,2,3): CHILD[_s+'Hand%s%d'%(_f,i)]=_s+'Hand%s%d'%(_f,i+1)
def orientations():
    """Renvoie (P, O_bind, O_T): orientations monde des os en pose A (liaison) et en T (repos)."""
    P=joints(); OB={}; D={}
    par=dict(HIER)
    for n,p in HIER:
        if n in CHILD: d=(P[CHILD[n]]-P[n]).normalized()
        else: d=D[p]
        D[n]=d
        if n in OLD: OB[n]=ortho(swing(OLD[n].col[1],d)@OLD[n])
        elif n=='HeadTop_End' or n.endswith('Toe_End'): OB[n]=OB[p].copy()
        else: OB[n]=ortho(swing(OB[p].col[1],d)@OB[p])
    OT={k:v.copy() for k,v in OB.items()}
    for s,sx in (('Left',1),('Right',-1)):
        X=Vector((sx,0,0))
        for b in ('Arm','ForeArm','Hand'):
            OT[s+b]=ortho(swing(D[s+b],X)@OB[s+b])
        Rh=OT[s+'Hand']@OB[s+'Hand'].inverted()
        for n,p in HIER:
            if n.startswith(s+'Hand') and n!=s+'Hand': OT[n]=ortho(Rh@OB[n])
    return P,OB,OT,D
def build_rig(name='Fantassin_Rig'):
    P,OB,OT,D=orientations()
    arm=bpy.data.armatures.new(name); ob=bpy.data.objects.new(name,arm); bpy.context.scene.collection.objects.link(ob)
    ob.rotation_euler=(math.radians(90),0,0); bpy.context.view_layer.update()
    Ri=ob.matrix_world.inverted()
    act(ob); bpy.ops.object.mode_set(mode='EDIT')
    for n,p in HIER:
        eb=arm.edit_bones.new('mixamorig:'+n)
        L=(P[CHILD[n]]-P[n]).length if n in CHILD else (0.03 if 'Hand' in n else 0.08)
        eb.head=(0,0,0); eb.tail=(0,L,0)
        M=OB[n].to_4x4(); M.translation=P[n]
        eb.matrix=Ri@M
        if p: eb.parent=arm.edit_bones['mixamorig:'+p]
    bpy.ops.object.mode_set(mode='OBJECT')
    ob.show_in_front=True; arm.display_type='STICK'
    return ob

def rig(): return bpy.data.objects['Fantassin_Rig']
def reset_pose(r=None):
    r=r or rig()
    for pb in r.pose.bones: pb.matrix_basis.identity()
    bpy.context.view_layer.update()
def rot(name,axis,deg,r=None):
    """Tourne l'os autour d'un axe MONDE passant par sa tete."""
    r=r or rig(); pb=r.pose.bones['mixamorig:'+name]
    W_=r.matrix_world; M=W_@pb.matrix; h=M.translation.copy()
    R=Matrix.Rotation(math.radians(deg),4,Vector(axis))
    M2=Matrix.Translation(h)@R@Matrix.Translation(-h)@M
    pb.matrix=W_.inverted()@M2; bpy.context.view_layer.update()
def bone_dir(name,r=None):
    r=r or rig(); pb=r.pose.bones['mixamorig:'+name]; return (r.matrix_world.to_3x3()@pb.matrix.to_3x3()).col[1].normalized()
def fist(side,amount=1.0):
    sx=1 if side=='Left' else -1
    hand=rig().pose.bones['mixamorig:'+side+'Hand']
    for f in ('Index','Middle','Ring','Pinky'):
        # axe de flexion: perpendiculaire au doigt, dans le plan de la paume
        d=bone_dir(side+'Hand'+f+'1'); n=(rig().matrix_world.to_3x3()@hand.matrix.to_3x3()).col[2]  # normale approx de la paume
        k1=Vector(bone_dir(side+'HandIndex1')); 
        ax=None
    return
def set_pose(P):
    reset_pose()
    for n,a,d in P: rot(n,a,d)
POSES={
 'A':[],
 'T':[('LeftArm',(0,1,0),-64),('RightArm',(0,1,0),64),('LeftForeArm',(0,1,0),-4),('RightForeArm',(0,1,0),4)],
 'bras_leves':[('LeftArm',(0,1,0),-140),('RightArm',(0,1,0),140)],
 'bras_avant':[('LeftArm',(1,0,0),80),('RightArm',(1,0,0),80)],
 'accroupi':[('Hips',(1,0,0),0),('LeftUpLeg',(1,0,0),100),('RightUpLeg',(1,0,0),100),('LeftLeg',(1,0,0),-125),('RightLeg',(1,0,0),-125),('LeftFoot',(1,0,0),25),('RightFoot',(1,0,0),25)],
 'fente':[('LeftUpLeg',(1,0,0),75),('LeftLeg',(1,0,0),-85),('RightUpLeg',(1,0,0),-35),('RightLeg',(1,0,0),-30),('Spine',(1,0,0),10)],
 'torsion':[('Spine',(0,0,1),20),('Spine1',(0,0,1),20),('Spine2',(0,0,1),20),('Neck',(0,0,1),-25)],
 'coudes':[('LeftForeArm',(1,0,0),140),('RightForeArm',(1,0,0),140)],
}

# ---------------------------------------------------------------- habits
def face_sets(o):
    fs=np.zeros(len(o.data.polygons),dtype=np.int32); o.data.attributes['.sculpt_face_set'].data.foreach_get('value',fs); return fs
def new_obj(name,me=None):
    if name in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[name])
    me=me or bpy.data.meshes.new(name); o=bpy.data.objects.new(name,me); bpy.context.scene.collection.objects.link(o); return o
def shell(name,sel,offset,body=None,smooth=0,rim=0.004,keep_rings=2,smooth_border=3):
    """Coque de vetement tiree des faces du corps.
    sel(face_center:Vector, face_set:int, normal)->bool ; offset(co:Vector, normal)->float (m).
    Les poids du corps sont conserves. Renvoie (objet, indices des faces du corps couvertes sauf marge)."""
    body=body or obj('CORPS'); fs=face_sets(body)
    bm=bmesh.new(); bm.from_mesh(body.data); bm.faces.ensure_lookup_table(); bm.verts.ensure_lookup_table()
    pick=[f for f in bm.faces if sel(f.calc_center_median(),int(fs[f.index]),f.normal)]
    pidx=set(f.index for f in pick)
    # anneaux de marge: faces de la selection proches du bord
    border_v=set()
    for f in pick:
        for e in f.edges:
            if any(g.index not in pidx for g in e.link_faces):
                border_v.update(v.index for v in e.verts)
    ring=set(border_v)
    for _ in range(keep_rings-1):
        nxt=set(ring)
        for f in pick:
            if any(v.index in ring for v in f.verts): nxt.update(v.index for v in f.verts)
        ring=nxt
    covered=[f.index for f in pick if not any(v.index in ring for v in f.verts)]
    # garder seulement la selection
    bmesh.ops.delete(bm,geom=[f for f in bm.faces if f.index not in pidx],context='FACES')
    bm.verts.ensure_lookup_table(); bm.normal_update()
    for _ in range(smooth_border):
        newco={}
        for v in bm.verts:
            if v.is_boundary:
                nb=[e.other_vert(v) for e in v.link_edges if e.is_boundary]
                if len(nb)==2: newco[v]=v.co*0.5+(nb[0].co+nb[1].co)*0.25
        for v,c in newco.items(): v.co=c
    bm.normal_update()
    base={v:v.co.copy() for v in bm.verts}; nrm={v:v.normal.copy() for v in bm.verts}
    for v in bm.verts: v.co=v.co+nrm[v]*offset(base[v],nrm[v])
    if smooth:
        inner=[v for v in bm.verts if not v.is_boundary]
        for _ in range(smooth): bmesh.ops.smooth_vert(bm,verts=inner,factor=0.5,use_axis_x=True,use_axis_y=True,use_axis_z=True)
    if smooth:
        from mathutils.bvhtree import BVHTree
        bvh=bvh_of([body])
        for v in bm.verts:
            hit=bvh.find_nearest(v.co)
            if hit[0] is None: continue
            pt,nr,fi,dist=hit
            want=offset(base[v],nrm[v])
            sd=(v.co-pt).dot(nr)
            if sd<want*0.85: v.co=v.co+nr*(want*0.85-sd)
    if rim is not None:
        bedges=[e for e in bm.edges if e.is_boundary]
        r=bmesh.ops.extrude_edge_only(bm,edges=bedges)
        newv=[g for g in r['geom'] if isinstance(g,bmesh.types.BMVert)]
        # les nouveaux sommets retournent sous la peau
        kd={}
        for v in base: kd[v.index]=v
        for nv in newv:
            src=[e.other_vert(nv) for e in nv.link_edges if e.other_vert(nv) in base]
            if src:
                s=src[0]; nv.co=base[s]-nrm[s]*rim
    bm.normal_update()
    o=new_obj(name); bm.to_mesh(o.data); bm.free()
    for p in o.data.polygons: p.use_smooth=True
    for g in body.vertex_groups:
        if g.name not in o.vertex_groups: o.vertex_groups.new(name=g.name)
    return o,covered

from mathutils import geometry as _geo
def world_points(objs):
    pts=[]
    for o in objs:
        o=obj(o) if isinstance(o,str) else o
        co=np.zeros(len(o.data.vertices)*3); o.data.vertices.foreach_get('co',co); pts.append(co.reshape(-1,3))
    return np.vstack(pts)
def plane_basis(n):
    n=Vector(n).normalized(); a=Vector((0,0,1)) if abs(n.z)<0.9 else Vector((1,0,0))
    u=n.cross(a).normalized(); v=n.cross(u).normalized(); return n,u,v
def hull_loop(pts,c,n,h,N=28,ref=None,filt=None):
    """Contour convexe des points proches du plan (c,n). Renvoie centre2D->monde, liste de N points monde, base."""
    n,u,v=plane_basis(n); c=Vector(c)
    d=(pts-np.array(c))@np.array(n); m=np.abs(d)<h
    P=pts[m]
    if filt is not None: P=P[filt(P)]
    q=np.c_[(P-np.array(c))@np.array(u),(P-np.array(c))@np.array(v)]
    idx=_geo.convex_hull_2d([Vector(x) for x in q.tolist()])
    H=q[idx]; cen=H.mean(0)
    # angle de reference: direction monde 'ref' projetee
    a0=0.0
    if ref is not None:
        r=Vector(ref); a0=math.atan2(r.dot(v),r.dot(u))
    out=[]
    for k in range(N):
        a=a0+2*math.pi*k/N; dr=np.array([math.cos(a),math.sin(a)])
        best=None
        for i in range(len(H)):
            p1=H[i]-cen; p2=H[(i+1)%len(H)]-cen
            e=p2-p1; den=dr[0]*e[1]-dr[1]*e[0]
            if abs(den)<1e-12: continue
            t=(p1[0]*e[1]-p1[1]*e[0])/den; s=(p1[0]*dr[1]-p1[1]*dr[0])/den
            if t>0 and -1e-6<=s<=1+1e-6: best=t if best is None else max(best,t)
        out.append((a,best or 0.0))
    return cen,out,(n,u,v,c)
def ring(name,src,c,n,width,thick,N=28,ref=(0,-1,0),arc=None,clear=0.0015,h=None,filt=None,inner=False,taper=0.0,smooth_r=1):
    """Sangle/ceinture: anneau a section rectangulaire pose sur le contour convexe de 'src' dans le plan (c,n).
    arc=(a0,a1) en degres autour de 'ref' pour un anneau partiel."""
    pts=src if isinstance(src,np.ndarray) else world_points(src)
    cen,loop,(n,u,v,c)=hull_loop(pts,c,n,h or width*0.5+0.004,N,ref,filt)
    rs=np.array([r for a,r in loop])
    good=rs>1e-4
    if good.any() and not good.all():
        idx=np.arange(len(rs)); rs=np.interp(idx,idx[good],rs[good],period=len(rs))
    for _ in range(smooth_r): rs=np.maximum(rs,(np.roll(rs,1)+rs+np.roll(rs,-1))/3)
    ks=list(range(N))
    closed=arc is None
    if not closed:
        k0=int(round(arc[0]/360*N)); k1=int(round(arc[1]/360*N)); ks=[k%N for k in range(k0,k1+1)]
    bm=bmesh.new(); rows=[]
    for k in ks:
        a=loop[k][0]; r=rs[k]+clear
        d=u*math.cos(a)+v*math.sin(a); o=c+u*cen[0]+v*cen[1]
        pi=o+d*r; po=o+d*(r+thick)
        hw=width*0.5; ch=min(thick*0.35,0.003)
        prof=[pi-n*hw, po-n*(hw-ch)-d*0, po-n*(hw-ch), po+n*(hw-ch), pi+n*hw]
        prof=[pi-n*hw, po-n*(hw-ch), po+n*(hw-ch), pi+n*hw]
        rows.append([bm.verts.new(p) for p in prof])
    M=len(rows)
    for i in range(M if closed else M-1):
        A=rows[i]; B=rows[(i+1)%M]
        for j in range(3): bm.faces.new((A[j],B[j],B[j+1],A[j+1]))
        if inner: bm.faces.new((A[3],B[3],B[0],A[0]))
    if not closed:
        bm.faces.new(rows[0][::-1]); bm.faces.new(rows[-1])
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    o=new_obj(name); bm.to_mesh(o.data); bm.free(); return o
def box(name,c,x,y,z,sx,sy,sz,bevel=0.0):
    """Boite orientee (axes x,y,z monde, demi-tailles)."""
    x,y,z=Vector(x).normalized(),Vector(y).normalized(),Vector(z).normalized(); c=Vector(c)
    bm=bmesh.new(); bmesh.ops.create_cube(bm,size=2.0)
    for v in bm.verts: v.co=c+x*v.co.x*sx+y*v.co.y*sy+z*v.co.z*sz
    if bevel: bmesh.ops.bevel(bm,geom=bm.edges[:],offset=bevel,segments=1,affect='EDGES')
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    o=new_obj(name); bm.to_mesh(o.data); bm.free(); return o

def bottes():
    """Bottes basse-def en quads, tirees de BOTTE_HI (pied gauche), semelle, revers, sangles, miroir a droite."""
    from mathutils.bvhtree import BVHTree
    hi=obj('BOTTE_HI')
    bvh=bvh_of([hi])
    A=Vector((0.181,0.058,0.085)); heel=Vector((0.182,0.111,0)); toe=Vector((0.234,-0.142,0)); ax=(toe-heel).normalized(); Z=Vector((0,0,1))
    s=ax.cross(Z).normalized(); P=A+ax*0.090+Z*0.085; M=14
    def section(P0,d_in):
        h1=bvh.ray_cast(P0,d_in); h2=bvh.ray_cast(h1[0]+d_in*0.002,d_in)
        c=(h1[0]+h2[0])/2 if h2[0] else h1[0]+d_in*0.05; dense=[]
        K=96
        for k in range(K):
            th=2*math.pi*k/K; d=(s*math.cos(th)+d_in*math.sin(th)).normalized()
            h=bvh.ray_cast(c,d); dense.append(h[0].copy() if h[0] else None)
        dense=[q for q in dense if q is not None]
        seg=[(dense[(i+1)%len(dense)]-dense[i]).length for i in range(len(dense))]; tot=sum(seg); pts=[]
        acc=0.0; i=0
        for k in range(M):
            target=tot*k/M
            while acc+seg[i]<target: acc+=seg[i]; i+=1
            u=(target-acc)/seg[i] if seg[i]>1e-9 else 0
            pts.append(dense[i].lerp(dense[(i+1)%len(dense)],u))
        return pts
    rings=[section(Vector((P.x,P.y,z)),-ax) for z in (0.345,0.30,0.255,0.21)]
    for ph in (0,18,36,54,72):
        f=math.radians(ph); rings.append(section(P,(-ax*math.cos(f)-Z*math.sin(f)).normalized()))
    tmax=max((v.co-A).dot(ax) for v in hi.data.vertices)
    for t in np.linspace(0.090,tmax-0.014,6): rings.append(section(A+ax*t+Z*0.085,-Z))
    top=[p+(p-rings[1][i])*0.6 for i,p in enumerate(rings[0])]
    for p in top: p.z=0.372+(p.y-0.06)*-0.12
    rings=[top]+rings
    # bout arrondi
    cp=sum(rings[-2],Vector())/M; cl=sum(rings[-1],Vector())/M
    rings[-1]=[cp+(p-cp)*0.74+ax*((cl-cp).dot(ax)+0.004) for p in rings[-2]]
    bm=bmesh.new(); R=[[bm.verts.new(p) for p in r] for r in rings]
    for i in range(len(R)-1):
        for k in range(M): bm.faces.new((R[i][k],R[i][(k+1)%M],R[i+1][(k+1)%M],R[i+1][k]))
    cl=sum((v.co for v in R[-1]),Vector())/M; tip=bm.verts.new(cl+ax*0.008)
    for k in range(M): bm.faces.new((R[-1][k],R[-1][(k+1)%M],tip))
    # rebord interieur du haut
    r2=[bm.verts.new(Vector((v.co.x*0.9+0.1*sum(x.co.x for x in R[0])/M, v.co.y*0.9+0.1*sum(x.co.y for x in R[0])/M, v.co.z-0.012))) for v in R[0]]
    for k in range(M): bm.faces.new((r2[k],r2[(k+1)%M],R[0][(k+1)%M],R[0][k]))
    bm.normal_update(); c=sum((v.co for v in bm.verts),Vector())/len(bm.verts)
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    if sum((f.calc_center_median()-c).dot(f.normal) for f in bm.faces)<0: bmesh.ops.reverse_faces(bm,faces=bm.faces)
    low=[Vector((v.co.x,v.co.y)) for v in bm.verts if v.co.z<0.06]
    o=new_obj('BOTTE_L'); bm.to_mesh(o.data); bm.free()
    idx=_geo.convex_hull_2d(low); H=[low[i] for i in idx]; c=sum(H,Vector((0,0)))/len(H); N=16; out=[]
    for k in range(N):
        a=2*math.pi*k/N; d=Vector((math.cos(a),math.sin(a))); best=0
        for i in range(len(H)):
            p1=H[i]-c; p2=H[(i+1)%len(H)]-c; e=p2-p1; den=d.x*e.y-d.y*e.x
            if abs(den)<1e-12: continue
            t=(p1.x*e.y-p1.y*e.x)/den; s_=(p1.x*d.y-p1.y*d.x)/den
            if t>0 and -1e-6<=s_<=1+1e-6: best=max(best,t)
        out.append(c+d*(best+0.006))
    bm=bmesh.new()
    ymax=max(p.y for p in out)
    def lvl(sc,z):
        r=[]
        for p in out:
            back=max(0.0,min(1.0,(p.y-(ymax-0.085))/0.06)); zz=z+(0.034*back*back*(3-2*back) if z>0.02 else 0)
            r.append(bm.verts.new((c.x+(p.x-c.x)*sc,c.y+(p.y-c.y)*sc,zz)))
        return r
    L=[lvl(0.96,0.0),lvl(1.0,0.004),lvl(1.0,0.034),lvl(0.97,0.038)]
    for a,b in zip(L[:-1],L[1:]):
        for k in range(N): j=(k+1)%N; bm.faces.new((a[k],a[j],b[j],b[k]))
    ct=bm.verts.new((c.x,c.y,0.030)); cb=bm.verts.new((c.x,c.y,0.0))
    for k in range(N): j=(k+1)%N; bm.faces.new((L[3][k],L[3][j],ct)); bm.faces.new((L[0][j],L[0][k],cb))
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    so=new_obj('SEMELLE_L'); bm.to_mesh(so.data); bm.free()
    BT=world_points([o])
    ring('BOTTE_REVERS_L',BT,(0.158,0.035,0.352),(0,-0.12,-1),0.040,0.004,N=14,h=0.03)
    ring('BOTTE_SANGLE_L',BT,(0.175,0.05,0.165),(0,-0.25,-1),0.026,0.005,N=14,h=0.02)
    ring('BOTTE_SANGLE2_L',BT,(0.165,0.045,0.265),(0,-0.1,-1),0.026,0.005,N=14,h=0.02)
    for n_ in ('BOTTE','SEMELLE','BOTTE_REVERS','BOTTE_SANGLE','BOTTE_SANGLE2'):
        s_=obj(n_+'_L'); r=new_obj(n_+'_R',s_.data.copy()); r.data.transform(Matrix.Scale(-1,4,(1,0,0))); r.data.flip_normals()
    hi.hide_viewport=True

def bvh_of(names):
    from mathutils.bvhtree import BVHTree
    V=[];F=[];off=0
    for n in names:
        o=obj(n) if isinstance(n,str) else n
        V+= [v.co.copy() for v in o.data.vertices]; F+=[[i+off for i in p.vertices] for p in o.data.polygons]; off=len(V)
    return BVHTree.FromPolygons(V,F)
def push_out(o,bvh,clear,iters=2):
    """Ecarte les sommets de o a 'clear' m au moins des obstacles (cote exterieur)."""
    n=0
    for _ in range(iters):
        for v in o.data.vertices:
            pt,nr,fi,d=bvh.find_nearest(v.co)
            if pt is None: continue
            sd=(v.co-pt).dot(nr)
            if sd<clear: v.co=v.co+nr*(clear-sd); n+=1
    o.data.update(); return n
def grid_mesh(name,fn,ns,nt,thick=0.0,flip=False):
    """Surface parametree fn(s,t)->Vector, s,t dans [0,1]; solidifiee vers l'interieur si thick>0."""
    bm=bmesh.new(); G=[[bm.verts.new(fn(i/(ns-1),j/(nt-1))) for j in range(nt)] for i in range(ns)]
    for i in range(ns-1):
        for j in range(nt-1):
            f=(G[i][j],G[i+1][j],G[i+1][j+1],G[i][j+1]); bm.faces.new(f[::-1] if flip else f)
    bm.normal_update()
    o=new_obj(name); bm.to_mesh(o.data); bm.free(); return o
def solidify(o,thick,offset=-1):
    act(o); m=o.modifiers.new('sol','SOLIDIFY'); m.thickness=thick; m.offset=offset; m.use_even_offset=True
    bpy.ops.object.modifier_apply(modifier='sol')
def interp(xs,ys,x):
    return float(np.interp(x,xs,ys))

# ================================================================= tenue complete
def build_outfit(seed=7):
    import random
    J,C=reperes(); R=ring
    # ---- coques
    def sel_t(c,s,n):
        if s not in (1,19) or c.z<1.045: return False
        if c.z>1.20 and abs(c.x)>interp([1.20,1.25,1.31,1.36,1.44,1.50],[0.30,0.172,0.158,0.150,0.136,0.128],c.z): return False   # v4 : emmanchures larges, epaules nues
        if n.y<0.2 and c.y<-0.02 and c.z>1.375 and abs(c.x)<0.012+(c.z-1.375)*0.75: return False
        return True
    shell('TUNIQUE',sel_t,lambda co,n:0.010,smooth=6)
    def off_p(co,n): return 0.009+0.015*math.exp(-((co.z-0.47)/0.13)**2)+0.004*math.exp(-((co.z-0.80)/0.12)**2)+PANT_BAG*math.exp(-((co.z-0.62)/0.13)**2)
    shell('PANTALON',lambda c,s,n: s in (18,23,24,15,16,19) and 0.33<c.z<1.07,off_p,smooth=2)
    def along(sx):
        a=Vector((0.310*sx,0.001,1.148)); b=Vector(J['9_12']); b.x*=sx; L=(b-a).length; d=(b-a).normalized()
        return lambda c:(c-a).dot(d)/L
    tR=along(-1); tL=along(1)
    shell('BRASSARD',lambda c,s,n: s==11 and tR(c)>0.42, lambda co,n:0.007,smooth=1)
    shell('BANDAGE_POIGNET',lambda c,s,n: s==12 and tL(c)>0.60, lambda co,n:0.0035,smooth=1)
    # ---- ceintures, baudriers
    T=world_points(['TUNIQUE','PANTALON'])
    R('CEINTURE',T,(0,0,1.068),(0,0.06,1),0.052,0.007,N=28)
    R('CEINTURE_B',T,(0,0,1.012),(0.16,0.02,1),0.030,0.006,N=28)
    def baldric(name,ps,ph,w=0.036):
        ps,ph=Vector(ps),Vector(ph); n=(ph-ps).cross(Vector((0,1,0))).normalized()
        R(name,T,(ps+ph)/2,n,w,0.006,N=30,filt=lambda P:P[:,2]>1.0)
    baldric('BAUDRIER_A',(-0.125,0,1.475),(0.165,0,1.09)); baldric('BAUDRIER_B',(0.125,0,1.475),(-0.165,0,1.09))
    B=world_points(['CORPS'])
    def axf(a,b,r):
        a=np.array(a); b=np.array(b); d=(b-a)/np.linalg.norm(b-a)
        def f(P):
            q=P-a; t=q@d; return np.linalg.norm(q-np.outer(t,d),axis=1)<r
        return f,Vector(a),Vector(b),Vector(d)
    f,a,b,d=axf((-0.182,0.005,1.428),(-0.310,0.001,1.148),0.085)
    R('SANGLE_BICEPS',B,a.lerp(b,0.62),d,0.026,0.005,N=16,filt=f)
    w=Vector(J['9_12']); w.x*=-1
    f,a,b,d=axf((-0.310,0.001,1.148),w,0.07); BR=world_points(['BRASSARD'])
    for i,t in enumerate((0.50,0.70,0.90)): R('BRASSARD_BLOC%d'%i,BR,a.lerp(b,t),d,0.030,0.009,N=12,filt=f)
    P=world_points(['PANTALON'])
    f,a,b,d=axf((-0.098,-0.012,0.945),(-0.146,0.020,0.488),0.14); fr=lambda Q:(Q[:,0]<-0.01)&f(Q)
    R('SANGLE_CUISSE1',P,a.lerp(b,0.50),d,0.030,0.005,N=16,filt=fr)
    R('SANGLE_CUISSE2',P,a.lerp(b,0.78),d,0.030,0.005,N=16,filt=fr)
    R('PLAQUE_CUISSE',P,a.lerp(b,0.64),d,0.140,0.011,N=20,filt=fr,ref=(-0.75,-0.66,0),arc=(-45,45),h=0.05)
    f,a,b,d=axf((0.146,0.020,0.488),(0.181,0.058,0.085),0.10); fl=lambda Q:(Q[:,0]>0.01)&f(Q)
    PB=np.vstack([P,B[(B[:,2]<0.5)]])
    for i,(t,tilt) in enumerate(((0.07,0.10),(0.14,-0.12),(0.21,0.08),(0.27,-0.05))):
        R('BANDAGE_TIBIA%d'%i,PB,a.lerp(b,t),(d+Vector((tilt,tilt*0.5,0))).normalized(),0.036,0.004,N=12,filt=fl)
    bottes()
    jupe(seed)
    boucles()

def jupe(seed=7):
    import random
    random.seed(seed)
    T=world_points(['TUNIQUE','PANTALON']); N=48
    zs=[1.05,0.99,0.93,0.87,0.81,0.755]; loops=[]
    for z in zs:
        cen,loop,(n,u,v,c)=hull_loop(T,(0,0,z),(0,0,1),0.035,N,ref=(0,-1,0))
        rs=np.array([r for a,r in loop]); rs=np.maximum(rs,(np.roll(rs,1)+rs+np.roll(rs,-1))/3)
        loops.append([(c+u*cen[0]+v*cen[1], u*math.cos(a)+v*math.sin(a), r) for (a,_),r in zip(loop,rs)])
    def pt(i,k,extra):
        k0=int(math.floor(k)); fk=k-k0
        o,d,r=loops[i][k0%N]; o2,d2,r2=loops[i][(k0+1)%N]
        flare=0.002+0.002*(zs[0]-zs[i])/(zs[0]-zs[-1])
        return (o+d*(r+extra+flare)).lerp(o2+d2*(r2+extra+flare),fk)
    bm=bmesh.new()
    def panel(k0,k1,rows,extra,jag=0.02,shape='flat',ncol=None,shrink=0.0):
        ncol=ncol or int(round(k1-k0))+1; grid=[]
        for i in range(rows):
            row=[]; u_=i/(rows-1)
            for j in range(ncol):
                t=j/(ncol-1); sh=shrink*u_           # le pan se retrecit vers le bas
                k=k0+(k1-k0)*(sh+(1-2*sh)*t)
                p=pt(i,k,extra+0.004*u_).copy()
                if i==rows-1:
                    if shape=='point': p.z+=0.055*abs(t-0.5)*2
                    elif shape=='L': p.z+=0.06*(1-t)
                    elif shape=='R': p.z+=0.06*t
                    p.z+=random.uniform(-jag,jag*0.3)
                row.append(bm.verts.new(p))
            grid.append(row)
        for i in range(rows-1):
            for j in range(ncol-1): bm.faces.new((grid[i][j],grid[i][j+1],grid[i+1][j+1],grid[i+1][j]))
    panel(0,N,4,0.002,jag=0.012,ncol=N//2+1)
    spec=[(-4.6,1.6,6,'R',0.008),(2.4,7.6,5,'point',0.005),(8.4,13.6,6,'L',0.008),(14.4,19.6,5,'point',0.005),(20.4,25.6,6,'R',0.008),
          (26.4,31.6,5,'point',0.005),(32.4,37.6,6,'L',0.008),(38.4,42.6,5,'point',0.005)]
    for k0,k1,rows,shape,ex in spec: panel(k0-0.5,k1+0.5,rows,ex,shape=shape,ncol=5,shrink=0.07)
    bmesh.ops.remove_doubles(bm,verts=bm.verts[:],dist=1e-5)
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bm.normal_update()
    # orienter chaque ilot vers l'exterieur
    seen=set()
    for f0 in bm.faces:
        if f0 in seen: continue
        isl=[f0]; seen.add(f0); st=[f0]
        while st:
            f=st.pop()
            for e in f.edges:
                for g in e.link_faces:
                    if g not in seen: seen.add(g); isl.append(g); st.append(g)
        if sum(f.normal.dot(Vector((f.calc_center_median().x,f.calc_center_median().y+0.01,0))) for f in isl)<0: bmesh.ops.reverse_faces(bm,faces=isl)
    o=new_obj('JUPE'); bm.to_mesh(o.data); bm.free(); return o
OBST=['CORPS','TUNIQUE','BAUDRIER_A','BAUDRIER_B','CEINTURE','CEINTURE_B','JUPE','PANTALON']
def epauliere():
    import random
    bvh=bvh_of(OBST)
    T=[0,0.13,0.28,0.41,0.52,0.63,0.76,0.89,1.0]
    PY=[-0.178,-0.172,-0.150,-0.090,-0.015,0.060,0.118,0.140,0.146]
    PZ=[1.255,1.340,1.440,1.505,1.525,1.508,1.445,1.350,1.290]
    XI=[0.075,0.020,0.040,0.068,0.078,0.072,0.045,0.020,0.070]
    XO=[0.235,0.262,0.275,0.298,0.318,0.302,0.280,0.255,0.200]
    ZO=[-0.075,-0.03,-0.01,0.0,0.012,0.0,-0.01,-0.03,-0.07]
    def f(s,t):
        y=interp(T,PY,t); z=interp(T,PZ,t); xi=interp(T,XI,t); xo=interp(T,XO,t)
        return Vector((xi+(xo-xi)*s,y,z+interp(T,ZO,t)*s-0.075*max(0,s-0.55)**1.2*(1 if 0.3<t<0.75 else 0.2)))
    def plate(name,fn,ns,nt,thick,clear,bev=0.005,seed=1):
        random.seed(seed); o=grid_mesh(name,fn,ns,nt); push_out(o,bvh,clear,3)
        for v in o.data.vertices: v.co+=Vector((random.uniform(-1,1),random.uniform(-1,1),random.uniform(-1,1)))*0.004
        push_out(o,bvh,clear,1); solidify(o,thick,offset=1)
        m=o.modifiers.new('bev','BEVEL'); m.width=bev; m.segments=1; m.limit_method='ANGLE'; m.angle_limit=math.radians(50)
        bpy.ops.object.modifier_apply(modifier='bev'); return o
    plate('EPAULIERE',f,5,9,0.024,0.008)
    plate('EPAULIERE_B',lambda s,t:Vector((0.060+0.165*s+0.02*t,-0.176+0.004*s,1.345-0.135*t-0.035*s*(1-t))),3,4,0.016,0.004,seed=2)
    plate('EPAULIERE_C',lambda s,t:Vector((0.050+0.17*s,0.140,1.355-0.12*t-0.03*(1-s)*t)),3,4,0.016,0.004,seed=3)
    def k(s,t):
        y=-0.075+0.15*t; x=0.238+0.062*s; z=1.475-0.015*abs(t-0.5)*2-0.115*s-0.03*(abs(t-0.5)*2)*s
        return Vector((x+0.012*math.sin(t*math.pi),y,z))
    plate('EPAULIERE_D',k,4,5,0.014,0.008,seed=4)
def cape():
    import random
    bv2=bvh_of(OBST+['EPAULIERE_B','EPAULIERE_C'])
    def band(name,x0,x1,ztop,zbot,front,seed,cut=0.05,lean=0.0):
        random.seed(seed); sgn=-1 if front else 1; rows=6; zs=np.linspace(ztop,zbot,rows); need=[]
        for z in zs:
            best=None
            for x in np.linspace(x0,x1,5):
                hit=bv2.ray_cast(Vector((x,sgn*1.0,z)),Vector((0,-sgn,0)))
                if hit[0] is not None:
                    y=hit[0].y; best=y if best is None else (min(best,y) if front else max(best,y))
            need.append(best if best is not None else (need[-1] if need else sgn*0.15))
        need=np.array(need)+sgn*0.010
        a,b=np.linalg.lstsq(np.c_[zs,np.ones(rows)],need,rcond=None)[0]; yl=a*zs+b
        yl=yl+((need-yl).min() if front else (need-yl).max())
        bm=bmesh.new(); G=[]
        for i,z in enumerate(zs):
            u=i/(rows-1); xa=x0+lean*u; xb=x1+lean*u; za=zb=z
            if i==rows-1: za=z+random.uniform(0,cut); zb=z+random.uniform(0,cut)
            bow=0.006*math.sin(u*math.pi)
            G.append([bm.verts.new((xa,yl[i]+sgn*bow,za)),bm.verts.new(((xa+xb)/2,yl[i]+sgn*(bow+0.004),(za+zb)/2-random.uniform(0,0.02)*(i==rows-1))),bm.verts.new((xb,yl[i]+sgn*bow,zb))])
        for i in range(rows-1):
            for j in range(2): bm.faces.new((G[i][j],G[i][j+1],G[i+1][j+1],G[i+1][j]))
        bm.normal_update(); o=new_obj(name); bm.to_mesh(o.data); bm.free()
        if (o.data.polygons[0].normal.y*sgn)<0: o.data.flip_normals()
        solidify(o,0.009,offset=-1); return o
    band('CAPE_F1',0.035,0.125,1.40,0.93,True,1,lean=0.01); band('CAPE_F2',0.105,0.200,1.40,0.80,True,2,lean=0.015); band('CAPE_F3',0.185,0.270,1.40,0.71,True,3,lean=0.02)
    band('CAPE_B1',0.030,0.120,1.40,0.86,False,4,lean=0.01); band('CAPE_B2',0.100,0.195,1.40,0.72,False,5,lean=0.015); band('CAPE_B3',0.180,0.265,1.40,0.79,False,6,lean=0.02)

# ================================================================= assemblage
MATS=['peau','tunique','pantalon','jupe','cuir_brun','cuir_noir','botte','semelle','laiton','pierre','cape','bandage','cheveux','oeil']
def mat_of(name):
    n=name
    if n=='SKIN': return 'peau'
    if n.startswith('TUNIQUE'): return 'tunique'
    if n.startswith('PANTALON'): return 'pantalon'
    if n.startswith('JUPE'): return 'jupe'
    if n.startswith(('CEINTURE','BAUDRIER','SANGLE','BOTTE_SANGLE','BOTTE_REVERS')): return 'cuir_brun'
    if n.startswith(('BRASSARD','PLAQUE')): return 'cuir_noir'
    if n.startswith('SEMELLE'): return 'semelle'
    if n.startswith('BOTTE') and n!='BOTTE_HI': return 'botte'
    if n.startswith('BOUCLE'): return 'laiton'
    if n.startswith('EPAULIERE'): return 'pierre'
    if n.startswith('CAPE'): return 'cape'
    if n.startswith('BANDAGE'): return 'bandage'
    if n.startswith('CHEVEUX'): return 'cheveux'
    if n.startswith('OEIL'): return 'oeil'
    return None
def make_skin():
    """Peau visible: corps sans la bouche interne ni les faces cachees sous les coques."""
    body=obj('CORPS'); fs=face_sets(body)
    shells=['TUNIQUE','PANTALON','BRASSARD','BANDAGE_POIGNET','CHEVEUX_COQUE']
    bvh=bvh_of(shells)
    bm=bmesh.new(); bm.from_mesh(body.data); bm.faces.ensure_lookup_table(); bm.verts.ensure_lookup_table(); bm.normal_update()
    def covered(p,n):
        h=bvh.ray_cast(p+n*0.0005,n,0.05); return h[0] is not None
    vcov={v.index:covered(v.co,v.normal) for v in bm.verts}
    hidden=set()
    for f in bm.faces:
        c=f.calc_center_median()
        if c.z<0.34 or (0.37<c.z<1.03 and int(fs[f.index]) in (18,23,24,15,16)) or (all(vcov[v.index] for v in f.verts) and covered(c,f.normal)): hidden.add(f.index)
    # marge: une face cachee qui touche une face visible reste
    vis_v=set()
    for f in bm.faces:
        if f.index not in hidden: vis_v.update(v.index for v in f.verts)
    final=[f for f in bm.faces if f.index in hidden and not any(v.index in vis_v for v in f.verts) ]
    mouth=[f for f in bm.faces if int(fs[f.index]) in (7,8)]
    bmesh.ops.delete(bm,geom=list(set(final+mouth)),context='FACES')
    # refermer la bouche
    loops=[e for e in bm.edges if e.is_boundary and all(1.55<v.co.z<1.64 and abs(v.co.x)<0.06 and v.co.y<-0.05 for v in e.verts)]
    r=bmesh.ops.holes_fill(bm,edges=loops,sides=0)
    bmesh.ops.triangulate(bm,faces=[f for f in r['faces'] if len(f.verts)>4])
    bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
    # affiner le nez, les paupieres et les levres (un niveau), recale sur le corps haute definition
    hb=bvh_of(['CORPS_HI'])
    def near(c):
        if (c-Vector((0,-0.172,1.630))).length<0.030: return True
        return False
    fsel=[f for f in bm.faces if near(f.calc_center_median())]
    oldv=set(bm.verts)
    es=list({e for f in fsel for e in f.edges})
    bmesh.ops.subdivide_edges(bm,edges=es,cuts=1,use_grid_fill=True,smooth=0.0)
    bm.normal_update()
    print('nez: faces',len(fsel))
    for v in bm.verts:
        if v not in oldv:
            h=hb.find_nearest(v.co)
            if h[0] is not None and h[3]<0.006 and h[1].dot(v.normal)>0.3: v.co=h[0]
    bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>4])
    bm.normal_update()
    o=new_obj('SKIN'); bm.to_mesh(o.data); bm.free()
    for g in body.vertex_groups: o.vertex_groups.new(name=g.name)
    for p in o.data.polygons: p.use_smooth=True
    return o,len(mouth),len(final)
def make_eyes():
    for sd in ('L','R'):
        old=obj('OEIL_'+sd)
        if len(old.data.polygons)<200: continue
        co=np.zeros(len(old.data.vertices)*3); old.data.vertices.foreach_get('co',co); co=co.reshape(-1,3)
        c=(co.min(0)+co.max(0))/2; r=(co.max(0)-co.min(0)).mean()/2
        bm=bmesh.new(); bmesh.ops.create_uvsphere(bm,u_segments=12,v_segments=8,radius=r)
        rot=Matrix.Rotation(math.radians(90),4,'X')
        for v in bm.verts: v.co=(rot@v.co)+Vector(c)
        o=new_obj('OEIL_'+sd); bm.to_mesh(o.data); bm.free()
        for p in o.data.polygons: p.use_smooth=True

# ================================================================= rendus
def shot(name,eye,target,lens=60,res=(900,900),engine='BLENDER_WORKBENCH',ortho=None):
    sc=bpy.context.scene
    cam=bpy.data.objects.get('CAM')
    if cam is None:
        cam=bpy.data.objects.new('CAM',bpy.data.cameras.new('CAM')); sc.collection.objects.link(cam)
    sc.camera=cam; cam.location=Vector(eye)
    d=Vector(target)-Vector(eye); cam.rotation_euler=d.to_track_quat('-Z','Y').to_euler()
    cam.data.lens=lens; cam.data.clip_start=0.01; cam.data.clip_end=50
    if ortho: cam.data.type='ORTHO'; cam.data.ortho_scale=ortho
    else: cam.data.type='PERSP'
    sc.render.engine=engine; sc.render.resolution_x,sc.render.resolution_y=res; sc.render.resolution_percentage=100
    sc.render.image_settings.file_format='PNG'
    os.makedirs(W+r"\renders",exist_ok=True)
    sc.render.filepath=W+"\\renders\\"+name+".png"
    bpy.ops.render.render(write_still=True)
    return sc.render.filepath
def show_only(names=None,prefixes=None,hide=('CORPS','CORPS_HI','BOTTE_HI','TMP')):
    for o in bpy.context.scene.collection.objects:
        if o.type=='CAMERA': continue
        v=True
        if names is not None or prefixes is not None:
            v=(names is not None and o.name in names) or (prefixes is not None and o.name.startswith(tuple(prefixes)))
        if o.name.startswith(hide): v=False
        o.hide_viewport=not v; o.hide_render=not v

def cheveux(seed=5,K=5):
    import random
    YL=[-0.20,-0.135,-0.095,-0.06,-0.02,0.03,0.07,0.11]; ZL=[1.736,1.734,1.712,1.668,1.650,1.630,1.595,1.575]
    cap,_=shell('CHEVEUX_COQUE',lambda c,s,n: s==17 and c.z>interp(YL,ZL,c.y) and abs(c.x)<0.12, lambda co,n:0.005,smooth=1,rim=0.002,keep_rings=1)
    me=cap.data; random.seed(seed)
    cand=[(p.center.copy(),p.normal.copy()) for p in me.polygons if p.normal.dot(p.center-Vector((0,-0.02,1.68)))>0 and p.area>1e-5]
    P=np.array([c[0][:] for c in cand])
    def fps(n,start=0):
        d=np.full(len(cand),1e9); sel=[start]
        for _ in range(n-1):
            d=np.minimum(d,np.linalg.norm(P-P[sel[-1]],axis=1)); sel.append(int(d.argmax()))
        return sel
    crown=Vector((0.01,0.03,1.80)); g=Vector((0,0,-1)); bm=bmesh.new()
    def tuft(p,n,flow,L,w,lift,curl,flat=0.34):
        cps=[p-n*0.006]
        cps.append(cps[-1]+(n*lift+flow*0.45).normalized()*L*0.34)
        cps.append(cps[-1]+(flow*0.9+n*lift*0.35+g*curl*0.4).normalized()*L*0.33)
        cps.append(cps[-1]+(flow*0.8+g*curl+n*0.05).normalized()*L*0.33)
        def bez(u):
            a,b_,c,d_=cps; return a*(1-u)**3+b_*3*u*(1-u)**2+c*3*u*u*(1-u)+d_*u**3
        rings=[]
        for i in range(K):
            u=i/K; c=bez(u); t=(bez(u+0.02)-c).normalized()
            side=t.cross(n); side=side.normalized() if side.length>0.05 else n.cross(flow).normalized()
            up=side.cross(t).normalized(); ww=w*(1-0.8*u**1.4)*(0.8 if i==0 else 1); th=ww*flat
            rings.append([bm.verts.new(c+side*ww),bm.verts.new(c+up*th),bm.verts.new(c-side*ww),bm.verts.new(c-up*th*0.5)])
        tip=bm.verts.new(bez(1.0))
        for i in range(K-1):
            for k in range(4): bm.faces.new((rings[i][k],rings[i][(k+1)%4],rings[i+1][(k+1)%4],rings[i+1][k]))
        for k in range(4): bm.faces.new((rings[-1][k],rings[-1][(k+1)%4],tip))
        bm.faces.new(rings[0][::-1])
    def grow(idx,scale,liftk):
        for i in idx:
            p,n=cand[i]
            rad=(p-crown); rad=(rad-n*rad.dot(n)); rad=rad.normalized() if rad.length>1e-4 else Vector((0,-1,0))
            jit=Vector((random.uniform(-1,1),random.uniform(-1,1),random.uniform(-0.3,0.3)))*0.4
            front=p.y<-0.055 and p.z>1.715; top=p.z>1.765
            if front: flow=Vector((random.uniform(-0.35,0.35)+(0.25 if p.x>0 else -0.25),-1,-0.35))+jit*0.4; L=random.uniform(0.10,0.14); lift=0.6; curl=1.0
            elif top: flow=rad+jit+Vector((0.15,-0.3,0.15)); L=random.uniform(0.10,0.135); lift=1.15; curl=0.25
            else: flow=rad*0.55+g*0.6+jit*0.6; L=random.uniform(0.085,0.12); lift=0.75; curl=0.7
            flow=(flow-n*flow.dot(n)*0.6).normalized()
            tuft(p,n,flow,L*scale,random.uniform(0.034,0.046)*scale,lift*liftk,curl,flat=0.26)
    grow(fps(29,0),1.0,1.0); grow(fps(14,len(cand)//2),0.75,0.5)
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    h=new_obj('CHEVEUX_MECHES'); bm.to_mesh(h.data); bm.free(); return h
def decimer_oreilles(o,ratio=0.30):
    body=obj('CORPS'); fs=face_sets(body)
    from mathutils.kdtree import KDTree
    ev=set()
    for p in body.data.polygons:
        if int(fs[p.index]) in (2,3,4,5): ev.update(p.vertices)
    kd=KDTree(len(ev)); 
    for i,vi in enumerate(ev): kd.insert(body.data.vertices[vi].co,i)
    kd.balance()
    g=o.vertex_groups.get('ears') or o.vertex_groups.new(name='ears')
    idx=[v.index for v in o.data.vertices if kd.find(v.co)[2]<1e-5]
    g.add(idx,1.0,'REPLACE')
    act(o); m=o.modifiers.new('dec','DECIMATE'); m.ratio=ratio; m.vertex_group='ears'; m.use_collapse_triangulate=False
    bpy.ops.object.modifier_apply(modifier='dec'); o.vertex_groups.remove(o.vertex_groups['ears'])

def add_cape_bones():
    r=rig(); act(r); bpy.ops.object.mode_set(mode='EDIT'); eb=r.data.edit_bones; Ri=r.matrix_world.inverted()
    def mk(name,h,t,parent):
        if name in eb: eb.remove(eb[name])
        b=eb.new(name); b.head=Ri@Vector(h); b.tail=Ri@Vector(t); b.parent=eb[parent]; b.roll=0; return b
    mk('cape_front_1',(0.15,-0.20,1.36),(0.15,-0.20,1.08),'mixamorig:Spine2'); mk('cape_front_2',(0.15,-0.20,1.08),(0.15,-0.20,0.74),'cape_front_1')
    mk('cape_back_1',(0.15,0.17,1.36),(0.15,0.17,1.08),'mixamorig:Spine2'); mk('cape_back_2',(0.15,0.17,1.08),(0.15,0.17,0.74),'cape_back_1')
    bpy.ops.object.mode_set(mode='OBJECT')
BODY_UV=('SKIN','TUNIQUE','PANTALON','BRASSARD','BANDAGE_POIGNET','CHEVEUX_COQUE')
def pieces():
    return [o for o in bpy.context.scene.collection.objects if o.type=='MESH' and mat_of(o.name)]
def set_weights(o,W_):
    o.vertex_groups.clear()
    for n,w in W_.items(): o.vertex_groups.new(name=n).add(list(range(len(o.data.vertices))),w,'REPLACE')
def smoothstep(t): t=max(0.0,min(1.0,t)); return t*t*(3-2*t)
def assemble():
    add_cape_bones()
    body=obj('CORPS'); body.hide_viewport=False; body.hide_set(False)
    ps=pieces(); mats={}
    for m in MATS:
        mats[m]=bpy.data.materials.get('fv2_'+m) or bpy.data.materials.new('fv2_'+m)
    for o in ps:
        o.hide_viewport=False; o.hide_render=False; o.hide_set(False)
        n=o.name
        # --- poids
        if n in BODY_UV: pass
        elif n.startswith(('CHEVEUX','OEIL')): set_weights(o,{'mixamorig:Head':1.0})
        elif n=='EPAULIERE': set_weights(o,dict(EPAUL_W))
        elif n.startswith('EPAULIERE'): set_weights(o,{'mixamorig:LeftShoulder':0.7,'mixamorig:Spine2':0.3})
        elif n in RIGID_W: set_weights(o,dict(RIGID_W[n]))
        elif n.startswith('CAPE'):
            o.vertex_groups.clear(); fb='front' if n.startswith('CAPE_F') else 'back'
            g0=o.vertex_groups.new(name='mixamorig:Spine2'); g1=o.vertex_groups.new(name='cape_%s_1'%fb); g2=o.vertex_groups.new(name='cape_%s_2'%fb)
            for v in o.data.vertices:
                a=smoothstep((1.37-v.co.z)/0.09); b=smoothstep((1.14-v.co.z)/0.12)
                w0=1-a; w2=a*b; w1=a*(1-b)
                for g,w in ((g0,w0),(g1,w1),(g2,w2)):
                    if w>1e-4: g.add([v.index],w,'REPLACE')
        else:
            o.vertex_groups.clear(); act(o)
            m=o.modifiers.new('dt','DATA_TRANSFER'); m.object=body; m.use_vert_data=True; m.data_types_verts={'VGROUP_WEIGHTS'}; m.vert_mapping='POLYINTERP_NEAREST'
            bpy.ops.object.datalayout_transfer(modifier='dt'); bpy.ops.object.modifier_apply(modifier='dt')
            if n.startswith(('BAUDRIER','CEINTURE')):
                for g in list(o.vertex_groups):
                    if 'Arm' in g.name or 'Hand' in g.name: o.vertex_groups.remove(g)
            if n.startswith('BOUCLE'):
                # rigide: moyenne des poids
                acc={}
                for v in o.data.vertices:
                    for g in v.groups: acc[g.group]=acc.get(g.group,0)+g.weight
                tot=sum(acc.values()); top=sorted(acc.items(),key=lambda x:-x[1])[:2]; t2=sum(w for _,w in top)
                names={o.vertex_groups[i].name:w/t2 for i,w in top}; set_weights(o,names)
        # --- UV
        me=o.data
        if n not in BODY_UV:
            while me.uv_layers: me.uv_layers.remove(me.uv_layers[0])
            me.uv_layers.new(name='UVMap'); act(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
            bpy.ops.uv.smart_project(angle_limit=math.radians(66),island_margin=0.02); bpy.ops.object.mode_set(mode='OBJECT')
        else:
            me.uv_layers[0].name='UVMap'
        # --- materiau
        me.materials.clear(); me.materials.append(mats[mat_of(n)])
        for p_ in me.polygons: p_.use_smooth=True
        if 'piece' in me.attributes: me.attributes.remove(me.attributes['piece'])
        at=me.attributes.new('piece','INT','FACE'); at.data.foreach_set('value',[MATS.index(mat_of(n))+(100 if n.startswith(('CEINTURE','BAUDRIER','SANGLE','BOTTE_','BRASSARD_BLOC','PLAQUE','BANDAGE_TIBIA','TUNIQUE_COL','BOUCLE')) else 0)]*len(me.polygons))
        # nettoyer les attributs de sculpture
        for a in ('.sculpt_face_set','.sculpt_mask'):
            if a in me.attributes: me.attributes.remove(me.attributes[a])
    # --- copie et fusion
    bpy.ops.object.select_all(action='DESELECT'); dup=[]
    for o in ps:
        d=o.copy(); d.data=o.data.copy(); bpy.context.scene.collection.objects.link(d); dup.append(d); d.select_set(True)
    if 'Fantassin' in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects['Fantassin'])
    bpy.context.view_layer.objects.active=dup[0]; bpy.ops.object.join(); f=bpy.context.view_layer.objects.active; f.name='Fantassin'; f.data.name='Fantassin'
    # groupes: limiter a 4, normaliser
    act(f); bpy.ops.object.vertex_group_limit_total(group_select_mode='ALL',limit=4); bpy.ops.object.vertex_group_normalize_all(group_select_mode='ALL',lock_active=False)
    for m in list(f.modifiers): f.modifiers.remove(m)
    f.parent=rig(); f.matrix_parent_inverse=rig().matrix_world.inverted()
    am=f.modifiers.new('Armature','ARMATURE'); am.object=rig()
    for o in ps: o.hide_viewport=True; o.hide_render=True
    body.hide_viewport=True; body.hide_render=True
    return f

def pack_uv(f=None):
    f=f or obj('Fantassin'); me=f.data; act(f)
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.select_all(action='SELECT'); bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode='OBJECT')
    # priorites de densite: tete x1.7, mains x1.25, semelles x0.5, coque cheveux x0.6
    uv=me.uv_layers.active.data
    mi={m.name:i for i,m in enumerate(me.materials)}
    import bmesh as _bm
    bm=_bm.new(); bm.from_mesh(me); L=bm.loops.layers.uv.active; bm.faces.ensure_lookup_table()
    # ilots UV par propagation
    seen=set()
    def key(l): return (round(l[L].uv.x,6),round(l[L].uv.y,6))
    for f0 in bm.faces:
        if f0 in seen: continue
        isl=[f0]; seen.add(f0); st=[f0]
        while st:
            fa=st.pop()
            for l in fa.loops:
                for l2 in l.edge.link_loops:
                    fb=l2.face
                    if fb in seen: continue
                    # meme arete UV ?
                    if key(l)==key(l2.link_loop_next) and key(l.link_loop_next)==key(l2):
                        seen.add(fb); isl.append(fb); st.append(fb)
        c=sum((fa.calc_center_median() for fa in isl),Vector())/len(isl); m=me.materials[isl[0].material_index].name
        k=1.0
        if m=='fv2_peau': k=2.3 if c.z>1.52 else (1.25 if c.z<1.0 else 1.0)
        elif m=='fv2_semelle': k=0.5
        elif m=='fv2_cheveux' and len(isl)>60: k=0.6
        elif m=='fv2_oeil': k=2.6
        elif m in('fv2_pierre','fv2_cape'): k=1.15
        if k!=1.0:
            us=[l[L].uv for fa in isl for l in fa.loops]; cu=sum((u.copy() for u in us),Vector((0,0)))/len(us)
            for fa in isl:
                for l in fa.loops: l[L].uv=cu+(l[L].uv-cu)*k
    bm.to_mesh(me); bm.free()
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True,margin=0.0025,margin_method='FRACTION',shape_method='CONCAVE')
    bpy.ops.object.mode_set(mode='OBJECT')
    # taux de remplissage
    a=0.0
    for p_ in me.polygons:
        us=[me.uv_layers.active.data[i].uv for i in p_.loop_indices]
        for i in range(1,len(us)-1): a+=abs((us[i]-us[0]).cross(us[i+1]-us[0]))/2
    return a

# ================================================================= cuissons
RES=2048
def bake_setup():
    sc=bpy.context.scene; sc.render.engine='CYCLES'
    try:
        pr=bpy.context.preferences.addons['cycles'].preferences
        for t in ('OPTIX','CUDA','HIP','ONEAPI'):
            try:
                pr.compute_device_type=t; pr.get_devices()
                if any(d.type==t for d in pr.devices):
                    for d in pr.devices: d.use=True
                    sc.cycles.device='GPU'; break
            except Exception: pass
    except Exception as e: print('gpu?',e)
    sc.cycles.samples=48; sc.render.bake.margin=0; sc.render.bake.use_clear=True
    return sc.cycles.device
def bake_img(name,fl=True):
    im=bpy.data.images.get(name)
    if im and (im.size[0]!=RES): bpy.data.images.remove(im); im=None
    if im is None: im=bpy.data.images.new(name,RES,RES,alpha=True,float_buffer=fl)
    im.colorspace_settings.name='Non-Color'; im.generated_color=(0,0,0,0); return im
def mat_nodes(mode,im):
    """mode: 'pos' | 'mid' | 'plain'. Prepare chaque materiau fv2_ pour la cuisson vers im."""
    for i,m in enumerate(MATS):
        mat=bpy.data.materials['fv2_'+m]; mat.use_nodes=True; nt=mat.node_tree; nt.nodes.clear()
        out=nt.nodes.new('ShaderNodeOutputMaterial'); tex=nt.nodes.new('ShaderNodeTexImage'); tex.image=im; nt.nodes.active=tex
        if mode in('pos','mid','pos0'):
            em=nt.nodes.new('ShaderNodeEmission'); nt.links.new(em.outputs[0],out.inputs[0])
            if mode=='pos':
                g=nt.nodes.new('ShaderNodeNewGeometry'); nt.links.new(g.outputs['Position'],em.inputs[0])
            elif mode=='pos0':
                g=nt.nodes.new('ShaderNodeAttribute'); g.attribute_name='pos0'; nt.links.new(g.outputs['Vector'],em.inputs[0])
            else: em.inputs[0].default_value=((i+1)/32.0,0,0,1)
        else:
            b=nt.nodes.new('ShaderNodeBsdfDiffuse'); nt.links.new(b.outputs[0],out.inputs[0])
def bake(kind,name,hi=None,pose_fn=None,**kw):
    bpy.context.scene.render.engine='CYCLES'
    f=obj('Fantassin'); im=bake_img(name)
    mat_nodes({'POS':'pos','MID':'mid','POS0':'pos0'}.get(kind,'plain'),im)
    reset_pose()
    if pose_fn: pose_fn()
    act(f)
    if hi:
        h=obj(hi); h.hide_viewport=False; h.hide_render=False; h.hide_set(False); h.select_set(True)
    t={'AOHI':'AO','POS':'EMIT','POS0':'EMIT','MID':'EMIT','AO':'AO','NOBJ':'NORMAL','NTAN':'NORMAL'}[kind]
    args=dict(type=t,margin=0,use_clear=True)
    if kind=='NOBJ': args.update(normal_space='OBJECT')
    if kind=='NTAN': args.update(normal_space='TANGENT',use_selected_to_active=True,cage_extrusion=0.012,max_ray_distance=0.03)
    if kind=='AOHI': args.update(use_selected_to_active=True,cage_extrusion=0.012,max_ray_distance=0.03)
    args.update(kw)
    r=bpy.ops.object.bake(**args)
    if hi: h.hide_viewport=True; h.hide_render=True
    a=np.zeros(RES*RES*4,dtype=np.float32); im.pixels.foreach_get(a); a=a.reshape(RES,RES,4)
    os.makedirs(W+r"\bakes",exist_ok=True); np.save(W+"\\bakes\\"+name+".npy",a)
    return a

# ================================================================= textures finales
def paint_params():
    """Reperes du visage et du bras dans les coordonnees d'origine (celles de l'attribut pos0)."""
    body=obj('CORPS'); fs=face_sets(body); me0=bpy.data.meshes.get('CORPS_0') or body.data
    zs=[]
    for pl in body.data.polygons:
        if int(fs[pl.index]) in (7,8): zs+= [me0.vertices[i].co.z for i in pl.vertices if me0.vertices[i].co.y<-0.155]
    e=bpy.data.meshes.get('OEIL_L_0') or obj('OEIL_L').data; co=np.array([v.co[:] for v in e.vertices]); c=(co.min(0)+co.max(0))/2; r=float((co.max(0)-co.min(0)).mean()/2)
    arm=[(-0.182,0.005,1.428),(-0.310,0.001,1.148),(-0.396,-0.067,0.928),(-0.455,-0.125,0.80)]
    L=sum((Vector(a)-Vector(b)).length for a,b in zip(arm[:-1],arm[1:]))
    return dict(lip_z=float(np.mean(zs)) if zs else 1.594, eye=(abs(float(c[0])),float(c[1]),float(c[2]),r), arm_R=arm, arm_len=L)
def save_png(name,arr,srgb):
    h,w=arr.shape[:2]; im=bpy.data.images.get(name)
    if im: bpy.data.images.remove(im)
    im=bpy.data.images.new(name,w,h,alpha=False,float_buffer=False)
    im.colorspace_settings.name='sRGB' if srgb else 'Non-Color'
    a=np.ones((h,w,4),dtype=np.float32); a[...,:3]=arr[...,:3]; im.pixels.foreach_set(a.ravel())
    os.makedirs(W+r"\livraison",exist_ok=True)
    im.filepath_raw=W+"\\livraison\\"+name+".png"; im.file_format='PNG'; im.save(); return im
def final_material(T,name='Fantassin'):
    mat=bpy.data.materials.get(name) or bpy.data.materials.new(name); mat.use_nodes=True; nt=mat.node_tree; nt.nodes.clear()
    out=nt.nodes.new('ShaderNodeOutputMaterial'); b=nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0],out.inputs[0])
    def tex(im,x): 
        n=nt.nodes.new('ShaderNodeTexImage'); n.image=im; n.location=(-700,x); return n
    ta=tex(T['albedo'],300); nt.links.new(ta.outputs[0],b.inputs['Base Color'])
    to=tex(T['orm'],0); sep=nt.nodes.new('ShaderNodeSeparateColor'); nt.links.new(to.outputs[0],sep.inputs[0])
    nt.links.new(sep.outputs[1],b.inputs['Roughness']); nt.links.new(sep.outputs[2],b.inputs['Metallic'])
    tn=tex(T['normal'],-300); nm=nt.nodes.new('ShaderNodeNormalMap'); nt.links.new(tn.outputs[0],nm.inputs['Color']); nt.links.new(nm.outputs[0],b.inputs['Normal'])
    te=tex(T['emission'],-600); nt.links.new(te.outputs[0],b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value=2.0
    g=bpy.data.node_groups.get('glTF Material Output')
    if g is None:
        g=bpy.data.node_groups.new('glTF Material Output','ShaderNodeTree'); g.interface.new_socket('Occlusion',in_out='INPUT',socket_type='NodeSocketFloat')
    gn=nt.nodes.new('ShaderNodeGroup'); gn.node_tree=g; nt.links.new(sep.outputs[0],gn.inputs[0])
    mat.use_backface_culling=False
    return mat
def texture(name='Fantassin',prefix='chr_fantassin_v3'):
    import importlib, peinture3 as peinture; importlib.reload(peinture)
    R_=peinture.paint3(paint_params())
    T={k:save_png('%s_%s'%(prefix,k),R_[k],k=='albedo') for k in ('albedo','normal','orm','emission')}
    mat=final_material(T,name); f=obj(name)
    f.data.materials.clear(); f.data.materials.append(mat)
    for p_ in f.data.polygons: p_.material_index=0
    return R_

def studio():
    sc=bpy.context.scene
    w=sc.world or bpy.data.worlds.new('W'); sc.world=w; w.use_nodes=True
    bg=[n for n in w.node_tree.nodes if n.type=='BACKGROUND'][0]; bg.inputs[0].default_value=(0.13,0.135,0.15,1); bg.inputs[1].default_value=1.0
    def light(name,typ,loc,energy,color=(1,1,1),size=2.0,target=(0,0,1.0)):
        o=bpy.data.objects.get(name)
        if o is None:
            o=bpy.data.objects.new(name,bpy.data.lights.new(name,typ)); sc.collection.objects.link(o)
        o.location=loc; o.data.energy=energy; o.data.color=color
        if typ=='AREA': o.data.size=size
        o.rotation_euler=(Vector(target)-Vector(loc)).to_track_quat('-Z','Y').to_euler(); return o
    light('L_key','AREA',(2.2,-3.5,3.2),330,(1.0,0.96,0.90),2.5)
    light('L_fill','AREA',(-3.0,-2.5,1.6),110,(0.80,0.88,1.0),3.0)
    light('L_rim','AREA',(-1.5,3.2,2.8),300,(0.75,0.92,1.0),2.0)
    light('L_rim2','AREA',(2.5,3.0,1.2),140,(0.9,0.95,1.0),2.0)
    sc.view_settings.view_transform='Standard'; sc.view_settings.look='None'
    try:
        sc.eevee.taa_render_samples=48; sc.eevee.use_gtao=True
    except Exception: pass
    sc.render.film_transparent=False
def vue(name,az,dist=4.6,h=0.95,lens=70,res=(900,1300),elev=6,engine='BLENDER_EEVEE_NEXT',target=None):
    a=math.radians(az); t=Vector(target) if target else Vector((0,0,h))
    eye=t+Vector((math.sin(a)*dist*math.cos(math.radians(elev)),-math.cos(a)*dist*math.cos(math.radians(elev)),dist*math.sin(math.radians(elev))))
    return shot(name,eye,t,lens=lens,res=res,engine=engine)
def montage(name,files,cols=None,bg=(40,42,46)):
    """Assemble des PNG en une planche (numpy + images Blender)."""
    ims=[]
    for f in files:
        im=bpy.data.images.load(f,check_existing=False); w,h=im.size; a=np.zeros(w*h*4,dtype=np.float32); im.pixels.foreach_get(a); ims.append(a.reshape(h,w,4)); bpy.data.images.remove(im)
    cols=cols or len(ims); rows=(len(ims)+cols-1)//cols; H=max(i.shape[0] for i in ims); Wd=max(i.shape[1] for i in ims)
    out=np.ones((rows*H,cols*Wd,4),dtype=np.float32); out[...,:3]=np.array(bg)/255.0
    for k,i in enumerate(ims):
        r=rows-1-k//cols; c=k%cols; y0=r*H+(H-i.shape[0])//2; x0=c*Wd+(Wd-i.shape[1])//2; out[y0:y0+i.shape[0],x0:x0+i.shape[1]]=i
    im=bpy.data.images.new('montage',out.shape[1],out.shape[0],alpha=False); im.pixels.foreach_set(out.ravel())
    path=W+"\\renders\\"+name+".png"; im.filepath_raw=path; im.file_format='PNG'; im.save(); bpy.data.images.remove(im); return path

def rebuild(tex=True):
    show_only(); obj('CORPS').hide_viewport=False; reset_pose()
    build_outfit(); epauliere(); cape(); cheveux(); make_skin()
    f=assemble(); print('UV',round(pack_uv(f),3))
    if 'Fantassin_ID' in bpy.data.meshes: bpy.data.meshes.remove(bpy.data.meshes['Fantassin_ID'])
    show_only(names={'Fantassin'})
    for k,n in (('POS','bk_pos'),('MID','bk_mid'),('AO','bk_ao'),('NOBJ','bk_nobj')): bake(k,n)
    bake('NTAN','bk_ntan',hi='CORPS_HI'); show_only(names={'Fantassin'})
    if tex: texture()
    return f
LIGHTS={'L_key','L_fill','L_rim','L_rim2'}

def hp(name):
    r=rig(); return r.matrix_world@r.pose.bones['mixamorig:'+name].head
def hand_frame(side):
    """Repere de la main: d (auriculaire->index), f (poignet->doigts), n (normale de paume, vers l'interieur de la main)."""
    I,Pk,Mi,H=hp(side+'HandIndex1'),hp(side+'HandPinky1'),hp(side+'HandMiddle1'),hp(side+'Hand')
    d=(I-Pk).normalized(); f=(Mi-H); f=(f-d*f.dot(d)).normalized(); n=d.cross(f).normalized()
    tip=hp(side+'HandMiddle4')-Mi
    if n.dot(tip)<0: n=-n      # les doigts au repos sont deja un peu replies vers la paume
    return d,f,n,(I+Pk)/2
def fist(side,amount=1.0,thumb=True):
    d,f,n,c=hand_frame(side)
    for fg,k in (('Index',1.0),('Middle',1.0),('Ring',1.0),('Pinky',1.0)):
        for i,deg in ((1,62),(2,88),(3,58)):
            nm=side+'Hand%s%d'%(fg,i); nx=side+'Hand%s%d'%(fg,i+1)
            a=hp(nx)-hp(nm); sgn=1 if d.cross(a).dot(n)>0 else -1
            rot(nm,d,sgn*deg*amount*k)
    if thumb:
        a=hp(side+'HandThumb2')-hp(side+'HandThumb1'); ax=f; sgn=1 if ax.cross(a).dot(n)>0 else -1
        rot(side+'HandThumb1',f,sgn*22*amount); 
        for i,deg in ((2,30),(3,48)):
            nm=side+'HandThumb%d'%i; a=hp(side+'HandThumb%d'%(i+1))-hp(nm); ax=n.cross(a).normalized(); 
            ax2=d; sgn=1 if ax2.cross(a).dot(n)>0 else -1
            rot(nm,ax2,sgn*deg*amount)
def armes():
    """Epee (enfant de RightHand) et Lames (enfant de Spine2): memes noeuds que chr_fantassin_anim.glb."""
    reset_pose(); r=rig()
    for n in ('Epee','Lames'):
        o=bpy.data.objects.get(n)
        if o and o.users_collection and o.users_collection[0].name=='REF_JEU': o.name='REF_'+n
        o=bpy.data.objects.get(n)
        if o: bpy.data.objects.remove(o)
    d,f,n,c=hand_frame('Right')
    G=c+n*0.030-f*0.012
    Z=d; X=(f-Z*f.dot(Z)).normalized(); Y=Z.cross(X)
    M=Matrix((X,Y,Z)).transposed().to_4x4(); M.translation=G+Z*0.215
    e=bpy.data.objects.new('Epee',bpy.data.objects['REF_Epee'].data); bpy.context.scene.collection.objects.link(e)
    e.parent=r; e.parent_type='BONE'; e.parent_bone='mixamorig:RightHand'; bpy.context.view_layer.update(); e.matrix_world=M
    l=bpy.data.objects.new('Lames',bpy.data.objects['REF_Lames'].data); bpy.context.scene.collection.objects.link(l)
    l.parent=r; l.parent_type='BONE'; l.parent_bone='mixamorig:Spine2'; bpy.context.view_layer.update()
    l.matrix_world=Matrix.Translation((-0.024,0.022,0.0))
    return e,l
POSES['garde']=[('RightArm',(0,1,0),-12),('RightForeArm',(1,0,0),38),('LeftArm',(0,1,0),8),('LeftForeArm',(1,0,0),14)]
VISIBLE={'Fantassin','Epee','Lames'}|LIGHTS

def cheveux_v3_abandonne(seed=5,K=6,n1=34,n2=14):
    """Meches couchees sur le crane, en epis depuis le sommet (tourbillon), pointes relevees."""
    import random
    YL=[-0.20,-0.135,-0.075,-0.02,0.03,0.07,0.11]; ZL=[1.750,1.748,1.715,1.690,1.640,1.595,1.575]
    cap,_=shell('CHEVEUX_COQUE',lambda c,s,n: s==17 and c.z>interp(YL,ZL,c.y) and abs(c.x)<0.12, lambda co,n:0.006,smooth=1,rim=0.002,keep_rings=1)
    me=cap.data; random.seed(seed); bv=bvh_of([cap])
    cand=[(p.center.copy(),p.normal.copy()) for p in me.polygons if p.normal.dot(p.center-Vector((0,-0.02,1.68)))>0 and p.area>1e-5]
    P=np.array([c[0][:] for c in cand])
    def fps(n,start=0):
        d=np.full(len(cand),1e9); sel=[start]
        for _ in range(n-1):
            d=np.minimum(d,np.linalg.norm(P-P[sel[-1]],axis=1)); sel.append(int(d.argmax()))
        return sel
    crown=Vector((0.012,0.035,1.80)); g=Vector((0,0,-1)); bm=bmesh.new()
    def lock(p,n,L,w,vol,flick):
        rad=p-crown; rad=rad-n*rad.dot(n)
        if rad.length<0.02: rad=Vector((random.uniform(-1,1),-1,0))
        rad.normalize(); swirl=math.radians(28+random.uniform(-24,24))
        d=(Matrix.Rotation(swirl,3,n)@rad).normalized()
        pts=[p-n*0.004]; nrm=[n.copy()]; cur=p.copy(); step=L/K; free=False
        for i in range(1,K+1):
            u=i/K; cur=cur+d*step
            hit=bv.find_nearest(cur)
            if not free and hit[0] is not None and (hit[0]-cur).length<0.022:
                nn=hit[1] if hit[1].dot(cur-Vector((0,-0.02,1.68)))>0 else -hit[1]
                base=hit[0]; d=(d-nn*d.dot(nn)).normalized(); cur=base.copy()
            else:
                free=True; nn=nrm[-1]; d=(d*0.75+g*0.22+nn*0.10).normalized(); base=cur
            h=0.006+vol*math.sin(u*math.pi*0.85)+flick*max(0.0,u-0.6)**1.5*2.5
            pts.append(base+nn*h); nrm.append(nn.copy())
        rings=[]
        for i in range(K):
            u=i/K; t=(pts[i+1]-pts[i]).normalized(); side=t.cross(nrm[i]); side=side.normalized() if side.length>0.05 else Vector((1,0,0))
            up=side.cross(t).normalized()
            if up.dot(nrm[i])<0: up=-up
            ww=w*(0.72 if i==0 else 1.0)*(1-0.82*u**1.6); th=ww*0.30
            rings.append([bm.verts.new(pts[i]+side*ww),bm.verts.new(pts[i]+up*th),bm.verts.new(pts[i]-side*ww),bm.verts.new(pts[i]-up*th*0.35)])
        tip=bm.verts.new(pts[K])
        for i in range(K-1):
            for k in range(4): bm.faces.new((rings[i][k],rings[i][(k+1)%4],rings[i+1][(k+1)%4],rings[i+1][k]))
        for k in range(4): bm.faces.new((rings[-1][k],rings[-1][(k+1)%4],tip))
        bm.faces.new(rings[0][::-1])
    for i in fps(n1,0):
        p,n=cand[i]; front=p.y<-0.05 and p.z>1.70
        lock(p,n,random.uniform(0.105,0.15)*(0.85 if front else 1.0),random.uniform(0.030,0.042),random.uniform(0.014,0.026),random.uniform(0.012,0.03))
    for i in fps(n2,len(cand)//3):
        p,n=cand[i]; lock(p,n,random.uniform(0.07,0.10),random.uniform(0.022,0.03),random.uniform(0.028,0.04),random.uniform(0.02,0.04))
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    h=new_obj('CHEVEUX_MECHES'); bm.to_mesh(h.data); bm.free(); return h

POSES.update({
 'bras_leves':[('LeftArm',(0,1,0),-150),('RightArm',(0,1,0),150)],
 'bras_avant':[('LeftArm',(1,0,0),-85),('RightArm',(1,0,0),-85)],
 'accroupi':[('LeftUpLeg',(1,0,0),-100),('RightUpLeg',(1,0,0),-100),('LeftLeg',(1,0,0),130),('RightLeg',(1,0,0),130),('LeftFoot',(1,0,0),-25),('RightFoot',(1,0,0),-25)],
 'fente':[('LeftUpLeg',(1,0,0),-75),('LeftLeg',(1,0,0),85),('RightUpLeg',(1,0,0),35),('RightLeg',(1,0,0),35),('Spine',(1,0,0),-8)],
 'torsion':[('Spine',(0,0,1),22),('Spine1',(0,0,1),22),('Spine2',(0,0,1),22),('Neck',(0,0,1),-25),('Head',(0,0,1),-20)],
 'coudes':[('LeftForeArm',(1,0,0),-145),('RightForeArm',(1,0,0),-145)],
 'poings':[('LeftArm',(1,0,0),-40),('RightArm',(1,0,0),-40),('LeftForeArm',(1,0,0),-60),('RightForeArm',(1,0,0),-60)],
})
def pose(name):
    set_pose(POSES[name])
    if name=='poings': fist('Left'); fist('Right')
    if name=='garde': fist('Right')
def deformed():
    f=obj('Fantassin'); dg=bpy.context.evaluated_depsgraph_get(); ev=f.evaluated_get(dg); me=ev.to_mesh()
    V=np.array([(ev.matrix_world@v.co)[:] for v in me.vertices]); F=[list(p_.vertices) for p_ in me.polygons]
    pc=np.zeros(len(me.polygons),dtype=np.int32); me.attributes['piece'].data.foreach_get('value',pc)
    Nv=np.array([(ev.matrix_world.to_3x3()@v.normal)[:] for v in me.vertices]); ev.to_mesh_clear(); return V,F,pc,Nv
def penetration(tol=0.003):
    """Sommets des accessoires rigides (epauliere, cape, sangles, bottes) enfonces de plus de tol dans la couche corps (peau, tunique, pantalon)."""
    from mathutils.bvhtree import BVHTree
    V,F,pc,Nv=deformed(); base=[MATS.index(m) for m in ('peau','tunique','pantalon')]
    fb=[f for f,c in zip(F,pc) if c in base]; bv=BVHTree.FromPolygons([Vector(v) for v in V],fb)
    acc=set(); grp={}
    for f,c in zip(F,pc):
        if c not in base and MATS[c%100] not in ('cheveux','oeil','jupe','bandage'):
            for i in f: grp[i]=MATS[c%100]+('+' if c>=100 else '')
    out={}; worst=0
    for i,g in grp.items():
        pt,nr,fi,d=bv.find_nearest(Vector(V[i]))
        if pt is None: continue
        sd=(Vector(V[i])-pt).dot(nr)
        if sd<-tol: out[g]=out.get(g,0)+1; worst=min(worst,sd)
    return out,round(worst,4),len(grp)

def pose_T():
    """Pose de repos du jeu (bras en croix), orientations calculees depuis chr_fantassin_anim.glb."""
    reset_pose(); P,OB,OT,D=orientations(); r=rig(); Ri=r.matrix_world.inverted()
    for s_ in ('Left','Right'):
        for b in ('Arm','ForeArm','Hand'):
            pb=r.pose.bones['mixamorig:'+s_+b]; h=(r.matrix_world@pb.matrix).translation.copy()
            M=OT[s_+b].to_4x4(); M.translation=h; pb.matrix=Ri@M; bpy.context.view_layer.update()
def export_glb(path):
    pose_T()
    bpy.ops.object.select_all(action='DESELECT')
    for n in ('Fantassin_Rig','Fantassin','Cheveux','Epee','Lames'):
        o=obj(n); o.hide_viewport=False; o.hide_set(False); o.select_set(True)
    bpy.context.view_layer.objects.active=rig()
    bpy.ops.export_scene.gltf(filepath=path,export_format='GLB',use_selection=True,export_apply=False,export_yup=True,
        export_animations=False,export_skins=True,export_rest_position_armature=False,export_def_bones=False,
        export_tangents=True,export_image_format='AUTO',export_materials='EXPORT',export_extras=False,export_all_influences=False)
    reset_pose(); return os.path.getsize(path)

# ================================================================= v3 : silhouette contre la planche
SPX=423.0; IMW=820; IMH=819; YFEET=781
def to_px(V,back=False):
    x=V[:,0]*(-1 if back else 1)*SPX+IMW/2; y=YFEET-V[:,2]*SPX; return np.c_[x,y]
def raster(P,F,depth=None):
    m=np.zeros((IMH,IMW),bool)
    for f in F:
        for k in range(1,len(f)-1):
            a,b,c=P[f[0]],P[f[k]],P[f[k+1]]
            x0=int(max(0,math.floor(min(a[0],b[0],c[0])))); x1=int(min(IMW-1,math.ceil(max(a[0],b[0],c[0]))))
            y0=int(max(0,math.floor(min(a[1],b[1],c[1])))); y1=int(min(IMH-1,math.ceil(max(a[1],b[1],c[1]))))
            if x1<x0 or y1<y0: continue
            xs,ys=np.meshgrid(np.arange(x0,x1+1)+0.5,np.arange(y0,y1+1)+0.5)
            d=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
            if abs(d)<1e-9: continue
            l1=((b[1]-c[1])*(xs-c[0])+(c[0]-b[0])*(ys-c[1]))/d; l2=((c[1]-a[1])*(xs-c[0])+(a[0]-c[0])*(ys-c[1]))/d; l3=1-l1-l2
            m[y0:y1+1,x0:x1+1]|=(l1>=-0.02)&(l2>=-0.02)&(l3>=-0.02)
    return m
def ref_mask(back=False,nett=False):
    M=np.load(W+r"\ref\masks%s.npy"%('_nett' if nett else '')); ax=1231 if back else 444
    return M[:,ax-IMW//2:ax+IMW//2]==(2 if back else 1)
def sil(back=False,body_only=False,extra=('Lames','Cheveux')):
    pose_planche(); V,F,pc,Nv=deformed()
    if body_only:
        bad=[MATS.index(m) for m in ('pierre','cape')]; F=[f for f,c in zip(F,pc) if c%100 not in bad]
    m=raster(to_px(V,back),F)
    if True:
        for n in (extra if not body_only else ('Cheveux',)):
            o=obj(n); Vw=np.array([(o.matrix_world@v.co)[:] for v in o.data.vertices]); m|=raster(to_px(Vw,back),[list(p.vertices) for p in o.data.polygons])
    reset_pose(); return m
def iou(a,b): return float((a&b).sum())/float((a|b).sum())
def profil(m,t,rows=None):
    rows=rows or (list(range(20,140,15))+list(range(140,240,12))+list(range(240,790,30)))
    out=[]
    for y in rows:
        def ext(r):
            i=np.where(r)[0]; return (int(i.min())-IMW//2,int(i.max())-IMW//2) if len(i) else (0,0)
        a=ext(m[y]); b=ext(t[y]); out.append('%d m%d:%d r%d:%d'%(y,a[0],a[1],b[0],b[1]))
    return ' | '.join(out)

# ================================================================= v3 : proportions de la planche
PANT_BAG=0.020
WARP_ON=True
WP=dict(shoulder=0.016,head_x=0.92,head=0.84,neck=0.035,leg_deg=3.7,boot=1.06,
        kz=[0.84,0.92,1.00,1.07,1.137,1.21,1.28,1.33,1.42],kx=[0.95,0.86,0.88,0.95,0.92,0.90,0.80,0.80,1.0])
def _ss(a,b,x):
    t=np.clip((x-a)/(b-a),0,1); return t*t*(3-2*t)
def warp(P):
    P=np.array(P,dtype=float).copy(); x,y,z=P[:,0].copy(),P[:,1].copy(),P[:,2].copy()
    leg=(z<0.93)&((np.abs(x)<0.33)|(z<0.55)); sx=np.sign(x)
    # pieds droits (la base a les pointes ouvertes)
    a=math.radians(-14.0)*(1-_ss(0.08,0.20,z)); dx=np.abs(x)-0.181; dy=y-0.058
    x=np.where(leg,sx*(0.181+dx*np.cos(a)-dy*np.sin(a)),x); y=np.where(leg,0.058+dx*np.sin(a)+dy*np.cos(a),y)
    # cuisses plus fines
    axx=np.interp(z,[0.488,0.945],[0.146,0.098]); w=_ss(0.40,0.52,z)*(1-_ss(0.80,0.90,z))*leg
    x=np.where(leg,sx*(axx+(np.abs(x)-axx)*(1-0.07*w)),x)
    # bottes et tibias plus fins
    axx=np.interp(z,[0.085,0.488],[0.181,0.146]); axy=np.interp(z,[0.085,0.488],[0.058,0.020]); w=_ss(0.45,0.36,z)*leg
    x=np.where(leg,sx*(axx+(np.abs(x)-axx)*(1-(1-WP['boot'])*w)),x); y=np.where(leg,axy+(y-axy)*(1-(1-WP['boot'])*0.7*w),y)
    # mains a la taille de la planche
    hand=(np.abs(x)>0.33)&(z<0.97)&(z>0.55); t=(np.abs(x)-0.396)*0.34+(y+0.067)*(-0.27)+(z-0.928)*(-0.90); w=_ss(-0.02,0.03,t)*hand; f=1-0.10*w
    x=np.where(hand,sx*(0.396+(np.abs(x)-0.396)*f),x); y=np.where(hand,-0.067+(y+0.067)*f,y); z=np.where(hand,0.928+(z-0.928)*f,z)
    # jambes ramenees sous les hanches
    th=math.radians(WP['leg_deg']); w=_ss(0.93,0.80,z)*leg; dx=np.abs(x)-0.098; dz=z-0.945
    rx=0.098+dx*math.cos(th)+dz*math.sin(th); rz=0.945-dx*math.sin(th)+dz*math.cos(th)
    nx=np.abs(x)*(1-w)+rx*w; nz=z*(1-w)+rz*w; nx=np.where(leg&(z<0.80),np.maximum(nx,0.003),nx)
    x=np.where(leg,sx*nx,x); z=np.where(leg,nz,z)
    z=np.where(leg,z+0.945*(1-math.cos(th))*w,z)       # garder les semelles au sol
    # buste affine
    k=np.interp(z,WP['kz'],WP['kx']); w=(1-_ss(0.200,0.215,np.abs(x)))*(z>0.84)
    x=x*(1-(1-k)*w); y=-0.02+(y+0.02)*(1-(1-k**0.6)*w)
    # epaules et bras plus bas, cou plus fin
    arm=(np.abs(x)>0.215)&(z<1.40); d=WP['shoulder']*np.where(arm,1.0,_ss(1.10,1.40,z))*(1-_ss(1.47,1.54,z)); z=z-d
    w=_ss(1.44,1.49,z)*(1-_ss(1.56,1.60,z))*(np.abs(x)<0.12); x=x*(1-0.16*w); y=-0.005+(y+0.005)*(1-0.12*w)
    # tete plus petite, cou plus long
    w=_ss(1.47,1.54,z)*(np.abs(x)<0.2); piv=np.array([0,-0.01,1.50]); f=1-(1-WP['head'])*w
    x=piv[0]+(x-piv[0])*f*(1-(1-WP['head_x'])*w); y=piv[1]+(y-piv[1])*f; z=piv[2]+(z-piv[2])*f+WP['neck']*w
    return np.c_[x,y,z]
def warp_obj(o,keep0=True):
    me=o.data; co=np.zeros(len(me.vertices)*3); me.vertices.foreach_get('co',co)
    if keep0:
        if 'pos0' in me.attributes: me.attributes.remove(me.attributes['pos0'])
        me.attributes.new('pos0','FLOAT_VECTOR','POINT').data.foreach_set('vector',co)
    me.vertices.foreach_set('co',warp(co.reshape(-1,3)).ravel()); me.update()
def backup0():
    for n in ('CORPS','CORPS_HI'):
        if n+'_0' not in bpy.data.meshes:
            m=obj(n).data.copy(); m.name=n+'_0'; m.use_fake_user=True
def restore0():
    for n in ('CORPS','CORPS_HI','OEIL_L','OEIL_R'):
        if n+'_0' in bpy.data.meshes:
            a=bpy.data.meshes[n+'_0']; co=np.zeros(len(a.vertices)*3); a.vertices.foreach_get('co',co); obj(n).data.vertices.foreach_set('co',co); obj(n).data.update()
def update_rig():
    P,OB,OT,D=orientations(); r=rig(); r.hide_viewport=False; r.hide_set(False); reset_pose(); act(r); bpy.ops.object.mode_set(mode='EDIT'); Ri=r.matrix_world.inverted()
    for n,p_ in HIER:
        eb=r.data.edit_bones['mixamorig:'+n]; L=(P[CHILD[n]]-P[n]).length if n in CHILD else (0.03 if 'Hand' in n else 0.08)
        eb.head=(0,0,0); eb.tail=(0,L,0); M=OB[n].to_4x4(); M.translation=P[n]; eb.matrix=Ri@M
    bpy.ops.object.mode_set(mode='OBJECT')
def build3():
    """Pieces dans les coordonnees d'origine, puis mise aux proportions de la planche (warp), puis assemblage."""
    global WARP_ON
    backup0(); restore0(); show_only(); obj('CORPS').hide_viewport=False; obj('CORPS_HI').hide_viewport=False
    WARP_ON=False; update_rig(); reset_pose()
    build_outfit(); epauliere(); cape(); cheveux(); make_skin(); hair_cards()
    if 'CHEVEUX_MECHES' in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects['CHEVEUX_MECHES'])
    for o in pieces()+[obj('CORPS'),obj('CORPS_HI'),obj('HAIRCARDS')]:
        if o.name in('OEIL_L','OEIL_R') and o.name+'_0' not in bpy.data.meshes:
            m=o.data.copy(); m.name=o.name+'_0'; m.use_fake_user=True
        warp_obj(o)
    WARP_ON=True; update_rig()
    f=assemble(); u=pack_uv(f); armes(); clean_weapons(); attach_hair(); return f,u
def fit_report():
    out={}
    for nm,back,nett,bo in (('corps_face',False,True,True),('corps_dos',True,True,True),('face',False,False,False),('dos',True,False,False)):
        m=sil(back=back,body_only=bo); r=ref_mask(back=back,nett=nett); out[nm]=(round(iou(m,r),3),m,r)
    return out

def epauliere():
    """Grande dalle anguleuse (planche) : du cou jusqu'au-dessus du bras, pointe vers le bas devant, eclats au bord."""
    import random
    bvh=bvh_of(OBST)
    T=[0,0.10,0.24,0.38,0.50,0.62,0.76,0.90,1.0]
    PY=[-0.205,-0.200,-0.170,-0.100,-0.015,0.070,0.135,0.165,0.170]
    PZ=[1.300,1.360,1.455,1.530,1.560,1.535,1.465,1.375,1.320]
    XI=[0.110,0.045,0.040,0.060,0.070,0.065,0.045,0.040,0.100]
    XO=[0.230,0.300,0.330,0.350,0.362,0.355,0.335,0.300,0.240]
    DZ=[-0.050,-0.085,-0.095,-0.100,-0.100,-0.100,-0.095,-0.085,-0.050]
    def f(s,t):
        y=interp(T,PY,t); z=interp(T,PZ,t); xi=interp(T,XI,t); xo=interp(T,XO,t)
        return Vector((xi+(xo-xi)*s,y,z+interp(T,DZ,t)*s**1.15))
    def plate(name,fn,ns,nt,thick,clear,bev=0.004,seed=1,jag=0.012):
        random.seed(seed); o=grid_mesh(name,fn,ns,nt); push_out(o,bvh,clear,3)
        for i,v in enumerate(o.data.vertices):
            edge=(i//nt in (0,ns-1)) or (i%nt in (0,nt-1))
            a=jag if edge else 0.005
            v.co+=Vector((random.uniform(-1,1)*a,random.uniform(-1,1)*a*0.5,random.uniform(-1,1)*a))
        push_out(o,bvh,clear,2); solidify(o,thick,offset=1)
        m=o.modifiers.new('bev','BEVEL'); m.width=bev; m.segments=2; m.limit_method='ANGLE'; m.angle_limit=math.radians(40)
        bpy.ops.object.modifier_apply(modifier='bev'); return o
    plate('EPAULIERE',f,7,11,0.026,0.020,seed=3)
    plate('EPAULIERE_B',lambda s,t:Vector((0.075+0.19*s+0.03*t,-0.203+0.006*s,1.37-0.11*t-0.05*abs(s-0.45)*t*2)),4,4,0.016,0.004,seed=2,jag=0.008)
    plate('EPAULIERE_C',lambda s,t:Vector((0.070+0.20*s,0.168,1.385-0.10*t-0.04*abs(s-0.5)*t*2)),4,4,0.016,0.004,seed=5,jag=0.008)
    for n in ('EPAULIERE_D',):
        if n in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[n])
CAPE_SPEC=[('CAPE_F1',0.045,0.130,0.84,True,1),('CAPE_F2',0.110,0.200,0.775,True,2),('CAPE_F3',0.180,0.265,0.74,True,3),
           ('CAPE_B1',0.050,0.150,0.80,False,4),('CAPE_B2',0.130,0.235,0.76,False,5),('CAPE_B3',0.215,0.310,0.74,False,6)]
def cape():
    import random
    bv2=bvh_of(OBST+['EPAULIERE_B','EPAULIERE_C'])
    def band(name,x0,x1,ztop,zbot,front,seed,cut=0.045,lean=0.0):
        random.seed(seed); sgn=-1 if front else 1; rows=7; zs=np.linspace(ztop,zbot,rows); need=[]
        for z in zs:
            best=None
            for x in np.linspace(x0,x1,5):
                hit=bv2.ray_cast(Vector((x,sgn*1.0,z)),Vector((0,-sgn,0)))
                if hit[0] is not None:
                    y=hit[0].y; best=y if best is None else (min(best,y) if front else max(best,y))
            need.append(best if best is not None else sgn*0.12)
        need=np.array(need)+sgn*0.014
        a,b=np.linalg.lstsq(np.c_[zs,np.ones(rows)],need,rcond=None)[0]; yl=a*zs+b
        yl=yl+((need-yl).min() if front else (need-yl).max())
        bm=bmesh.new(); G=[]; nc=4
        for i,z in enumerate(zs):
            u=i/(rows-1); row=[]
            for j in range(nc):
                t=j/(nc-1); x=x0+(x1-x0)*t+lean*u; zz=z
                if i==rows-1: zz=z+cut*(t if seed%2 else 1-t)+random.uniform(-0.012,0.012)
                row.append(bm.verts.new((x,yl[i]+sgn*(0.004*math.sin(t*math.pi)),zz)))
            G.append(row)
        for i in range(rows-1):
            for j in range(nc-1): bm.faces.new((G[i][j],G[i][j+1],G[i+1][j+1],G[i+1][j]))
        bm.normal_update(); o=new_obj(name); bm.to_mesh(o.data); bm.free()
        if (o.data.polygons[0].normal.y*sgn)<0: o.data.flip_normals()
        solidify(o,0.010,offset=-1)
        m=o.modifiers.new('bev','BEVEL'); m.width=0.0025; m.segments=1; m.limit_method='ANGLE'; m.angle_limit=math.radians(60); act(o); bpy.ops.object.modifier_apply(modifier='bev')
        return o
    for n,x0,x1,zb,fr,sd in CAPE_SPEC: band(n,x0,x1,1.41,zb,fr,sd,lean=0.085)
def pose_planche():
    """Pose de la planche : repos du jeu (bras en croix) + paumes vers l'avant, clavicules un peu relevees, bras gauche un peu en arriere."""
    pose_T()
    rot('LeftArm',(0,0,1),22)
    for s_,sg in (('Left',1),('Right',-1)):
        d=bone_dir(s_+'ForeArm'); rot(s_+'ForeArm',d,-45*sg); d=bone_dir(s_+'Hand'); rot(s_+'Hand',d,-45*sg)

def overlay(name='ov',keys=('corps_face','face','dos')):
    R_=fit_report()
    def ov(m,r):
        o=np.zeros(m.shape+(4,),np.float32); o[...,3]=1; o[...,0]=m&~r; o[...,1]=m&r; o[...,2]=r&~m; return o
    img=np.concatenate([ov(R_[k][1],R_[k][2]) for k in keys],axis=1)[::-1]
    im=bpy.data.images.new('ov',img.shape[1],img.shape[0]); im.pixels.foreach_set(img.ravel()); os.makedirs(W+r"\renders",exist_ok=True)
    im.filepath_raw=W+"\\renders\\"+name+".png"; im.file_format='PNG'; im.save(); bpy.data.images.remove(im)
    return {k:v[0] for k,v in R_.items()}

def zbuffer(V,F,back=False):
    """Profondeur de la surface la plus proche de la camera (face: y minimal ; dos: -y minimal), en metres."""
    P=to_px(V,back); D=(-V[:,1] if back else V[:,1]); Z=np.full((IMH,IMW),1e9,dtype=np.float32)
    for f in F:
        for k in range(1,len(f)-1):
            i0,i1,i2=f[0],f[k],f[k+1]; a,b,c=P[i0],P[i1],P[i2]
            x0=int(max(0,math.floor(min(a[0],b[0],c[0])))); x1=int(min(IMW-1,math.ceil(max(a[0],b[0],c[0]))))
            y0=int(max(0,math.floor(min(a[1],b[1],c[1])))); y1=int(min(IMH-1,math.ceil(max(a[1],b[1],c[1]))))
            if x1<x0 or y1<y0: continue
            d=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
            if abs(d)<1e-9: continue
            xs,ys=np.meshgrid(np.arange(x0,x1+1)+0.5,np.arange(y0,y1+1)+0.5)
            l1=((b[1]-c[1])*(xs-c[0])+(c[0]-b[0])*(ys-c[1]))/d; l2=((c[1]-a[1])*(xs-c[0])+(a[0]-c[0])*(ys-c[1]))/d; l3=1-l1-l2
            ins=(l1>=-0.05)&(l2>=-0.05)&(l3>=-0.05); dep=np.where(ins,l1*D[i0]+l2*D[i1]+l3*D[i2],1e9).astype(np.float32)
            Z[y0:y1+1,x0:x1+1]=np.minimum(Z[y0:y1+1,x0:x1+1],dep)
    return Z
def zbuffers():
    pose_planche(); V,F,pc,Nv=deformed(); bad=[MATS.index(m) for m in ('pierre','cape')]
    Fb=[f for f,c in zip(F,pc) if c%100 not in bad]
    o=obj('Lames'); Vl=np.array([(o.matrix_world@v.co)[:] for v in o.data.vertices]); Fl=[list(p.vertices) for p in o.data.polygons]
    out={}
    for back in (False,True):
        zf=zbuffer(V,F,back); zl=zbuffer(Vl,Fl,back); out['full_'+('b' if back else 'f')]=np.minimum(zf,zl); out['body_'+('b' if back else 'f')]=zbuffer(V,Fb,back)
    reset_pose(); np.savez(W+r"\bakes\zbuf.npz",**out); return out
def bakes3():
    show_only(names={'Fantassin'})
    bake('POS0','bk_pos'); bake('MID','bk_mid'); bake('AO','bk_ao'); bake('NOBJ','bk_nobj')
    bake('POS','bk_post',pose_fn=pose_planche); bake('NOBJ','bk_nort',pose_fn=pose_planche)
    bake('NTAN','bk_ntan',hi='CORPS_HI'); show_only(names={'Fantassin'}); reset_pose(); zbuffers()

# ================================================================= v3 : cheveux en cartes
HAIR=dict(n1=72,n2=40,n3=18,seed=3,len=(0.085,0.125),w=(0.040,0.056),segs=5)
def hair_texture(name,res=(1024,1024),seed=4):
    """Atlas RGBA de 4 touffes : brins a pointes separees (alpha), degrade racine-pointe, reflets."""
    rs=np.random.RandomState(seed); Wt,Ht=res; img=np.zeros((Ht,Wt,4),np.float32); cw=Wt//4
    vv=np.linspace(0,1,Ht)[:,None]; uu=(np.arange(cw)+0.5)/cw
    for c in range(4):
        a=np.zeros((Ht,cw)); shade=np.zeros((Ht,cw)); ns=rs.randint(11,16)
        for k in range(ns):
            x0=(k+0.5)/ns+rs.uniform(-0.03,0.03); drift=rs.uniform(-0.10,0.10); tip=rs.uniform(0.72,1.0) if k not in (ns//2,ns//2-1) else rs.uniform(0.93,1.0)
            wid=rs.uniform(0.06,0.10); br=rs.uniform(0.75,1.2)
            cx=x0+drift*vv**1.5+0.02*np.sin(vv*rs.uniform(4,9)+rs.uniform(0,6))
            wv=wid*np.clip(1-(vv/tip)**2.2,0,1)**0.6
            d=np.abs(uu[None,:]-cx); s_=np.clip(1-d/np.maximum(wv,1e-4),0,1)*(vv<tip)
            up=s_>a; shade=np.where(up,br*(0.75+0.25*np.clip(1-d/np.maximum(wv,1e-4),0,1)),shade); a=np.maximum(a,s_)
        a=np.where(vv<0.06,np.maximum(a,0.9),a)
        streak=0.85+0.3*rs.rand(1,cw).repeat(Ht,0); streak=(streak+np.roll(streak,1,1)+np.roll(streak,-1,1))/3
        base=np.array([0.085,0.055,0.042])[None,None,:]*(1-vv[:,:,None])+np.array([0.215,0.14,0.10])[None,None,:]*vv[:,:,None]
        hl=np.exp(-((vv-0.45)/0.12)**2)*0.10
        col=base*(shade*streak)[:,:,None]*(0.55+0.45*np.clip(vv*6,0,1))[:,:,None]+hl[:,:,None]*np.array([0.5,0.36,0.25])[None,None,:]*shade[:,:,None]
        img[:,c*cw:(c+1)*cw,:3]=np.clip(col,0,1); img[:,c*cw:(c+1)*cw,3]=np.clip(a*1.6,0,1)
    im=bpy.data.images.get(name)
    if im: bpy.data.images.remove(im)
    im=bpy.data.images.new(name,Wt,Ht,alpha=True); im.pixels.foreach_set(img[::-1].ravel())   # v=0 (racine) en haut de l'image
    os.makedirs(W+r"\livraison",exist_ok=True); im.filepath_raw=W+"\\livraison\\"+name+".png"; im.file_format='PNG'; im.save(); return im
def hair_material():
    im=hair_texture('chr_fantassin_v3_cheveux')
    mat=bpy.data.materials.get('Fantassin_cheveux') or bpy.data.materials.new('Fantassin_cheveux'); mat.use_nodes=True; nt=mat.node_tree; nt.nodes.clear()
    out=nt.nodes.new('ShaderNodeOutputMaterial'); b=nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0],out.inputs[0])
    t=nt.nodes.new('ShaderNodeTexImage'); t.image=im; nt.links.new(t.outputs['Color'],b.inputs['Base Color']); nt.links.new(t.outputs['Alpha'],b.inputs['Alpha'])
    b.inputs['Roughness'].default_value=0.7
    b.inputs['Specular IOR Level'].default_value=0.12
    mat.blend_method='CLIP'; mat.alpha_threshold=0.42; mat.use_backface_culling=False
    try: mat.surface_render_method='DITHERED'
    except Exception: pass
    return mat
def hair_cards():
    """Guides poses par script sur le crane (epi au sommet, meches en bataille, frange), convertis en cartes texturees."""
    import random
    H=HAIR; random.seed(H['seed']); cap=obj('CHEVEUX_COQUE'); bv=bvh_of([cap]); hc=Vector((0,-0.02,1.68)); crown=Vector((0.012,0.045,1.80)); g=Vector((0,0,-1))
    cand=[(p_.center.copy(),p_.normal.copy()) for p_ in cap.data.polygons if p_.normal.dot(p_.center-hc)>0 and p_.area>1e-5]
    P=np.array([c[0][:] for c in cand])
    def fps(n,start):
        d=np.full(len(cand),1e9); sel=[start]
        for _ in range(n-1):
            d=np.minimum(d,np.linalg.norm(P-P[sel[-1]],axis=1)); sel.append(int(d.argmax()))
        return sel
    bm=bmesh.new(); uvl=bm.loops.layers.uv.new('UVMap'); S=H['segs']
    def card(p,n,layer):
        rad=p-crown; rad=rad-n*rad.dot(n); rad=rad.normalized() if rad.length>0.015 else Vector((random.uniform(-1,1),-1,0)).normalized()
        d=(Matrix.Rotation(math.radians(30+random.uniform(-30,30)),3,n)@rad).normalized()
        front=p.y<-0.045 and p.z>1.70; side=abs(p.x)>0.06 and p.z<1.74; nape=p.y>0.03 and p.z<1.70
        L=random.uniform(*H['len'])*(1.0 if layer==0 else (0.85 if layer==1 else 0.7)); w=random.uniform(*H['w'])
        if front: d=(Vector((random.uniform(-0.5,0.5)+(0.25 if p.x>0 else -0.25),-1,-0.5))); d=(d-n*d.dot(n)).normalized(); L*=0.62
        if nape: L*=0.8
        stick=0.30 if layer==0 else (0.18 if layer==1 else 0.08)        # part du trajet collee au crane
        lift=(0.25,0.75,1.5)[layer]; pts=[p-n*0.004]; nrm=[n.copy()]; cur=p.copy(); step=L/S; dd=d.copy()
        for i in range(1,S+1):
            u=i/S; cur=cur+dd*step
            hit=bv.find_nearest(cur)
            nn=nrm[-1]
            if hit[0] is not None:
                h_n=hit[1] if hit[1].dot(hit[0]-hc)>0 else -hit[1]
                if u<=stick and (hit[0]-cur).length<0.03:
                    cur=hit[0]+h_n*(0.004+0.012*u*(layer+1)); nn=h_n; dd=(dd-nn*dd.dot(nn)).normalized()
                else:
                    out_=(cur-hc).normalized(); jit=Vector((random.uniform(-1,1),random.uniform(-1,1),random.uniform(-1,1)))*0.22
                    grav=0.55 if (side or nape or front) else 0.18
                    dd=(dd+out_*0.16*lift+g*grav*0.35+jit).normalized()
                    # ne pas rentrer dans le crane
                    sd=(cur-hit[0]).dot(h_n)
                    if sd<0.006: cur=cur+h_n*(0.006-sd)
            pts.append(cur.copy()); nrm.append(nn.copy())
        col=random.randint(0,3); rows=[]
        for i in range(S+1):
            u=i/S; t=(pts[min(i+1,S)]-pts[max(i-1,0)]).normalized(); sdv=t.cross(nrm[i]); sdv=sdv.normalized() if sdv.length>0.05 else Vector((1,0,0))
            up=sdv.cross(t).normalized()
            if up.dot(nrm[i])<0: up=-up
            ww=w*(0.8+0.25*math.sin(u*math.pi))*0.5; cup=ww*0.35
            rows.append([bm.verts.new(pts[i]-sdv*ww-up*cup*0.3),bm.verts.new(pts[i]+up*cup*0.7),bm.verts.new(pts[i]+sdv*ww-up*cup*0.3)])
        for i in range(S):
            for j in range(2):
                f=bm.faces.new((rows[i][j],rows[i][j+1],rows[i+1][j+1],rows[i+1][j]))
                for l,(jj,ii) in zip(f.loops,((j,i),(j+1,i),(j+1,i+1),(j,i+1))):
                    l[uvl].uv=((col+0.04+0.92*jj/2)/4.0, 1.0-(0.02+0.97*ii/S))
    for i in fps(H['n1'],0): card(*cand[i],0)
    for i in fps(H['n2'],len(cand)//3): card(*cand[i],1)
    top=[k for k,(c,n) in enumerate(cand) if c.z>1.74 or (c.y<-0.05 and c.z>1.70)]
    for k in random.sample(top,min(H['n3'],len(top))): card(*cand[k],2)
    bm.normal_update(); o=new_obj('HAIRCARDS'); bm.to_mesh(o.data); bm.free()
    for p_ in o.data.polygons: p_.use_smooth=True
    return o
def attach_hair():
    """Les cartes deviennent le noeud 'Cheveux' (maillage lie a la tete, materiau a decoupe alpha)."""
    src=obj('HAIRCARDS')
    if 'Cheveux' in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects['Cheveux'])
    o=src.copy(); o.data=src.data.copy(); o.name='Cheveux'; o.data.name='Cheveux'; bpy.context.scene.collection.objects.link(o)
    o.hide_viewport=False; o.hide_render=False
    set_weights(o,{'mixamorig:Head':1.0}); o.data.materials.clear(); o.data.materials.append(hair_material())
    o.parent=rig(); o.matrix_parent_inverse=rig().matrix_world.inverted(); m=o.modifiers.new('Armature','ARMATURE'); m.object=rig(); return o
VISIBLE=VISIBLE|{'Cheveux'}

def clean_weapons():
    """Epee et lames : plus de rouille ni de jaune tache ; acier sombre, laiton net, turquoise intact."""
    for n in ('Epee','Lames'):
        o=obj(n); mat=o.data.materials[0]
        if not mat.name.endswith('_v3'):
            mat=mat.copy(); mat.name=n+'_v3'; o.data.materials[0]=mat
        for nd in mat.node_tree.nodes:
            if nd.type!='TEX_IMAGE' or nd.image is None: continue
            im=nd.image; nm=im.name.lower()
            if 'emission' in nm or nm.endswith(('_n','_n.001')) or '_n.' in nm or im.name.endswith('_v3'): continue
            im2=im.copy(); im2.name=im.name.split('.')[0]+'_v3'; w,h=im2.size; a=np.zeros(w*h*4,dtype=np.float32); im.pixels.foreach_get(a); a=a.reshape(-1,4)
            r,g,b=a[:,0],a[:,1],a[:,2]; lum=(r+g+b)/3; sat=a[:,:3].max(1)-a[:,:3].min(1)
            teal=(g>r*1.1)&(b>r*1.1); warm=(r>=g)&(g>=b)
            brass=warm&(sat>0.20)&(lum>0.28)&(r>b*1.6)
            steel=(~teal)&(~brass)
            det=np.clip(0.55+0.9*(lum-lum[steel].mean() if steel.any() else 0),0.25,1.3)
            out=a.copy()
            out[steel,0]=0.30*det[steel]; out[steel,1]=0.32*det[steel]; out[steel,2]=0.36*det[steel]
            bl=np.clip(0.55+1.1*lum,0.5,1.35)
            out[brass,0]=0.74*bl[brass]; out[brass,1]=0.55*bl[brass]; out[brass,2]=0.25*bl[brass]
            im2.pixels.foreach_set(np.clip(out,0,1).ravel()); im2.pack(); nd.image=im2
        for nd in mat.node_tree.nodes:
            if nd.type=='BSDF_PRINCIPLED':
                if not nd.inputs['Metallic'].is_linked: nd.inputs['Metallic'].default_value=0.75
                if not nd.inputs['Roughness'].is_linked: nd.inputs['Roughness'].default_value=0.42

EPAUL_W={'mixamorig:Spine2':0.0,'mixamorig:LeftShoulder':0.65,'mixamorig:LeftArm':0.35}
def rot_raw(bone,axis,deg):
    r=rig(); pb=r.pose.bones[bone]; W_=r.matrix_world; M=W_@pb.matrix; h=M.translation.copy()
    pb.matrix=W_.inverted()@(Matrix.Translation(h)@Matrix.Rotation(math.radians(deg),4,Vector(axis))@Matrix.Translation(-h)@M); bpy.context.view_layer.update()
CAPE_POSE={'accroupi':(-85,80),'fente':(-85,80),'bras_avant':(-8,0),'torsion':(0,0)}
def pose(name):
    set_pose(POSES[name])
    if name=='poings': fist('Left'); fist('Right')
    if name=='garde': fist('Right')
    if name=='T': pose_T()
    if name in CAPE_POSE:      # ce que fera l'animation : la cape suit les cuisses grace a ses os
        a,b=CAPE_POSE[name]
        if a: rot_raw('cape_front_1',(1,0,0),a*0.6); rot_raw('cape_front_2',(1,0,0),a*0.4)
        if b: rot_raw('cape_back_1',(1,0,0),b*0.6); rot_raw('cape_back_2',(1,0,0),b*0.4)
TEST_POSES=('A','T','bras_leves','bras_avant','accroupi','fente','torsion','coudes','poings')
def tune_epauliere():
    """Choisit les poids de l'epauliere (buste / clavicule / bras) qui traversent le moins le corps dans les poses de bras."""
    global EPAUL_W
    f=obj('Fantassin'); pc=np.zeros(len(f.data.polygons),dtype=np.int32); f.data.attributes['piece'].data.foreach_get('value',pc)
    vs=sorted({v for p_,c in zip(f.data.polygons,pc) if c%100==MATS.index('pierre') for v in p_.vertices}); best=None
    names=('mixamorig:Spine2','mixamorig:LeftShoulder','mixamorig:LeftArm')
    for w in ((0,0.65,0.35),(0,0.8,0.2),(0,1,0),(0.3,0.6,0.1),(0.5,0.5,0),(0.3,0.5,0.2),(0.15,0.6,0.25),(0.7,0.3,0)):
        for g in list(f.vertex_groups):
            pass
        for n,x in zip(names,w):
            g=f.vertex_groups[n]; g.remove(vs)
            if x>0: g.add(vs,x,'REPLACE')
        tot=0; worst=0
        for pn in ('A','T','bras_leves','bras_avant','coudes'):
            pose(pn); o_,wd,_=penetration(); tot+=o_.get('pierre',0); worst=min(worst,wd if o_.get('pierre',0) else 0)
        if best is None or tot<best[0]: best=(tot,w)
    reset_pose(); w=best[1]; EPAUL_W=dict(zip(names,w))
    for n,x in zip(names,w):
        g=f.vertex_groups[n]; g.remove(vs)
        if x>0: g.add(vs,x,'REPLACE')
    return best
def hipoly_bake():
    """Haut-poly par deplacement : le bas-poly subdivise (x16) est deplace par la carte de hauteur, puis cuit (normales, occlusion) sur le bas-poly."""
    f=obj('Fantassin'); H=np.load(W+r"\bakes\hgt.npy")
    im=bpy.data.images.get('hgt_disp')
    if im: bpy.data.images.remove(im)
    im=bpy.data.images.new('hgt_disp',H.shape[1],H.shape[0],alpha=False,float_buffer=True); im.colorspace_settings.name='Non-Color'
    a=np.ones(H.shape+(4,),dtype=np.float32); a[...,0]=a[...,1]=a[...,2]=H*100.0+0.5; im.pixels.foreach_set(a.ravel())
    tex=bpy.data.textures.get('hgt_tex') or bpy.data.textures.new('hgt_tex','IMAGE'); tex.image=im; tex.extension='EXTEND'
    if 'Fantassin_HI' in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects['Fantassin_HI'])
    hi=f.copy(); hi.data=f.data.copy(); hi.name='Fantassin_HI'; bpy.context.scene.collection.objects.link(hi)
    for m in list(hi.modifiers): hi.modifiers.remove(m)
    hi.parent=None; hi.matrix_world.identity(); reset_pose(); act(hi)
    m=hi.modifiers.new('sub','SUBSURF'); m.subdivision_type='SIMPLE'; m.levels=2; m.render_levels=2
    d=hi.modifiers.new('disp','DISPLACE'); d.texture=tex; d.texture_coords='UV'; d.direction='NORMAL'; d.mid_level=0.5; d.strength=0.01
    bpy.ops.object.modifier_apply(modifier='sub'); bpy.ops.object.modifier_apply(modifier='disp')
    n=len(hi.data.polygons)
    nt=bake('NTAN','bk_ntan_hi',hi='Fantassin_HI'); ao=bake('AOHI','bk_ao_hi',hi='Fantassin_HI')
    bpy.data.objects.remove(hi); show_only(names={'Fantassin'}); return n
def texture(name='Fantassin',prefix='chr_fantassin_v3'):
    import importlib, peinture3 as peinture; importlib.reload(peinture)
    R_=peinture.paint3(paint_params()); cov=R_['cov']
    nhi=hipoly_bake()
    nh=np.load(W+r"\bakes\bk_ntan_hi.npy")[...,:3].astype(np.float64)*2-1; nb=np.load(W+r"\bakes\bk_ntan.npy")[...,:3].astype(np.float64)*2-1
    aoh=np.clip(np.load(W+r"\bakes\bk_ao_hi.npy")[...,0],0,1); mid=np.rint(np.load(W+r"\bakes\bk_mid.npy")[...,0]*32).astype(int)
    okh=np.abs(np.linalg.norm(nh,axis=2)-1)<0.25; skin=(mid==MATS.index('peau')+1)&(np.abs(np.linalg.norm(nb,axis=2)-1)<0.2)
    n=np.where(okh[...,None],nh,np.array([0,0,1.0])[None,None,:]).copy()
    n[skin,0]=n[skin,0]/np.maximum(n[skin,2],0.2)+nb[skin,0]/np.maximum(nb[skin,2],0.2); n[skin,1]=n[skin,1]/np.maximum(n[skin,2],0.2)+nb[skin,1]/np.maximum(nb[skin,2],0.2); n[skin,2]=1.0
    n/=np.linalg.norm(n,axis=2,keepdims=True); R_['normal']=peinture.pad_img(n*0.5+0.5,cov)
    orm=R_['orm'].copy(); orm[...,0]=np.where(cov,np.clip(orm[...,0]*(0.45+0.55*aoh),0,1),orm[...,0]); R_['orm']=peinture.pad_img(orm,cov)
    R_['stats']['haut_poly_faces']=nhi
    T={k:save_png('%s_%s'%(prefix,k),R_[k],k=='albedo') for k in ('albedo','normal','orm','emission')}
    mat=final_material(T,name); f=obj(name)
    f.data.materials.clear(); f.data.materials.append(mat)
    for p_ in f.data.polygons: p_.material_index=0
    return R_

def boucles():
    """Boucles et ferrures en laiton, posees sur les sangles (coordonnees d'origine, avant mise aux proportions)."""
    for o in list(bpy.data.objects):
        if o.name.startswith(('BOUCLE','TUNIQUE_COL')): bpy.data.objects.remove(o)
    bv=bvh_of(['CEINTURE','CEINTURE_B','BAUDRIER_A','BAUDRIER_B','TUNIQUE'])
    bq=bvh_of(['SANGLE_CUISSE1','SANGLE_CUISSE2','PLAQUE_CUISSE','BOTTE_SANGLE_L','BOTTE_SANGLE_R','BOTTE_SANGLE2_L','BOTTE_SANGLE2_R','BOTTE_REVERS_L','BOTTE_REVERS_R'])
    def buckle(name,x,z,sx,sz,th=0.006,src=bv,tilt=0.0,frame=True):
        hit=src.ray_cast(Vector((x,-1.0,z)),Vector((0,1,0)))
        if hit[0] is None: return
        p_,n=hit[0],hit[1]; X=Vector((1,0,0)); X=(X-n*X.dot(n)).normalized(); Zv=n.cross(X).normalized()
        if tilt: R_=Matrix.Rotation(math.radians(tilt),3,n); X=R_@X; Zv=R_@Zv
        o=box(name,p_+n*(th*0.5+0.001),X,Zv,n,sx,sz,th*0.5+0.002,bevel=0.0025)
        if frame:    # cadre : on creuse le centre (vraie boucle, pas une plaque)
            bm=bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table(); bm.normal_update()
            top=max(bm.faces,key=lambda f_:f_.normal.dot(n)*f_.calc_area())
            r=bmesh.ops.inset_region(bm,faces=[top],thickness=min(sx,sz)*0.42,depth=-th*0.75)
            bm.to_mesh(o.data); bm.free()
        return o
    buckle('BOUCLE_CEINTURE',-0.045,1.068,0.036,0.030,0.010)
    buckle('BOUCLE_CEINTURE_B',0.085,1.0,0.018,0.02,0.007)
    buckle('BOUCLE_BAUDRIER',0.0,1.275,0.024,0.024,0.008,tilt=45)
    buckle('BOUCLE_BAUDRIER2',-0.085,1.385,0.016,0.02,0.007,tilt=38)
    buckle('BOUCLE_BAUDRIER3',0.085,1.385,0.016,0.02,0.007,tilt=-38)
    for nm,x,z in (('BOUCLE_BOTTE_R',-0.158,0.265),('BOUCLE_BOTTE_L',0.158,0.265),('BOUCLE_BOTTE2_R',-0.172,0.165),('BOUCLE_BOTTE2_L',0.172,0.165),('BOUCLE_CUISSE',-0.14,0.715)):
        buckle(nm,x,z,0.016,0.017,0.007,src=bq)
def add_cape_bones():
    r=rig(); act(r); bpy.ops.object.mode_set(mode='EDIT'); eb=r.data.edit_bones; Ri=r.matrix_world.inverted()
    def mk(name,h,t,parent):
        if name in eb: eb.remove(eb[name])
        b=eb.new(name); b.head=Ri@Vector(h); b.tail=Ri@Vector(t); b.parent=eb[parent]; b.roll=0; return b
    mk('cape_front_1',(0.17,-0.20,1.36),(0.19,-0.20,1.08),'mixamorig:Spine2'); mk('cape_front_2',(0.19,-0.20,1.08),(0.22,-0.20,0.74),'cape_front_1')
    mk('cape_back_1',(0.17,0.17,1.36),(0.19,0.17,1.08),'mixamorig:Spine2'); mk('cape_back_2',(0.19,0.17,1.08),(0.22,0.17,0.74),'cape_back_1')
    sh=eb['mixamorig:LeftShoulder']; a=eb['mixamorig:LeftArm']
    if 'epauliere' in eb: eb.remove(eb['epauliere'])
    b=eb.new('epauliere'); b.head=sh.head.lerp(a.head,0.15)+Ri.to_3x3()@Vector((0,0,0.05)); b.tail=b.head+(a.head-sh.head).normalized()*0.14; b.parent=sh; b.roll=0
    bpy.ops.object.mode_set(mode='OBJECT')
EPAUL_W={'epauliere':1.0}
EPAUL_SUIVI=0.0     # part de l'elevation du bras reprise par l'os 'epauliere' (a brancher en phase 2)
def suivre_epauliere():
    """Ce que fera le jeu : l'os 'epauliere' reprend une part de la rotation du bras gauche (par rapport a la pose de liaison)."""
    r=rig(); pa=r.pose.bones['mixamorig:LeftArm']; q=pa.matrix_basis.to_quaternion()
    pe=r.pose.bones['epauliere']; qe=Quaternion().slerp(q,EPAUL_SUIVI)
    # meme axe monde : on convertit la rotation du bras (repere du bras) dans le repere de l'os epauliere
    Ra=pa.bone.matrix_local.to_3x3(); Re=pe.bone.matrix_local.to_3x3(); Mw=Ra@qe.to_matrix()@Ra.inverted()
    pe.matrix_basis=(Re.inverted()@Mw@Re).to_4x4(); bpy.context.view_layer.update()
_pose_old=pose
def pose(name,suivi=False):
    _pose_old(name)
    if suivi and EPAUL_SUIVI>0: suivre_epauliere()
