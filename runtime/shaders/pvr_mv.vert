#version 450
// Modifier volume frames of the Vulkan backend (pvr_vk.c): pvr_gpu.vert plus
// the second parameter set of two-parameter polygons (UV, base and offset
// colour of pvr_rlist.verts2).  Used by every pipeline of a frame that has
// modifier volumes (pvr_mv.frag); frames without them keep pvr_gpu.vert.
layout(location = 0) in vec2 inPos;
layout(location = 1) in vec2 inDepthW;   // depth (scaled 1/w), w
layout(location = 2) in float inZ;       // raw 1/w (fog, translucent volume tests)
layout(location = 3) in vec2 inUV;
layout(location = 4) in vec4 inBase;     // ARGB8888 read as B8G8R8A8_UNORM -> rgba
layout(location = 5) in vec4 inOffset;
layout(location = 6) in vec2 inUV2;
layout(location = 7) in vec4 inBase2;
layout(location = 8) in vec4 inOffset2;

layout(push_constant) uniform Draw {
    vec4 view;    // x0, y0, width, height of the drawn region (native units)
    vec4 clip;
    uint flags;
} draw;

layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 base;
layout(location = 2) out vec4 offsetColor;
layout(location = 3) noperspective out float z;
layout(location = 4) flat out uint seq;
layout(location = 5) out vec2 uv2;
layout(location = 6) out vec4 base2;
layout(location = 7) out vec4 offsetColor2;

void main() {
    float w = inDepthW.y;
    vec2 ndc = (inPos - draw.view.xy) / draw.view.zw * 2.0 - 1.0;
    gl_Position = vec4(ndc * w, inDepthW.x * w, w);
    uv = inUV;
    base = inBase;
    offsetColor = inOffset;
    z = inZ;
    seq = uint(gl_VertexIndex) / 3u;
    uv2 = inUV2;
    base2 = inBase2;
    offsetColor2 = inOffset2;
}
