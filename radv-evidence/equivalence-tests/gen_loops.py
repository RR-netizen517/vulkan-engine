"""gen_loops.py <repo> <rev> <c1|c2|c4|c6> <out.comp>
Extracts the marching function under test from git and runs it against a synthetic octree/field.
The result hashes the ordered sequence of field samples and every output."""
import subprocess, sys, re
repo, rev, which, out = sys.argv[1:]
D="shaders/includes/octree/"
def src(f): return subprocess.run(["git","-C",repo,"show",f"{rev}:{D}{f}"],capture_output=True,text=True,check=True).stdout
def fn(s,name,nth=0):
    ms=[m for m in re.finditer(r"^(?:[A-Za-z_]\w*)\s+"+name+r"\s*\(",s,re.M) if s.index("{",m.start())<(s.find(";",m.start())%10**9)]
    m=ms[nth]; return s[m.start():s.index("\n}",m.start())+3]
def st(s,name): a=s.index("struct "+name+" {"); return s[a:s.index("};",a)+3]
P,T,F,RS=src("RaymarchPrelude.glsl"),src("RaymarchTable.glsl"),src("RaymarchField.glsl"),src("RaymarchRootSchedule.glsl")
consts="\n".join(dict.fromkeys(m[0] for s in (P,T,RS,src("RaymarchCompactTrace.glsl")) for m in re.finditer(r"^const (?:uint|int|float) RM_\w+ = [^;]*;",s,re.M)))
COMMON='''#version 460
layout(local_size_x=64) in;
layout(set=0,binding=0,std430) buffer O { uint r_[]; };
#include "noise/Perlin.glsl"
'''+consts+'''
#define RAYMARCH_DISCARD_BRUSH -1
#define DEBUG_MODE_ORIGINAL_SDF_SURFACE 999
#ifndef RM_INVALID_NODE
#define RM_INVALID_NODE 0xFFFFFFFFu
#endif
#ifndef RM_INF
#define RM_INF 1e30
#endif
#define RV_CLASS_PRIMARY 0u
struct Root { uint node; uint kind; vec4 surfaceMin; vec4 surfaceMax; }; Root rmRoots[4];
struct Pc { uint flags; uint rootCount; uint transportMediumSteps; } pc;
struct Ubo { float displacementMaxBound; vec3 viewPosition; uint ambientOcclusionEnabled; uint displacementAOEnabled; int debugMode; } ubo;
uint sq=17u; uint st_; int rmDebugShadowSteps=0; int rmShadowDebugMissingLod=0; int rmShadowDebugLodMismatch=0; uint rvRayStatClass=0u; bool uni=false; bool rmShadowFieldPass=false;
float rnd(){ st_=pcgHash(st_+0x9E3779B9u); return uintToUnitFloat(st_); }
float rr(float a,float b){ return mix(a,b,rnd()); }
void mixh(uint v){ sq=pcgHash(sq^v); } void mixf(float v){ mixh(isnan(v)?0x7fc00000u:floatBitsToUint(v)); } void mixv(vec3 v){ mixf(v.x); mixf(v.y); mixf(v.z); }
uint hh(uint a,uint b){ return pcgHash(a*747796405u^pcgHash(b+77u)); }
int lev(uint id){ return int(id>>28); } uvec3 co(uint id){ return uvec3(id&63u,(id>>6)&63u,(id>>12)&63u); }
float rmNodeSize(uint id){ return 64.0/float(1<<lev(id)); }
vec3 rmNodeMin(uint id){ return vec3(-32.0)+vec3(co(id))*rmNodeSize(id); }
bool rmNodeIsLeaf(uint id){ return lev(id)>=5||hh(id,9u)%11u==0u; }
int rmNodeChild(uint id,int s){ if(lev(id)>=5||hh(id,uint(s))%100u>=72u) return -1; uvec3 c=co(id)*2u+uvec3(s>>2,(s>>1)&1,s&1); return int((uint(lev(id)+1)<<28)|c.x|(c.y<<6)|(c.z<<12)); }
bool rmNodeChildPruned(uint id,int s){ return rmNodeChild(id,s)<0&&hh(id,uint(s)+20u)%9u==0u; }
int rmNodeChildType(uint id,int s){ return int(hh(id,uint(s)+40u)%3u); }
int rmCachedBrush(uint id){ return int(hh(id,60u)%6u); } int rmRingMaterial(uint id){ return rmCachedBrush(id); }
bool brushIsValid(int m){ return m>=0&&m!=5; } bool rmDisplacementActive(int m){ return (m&1)==1; } bool snowActive(){ return false; } float snowHeightBound(){ return 0.3; }
bool rmSecondaryCsgActive(int m){ return m==3; } bool rmCsgConfinedToBase(int m){ return m==3; } float rmDisplacementBoundForMaterial(int m){ return 0.2*float(m); }
bool rmCanSkipDisplacedChild(uint n,int t,vec3 a,float b,float c,float d){ return hh(n,floatBitsToUint(a.x)^uint(t))%2u==0u; }
float rmNodeLipBound(uint id){ return 1.0+0.1*float(hh(id,3u)%5u); } bool rmTransportIntervalMerge(){ return (pc.flags&(1u<<20))!=0u; }
float rmClampToMaterialCell(int m,uint n,vec3 p,vec3 rd,float t,float s){ return m==4?min(s,0.37):s; }
bool rmIsFinite(float v){ return !(isnan(v)||isinf(v)); }
vec3 rmNodeNormal(uint id,vec3 p){ if(hh(id,5u)%7u==0u) return vec3(0); return normalize(p+vec3(sin(p.y),0.1,cos(p.x))); }
void rvmStatStep(){ mixh(1u); } void rmCount(uint i){ mixh(i+100u); } void rvmStatEntered(uint c){} void rvmStatTerminated(uint c){ mixh(7u); } uint rvmPixelIndex(){ return 0u; }
bool rvmTestRay(uint a,uint b,float c,bool d,float e){ return false; } bool rmTransportUnified(){ return uni; } bool rmRootVisible(uint r){ return hh(r,sq&0u)%5u!=0u||r==0u; }
bool rmFieldDisplacementActive(int m){ return m!=0; } float rmPixelWorldSize(float t){ return t*0.002; } float rmHitEpsilon(float s,float t){ return max(s*0.002,1e-4); }
float fieldv(uint n,vec3 p,int m){ mixh(n); mixv(p); mixh(uint(m)); uint h=hh(floatBitsToUint(p.x),floatBitsToUint(p.y)^floatBitsToUint(p.z)); if(h%211u==0u) return uintBitsToFloat(0x7fc00000u);
 float o=float(n%5u)*0.03; if(h%977u==0u) return 1.0/0.0*sign(p.x); return min(length(p-vec3(3,2,-1))-9.0-o+0.6*sin(p.x*1.3)*sin(p.y*1.1+float(m))*cos(p.z*0.9), p.y+11.0+0.8*sin(p.x*0.7)*cos(p.z*0.6)); }
float rmFieldExLip(uint n,vec3 p,int m,bool w,out float base,out float maxDisp,out bool csg,out float lip,out float cl){ float d=fieldv(n,p,m); base=d+0.1; maxDisp=0.2; csg=m==3; lip=1.6+0.3*float(m); cl=max(abs(d)-0.01,0.0); return d; }
'''
AB="rmRayBoxInv"
tab=fn(T,"rmInvComp")+fn(T,"rmRayBoxInv",0)+fn(T,"rmRayBoxInv",1)
SETUP='''
 uint i=gl_GlobalInvocationID.x; st_=pcgHash(i); uni=(i&1u)==1u; ubo.displacementMaxBound=0.4; ubo.debugMode=0; ubo.ambientOcclusionEnabled=(i%13u)==0u?0u:1u; ubo.displacementAOEnabled=1u; pc.flags=pcgHash(i^5u); pc.rootCount=4u; pc.transportMediumSteps=3u;
 for(int k=0;k<4;++k){ rmRoots[k].node=0u; rmRoots[k].kind=k==2?1u:0u; vec3 c=k==0?vec3(0):vec3(rr(-12.,12.),rr(-12.,12.),rr(-12.,12.)); float s=k==0?30.0:rr(3.,14.); rmRoots[k].surfaceMin=vec4(c-s,0); rmRoots[k].surfaceMax=vec4(c+s,0); }
 vec3 ro=vec3(rr(-28.,28.),rr(-20.,28.),rr(-28.,28.)); vec3 tg=vec3(rr(-12.,12.),rr(-14.,10.),rr(-12.,12.)); vec3 rd=normalize(tg-ro); if(i%50u==0u) rd=vec3(0,-1,0); vec3 invRd=vec3(rmInvComp(rd.x),rmInvComp(rd.y),rmInvComp(rd.z));
'''
FIND='''uint rmDescendFrom(uint n,vec3 p,out bool ns){ ns=false; for(int k=0;k<6;++k){ if(rmNodeIsLeaf(n)) return n; ivec3 c=clamp(ivec3(floor((p-rmNodeMin(n))/rmNodeSize(n)*2.0)),ivec3(0),ivec3(1)); int ch=rmNodeChild(n,c.x*4+c.y*2+c.z); if(ch<0) return n; n=uint(ch);} return n; }
uint rmFindNodeAtImpl(uint root,vec3 p,out bool ns){ if(any(greaterThan(abs(p),vec3(32)))) return RM_INVALID_NODE; return rmDescendFrom(root,p,ns); }
uint rmFindNodeFromStack(uint root,uint hit,vec3 p,out bool ns){ uint n=rmFindNodeAtImpl(root,p,ns); ns=n!=RM_INVALID_NODE&&hh(n,81u)%6u==0u; return n; }
bool rmNodeContains(uint n,vec3 p){ vec3 a=rmNodeMin(n); return all(greaterThanEqual(p,a))&&all(lessThan(p,a+vec3(rmNodeSize(n)))); }
void rmRootTestBox(uint r,out vec3 mn,out vec3 mx){ mn=rmRoots[r].surfaceMin.xyz; mx=rmRoots[r].surfaceMax.xyz; }
'''
if which=="c4":
    S=src("RaymarchShadow.glsl")
    body=tab+fn(P,"rmChildExitFast")+fn(P,"rmChildCellAt")+fn(P,"rmChildCellExit")+fn(S,"rmShadowRootTestBox")+fn(S,"rmShadowMarchRoot")
    main='''float vis=1.0,oc; float lod=64.0/float(1<<(1+int(rnd()*4.99))); bool hv=rnd()<.5; float a,b; vec3 mn,mx; rmShadowRootTestBox(0u,mn,mx); if(!rmRayBoxInv(mn,mx-mn,ro,invRd,a,b)){a=0.;b=50.;}
 bool h=rmShadowMarchRoot(0u,ro,rd,invRd,rr(10.,90.),lod,lod*rr(.02,.3),16+int(rnd()*240.),rnd()<.3?0.:rr(2.,40.),hv,a,b,oc,vis);
 mixh(h?1u:0u); mixf(oc); mixf(vis); mixh(uint(rmDebugShadowSteps)); mixh(uint(rmShadowDebugMissingLod)); mixh(uint(rmShadowDebugLodMismatch)); tagv=(h?1u:0u)|(min(uint(rmDebugShadowSteps),255u)<<1);'''
elif which=="c6":
    S,R=src("RaymarchSolidRoots.glsl"),src("RaymarchRefine.glsl")
    body=tab+FIND+st(RS,"RmRootInterval")+fn(RS,"rmInsertSecondaryRootInterval")+fn(F,"rmRejectStepConservative")+'''
bool rmHitAllowed(uint n,vec3 p,vec3 rd,int m,bool w,bool fc,float e,out vec3 a,out vec3 b,out float c){ mixv(p); mixf(e); a=vec3(0); b=rmNodeNormal(n,p); c=0.0; return hh(n,floatBitsToUint(p.x))%4u!=0u; }
'''+("float rmField(uint n,vec3 p,int m,bool w,out float a,out float b){ bool c; float l,k; return rmFieldExLip(n,p,m,w,a,b,c,l,k); }\n"+fn(R,"rmRefineField")+fn(R,"rmRefineCrossing") if "rmRefineCrossing(" in R else st(R,"RmCrossingState")+fn(R,"rmCrossingInit")+fn(R,"rmCrossingSample")+fn(R,"rmCrossingUpdate"))+fn(S,"rmMarchSolidRoots")
    main='''uint a,b; float t; int c; vec3 n; bool h=rmMarchSolidRoots(ro,rd,int(rnd()*300.),1u,1.0,rnd()<.5?0.:rr(0.,8.),a,b,t,c,n); mixh(h?1u:0u); mixh(a); mixh(b); mixf(t); mixh(uint(c)); mixv(n); tagv=h?1u:0u;'''
elif which=="c1":
    S=src("RaymarchCompactTrace.glsl")
    norm=fn(S,"rmIndirectGeoNormal") if "RmIndirectNormalTaps" not in S else st(S,"RmIndirectNormalTaps")+fn(S,"rmIndirectNormalInit")+fn(S,"rmIndirectTapOffset")+fn(S,"rmIndirectGeoNormal")
    body=tab+FIND+st(RS,"RmRootInterval")+fn(RS,"rmInsertSecondaryRootInterval")+'''
bool rmIndirectGeometryAware(int m){ return m==1||m==3||m==4; }
float rmIndirectDistance(uint n,vec3 p,out float l){ l=1.5; return fieldv(n,p,77); }
float rmIndirectGeoField(uint n,int m,vec3 p,out float l,out float c){ float a,b; bool g; return rmFieldExLip(n,p,m,false,a,b,g,l,c); }
'''+norm+fn(S,"rmMarchIndirectRay")
    main='''uint a,b; vec3 q,n; bool h=rmMarchIndirectRay(ro,rd,rnd()<.3?1e30:rr(5.,70.),int(rnd()*250.),1.0,uint(rnd()*2.),rnd()<.5?0.:rr(0.,8.),rnd()<.5,rnd()<.5,q,a,b,n); mixh(h?1u:0u); mixv(q); mixh(a); mixh(b); mixv(n); tagv=h?1u:0u;'''
else:
    A=src("RaymarchAO.glsl"); newer="rmResolveNormalAndAO(" in A
    body=tab+FIND+'''
float rmFinalFieldSample(uint n,vec3 p,int m){ float f=fieldv(n,p,m); float g=hh(n,1u)%19u==0u?0.25:f; return rmIsFinite(g)?g:1.0e30; }
float rmField(uint n,vec3 p,int m,bool w,out float a,out float b){ float f=fieldv(n,p,m); a=b=0.0; return hh(n,1u)%19u==0u?0.25:f; }
'''+((re.search(r"^const int RM_RESOLVE_TAPS.*?RM_RESOLVE_END[^;]*;",A,re.M|re.S)[0]+fn(A,"rmResolveNormalAndAO")) if newer else fn(F,"rmFinalFieldCentralNormal",1)+fn(A,"rmSdfAO"))
    call='''ao=rmResolveNormalAndAO(0u,node,p,rd,mat,resolve,eps,fb,rad,n);''' if newer else '''if(resolve) n=rmFinalFieldCentralNormal(node,p,mat,eps,fb); if(dot(n,rd)>0.0) n=-n; ao=1.0; if(rad>0.0) ao=rmSdfAO(0u,node,p,n,mat,rad);'''
    main='''bool ns; vec3 p=tg; uint node=rmFindNodeAtImpl(0u,p,ns); int mat=rmCachedBrush(node); bool resolve=rnd()<.7; float s=rmNodeSize(node); float eps=s*rr(2e-4,.05); vec3 fb=rnd()<.1?vec3(0):normalize(vec3(rr(-1.,1.),rr(-1.,1.),rr(-1.,1.)));
 vec3 n=resolve?fb:normalize(vec3(rr(-1.,1.),rr(-1.,1.),rr(-1.,1.))); float rad=rnd()<.2?0.0:s*rr(5e-4,.5); float ao; '''+call+''' mixv(n); mixf(ao); tagv=ao<1.0?1u:0u;'''
open(out,"w").write(COMMON+body+"\nvoid main(){ uint tagv=0u;"+SETUP+main+"\n r_[2u*i]=sq; r_[2u*i+1u]=tagv; }\n")
