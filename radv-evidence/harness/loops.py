"""loops.py <spv> [n]: static loops per function times inlined copies."""
import subprocess, sys, re, collections
t = subprocess.run(["spirv-dis","--no-color","--raw-id",sys.argv[1]],capture_output=True,text=True).stdout
name,calls,loops,size,cur,entry={},collections.defaultdict(collections.Counter),collections.Counter(),collections.Counter(),None,None
for l in t.splitlines():
    l=l.strip()
    if m:=re.match(r'OpName (%\d+) "(.*?)"',l): name[m[1]]=m[2].split("(")[0]
    elif m:=re.match(r'OpEntryPoint \w+ (%\d+)',l): entry=m[1]
    elif m:=re.match(r'(%\d+) = OpFunction ',l): cur=m[1]
    elif l=="OpFunctionEnd": cur=None
    elif cur:
        size[cur]+=1
        if l.startswith("OpLoopMerge"): loops[cur]+=1
        if m:=re.search(r'OpFunctionCall %\d+ (%\d+)',l): calls[cur][m[1]]+=1
order,seen=[],set()
def dfs(f):
    if f in seen: return
    seen.add(f); [dfs(c) for c in calls[f]]; order.append(f)
dfs(entry); copies=collections.Counter({entry:1})
for f in reversed(order):
    for c,n in calls[f].items(): copies[c]+=copies[f]*n
print("total inlined loops",sum(loops[f]*copies[f] for f in order))
for f in sorted(order,key=lambda f:-loops[f]*copies[f])[:int(sys.argv[2]) if len(sys.argv)>2 else 30]:
    if loops[f]: print(f"{name.get(f,f):34} loops {loops[f]:3} copies {copies[f]:4} total {loops[f]*copies[f]:5} self {size[f]}")
