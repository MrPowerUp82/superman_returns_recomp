#ifndef SHADER_COMMON_H_INCLUDED
#define SHADER_COMMON_H_INCLUDED

#define SPEC_CONSTANT_R11G11B10_NORMAL  (1 << 0)
#define SPEC_CONSTANT_ALPHA_TEST        (1 << 1)

#ifdef CONAN_RECOMP
    // Alpha test converted to alpha-to-coverage (foliage antialiasing option).
    #define SPEC_CONSTANT_ALPHA_TO_COVERAGE (1 << 3)
    #define SPEC_CONSTANT_SOFT_PARTICLE_RGBA (1 << 4)
    #define SPEC_CONSTANT_SOFT_PARTICLE_ALPHA (1 << 5)
#endif
#ifdef UNLEASHED_RECOMP
    #define SPEC_CONSTANT_BICUBIC_GI_FILTER (1 << 2)
    #define SPEC_CONSTANT_ALPHA_TO_COVERAGE (1 << 3)
    #define SPEC_CONSTANT_REVERSE_Z         (1 << 4)
#endif

// SPIR-V vertex input locations, shared with reblue's host input-layout
// builder. A semantic missing here gets no location from the emitter.
#define REBLUE_VERTEX_INPUT_LOCATIONS(X) \
    X(Position,  0,  0) \
    X(Position,  1,  1) \
    X(Position,  2,  2) \
    X(Position,  3,  3) \
    X(Position,  4,  4) \
    X(Normal,    0,  5) \
    X(Tangent,   0,  6) \
    X(TexCoord,  0,  7) \
    X(TexCoord,  1,  8) \
    X(TexCoord,  2,  9) \
    X(Color,     0, 10)

// SPEC_CONSTANTS_ONLY keeps the HLSL below out of host C++ TUs, which IntelliSense would otherwise parse.
#if (!defined(__cplusplus) || defined(__INTELLISENSE__)) && !defined(SHADER_COMMON_SPEC_CONSTANTS_ONLY)

#define FLT_MIN asfloat(0xff7fffff)
#define FLT_MAX asfloat(0x7f7fffff)

#ifdef __spirv__

#ifdef SR_VULKAN_BUFFERS
[[vk::binding(0,0)]] ByteAddressBuffer g_VertexShaderConstants;
[[vk::binding(1,0)]] ByteAddressBuffer g_PixelShaderConstants;
[[vk::binding(2,0)]] ByteAddressBuffer g_SharedConstants;
#define SR_LOAD_FLOAT4(STAGE,OFFSET) asfloat(g_ ## STAGE ## ShaderConstants.Load4(OFFSET))
#define SR_SHARED_UINT(OFFSET) g_SharedConstants.Load(OFFSET)
#define SR_SHARED_UINT4(OFFSET) g_SharedConstants.Load4(OFFSET)
#define SR_SHARED_FLOAT(OFFSET) asfloat(g_SharedConstants.Load(OFFSET))
#define SR_SHARED_FLOAT2(OFFSET) asfloat(g_SharedConstants.Load2(OFFSET))
#define SR_SHARED_FLOAT4(OFFSET) asfloat(g_SharedConstants.Load4(OFFSET))
#else

struct PushConstants
{
    uint64_t VertexShaderConstants;
    uint64_t PixelShaderConstants;
    uint64_t SharedConstants;
};

[[vk::push_constant]] ConstantBuffer<PushConstants> g_PushConstants;

#define SR_LOAD_FLOAT4(STAGE,OFFSET) vk::RawBufferLoad<float4>(g_PushConstants.STAGE ## ShaderConstants + (OFFSET), 0x10)
#define SR_SHARED_UINT(OFFSET) vk::RawBufferLoad<uint>(g_PushConstants.SharedConstants + (OFFSET))
#define SR_SHARED_UINT4(OFFSET) vk::RawBufferLoad<uint4>(g_PushConstants.SharedConstants + (OFFSET))
#define SR_SHARED_FLOAT(OFFSET) vk::RawBufferLoad<float>(g_PushConstants.SharedConstants + (OFFSET))
#define SR_SHARED_FLOAT2(OFFSET) vk::RawBufferLoad<float2>(g_PushConstants.SharedConstants + (OFFSET))
#define SR_SHARED_FLOAT4(OFFSET) vk::RawBufferLoad<float4>(g_PushConstants.SharedConstants + (OFFSET))
#endif

#ifdef REBLUE_RECOMP
// 256-bit boolean register file (BD bool addresses reach ~158), then per-usage 16-bit-pair swap masks.
#define g_Booleans(i)              SR_SHARED_UINT(256 + (i)*4)
#define g_SwappedTexcoords         SR_SHARED_UINT(288)
#define g_HalfPixelOffset          SR_SHARED_FLOAT2(292)
#define g_AlphaThreshold           SR_SHARED_FLOAT(300)
#define g_SwappedNormals           SR_SHARED_UINT(304)
#define g_SwappedBinormals         SR_SHARED_UINT(308)
#define g_SwappedTangents          SR_SHARED_UINT(312)
#define g_SwappedBlendWeights      SR_SHARED_UINT(316)
#define g_SwappedPositions         SR_SHARED_UINT(320)
#define g_SintTexcoords            SR_SHARED_UINT(324)
#define g_ShadowPcfScale           SR_SHARED_FLOAT(328)
#elif defined(CONAN_RECOMP)
// Conan layout (tools/xenosrecomp/patches): c16-c17 = the 256-bit Xenos bool file
// (VS 0..127, PS 128..255, LSB-first per dword like SHADER_CONSTANT_BOOL_*),
// c18 = misc, c19-c26 = the 32 Xenos loop constants (SHADER_CONSTANT_LOOP_00..31:
// count bits 0-7, start bits 8-15, signed step bits 16-23; VS i0-15 = 0-15,
// PS i0-15 = 16-31).
#define g_Booleans(i)              SR_SHARED_UINT(256 + (i)*4)
#define g_SwappedTexcoords         SR_SHARED_UINT(288)
#define g_HalfPixelOffset          SR_SHARED_FLOAT2(292)
#define g_AlphaThreshold           SR_SHARED_FLOAT(300)
#define g_VertexFetch(i)           SR_SHARED_UINT4(512 + (i)*16)
#define g_LoopConstant(i)          SR_SHARED_UINT(304 + (i)*4)
#define g_ScreenXform              SR_SHARED_FLOAT4(432)
#define g_SpecConstantsRuntime     SR_SHARED_UINT(448)
#else
#define g_Booleans                 SR_SHARED_UINT(256)
#define g_SwappedTexcoords         SR_SHARED_UINT(260)
#define g_HalfPixelOffset          SR_SHARED_FLOAT2(264)
#define g_AlphaThreshold           SR_SHARED_FLOAT(272)
#endif

#ifdef SR_VULKAN_BUFFERS
#define g_PixelPosScale SR_SHARED_FLOAT(452)
#define g_ShadowAtlasTexelScale SR_SHARED_FLOAT(456)
#define g_ShadowSoftness SR_SHARED_FLOAT(460)
#define g_SoftParticleW SR_SHARED_FLOAT2(464)
#define g_SoftParticleDistance SR_SHARED_FLOAT(472)
#define g_SoftParticleTexelScale SR_SHARED_FLOAT(476)
#define g_SoftParticleDepth SR_SHARED_UINT(480)
#define g_ShadowRange SR_SHARED_FLOAT(484)
#define g_SrMotionValid SR_SHARED_UINT(488)
#define g_ColorOutputScale SR_SHARED_FLOAT4(496)
#define g_SpecConstants() g_SpecConstantsRuntime
#else
// Legacy address-based SPIR-V hosts do not populate the output-scale ABI.
#define g_ColorOutputScale float4(1.0, 1.0, 1.0, 1.0)
[[vk::constant_id(0)]] const uint g_SpecConstants = 0;
#define g_SpecConstants() g_SpecConstants
#endif

#else

#ifdef REBLUE_RECOMP
#define DEFINE_SHARED_CONSTANTS() \
    uint4 g_BooleansArr[2] : packoffset(c16); \
    uint g_SwappedTexcoords : packoffset(c18.x); \
    float2 g_HalfPixelOffset : packoffset(c18.y); \
    float g_AlphaThreshold : packoffset(c18.w); \
    uint g_SwappedNormals : packoffset(c19.x); \
    uint g_SwappedBinormals : packoffset(c19.y); \
    uint g_SwappedTangents : packoffset(c19.z); \
    uint g_SwappedBlendWeights : packoffset(c19.w); \
    uint g_SwappedPositions : packoffset(c20.x); \
    uint g_SintTexcoords : packoffset(c20.y); \
    float g_ShadowPcfScale : packoffset(c20.z);

#define g_Booleans(i) (g_BooleansArr[(i) / 4][(i) % 4])
#elif defined(CONAN_RECOMP)
#define DEFINE_SHARED_CONSTANTS() \
    uint4 g_BooleansArr[2] : packoffset(c16); \
    uint g_SwappedTexcoords : packoffset(c18.x); \
    float2 g_HalfPixelOffset : packoffset(c18.y); \
    float g_AlphaThreshold : packoffset(c18.w); \
    uint4 g_VertexFetchArr[224] : packoffset(c32); \
    uint4 g_LoopConstantsArr[8] : packoffset(c19); \
    float4 g_ScreenXform : packoffset(c27);     uint g_SpecConstantsRuntime : packoffset(c28.x); float g_PixelPosScale : packoffset(c28.y); float g_ShadowAtlasTexelScale : packoffset(c28.z); float g_ShadowSoftness : packoffset(c28.w); float2 g_SoftParticleW : packoffset(c29.x); float g_SoftParticleDistance : packoffset(c29.z); float g_SoftParticleTexelScale : packoffset(c29.w); uint g_SoftParticleDepth : packoffset(c30.x); float g_ShadowRange : packoffset(c30.y); uint g_SrMotionValid : packoffset(c30.z); \
    float4 g_ColorOutputScale : packoffset(c31);

#define g_Booleans(i) (g_BooleansArr[(i) / 4][(i) % 4])
#define g_VertexFetch(i) (g_VertexFetchArr[i])
#define g_LoopConstant(i) (g_LoopConstantsArr[(i) / 4][(i) % 4])
#else
#define DEFINE_SHARED_CONSTANTS() \
    uint g_Booleans : packoffset(c16.x); \
    uint g_SwappedTexcoords : packoffset(c16.y); \
    float2 g_HalfPixelOffset : packoffset(c16.z); \
    float g_AlphaThreshold : packoffset(c17.x);
#endif

uint g_SpecConstants();

#endif

#if defined(REBLUE_RECOMP) || defined(CONAN_RECOMP)
// Test Xenos boolean register N in the unified VS(0..127)/PS(128..255) file.
#define BOOL_BIT(n) ((g_Booleans((n) / 32u) & (1u << ((n) & 31u))) != 0)
#endif

#ifdef CONAN_RECOMP
// Motion vectors for DLSS: the pixel's motion in NDC, previous minus current,
// from the clip positions the vertex shader computed with the previous and the
// current constants of its draw. 65000 in x marks "no history of this draw"
// (g_SrMotionValid = 0: the host found no such draw the frame before, or the
// pixel was behind the previous camera): the host's camera motion fills it.
float4 srMotionNdcFor(float4 prev, float4 cur, uint valid)
{
    if (valid == 0)
        return float4(65000.0, 0.0, 0.0, 0.0);
    // 64000: a previous position behind the camera (also "use the camera").
    if (prev.w <= 0.0 || cur.w <= 0.0)
        return float4(64000.0, 0.0, 0.0, 0.0);
    return float4(prev.xy / prev.w - cur.xy / cur.w, 0.0, 0.0);
}
#define srMotionNdc(PREV, CUR) srMotionNdcFor(PREV, CUR, g_SrMotionValid)
#endif

#ifdef CONAN_RECOMP
// xenos::LoopConstant: aL = start + iteration * step.
// Macros take the 32-bit loop constant value: g_LoopConstant(id), or a literal
// from the shader's definition table (defi).
#define LOOP_COUNT(c) ((c) & 0xFFu)
#define LOOP_START(c) int(((c) >> 8) & 0xFFu)
#define LOOP_STEP(c)  (int((c) << 8) >> 24)
#endif

#ifdef CONAN_RECOMP
// Bit 31 of a texture descriptor index = the fetch constant's RGB sign is GAMMA:
// Xenos returns linear values, converted with its piecewise-linear curve
// (xenos::PWLGammaToLinear, applied after filtering like the Xenia/ReXGlue
// Xenos backend).
// Bits 16-27 = host scale of a texture rendered larger than its guest size
// (render_scale resolve targets, 8.8 fixed point, 0 = 1:1): texel offsets and
// filter weights stay in guest texels, like on Xenos. SRV indices use bits 0-14.
#define TEX_INDEX(i) ((i) & 0x7FFFu)
#define TEX_SCALE(i) ((((i) >> 16) & 0xFFFu) ? float(((i) >> 16) & 0xFFFu) / 256.0 : 1.0)
float3 conanPwlGammaToLinear(float3 g)
{
    g = saturate(g);
    float3 hi = select(g >= 192.0f / 255.0f, 8.0f / 1024.0f, 4.0f / 1024.0f);
    float3 lo = select(g >= 64.0f / 255.0f, 2.0f / 1024.0f, 1.0f / 1024.0f);
    float3 scale = select(g >= 96.0f / 255.0f, hi, lo);
    float3 offset = select(g >= 96.0f / 255.0f, select(g >= 192.0f / 255.0f, -1024.0f, -256.0f),
                           select(g >= 64.0f / 255.0f, -64.0f, 0.0f));
    float3 l = g * ((255.0 * 1024.0) * scale) + offset;
    l += trunc(l * scale);
    return l * (1.0 / 1023.0);
}
float4 conanGamma(uint resourceDescriptorIndex, float4 value)
{
    if (resourceDescriptorIndex & 0x80000000u)
        value.rgb = conanPwlGammaToLinear(value.rgb);
    return value;
}
#else
#define TEX_INDEX(i) (i)
#define TEX_SCALE(i) 1.0
#define conanGamma(i, v) (v)
#endif

#ifdef SR_VULKAN_BUFFERS
[[vk::binding(0,1)]] Texture2D<float4> g_Texture2DDescriptorHeap[32];
#else
Texture2D<float4> g_Texture2DDescriptorHeap[] : register(t0, space0);
#endif
#ifdef SR_VULKAN_BUFFERS
[[vk::binding(1,1)]] Texture3D<float4> g_Texture3DDescriptorHeap[32];
#else
Texture3D<float4> g_Texture3DDescriptorHeap[] : register(t0, space1);
#endif
#ifdef SR_VULKAN_BUFFERS
[[vk::binding(2,1)]] TextureCube<float4> g_TextureCubeDescriptorHeap[32];
#else
TextureCube<float4> g_TextureCubeDescriptorHeap[] : register(t0, space2);
#endif
// Stacked (2D array) textures fetched through a 3D instruction. Xenos reads
// array layer floor(z * layers) (D3D would round to nearest even: 1.5 -> 2),
// not a volume; the renderer sets TEX_STACKED_BIT on the 3D index of such a
// slot and points it at an array view of the texture.
// Superman Returns Recomp: stacked shadow cascades are host Texture3D volumes
// (sr_native_stacked_resolves) and the Vulkan descriptor layout has no array
// binding, so only D3D12 declares the array (its root signature has space6).
#ifndef SR_VULKAN_BUFFERS
Texture2DArray<float4> g_Texture2DArrayDescriptorHeap[] : register(t0, space6);
#endif
#define TEX_STACKED_BIT 0x10000000u
// Ray-traced sun shadows (docs/cienie-rt-projekt.md): per-frame data in a raw
// buffer at a fixed descriptor (the host reserves the last heap entries).
static float g_srRtReflectTMax = 4000.0;  // reflection ray length; water: 16000 (the skyline across the bay)
// Bytes 0-47: rows of the inverse cascade-0 light matrix (light-space shadow
// coordinate iTexCoord7 -> world); 64: debug mode; 68: valid.
#if !defined(SR_VULKAN_BUFFERS) && !defined(__spirv__)
ByteAddressBuffer g_RtBuffers[] : register(t0, space9);
#define SR_RT_FRAME_INDEX 32766
#define SR_RT_MATERIAL_INDEX 32765  // per TLAS instance: uv base, texture, uv comps | sampler, uv scale/offset
#define SR_RT_UV_INDEX 32764        // mesh interpolants, 3 x 32 bytes per triangle (BLAS primitive order)
#define SR_RT_SKIN_INDEX0 32763    // character stream output (buffer 0; buffer 1 at 32762)
#define SR_RT_PALETTE_OFFSET (32769 * 128)  // building palettes after the material entries (8 float4 each)
uint srRtDebug() { return g_RtBuffers[SR_RT_FRAME_INDEX].Load(68) != 0 ? g_RtBuffers[SR_RT_FRAME_INDEX].Load(64) : 0; }
float3 srRtWorldPos(float3 lightCoord)
{
    ByteAddressBuffer b = g_RtBuffers[SR_RT_FRAME_INDEX];
    float4 p = float4(lightCoord, 1.0);
    return float3(dot(asfloat(b.Load4(0)), p), dot(asfloat(b.Load4(16)), p), dot(asfloat(b.Load4(32)), p));
}
// TLAS at the last heap entry (bytes 48-59 of the frame data: direction towards
// the sun; 72: scene valid). 1 = sun visible, 0 = an occluder is hit.
#if __SHADER_TARGET_MAJOR > 6 || (__SHADER_TARGET_MAJOR == 6 && __SHADER_TARGET_MINOR >= 5)
RaytracingAccelerationStructure g_RtTlas : register(t32767, space8);
// Alpha test of a non-opaque candidate hit (defined after the sampler heap).
bool srRtAlphaPass(uint id, uint prim, float2 bary);
float srRtVisibility(float3 worldPos)
{
    ByteAddressBuffer b = g_RtBuffers[SR_RT_FRAME_INDEX];
    if (b.Load(72) == 0)
        return 1.0;
    float3 sun = asfloat(b.Load3(48));
    // Offset along the sun direction (bytes 76: sr_rt_shadow_bias, world units)
    // so the ray does not hit the surface it starts on.
    float bias = max(asfloat(b.Load(76)), 0.01);
    RayDesc ray;
    ray.Origin = worldPos + sun * bias;
    ray.TMin = bias * 0.5;
    ray.Direction = sun;
    ray.TMax = 20000.0;
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(g_RtTlas, RAY_FLAG_NONE, 0xFF, ray);
    while (q.Proceed())
        if (srRtAlphaPass(q.CandidateInstanceID() + q.CandidateGeometryIndex(), q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics()))
            q.CommitNonOpaqueTriangleHit();
    return q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 0.0 : 1.0;
}
// Debug: distance along the sun ray to the nearest occluder, -1 = none.
float srRtHitDistance(float3 worldPos)
{
    ByteAddressBuffer b = g_RtBuffers[SR_RT_FRAME_INDEX];
    if (b.Load(72) == 0)
        return -1.0;
    float3 sun = asfloat(b.Load3(48));
    float bias = max(asfloat(b.Load(76)), 0.01);
    RayDesc ray;
    ray.Origin = worldPos + sun * bias;
    ray.TMin = bias * 0.5;
    ray.Direction = sun;
    ray.TMax = 20000.0;
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(g_RtTlas, RAY_FLAG_NONE, 0xFF, ray);
    while (q.Proceed())
        if (srRtAlphaPass(q.CandidateInstanceID() + q.CandidateGeometryIndex(), q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics()))
            q.CommitNonOpaqueTriangleHit();
    return q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? q.CommittedRayT() : -1.0;
}
// Ray-traced shadows replace the cascades (byte 80: on; not in the debug views):
// the receivers' shadow map fetches return the light depth 1 (nothing in front)
// where the sun is visible and 0 (occluded) where not, so the game's own
// comparison, shadow density and colour turn the ray result into its shadow.
bool srRtShadowsReplace()
{
    ByteAddressBuffer b = g_RtBuffers[SR_RT_FRAME_INDEX];
    return b.Load(68) != 0 && b.Load(72) != 0 && b.Load(80) != 0;
}
uint srRtSunRay(float3 worldPos, float3 dir, float bias)  // 1 = sun visible along dir
{
    RayDesc ray;
    ray.Origin = worldPos + dir * bias;
    ray.TMin = bias * 0.5;
    ray.Direction = dir;
    ray.TMax = 20000.0;
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(g_RtTlas, RAY_FLAG_NONE, 0xFF, ray);
    while (q.Proceed())
        if (srRtAlphaPass(q.CandidateInstanceID() + q.CandidateGeometryIndex(), q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics()))
            q.CommitNonOpaqueTriangleHit();
    return q.CommittedStatus() == COMMITTED_TRIANGLE_HIT ? 0u : 1u;
}
// Penumbra: the fraction of the sun's disc visible from worldPos, from N rays
// (byte 84) spread over a cone of tan(angular radius) (byte 88). Two rays at
// opposite edges of the disc go first; when they agree the point is taken as
// fully lit or fully shadowed and the rest is skipped, so only penumbra pixels
// pay for all N. The pattern is rotated by a hash of the world position, so
// the noise stays put on the surfaces when the camera moves.
float srRtVisibilitySoft(float3 worldPos)
{
    ByteAddressBuffer b = g_RtBuffers[SR_RT_FRAME_INDEX];
    uint rays = clamp(b.Load(84), 1u, 32u);
    float spread = asfloat(b.Load(88));
    if (rays == 1u || spread <= 0.0)
        return srRtVisibility(worldPos);
    float3 sun = asfloat(b.Load3(48));
    float bias = max(asfloat(b.Load(76)), 0.01);
    float3 t1 = normalize(cross(sun, abs(sun.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0)));
    float3 t2 = cross(sun, t1);
    float rot = frac(sin(dot(floor(worldPos * 16.0), float3(12.9898, 78.233, 37.719))) * 43758.5453) * 6.2831853;
    float3 edge = (t1 * cos(rot) + t2 * sin(rot)) * spread;
    uint lit = srRtSunRay(worldPos, normalize(sun + edge), bias) + srRtSunRay(worldPos, normalize(sun - edge), bias);
    if (lit != 1u)
        return lit == 2u ? 1.0 : 0.0;
    for (uint i = 2; i < rays; ++i)
    {
        float r = spread * sqrt((float(i - 2) + 0.5) / float(rays - 2));
        float a = rot + float(i) * 2.3999632;  // golden angle
        lit += srRtSunRay(worldPos, normalize(sun + (t1 * cos(a) + t2 * sin(a)) * r), bias);
    }
    return float(lit) / float(max(rays, 2u));
}
// Ray-traced reflections (byte 92: on): the closest scene triangle along dir,
// coloured by its draw's colour texture (InstanceID: SRV index | 0x8000 for
// PWL gamma, 0xFFFFFF = none) at its smallest mip, i.e. the material's mean
// colour, lit by the sun where the hit point sees it (one shadow ray).
bool srRtReflections()
{
    ByteAddressBuffer b = g_RtBuffers[SR_RT_FRAME_INDEX];
    return b.Load(68) != 0 && b.Load(72) != 0 && b.Load(92) != 0;
}
// Byte 96: reflection hits sample the colour texture at their UV (else its
// mean colour): the *col_map of many materials is a detail layer the game
// multiplies with tints from a mask, so the texture alone is not their look.
bool srRtReflectionDetail()
{
    return g_RtBuffers[SR_RT_FRAME_INDEX].Load(96) != 0;
}
bool srRtReflectTrace(float3 origin, float3 dir, out float t, out uint id, out uint prim, out float2 bary)
{
    t = 0.0;
    id = 0xFFFFFFu;
    prim = 0;
    bary = 0.0;
    RayDesc ray;
    ray.Origin = origin;
    ray.TMin = 0.5;
    ray.Direction = dir;
    ray.TMax = g_srRtReflectTMax;
    // Instance mask 1: copies with a material; 2: without (the shadow pass's
    // copies of the same buildings, characters). The same triangles exist in
    // both, so the material ones go first and the others only where they miss.
    // Two separate queries: a RayQuery inside a loop hung the GPU.
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(g_RtTlas, RAY_FLAG_NONE, 0x01, ray);
    while (q.Proceed())
        if (srRtAlphaPass(q.CandidateInstanceID() + q.CandidateGeometryIndex(), q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics()))
            q.CommitNonOpaqueTriangleHit();
    if (q.CommittedStatus() == COMMITTED_TRIANGLE_HIT)
    {
        t = q.CommittedRayT();
        id = q.CommittedInstanceID() + q.CommittedGeometryIndex();  // one material per BLAS geometry
        prim = q.CommittedPrimitiveIndex();
        bary = q.CommittedTriangleBarycentrics();
        return true;
    }
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q2;
    q2.TraceRayInline(g_RtTlas, RAY_FLAG_NONE, 0x02, ray);
    while (q2.Proceed())
        if (srRtAlphaPass(q2.CandidateInstanceID() + q2.CandidateGeometryIndex(), q2.CandidatePrimitiveIndex(), q2.CandidateTriangleBarycentrics()))
            q2.CommitNonOpaqueTriangleHit();
    if (q2.CommittedStatus() == COMMITTED_TRIANGLE_HIT)
    {
        t = q2.CommittedRayT();
        id = q2.CommittedInstanceID() + q2.CommittedGeometryIndex();
        prim = q2.CommittedPrimitiveIndex();
        bary = q2.CommittedTriangleBarycentrics();
        return true;
    }
    return false;
}
#else
float srRtVisibility(float3 worldPos) { return 1.0; }
float srRtHitDistance(float3 worldPos) { return -1.0; }
bool srRtShadowsReplace() { return false; }
float srRtVisibilitySoft(float3 worldPos) { return 1.0; }
bool srRtReflections() { return false; }
bool srRtReflectionDetail() { return false; }
bool srRtReflectTrace(float3 origin, float3 dir, out float t, out uint id, out uint prim, out float2 bary)
{ t = 0.0; id = 0xFFFFFFu; prim = 0; bary = 0.0; return false; }
#endif
#else
uint srRtDebug() { return 0; }
float3 srRtWorldPos(float3 lightCoord) { return lightCoord; }
float srRtVisibility(float3 worldPos) { return 1.0; }
float srRtHitDistance(float3 worldPos) { return -1.0; }
bool srRtShadowsReplace() { return false; }
float srRtVisibilitySoft(float3 worldPos) { return 1.0; }
bool srRtReflections() { return false; }
bool srRtReflectionDetail() { return false; }
bool srRtReflectTrace(float3 origin, float3 dir, out float t, out uint id, out uint prim, out float2 bary)
{ t = 0.0; id = 0xFFFFFFu; prim = 0; bary = 0.0; return false; }
#endif
static float g_srRtShadowVis = -1.0;  // this pixel's sun visibility, -1 = use the shadow map
static float3 g_srRtPixelPos = 0.0;   // this pixel's world position (receivers)
static float3 g_srRtReflectSeen = 0.0;  // debug 6: the last reflection colour of this pixel (7: frac of the hit UV, blue = has UV)
// The receivers turn a fetch into shadow as saturate((receiver - fetched) * K),
// K = depthBias_FadeRange_FalloffStart_FalloffRate.y. With srRtFade making K
// 0.001, fetched = -1000 * (1 - visibility) gives shadow = 1 - visibility
// (+ receiver depth / 1000 <= 0.001), so a partial visibility is a partial shadow.
static const float kSrRtShadowScale = 1000.0;
float4 srRtShadowDepth(float4 fetched)
{
    return g_srRtShadowVis < 0.0 ? fetched : (-kSrRtShadowScale * (1.0 - g_srRtShadowVis)).xxxx;
}
// With ray-traced shadows the receivers keep shadows out to the ray-traced
// scene's 4000 units instead of the cascades' 750: the literal cutoff
// (750 * this) and the fade-out (FalloffStart .z, FalloffRate .w) scale by 4000 / 750.
static const float kSrRtRangeScale = 4000.0 / 750.0;
float srRtShadowRangeScale(float gameRange)
{
    return srRtShadowsReplace() ? max(gameRange, kSrRtRangeScale) : gameRange;
}
float4 srRtFade(float4 v)
{
    return srRtShadowsReplace() ? float4(v.x, 1.0 / kSrRtShadowScale, v.z * kSrRtRangeScale, v.w / kSrRtRangeScale) : v;
}
#ifdef SR_VULKAN_BUFFERS
[[vk::binding(0,2)]] SamplerState g_SamplerDescriptorHeap[32];
#else
SamplerState g_SamplerDescriptorHeap[] : register(s0, space3);
#endif
#if (__SHADER_TARGET_MAJOR > 6 || (__SHADER_TARGET_MAJOR == 6 && __SHADER_TARGET_MINOR >= 5))
// Alpha-tested instances (tree leaves, fences: material flag bit 12, threshold
// at byte 124 of the 128-byte entry) are non-opaque: a candidate hit counts
// only where the colour texture's alpha at its UV passes the game's test
// (alpha > threshold), so light goes through the gaps between the leaves.
bool srRtAlphaPass(uint id, uint prim, float2 bary)
{
    ByteAddressBuffer materials = g_RtBuffers[SR_RT_MATERIAL_INDEX];
    uint4 m = materials.Load4(id * 128);
    uint flags = materials.Load(id * 128 + 20);
    if ((flags & (1u << 12)) == 0 || m.x == 0xFFFFFFFFu || m.y == 0xFFFFFFu)
        return true;
    ByteAddressBuffer pool = g_RtBuffers[SR_RT_UV_INDEX];
    uint b = (m.x + prim * 3) * 32;
    float w0 = 1.0 - bary.x - bary.y;
    float4 a = asfloat(pool.Load4(b)) * w0 + asfloat(pool.Load4(b + 32)) * bary.x + asfloat(pool.Load4(b + 64)) * bary.y;
    float4 xf = asfloat(materials.Load4(id * 128 + 32));
    float2 uv = float2(a[m.z & 3u], a[(m.z >> 2) & 3u]) * xf.xy + xf.zw;
    Texture2D<float4> tex = g_Texture2DDescriptorHeap[NonUniformResourceIndex(m.y & 0x7FFFu)];
    SamplerState samp = g_SamplerDescriptorHeap[NonUniformResourceIndex((m.z >> 8) & 0xFFFFu)];
    return tex.SampleLevel(samp, uv, 0.0).a > asfloat(materials.Load(id * 128 + 124));
}
#endif

uint2 getTexture2DDimensions(Texture2D<float4> texture)
{
    uint2 dimensions;
    texture.GetDimensions(dimensions.x, dimensions.y);
    return dimensions;
}

// Texel grid the guest shader addresses (the guest texture size).
float2 getGuestTexture2DDimensions(uint resourceDescriptorIndex, Texture2D<float4> texture)
{
    return float2(getTexture2DDimensions(texture)) / TEX_SCALE(resourceDescriptorIndex);
}

float4 tfetch2DBicubic(uint resourceDescriptorIndex, uint samplerDescriptorIndex, float2 texCoord, float2 offset);

float4 tfetch2D(uint resourceDescriptorIndex, uint samplerDescriptorIndex, float2 texCoord, float2 offset)
{
#ifdef CONAN_RECOMP
    // Bit 28: smooth (cubic B-spline) magnification, set by the host for small
    // textures of blended effects (particles, glows) - bilinear magnification
    // of those shows diamond/block patterns at high render resolutions.
    if (resourceDescriptorIndex & 0x10000000u)
        return conanGamma(resourceDescriptorIndex, tfetch2DBicubic(resourceDescriptorIndex, samplerDescriptorIndex, texCoord, offset));
#endif
    Texture2D<float4> texture = g_Texture2DDescriptorHeap[TEX_INDEX(resourceDescriptorIndex)];
    return conanGamma(resourceDescriptorIndex, texture.Sample(g_SamplerDescriptorHeap[samplerDescriptorIndex], texCoord + offset / getGuestTexture2DDimensions(resourceDescriptorIndex, texture)));
}

float2 getWeights2D(uint resourceDescriptorIndex, uint samplerDescriptorIndex, float2 texCoord, float2 offset)
{
    Texture2D<float4> texture = g_Texture2DDescriptorHeap[TEX_INDEX(resourceDescriptorIndex)];
    return select(isnan(texCoord), 0.0f, frac(texCoord * getGuestTexture2DDimensions(resourceDescriptorIndex, texture) + offset - 0.5));
}

#ifdef REBLUE_RECOMP
// Bilinear-filtered shadow compare over the four neighboring depth texels.
float shadowCmp2D(uint resourceDescriptorIndex, float2 texCoord, float ref)
{
    Texture2D<float4> texture = g_Texture2DDescriptorHeap[TEX_INDEX(resourceDescriptorIndex)];
    int2 dimensions = int2(getTexture2DDimensions(texture));
    float2 coord = texCoord * dimensions - 0.5;
    float2 weights = frac(coord);
    int2 base = int2(floor(coord));
    int2 c0 = clamp(base, int2(0, 0), dimensions - 1);
    int2 c1 = clamp(base + 1, int2(0, 0), dimensions - 1);
    float4 taps = float4(
        texture.Load(int3(c0, 0)).x,
        texture.Load(int3(c1.x, c0.y, 0)).x,
        texture.Load(int3(c0.x, c1.y, 0)).x,
        texture.Load(int3(c1, 0)).x) > ref;
    return lerp(lerp(taps.x, taps.y, weights.x), lerp(taps.z, taps.w, weights.x), weights.y);
}
#endif

float w0(float a)
{
    return (1.0f / 6.0f) * (a * (a * (-a + 3.0f) - 3.0f) + 1.0f);
}

float w1(float a)
{
    return (1.0f / 6.0f) * (a * a * (3.0f * a - 6.0f) + 4.0f);
}

float w2(float a)
{
    return (1.0f / 6.0f) * (a * (a * (-3.0f * a + 3.0f) + 3.0f) + 1.0f);
}

float w3(float a)
{
    return (1.0f / 6.0f) * (a * a * a);
}

float g0(float a)
{
    return w0(a) + w1(a);
}

float g1(float a)
{
    return w2(a) + w3(a);
}

float h0(float a)
{
    return -1.0f + w1(a) / (w0(a) + w1(a)) + 0.5f;
}

float h1(float a)
{
    return 1.0f + w3(a) / (w2(a) + w3(a)) + 0.5f;
}

float4 tfetch2DBicubic(uint resourceDescriptorIndex, uint samplerDescriptorIndex, float2 texCoord, float2 offset)
{
    Texture2D<float4> texture = g_Texture2DDescriptorHeap[TEX_INDEX(resourceDescriptorIndex)];
    SamplerState samplerState = g_SamplerDescriptorHeap[samplerDescriptorIndex];
    float2 dimensions = getGuestTexture2DDimensions(resourceDescriptorIndex, texture);
    
    float x = texCoord.x * dimensions.x + offset.x;
    float y = texCoord.y * dimensions.y + offset.y;

    x -= 0.5f;
    y -= 0.5f;
    float px = floor(x);
    float py = floor(y);
    float fx = x - px;
    float fy = y - py;

    float g0x = g0(fx);
    float g1x = g1(fx);
    float h0x = h0(fx);
    float h1x = h1(fx);
    float h0y = h0(fy);
    float h1y = h1(fy);

    float4 r =
        g0(fy) * (g0x * texture.Sample(samplerState, float2(px + h0x, py + h0y) / float2(dimensions)) +
            g1x * texture.Sample(samplerState, float2(px + h1x, py + h0y) / float2(dimensions))) +
        g1(fy) * (g0x * texture.Sample(samplerState, float2(px + h0x, py + h1y) / float2(dimensions)) +
            g1x * texture.Sample(samplerState, float2(px + h1x, py + h1y) / float2(dimensions)));

    return r;
}

float4 tfetch3D(uint resourceDescriptorIndex, uint samplerDescriptorIndex, float3 texCoord)
{
#ifndef SR_VULKAN_BUFFERS
    if (resourceDescriptorIndex & TEX_STACKED_BIT)
    {
        Texture2DArray<float4> stack = g_Texture2DArrayDescriptorHeap[TEX_INDEX(resourceDescriptorIndex)];
        uint width, height, layers;
        stack.GetDimensions(width, height, layers);
        return conanGamma(resourceDescriptorIndex, stack.Sample(g_SamplerDescriptorHeap[samplerDescriptorIndex],
            float3(texCoord.xy, min(floor(max(texCoord.z * float(layers), 0.0)), float(layers - 1)))));
    }
#endif
    return conanGamma(resourceDescriptorIndex, g_Texture3DDescriptorHeap[TEX_INDEX(resourceDescriptorIndex)].Sample(g_SamplerDescriptorHeap[samplerDescriptorIndex], texCoord));
}

struct CubeMapData
{
	#ifdef REBLUE_RECOMP
    // BD's cube-shadow PCF issues up to 9 cube ops per shader (bd_mirror_cs_ps /
    // bd_glass_cs_ps); overflowing this array drops the stored directions and
    // every tfetchCube reads OOB -> point-light shadows vanish.
    float3 cubeMapDirections[9];
    #else
    float3 cubeMapDirections[16];
    #endif
    uint cubeMapIndex;
};

float4 tfetchCube(uint resourceDescriptorIndex, uint samplerDescriptorIndex, float3 texCoord, inout CubeMapData cubeMapData)
{
    return conanGamma(resourceDescriptorIndex, g_TextureCubeDescriptorHeap[TEX_INDEX(resourceDescriptorIndex)].Sample(g_SamplerDescriptorHeap[samplerDescriptorIndex], cubeMapData.cubeMapDirections[texCoord.z]));
}

// Material of a reflection hit (128-byte entry id of SR_RT_MATERIAL_INDEX:
// m = uv base, colour texture, uv components | sampler << 8, mask texture;
// m1 = mask sampler, tint flags, palette | component << 8, palette scale; then
// uv scale/offset, the R, G, B tints, the overall tint or building weights and
// the rest tint) and its UV: the captured interpolants of the triangle's
// corners (32 bytes each: the UV one, the palette index one), interpolated;
// uv = UV interpolant * scale + offset; palSrc = the palette index component.
// hasUv = false: no texture coordinates (textures give their mean colour).
void srRtHitMaterial(bool hit, uint id, uint prim, float2 bary, out uint4 m, out uint4 m1, out float2 uv,
                     out bool hasUv, out float palSrc)
{
    m = uint4(0xFFFFFFFFu, 0xFFFFFFu, 0, 0xFFFFFFu);
    m1 = 0;
    uv = 0.0;
    hasUv = false;
    palSrc = 0.0;
#if !defined(SR_VULKAN_BUFFERS) && !defined(__spirv__)
    if (!hit)
        return;
    ByteAddressBuffer materials = g_RtBuffers[SR_RT_MATERIAL_INDEX];
    m = materials.Load4(id * 128);
    m1 = materials.Load4(id * 128 + 16);
    bool tinted = (m1.y & (1u << 9)) != 0, character = (m1.y & (1u << 11)) != 0;
    if ((m.y == 0xFFFFFFu && !tinted) || m.x == 0xFFFFFFFFu || (!tinted && !character && !srRtReflectionDetail()))
        return;
    // Characters (bit 11): the previous frame's character buffer (byte 144 picks
    // which), 32 bytes a vertex like the mesh pool.
    ByteAddressBuffer pool = (m1.y & (1u << 11))
        ? g_RtBuffers[SR_RT_SKIN_INDEX0 - g_RtBuffers[SR_RT_FRAME_INDEX].Load(144)]
        : g_RtBuffers[SR_RT_UV_INDEX];
    uint b = (m.x + prim * 3) * 32;
    float w0 = 1.0 - bary.x - bary.y;
    float4 a = asfloat(pool.Load4(b)) * w0 + asfloat(pool.Load4(b + 32)) * bary.x + asfloat(pool.Load4(b + 64)) * bary.y;
    float4 q = asfloat(pool.Load4(b + 16)) * w0 + asfloat(pool.Load4(b + 48)) * bary.x +
               asfloat(pool.Load4(b + 80)) * bary.y;
    float4 xf = asfloat(materials.Load4(id * 128 + 32));
    uv = float2(a[m.z & 3u], a[(m.z >> 2) & 3u]) * xf.xy + xf.zw;
    palSrc = q[(m1.z >> 8) & 3u];
    hasUv = true;
#endif
}

#if !defined(SR_VULKAN_BUFFERS) && !defined(__spirv__)
// One 2D texture of a hit (SRV index | 0x8000 PWL gamma) at uv with the
// neighbouring hits' footprint, or its mean colour without UV.
float4 srRtHitTexel(uint texture, uint sampler, float2 uv, bool hasUv, float2 dx, float2 dy)
{
    Texture2D<float4> tex = g_Texture2DDescriptorHeap[NonUniformResourceIndex(texture & 0x7FFFu)];
    SamplerState samp = g_SamplerDescriptorHeap[NonUniformResourceIndex(sampler & 0xFFFFu)];
    float4 texel = hasUv ? tex.SampleGrad(samp, uv, dx, dy) : tex.SampleLevel(samp, 0.5, 16.0);
    return conanGamma((texture & 0x8000u) ? 0x80000000u : 0u, texel);
}
#endif

// Colour of a reflection hit, as the game's shaders mix it:
// - tint blend (flag bit 9): mask channels (/ saturate(their sum) with bit 6)
//   weight the R, G, B tints; with a building palette (bit 10) the rest
//   1 - saturate(sum) weights A_tint and the colour is blended towards the
//   palette entry floor(palSrc * scale) by saturate(dot(weights and rest,
//   building weights)); else times the overall tint (bit 7); then times the
//   colour texture (bit 8). The palette shaders' dirt (3D noise) is left out.
// - otherwise the colour texture; stone grey without texture.
// dx, dy: the UV differences to the neighbouring pixels' hits.
float3 srRtHitAlbedo(uint id, uint4 m, uint4 m1, float2 uv, bool hasUv, float palSrc, float2 dx, float2 dy)
{
#if defined(SR_VULKAN_BUFFERS) || defined(__spirv__)
    return float3(0.45, 0.43, 0.40);
#else
    if (m1.y & (1u << 9))
    {
        ByteAddressBuffer materials = g_RtBuffers[SR_RT_MATERIAL_INDEX];
        float4 mask = srRtHitTexel(m.w, m1.x, uv, hasUv, dx, dy);
        float3 w = float3(mask[m1.y & 3u], mask[(m1.y >> 2) & 3u], mask[(m1.y >> 4) & 3u]);
        float sum = saturate(w.x + w.y + w.z);
        if (m1.y & (1u << 6))
            w = sum > 1.17549435e-38 ? w / sum : 0.0;
        float3 color = w.x * asfloat(materials.Load3(id * 128 + 48)) + w.y * asfloat(materials.Load3(id * 128 + 64)) +
                       w.z * asfloat(materials.Load3(id * 128 + 80));
        float4 t3 = asfloat(materials.Load4(id * 128 + 96));
        if (m1.y & (1u << 10))
        {
            float rest = 1.0 - sum;
            color += rest * asfloat(materials.Load3(id * 128 + 112));
            float building = saturate(dot(float4(w, rest), t3));
            uint n = uint(clamp(floor(palSrc * asfloat(m1.w)), 0.0, 7.0));
            float3 palette = asfloat(materials.Load3(SR_RT_PALETTE_OFFSET + ((m1.z & 0xFFu) * 8 + n) * 16));
            color = lerp(color, palette, building);
        }
        else if (m1.y & (1u << 7))
        {
            color *= t3.rgb;
        }
        if (m1.y & (1u << 8))
            color *= srRtHitTexel(m.y, m.z >> 8, uv, hasUv, dx, dy).rgb;
        return color;
    }
    if (m.y == 0xFFFFFFu)
        return float3(0.45, 0.43, 0.40);
    return srRtHitTexel(m.y, m.z >> 8, uv, hasUv, dx, dy).rgb;
#endif
}

// Light on a reflection hit with the city shaders' tone (frame bytes 112..143,
// taken from their constants): the pink ramp colour blended in by its strength,
// the warm shadow colour where the sun does not reach; 1.35 = the lit level the
// hits had before. Without the tone: grey light, 0.45 in shadow, 1.35 in sun.
float3 srRtHitLight(float sun)
{
#if !defined(SR_VULKAN_BUFFERS) && !defined(__spirv__)
    ByteAddressBuffer b = g_RtBuffers[SR_RT_FRAME_INDEX];
    if (asfloat(b.Load(140)) > 0.0)
    {
        float4 shadow = asfloat(b.Load4(112));
        float3 ramp = asfloat(b.Load3(128));
        return 1.35 * lerp(1.0, ramp, shadow.w) * lerp(shadow.rgb, 1.0, sun);
    }
#endif
    return 0.45 + 0.9 * sun;
}

// The reflection ray from this pixel along dir (offset: start distance; swapRB:
// the colour in the B, G, R order the caller's swizzle undoes): the sky cube
// sample stays where it misses. Every pixel of the quad gets to the
// derivatives (misses with uv 0).
float4 srRtReflectAlong(float4 env, float3 dir, float offset, bool swapRB)
{
    g_srRtReflectSeen = env.rgb;
    float3 origin = g_srRtPixelPos + dir * offset;
    float t;
    uint id, prim;
    float2 bary;
    bool hit = srRtReflectTrace(origin, dir, t, id, prim, bary);
    // Debug 8: green = hit (red: its distance / 3000), blue = miss (red: dir.y).
    if (srRtDebug() == 8)
        g_srRtReflectSeen = hit ? float3(saturate(t / 3000.0), 1.0, 0.0) : float3(saturate(dir.y), 0.0, 1.0);
    uint4 m, m1;
    float2 uv;
    bool hasUv;
    float palSrc;
    srRtHitMaterial(hit, id, prim, bary, m, m1, uv, hasUv, palSrc);
    float2 dx = ddx(uv), dy = ddy(uv);
    if (!hit)
    {
        if (srRtDebug() == 7)
            g_srRtReflectSeen = 0.0;
        return env;
    }
    float sun = srRtVisibility(origin + dir * t);
    float3 color = srRtHitAlbedo(id, m, m1, uv, hasUv, palSrc, dx, dy) * srRtHitLight(sun);
    // Debug 7: the hit's path (red: tint blend, green: colour texture, blue: no material
    // brighter with texture coordinates.
    // (yellow: a character)
    float3 path = (m1.y & (1u << 11)) ? float3(1, 1, 0) : (m1.y & (1u << 9)) ? float3(1, 0, 0)
                : m.y != 0xFFFFFFu ? float3(0, 1, 0) : float3(0, 0, 1);
    if (srRtDebug() != 8)
        g_srRtReflectSeen = srRtDebug() == 7 ? path * (hasUv ? 1.0 : 0.5) : color;
    return float4(swapRB ? color.zyx : color, env.a);
}
// The reflection direction of a receiver: the game's cube direction bends with
// the surface's normal map, which a blurred cube map hid; a ray into the sharp
// scene turns every bump into grain. The mirror direction off the smooth
// surface (normal from the pixel's world position derivatives, the view from
// the camera, frame bytes 148..159) with the bump mixed in by byte 100
// (sr_rt_reflection_bump). Without a camera: the game's direction.
float3 srRtMirrorDir(float3 bumped)
{
#if !defined(SR_VULKAN_BUFFERS) && !defined(__spirv__)
    ByteAddressBuffer b = g_RtBuffers[SR_RT_FRAME_INDEX];
    float3 cam = asfloat(b.Load3(148));
    float bump = asfloat(b.Load(100));
    float3 view = g_srRtPixelPos - cam;
    float3 n = cross(ddx(g_srRtPixelPos), ddy(g_srRtPixelPos));
    float vl = dot(view, view), nl = dot(n, n);
    if (all(cam == 0.0) || bump >= 1.0 || vl < 1e-8 || nl < 1e-12)
        return bumped;
    view *= rsqrt(vl);
    n *= rsqrt(nl);
    if (dot(n, view) > 0.0)
        n = -n;
    float3 mirror = reflect(view, n);
    float3 dir = lerp(mirror, bumped, bump);
    return dot(dir, dir) > 1e-8 ? normalize(dir) : mirror;
#else
    return bumped;
#endif
}
// A receiver's environment sample (env_map) replaced by what a ray from the
// pixel along the cube direction hits.
float4 srRtReflect(float4 env, float3 texCoord, inout CubeMapData cubeMapData, bool swapRB)
{
    if (!srRtReflections() && srRtDebug() != 6 && srRtDebug() != 7)
        return env;
    return srRtReflectAlong(env, srRtMirrorDir(normalize(cubeMapData.cubeMapDirections[texCoord.z])), 0.3, swapRB);
}
// Water (pixel shaders with gWaterSpec): its sky sample becomes what a ray
// along the reflection hits, then the game's own Fresnel and water colours mix
// it as they mixed the sky. The game reads that cube with coordinates its
// ripples move (the cube direction is a constant), so the ray is the view
// direction from the camera (g_srRtCameraPos, from ViewInvMat) mirrored on the
// water plane, tilted by the ripples through the sky sample's brightness.
// Rays below the horizon are lifted to graze it: they would only find the
// water itself.
static float3 g_srRtCameraPos = 0.0;  // water: the camera's world position
float4 srRtReflectWater(float4 env, float3 texCoord, inout CubeMapData cubeMapData, bool swapRB)
{
    if (!srRtReflections() && srRtDebug() != 6 && srRtDebug() != 7 && srRtDebug() != 8)
        return env;
    float3 view = normalize(g_srRtPixelPos - g_srRtCameraPos);
    float3 dir = float3(view.x, -view.y, view.z);
    float ripple = dot(env.rgb, 1.0 / 3.0) - 0.5;
    dir.xz += ripple * 0.08;
    dir = normalize(float3(dir.x, max(dir.y, 0.02), dir.z));
    g_srRtReflectTMax = 16000.0;  // the skyline across the bay is past the receivers' 4000
    return srRtReflectAlong(env, dir, 1.0, swapRB);
}

#ifdef CONAN_RECOMP
// D3D12 has no unsigned scaled 16-bit IA format. Bind USHORT2 as UNORM
// and restore its original integer values before the guest VS uses them.
#define srVertexInput(semantic, value) srVertexInputImpl(g_VertexFetch(semantic).w, value)
float4 srVertexInputImpl(uint type, float4 value)
{
    if (type == 0x2C2259)
        return float4(round(value.xy * 65535.0f), 0.0f, 1.0f);
    return value;
}
// Dynamically indexed Xenos fetches (instancing): host-order, interleaved
// vertex streams. Descriptor metadata comes from the actual D3D declaration.
#ifdef SR_VULKAN_BUFFERS
[[vk::binding(0,3)]] ByteAddressBuffer g_VertexBufferHeap[32];
#else
ByteAddressBuffer g_VertexBufferHeap[] : register(t0, space5);
#endif
#define srVertexFetch(semantic, index, packed) srVertexFetchImpl(g_VertexFetch(semantic), index, packed)
float4 srVertexFetchImpl(uint4 meta, float index, bool packed)
{
    // meta: SRV, byte offset, stride, XDK type
    if (meta.z == 0 || index < 0.0f) return 0.0f;
    uint address = meta.y + uint(index) * meta.z;
    uint bytes;
    g_VertexBufferHeap[meta.x].GetDimensions(bytes);
    uint type = meta.w;
    uint count = (type == 0x1A23A6 || type == 0x1A235A || type == 0x1A215A ||
                  type == 0x1A205A || type == 0x1A2360) ? 4u :
                 (type == 0x2A23B9 ? 3u :
                 (type == 0x2C23A5 || type == 0x2C2359 || type == 0x2C2159 ||
                  type == 0x2C2059 || type == 0x2C2259 || type == 0x2C235F) ? 2u : 1u);
    bool half = type == 0x1A235A || type == 0x1A215A || type == 0x1A205A ||
                type == 0x1A2360 || type == 0x2C2359 || type == 0x2C2159 ||
                type == 0x2C2059 || type == 0x2C2259 || type == 0x2C235F;
    uint required = count * (half ? 2u : 4u);
    if (address > bytes || required > bytes - address) return 0.0f;
    float4 value = float4(0.0f, 0.0f, 0.0f, 1.0f);
    for (uint c = 0; c < count; ++c)
    {
        uint at = address + c * (half ? 2u : 4u);
        uint word = g_VertexBufferHeap[meta.x].Load(at & ~3u);
        if (half)
        {
            uint h = (word >> ((at & 2u) * 8u)) & 65535u;
            int signedH = int(h << 16u) >> 16;
            if (type == 0x2C235F || type == 0x1A2360) value[c] = f16tof32(h);
            else if (type == 0x2C2059 || type == 0x1A205A) value[c] = float(h) / 65535.0f;
            else if (type == 0x2C2259) value[c] = float(h);
            else if (type == 0x2C2359) value[c] = float(signedH);
            else value[c] = max(float(signedH) / 32767.0f, -1.0f);
        }
        else if (type == 0x2C82A1 || type == 0x2A2187 || type == 0x2A2190 || type == 0x2A2390)
            value[c] = packed ? asfloat(word) : float(word);
        else if (type == 0x182886 || type == 0x1A2286 || type == 0x1A2386 || type == 0x1A2086 || type == 0x1A2186)
        {
            value = float4(word & 255u, (word >> 8u) & 255u, (word >> 16u) & 255u, word >> 24u);
            if (type == 0x182886) value = value.zyxw;
            if (type != 0x1A2286 && type != 0x1A2386) value /= 255.0f;
        }
        else value[c] = asfloat(word);
    }
    return value;
}
#endif

#ifdef REBLUE_RECOMP
// DEC3N normal decode; IA binds as R32_UINT so lane .x carries the raw bits (asuint recovers them).

float4 tfetchR11G11B10(float4 value)
{
#ifdef CONAN_RECOMP
    if (g_SpecConstants() & (1u << 6))
    {
        uint v = asuint(value.x);
        int3 n = int3(int(v << 22) >> 22,
                      int(v << 12) >> 22,
                      int(v << 2) >> 22);
        return float4(max(float3(n) / 511.0f, -1.0f), 1.0f);
    }
#endif
    if (g_SpecConstants() & SPEC_CONSTANT_R11G11B10_NORMAL)
    {
        uint v = asuint(value.x);
        return float4(
            (v & 0x00000400 ? -1.0 : 0.0) + ((v & 0x3FF) / 1024.0),
            (v & 0x00200000 ? -1.0 : 0.0) + (((v >> 11) & 0x3FF) / 1024.0),
            (v & 0x80000000 ? -1.0 : 0.0) + (((v >> 22) & 0x1FF) / 512.0),
            0.0);
    }
    return value;
}

// Undo the engine bswap32 16-bit-pair swap (.yxwz) for any 16-bit-packed semantic flagged in the mask.
float4 swapFloats(uint swappedMask, float4 value, uint semanticIndex)
{
    return (swappedMask & (1u << semanticIndex)) != 0 ? value.yxwz : value;
}

// Recover X360 integer-cast-to-float TEXCOORDs from R16G16(B16A16)_UINT bindings (sign-extend low 16 bits).
float4 sintTexcoord(uint mask, float4 value, uint semanticIndex)
{
    if ((mask & (1u << semanticIndex)) != 0)
    {
        int4 si = (int4(asuint(value)) << 16) >> 16;
        return float4(si);
    }
    return value;
}
#else
float4 tfetchR11G11B10(uint4 value)
{
#ifdef CONAN_RECOMP
    if (g_SpecConstants() & (1u << 6))
    {
        uint v = value.x;
        int3 n = int3(int(v << 22) >> 22,
                      int(v << 12) >> 22,
                      int(v << 2) >> 22);
        return float4(max(float3(n) / 511.0f, -1.0f), 1.0f);
    }
#endif
    if (g_SpecConstants() & SPEC_CONSTANT_R11G11B10_NORMAL)
    {
        return float4(
            (value.x & 0x00000400 ? -1.0 : 0.0) + ((value.x & 0x3FF) / 1024.0),
            (value.x & 0x00200000 ? -1.0 : 0.0) + (((value.x >> 11) & 0x3FF) / 1024.0),
            (value.x & 0x80000000 ? -1.0 : 0.0) + (((value.x >> 22) & 0x1FF) / 512.0),
            0.0);
    }
    else
    {
        return asfloat(value);
    }
}

float4 tfetchTexcoord(uint swappedTexcoords, float4 value, uint semanticIndex)
{
#ifdef SR_VULKAN_BUFFERS
    return semanticIndex < 32 && (swappedTexcoords & (1u << (semanticIndex & 31u))) != 0 ? value.yxwz : value;
#else
    return (swappedTexcoords & (1ull << semanticIndex)) != 0 ? value.yxwz : value;
#endif
}
#endif

float4 cube(float4 value, inout CubeMapData cubeMapData)
{
    uint index = cubeMapData.cubeMapIndex;
    cubeMapData.cubeMapDirections[index] = value.xyz;
    ++cubeMapData.cubeMapIndex;
    
    return float4(0.0, 0.0, 0.0, index);
}

float4 dst(float4 src0, float4 src1)
{
    float4 dest;
    dest.x = 1.0;
    dest.y = src0.y * src1.y;
    dest.z = src0.z;
    dest.w = src1.w;
    return dest;
}

float4 max4(float4 src0)
{
    return max(max(src0.x, src0.y), max(src0.z, src0.w));
}

float2 getPixelCoord(uint resourceDescriptorIndex, float2 texCoord)
{
    return getTexture2DDimensions(g_Texture2DDescriptorHeap[TEX_INDEX(resourceDescriptorIndex)]) * texCoord;
}

float computeMipLevel(float2 pixelCoord)
{
    float2 dx = ddx(pixelCoord);
    float2 dy = ddy(pixelCoord);
    float deltaMaxSqr = max(dot(dx, dx), dot(dy, dy));
    return max(0.0, 0.5 * log2(deltaMaxSqr));
}

#endif

#endif
