/*----------------------------------------------------
 HEADER COMMENT

 Create a cube
 cube.cpp
                                   Author: Carina Chao
                                   Date: 2026/09/14
 ----------------------------------------------------*/
#include "cube.h"
#include "config.h"
#include "direct3d.h"
#include "debug_ostream.h"
#include "shader3D.h"

#include <d3d11.h>
#include <DirectXMath.h>
using namespace DirectX;

static ID3D11Buffer* g_pVertexBuffer = nullptr; 

static ID3D11RasterizerState* g_pRasterizerState{ nullptr };

static ID3D11DepthStencilState* g_pDepthStencilState = nullptr;

struct Vertex
{
    XMFLOAT3 position; // 頂点座標
    XMFLOAT4 color; //color
};

static constexpr int NUM_VERTEX{ 36 }; 

void Cube_Initialize()
{
    // 頂点バッファ生成
    D3D11_BUFFER_DESC bd
    {
        .ByteWidth = sizeof(Vertex) * NUM_VERTEX,
        .Usage = D3D11_USAGE_IMMUTABLE,
        .BindFlags = D3D11_BIND_VERTEX_BUFFER,
        .CPUAccessFlags = 0,
    };

    // Local cube coordinates 
    Vertex v[NUM_VERTEX]{ 
        //front of cube 
        {{-0.5f,0.5f,-0.5f},{1.0f,0.0f,0.0f,1.0f}}, //1
        {{0.5f,0.5f,-0.5f},{1.0f,0.0f,0.0f,1.0f}},//2
        {{-0.5f,-0.5f,-0.5f},{1.0f,0.0f,0.0f,1.0f}},//3
        {{0.5f,0.5f,-0.5f},{1.0f,0.0f,0.0f,1.0f}},//4
        {{0.5f,-0.5f,-0.5f},{1.0f,0.0f,0.0f,1.0f}},//5
        {{-0.5f,-0.5f,-0.5f},{1.0f,0.0f,0.0f,1.0f}},//6
        //Back of cube
        {{-0.5f,-0.5f,0.5f},{0.0f,1.0f,0.0f,1.0f}},//1
        {{0.5f,0.5f,0.5f},{0.0f,1.0f,0.0f,1.0f}},//2
        {{-0.5f,0.5f,0.5f},{0.0f,1.0f,0.0f,1.0f}},//3
        {{0.5f,-0.5f,0.5f},{0.0f,1.0f,0.0f,1.0f}},//4
        {{0.5f,0.5f,0.5f},{0.0f,1.0f,0.0f,1.0f}},//5
        {{-0.5f,-0.5f,0.5f},{0.0f,1.0f,0.0f,1.0f}},//6
        //Left of cube
        {{-0.5f,0.5f,0.5f},{1.0f,1.0f,1.0f,1.0f}}, //1
        {{-0.5f,0.5f,-0.5f},{1.0f,1.0f,1.0f,1.0f}},//2
        {{-0.5f,-0.5f,0.5f},{1.0f,1.0f,1.0f,1.0f}},//6
        {{-0.5f,0.5f,-0.5f},{1.0f,1.0f,1.0f,1.0f}},//3
        {{-0.5f,-0.5f,-0.5f},{1.0f,1.0f,1.0f,1.0f}},//6
        {{-0.5f,-0.5f,0.5f},{1.0f,1.0f,1.0f,1.0f}},//6
        //Right of cube
        {{0.5f,0.5f,-0.5f},{0.0f,0.0f,1.0f,1.0f}}, //1
        {{0.5f,0.5f,0.5f},{0.0f,0.0f,1.0f,1.0f}},//2
        {{0.5f,-0.5f,-0.5f},{0.0f,0.0f,1.0f,1.0f}},//3
        {{0.5f,0.5f,0.5f},{0.0f,0.0f,1.0f,1.0f}},//2
        {{0.5f,-0.5f,0.5f},{0.0f,0.0f,1.0f,1.0f} },//3
        {{0.5f,-0.5f,-0.5f},{0.0f,0.0f,1.0f,1.0f}},//6
        //Top of cube? 
        {{-0.5f,0.5f,0.5f},{0.0f,1.0f,1.0f,1.0f}}, //1
        {{0.5f,0.5f,0.5f},{0.0f,1.0f,1.0f,1.0f}},//2
        {{-0.5f,0.5f,-0.5f},{0.0f,1.0f,1.0f,1.0f}},//3
        {{0.5f,0.5f,0.5f},{0.0f,1.0f,1.0f,1.0f}},//2
        {{0.5f,0.5f,-0.5f},{0.0f,1.0f,1.0f,1.0f} },//3
        {{-0.5f,0.5f,-0.5f},{0.0f,1.0f,1.0f,1.0f}},//6
        //Bottom of cube? 
        {{-0.5f,-0.5f,0.5f},{1.0f,0.0f,1.0f,1.0f}},//2
        {{-0.5f,-0.5f,-0.5f},{1.0f,0.0f,1.0f,1.0f} },//3
        {{0.5f,-0.5f,-0.5f},{1.0f,0.0f,1.0f,1.0f}},//6
        {{0.5f,-0.5f,0.5f},{1.0f,0.0f,1.0f,1.0f}}, //1
        {{-0.5f,-0.5f,0.5f},{1.0f,0.0f,1.0f,1.0f}},//2
        {{0.5f,-0.5f,-0.5f},{1.0f,0.0f,1.0f,1.0f}},//3
        
    };

    D3D11_SUBRESOURCE_DATA sd{};
    sd.pSysMem = v;

    HRESULT hr = Direct3D_GetDevice()->CreateBuffer(&bd, &sd, &g_pVertexBuffer);
    if (FAILED(hr)) {
        hal::dout << "Sprite.cpp:頂点バッファの生成に失敗しました。\n";
        return;
    }

    // デプスステンシルステートの設定
    D3D11_DEPTH_STENCIL_DESC dsd{};
    dsd.DepthEnable = TRUE; //using depth information 
    dsd.DepthFunc = D3D11_COMPARISON_LESS;
    dsd.StencilEnable = FALSE; 
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    hr = Direct3D_GetDevice()->CreateDepthStencilState(&dsd, &g_pDepthStencilState);

    D3D11_RASTERIZER_DESC rasterizer_desc{}; 
    rasterizer_desc.FillMode = D3D11_FILL_SOLID;
    rasterizer_desc.CullMode = D3D11_CULL_BACK; 
    rasterizer_desc.FrontCounterClockwise = FALSE; 
    rasterizer_desc.DepthClipEnable = TRUE; 
    Direct3D_GetDevice()->CreateRasterizerState(&rasterizer_desc, &g_pRasterizerState);
}

void Cube_Finalize()
{
    SAFE_RELEASE(g_pRasterizerState);
    SAFE_RELEASE(g_pDepthStencilState);
    SAFE_RELEASE(g_pVertexBuffer);
}

void Cube_Draw(const XMMATRIX& world)
{
    //Setting Shader 
    Shader3D_Begin(); 

    // デブスステンシルステートの設定
    Direct3D_GetContext()->OMSetDepthStencilState(g_pDepthStencilState, 0);

    //Rasterizer state setting 
    Direct3D_GetContext()->RSSetState(g_pRasterizerState);

    //Practice 
    //XMMATRIX world = XMMatrixTranslation(-4.5f,0.5f,-4.5f); straight moving 
    //static float x{ 0.0f };
    //XMMATRIX world = XMMatrixTranslation(0.5f, 0.5f, 0.5f);
    //XMMATRIX trans = XMMatrixTranslation(-5.0f + x, 0.0f, -5.0f);
    //XMMATRIX rotation = XMMatrixRotationY(1.0f+x);
    //x += 0.05;
    //Setting World Coordinates Matrix
    Shader3D_SetWorldMatrix(world);

    //Setting View Coordinates matrix 
    XMMATRIX view = XMMatrixLookAtLH({2.0f,3.0f,-9.0f},{0.0f,0.0f,0.0f},{0.0f,1.0f,0.0f});
    Shader3D_SetViewMatrix(view);

    //Setting Project Coordinates 
    XMMATRIX proj = XMMatrixPerspectiveFovLH(XMConvertToRadians(60.0f),(float) SCREEN_WIDTH/SCREEN_HEIGHT, 0.01f, 100.0f);
    Shader3D_SetProjectMatrix(proj);

    // 頂点バッファを描画パイプラインに設定
    UINT stride = sizeof(Vertex);
    UINT offset = 0;
    Direct3D_GetContext()->IASetVertexBuffers(0, 1, &g_pVertexBuffer, &stride, &offset);


    // プリミティブトポロジーの設定
    Direct3D_GetContext()->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // ポリゴン描画命令発行
    Direct3D_GetContext()->Draw(NUM_VERTEX, 0);
}
