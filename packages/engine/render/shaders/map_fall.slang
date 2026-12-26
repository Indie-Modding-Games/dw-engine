// The painted falls of a map in layers and the water they churn where they land (render::MapLayeredFalls,
// apps/docs/formats/map-layers.md). A fall reads its unrolled picture in pieces cut from anywhere in it, in two layers
// that never fall in step, so no loop shows. Its foot is computed: foam that boils and drifts off, rings, drops and mist.
import dwe.bindless;
import map_picture;
import water_noise;

struct VertexIn {
    // Clip space, and where on the map, 0 to 1.
    [[vk::location(0)]] float4 place;
    // Background pixels from the corner of the fall's box, and the box's size.
    [[vk::location(1)]] float4 at;
    // The way from the eye, in units, and how far down the water is.
    [[vk::location(2)]] float4 ray;
    // The eye, and how far the current goes in a second.
    [[vk::location(3)]] float4 eyeAndCurrent;
    // The middle of the foot on the water, and from there to its right end.
    [[vk::location(4)]] float4 foot;
    // The left end of the foot from the corner of the box, in background pixels, and the right one.
    [[vk::location(5)]] float4 line;
    // Seconds, how many pictures the water falls in one, how many pixels a picture is long, and what tells it from others.
    [[vk::location(6)]] float4 now;
    // Its picture of each hour and that of the flows; the noise, the lace, where water is seen, and 1 for the foot.
    [[vk::location(7)]] uint4 pictures;
    [[vk::location(8)]] uint4 made;
};

struct VertexOut {
    float4 position : SV_Position;
    float2 place : TEXCOORD0;
    float4 at : TEXCOORD1;
    float4 ray : TEXCOORD2;
    nointerpolation float4 eyeAndCurrent : TEXCOORD3;
    nointerpolation float4 foot : TEXCOORD4;
    nointerpolation float4 line : TEXCOORD5;
    nointerpolation float4 now : TEXCOORD6;
    nointerpolation uint4 pictures : TEXCOORD7;
    nointerpolation uint4 made : TEXCOORD8;
};

// assets::FlowLight.
static const float FlowLight = 2.0;
// Its picture goes on along the water.
static const float4 Endless = float4(-1.0e6, 0.0, 1.0e6, 1.0);
// The part of the picture a piece is, and the end of it that fades into the next.
static const float Piece = 0.62;
static const float Seam = 0.38;
static const int Rings = 4;
static const int Drops = 14;

[shader("vertex")]
VertexOut vertexMain(VertexIn input) {
    VertexOut output;
    output.position = float4(input.place.xy, 0.0, 1.0);
    output.place = input.place.zw;
    output.at = input.at;
    output.ray = input.ray;
    output.eyeAndCurrent = input.eyeAndCurrent;
    output.foot = input.foot;
    output.line = input.line;
    output.now = input.now;
    output.pictures = input.pictures;
    output.made = input.made;
    return output;
}

float3 pieceOf(VertexOut input, int number, float part, float across, int kind) {
    const float4 cut = chance(number, kind);
    const float2 uv = float2(part * Piece + cut.x, cut.y < 0.5 ? across : 1.0 - across);
    return hoursColour(input.pictures.xyz, uv, Endless, true, input.place).rgb;
}

// The water at `along` pictures down a stream that is all pieces.
float3 streamAt(VertexOut input, float along, float across, int kind) {
    const float pieces = along / Piece;
    const float number = floor(pieces);
    const float part = pieces - number;
    const float next = smoothstep(1.0 - Seam, 1.0, part);
    const float3 colour = pieceOf(input, int(number), part, across, kind);
    return next > 0.0 ? lerp(colour, pieceOf(input, int(number) + 1, part - 1.0, across, kind), next) : colour;
}

float4 fallen(VertexOut input) {
    const float t = input.now.x;
    const float length = input.now.z;
    const float seed = input.now.w * 97.0;
    const int kind = int(input.now.w * 64.0) * 2;
    const uint noise = input.made.x;
    const float2 size = input.at.zw;
    const float across = saturate(input.at.x / size.x);
    const float down = input.at.y / size.y;
    // It gathers speed: what is near the top is drawn closer together.
    const float gone = input.at.y * (1.22 - 0.24 * down) / length;
    const float speed = input.now.y;

    // Its rim comes and goes, and is never inside the painted one.
    uint width;
    uint height;
    gTextures[NonUniformResourceIndex(input.pictures.w)].GetDimensions(width, height);
    const float rim = max(1.0 + 1.3 * noisesAt(noise, seed + input.at.y * 0.8 - t * 70.0, seed + across * 90.0 + t * 9.0).y, 0.0);
    const float2 inward = float2((across < 0.5 ? rim : -rim) / float(width), 0.0);
    const float2 here = sampleTexture(input.pictures.w, SamplerLinearClamp, input.place).rg;
    const float2 beside = sampleTexture(input.pictures.w, SamplerLinearClamp, input.place + inward).rg;
    const float seen = max(here.r, beside.r);
    if (seen <= 0.0) {
        return float4(0.0);
    }
    const float light = lerp(beside.g, here.g, here.r);

    // Its columns do not go down in one line.
    const float ragged = 0.11 * noisesAt(noise, seed + across * size.x * 1.7, seed).y;
    const float3 near = streamAt(input, gone - t * speed + ragged, across, kind);
    const float3 far = streamAt(input, gone * 0.83 - t * speed * 0.79 - ragged + 0.37, across, kind + 1);
    const float turns = noisesAt(noise, seed + across * size.x * 0.9, seed * 2.0 + input.at.y * 0.35 - t * 41.0).y +
                        0.6 * noisesAt(noise, seed + t * 5.0, across * size.x * 0.5).x;
    float3 water = lerp(near, far, smoothstep(-0.55, 0.55, turns));

    // Long strands over both, and gusts of more and less water.
    const float strands = 0.55 * noisesAt(noise, seed + across * size.x * 3.3, (input.at.y - t * speed * length * 1.13) * 0.21).y +
                          0.45 * noisesAt(noise, seed * 3.0 + across * size.x * 1.9, (input.at.y - t * speed * length * 0.87) * 0.13).z;
    const float gust = noisesAt(noise, seed * 5.0 + across * size.x * 0.55, t * 13.0 - input.at.y * 0.12).x;
    water = saturate(water * (1.0 + 0.055 * strands + 0.045 * gust));
    return float4(withLamps(saturate(water * light * FlowLight), input.place), 1.0) * seen;
}

struct Foot {
    // On the water, from the middle of the foot; the nearest of its line and how far from it, in units.
    float2 at;
    float along;
    float away;
    // Background pixels over the foot's line, and how many of them a unit is.
    float above;
    float pixels;
    // Units the foot reaches on each side.
    float side;
};

Foot footAt(VertexOut input) {
    Foot foot;
    const float2 way = input.foot.zw;
    foot.side = length(way);
    foot.at = input.eyeAndCurrent.xy + input.ray.xz * (input.ray.w / max(input.ray.y, 0.02)) - input.foot.xy;
    const float2 axis = way / foot.side;
    foot.along = dot(foot.at, axis);
    const float2 off = foot.at - axis * clamp(foot.along, -foot.side, foot.side);
    foot.away = length(off);
    const float part = saturate((input.at.x - input.line.x) / (input.line.z - input.line.x));
    foot.above = lerp(input.line.y, input.line.w, part) - input.at.y;
    foot.pixels = 0.5 * (input.line.z - input.line.x) / foot.side;
    return foot;
}

// Foam that boils out from the line where the water lands and goes off with the current, in two passes that take turns:
// froth that is thick by the line and breaks up into patches, and the lace it leaves on the water.
float boil(VertexOut input, Foot foot, float gust) {
    const float t = input.now.x;
    const uint noise = input.made.x;
    const float2 current = input.eyeAndCurrent.zw;
    const float2 out = foot.at / (foot.away + 0.12 + foot.side);
    const float down = max(dot(foot.at, current) / (length(current) + 1.0e-4), 0.0);
    const float reach = foot.away / (0.34 + 0.09 * gust + 0.55 * down);
    const float dense = 1.25 * exp(-reach * reach * 0.8) + 0.25 * exp(-foot.away / 0.55);
    float white = 0.0;
    [unroll]
    for (int pass = 0; pass < 2; ++pass) {
        const float turn = t / 1.7 + 0.5 * float(pass);
        const float part = frac(turn);
        const float4 cut = chance(int(floor(turn)), 7 + pass) * 512.0;
        const float2 at = foot.at - (out * 0.34 + current) * (part - 0.5) * 1.7;
        const float patches = 0.20 * noisesAt(noise, at.x * 95.0 + cut.x, at.y * 140.0 + cut.y).y +
                              0.14 * noisesAt(noise, at.x * 120.0 + cut.z, at.y * 170.0 + cut.w).z;
        const float wall = laceAt(input.made.y, at.x * 125.0 + cut.x, at.y * 165.0 + cut.y, 0);
        const float froth = smoothstep(0.32, 1.12, dense + patches);
        const float lace = smoothstep(0.62, 1.05, 1.0 - wall * 1.7) * smoothstep(0.12, 0.55, dense + patches);
        white += (1.0 - abs(2.0 * part - 1.0)) * max(froth, 0.45 * lace);
    }
    return white;
}

// Rings that open round where the water lands, each from its own place at its own moment: how far they raise the water.
float rings(VertexOut input, Foot foot) {
    float raised = 0.0;
    [unroll]
    for (int ring = 0; ring < Rings; ++ring) {
        const float every = 1.15 + 0.37 * float(ring);
        const float turn = input.now.x / every + 0.29 * float(ring) + input.now.w * 7.0;
        const float4 cut = chance(int(floor(turn)), 20 + ring);
        const float part = saturate((frac(turn) - 0.25 * cut.z) / (1.0 - 0.25 * cut.z));
        const float2 from = input.foot.zw * (cut.x * 1.7 - 0.85) + float2(0.0, -0.10 * cut.y);
        const float2 way = foot.at - from;
        const float d = length(way) - (0.08 + (0.55 + 0.35 * cut.w) * sqrt(part));
        raised += (1.0 - part) * smoothstep(0.0, 0.12, part) * (0.5 + 0.5 * cut.y) *
                  gauss(d / (0.05 + 0.05 * part)) * cos(d * 46.0) * (0.75 - way.y / (length(way) + 0.05) * 0.5);
    }
    return raised;
}

// Drops thrown up from the foot, in background pixels: they rise, fall back and are gone.
float drops(VertexOut input, Foot foot) {
    const float high = foot.pixels;
    float found = 0.0;
    [loop]
    for (int drop = 0; drop < Drops; ++drop) {
        const float every = 0.62 + 0.061 * float(drop);
        const float turn = input.now.x / every + 0.37 * float(drop) + input.now.w * 11.0;
        const float4 cut = chance(int(floor(turn)), 40 + drop);
        const float age = frac(turn) * every;
        const float2 start = lerp(input.line.xy, input.line.zw, cut.x);
        const float2 speed = float2((cut.x - 0.5) * 1.5 + (cut.y - 0.5) * 1.3, -(0.75 + 1.05 * cut.z)) * high;
        const float2 at = start + float2(0.0, high * 0.08) + speed * age + float2(0.0, 2.4 * high) * age * age;
        const float2 way = input.at.xy - at;
        const float2 fall = normalize(speed + float2(0.0, 4.8 * high) * age);
        const float side = dot(way, float2(fall.y, -fall.x));
        const float size = 0.55 + 0.65 * cut.w;
        found = max(found, gauss(side / size) * gauss(dot(way, fall) / (size * 1.9)) * smoothstep(every, every * 0.7, age));
    }
    return found;
}

float4 landed(VertexOut input) {
    const Foot foot = footAt(input);
    const uint noise = input.made.x;
    const float t = input.now.x;
    const float seed = input.now.w * 97.0;
    const float open = sampleTexture(input.made.z, SamplerLinearClamp, input.place).b;
    const float gust = clamp(0.7 * noisesAt(noise, seed + foot.along * 24.0, seed + t * 17.0).x +
                                 0.3 * noisesAt(noise, seed * 2.0 + t * 23.0, foot.along * 40.0).y,
                             -1.0, 1.0);

    // The fall's own water, just over where it lands, gives all the foam its light of the hour.
    const float2 uv = float2(t * 0.13 + foot.along * 0.2, 0.5 + 0.35 * sin(foot.along));
    const float2 above = float2(clamp(input.at.x, input.line.x + 4.0, input.line.z - 4.0), input.at.y + foot.above - 6.0);
    const float2 pixel = float2(ddx(input.place.x) / ddx(input.at.x), ddy(input.place.y) / ddy(input.at.y));
    const float3 water = hoursColour(input.pictures.xyz, uv, Endless, true, input.place + (above - input.at.xy) * pixel).rgb;
    const float bright = max(water.r, max(water.g, water.b));
    const float grain = noisesAt(noise, input.at.x * 3.4 + seed, input.at.y * 5.6 + t * 19.0).z;
    const float3 white = withLamps(saturate(lerp(water, bright, 0.45) * (1.13 + 0.06 * grain)), input.place);

    // The line itself is always in froth: the still end of the painted fall is under it.
    const float over = foot.above / foot.pixels;
    const float sides = smoothstep(foot.side + 0.45, foot.side - 0.1, abs(foot.along));
    const float line = smoothstep(foot.side + 0.04, foot.side - 0.08, abs(foot.along)) * smoothstep(0.24, 0.06, abs(over + 0.06));
    const float foam = max(open, line) * min(boil(input, foot, gust), 1.0);
    const float ring = open * rings(input, foot);
    const float puffs = 0.55 + 0.30 * noisesAt(noise, seed + input.at.x * 1.1, input.at.y * 1.3 + t * 34.0).y +
                        0.25 * noisesAt(noise, seed + input.at.x * 2.3 - t * 6.0, input.at.y * 2.4 + t * 47.0).y;
    const float mist = saturate(0.62 * saturate(puffs) * sides * smoothstep(0.85, 0.45, over) *
                                exp(-pow(over / (0.26 + 0.08 * gust), 2.0)) * (1.0 + 0.25 * gust));
    const float light = saturate(max(max(foam * 0.92, mist), max(drops(input, foot) * 0.85, 0.42 * max(ring, 0.0))));

    // What the drops keep wet round the water, never the fall itself, and the hollow side of the rings.
    const float dry = max(open, sampleTexture(input.pictures.w, SamplerLinearClamp, input.place).r);
    const float wet = (1.0 - dry) * (1.0 - line) * 0.30 * exp(-foot.away / 0.35) * smoothstep(0.10, -0.10, over) *
                      saturate(0.8 + 0.35 * noisesAt(noise, input.at.x * 2.0, input.at.y * 2.6).y);
    const float dark = saturate(max(wet, 0.30 * max(-ring, 0.0)));
    return float4(white * light, light + dark * (1.0 - light));
}

[shader("fragment")]
float4 fragmentMain(VertexOut input) : SV_Target {
    return input.made.w != 0 ? landed(input) : fallen(input);
}
