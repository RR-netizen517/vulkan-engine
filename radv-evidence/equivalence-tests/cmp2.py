import sys, numpy as np
a,b=(np.fromfile(f,'<u4').reshape(-1,2) for f in sys.argv[1:3]); bad=(a!=b).any(1)
print(sys.argv[2], "rays",len(a),"different",int(bad.sum()),"distinct hashes",len(np.unique(a[:,0])),"hit-rate %.2f"%(a[:,1]&1).mean(), end=" ")
print("mean steps %.1f"%((a[:,1]>>1).mean()) if (a[:,1]>>1).any() else "")
