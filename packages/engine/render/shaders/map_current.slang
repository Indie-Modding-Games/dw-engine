// Thick matter that flows (render::MapLayeredCurrent, apps/docs/formats/map-layers.md): the painting of the ground is
// carried along its current in two passes that take turns, each only a little way, so that nothing in it is stretched.
import dwe.bindless;
import map_picture;
import water_noise;

struct VertexIn {
    // Clip space, and where on the map, 0 to 1.
    [[vk::location(0)]] float4 place;
    [[vk::location(1)]] float4 unused;
    // Seconds, nothing, and the size of a background pixel on the map.
    [[vk::location(2)]] float4 now;
    // The ground of each hour, and which way and how fast it goes.
    [[vk::location(3)]] uint4 pictures;
    // The noise.
    [[vk::location(4)]] uint4 made;
};

struct VertexOut {
    float4 position : SV_Position;
    float2 place : TEXCOORD0;
    nointerpolation float4 now : TEXCOORD1;
    nointerpolation uint4 pictures : TEXCOORD2;
    nointerpolation uint noise : TEXCOORD3;
};

static const float4 Whole = float4(0.0, 0.0, 1.0, 1.0);
// The seconds of a pass.
static const float Life = 3.6;
// How far from its place a pass may set out, in background pixels.
static const float Astray = 3.0;
// The speed, in background pixels a second, at which it glows whole.
static const float Quick = 2.5;
// assets::CurrentStill and one over assets::CurrentSteps, of a value from 0 to 1.
static const float Still = 128.0 / 255.0;
static const float Speed = 255.0 / 4.0;

[shader("vertex")]
VertexOut vertexMain(VertexIn input) {
    VertexOut output;
    output.position = float4(input.place.xy, 0.0, 1.0);
    output.place = input.place.zw;
    output.now = input.now;
    output.pictures = input.pictures;
    output.noise = input.made.x;
    return output;
}

[shader("fragment")]
float4 fragmentMain(VertexOut input) : SV_Target {
    const float4 current = sampleTexture(input.pictures.w, SamplerLinearClamp, input.place);
    if (current.b <= 0.0) {
        return float4(0.0);
    }
    const float2 way = (current.rg - Still) * Speed;
    const float flow = smoothstep(0.0, Quick, length(way));
    const float2 pixel = input.place / input.now.zw;
    // The floor is seen from above and ahead: what lies on it is wider than it is high.
    const float2 floorAt = pixel * float2(1.0, 1.65);
    const float apart = 0.2 * noisesAt(input.noise, floorAt.x * 0.35, floorAt.y * 0.35).y;

    float4 carried[2];
    float weight[2];
    float glow = 0.0;
    [unroll]
    for (int pass = 0; pass < 2; ++pass) {
        const float turn = input.now.x / Life + apart + 0.5 * float(pass);
        const int life = int(floor(turn)) * 2 + pass;
        const float share = 1.0 - abs(2.0 * frac(turn) - 1.0);
        const float2 gone = way * (frac(turn) - 0.5) * Life;
        const float2 astray = (chance(life, 5).xy * 2.0 - 1.0) * Astray * flow;
        const float2 from = (pixel - gone + astray) * input.now.zw;
        carried[pass] = hoursColour(input.pictures.xyz, from, Whole, false, input.place);
        const float4 seed = chance(life, 6) * NoiseSize;
        const float2 noiseAt = (pixel - gone) * float2(1.0, 1.65);
        glow += share * noisesAt(input.noise, noiseAt.x * 1.1 + seed.x, noiseAt.y * 1.1 + seed.y).y;
        // What is hot stays on top of the crust while one gives way to the other, so that the cracks stay sharp.
        const float3 seen = carried[pass].rgb;
        const float bright = saturate(1.6 * (seen.r - seen.b)) * (0.5 + 0.5 * seen.g);
        weight[pass] = share + 0.6 * bright * min(1.0, 4.0 * share);
    }
    const float fine = noisesAt(input.noise, floorAt.x, floorAt.y).z;
    const float mixed = smoothstep(-0.25, 0.25, weight[0] - weight[1] + 0.1 * fine);
    float3 colour = lerp(carried[1].rgb, carried[0].rgb, mixed);
    // What is hot breathes: patches that go along with it get yellower and brighter, or redder and duller.
    const float hot = saturate(1.6 * (colour.r - colour.b));
    colour *= 1.0 + 0.2 * tanh(glow) * flow * hot * float3(0.6, 0.55, 0.25);
    return float4(withLamps(saturate(colour), input.place), 1.0) * current.b;
}
