#version 450
#if defined(OIT) && defined(PDC)
#extension GL_ARB_post_depth_coverage : require
#endif
// PowerVR2 pixel shading for the Vulkan backend (pvr_vk.c): the same
// operations, in the same order, as raster_tri() in pvr_soft.c (the oracle).
//
// Ported from IllbleedRecomp (MIT License, Copyright (c) 2026 Illbleed
// Recompiled), native/shaders/pvr.frag; see THIRD_PARTY_NOTICES.md.
// Changes: bump-map shading, the user clip (outside mode), the level-of-detail
// bias of the software sampler as a uniform, fog-table index from frexp
// (exact at powers of two), depth from the rasteriser instead of
// gl_FragDepth (early depth test stays on).
//
// Compiled twice: as is, and with -DOIT for autosorted translucent draws
// (frame.autosort): the fragment is not blended but appended to its pixel's
// list (set 2), and pvr_oit_resolve.comp blends each pixel's list in depth
// order.  The OIT variant and the resolve are ported from BlueStingerRecomp
// (MIT License, Copyright (c) 2026 Blue Stinger Recompiled contributors),
// native/render/vulkan/shaders/pvr.frag (AUTOSORT) and resolve.comp; see
// THIRD_PARTY_NOTICES.md.  Changes: the forced >= depth test is the
// hardware's early test against the opaque depth (pvr_vk.c sets
// GREATER_OR_EQUAL, no depth write) rather than a subpass input; the
// sequence number is the triangle's index in the vertex buffer.
//
// -DOIT -DMSAA (anti-aliasing, pvr_vk.c): the fragment also records which
// samples of its pixel it covers, in bits 8.. of `blend`; the resolve
// (pvr_oit_resolve.comp -DMSAA) blends each sample's own fragments.  With
// -DPDC (VK_EXT_post_depth_coverage) that is the coverage after the early
// depth test, one fragment per pixel; without it the shader runs per sample
// (gl_SampleID) and each fragment covers its one sample.
#ifdef OIT
#ifdef PDC
layout(post_depth_coverage) in;
#endif
layout(early_fragment_tests) in;
struct Frag {
    vec4 c;
    float z;
    uint seq, blend, next;
};
layout(std430, set = 2, binding = 0) buffer Frags { Frag frags[]; };
layout(std430, set = 2, binding = 1) buffer Heads { uint count, capacity, overflow, width, maxList, pad0, pad1, pad2; uint head[]; };
#endif
layout(set = 0, binding = 0) uniform sampler2D tex;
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
} draw;

layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 base;
layout(location = 2) in vec4 offsetColor;
layout(location = 3) noperspective in float z;
layout(location = 4) flat in uint seq;
#ifndef OIT
layout(location = 0) out vec4 color;
#endif

// flags: 0 textured, 1 offset, 2 use alpha, 3 ignore texture alpha,
// 4-5 shading, 6-7 fog, 8-10 list, 11 bump map, 12 clip outside,
// 13 sharp 2D (hud_filter = sharp)
bool flag(uint bit) { return (draw.flags & (1u << bit)) != 0u; }

// hud_filter = sharp (flag 13, pvr_vk.c: screen-space 2D drawn with
// bilinear filtering).  A texture drawn about 1:1 on the native 640x480 is
// sampled as that native picture prescaled by k (nearest) and then filtered
// bilinearly ("sharp bilinear"): inside each texel the sample is held at the
// texel's centre and only the ppt / k target pixels at a texel border blend
// with the neighbour (ppt = target pixels per texel, k = min(ppt, 4)).  Up
// to scale 4 a tile's edge pixel samples its own texel's centre, so nothing
// bleeds in from the next tile or the wrapped side; at 5x / 6x the outermost
// pixel takes 10% / 17% of the neighbour (bilinear: 40%, 30%, 20%, 10% over
// 4-5 pixels).  k = ppt (one-pixel borders) looked pixelated at 6x, k = 3
// left 25% at 6x.  Drawn at another size (movies, zoomed sprites) or not
// magnified: plain bilinear.  The same function is in pvr_mv.frag.
vec4 sharpTexture(sampler2D s, vec2 p) {
    vec2 size = vec2(textureSize(s, 0));
    vec2 texel = p * size;
    vec2 gx = dFdx(p), gy = dFdy(p);
    vec2 tpp = abs(gx * size) + abs(gy * size);   // texels per target pixel
    vec2 ppt = 1.0 / max(tpp, vec2(1e-6));
    vec2 native = ppt / frame.scale;              // target pixels per texel at 640x480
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

void main() {
    uint shading = (draw.flags >> 4) & 3u, fog = (draw.flags >> 6) & 3u, list = (draw.flags >> 8) & 7u;
    // sample first: implicit derivatives need uniform control flow
    vec4 t = flag(0) ? (flag(13) ? sharpTexture(tex, uv) : texture(tex, uv, frame.lodBias)) : vec4(1.0);
    if (flag(12)) {
        vec2 p = floor(gl_FragCoord.xy);
        if (p.x >= draw.clip.x && p.x < draw.clip.z && p.y >= draw.clip.y && p.y < draw.clip.w) discard;
    }
    vec4 b = base;
    vec4 off = offsetColor;
    if (!flag(2)) b.a = 1.0;
    if (fog == 3u) b = vec4(frame.fogColorTable.rgb, fogAlpha(z));
    vec4 o = b;
    if (flag(0)) {
        if (flag(11)) {
            // S = elevation (0..pi/2), R = rotation (0..2pi); the offset colour
            // carries K1 (A), K2 (R), K3 (G), Q (B)
            float S = t.r * 1.5707963, R = t.g * 6.2831853, Q = off.b * 6.2831853;
            float I = off.a + off.r * sin(S) + off.g * cos(S) * cos(R - Q);
            t = vec4(1.0, 1.0, 1.0, clamp(I, 0.0, 1.0));
        } else if (flag(3)) t.a = 1.0;
        if (shading == 0u) o = t;
        else if (shading == 1u) o = vec4(t.rgb * b.rgb, t.a);
        else if (shading == 2u) o = vec4(t.rgb * t.a + b.rgb * (1.0 - t.a), b.a);
        else o = t * b;
        if (flag(1) && !flag(11)) o.rgb += off.rgb;
    }
    o.rgb = min(o.rgb, vec3(1.0));
    if (fog == 0u) o.rgb = mix(o.rgb, frame.fogColorTable.rgb, fogAlpha(z));
    else if (fog == 1u && flag(1)) o.rgb = mix(o.rgb, frame.fogColorVertex.rgb, off.a);
    if (list == 4u && o.a * 255.0 < frame.alphaRef) discard;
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
    frags[i].blend = draw.blend | uint(gl_SampleMaskIn[0]) << 8;
#elif defined(MSAA)
    frags[i].blend = draw.blend | 1u << (8 + gl_SampleID);
#else
    frags[i].blend = draw.blend;
#endif
    uvec2 p = uvec2(gl_FragCoord.xy);
    frags[i].next = atomicExchange(head[p.y * width + p.x], i);
#else
    color = o;
#endif
}
