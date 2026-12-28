"""mark_unroll.py <in.spv> <out.spv> f1,f2,...: set the Unroll hint on every loop of the named functions."""
import subprocess, sys, re
t=subprocess.run(["spirv-dis","--no-color","--raw-id",sys.argv[1]],capture_output=True,text=True).stdout.splitlines()
names=set(sys.argv[3].split(",")); nm={}; cur=None; out=[]; n=0
for l in t:
    s=l.strip()
    if m:=re.match(r'OpName (%\d+) "(.*?)"',s): nm[m[1]]=m[2].split("(")[0]
    if m:=re.match(r'(%\d+) = OpFunction ',s): cur=nm.get(m[1])
    if s.startswith("OpLoopMerge") and cur in names: l=re.sub(r" None$"," Unroll",l); n+=1
    out.append(l)
subprocess.run(["spirv-as","--preserve-numeric-ids","--target-env","vulkan1.3","-","-o",sys.argv[2]],input="\n".join(out),text=True,check=True); print("marked",n)
