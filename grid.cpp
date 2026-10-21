/*----------------------------------------------------
 HEADER COMMENT

 Create a cgrid
 Grid.cpp
                                   Author: Carina Chao
                                   Date: 2026/09/14
 ----------------------------------------------------*/
#include "grid.h"
#include "config.h"
#include "direct3d.h"
#include "debug_ostream.h"
#include "shader3D.h"

#include <d3d11.h>
#include <DirectXMath.h>
using namespace DirectX;

static ID3D11Buffer* g_pVertexBuffer = nullptr;

struct Vertex
{
    XMFLOAT3 position; // 頂点座標
    XMFLOAT4 color; //color
};

// for now, we are doing 1x1 sized grids 
static constexpr int COL_X{ 10 };
static constexpr int ROW_Z{ 10 };
static constexpr int LINE_X{COL_X+1}; 
static constexpr int LINE_Z{ ROW_Z + 1 };
static constexpr int NUM_VERTEX{ LINE_X*2+LINE_Z*2 };

void Grid_Initialize()
{
    // 頂点バッファ生成
    D3D11_BUFFER_DESC bd
    {
        .ByteWidth = sizeof(Vertex) * NUM_VERTEX,
        .Usage = D3D11_USAGE_IMMUTABLE,
        .BindFlags = D3D11_BIND_VERTEX_BUFFER,
        .CPUAccessFlags = 0,
    };

    // grid coordniates
    Vertex v[NUM_VERTEX]{};
    constexpr float GRID_SIZE_X{ 1.0f * COL_X };
    constexpr float GRID_SIZE_Z{ 1.0f * ROW_Z };
    constexpr float START_X{ GRID_SIZE_X * -0.5 };
    constexpr float START_Z{ GRID_SIZE_Z * -0.5 };
    int index = 0; 
    for (int i = 0; i < LINE_X; i++)
    {
        float x = START_X + i * 1.0f;
        v[index + 0] = {    {x,0.0f,START_Z},               {0.5f,1.0f,0.0f,1.0f} };
        v[index + 1 ] = {   {x,0.0f,START_Z+GRID_SIZE_Z},   {0.5f,1.0f,0.0f,1.0f} };
        index+=2;
    }

    for (int i = 0; i < LINE_Z; i++)
    {
        float z = START_Z + i * 1.0f;
        v[index ++] = { {START_X,0.0f,z},               {0.5f,1.0f,0.0f,1.0f} };
        v[index ++] = { {START_X+GRID_SIZE_X,0.0f,z},   {0.5f,1.0f,0.0f,1.0f} };
    }

    D3D11_SUBRESOURCE_DATA sd{};
    sd.pSysMem = v;

    HRESULT hr = Direct3D_GetDevice()->CreateBuffer(&bd, &sd, &g_pVertexBuffer);
    if (FAILED(hr)) {
        hal::dout << "Sprite.cpp:頂点バッファの生成に失敗しました。\n";
        return;
    }
}

void Grid_Finalize()
{
    SAFE_RELEASE(g_pVertexBuffer);
}

void Grid_Draw()
{
    //Setting Shader 
    Shader3D_Begin();

    //Setting World Coordinates Matrix
    Shader3D_SetWorldMatrix(XMMatrixIdentity());

    //Setting View Coordinates matrix 
    XMMATRIX view = XMMatrixLookAtLH({ 2.0f,3.0f,-9.0f }, { 0.0f,0.0f,0.0f }, { 0.0f,1.0f,0.0f });
    Shader3D_SetViewMatrix(view);

    //Setting Project Coordinates 
    XMMATRIX proj = XMMatrixPerspectiveFovLH(XMConvertToRadians(60.0f), (float)SCREEN_WIDTH / SCREEN_HEIGHT, 0.01f, 100.0f);
    Shader3D_SetProjectMatrix(proj);

    // 頂点バッファを描画パイプラインに設定
    UINT stride = sizeof(Vertex);
    UINT offset = 0;
    Direct3D_GetContext()->IASetVertexBuffers(0, 1, &g_pVertexBuffer, &stride, &offset);


    // プリミティブトポロジーの設定
    Direct3D_GetContext()->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);

    // ポリゴン描画命令発行
    Direct3D_GetContext()->Draw(NUM_VERTEX, 0);
}
