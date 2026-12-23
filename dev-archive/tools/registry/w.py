import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from xcrdec import *
R,T,p=load(r'C:/NonSteam/the-darkness/game-files/Content/Registry/Sv.xcr')
top={name(r,T):r for r in R}
E=top['RPGTEMPLATES_EVAL']
def show(n,ind=0,maxd=2):
    print('  '*ind+name(n,T),'=',repr(value(n,T))[:150])
    if ind<maxd:
        for k in n.kids: show(k,ind+1,maxd)
if __name__=='__main__':
    import re
    if sys.argv[1]=='list':
        print([name(k,T) for k in E.kids])
    else:
        for k in E.kids:
            if re.fullmatch(sys.argv[1],name(k,T),re.I): show(k)
