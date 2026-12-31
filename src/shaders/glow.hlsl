// What Glow.cpp draws with. tools/make_shaders.py compiles it to src/generated/GlowShaders.inc.

// Where the game itself has them, and has filled them in when Glow.cpp comes along: a world place times this is the place in the picture.
row_major float4x4 g_viewProjection : register(c4);

struct Corner {
    float3 place : POSITION;
    float4 where : TEXCOORD0; // x and y from -1 to 1. A pool: along and across it, and which part of its length is equally bright
    float4 colour : COLOR0;   // red, green, blue; the last one is how strong it is
};

struct Pixel {
    float4 place : POSITION;
    float4 where : TEXCOORD0;
    float4 colour : TEXCOORD1;
};

Pixel cornerOf(Corner corner)
{
    Pixel pixel;
    pixel.place = mul(float4(corner.place, 1), g_viewProjection);
    pixel.where = corner.where;
    pixel.colour = corner.colour;
    return pixel;
}

// A lamp that one looks into: a white core, its colour around it, and a thin streak to both sides, as the game's own lamps have it.
float4 halo(Pixel pixel) : COLOR0
{
    float2 at = pixel.where.xy;
    float far = dot(at, at);
    float border = saturate(1 - far);
    float around = exp(-far * 7) * 0.6 + exp(-far * 40) * 0.6;
    float core = exp(-far * 160);
    float streak = exp(-abs(at.y) * 45) * exp(-abs(at.x) * 3.2) * 0.55;
    float3 light = pixel.colour.rgb * (around + streak) + core * lerp(pixel.colour.rgb, 1, 0.6);
    return float4(light * border * pixel.colour.a, 0);
}

// Light on the road: strongest in its middle, and from there it fades to all sides, with round ends. So the lights below a car stay apart.
float4 pool(Pixel pixel) : COLOR0
{
    float2 beside = float2(max(abs(pixel.where.x) - pixel.where.z, 0) / (1 - pixel.where.z), pixel.where.y);
    float near = saturate(1 - length(beside));
    return float4(pixel.colour.rgb * (near * near * (3 - 2 * near) * pixel.colour.a), 0);
}
