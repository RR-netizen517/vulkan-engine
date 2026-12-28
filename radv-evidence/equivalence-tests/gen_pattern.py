"""gen_pattern.py <repo> <rev> <out.comp>: evaluator of every pattern/operation/blend combination on hashed inputs."""
import subprocess, sys, re
repo, rev, out = sys.argv[1:]
s = subprocess.run(["git","-C",repo,"show",f"{rev}:shaders/includes/octree/DisplacementField.glsl"],capture_output=True,text=True,check=True).stdout
new = "float rmPatternField(" in s
consts = s[s.index("const int RM_SECONDARY_DISPLACE"):s.index("struct RmDisplacement {")]
struct = s[s.index("struct RmDisplacement {"):]; struct = struct[:struct.index("};")+3]
body = s[s.index("float rmSdHexagon2("):]
last = "float rmPatternField(" if new else "float rmSecondarySdf("
i = body.index(last); body = body[:body.index("\n}\n", i)+3]
call = "csg ? rmPatternField(d,p,true) : rmPatternField(d,p,false)" if new else "csg ? rmSecondarySdf(d,p) : rmPatternDisplacement(d,p)"
open(out,"w").write('''#version 460
layout(local_size_x=64) in;
layout(set=0,binding=0,std430) buffer O { uint r[]; };
struct Ubo { float brushPhase; }; const Ubo ubo = Ubo(3.7);
#include "noise/Perlin2D.glsl"
#include "noise/Perlin.glsl"
#include "sdf/SdfNoise.glsl"
''' + consts + struct + body + '''
uint st; float rnd(){ st=pcgHash(st+0x9E3779B9u); return uintToUnitFloat(st); }
float rr(float a,float b){ return mix(a,b,rnd()); }
void main(){
 uint i=gl_GlobalInvocationID.x; st=pcgHash(i);
 RmDisplacement d;
 d.enabled=true; d.legacy=false; d.procedural=false; d.material=0; d.textureIndex=-1; d.amplitude=1.; d.frequency=1.; d.offset=0.;
 d.pattern=1+int(i%14u); bool csg=((i/14u)&1u)==1u; d.operation=csg?1:0;
 d.voronoiCells=d.pattern==4&&csg&&((i/28u)&1u)==0u;
 d.strength=rr(0.,1.); d.patternDisplacement=rr(-20.,20.); d.patternIntensity=rnd()<.1?0.:rnd(); d.patternRepeat=rnd()<.05?1e-4:rr(.5,80.);
 d.bounds=abs(d.patternDisplacement)*d.strength*d.patternIntensity; d.maxAbs=d.bounds; d.secondaryCsgLip=1.; d.patternDisplacementLip=1.;
 d.patternTime=rr(0.,5.); d.patternVelocity=rnd()<.1?vec3(0):vec3(rr(-3.,3.),rr(-3.,3.),rr(-3.,3.));
 d.patternRadius=rr(0.,30.); d.patternHeight=rr(0.,60.); d.patternTopRadius=rr(0.,30.); d.patternVariation=rnd()<.3?0.:rnd();
 d.patternAxis=vec3(rr(-1.,1.),rr(-1.,1.),rr(-1.,1.)); d.patternAxisMode=int(rnd()*2.); d.patternCaps=rnd()<.5;
 d.patternTarget=rnd()<.5?0:5+int(rnd()*8.99); float b=rnd(); d.patternBlend=b<.2?0.:(b>.8?1.:rnd()); d.patternBlendEasing=rnd();
 d.patternBlendRamp=rnd()<.5?0.:rnd(); d.patternBlendRampOffset=rr(-20.,20.); d.patternBlendRampLength=rr(0.,100.);
 d.patternTargetRadius=rr(0.,30.); d.patternTargetHeight=rr(0.,60.); d.patternTargetTopRadius=rr(0.,30.);
 vec3 p=vec3(rr(-200.,200.),rr(-200.,200.),rr(-200.,200.));
 r[i]=floatBitsToUint(''' + call + ''');
}
''')
