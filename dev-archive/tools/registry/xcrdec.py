# reader of a compiled registry (.xcr), little-endian copy; layout read from sub_8276D1D8 / sub_8276CC98 / sub_82768358 / sub_827684E8
import struct,sys
sys.setrecursionlimit(20000)
class N: __slots__=('page','w','c','kids')
def load(path):
    d=open(path,'rb').read()
    # directory: 'XCR_LE' entry
    base=0x90
    p=base
    def u32():
        nonlocal p
        v=struct.unpack_from('<I',d,p)[0]; p+=4; return v
    np=u32(); pages=[(u32(),u32(),u32()) for _ in range(np)]
    nroot=u32(); p+=2*((nroot+1)&~1)
    blocks={}
    pend=[]
    def node():
        n=N(); n.page=u32(); n.w=u32(); n.c=u32() if n.w&1 else 0; n.kids=None
        kids(n); return n
    def kids(n):
        nonlocal p
        cnt=(n.c&0xffff)>>1 if n.w&1 else 0
        if cnt==0: n.kids=[]; return
        key=(n.page,n.c>>16)
        if key in blocks: n.kids=blocks[key]; return
        L=[]; blocks[key]=L; n.kids=L
        p+=2*((cnt+1)&~1)
        for i in range(cnt): L.append(node())
    roots=[node() for _ in range(nroot)]
    tab=[]
    for i in range(np):
        sz=u32(); tab.append(d[p:p+sz]); p+=sz
    return roots,tab,p
def cstr(b,o):
    e=b.find(b'\0',o); return b[o:e].decode('latin1')
def name(n,tab):
    return cstr(tab[n.page],((n.w&0xfffe)+1)*2)
def value(n,tab):
    t=tab[n.page]; o=(n.w>>16)*2
    H=struct.unpack_from('<H',t,o)[0]
    if H&1: return 'ANIM %04x'%H
    ty=(H>>1)&15; dim=((H>>5)&31)+1; di=struct.unpack_from('<H',t,o+2)[0]*2
    if ty==1:
        L=[cstr(t,struct.unpack_from('<H',t,di+2*i)[0]*4+2) for i in range(dim)]
        return L if dim>1 else L[0]
    if ty==5: v=struct.unpack_from('<%di'%dim,t,di); return v if dim>1 else v[0]
    if ty==6: v=struct.unpack_from('<%df'%dim,t,di); return v if dim>1 else v[0]
    return 'type%d dim%d idx %x'%(ty,dim,di)
if __name__=='__main__':
    R,T,p=load(sys.argv[1]); print('ok',len(R),[len(x) for x in T],hex(p))
    for r in R: print(name(r,T),'=',value(r,T),len(r.kids))
