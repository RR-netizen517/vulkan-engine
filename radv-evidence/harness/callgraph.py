"""callgraph.py <spv>: static inlined-copy count and inlined size per function (body instrs * copies)."""
import subprocess, sys, re, collections
t = subprocess.run(["spirv-dis", "--no-color", "--raw-id", sys.argv[1]], capture_output=True, text=True).stdout
name, calls, size, cur, entry = {}, collections.defaultdict(collections.Counter), collections.Counter(), None, None
for l in t.splitlines():
    l = l.strip()
    if m := re.match(r'OpName (%\d+) "(.*?)"', l): name[m[1]] = m[2].split("(")[0]
    elif m := re.match(r'OpEntryPoint \w+ (%\d+)', l): entry = m[1]
    elif m := re.match(r'(%\d+) = OpFunction ', l): cur = m[1]
    elif l == "OpFunctionEnd": cur = None
    elif cur:
        size[cur] += 1
        if m := re.search(r'OpFunctionCall %\d+ (%\d+)', l): calls[cur][m[1]] += 1
order, seen = [], set()
def dfs(f):
    if f in seen: return
    seen.add(f)
    for c in calls[f]: dfs(c)
    order.append(f)
dfs(entry)
copies = collections.Counter({entry: 1}); 
for f in reversed(order):
    for c, n in calls[f].items(): copies[c] += copies[f] * n
incl = {}
for f in order: incl[f] = size[f] + sum(n * incl[c] for c, n in calls[f].items())
tot = incl[entry]
print("total inlined SPIR-V instrs", tot)
print(f"{'function':42}{'sites':>6}{'copies':>8}{'self':>7}{'incl':>9}{'share%':>8}")
for f in sorted(order, key=lambda f: -copies[f] * incl[f])[:int(sys.argv[2]) if len(sys.argv) > 2 else 70]:
    print(f"{name.get(f,f):42}{sum(calls[g][f] for g in order):>6}{copies[f]:>8}{size[f]:>7}{incl[f]:>9}{100*copies[f]*incl[f]/tot:>8.1f}")
