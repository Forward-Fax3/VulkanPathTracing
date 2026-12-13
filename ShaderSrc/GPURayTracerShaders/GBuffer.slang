#include "Core.slangh"
#include "gltfData.slangh"
#include "SharedShaderStructs.slangh"

#include "NRD.hlsli"

struct PushConstantData
{
    uint64_t mainBufferData;
    GeometryDescriptor* geometryData;
    MaterialData* materialData;
    DrawData* drawData;
    float3* vertexPositions;
    uint2 resolution;
    float nearPlane;
};

struct VSOut
{
    float4 position : SV_Position;
    float3 worldPos : WORLD_POS;
    float3 normal   : NORMAL;
    float4 tangent  : TANGENT;
    float4 colour   : COLOR;
    float2 uv0      : TEXCOORD0;
    float2 uv1      : TEXCOORD1;
    nointerpolation uint drawIndex : DRAW_INDEX;
};

struct GBufferOut
{
    float  viewZ           : SV_Target0;
    float4 motion          : SV_Target1;
    float4 normalRoughness : SV_Target2;
    float4 diffFactor      : SV_Target3;
    float4 specFactor      : SV_Target4;
    float4 emission        : SV_Target5;
    float4 baseColourMetal : SV_Target6;
    float4 normals         : SV_Target7;
};

[[push_constant]] ConstantBuffer<PushConstantData> PC;

[[vk::binding(0, 0)]]
ConstantBuffer<GeneralData> PerFrameData;
[[vk::binding(1, 0)]]
SamplerState textureSampler;
[[vk::binding(2, 0)]]
Texture2DArray<float4> colourTextures;
[[vk::binding(3, 0)]]
Texture2DArray<float4> normalTextures;
[[vk::binding(4, 0)]]
Texture2DArray<float2> metallicRoughnessTextures;
[[vk::binding(5, 0)]]
Texture2DArray<float3> emissiveTextures;

static const float MATERIAL_ID_DEFAULT = 0.0f;
static const float MATERIAL_ID_METAL   = 1.0f;

static const bool FLIP_FRONT_FACE = false;

float2 OctWrap(float2 v)
{
    return (1.0f - abs(v.yx)) * select(v >= 0.0f, 1.0f, -1.0f);
}

float2 EncodeOctahedral(float3 n)
{
    n /= abs(n.x) + abs(n.y) + abs(n.z);
    return n.z >= 0.0f ? n.xy : OctWrap(n.xy);
}

float3x3 NormalMatrix(float4x4 m, out float det)
{
    const float3 r0 = m[0].xyz, r1 = m[1].xyz, r2 = m[2].xyz;
    det = dot(r0, cross(r1, r2));
    const float3x3 cofactor = float3x3(cross(r1, r2), cross(r2, r0), cross(r0, r1));
    return cofactor * (det < 0.0f ? -1.0f : 1.0f);
}

float2 ProjectToRasterPixel(float4x4 worldToClip, float3 p)
{
    const float4 clip = mul(float4(p, 1.0f), worldToClip);

    return (clip.xy / clip.w * 0.5f + 0.5f) * float2(PC.resolution);
}

[shader("vertex")]
VSOut VSMain(uint localVertex : SV_VertexID,
    uint globalVertex : SV_VulkanVertexID,
    uint drawIndex : SV_VulkanInstanceID)
{
    const DrawData draw = PC.drawData[drawIndex];
    const GeometryDescriptor geometry = PC.geometryData[draw.geometryIndex];

    const float3 position = PC.vertexPositions[globalVertex];
    const VertexData vertex = reinterpret<VertexData*>(PC.mainBufferData + geometry.vertexOffset)[localVertex];

    float det;
    const float3x3 normalMatrix = NormalMatrix(draw.model, det);

    VSOut o;
    o.worldPos  = mul(float4(position, 1.0f), draw.model).xyz;
    o.normal    = mul(vertex.normal, normalMatrix);
    o.tangent   = float4(mul(vertex.tangent.xyz, (float3x3)draw.model), vertex.tangent.w);
    o.colour    = vertex.colour;
    o.uv0       = vertex.UV[0];
    o.uv1       = vertex.UV[1];
    o.drawIndex = drawIndex;

    float4 clip = mul(float4(o.worldPos, 1.0f), PerFrameData.worldToClip);

    clip.xy -= 2.0f * PerFrameData.cameraJitter / float2(PC.resolution) * clip.w;

    clip.z = PC.nearPlane;

    o.position = clip;
    return o;
}

GBufferOut ShadeGBuffer(VSOut input, bool isFrontFace, uint2 pixel, bool alphaTested)
{
    const DrawData draw = PC.drawData[input.drawIndex];
    const GeometryDescriptor geometry = PC.geometryData[draw.geometryIndex];

    MaterialData mat;
    if (geometry.materialIndex != 0xFFFFFFFFUL)
        mat = PC.materialData[geometry.materialIndex];
    else
    {
        mat.baseColourTextureIndex = 0xFFFFFFFFUL;
        mat.baseColourFactor = float4(1.0f);
        mat.normalTextureIndex = 0xFFFFFFFFUL;
        mat.metallicRoughnessTextureIndex = 0xFFFFFFFFUL;
        mat.metallicFactor = 0.0f;
        mat.roughnessFactor = 0.5f;
        mat.emissiveTextureIndex = 0xFFFFFFFFUL;
        mat.emissiveFactor = float3(0.0f);
    }

    const float2 uvs[2] = { input.uv0, input.uv1 };
    const float3 cameraOrigin = mul(float4(0.0f, 0.0f, 0.0f, 1.0f), PerFrameData.invViewMatrix).xyz;
    const float3 negRayDir = normalize(cameraOrigin - input.worldPos);
    const float viewZ = mul(float4(input.worldPos, 1.0f), PerFrameData.worldToView).z;

    float4 colour4 = input.colour * mat.baseColourFactor;
    if (mat.baseColourTextureIndex != 0xFFFFFFFFUL)
        colour4 *= colourTextures.SampleLevel(textureSampler, float3(uvs[mat.baseColourTextureCoords], mat.baseColourTextureIndex), 0.0f);

    if (alphaTested)
    {
        float det;
        NormalMatrix(draw.model, det);
        const bool frontFacing = (isFrontFace != (det < 0.0f)) != FLIP_FRONT_FACE;
        if (!frontFacing)
            discard;

        if (colour4.w < 1.0f)
        {
            uint seed = PCGHash(PerFrameData.randSeed ^ PCGHash(pixel.x + pixel.y * PC.resolution.x) ^ asuint(viewZ));
            if (Rand(seed) > colour4.w)
                discard;
        }
    }

    float3 geometricNormal = cross(ddx(input.worldPos), ddy(input.worldPos));
    float3 hitNormal = normalize(input.normal);
    if (dot(geometricNormal, geometricNormal) > 1e-30f)
        geometricNormal = normalize(geometricNormal);
    else
        geometricNormal = hitNormal;

    float3 tangent = input.tangent.xyz;
    tangent -= hitNormal * dot(hitNormal, tangent);
    float3 bitangent;
    if (dot(tangent, tangent) > 1e-8f)
    {
        tangent = normalize(tangent);

        float det;
        NormalMatrix(draw.model, det);
        const float mirrored = det < 0.0f ? -1.0f : 1.0f;
        const float handedness = input.tangent.w < 0.0f ? -1.0f : 1.0f;
        bitangent = cross(hitNormal, tangent) * handedness * mirrored;
    }
    else
        BuildOrthonormalBasis(hitNormal, tangent, bitangent);

    if (dot(-negRayDir, geometricNormal) > 0.0f)
        geometricNormal = -geometricNormal;

    if (dot(hitNormal, geometricNormal) < 0.0f)
    {
        hitNormal = -hitNormal; tangent = -tangent; bitangent = -bitangent;
    }

    if (mat.normalTextureIndex != 0xFFFFFFFFUL)
    {
        const float3 normalTexXYZ = normalTextures.SampleLevel(textureSampler, float3(uvs[mat.normalTextureCoords], mat.normalTextureIndex), 0.0f).xyz * 2.0f - 1.0f;
        const float3x3 TBN = float3x3(tangent, normalize(bitangent), hitNormal);
        hitNormal = normalize(mul(normalTexXYZ, TBN));
    }

    const float nv = dot(hitNormal, negRayDir);
    if (nv < 1e-3f)
        hitNormal = normalize(hitNormal + negRayDir * (1e-3f - nv));

    float metallicness = mat.metallicFactor;
    float roughness = mat.roughnessFactor;
    if (mat.metallicRoughnessTextureIndex != 0xFFFFFFFFUL)
    {
        const float2 metallicRoughness = metallicRoughnessTextures.SampleLevel(textureSampler, float3(uvs[mat.metallicRoughnessTextureCoords], mat.metallicRoughnessTextureIndex), 0.0f).xy;
        metallicness *= metallicRoughness.x;
        roughness *= metallicRoughness.y;
    }
    roughness = max(roughness, 0.03f);

    float3 emissive = mat.emissiveFactor;
    if (mat.emissiveTextureIndex != 0xFFFFFFFFUL && (emissive.x > 0.0f || emissive.y > 0.0f || emissive.z > 0.0f))
        emissive *= emissiveTextures.SampleLevel(textureSampler, float3(uvs[mat.emissiveTextureCoords], mat.emissiveTextureIndex), 0.0f).xyz;

    const float3 albedo = colour4.xyz;
    const float3 F0 = lerp(float3(0.04f), albedo, metallicness);

    float3 diffFactor, specFactor;
    NRD_MaterialFactors(hitNormal, negRayDir, albedo * (1.0f - metallicness), F0, roughness, diffFactor, specFactor);

    const float viewZPrev = mul(float4(input.worldPos, 1.0f), PerFrameData.preWorldToView).z;
    float3 motion;
    motion.xy = ProjectToRasterPixel(PerFrameData.preWorldToClip, input.worldPos) - ProjectToRasterPixel(PerFrameData.worldToClip, input.worldPos);
    motion.z  = viewZPrev - viewZ;

    GBufferOut o;
    o.viewZ           = viewZ;
    o.motion          = float4(motion, 0.0f);
    o.normalRoughness = NRD_FrontEnd_PackNormalAndRoughness(hitNormal, roughness, metallicness > 0.5f ? MATERIAL_ID_METAL : MATERIAL_ID_DEFAULT);
    o.diffFactor      = float4(diffFactor, 0.0f);
    o.specFactor      = float4(specFactor, 0.0f);
    o.emission        = float4(emissive, 0.0f);
    o.baseColourMetal = float4(albedo, metallicness);
    o.normals         = float4(EncodeOctahedral(hitNormal), EncodeOctahedral(geometricNormal));
    return o;
}

[shader("fragment")]
GBufferOut PSOpaque(VSOut input, bool isFrontFace : SV_IsFrontFace, float4 fragCoord : SV_Position)
{
    return ShadeGBuffer(input, isFrontFace, uint2(fragCoord.xy), false);
}

[shader("fragment")]
GBufferOut PSAlphaTested(VSOut input, bool isFrontFace : SV_IsFrontFace, float4 fragCoord : SV_Position)
{
    return ShadeGBuffer(input, isFrontFace, uint2(fragCoord.xy), true);
}
