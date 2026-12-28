"""stages.py <perf.script>: inclusive share per pass and per pipeline stage."""
import sys, collections, re
st=[[ ]]
for l in open(sys.argv[1]):
    l=l.strip()
    if not l:
        if st[-1]: st.append([])
    else:
        p=l.split(None,1); st[-1].append(re.sub(r"\(.*","",p[1]) if len(p)>1 else "?")
st=[s for s in st if s]; N=len(st); inc=collections.Counter(); stage=collections.Counter(); caller=collections.defaultdict(collections.Counter)
KEYS=[("aco::spill","ACO spill"),("aco::register_allocation","ACO register allocation"),("aco::live_var_analysis","ACO liveness (standalone)"),("aco::schedule","ACO scheduling"),
 ("aco::select_program","ACO instruction selection"),("aco::optimize","ACO optimizer"),("aco::value_numbering","ACO value numbering"),("aco_compile_shader","ACO other"),
 ("nir_inline_functions","NIR function inlining"),("spirv_to_nir","SPIR-V parse to NIR"),("radv_shader_spirv_to_nir","NIR opt in spirv_to_nir stage"),("radv_postprocess_nir","NIR late (postprocess)"),("radv_graphics_shaders_compile","NIR opt other")]
for s in st:
    for f in set(s): inc[f]+=1
    for k,n in KEYS:
        if any(k in f for f in s): stage[n]+=1; break
    else: stage["other"]+=1
    for i,f in enumerate(s[:-1]): caller[f][s[i+1]]+=1
print("samples",N); print("== stage split")
for k,v in stage.most_common(): print(f"{100*v/N:6.1f}%  {k}")
print("== inclusive")
for k,v in inc.most_common(int(sys.argv[2]) if len(sys.argv)>2 else 60): print(f"{100*v/N:6.1f}%  {k}")
for f in sys.argv[3:]:
    print("== callers of",f)
    for k,v in caller[f].most_common(6): print(f"{100*v/N:6.1f}%  {k}")
