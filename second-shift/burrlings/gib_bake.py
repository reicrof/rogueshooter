"""Make renderer-independent glTF clips of the actual debris and spray."""
import json,struct,sys,subprocess
from pathlib import Path
from math import sqrt
from gib_shapes import BREEDS,load


def split(columns):
    scale=[sqrt(sum(c*c for c in ax)) for ax in columns]
    x,y,z=[[v/length for v in ax] for ax,length in zip(columns,scale)]
    # Quaternion extraction using the largest diagonal component, so a
    # half-turn of a fragment never encounters a near-zero denominator.
    q=[1+x[0]-y[1]-z[2],1-x[0]+y[1]-z[2],1-x[0]-y[1]+z[2],1+x[0]+y[1]+z[2]]
    i=q.index(max(q))
    a,b,c=y[0]+x[1],z[0]+x[2],z[1]+y[2]
    d,e,f=y[2]-z[1],z[0]-x[2],x[1]-y[0]
    row=[[q[0],a,b,d],[a,q[1],c,e],[b,c,q[2],f],[d,e,f,q[3]]][i]
    norm=sqrt(sum(k*k for k in row))
    return scale,[k/norm for k in row]


def bake(program,k,breed):
    data,blob=load(Path('assets/gibs')/(breed+'.glb'))
    # No helper nodes or meshes in the portable animation.
    visible=[n for n in data['nodes'] if 'mesh' in n and not n['name'].startswith('COL_')]
    used=sorted({n['mesh'] for n in visible})
    data['meshes']=[data['meshes'][i] for i in used]
    meshes={n['name']:used.index(n['mesh']) for n in visible}
    nodes=[]
    data['nodes']=nodes
    anim={'name':'Explosion','samplers':[],'channels':[]}
    data['animations']=[anim]
    def stream(values,kind):
        while len(blob)%4:blob.append(0)
        raw=struct.pack('<%df'%len(values),*values)
        data['bufferViews'].append(dict(buffer=0,byteOffset=len(blob),byteLength=len(raw)))
        blob.extend(raw)
        entry=dict(bufferView=len(data['bufferViews'])-1,componentType=5126,count=61,type=kind)
        if kind=='SCALAR':entry.update(min=[0],max=[2])
        data['accessors'].append(entry)
        return len(data['accessors'])-1
    times=stream([i/30 for i in range(61)],'SCALAR')
    trace=subprocess.check_output([program,str(k)],text=True).splitlines()
    count=int(trace.pop(0))
    assert len(trace)==61*count
    for idx in range(count):
        frames=[]
        for line in trace[idx::count]:
            mesh,visible,*coords=line.split()
            p=list(map(float,coords))
            frames.append((mesh,visible=='1',p))
        # Once a drop lands it switches to a different, flat mesh.
        for label in sorted({m for m,on,p in frames if on}):
            ns=[i for i,(m,on,p) in enumerate(frames) if on and m==label]
            tracks={'translation':[],'rotation':[],'scale':[]}
            for i in range(61):
                m,on,p=frames[min(max(ns[0],i),ns[-1])]
                sc,q=split((p[3:6],p[6:9],p[9:12]))
                if i and sum(a*b for a,b in zip(q,tracks['rotation'][-4:]))<0:q=[-x for x in q]
                tracks['rotation']+=q
                tracks['translation']+=p[:3]
                tracks['scale']+=sc if ns[0]<=i<=ns[-1] and (i or idx<9) else [.000001]*3
            node=dict(name=label if idx<9 else label+'_'+str(idx),mesh=meshes[label])
            for path,values in tracks.items():
                width=4 if path=='rotation' else 3
                node[path]=values[:width]
                sampler=dict(input=times,output=stream(values,'VEC'+str(width)),interpolation='LINEAR')
                anim['channels'].append(dict(sampler=len(anim['samplers']),target=dict(node=len(nodes),path=path)))
                anim['samplers'].append(sampler)
            nodes.append(node)
    data['scenes']=[dict(nodes=list(range(len(nodes))))]
    data['scene']=0
    data['buffers'][0]['byteLength']=len(blob)
    raw=json.dumps(data,separators=(',',':'),allow_nan=False).encode()
    raw+=b' '*(-len(raw)%4)
    header=struct.pack('<4sIII4s',b'glTF',2,28+len(raw)+len(blob),len(raw),b'JSON')
    out=Path('assets/explosions')/(breed+'.glb')
    out.parent.mkdir(exist_ok=True)
    out.write_bytes(header+raw+struct.pack('<I4s',len(blob),b'BIN\0')+blob)
    print(out,len(nodes),'animated nodes')


if __name__=='__main__':
    for k,name in enumerate(BREEDS):bake(sys.argv[1],k,name)
