#version 450
#if defined(OIT) && defined(PDC)
#extension GL_ARB_post_depth_coverage : require
#endif
// Modifier volume frames of the Vulkan backend (pvr_vk.c, see "Modifier
// volumes" in pvr.h and pvr_soft.c, the reference).  Frames without modifier
// volumes keep pvr_gpu.frag; shade() below is its pixel shading, unchanged
// (keep the two in step).
//
// Variants (glslang -D):
//   MV_OP         opaque / punch-through draws: colour, and in a second
//                 attachment the colour the pixel takes inside a volume
//                 (cheap shadow: the 8-bit colour times FPU_SHAD_SCALE / 256;
//                 two parameters: the second set's shading).  The stencil
//                 (pvr_vk.c) marks the affected pixels and counts volume
//                 parity; MV_APPLY then copies the inside colour.
//   MV_TR [+OIT]  translucent draws: an affected fragment walks its pixel's
//                 translucent volume list (built by MV_LIST) and counts, per
//                 volume, the faces in front of its own 1/w; inside, its
//                 colour is scaled (cheap shadow) or shaded with the second
//                 set (and blended with its factors when sorted per pixel).
//   MV_LIST       translucent volume triangles: append (1/w, volume) to the
//                 pixel's list.
//   MV_APPLY      full-screen pass under the stencil test (affected and
//                 inside): the inside colour.
//   + MSAA        anti-aliasing (pvr_vk.c): MV_TR + OIT records the sample
//                 mask as pvr_gpu.frag -DMSAA (-DPDC: post-depth coverage);
//                 MV_APPLY reads the multisampled inside colour per sample.
#if defined(OIT) && defined(PDC)
layout(post_depth_coverage) in;
#endif
#if defined(OIT) || defined(MV_LIST)
layout(early_fragment_tests) in;
#endif
#ifdef OIT
struct Frag {
    vec4 c;
    float z;
    uint seq, blend, next;
};
layout(std430, set = 2, binding = 0) buffer Frags { Frag frags[]; };
layout(std430, set = 2, binding = 1) buffer Heads { uint count, capacity, overflow, width, maxList, pad0, pad1, pad2; uint head[]; };
#endif
#if defined(MV_TR) || defined(MV_LIST)
struct MvEntry {
    float z;
    uint vol;      // volume index << 1 | exclusion
    uint next;
};
layout(std430, set = 2, binding = 2) buffer MvEntries { MvEntry mve[]; };
layout(std430, set = 2, binding = 3) buffer MvHeads { uint mvCount, mvCapacity, mvOverflow, mvWidth, mvMax, mvPad0, mvPad1, mvPad2; uint mvHead[]; };
#endif
#if defined(MV_APPLY) && defined(MSAA)
layout(set = 2, binding = 4) uniform sampler2DMS altTex;
#elif defined(MV_APPLY)
layout(set = 2, binding = 4) uniform sampler2D altTex;
#endif
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(set = 0, binding = 1) uniform sampler2D tex2;
layout(set = 1, binding = 0) uniform Frame {
    vec4 fogColorTable;
    vec4 fogColorVertex;
    float fogDensity;
    float alphaRef;     // 0..255
    float lodBias;      // -1.5 + log2(scale): the software sampler's bias
    float scale;        // internal resolution factor (sharpTexture)
    uvec4 fogTable[32]; // 128 entries, two bytes each
} frame;
layout(push_constant) uniform Draw {
    vec4 view;
    vec4 clip;          // x0, y0, x1, y1 in target pixels (exclusive)
    uint flags;
    uint blend;         // OIT: src factor << 3 | dst factor
    uint flags2;        // the second parameter set's flags (two parameters)
    uint mv;            // [1:0] PVR_MOD_*, [15:8] shadow scale, [21:16] second set's blend; MV_LIST: volume code
} draw;

layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 base;
layout(location = 2) in vec4 offsetColor;
layout(location = 3) noperspective in float z;
layout(location = 4) flat in uint seq;
layout(location = 5) in vec2 uv2;
layout(location = 6) in vec4 base2;
layout(location = 7) in vec4 offsetColor2;
#if defined(MV_OP)
layout(location = 0) out vec4 color;
layout(location = 1) out vec4 alt;
#elif !defined(OIT) && !defined(MV_LIST)
layout(location = 0) out vec4 color;
#endif

// flags: 0 textured, 1 offset, 2 use alpha, 3 ignore texture alpha,
// 4-5 shading, 6-7 fog, 8-10 list, 11 bump map, 12 clip outside,
// 13 sharp 2D (hud_filter = sharp)
bool flag(uint f, uint bit) { return (f & (1u << bit)) != 0u; }

#if !defined(MV_LIST) && !defined(MV_APPLY)
// hud_filter = sharp: pvr_gpu.frag's sharpTexture (see there)
vec4 sharpTexture(sampler2D s, vec2 p) {
    vec2 size = vec2(textureSize(s, 0));
    vec2 texel = p * size;
    vec2 gx = dFdx(p), gy = dFdy(p);
    vec2 tpp = abs(gx * size) + abs(gy * size);
    vec2 ppt = 1.0 / max(tpp, vec2(1e-6));
    vec2 native = ppt / frame.scale;
    vec2 q = p;
    if (all(greaterThan(ppt, vec2(1.5))) && all(greaterThan(native, vec2(0.75))) && all(lessThan(native, vec2(1.34)))) {
        vec2 k = min(ppt, vec2(4.0));   // prescale: a texel border blends over ppt / k target pixels
        vec2 range = 0.5 - 0.5 / k;
        vec2 c = fract(texel) - 0.5;
        q = (floor(texel) + 0.5 + (c - clamp(c, -range, range)) * k) / size;
    }
    float b = exp2(frame.lodBias);
    return textureGrad(s, q, gx * b, gy * b);
}
#endif

float fogAlpha(float depth) {
    float v = frame.fogDensity * depth;
    if (!(v >= 1.0)) v = 1.0;
    if (v > 255.9999) v = 255.9999;
    int e;
    float m = frexp(v, e);          // v = m * 2^e, m in [0.5, 1)
    float mm = m * 32.0 - 16.0;     // = v * 16 / 2^floor(log2 v) - 16
    int index = clamp(int(floor(mm)) + (e - 1) * 16, 0, 127);
    float f = mm - floor(mm);
    uint entry = frame.fogTable[index >> 2][index & 3];
    return (float((entry >> 8) & 255u) * (1.0 - f) + float(entry & 255u) * f) / 255.0;
}

// pvr_gpu.frag's shading of one parameter set (t = its texture sample)
vec4 shade(uint flags, vec4 t, vec4 b, vec4 off) {
    uint shading = (flags >> 4) & 3u, fog = (flags >> 6) & 3u;
    if (!flag(flags, 2)) b.a = 1.0;
    if (fog == 3u) b = vec4(frame.fogColorTable.rgb, fogAlpha(z));
    vec4 o = b;
    if (flag(flags, 0)) {
        if (flag(flags, 11)) {
            float S = t.r * 1.5707963, R = t.g * 6.2831853, Q = off.b * 6.2831853;
            float I = off.a + off.r * sin(S) + off.g * cos(S) * cos(R - Q);
            t = vec4(1.0, 1.0, 1.0, clamp(I, 0.0, 1.0));
        } else if (flag(flags, 3)) t.a = 1.0;
        if (shading == 0u) o = t;
        else if (shading == 1u) o = vec4(t.rgb * b.rgb, t.a);
        else if (shading == 2u) o = vec4(t.rgb * t.a + b.rgb * (1.0 - t.a), b.a);
        else o = t * b;
        if (flag(flags, 1) && !flag(flags, 11)) o.rgb += off.rgb;
    }
    o.rgb = min(o.rgb, vec3(1.0));
    if (fog == 0u) o.rgb = mix(o.rgb, frame.fogColorTable.rgb, fogAlpha(z));
    else if (fog == 1u && flag(flags, 1)) o.rgb = mix(o.rgb, frame.fogColorVertex.rgb, off.a);
    return o;
}

#ifdef MV_TR
// inside the translucent volumes at this fragment's 1/w: volumes fold in
// index order (inclusion |=, exclusion &= !), each with the parity of its
// faces in front (larger 1/w)
bool trInside() {
    const uint NONE = 0xFFFFFFFFu;
    uint first = mvHead[uint(gl_FragCoord.y) * mvWidth + uint(gl_FragCoord.x)];
    bool inside = false, have = false;
    uint last = 0u;
    for (;;) {
        uint best = NONE;
        for (uint i = first; i != NONE; i = mve[i].next) {
            uint v = mve[i].vol >> 1;
            if ((!have || v > last) && (best == NONE || v < best)) best = v;
        }
        if (best == NONE) break;
        bool parity = false, excl = false;
        for (uint i = first; i != NONE; i = mve[i].next) {
            if ((mve[i].vol >> 1) != best) continue;
            excl = (mve[i].vol & 1u) != 0u;
            if (mve[i].z > z) parity = !parity;
        }
        inside = excl ? (inside && !parity) : (inside || parity);
        have = true;
        last = best;
    }
    return inside;
}
#endif

void main() {
#ifdef MV_LIST
    uint i = atomicAdd(mvCount, 1u);
    if (i >= mvCapacity) {
        atomicAdd(mvOverflow, 1u);
        return;
    }
    mve[i].z = z;
    mve[i].vol = draw.mv;
    uvec2 p = uvec2(gl_FragCoord.xy);
    mve[i].next = atomicExchange(mvHead[p.y * mvWidth + p.x], i);
#elif defined(MV_APPLY) && defined(MSAA)
    color = texelFetch(altTex, ivec2(gl_FragCoord.xy), gl_SampleID);   // per sample (gl_SampleID)
#elif defined(MV_APPLY)
    color = texelFetch(altTex, ivec2(gl_FragCoord.xy), 0);
#else
    uint list = (draw.flags >> 8) & 7u, mod = draw.mv & 3u;
    // sample first: implicit derivatives need uniform control flow
    vec4 t = flag(draw.flags, 0) ? (flag(draw.flags, 13) ? sharpTexture(tex, uv) : texture(tex, uv, frame.lodBias)) : vec4(1.0);
    vec4 t2 = mod == 2u && flag(draw.flags2, 0) ? (flag(draw.flags2, 13) ? sharpTexture(tex2, uv2) : texture(tex2, uv2, frame.lodBias)) : vec4(1.0);
    if (flag(draw.flags, 12)) {
        vec2 p = floor(gl_FragCoord.xy);
        if (p.x >= draw.clip.x && p.x < draw.clip.z && p.y >= draw.clip.y && p.y < draw.clip.w) discard;
    }
    vec4 o = shade(draw.flags, t, base, offsetColor);
    if (list == 4u && o.a * 255.0 < frame.alphaRef) discard;
#ifdef MV_OP
    color = o;
    if (mod == 1u) {   // cheap shadow of the stored 8-bit colour: c * s >> 8
        vec3 q = floor(clamp(o.rgb, 0.0, 1.0) * 255.0 + 0.5);
        alt = vec4(floor(q * float((draw.mv >> 8) & 255u) / 256.0) / 255.0, o.a);
    } else if (mod == 2u) alt = shade(draw.flags2, t2, base2, offsetColor2);
    else alt = o;
#else
    uint blend = draw.blend;
#ifdef MV_TR
    if (mod != 0u && trInside()) {
        if (mod == 2u) {
            o = shade(draw.flags2, t2, base2, offsetColor2);
            blend = (draw.mv >> 16) & 63u;
        } else o.rgb *= float((draw.mv >> 8) & 255u) / 256.0;
    }
#endif
#ifdef OIT
    uint i = atomicAdd(count, 1u);
    if (i >= capacity) {
        atomicAdd(overflow, 1u);
        return;
    }
    frags[i].c = o;
    frags[i].z = z;
    frags[i].seq = seq;
#if defined(MSAA) && defined(PDC)
    frags[i].blend = blend | uint(gl_SampleMaskIn[0]) << 8;
#elif defined(MSAA)
    frags[i].blend = blend | 1u << (8 + gl_SampleID);
#else
    frags[i].blend = blend;
#endif
    uvec2 p = uvec2(gl_FragCoord.xy);
    frags[i].next = atomicExchange(head[p.y * width + p.x], i);
#else
    color = o;
#endif
#endif
#endif
}
