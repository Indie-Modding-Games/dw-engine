// What the shaders of a map in layers share: the hours that are shown, their light, and the pictures read at a texel's
// own value.
module map_picture;

import dwe.bindless;

public struct Push {
    // Where on the map, 0 to 1, the front planes open round the player, and one over how wide.
    public float2 clearAt;
    public float2 clearScale;
    // Per hour: the small light picture, its top (0: the hour's pictures are whole) and how much of it is shown.
    public uint light[3];
    public float top[3];
    public float weight[3];
    // What each group of lamps adds, how much more or less of it than the pictures have, and how much of it comes where
    // the evening has lit it.
    public uint lamps[4];
    public float lampChange[4];
    public float lampEvening[4];
    // What the light of the hour is multiplied by: scalars, as a vector would leave a hole before it.
    public float tint[3];
    // How far the evening has gone, 0 to 1, and the moment of it each lamp is lit at, a channel for each group.
    public float evening;
    public uint moments;
    // The noise the haze is made from, and the map's ground.
    public uint hazeNoise;
    public uint hazeGround;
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

// The part of the evening a lamp takes to light up.
static const float LampRise = 0.05;

// How lit the lamps of each group are at a place.
float4 lampsLit(float2 place) {
    if (push.evening <= 0.0 || push.evening >= 1.0) {
        return float4(push.evening > 0.0 ? 1.0 : 0.0);
    }
    const float4 moment = sampleLargest(push.moments, SamplerLinearClamp, place) * (1.0 - LampRise);
    return smoothstep(moment, moment + LampRise, float4(push.evening));
}

static const float3 Brightness = float3(0.2126, 0.7152, 0.0722);

// Light goes on as it is, and off so that no channel ever runs out: a warm wood under a lamp would turn hard red.
float3 changedLight(float3 light, float3 change) {
    return light * exp(min(change, 0.0) / max(light, 0.0001)) + max(change, 0.0);
}

// What stands where the lamps' pictures hold something else is `foreign`: a lamp changes it by no more than its own
// brightness, or what is behind would show on it.
public float3 withLamps(float3 colour, float2 place, bool foreign = false) {
    const float4 lit = lampsLit(place);
    const float most = foreign ? dot(toLinear(colour), Brightness) : 1.0;
    float3 added = float3(0.0);
    [unroll]
    for (int lamp = 0; lamp < 4; ++lamp) {
        const float change = push.lampChange[lamp] + push.lampEvening[lamp] * lit[lamp];
        if (change != 0.0) {
            const float3 light = toLinear(sampleLargest(push.lamps[lamp], SamplerLinearClamp, place).rgb);
            added += change * light * min(1.0, most / max(dot(light, Brightness), 0.0001));
        }
    }
    return any(added != 0.0) ? saturate(toStored(changedLight(toLinear(colour), added))) : colour;
}

float3 hoursTint(float3 colour) {
    return colour * float3(push.tint[0], push.tint[1], push.tint[2]);
}

// A colour of the day at the mix of hours that is shown, where they have a small light picture.
public float3 hoursLight(float3 day, float2 place) {
    float3 colour = float3(0.0);
    [unroll]
    for (int hour = 0; hour < 3; ++hour) {
        if (push.weight[hour] > 0.0) {
            colour += push.weight[hour] * (push.top[hour] > 0.0 ? relit(day, push.light[hour], push.top[hour], place) : day);
        }
    }
    return hoursTint(colour);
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
    return float4(min(hoursTint(colour.rgb), colour.a), colour.a);
}
