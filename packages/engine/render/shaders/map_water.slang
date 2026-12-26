// The water of a map in layers (render::MapLayeredWater, docs/formats/map-layers.md), drawn into the ground's
// target over the ground's own picture, a square at a time. The shore picture says how far each pixel is from the shore
// line, and everything is computed from that, the place on the water and the time: the waves that come in, the sand they
// wet, the foam, the ripples, the rings and the net of light on the bottom. Nothing depends on the frame before.
import dwe.bindless;
import map_picture;
import water_noise;

// Waves that matter to a square, and rings near it.
static const int Fronts = 8;
static const int Rings = 2;

struct VertexIn {
    // Clip space, and where on the map, 0 to 1.
    [[vk::location(0)]] float4 place;
    // The way from the eye, in units, and how far down the water is.
    [[vk::location(1)]] float4 ray;
    // The way up the land, and the eye.
    [[vk::location(2)]] float4 landAndEye;
    // Day, dusk, night and the noise; the same of the bed and the lace; the two shore pictures, the kind and
    // how strong the moon is.
    [[vk::location(3)]] uint4 ground;
    [[vk::location(4)]] uint4 bed;
    [[vk::location(5)]] uint4 shore;
    // Seconds, units along the shore, and the place of the light's path.
    [[vk::location(6)]] float4 now;
    // The hour's light on foam, and of the sky; how strong the light on the bottom and the glints are in their alpha.
    [[vk::location(7)]] float4 white;
    [[vk::location(8)]] float4 sky;
    // Two waves in each: seconds since it was due at the shore line, and the rest packed.
    [[vk::location(9)]] float4 fronts[Fronts / 2];
    // Place, age and strength.
    [[vk::location(13)]] float4 rings[Rings];
    // Something that stands in the water: place, radius and phase.
    [[vk::location(15)]] float4 stands;
};

struct VertexOut {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float4 ray : TEXCOORD1;
    float4 landAndEye : TEXCOORD2;
    nointerpolation uint4 ground : TEXCOORD3;
    nointerpolation uint4 bed : TEXCOORD4;
    nointerpolation uint4 shore : TEXCOORD5;
    nointerpolation float4 now : TEXCOORD6;
    nointerpolation float4 white : TEXCOORD7;
    nointerpolation float4 sky : TEXCOORD8;
    nointerpolation float4 fronts[Fronts / 2] : TEXCOORD9;
    nointerpolation float4 rings[Rings] : TEXCOORD13;
    nointerpolation float4 stands : TEXCOORD15;
};

// The order of assets::MapWaterKind.
static const uint WaterSea = 0;

// What the shore pictures hold (MapWaterShore): the range of the distance, and of the climb and the depth.
static const float ShoreLow = -8.0;
static const float ShoreHigh = 6.0;
static const float ClimbHigh = 6.0;

[shader("vertex")]
VertexOut vertexMain(VertexIn input) {
    VertexOut output;
    output.position = float4(input.place.xy, 0.0, 1.0);
    output.uv = input.place.zw;
    output.ray = input.ray;
    output.landAndEye = input.landAndEye;
    output.ground = input.ground;
    output.bed = input.bed;
    output.shore = input.shore;
    output.now = input.now;
    output.white = input.white;
    output.sky = input.sky;
    output.fronts = input.fronts;
    output.rings = input.rings;
    output.stands = input.stands;
    return output;
}

struct Place {
    // Units from the shore line, + on land; the same as a wave feels it; the depth; units along.
    float shore;
    float climb;
    float depth;
    float along;
    // How much of the water is seen here, of the foam, which goes thin by what stands in it, and of the waves.
    float open;
    float foamy;
    float waves;
    // On the water, in units.
    float2 at;
    float2 land;
};

float sixteen(float2 bytes) {
    return (bytes.x * 65280.0 + bytes.y * 255.0) / 65535.0;
}

float2 texelOfShore(VertexOut input) {
    uint width;
    uint height;
    gTextures[NonUniformResourceIndex(input.shore.x)].GetDimensions(width, height);
    return 1.0 / float2(width, height);
}

// The shore pictures between texels: their values take two channels each, so they are mixed after they are read.
Place readPlace(VertexOut input) {
    const float2 size = round(1.0 / texelOfShore(input));
    const float2 texel = input.uv * size - 0.5;
    const float2 part = frac(texel);
    const int2 low = int2(floor(texel));
    float2 distances = float2(0.0);
    float3 others = float3(0.0);
    [unroll]
    for (int corner = 0; corner < 4; ++corner) {
        const int2 step = int2(corner & 1, corner >> 1);
        const int3 at = int3(clamp(low + step, int2(0), int2(size) - 1), 0);
        const float2 share = lerp(1.0 - part, part, float2(step));
        const float4 a = gTextures[NonUniformResourceIndex(input.shore.x)].Load(at);
        const float4 b = gTextures[NonUniformResourceIndex(input.shore.y)].Load(at);
        distances += share.x * share.y * float2(sixteen(a.rg), sixteen(a.ba));
        others += share.x * share.y * float3(sixteen(b.rg), b.b, b.a);
    }
    Place place;
    place.shore = lerp(ShoreLow, ShoreHigh, distances.x);
    const float other = distances.y * ClimbHigh;
    place.climb = place.shore > 0.0 ? other : place.shore;
    place.depth = place.shore > 0.0 ? 0.0 : other;
    place.along = others.x * input.now.y;
    // A thing that stands in it covers half a texel of its edge: all of the ground up to the thing gets wet.
    place.open = saturate(others.y * 2.0);
    place.foamy = saturate(others.y * 2.0 - 1.0);
    place.waves = others.z;
    place.at = input.landAndEye.zw + input.ray.xz * (input.ray.w / input.ray.y);
    place.land = input.landAndEye.xy;
    return place;
}

float4 groundAt(uint3 pictures, float2 uv) {
    const float2 at = saturate(uv);
    return saturate(hoursColour(pictures, at, float4(0.0, 0.0, 1.0, 1.0), false, at));
}

// Rings that go out from a point, and the ones that stay round what stands in the water.
float ringsAt(VertexOut input, float2 at) {
    const float time = input.now.x;
    float sum = 0.0;
    [unroll]
    for (int ring = 0; ring < Rings; ++ring) {
        const float4 r = input.rings[ring];
        const float2 way = at - r.xy;
        const float far = length(way);
        const float d = far - 0.62 * r.z;
        if (r.w > 0.0 && d > -1.0 && d < 0.5) {
            sum += r.w * exp(-r.z * 0.75) * gauss(d / (0.10 + 0.07 * r.z)) * cos(d * (30.0 - 3.0 * r.z)) *
                   (way.y * 0.8 + way.x * 0.45 + 0.35 * far) / (far + 0.06);
        }
    }
    const float4 thing = input.stands;
    const float2 way = at - thing.xy;
    const float far = length(way);
    const float d = far - thing.z;
    if (thing.z > 0.0 && d > -0.05 && d < 1.8) {
        const float uneven = 0.8 * noisesAt(input.ground.w, at.x * 20.0, at.y * 26.0).x;
        sum += 0.30 * exp(-max(d, 0.0) / 0.55) * cos(d * 17.0 - time * 4.6 + thing.w + uneven) *
               (way.y * 0.8 + way.x * 0.45 + 0.2 * far) / (far + 0.06);
    }
    return sum;
}

// The moon on open water: its face, broken by the ripples, and the dashes of its light towards the eye.
float moonAt(VertexOut input, Place place, float2 ripple) {
    const float moon = float(input.shore.w) / 65535.0;
    if (moon <= 0.0) {
        return 0.0;
    }
    const float t = input.now.x;
    const float2 way = place.at - input.now.zw + float2(0.05, 0.12) * ripple;
    const float dash = noisesAt(input.ground.w, place.at.x * 34.0 + t * 6.0, place.at.y * 210.0 - t * 15.0).y + 0.5 * ripple.y;
    const float face = smoothstep(1.2, 0.8, length(way / float2(0.5, 0.5)));
    const float path = gauss(way.x / 0.6) * gauss(way.y / 2.4);
    const float shown = face * (0.7 + 0.3 * smoothstep(-0.6, 0.8, dash)) + 0.55 * path * smoothstep(0.3, 1.5, dash);
    return moon * min(shown, 1.0) * smoothstep(-0.05, -0.35, place.shore);
}

// Seconds since it was due at the shore line, reach, seed and height (packedFront).
float4 frontAt(VertexOut input, int index) {
    const float4 two = input.fronts[index >> 1];
    const float2 front = (index & 1) != 0 ? two.zw : two.xy;
    const uint packed = uint(front.y);
    return float4(front.x, float(packed >> 16) * (4.0 / 255.0), float((packed >> 6) & 1023) * (40.0 / 1023.0), float(packed & 63) / 63.0);
}

// How a wave stands at a pixel.
struct Wave {
    float reach;
    // Where its front is, + up the land; where its film ends while it drains; how far gone it is.
    float front;
    float back;
    float gone;
};

// A front runs in at its own speed, goes up the sand slower and slower, and drains back.
Wave waveAt(float seconds, float reach, float up, float down, float speed, float brake, float drain, float power) {
    Wave wave;
    wave.reach = reach;
    wave.gone = 0.0;
    if (seconds < 0.0) {
        wave.front = seconds * speed + (2.0 * reach / up - speed) * (exp(seconds * brake) - 1.0) / brake;
    } else if (seconds < up) {
        const float left = 1.0 - seconds / up;
        wave.front = reach * (1.0 - left * left);
    } else {
        wave.front = reach;
        wave.gone = (seconds - up) / down;
    }
    wave.back = reach - (reach + drain) * pow(min(wave.gone, 1.5), power);
    return wave;
}

// What the waves leave at a pixel, each the most that any of them does.
struct Washed {
    float foam;
    // How full of small bubbles the foam of a beach is.
    float froth;
    // The water that is on the sand, how wet and how shiny it leaves it, and the line at its highest.
    float film;
    float wet;
    float gloss;
    float rim;
    // How the water is raised, its lit crest and the shadow under a breaking one.
    float swell;
    float crest;
    float shade;
};

Washed scaled(Washed washed, float by) {
    washed.foam *= by;
    washed.film *= by;
    washed.wet *= by;
    washed.gloss *= by;
    washed.rim *= by;
    washed.swell *= by;
    washed.crest *= by;
    washed.shade *= by;
    return washed;
}

// The slant of a wave against the shore, -0.5 to 0.5.
float slantOf(float seed) {
    return frac(seed * 7.31) - 0.5;
}

// How far up a wave goes differs from place to place: by the way along the shore line (`along`) out on the water, by the
// ground itself on the land. Up there the way along bunches up and stands still wherever the line bends, and the edge
// would have steps. When a wave arrives is by the way along everywhere, or it would be on the sand before it got there.
float4 unevenAt(uint noise, Place place, float4 along, float size, float2 start) {
    const float ashore = smoothstep(-0.4, 0.4, place.shore);
    [branch]
    if (ashore <= 0.0) {
        return along;
    }
    return lerp(along, noisesAt(noise, place.at.x * size + start.x, place.at.y * size + start.y), ashore);
}

// How dark the water is under the hour's white, 0 to 1: foam on a dark pool is a soft veil, not white threads.
float murkOf(float3 still, float3 white) {
    const float3 luma = float3(0.2126, 0.7152, 0.0722);
    return smoothstep(0.08, 0.02, dot(still, luma) / max(dot(white, luma), 0.001));
}

Washed lakeWaves(VertexOut input, Place place, float murk) {
    const uint noise = input.ground.w;
    const uint lace = input.bed.w;
    const float x = place.at.x;
    const float y = place.at.y;
    const float s = place.shore;
    const float u = place.along;
    const float sw = place.climb + 0.012 * noisesAt(noise, x * 70.0, y * 90.0).z;
    // Units in a pixel: seen from far, the foam's threads keep their size on the screen.
    const float pixel = max(length(ddx(place.at)), length(ddy(place.at)));
    const float far = max(1.0, 22.0 * pixel);
    Washed washed = {};
    [loop]
    for (int front = 0; front < Fronts; ++front) {
        const float4 f = frontAt(input, front);
        if (f.w <= 0.0) {
            continue;
        }
        const float sd = f.z * 91.7;
        const float4 lineAlong = noisesAt(noise, u * 10.0 + sd, 3.1 + sd * 0.37);
        const float4 fineAlong = noisesAt(noise, u * 26.0 + sd, 9.1 + sd);
        const float4 line = unevenAt(noise, place, lineAlong, 10.0, float2(sd, 3.1 + sd * 0.37));
        const float4 fine = unevenAt(noise, place, fineAlong, 26.0, float2(sd, 9.1 + sd));
        const float seconds = f.x - 0.50 * lineAlong.x - 0.16 * fineAlong.y - slantOf(f.z) * 0.06 * (u - 12.0);
        const float reach = max(f.y * (1.0 + 0.30 * line.y + 0.22 * fine.x + 0.06 * fine.z), 0.06);
        const float up = 0.55 + 0.7 * f.y;
        const Wave wave = waveAt(seconds, reach, up, 0.95 + 1.2 * f.y, 0.46, 1.6, 0.22, 1.4);
        const float e = wave.front - s;
        const float end = wave.gone > 0.0 ? wave.back : wave.front;
        // How much they change in a pixel: no line is thinner than one, or it breaks into dots.
        const float across = min(length(float2(ddx(e), ddy(e))), 0.3);
        const float crested = max(0.045, 1.1 * across);
        const float rimmed = max(0.028, 1.1 * min(length(float2(ddx(sw - end), ddy(sw - end))), 0.3));
        if (seconds < up) {
            const float grow = f.w * (seconds < 0.0 ? smoothstep(-2.2, -0.7, wave.front) * smoothstep(0.12, -0.05, wave.front - reach * 0.8)
                                                    : 1.0 - seconds / up);
            washed.swell += grow * (gauss((e - 0.10) / 0.15) - 0.75 * gauss((e + 0.13) / 0.13));
            washed.crest = max(washed.crest, grow * (0.045 / crested) * gauss((e - 0.02) / crested) * smoothstep(-0.9, -0.1, wave.front));
        }
        if (sw >= reach + 0.05 || s <= -0.35) {
            continue;
        }
        const float2 carried = place.land * wave.front;
        const float l1 = laceAt(lace, (x * 118.0 - carried.x * 70.0) / far + sd, (y * 150.0 - carried.y * 90.0) / far + sd, 0);
        const float l2 = laceAt(lace, x * 95.0 / far + sd * 2.0, y * 128.0 / far, 1);
        const float thin = lerp(3.2, 1.7, murk);
        const float strands = max(1.0 - l1 * thin, 0.8 - l2 * thin);
        const float broken = smoothstep(-0.32, -0.04, wave.front);
        const float lead = broken * smoothstep(-0.012 - across, 0.02 + across, e) * (1.0 - smoothstep(0.045, 0.10 + across + 0.05 * strands, e)) *
                           exp(-max(seconds - up * 0.8, 0.0) / 0.55);
        const float trail = 0.75 * broken * smoothstep(0.03, 0.1, e) * exp(-max(e, 0.0) / 0.30 - max(seconds, 0.0) / 1.1);
        const float white = max(lead * smoothstep(0.18 - 0.2 * murk, 0.62 + 0.6 * murk, strands + 0.55 * lead * (0.6 + 0.4 * fine.w)),
                                trail * smoothstep(0.62 - 0.3 * murk, 0.98 + 0.2 * murk, strands));
        washed.foam = max(washed.foam, white * (0.45 + 0.55 * f.w) * (1.0 - 0.7 * murk));
        if (seconds >= 0.0) {
            const float here = smoothstep(-0.015, 0.02, wave.front - sw);
            const float drains = wave.gone > 0.0 ? smoothstep(wave.back + 0.05, wave.back - 0.22, sw) : 1.0;
            washed.film = max(washed.film, here * drains);
            // The longer it dries the softer its edge.
            const float dry = max(seconds - up * 1.8, 0.0);
            washed.wet = max(washed.wet, here * smoothstep(-0.02, 0.05 + 0.02 * dry, reach - sw) * exp(-dry / 5.0) * smoothstep(12.0, 9.0, f.x));
            washed.rim = max(washed.rim, wave.gone < 1.1 ? here * (0.028 / rimmed) * gauss((sw - end) / rimmed) : 0.0);
        }
    }
    washed.foam *= place.foamy;
    washed.rim *= place.foamy;
    return scaled(washed, place.waves);
}

// A lake: small waves that lap, thin foam in pieces, and most of its life in the ripples and the light. Linear light.
float3 lake(VertexOut input, Place place, float3 still) {
    const uint noise = input.ground.w;
    const uint lace = input.bed.w;
    const float t = input.now.x;
    const float x = place.at.x;
    const float y = place.at.y;
    const float s = place.shore;
    const Washed washed = lakeWaves(input, place, murkOf(still, input.white.rgb));
    const float calm = max(0.62 + 0.38 * noisesAt(noise, x * 6.0 + t * 2.4, y * 9.0 + t * 0.8).x, 0.15);
    const float4 a = noisesAt(noise, x * 36.0 + t * 9.0, y * 52.0 + t * 6.0);
    const float4 b = noisesAt(noise, x * 88.0 - t * 21.0, y * 130.0 + t * 17.0);
    const float4 c = noisesAt(noise, x * 15.0 + t * 5.0, y * 24.0 - t * 5.0);
    const float gx = calm * (0.55 * a.z + 0.45 * b.y + 0.4 * c.y);
    const float gy = calm * (0.55 * a.w + 0.45 * b.w + 0.4 * c.x);
    const float slope = 0.60 * gy + 0.35 * gx;
    const float rings = ringsAt(input, place.at);
    const float inWater = smoothstep(0.03, -0.05, s);
    const float amount = min(1.0, max(-s, 0.0) / 0.30) * inWater;
    float3 colour = still;
    float net = 0.0;
    if (amount > 0.0) {
        const float2 bend = 0.5 * amount * float2(1.9 * gx + 5.0 * rings, 1.5 * gy + 6.0 * rings);
        colour = toLinear(groundAt(input.ground.xyz, input.uv + bend * texelOfShore(input)).rgb);
        const float c1 = 1.0 - laceAt(lace, x * 62.0 + 7.0 * gx + t * 5.0, y * 84.0 + 7.0 * gy - t * 4.0, 0) * 2.6;
        const float c2 = 1.0 - laceAt(lace, x * 55.0 - 6.0 * gy - t * 5.0 + 140.0, y * 76.0 + 6.0 * gx + t * 4.0, 0) * 2.6;
        net = max(min(c1, c2) + 0.35 * max(c1, c2) - 0.12, 0.0) * exp(-place.depth * 0.62) * input.white.a *
              smoothstep(0.02, 0.35, place.depth) * smoothstep(3.0, 2.2, place.depth);
    }
    const float2 path = (place.at - input.now.zw) / float2(6.0, 3.2);
    const float twinkle = noisesAt(noise, x * 60.0 + t * 14.0 + 8.0 * gx, y * 260.0 - t * 30.0).z +
                          0.8 * noisesAt(noise, x * 83.0 - t * 17.0 + 31.0, y * 330.0 + t * 24.0 + 7.0 * gy).z +
                          1.1 * noisesAt(noise, x * 8.0 + t * 2.0, y * 13.0 - t * 2.0).x + 1.6 * rings + 0.5 * slope;
    const float glint = smoothstep(4.7, 5.9, twinkle + 0.9 * exp(-dot(path, path))) * smoothstep(-0.1, -0.8, s) * input.sky.a;
    const float streaks = 0.75 * slope + 0.85 * noisesAt(noise, x * 36.0 + t * 7.0 + 5.0 * gx, y * 230.0 - t * 17.0).y + 0.55 * c.x;
    const float streak = 0.15 * smoothstep(-0.2, -1.4, s) * smoothstep(0.7, 2.6, streaks);
    const float3 white = input.white.rgb;
    const float3 sky = input.sky.rgb;
    colour *= 1.0 + inWater * (0.075 * slope + 0.20 * washed.swell + 0.50 * rings - 0.03 * calm);
    colour = colour * (1.0 + 0.85 * net) + inWater * (glint * white * 0.85 + (streak + washed.crest * 0.9) * sky);
    colour += moonAt(input, place, float2(gx, gy)) * float3(0.42, 0.52, 0.66);
    const float onLand = smoothstep(-0.05, 0.03, s);
    colour *= 1.0 - onLand * max(washed.wet, washed.film) * float3(0.38, 0.43, 0.50);
    colour += washed.film * onLand * sky * (0.30 + 0.5 * max(slope, 0.0));
    colour += washed.rim * smoothstep(-0.08, 0.02, s) * sky * (0.42 + 0.38 * noisesAt(noise, place.along * 30.0, t * 2.0).y);
    return lerp(colour, white, min(washed.foam, 1.0) * 0.86);
}

// The foam of a beach: its bubbles, its threads and how large its patches are.
struct Froth {
    float bubbles;
    float strands;
    float big;
    float froth;
};

// `moved` is how far the water has carried it, in units; `bent` the ripples; `pixels` the shore picture's texels in a
// unit; `open` how much its bubbles are seen one by one, `thinned` how far behind the front it is.
Froth frothAt(uint noise, uint lace, float2 at, float2 texel, float2 moved, float2 pixels, float sd, float bent, float open,
              float thinned) {
    const float2 a = at - moved;
    Froth froth;
    froth.bubbles = 0.62 - laceAt(lace, a.x * 46.0, a.y * 60.0 + sd, 2) * 2.4;
    froth.strands = max(1.0 - laceAt(lace, a.x * 42.0 + sd + 1.8 * bent, a.y * 52.0 + sd, 0) * 4.4,
                        0.7 - laceAt(lace, a.x * 40.0 + sd * 2.0, a.y * 50.0, 1) * 3.4);
    froth.big = 0.5 + 0.28 * noisesAt(noise, a.x * 13.0 + sd, a.y * 17.0).y;
    const float2 whole = texel - moved * pixels;
    const float4 uneven = noisesAt(noise, whole.x * 0.9 + sd, whole.y * 1.2) * open;
    const float2 bubble = whole + 1.5 * uneven.xy;
    const float walls = 0.8 * laceAt(lace, bubble.x * 3.1 + sd, bubble.y * 4.0, 1) +
                        0.7 * laceAt(lace, bubble.x * 1.7, bubble.y * 2.2 + sd, 2);
    froth.froth = 1.0 - saturate(walls * (1.0 + 0.45 * uneven.w) + 0.16 * uneven.z + open * (0.3 * thinned - 0.12));
    return froth;
}

Washed seaWaves(VertexOut input, Place place, float gx) {
    const uint noise = input.ground.w;
    const uint lace = input.bed.w;
    const float x = place.at.x;
    const float y = place.at.y;
    const float s = place.shore;
    const float sw = place.climb;
    const float u = place.along;
    // Bubbles keep their size in the picture, however far the water is.
    const float2 texel = input.uv / texelOfShore(input);
    const float2 unitsAcross = float2(ddx(x) / ddx(texel.x), ddy(y) / ddy(texel.y));
    const float pixel = max(abs(unitsAcross.x), abs(unitsAcross.y));
    // Where a wave is many pixels deep its bubbles are seen one by one, and no two are alike.
    const float2 land = place.land / max(length(place.land), 0.001);
    const float open = smoothstep(13.0, 19.0, length(land / unitsAcross));
    // Where the shore turns, foam that is carried up the land would be drawn out into stripes: it stays on its place.
    const float turns = smoothstep(0.97, 0.86, length(place.land));
    Washed washed = {};
    [loop]
    for (int front = 0; front < Fronts; ++front) {
        const float4 f = frontAt(input, front);
        if (f.w <= 0.0) {
            continue;
        }
        const float sd = f.z * 53.0;
        const float4 lineAlong = noisesAt(noise, u * 9.0 + sd, 3.1 + sd * 0.37);
        const float4 fineAlong = noisesAt(noise, u * 16.0 + sd, 9.0 + sd);
        const float4 line = unevenAt(noise, place, lineAlong, 9.0, float2(sd, 3.1 + sd * 0.37));
        const float4 fine = unevenAt(noise, place, fineAlong, 16.0, float2(sd, 9.0 + sd));
        const float seconds = f.x - 0.55 * lineAlong.x - slantOf(f.z) * 0.09 * (u - 36.0);
        const float reach = max(f.y * (1.0 + 0.24 * fine.x + 0.13 * line.y + 0.045 * fine.z), 0.25);
        const float up = 0.95 + 0.42 * f.y;
        const float down = 1.7 + 0.85 * f.y;
        const Wave wave = waveAt(seconds, reach, up, down, 1.15, 1.1, 1.3, 1.5);
        const float p = wave.front;
        const float e = seconds < 0.0 ? p - s : p - sw;
        // The foam goes with the water: up with the front, back with the drain.
        const float carried = 0.85 * (seconds < up ? p : reach - (reach + 1.3) * 0.72 * pow(min(wave.gone, 1.6), 1.35));
        const float wobble = 0.12 * noisesAt(noise, x * 40.0 + sd, y * 52.0).z;
        const float thinned = smoothstep(0.1, 1.1, e);
        Froth froth = frothAt(noise, lace, place.at, texel, place.land * carried, 1.0 / unitsAcross, sd, gx, open, thinned);
        if (turns > 0.0) {
            const Froth still = frothAt(noise, lace, place.at, texel, float2(0.0), 1.0 / unitsAcross, sd, gx, open, thinned);
            froth.bubbles = lerp(froth.bubbles, still.bubbles, turns);
            froth.strands = lerp(froth.strands, still.strands, turns);
            froth.big = lerp(froth.big, still.big, turns);
            froth.froth = lerp(froth.froth, still.froth, turns);
        }
        // A thread thinner than a pixel is a faint line, not dots.
        const float faint = min(0.7 * fwidth(froth.strands), 0.8);
        const float big = froth.big;
        const float broken = smoothstep(-3.1 - 0.5 * fine.y, -1.3, p);
        if (seconds < 0.0) {
            const float grow = smoothstep(-9.5, -3.5, p) * f.w;
            washed.swell += grow * (gauss((e - 0.35) / 0.5) - 0.8 * gauss((e + 0.45) / 0.42));
            washed.crest = max(washed.crest, grow * gauss((e - 0.10) / 0.16) * (0.35 + 0.65 * broken));
        }
        if (seconds < up * 0.9) {
            washed.shade = max(washed.shade, 0.30 * broken * smoothstep(-0.26, -0.04, e) * smoothstep(0.10, -0.02, e));
        }
        float white = 0.0;
        if (e > -0.3) {
            const float edged = e + wobble * 0.8;
            const float age = max(seconds, 0.0);
            const float lead = broken * smoothstep(-0.10 - 0.5 * pixel, 0.16 + pixel, edged) *
                               exp(-max(seconds - up * 0.75, 0.0) / 1.1) *
                               (1.0 - smoothstep(0.15 + 0.2 * big, 1.1 + 0.9 * big, edged));
            const float trail = broken * smoothstep(0.0, 0.2, edged) * (0.5 + 0.8 * big) *
                                exp(-max(edged, 0.0) / (1.7 + 0.4 * age) - age / 2.4 - 1.6 * wave.gone);
            // Whole where it breaks, then bubbles with water between them, then threads.
            white = max(smoothstep(0.0, 0.75, 1.5 * lead - (1.0 - froth.froth)),
                        0.85 * smoothstep(0.95 - faint, 1.45 + faint, froth.strands + min(1.15 * trail, 0.85)) * min(1.0, 2.2 * trail));
            washed.froth = max(washed.froth, froth.froth * step(0.02, white));
        }
        if (seconds >= 0.0 && sw < reach + 0.1 && s > -1.5) {
            const float here = smoothstep(-0.03, 0.07, p - sw + wobble * 0.35);
            const float drains = wave.gone > 0.0 ? smoothstep(wave.back + 0.15, wave.back - 1.0, sw) : 1.0;
            const float dry = max(seconds - up - down * pow(max(reach - sw, 0.0) / (reach + 1.3), 0.667), 0.0);
            const float inside = here * smoothstep(0.0, 0.16, reach - sw + wobble * 0.25);
            washed.film = max(washed.film, here * drains * smoothstep(-0.4, 0.3, s + 0.3));
            // The longer it dries the softer its edge.
            const float left = here * smoothstep(0.0, 0.16 + 0.07 * dry, reach - sw + wobble * 0.25);
            washed.wet = max(washed.wet, left * exp(-dry / 11.0) * smoothstep(20.0, 14.0, f.x));
            washed.gloss = max(washed.gloss, inside * exp(-dry / 2.6));
            washed.rim = max(washed.rim, gauss((reach - 0.05 - sw + wobble * 0.5) / 0.055) * exp(-max(seconds - up, 0.0) / 2.4) *
                                             smoothstep(0.18, 0.5, froth.bubbles + 0.25 * big) * smoothstep(up * 0.8, up * 1.1, seconds));
            if (wave.gone > 0.0) {
                // Streaks combed by the water that runs back.
                const float combed = 1.0 - laceAt(lace, u * 30.0 + sd, (sw - wave.back) * 7.0 + sd, 1) * 2.6;
                white = max(white * (0.25 + 0.75 * drains),
                            0.55 * smoothstep(0.72, 1.0, combed) * gauss((sw - wave.back + 0.5) / 0.8) * exp(-wave.gone * 1.4) * here);
            }
        }
        washed.foam = max(washed.foam, white);
    }
    washed.foam *= place.foamy;
    washed.rim *= place.foamy;
    return scaled(washed, place.waves);
}

// A beach: waves that rise, break and run up the sand, over a picture of the bottom without its water. Stored values,
// as the film it was approved on.
float3 sea(VertexOut input, Place place, float3 still) {
    const uint noise = input.ground.w;
    const uint lace = input.bed.w;
    const float t = input.now.x;
    const float x = place.at.x;
    const float y = place.at.y;
    const float s = place.shore;
    const float hour = input.white.a;
    const float sun = input.sky.a;
    const float4 a = noisesAt(noise, x * 24.0 + t * 13.0, y * 34.0 + t * 7.0);
    const float4 b = noisesAt(noise, x * 31.0 - t * 11.0, y * 40.0 + t * 12.0);
    const float gx = 0.5 * a.y + 0.5 * b.z + 0.35 * noisesAt(noise, x * 11.0 + t * 5.0, y * 15.0 - t * 6.0).x;
    const float gy = 0.5 * a.w + 0.5 * b.y;
    const Washed washed = seaWaves(input, place, gx);
    const float raised = max(washed.swell, 0.0);
    const float3 sand = groundAt(input.bed.xyz, input.uv).rgb;
    const float damp = max(0.75 * smoothstep(0.55 + 0.22 * unevenAt(noise, place, noisesAt(noise, place.along * 14.0, 11.0), 14.0, float2(0.0, 11.0)).x, -0.1, place.climb), washed.wet);
    const float deep = max(-s, 0.0);
    const float clear = exp(-deep * 0.85 - 0.12 * deep * deep);
    const float bx = 0.5 * noisesAt(noise, x * 10.0, y * 14.0 + t * 2.0).y;
    const float twinkle = noisesAt(noise, x * 27.0 + t * 7.0 + 6.0 * bx, y * 215.0 - t * 25.0 + 26.0 * bx).z +
                          0.75 * noisesAt(noise, x * 41.0 - t * 9.0 + 77.0, y * 265.0 + t * 21.0 - 22.0 * bx).z +
                          1.05 * noisesAt(noise, x * 7.0 + t * 2.0, y * 10.0 - t * 3.0).x + 0.45 * gx + 0.5 * b.x;
    const float glint = smoothstep(2.5, 3.5, twinkle + 0.5 * raised - 0.55);
    const float net = max(1.0 - laceAt(lace, x * 26.0 + 3.6 * gx + t * 3.0, y * 34.0 + 2.8 * gy - t * 2.0, 0) * 3.0, 0.0) * clear *
                      smoothstep(0.0, 0.6, deep);
    const float inWater = smoothstep(0.06, -0.05, s + 0.05 * gx);
    const float uneven = 0.32 * noisesAt(noise, x * 8.0 + 40.0, y * 11.0 + t * 0.6).x * smoothstep(0.0, 0.5, deep);
    const float body = smoothstep(-0.15, 2.1, deep + uneven + 0.5 * washed.swell);
    const float3 thin = float3(0.024, 0.067, 0.094) * hour;
    const float3 land = sand * (1.0 - damp * float3(0.40, 0.455, 0.53)) + washed.gloss * float3(0.059, 0.086, 0.102) * hour;
    const float3 filmed = land * (1.0 - washed.film * float3(0.18, 0.10, 0.10)) + washed.film * (thin + 0.133 * glint * sun * hour);
    const float2 bend = 0.5 * float2(2.6 * gx, 2.2 * gy) * min(deep, 1.0);
    const float3 open = groundAt(input.ground.xyz, input.uv + bend * texelOfShore(input)).rgb;
    const float3 shallow = sand * float3(0.48, 0.76, 0.80) * (1.0 + 0.30 * net);
    float3 water = lerp(open, shallow, clear) * (1.0 + 0.055 * gx + 0.030 * gy + 0.23 * raised + 0.30 * min(washed.swell, 0.0));
    water += glint * float3(0.745, 0.784, 0.745) * sun * 0.8 * (0.35 + 0.65 * smoothstep(-0.5, -3.0, s)) +
             washed.crest * float3(0.133, 0.204, 0.180) * hour + moonAt(input, place, float2(gx, gy)) * float3(0.52, 0.58, 0.66);
    water = lerp(land * float3(0.82, 0.90, 0.90) + thin, water, body);
    // Foam in the shade of a wall is as dark as the sand there.
    const float lit = smoothstep(0.22, 0.50, dot(sand, float3(0.3, 0.6, 0.1)) / max(hour, 0.2));
    const float3 white = input.white.rgb * lerp(0.70, 1.0, lit);
    float3 colour = lerp(filmed, water, inWater);
    colour = lerp(colour, white * 0.965, 0.42 * washed.rim) + 0.157 * washed.rim * hour;
    colour *= 1.0 - washed.shade;
    colour = lerp(colour, white * (0.85 + 0.2 * washed.froth + 0.03 * gx), 0.97 * min(washed.foam, 1.0));
    // Far up the beach and far out the picture is the finished one.
    return lerp(colour, still, max(smoothstep(-6.0, -7.4, s), smoothstep(4.6, 5.6, s)));
}

[shader("fragment")]
float4 fragmentMain(VertexOut input) : SV_Target {
    const float4 ground = groundAt(input.ground.xyz, input.uv);
    const float3 still = ground.rgb;
    const Place place = readPlace(input);
    float3 colour = still;
    if (place.open > 0.0 && ground.a > 0.99) {
        colour = input.shore.z == WaterSea ? sea(input, place, still) : toStored(max(lake(input, place, toLinear(still)), 0.0));
        colour = lerp(still, saturate(colour), place.open);
    } else {
        // The ground is there already, and where it has a hole the sky behind it.
        discard;
    }
    return float4(withLamps(colour, input.uv), 1.0);
}
