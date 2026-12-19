"""Validate the exported GLBs and sample the toe paths for contact shadows.

The baker emits dense, aligned 30Hz TRS keys. Reading them here means the
viewer follows the exported animation, even after editing a toe in Blender.
Run from this directory with Python 3, no Blender installation required.
"""
from pathlib import Path
import json
import math
import struct
import sys

CLIPS=['Watch','Scuttle','Sprint','Glare','Snap','Pounce','Dodge','Hit','Wither','Sprout',
       'Skewer','Shear','Focus','Bloom','Death','Burst']
TOES=['ForeLToe','ForeRToe','MidLToe','MidRToe','HindLToe','HindRToe']


def read(path):
    raw=path.read_bytes()
    magic,version,total,size,kind=struct.unpack_from('<4sIII4s',raw)
    assert magic==b'glTF' and version==2 and total==len(raw) and kind==b'JSON'
    glb=json.loads(raw[20:20+size])
    blob=memoryview(raw)[28+size:]
    def stream(index):
        a=glb['accessors'][index]
        view=glb['bufferViews'][a['bufferView']]
        assert a['componentType']==5126 and 'sparse' not in a and 'byteStride' not in view
        fmt='<'+{'SCALAR':'f','VEC3':'3f','VEC4':'4f'}[a['type']]
        pos=view.get('byteOffset',0)+a.get('byteOffset',0)
        return list(struct.iter_unpack(fmt,blob[pos:pos+a['count']*struct.calcsize(fmt)]))

    assert len(glb['meshes'])==len(glb['meshes'][0]['primitives'])==len(glb['skins'])==1
    prim=glb['meshes'][0]['primitives'][0]
    assert 'targets' not in prim and 'WEIGHTS_1' not in prim['attributes']
    for weights in stream(prim['attributes']['WEIGHTS_0']):
        assert abs(sum(weights)-1)<.0001 and min(weights)>=0
    nodes=glb['nodes']
    parents={kid:i for i,n in enumerate(nodes) for kid in n.get('children',[])}
    joints=glb['skins'][0]['joints']
    ids={nodes[i]['name']:i for i in joints}
    assert len(ids)==38
    tracks={}
    for anim in glb['animations']:
        name=anim['name']
        channels={}
        times=None
        for channel in anim['channels']:
            target=channel['target']
            sampler=anim['samplers'][channel['sampler']]
            assert sampler['interpolation']=='LINEAR'
            values=stream(sampler['output'])
            keys=stream(sampler['input'])
            if times is None:times=keys
            assert times==keys and len(keys)==len(values)
            assert all(math.isfinite(v) for key in values for v in key)
            channels[(target['node'],target['path'])]=values
        assert all(abs(t[0]-f/30)<1e-5 for f,t in enumerate(times))
        assert len(channels)==3*len(ids)
        tracks[name]=channels
    assert set(tracks)==set(CLIPS)
    for name in ('Watch','Scuttle','Sprint'):
        for k,values in tracks[name].items():
            assert math.dist(values[0],values[-1])<.0001, (name,k)
    for k,values in tracks['Wither'].items():
        assert math.dist(values[-1],tracks['Sprout'][k][0])<.0001,k
    for key,values in tracks['Death'].items():
        assert len(values)==46 and all(math.dist(v,values[-1])<.0001 for v in values[-7:]),key
    assert len(next(iter(tracks['Burst'].values())))==5
    print(path.stem,len(ids),'joints,',len(tracks),'clips,',glb['accessors'][prim['indices']]['count']//3,'triangles')
    return tracks,ids,parents


def contact(tracks,ids,parents,name):
    indices=[]
    frames=tracks[name]
    for f in range(len(next(iter(frames.values())))):
        frame=[]
        for toe in TOES:
            i=ids[toe]
            x,y,z=0,-.016,-.0123
            while (i,'translation') in frames:
                dx,dy,dz=frames[i,'translation'][f]
                q,r,s,w=frames[i,'rotation'][f]
                a,b,c=frames[i,'scale'][f]
                x,y,z=x*a,y*b,z*c
                u,v,t=2*(r*z-s*y),2*(s*x-q*z),2*(q*y-r*x)
                x,y,z=x+w*u+r*t-s*v+dx,y+w*v+s*u-q*t+dy,z+w*t+q*v-r*u+dz
                i=parents.get(i)
            frame.append((x,y,z))
        indices.append(frame)
    return indices


def main(target):
    ref=None
    for path in ('Briar','Ripsaw','Hoarfrost','Nightbloom'):
        model=read(Path('assets')/(path+'.glb'))
        paths=[contact(*model,name) for name in CLIPS]
        if ref is None:ref=paths
        assert ref==paths, 'Toe tracks must match across skins'
    lines=['// Generated from the shared skeleton by contacts.py.']
    for name,path in zip(CLIPS,ref):
        lines.append('static const fw_vec3_t toe'+name+'[][6]={')
        for f in path:
            lines.append('{'+','.join('{%.6ff,%.6ff,%.6ff}'%p for p in f)+'},')
        lines.append('};')
    lines.append('static const fw_vec3_t (*const toes[CLIPS])[6]={'+','.join('toe'+n for n in CLIPS)+'};')
    lines.append('static const int lastKey[CLIPS]={'+','.join(str(len(p)-1) for p in ref)+'};')
    Path(target).write_text('\n'.join(lines)+'\n')


if __name__=='__main__':main(sys.argv[1])
