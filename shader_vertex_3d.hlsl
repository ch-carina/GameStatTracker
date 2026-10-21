cbuffer MatrixBuffer : register(b0)
{
    float4x4 world;
};

cbuffer MatrixBuffer : register(b1)
{
    float4x4 view;
};

cbuffer MatrixBuffer : register(b2)
{
    float4x4 proj;
};

struct VS_IN
{
    float4 posL : POSITION0;
    float4 color : COLOR0;
    //float2 uv : TEXCOORD;
};

struct VS_OUT
{
    float4 posH : SV_POSITION;
    float4 color : COLOR0;
    //float2 uv : TEXCOORD;
};

// :POSTION0 semantics
VS_OUT main(VS_IN vs_in)
{
    VS_OUT vs_out;
    
    //float4x4 mtxWV = world * view * proj; cannot use this form as this is not proper matrix
    
    float4x4 mtxWVP = mul(world, mul(view, proj));
    //float4x4 mtxWVP = mul(mul(view, proj),world);
   // float4 posW = mul(vs_in.posL, world); this is ok too 
    //float4 posWV = mul(posW, view);
    vs_out.posH = mul(vs_in.posL,mtxWVP);
    
    vs_out.color = vs_in.color;
    //vs_out.uv = mul(float4(vs_in.uv, 0, 1), mtx_uv).xy;

    return vs_out;
}