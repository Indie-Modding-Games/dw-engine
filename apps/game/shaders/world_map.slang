// The world map's own drawing (apps/game WorldMapDrawer; apps/docs/modules/apps/game.md, «World map»): the sea, the
// chart's pictures, the mist, and the roads, outlines and points as shapes with smooth edges. One draw holds them all,
// in order; the vertex's kind says how its pixels are made. Colours are the 0-1 sRGB-encoded ones of the target.
import dwe.bindless;

struct Push {
    // Pixels to clip space (render::pixelProjection).
    float4x4 projection;
    // The skin's colour for the sea, and how much of it.
    float4 sea;
    // Saturation, contrast, seconds, pixels per unit.
    float4 look;
};

[[vk::push_constant]]
Push push;

// The order of app::MapInk.
static const uint Picture = 0;
static const uint Stroke = 1;
static const uint Disc = 2;
static const uint Fill = 3;
static const uint Sea = 4;
static const uint Mist = 5;

static const uint NoTexture = 0xffffffff;

struct VertexIn {
    [[vk::location(0)]] float2 position;
    // Picture and Mist: the texture's coordinates. Stroke: along and across. Disc: from its middle. Sea: chart units.
    [[vk::location(1)]] float2 local;
    [[vk::location(2)]] float4 shape;
    [[vk::location(3)]] float4 color;
    [[vk::location(4)]] uint2 textures;
    [[vk::location(5)]] uint kind;
};

struct VertexOut {
    float4 position : SV_Position;
    float2 local : TEXCOORD0;
    nointerpolation float4 shape : TEXCOORD1;
    float4 color : COLOR0;
    nointerpolation uint2 textures : TEXCOORD2;
    nointerpolation uint kind : TEXCOORD3;
};

[shader("vertex")]
VertexOut vertexMain(VertexIn input) {
    VertexOut output;
    output.position = mul(push.projection, float4(input.position, 0.0, 1.0));
    output.local = input.local;
    output.shape = input.shape;
    output.color = input.color;
    output.textures = input.textures;
    output.kind = input.kind;
    return output;
}

static const float3 LumaWeights = float3(0.3, 0.59, 0.11);
static const float3 DeepSea = float3(0.09, 0.384, 0.541);

// The colour with another's lightness, pulled back into range without changing it.
float3 withLuma(float3 color, float luma) {
    float3 lit = color + (luma - dot(color, LumaWeights));
    const float least = min(lit.r, min(lit.g, lit.b));
    const float most = max(lit.r, max(lit.g, lit.b));
    if (least < 0.0) {
        lit = luma + (lit - luma) * luma / max(luma - least, 1e-4);
    }
    if (most > 1.0) {
        lit = luma + (lit - luma) * (1.0 - luma) / max(most - luma, 1e-4);
    }
    return lit;
}

float3 inSkinSea(float3 color, float amount) {
    return lerp(color, withLuma(push.sea.rgb, dot(color, LumaWeights)), amount * push.sea.a);
}

// Whole numbers only: a cell must have one value for all its neighbours, however the driver rounds.
float hash(float2 cell) {
    uint2 at = uint2(int2(cell));
    at = at * 1664525u + 1013904223u;
    at.x += at.y * 1664525u;
    at.y += at.x * 1664525u;
    at ^= at >> 16u;
    at.x += at.y * 1664525u;
    return float((at.x ^ (at.x >> 16u)) & 0xffffffu) / 16777216.0;
}

float noise(float2 at) {
    const float2 cell = floor(at);
    const float2 part = smoothstep(0.0, 1.0, at - cell);
    return lerp(lerp(hash(cell), hash(cell + float2(1, 0)), part.x),
                lerp(hash(cell + float2(0, 1)), hash(cell + float2(1, 1)), part.x), part.y);
}

// Open water past the pictures: slow, long swells over the deep.
float4 seaColor(float2 at) {
    const float slow = push.look.z * 0.05;
    const float swell = noise(at * 0.09 + float2(slow, 0.0)) * 0.6 + noise(at * 0.31 - float2(0.0, slow * 1.7)) * 0.4;
    const float crest = smoothstep(0.62, 0.8, noise(float2(at.x * 0.7 + at.y * 0.25, at.y * 1.9) + slow));
    const float3 water = DeepSea * lerp(0.93, 1.07, swell) + crest * 0.018;
    return float4(inSkinSea(water, 1.0), 1.0);
}

float4 pictureColor(VertexOut input) {
    float4 color = sampleSharp(input.textures.x, SamplerLinearClamp, input.local) * input.color;
    if (input.textures.y != NoTexture) {
        // shape: where the picture lies in its sea mask.
        const float2 at = lerp(input.shape.xy, input.shape.zw, input.local);
        const float2 rim = min(at, 1.0 - at) * float2(160.0, 100.0) / 2.6;
        color.a *= smoothstep(0.0, 1.0, saturate(min(rim.x, rim.y)));
        color.rgb = inSkinSea(color.rgb, sampleTexture(input.textures.y, SamplerLinearClamp, at).r);
    }
    return color;
}

// The mist is a sea of rounded clouds: the puffs' tile at three sizes, in chart units, and how much each counts. The
// tile has a height and its slope, 0.5 being flat and 1 this much over the tile.
static const float3 PuffSizes = float3(78.0, 34.0, 11.0);
static const float3 PuffShares = float3(0.5, 0.42, 0.08);
static const float PuffSlope = 6.893;
static const float2 MistDrift = float2(0.12, 0.04);
static const float3 MistLight = float3(-0.501, -0.622, 0.602);
static const float3 MistShade = float3(0.6, 0.69, 0.82);
static const float3 MistShadow = float3(0.03, 0.1, 0.17);

// Height, then slope to the right and down.
float3 puffs(uint texture, float2 units, float size) {
    const float3 texel = sampleTexture(texture, SamplerLinearRepeat, units / size).rgb;
    return float3(texel.x, (texel.yz * 2.0 - 1.0) * PuffSlope / size);
}

float3 mistField(uint texture, float2 units) {
    const float2 at = units + push.look.z * MistDrift;
    return puffs(texture, at, PuffSizes.x) * PuffShares.x + puffs(texture, at, PuffSizes.y) * PuffShares.y +
           puffs(texture, at, PuffSizes.z) * PuffShares.z;
}

float mistDepth(VertexOut input, float2 units, float height) {
    const float2 at = (units - input.shape.xy) / input.shape.zw;
    const float cover = sampleTexture(input.textures.x, SamplerLinearClamp, at).r;
    const float inside = smoothstep(0.7, 0.95, cover) * 0.9 - smoothstep(0.25, 0.0, cover) * 1.5;
    return cover * 1.45 + (height - 0.5) * 3.6 - 0.85 + inside;
}

// How the clouds round off towards their rim.
float mistRound(VertexOut input, float2 units, float3 field, float2 away) {
    return sqrt(saturate(mistDepth(input, units + away, field.x + dot(field.yz, away)) / 0.8));
}

float3 mistLit(VertexOut input, float2 units, float3 field) {
    const float reach = 0.35;
    const float2 across = float2(reach, 0.0);
    const float2 down = float2(0.0, reach);
    const float2 rim = float2(mistRound(input, units, field, across) - mistRound(input, units, field, -across),
                              mistRound(input, units, field, down) - mistRound(input, units, field, -down)) /
                       (2.0 * reach);
    const float3 normal = normalize(float3(-(field.yz * 8.5 + rim * 1.5), 1.0));
    const float lit = smoothstep(-0.15, 0.95, dot(normal, MistLight));
    return lerp(MistShade, float3(1.0), lit) * lerp(0.84, 1.0, smoothstep(0.3, 0.65, field.x));
}

// The mist, and its soft shadow on the land to the south-east.
float4 mistColor(VertexOut input) {
    const float2 units = input.shape.xy + input.local * input.shape.zw;
    const float3 field = mistField(input.textures.y, units);
    const float mist = smoothstep(0.0, 0.3, mistDepth(input, units, field.x));
    float shadow = 0.0;
    for (int step = 1; step <= 3; ++step) {
        shadow += smoothstep(-0.15, 0.35, mistDepth(input, units - float2(0.85, 1.15) * step, field.x)) / 3.0;
    }
    shadow *= 0.45 * (1.0 - mist);
    const float alpha = mist + shadow;
    const float3 lit = mistLit(input, units, field);
    return float4((lit * mist + MistShadow * shadow) / max(alpha, 1e-4), alpha * input.color.a);
}

// How far a pixel is out of a stroke. shape: half its width, a dash's length, a dash with its gap, softness.
float outOfStroke(VertexOut input) {
    float along = 0.0;
    if (input.shape.z > 0.0) {
        const float halfDash = input.shape.y * 0.5;
        const float at = input.local.x - halfDash;
        along = max(abs(at - round(at / input.shape.z) * input.shape.z) - halfDash, 0.0);
    }
    return length(float2(along, input.local.y)) - input.shape.x;
}

// shape: the radius, half the ring's width (0 fills it), how much taller than wide, softness.
float outOfDisc(VertexOut input) {
    const float away = length(input.local * float2(1.0, input.shape.z));
    return input.shape.y > 0.0 ? abs(away - input.shape.x) - input.shape.y : away - input.shape.x;
}

float covered(float outside, float softness) {
    return softness > 0.0 ? pow(saturate(1.0 - outside / softness), 2.0) : saturate(0.5 - outside);
}

float4 inkColor(VertexOut input) {
    switch (input.kind) {
    case Picture:
        return pictureColor(input);
    case Sea:
        return seaColor(input.local);
    case Mist:
        return mistColor(input);
    case Stroke:
        return float4(input.color.rgb, input.color.a * covered(outOfStroke(input), input.shape.w));
    case Disc:
        return float4(input.color.rgb, input.color.a * covered(outOfDisc(input), input.shape.w));
    default:
        return input.color;
    }
}

[shader("fragment")]
float4 fragmentMain(VertexOut input) : SV_Target {
    float4 color = inkColor(input);
    const float luma = dot(color.rgb, LumaWeights);
    color.rgb = saturate((lerp(float3(luma), color.rgb, push.look.x) - 0.5) * push.look.y + 0.5);
    return color;
}
