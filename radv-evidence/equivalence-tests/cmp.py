import sys, numpy as np
a,b=(np.fromfile(f,'<u4') for f in sys.argv[1:3]); g=int(sys.argv[3]) if len(sys.argv)>3 else 1
fa,fb=a.view('<f4'),b.view('<f4'); both=np.isnan(fa)&np.isnan(fb); bad=(a!=b)&~both
print("n",a.size,"bit-different",bad.sum(),"nan",both.sum(),"distinct",np.unique(a).size, "max abs diff", np.nanmax(np.abs(fa[bad].astype('f8')-fb[bad])) if bad.any() else 0)
if bad.any(): i=np.nonzero(bad)[0]; print("groups",np.unique(i%g,return_counts=True)); print([(int(k),float(fa[k]),float(fb[k])) for k in i[:5]])
