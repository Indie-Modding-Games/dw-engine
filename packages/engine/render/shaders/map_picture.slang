// What the shaders of a map in layers share: the hours that are shown, their light, and the pictures read at a texel's
// own value.
module map_picture;

import dwe.bindless;

public struct Push {
    // Per hour: the small light picture, its top (0: the hour's pictures are whole) and how much of it is shown.
    public uint light[3];
    public float top[3];
    public float weight[3];
    // What each group of lamps adds, and how much more or less of it than the pictures have.
    public uint lamps[4];
    public float lampChange[4];
    // Where on the map, 0 to 1, the front planes open round the player, and one over how wide.
    public float2 clearAt;
    public float2 clearScale;
};

[[vk::push_constant]]
public Push push;

// The constant of the light pictures' formula (assets::RelightOffset).
public static const float RelightOffset = 0.08;

// Catmull-Rom in five bilinear taps, the corners left out: a texel's own value at its centre.
public float4 sampleCrisp(uint picture, float2 uv, float4 part, bool repeats) {
    uint width;
    uint height;
    gTextures[NonUniformResourceIndex(picture)].GetDimensions(width, height);
    const float2 size = float2(width, height);
    const float2 texel = uv * size;
    const float2 centre = floor(texel - 0.5) + 0.5;
    const float2 f = texel - centre;
    const float2 before = f * (-0.5 + f * (1.0 - 0.5 * f));
    const float2 first = 1.0 + f * f * (-2.5 + 1.5 * f);
    const float2 second = f * (0.5 + f * (2.0 - 1.5 * f));
    const float2 after = f * f * (-0.5 + 0.5 * f);
    const float2 middle = first + second;
    const float2 low = part.xy + 0.5 / size;
    const float2 high = part.zw - 0.5 / size;
    const float2 at0 = clamp((centre - 1.0) / size, low, high);
    const float2 at1 = clamp((centre + second / middle) / size, low, high);
    const float2 at2 = clamp((centre + 2.0) / size, low, high);
    const uint sampler = repeats ? SamplerLinearRepeat : SamplerLinearClamp;
    const float4 sum = middle.x * middle.y * sampleLargest(picture, sampler, at1) +
                       before.x * middle.y * sampleLargest(picture, sampler, float2(at0.x, at1.y)) +
                       after.x * middle.y * sampleLargest(picture, sampler, float2(at2.x, at1.y)) +
                       middle.x * before.y * sampleLargest(picture, sampler, float2(at1.x, at0.y)) +
                       middle.x * after.y * sampleLargest(picture, sampler, float2(at1.x, at2.y));
    const float total = middle.x * middle.y + (before.x + after.x) * middle.y + middle.x * (before.y + after.y);
    const float4 value = saturate(sum / total);
    return float4(min(value.rgb, value.a), value.a);
}

public float3 toLinear(float3 c) {
    return select(c <= 0.04045, c / 12.92, pow((c + 0.055) / 1.055, 2.4));
}

public float3 toStored(float3 c) {
    return select(c <= 0.0031308, c * 12.92, 1.055 * pow(max(c, 0.0), 1.0 / 2.4) - 0.055);
}

public float3 relit(float3 day, uint light, float top, float2 place) {
    const float3 value = sampleLargest(light, SamplerLinearClamp, place).rgb;
    return saturate((day + RelightOffset) * top * value * value - RelightOffset);
}

public float3 withLamps(float3 colour, float2 place) {
    float3 added = float3(0.0);
    [unroll]
    for (int lamp = 0; lamp < 4; ++lamp) {
        if (push.lampChange[lamp] != 0.0) {
            added += push.lampChange[lamp] * toLinear(sampleLargest(push.lamps[lamp], SamplerLinearClamp, place).rgb);
        }
    }
    return any(added != 0.0) ? saturate(toStored(max(toLinear(colour) + added, 0.0))) : colour;
}

// The picture of each hour at the mix that is shown.
public float4 hoursColour(uint3 pictures, float2 uv, float4 part, bool repeats, float2 place) {
    float4 dayColour = float4(0.0);
    bool dayRead = false;
    float4 colour = float4(0.0);
    [unroll]
    for (int hour = 0; hour < 3; ++hour) {
        if (push.weight[hour] <= 0.0) {
            continue;
        }
        float4 value;
        if (pictures[hour] == pictures.x) {
            if (!dayRead) {
                dayColour = sampleCrisp(pictures.x, uv, part, repeats);
                dayRead = true;
            }
            value = dayColour;
            if (push.top[hour] > 0.0 && value.a > 0.0) {
                value.rgb = relit(value.rgb / value.a, push.light[hour], push.top[hour], place) * value.a;
            }
        } else {
            value = sampleCrisp(pictures[hour], uv, part, repeats);
        }
        colour += push.weight[hour] * value;
    }
    return colour;
}
