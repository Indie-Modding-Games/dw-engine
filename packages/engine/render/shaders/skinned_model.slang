// Skinned models (render::ModelRenderer): each vertex follows one or more joints, whose matrices (already multiplied
// by the instance's world transform) come from the upload ring through a device address. Lit like the original:
// ambient plus three directional lights, where 1.0 leaves the texel as it is and the light may brighten it up to 2x.
import dwe.bindless;

// The matrices behind the device addresses are read as four vectors (its columns, as glm writes them) and the structs behind them are flat,
// with the addresses as plain 64-bit numbers in the push constants: the shader compiler of the Mali driver of the
// Pixel 9 Pro Fold crashed on the SPIR-V that Slang writes for a float4x4 or an array in memory behind a typed pointer.
float4x4 matrixOf(float4 row0, float4 row1, float4 row2, float4 row3) {
    // The vectors are the columns of the matrix in memory (glm), which a float4x4 in a buffer is read from.
    return transpose(float4x4(row0, row1, row2, row3));
}

struct Frame {
    float4 viewProjection0;
    float4 viewProjection1;
    float4 viewProjection2;
    float4 viewProjection3;
    // Three lights, flat (see matrixOf): direction (the way the light travels, in world space), then color (w unused).
    float4 lightDirection0;
    float4 lightColor0;
    float4 lightDirection1;
    float4 lightColor1;
    float4 lightDirection2;
    float4 lightColor2;
    float4 ambient;
};

// Material flags, as render::ModelRenderer sets them.
static const uint FlagUnlit = 1;
static const uint FlagMask = 2;
// The texture filter (render::TextureFilter) blends texels: linear samplers, with the mip chain and anisotropy.
static const uint FlagSmooth = 4;

struct Push {
    // Four vectors per joint, the columns of its matrix: world * joint * inverse bind.
    uint64_t joints;
    uint64_t frame;
    float4 baseColor;
    uint texture;
    uint flags;
    float alphaCutoff;
    // The alpha the blend equation uses (0.5 average, 1 add or subtract, 0.25 add a quarter); 1 when opaque.
    float blendAlpha;
    // How far each texel that is not black moves to white, per channel (render::ModelInstance::lift).
    float4 lift;
    // The texel coordinates' offset in texture units (render::ModelInstance::texelOffset); a texture
    // with one repeats.
    float2 uvOffset;
    float2 padding;
};

[[vk::push_constant]]
Push push;

float4x4 jointMatrix(uint joint) {
    const uint at = joint * 4;
    return matrixOf(((float4*)push.joints)[at], ((float4*)push.joints)[at + 1], ((float4*)push.joints)[at + 2], ((float4*)push.joints)[at + 3]);
}

struct VertexIn {
    [[vk::location(0)]] float3 position;
    [[vk::location(1)]] float3 normal;
    [[vk::location(2)]] float2 uv;
    [[vk::location(3)]] float4 color;
    [[vk::location(4)]] uint4 joints;
    [[vk::location(5)]] float4 weights;
};

struct VertexOut {
    float4 position : SV_Position;
    float3 normal : NORMAL0;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
};

Frame* frameOf() {
    return (Frame*)push.frame;
}

[shader("vertex")]
VertexOut vertexMain(VertexIn input) {
    float4x4 skin = jointMatrix(input.joints.x) * input.weights.x + jointMatrix(input.joints.y) * input.weights.y +
                    jointMatrix(input.joints.z) * input.weights.z + jointMatrix(input.joints.w) * input.weights.w;
    Frame* frame = frameOf();
    VertexOut output;
    float4 world = mul(skin, float4(input.position, 1.0));
    output.position = mul(matrixOf(frame->viewProjection0, frame->viewProjection1, frame->viewProjection2,
                              frame->viewProjection3),
                    world);
    output.normal = mul(skin, float4(input.normal, 0.0)).xyz;
    output.uv = input.uv + push.uvOffset;
    output.color = input.color;
    return output;
}

[shader("fragment")]
float4 fragmentMain(VertexOut input) : SV_Target {
    Frame* frame = frameOf();
    const bool repeat = any(push.uvOffset != 0.0);
    uint sampler = repeat ? SamplerNearestRepeat : SamplerNearestClamp;
    if ((push.flags & FlagSmooth) != 0) {
        sampler = repeat ? SamplerLinearRepeat : SamplerLinearClamp;
    }
    float4 texel = sampleTexture(push.texture, sampler, input.uv);
    if ((push.flags & FlagMask) != 0 && texel.a < push.alphaCutoff) {
        discard;
    }
    if (any(texel.rgb > 0.0)) {
        texel.rgb += push.lift.rgb * (1.0 - texel.rgb);
    }
    float3 color = texel.rgb * input.color.rgb * push.baseColor.rgb;
    if ((push.flags & FlagUnlit) == 0) {
        // A degenerate normal (a joint scaled to zero) gets only the ambient light instead of NaN.
        float normalLength = length(input.normal);
        float3 normal = normalLength > 0.0 ? input.normal / normalLength : float3(0.0);
        float3 light = frame->ambient.rgb;
        light += max(dot(normal, -frame->lightDirection0.xyz), 0.0) * frame->lightColor0.rgb;
        light += max(dot(normal, -frame->lightDirection1.xyz), 0.0) * frame->lightColor1.rgb;
        light += max(dot(normal, -frame->lightDirection2.xyz), 0.0) * frame->lightColor2.rgb;
        color *= clamp(light, 0.0, 2.0);
    }
    return float4(min(color, 1.0), push.blendAlpha);
}
