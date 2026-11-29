// sRGB semantics. 4x4 grid, green = pass.
//
// Row 0: 0 raw read        1 sRGB read          2 sRGB read leaves alpha  3 same texture, both ways
// Row 1: 4 sRGB write      5 raw write          6 sRGB write leaves alpha 7 write/read round trip
// Row 2: 8 blend in linear 9 MRT sRGB write    10 mips filtered raw      11 file texture
// Row 3: 12 output writes stored right       13 sRGB read of COLOR
//        14 reference grey, written raw      15 same grey, written through sRGB
//
// Cells 14 and 15 should look identical.

// Requires tests_common.fxh, and mip_test_half.png in a texture search path.

#include "tests_common.fxh"

// 0.5 encoded is this value in linear
static const float MID_RAW    = 0.5;
static const float MID_LINEAR = 0.214041;

#define CONSTANT_TEX(name) texture name { Width = 16; Height = 16; Format = RGBA8; }

CONSTANT_TEX(SourceTex);
CONSTANT_TEX(SrgbWriteTex);
CONSTANT_TEX(RawWriteTex);
CONSTANT_TEX(BlendTex);
CONSTANT_TEX(MrtATex);
CONSTANT_TEX(MrtBTex);
texture MipTex { Width = 256; Height = 256; Format = RGBA8; MipLevels = 9; };
texture HalfTex < source = "mip_test_half.png"; > { Width = 256; Height = 256; Format = RGBA8; MipLevels = 9; };

sampler Color         { Texture = ReShade::BackBufferTex; };
sampler ColorSrgb     { Texture = ReShade::BackBufferTex; SRGBTexture = true; };
sampler Source        { Texture = SourceTex; };
sampler SourceSrgb    { Texture = SourceTex; SRGBTexture = true; };
sampler SrgbWrite     { Texture = SrgbWriteTex; };
sampler SrgbWriteSrgb { Texture = SrgbWriteTex; SRGBTexture = true; };
sampler RawWrite      { Texture = RawWriteTex; };
sampler Blend         { Texture = BlendTex; };
sampler MrtA          { Texture = MrtATex; };
sampler MrtB          { Texture = MrtBTex; };
sampler Mip           { Texture = MipTex; };
sampler MipSrgb       { Texture = MipTex; SRGBTexture = true; };
sampler Half          { Texture = HalfTex; };
sampler HalfSrgb      { Texture = HalfTex; SRGBTexture = true; };

float4 MidRawPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return MID_RAW;
}

float4 MidLinearPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return float4(MID_LINEAR, MID_LINEAR, MID_LINEAR, 0.5);
}

void MrtPS(float4 pos : SV_Position, float2 uv : TEXCOORD,
           out float4 a : SV_Target0, out float4 b : SV_Target1)
{
    a = MID_LINEAR;
    b = MID_LINEAR;
}

float4 SplitPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return uv.x < 0.5 ? 0.0 : 1.0;
}

bool run_test(uint index)
{
    float2 c = float2(0.5, 0.5);
    float3 raw = MID_RAW.xxx;
    float3 lin = MID_LINEAR.xxx;

    if (index == 0) return approx_equal4(tex2D(Source, c), MID_RAW.xxxx);
    if (index == 1) return approx_equal3(tex2D(SourceSrgb, c).rgb, lin);
    if (index == 2) return abs(tex2D(SourceSrgb, c).a - MID_RAW) < EPSILON;
    if (index == 3) return approx_equal3(tex2D(Source, c).rgb, raw)
                        && approx_equal3(tex2D(SourceSrgb, c).rgb, lin);
    if (index == 4) return approx_equal3(tex2D(SrgbWrite, c).rgb, raw);
    if (index == 5) return approx_equal3(tex2D(RawWrite, c).rgb, lin);
    if (index == 6) return abs(tex2D(SrgbWrite, c).a - 0.5) < EPSILON;
    if (index == 7) return approx_equal3(tex2D(SrgbWriteSrgb, c).rgb, lin);
    // linear 0.214 + 0.214 = 0.428, which encodes to 0.686
    if (index == 8) return approx_equal3(tex2D(Blend, c).rgb, float3(0.686, 0.686, 0.686));
    if (index == 9) return approx_equal3(tex2D(MrtA, c).rgb, raw) && approx_equal3(tex2D(MrtB, c).rgb, raw);
    if (index == 10) return approx_equal3(tex2Dlod(Mip, float4(c, 0, 8)).rgb, raw)
                         && approx_equal3(tex2Dlod(MipSrgb, float4(c, 0, 8)).rgb, lin);
    if (index == 11) return approx_equal3(tex2Dlod(Half, float4(c, 0, 8)).rgb, raw)
                         && approx_equal3(tex2Dlod(HalfSrgb, float4(c, 0, 8)).rgb, lin);
    return false;
}

float4 GridPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    float2 local_uv;
    for (uint index = 0; index < 12; index++)
    {
        if (cell_uv(uv, index % 4, index / 4, 4, 4, local_uv))
            return float4(cell_result(local_uv, run_test(index)), 1.0);
    }

    if (cell_uv(uv, 2, 3, 4, 4, local_uv))
        return float4(MID_RAW.xxx, 1.0);

    return float4(COLOR_BACKGROUND, 1.0);
}

// Second pass over the output: only touches cell 15
float4 SrgbOutputPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    float2 local_uv;
    if (!cell_uv(uv, 3, 3, 4, 4, local_uv))
        discard;

    return float4(MID_LINEAR.xxx, 1.0);
}

// Third pass over the output: reads back what the earlier two wrote, cells 12 and 13
float4 OutputCheckPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    float2 reference = float2(0.625, 0.875);  // centre of cell 14
    float2 written = float2(0.875, 0.875);    // centre of cell 15
    float2 local_uv;
    bool passed;

    if (cell_uv(uv, 0, 3, 4, 4, local_uv))
    {
        passed = approx_equal3(tex2D(Color, reference).rgb, MID_RAW.xxx)
              && approx_equal3(tex2D(Color, written).rgb, MID_RAW.xxx);
    }
    else if (cell_uv(uv, 1, 3, 4, 4, local_uv))
    {
        passed = approx_equal3(tex2D(ColorSrgb, written).rgb, MID_LINEAR.xxx);
    }
    else
    {
        discard;
    }

    return float4(cell_result(local_uv, passed), 1.0);
}

#define PASS(ps) VertexShader = PostProcessVS; PixelShader = ps

technique SrgbTest
{
    pass { PASS(MidRawPS);    RenderTarget = SourceTex; }
    pass { PASS(MidLinearPS); RenderTarget = SrgbWriteTex; SRGBWriteEnable = true; }
    pass { PASS(MidLinearPS); RenderTarget = RawWriteTex; }

    pass { PASS(MidRawPS);    RenderTarget = BlendTex; }
    pass
    {
        PASS(MidLinearPS);
        RenderTarget = BlendTex;
        SRGBWriteEnable = true;
        BlendEnable = true;
        SrcBlend = ONE;
        DestBlend = ONE;
    }

    pass { PASS(MrtPS); RenderTarget0 = MrtATex; RenderTarget1 = MrtBTex; SRGBWriteEnable = true; }
    pass { PASS(SplitPS); RenderTarget = MipTex; }

    pass { PASS(GridPS); }
    pass { PASS(SrgbOutputPS); SRGBWriteEnable = true; }
    pass { PASS(OutputCheckPS); }
}
