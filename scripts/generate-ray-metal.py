"""Translate the restricted Core WGSL contract to MSL; fail build on stale output.

This is deliberately a small build-time translation, not a general WGSL compiler.
The generated MSL and WGSL therefore share the actual shading/traversal expressions.
"""
from pathlib import Path
import re
import sys
root=Path(__file__).resolve().parent.parent
s=(root/'native/core/raytrace.wgsl').read_text()
s=re.sub(r'@group\(0\).*?;\n','',s)
s=s.replace('struct Hit {t:f32, face:i32, uv:vec2f, position:vec3f, normal:vec3f}',
            'struct Hit {float t; int face; float2 uv; float3 position; float3 normal;};')
s=s.replace('@compute @workgroup_size(8,8) fn main(@builtin(global_invocation_id) id:vec3u)', 'fn run(id:vec3u)')
types={'f32':'float','i32':'int','u32':'uint','vec2f':'float2','vec3f':'float3','vec4f':'float4','vec2u':'uint2','vec3u':'uint3','mat4x4f':'float4x4','bool':'bool'}
def fun(m):
    args=[]
    for a in m[2].split(','):
        if a.strip():
            name,t=a.strip().split(':');args.append(types.get(t,t)+' '+name)
    return types.get(m[3],m[3] or 'void')+' '+m[1]+'('+','.join(args)+')'
s=re.sub(r'fn (\w+)\(([^)]*)\)(?:->(\w+))?',fun,s)
s=re.sub(r'var (\w+):array<(\w+),(\d+)>',lambda m:types[m[2]]+' '+m[1]+'['+m[3]+']',s)
s=re.sub(r'\b(let|var) (\w+)=',r'auto \2=',s)
for a,b in types.items():s=re.sub(r'\b'+a+r'\b',b,s)
s=s.replace('var ','auto ')
s=s.replace('Hit(limit,-1,float2(0),float3(0),float3(0))','Hit{limit,-1,float2(0),float3(0),float3(0)}')
s=s.replace('loop{','while(true){')
body='#include <metal_stdlib>\nusing namespace metal;\n'+s[:s.index('float3 unit')]
body+='struct RayKernel {\n device const float4 *faces,*nodes,*params,*lights; device const uint *texels; device uint *pixels;\n'+s[s.index('float3 unit'):]+'\n};\n'
body+='kernel void ray_main(device const float4* f [[buffer(0)]], device const float4* n [[buffer(1)]], device const float4* p [[buffer(2)]], device const float4* l [[buffer(3)]], device const uint* t [[buffer(4)]], device uint* o [[buffer(5)]], uint3 id [[thread_position_in_grid]]) { RayKernel k{f,n,p,l,t,o};k.run(id); }\n'
target=root/'native/core/raytrace.metal'
if '--check' in sys.argv:
    assert target.read_text()==body, 'Generated Metal shader is stale'
else:
    target.write_text(body)
