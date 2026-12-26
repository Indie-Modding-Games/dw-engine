// A whirl of a map in layers (render::MapLayeredFlows, apps/docs/formats/map-layers.md). Everything is computed: the
// ground's still water gives its colour, shadows and lamps, the picture of the flows says where it is seen, and noise
// carried round and inwards, faster near the eye, gives the light on the funnel and the foam.
import dwe.bindless;
import map_picture;
import water_noise;

struct VertexIn {
    // Clip space, and where on the map, 0 to 1.
    [[vk::location(0)]] float4 place;
    // How many rims from the middle of the rim, and how many from there the eye is.
    [[vk::location(1)]] float4 at;
    // Seconds at its own pace, under 0 when it turns the other way, what tells it from others, and the size of a background pixel on the map.
    [[vk::location(2)]] float4 now;
    // The ground of each hour, and the picture of the flows.
    [[vk::location(3)]] uint4 pictures;
    // The noise and the lace.
    [[vk::location(4)]] uint4 made;
};

struct VertexOut {
    float4 position : SV_Position;
    float2 place : TEXCOORD0;
    float2 at : TEXCOORD1;
    nointerpolation float2 eye : TEXCOORD2;
    nointerpolation float4 now : TEXCOORD3;
    nointerpolation uint4 pictures : TEXCOORD4;
    nointerpolation uint2 made : TEXCOORD5;
};

static const float4 Whole = float4(0.0, 0.0, 1.0, 1.0);
// Texels of noise in a radian: a turn is the whole texture, so it has no seam.
static const float Radian = NoiseSize / 6.2831853;
// Seconds the noise is carried before it is born again; the two passes take turns.
static const float Life = 3.4;
static const float EyeSize = 0.16;
// The light comes from up and left.
static const float2 Light = float2(-0.62, -0.78);

[shader("vertex")]
VertexOut vertexMain(VertexIn input) {
    VertexOut output;
    output.position = float4(input.place.xy, 0.0, 1.0);
    output.place = input.place.zw;
    output.at = input.at.xy;
    output.eye = input.at.zw;
    output.now = input.now;
    output.pictures = input.pictures;
    output.made = input.made.xy;
    return output;
}

struct Ring {
    // 0 at the eye, 1 at the rim, and the way from its middle to this pixel.
    float size;
    float angle;
    float2 way;
};

// The rings of a funnel go from the rim to the eye, smaller and smaller: finds the one this pixel is on.
Ring ringAt(float2 at, float2 eye, float seconds) {
    const float2 away = at - eye;
    const float a = dot(eye, eye) - 1.0;
    const float b = dot(away, eye);
    Ring ring;
    ring.size = max((-b - sqrt(max(b * b - a * dot(away, away), 0.0))) / a, 0.001);
    const float2 way = away + eye * ring.size;
    ring.angle = atan2(way.y, way.x) * (seconds < 0.0 ? -1.0 : 1.0);
    ring.way = way / max(length(way), 1.0e-5);
    return ring;
}

struct Carried {
    float big;
    float fine;
    float strand;
    float lace;
};

// The noise where this water was: it goes round faster near the eye, and inwards.
Carried carriedTo(VertexOut input, Ring ring) {
    const float seconds = abs(input.now.x);
    const uint noise = input.made.x;
    const uint lace = input.made.y;
    const float turning = 0.34 / (ring.size + 0.13) + 0.12;
    const float inner = 1.0 - smoothstep(0.18, 0.5, ring.size);
    Carried sum = { 0.0, 0.0, 0.0, 0.0 };
    [unroll]
    for (int pass = 0; pass < 2; ++pass) {
        const float turn = seconds / Life + 0.5 * float(pass) - 0.8 * ring.size;
        const float weight = 1.0 - abs(2.0 * frac(turn) - 1.0);
        const float gone = (frac(turn) - 0.5) * Life;
        const int born = int(floor(turn)) * 2 + pass + int(input.now.y * 65536.0);
        const float4 from = chance(born, 3) * NoiseSize;
        const float2 more = chance(born, 4).xy * NoiseSize;
        const float round = (ring.angle - turning * gone) * Radian;
        const float inwards = (log(ring.size + 0.10) + 0.10 * gone / (ring.size + 0.25)) * 290.0;
        const float big = noisesAt(noise, round + from.x, inwards * 0.8 + round + from.y).y;
        const float fine = noisesAt(noise, round + from.z, inwards * 1.9 + round + from.w).z;
        const float strand = noisesAt(noise, round + from.y, inwards * 1.5 + round + more.x).x;
        const float walls = laceAt(lace, round + more.x + 14.0 * big, inwards * 0.95 + round + more.y + 10.0 * big, 0);
        const float thin = laceAt(lace, round + more.y, inwards * 0.8 + round + more.x + 8.0 * fine, 1);
        sum.big += weight * big;
        sum.fine += weight * fine;
        sum.strand += weight * strand;
        sum.lace += weight * min(walls, 0.12 + 0.9 * thin + 0.5 * inner);
    }
    sum.big *= 1.25;
    sum.fine *= 1.25;
    sum.strand *= 1.25;
    return sum;
}

// How much of the round place `pixels` background pixels wide about this one is water.
float waterRound(VertexOut input, float pixels) {
    float sum = 0.0;
    [unroll]
    for (int tap = 0; tap < 6; ++tap) {
        const float angle = (float(tap) + 0.25) * 1.0471976;
        const float2 way = float2(cos(angle), sin(angle)) * pixels * input.now.zw;
        sum += sampleTexture(input.pictures.w, SamplerLinearClamp, input.place + way).r;
    }
    return sum / 6.0;
}

[shader("fragment")]
float4 fragmentMain(VertexOut input) : SV_Target {
    const float seen = sampleTexture(input.pictures.w, SamplerLinearClamp, input.place).r;
    if (seen <= 0.0) {
        return float4(0.0);
    }
    const Ring ring = ringAt(input.at, input.eye, input.now.x);
    const float r = ring.size;
    const float t = abs(input.now.x);
    const float seed = input.now.y * 97.0;
    const Carried water = carriedTo(input, ring);
    const float close = waterRound(input, 2.0);
    const float touch = 1.0 - smoothstep(0.5, 1.0, close);
    const float shore = 1.0 - smoothstep(0.5, 1.0, waterRound(input, 6.0));
    const float slow = noisesAt(input.made.x, seed * 5.0 + t * 9.0, seed * 3.0 + t * 5.0).x;

    // The funnel: how steep its wall is, and how much of it looks to the light.
    const float steep = 0.80 / (1.0 + r * r / 0.13) + 0.10 * smoothstep(1.0, 0.6, r);
    const float face = -dot(ring.way, Light);
    const float rough = 0.22 * water.big + 0.16 * water.fine * smoothstep(0.1, 0.5, r);
    const float turns = log(r + 0.10);
    const float swell = 0.05 * sin(ring.angle * 2.0 - turns * 5.0 + t * 1.7 + seed) +
                        0.04 * sin(ring.angle * 3.0 - turns * 7.0 - t * 1.1);
    const float shade = steep * face * 1.15 + rough * (0.22 + 0.5 * steep) + swell * (0.4 + steep);
    const float shallow = smoothstep(0.0, 1.0, (r - EyeSize * 0.25 + 0.03 * water.big) / 0.62);

    const float3 still = toLinear(saturate(hoursColour(input.pictures.xyz, input.place, Whole, false, input.place).rgb));
    const float calm = smoothstep(0.55, 1.05, r) * (0.75 + 0.25 * tanh(water.big + slow));
    float3 colour = still * (1.0 + 0.42 * calm) + dot(still, float3(1.0 / 3.0)) * 0.10 * calm;
    colour *= (0.20 + 0.80 * shallow) * clamp(1.0 + 0.95 * shade, 0.25, 1.9);
    colour *= 1.0 - (1.0 - shallow) * float3(0.45, 0.25, 0.05);

    // Foam: threads that the flow stretches, wider and softer near the eye, and more of it where the water touches.
    const float lip = gauss((r - EyeSize * 1.35) / 0.10);
    const float want = 0.10 + 0.34 * touch + 0.30 * shore * (0.6 + 0.4 * tanh(water.big)) + 0.20 * lip +
                       0.10 * tanh(water.big + 0.4 * slow) + 0.05 * water.fine;
    const float outer = smoothstep(0.30, 0.70, r);
    const float thread = smoothstep(0.0, 0.85 - 0.35 * smoothstep(0.12, 0.4, r),
                                    want - water.lace * (1.35 - 0.35 * smoothstep(0.12, 0.6, r)) + 0.02);
    const float strand = 0.8 * smoothstep(0.35, 1.9, water.strand + 0.25 * want);
    const float uneven = smoothstep(-0.6, 1.2, water.big + 0.5 * water.fine * outer);
    const float foam = min((thread * outer * outer + strand * (1.0 - outer)) * (0.25 + 0.55 * uneven) +
                               0.35 * touch * smoothstep(-0.5, 1.0, water.fine + 0.5 * water.big), 0.8) *
                       smoothstep(EyeSize * 0.45, EyeSize * 1.1, r);
    const float3 white = saturate(dot(still, float3(0.2126, 0.7152, 0.0722)) * 2.1 + still * 0.55);
    const float glint = 0.35 * smoothstep(1.5, 2.6, 0.5 * water.fine + 1.1 * water.big) *
                        saturate(face * 0.6 + 0.5) * smoothstep(0.18, 0.6, r);
    colour = lerp(colour, white, foam) + white * glint * (1.0 - foam);
    colour *= 1.0 - 0.25 * touch * (1.0 - foam);

    const float edge = min(seen, smoothstep(0.25, 0.75, 0.5 * (seen + close)));
    return float4(withLamps(toStored(saturate(colour)), input.place), 1.0) * edge;
}
