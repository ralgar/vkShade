// Does COLOR reflect what earlier passes wrote to the screen? Green = pass.
//
// Cells, left to right:
//  0  a later pass sees the previous pass's output
//  1  it still does after an unrelated render target pass
//  2  a second write to the screen is seen too
//  3  a partial write keeps the untouched pixels

#include "tests_common.fxh"

static const float3 FIRST  = float3(0.25, 0.50, 0.75);
static const float3 SECOND = float3(0.75, 0.25, 0.50);
static const float3 THIRD  = float3(0.50, 0.75, 0.25);

#define RESULT(n) \
    texture Result##n##Tex { Width = 16; Height = 16; Format = R8; }; \
    sampler Result##n { Texture = Result##n##Tex; }

RESULT(0);
RESULT(1);
RESULT(2);
RESULT(3);
texture UnusedTex { Width = 16; Height = 16; Format = R8; };

sampler Color { Texture = ReShade::BackBufferTex; };

bool color_is(float x, float3 expected)
{
    return approx_equal3(tex2D(Color, float2(x, 0.5)).rgb, expected);
}

float4 FirstPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return float4(FIRST, 1.0); }
float4 SecondPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return float4(SECOND, 1.0); }

// Writes the left half only
float4 PartialPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    if (uv.x >= 0.5)
        discard;

    return float4(THIRD, 1.0);
}

float SeesFirstPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return color_is(0.5, FIRST) ? 1.0 : 0.0;
}

float SeesSecondPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return color_is(0.5, SECOND) ? 1.0 : 0.0;
}

float SeesPartialPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return (color_is(0.25, THIRD) && color_is(0.75, SECOND)) ? 1.0 : 0.0;
}

float UnusedPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target { return 0.0; }

float4 ShowPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    float results[4] = {
        tex2D(Result0, float2(0.5, 0.5)).x,
        tex2D(Result1, float2(0.5, 0.5)).x,
        tex2D(Result2, float2(0.5, 0.5)).x,
        tex2D(Result3, float2(0.5, 0.5)).x
    };

    float2 local_uv;
    for (uint index = 0; index < 4; index++)
    {
        if (cell_uv(uv, index, 0, 4, 4, local_uv))
            return float4(cell_result(local_uv, results[index] > 0.5), 1.0);
    }

    return float4(COLOR_BACKGROUND, 1.0);
}

#define PASS(ps) VertexShader = PostProcessVS; PixelShader = ps

technique ColorRefreshTest
{
    pass { PASS(FirstPS); }
    pass { PASS(SeesFirstPS);   RenderTarget = Result0Tex; }
    pass { PASS(UnusedPS);      RenderTarget = UnusedTex; }
    pass { PASS(SeesFirstPS);   RenderTarget = Result1Tex; }
    pass { PASS(SecondPS); }
    pass { PASS(SeesSecondPS);  RenderTarget = Result2Tex; }
    pass { PASS(PartialPS); }
    pass { PASS(SeesPartialPS); RenderTarget = Result3Tex; }
    pass { PASS(ShowPS); }
}
