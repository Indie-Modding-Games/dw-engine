// The layers of a finished map picture (render::MapLayeredPicture, docs/formats/map-layers.md): the ground, the
// planes behind and in front of it and the pieces that move over it. A picture is the day's, seen at the other hours
// through a small light picture, or one whole picture per hour; while the hour changes the finished colours mix. What
// the lamps add at another level than the pictures' goes on in linear light. Pictures come multiplied by their alpha,
// so filtering brings no rim in.
import dwe.bindless;
import map_picture;
import water_noise;

struct VertexIn {
    [[vk::location(0)]] float4 position;
    [[vk::location(1)]] float2 uv;
    // Where on the map, 0 to 1, its light is read.
    [[vk::location(2)]] float2 place;
    // The picture of each hour, and the flags below.
    [[vk::location(3)]] uint2 dayAndDusk;
    [[vk::location(4)]] uint2 nightAndFlags;
    // The part of the picture that may be read, 0 to 1.
    [[vk::location(5)]] float4 part;
    // What the colours are multiplied by, and the opacity.
    [[vk::location(6)]] float2 tint;
    // How wide the row is of the nearest one, and how far across the picture it has gone.
    [[vk::location(7)]] float2 row;
};

struct VertexOut {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float2 place : TEXCOORD1;
    nointerpolation uint4 pictures : TEXCOORD2;
    nointerpolation float4 part : TEXCOORD3;
    float2 tint : TEXCOORD4;
    float2 row : TEXCOORD5;
};

// The picture goes on sideways.
static const uint LayerRepeats = 1;
// Nothing is behind: the pixel is drawn whole.
static const uint LayerSolid = 2;
// The lamps light it.
static const uint LayerLit = 4;
// It opens round the player.
static const uint LayerClears = 8;
// A loose point, without a picture: `part` is its colour, an alpha of 0 there adds its light, and `row.y` is how much of
// it is empty inside. One the lamps light is a drop of water, with the light of the hour where it is.
static const uint LayerPoint = 16;
// The shadows of the clouds: the first picture is the noise of the water, the second the map's ground, and `row` how far
// the clouds have gone.
static const uint LayerCloud = 32;
// Has its own light: one picture, the same at every hour.
static const uint LayerGlow = 64;
// It is not in the lamps' pictures.
static const uint LayerForeign = 128;
// A part of an insect: `row.x` says which, `part` is its colour and how dark the rim of a wing is. A wing goes from its
// hinge, 0, to its tip, 1, across, and from the front of the insect, -1, to its back, 1.
static const uint LayerInsect = 256;
// The haze over the far ground: the pictures and `row` as a cloud's shadow has them, and `tint.x` how far it is.
static const uint LayerHaze = 512;
// Its colour by day; the light of the hour changes it.
static const float3 HazeColour = float3(0.68, 0.74, 0.66);
static const int HazeSteps = 8;
// render::InsectShape.
static const float InsectScaledWing = 1.0;
static const float InsectClearWing = 2.0;
static const float InsectLeatherWing = 3.0;
// How much of a front plane is left right over the player, and from where on it grows back.
static const float ClearLeast = 0.2;
static const float ClearFrom = 0.45;

// The haze in the light of the hour, one for the whole map: the light picture has the leaves and the shadows in it, and
// place by place they would show through.
float4 hazeLight(uint ground) {
    float4 sum = float4(0.0);
    for (int step = 0; step < HazeSteps * HazeSteps; ++step) {
        const float2 place = (float2(step % HazeSteps, step / HazeSteps) + 0.5) / HazeSteps;
        sum += float4(hoursLight(HazeColour, place), 1.0) * (sampleLargest(ground, SamplerLinearClamp, place).a + 0.001);
    }
    return sum / sum.w;
}

[shader("vertex")]
VertexOut vertexMain(VertexIn input) {
    VertexOut output;
    output.position = input.position;
    output.uv = input.uv;
    output.place = input.place;
    output.pictures = uint4(input.dayAndDusk, input.nightAndFlags);
    output.part = (input.nightAndFlags.y & LayerHaze) != 0 ? hazeLight(input.dayAndDusk.y) : input.part;
    output.tint = input.tint;
    output.row = input.row;
    return output;
}

// How much of a loose point covers here; an ellipse when it is not as high as it is wide.
float pointCovers(VertexOut input) {
    const float away = dot(input.uv, input.uv);
    const float hollow = input.row.y;
    if (hollow > 0.0) {
        const float out = sqrt(away);
        return saturate((1.0 - out) / 0.3) * saturate((out - hollow) / 0.3);
    }
    if ((input.pictures.w & LayerLit) != 0) {
        return pow(saturate(1.0 - away), 1.5);
    }
    return input.part.a > 0.0 ? smoothstep(1.0, 0.6, away) : pow(saturate(1.0 - away), 2.0);
}

float4 pointColour(VertexOut input) {
    float3 colour = input.part.rgb;
    if ((input.pictures.w & LayerLit) != 0) {
        const float2 place = saturate(input.place);
        colour = withLamps(hoursLight(colour, place), place);
    }
    return float4(colour * input.tint.x, input.part.a) * pointCovers(input) * input.tint.y;
}

// How far out of a turned ellipse a place is: 0 on its edge, -1 in its middle.
float outOfLobe(float2 at, float2 middle, float2 radii, float turn) {
    const float2 from = at - middle;
    const float2 along = float2(cos(turn), sin(turn));
    return length(float2(dot(from, along), dot(from, float2(-along.y, along.x))) / radii) - 1.0;
}

// The wing of a bat, with three hollows in its back edge.
float outOfLeather(float2 at) {
    const float front = -0.75 + 0.9 * pow(abs(at.x - 0.45), 1.6);
    const float back = 0.75 - 0.7 * at.x - 0.4 * abs(sin(at.x * 9.42));
    return max(front - at.y, at.y - back) * 0.8;
}

float4 insectColour(VertexOut input) {
    const float2 at = input.uv;
    const float shape = input.row.x;
    float out = length(at) - 1.0;
    if (shape == InsectLeatherWing) {
        out = max(outOfLeather(at), at.x - 0.98);
    } else if (shape == InsectClearWing) {
        out = min(outOfLobe(at, float2(0.5, -0.38), float2(0.5, 0.2), -0.12), outOfLobe(at, float2(0.47, 0.28), float2(0.47, 0.24), 0.2));
    } else if (shape == InsectScaledWing) {
        out = min(outOfLobe(at, float2(0.5, -0.4), float2(0.6, 0.34), -0.6), outOfLobe(at, float2(0.36, 0.34), float2(0.46, 0.4), 0.7));
    }
    const float soft = max(1.6 * fwidth(out), 0.0001);
    const float covers = saturate(0.5 - out / soft);
    // The rim goes round the far end of the wing only, and the scales are paler by the hinge.
    const float rim = input.part.a * smoothstep(-0.36, -0.1, out) * smoothstep(0.45, 0.85, length(at));
    float3 colour = input.part.rgb * lerp(1.12, 0.74, saturate(at.x)) * (1.0 - 0.85 * rim);
    const float2 place = saturate(input.place);
    colour = withLamps(hoursLight(saturate(colour), place), place, true);
    return float4(colour * input.tint.x, 1.0) * covers * input.tint.y;
}

// Soft wide shadows of two sizes, that go at their own pace so that their shapes change. The sky takes none.
float4 cloudShadow(VertexOut input) {
    const float2 wide = input.uv + input.row;
    const float2 narrow = input.uv * 0.8 + input.row * 1.5 + 190.0;
    const float cloud = noisesAt(input.pictures.x, wide.x, wide.y).x + 0.5 * noisesAt(input.pictures.x, narrow.x, narrow.y).y;
    const float shade = smoothstep(-0.1, 1.3, cloud) * input.tint.y * sampleLargest(input.pictures.y, SamplerLinearClamp, input.place).a;
    return float4(float3(0.0, 0.08, 0.2) * shade, shade);
}

// Banks of two sizes that go at their own pace. The sky takes none.
float4 hazeColour(VertexOut input) {
    const float2 wide = input.uv + input.row;
    const float2 narrow = input.uv * 2.1 + input.row * 1.6 + 70.0;
    const float bank = noisesAt(input.pictures.x, wide.x, wide.y).x + 0.5 * noisesAt(input.pictures.x, narrow.x, narrow.y).y;
    const float2 place = saturate(input.place);
    const float covers = lerp(0.45, 1.0, smoothstep(-1.2, 1.2, bank)) * smoothstep(0.0, 1.0, input.tint.x) * input.tint.y *
                         sampleLargest(input.pictures.y, SamplerLinearClamp, place).a;
    return float4(input.part.rgb * covers, covers);
}

[shader("fragment")]
float4 fragmentMain(VertexOut input) : SV_Target {
    const uint flags = input.pictures.w;
    if ((flags & LayerPoint) != 0) {
        return pointColour(input);
    }
    if ((flags & LayerInsect) != 0) {
        return insectColour(input);
    }
    if ((flags & LayerCloud) != 0) {
        return cloudShadow(input);
    }
    if ((flags & LayerHaze) != 0) {
        return hazeColour(input);
    }
    const bool repeats = (flags & LayerRepeats) != 0;
    const float2 uv = float2(input.uv.x / input.row.x + input.row.y, input.uv.y);
    if (any(uv < input.part.xy) || any(uv > input.part.zw)) {
        return float4(0.0);
    }
    const float2 place = saturate(input.place);
    float4 colour = (flags & LayerGlow) != 0 ? sampleCrisp(input.pictures.x, uv, input.part, repeats)
                                             : hoursColour(input.pictures.xyz, uv, input.part, repeats, place);
    if ((flags & LayerLit) != 0 && colour.a > 0.0) {
        colour.rgb = withLamps(saturate(colour.rgb / colour.a), place, (flags & LayerForeign) != 0) * colour.a;
    }
    if ((flags & LayerClears) != 0) {
        const float away = length((input.place - push.clearAt) * push.clearScale);
        colour *= lerp(ClearLeast, 1.0, smoothstep(ClearFrom, 1.0, away));
    }
    colour = float4(colour.rgb * input.tint.x, colour.a) * input.tint.y;
    return (flags & LayerSolid) != 0 ? float4(colour.rgb, 1.0) : colour;
}
