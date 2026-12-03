#!/usr/bin/env python3
"""Lane B: ON-surface (flags==0) vert/bone census for Kyle + Reborn GLMs.
ON = mdxmSurfHierarchy_t.flags == 0 (mdx_format.h:62-63): flags&1 '*'-bolt
tag triangles (3 verts, never rendered), flags&2 '*_off' dismember caps
(OFF until the matching limb is severed). Both the renderer
(RenderSurfaces, tr_ghoul2.cpp) and the collision transform
(G2_TransformSurfaces, G2_misc.cpp) transform only flags==0 surfaces
(absent a game override). Reads Nate's own pk3s; workspace-only."""
import struct, zipfile
BASE="/home/hatch/workspace/user-data/jka/base"
def load(name):
    for pk in ("assets0.pk3","assets1.pk3"):
        z=zipfile.ZipFile(f"{BASE}/{pk}")
        if name in z.namelist(): return z.read(name)
    raise FileNotFoundError(name)
def parse(buf):
    (nb,nl,ofs_lods,ns,ofs_hier)=struct.unpack_from("<5I",buf,8+128+4) if False else (None,)*5
    anim_index,num_bones,num_lods,ofs_lods,num_surfaces,ofs_surf_hier,ofs_end=struct.unpack_from("<7I",buf,8+128)
    hier=[]; p=ofs_surf_hier
    for i in range(num_surfaces):
        name=buf[p:p+64].split(b"\0")[0].decode()
        flags,=struct.unpack_from("<I",buf,p+64)
        parent,numChildren=struct.unpack_from("<2i",buf,p+136)
        hier.append((name,flags)); p+=144+numChildren*4
    lods=[]; lod=ofs_lods
    for L in range(num_lods):
        lod_end,=struct.unpack_from("<i",buf,lod); sp=lod+4+num_surfaces*4; surfs=[]
        for s in range(num_surfaces):
            v=struct.unpack_from("<10i",buf,sp)
            bonerefs=struct.unpack_from(f"<{v[7]}i",buf,sp+v[8]) if L==0 else ()
            # mean weights LOD0
            mw=0
            if L==0:
                vb=sp+v[4]; tot=0
                for vi in range(v[3]):
                    packed,=struct.unpack_from("<I",buf,vb+vi*32+24); tot+=(packed>>30)+1
                mw=tot/v[3] if v[3] else 0
            surfs.append(dict(nv=v[3],nt=v[5],refs=set(bonerefs),mw=mw)); sp+=v[9]
        lods.append(surfs); lod+=lod_end
    return num_bones,num_lods,num_surfaces,hier,lods
for model in ("models/players/kyle/model.glm","models/players/reborn/model.glm"):
    nb,nl,ns,hier,lods=parse(load(model))
    on=[i for i,(n,f) in enumerate(hier) if f==0]
    bolt=[i for i,(n,f) in enumerate(hier) if f==1]; off=[i for i,(n,f) in enumerate(hier) if f&2]
    print(f"{model}: bones={nb} lods={nl} surfaces={ns} ON={len(on)} boltTags={len(bolt)} offCaps={len(off)}")
    for L in range(nl):
        print(f"  LOD{L}: ON verts={sum(lods[L][i]['nv'] for i in on)} tris={sum(lods[L][i]['nt'] for i in on)} | ALL verts={sum(s['nv'] for s in lods[L])}")
    refs=set().union(*[lods[0][i]['refs'] for i in on])
    wsum=sum(lods[0][i]['mw']*lods[0][i]['nv'] for i in on); vsum=sum(lods[0][i]['nv'] for i in on)
    print(f"  ON LOD0: distinct boneRefs referenced={len(refs)} of {nb} bones; meanWeights(ON)={wsum/vsum:.3f}")
    print(f"  ON surfaces: {[hier[i][0] for i in on]}")
