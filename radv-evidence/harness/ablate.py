"""ablate.py <worktree> <outroot> <variant>: stub one function per build (diagnostic only)."""
import subprocess, sys, re, os
W,O,V=sys.argv[1:]; D=W+"/shaders/includes/"
S={ # name: (file, function, first statements)
 "shadow":("octree/RaymarchShadow.glsl","bool rmShadowMarchRoot","occlT = 0.0; return false;"),
 "field_material":("octree/RaymarchField.glsl","float rmBaseFieldExLipMaterial","base = rmNodeSdf(id, 0) + p.x; maxDisp = 0.0; csgField = false; lip = 1.0; clearance = abs(base); early = false; baseError = 0.0; return base;"),
 "field_effects":("octree/SurfaceEffectField.glsl","float seApplyGeometryLayers","return F;"),
 "gi_march":("octree/RaymarchCompactTrace.glsl","bool rmMarchIndirectRay","hitPos = ro; hitNode = RM_INVALID_NODE; hitRoot = 0u; hitNormal = vec3(0.0); return false;"),
 "normal_ao":("octree/RaymarchField.glsl","float rmFinalFieldSample","return p.x + float(id);"),
 "dynamic_shade":("octree/RaymarchDynamicShade.glsl","vec3 rmShadeDynamicHit","return N0;"),
 "solid_roots":("octree/RaymarchSolidRoots.glsl","bool rmMarchSolidRoots","hitRoot = 0u; hitNode = 0u; hitT = 1.0e30; hitBrush = RAYMARCH_DISCARD_BRUSH; hitNormal = vec3(0.0); return false;"),
 "brush":("sdf/BrushSdf.glsl","float brushDistance","return 1.0;"),
}
for n,(f,sig,body) in S.items():
    p=D+f
    if not os.path.exists(p):
        r=subprocess.run(["grep","-rlE","^"+re.escape(sig)+r"\(",D],capture_output=True,text=True).stdout.split()
        if not r: print(n,"not found"); continue
        p=r[0]
    s=open(p).read(); ms=[m for m in re.finditer(re.escape(sig)+r"\(",s)]
    m=[m for m in ms if s.index("{",m.start())<(s.find(";",m.start()) if s.find(";",m.start())>0 else 1e9)][-1]
    i=s.index("{",m.start())
    if n=="dynamic_shade": body="return "+re.search(r"vec3 \w+, vec3 (\w+)",s[m.start():i])[1]+";"
    e=s.index("\n}",i); open(p,"w").write(s[:i+1]+" "+body+s[e:])
    try:
        o=f"{O}/ab_{n}"; r=subprocess.run([os.path.dirname(os.path.abspath(__file__))+"/build_spv.sh",W,o,V],capture_output=True,text=True); print(n,r.stdout.strip(),r.stderr.strip()[:200])
    finally: open(p,"w").write(s)
