#include <Windows.h>
#include "application.h"
#include "direct3d.h"
#include "shader.h"
#include "shader3D.h"
#include "texture.h"
#include "sprite.h"
#include "config.h"
#include "cube.h"
#include "grid.h"
#include <DirectXMath.h>

using namespace DirectX;

static float g_AccumulatedTime{0.0f};
static float g_X{};
static float g_Angle{};
static float g_Scale{};

bool Application_Initialize(HWND hWnd)
{
	//Initializing Direct3D
	if (!Direct3D_Initialize(hWnd)) return false;

	Shader_Initialize(Direct3D_GetDevice(), Direct3D_GetContext()); //Shader Initialize (Reading Shader file) 
	Shader3D_Initialize(); //Shader3D
	Grid_Initialize();
	Cube_Initialize();

	Texture_Initialize();

	Sprite_Initialize();

	return true; 
}
void Application_Finalize()
{
	// テクスチャの解放
	Texture_Finalize();
	// 各システムの終了処理
	Sprite_Finalize();
	Grid_Finalize();
	Cube_Finalize();
	Direct3D_Finalize();
	Shader_Finalize();
	Shader3D_Finalize();
}
void Application_Update(float delta_time)
{
	//if (rand() % 120 == 0) Sleep(500); keeping this so i can makes sure code is still functioning as expected 
	// ゲームの更新処理（入力、移動など）をここに記述します
	g_AccumulatedTime += delta_time;
	g_Angle += delta_time; 
	g_X += delta_time;
	g_Scale = 1.0f + (cosf(g_AccumulatedTime) + 1.0f) * 0.5f * 9.0f;
}
void Application_FixedUpdate()
{

}
void Application_Draw()
{
	

	Grid_Draw();
	XMMATRIX scale = XMMatrixScaling(g_Scale, 1.0f, g_Scale);
	XMMATRIX trans = XMMatrixTranslation(0.5f, 0.5f, -0.5f);
	XMMATRIX trans1 = XMMatrixTranslation(-5.0f, 0.0f, 5.0f);
	XMMATRIX rotation = XMMatrixRotationY(g_Angle);
	//Cube_Draw(trans*scale*trans1);
	
	//clock hands 
	XMMATRIX scaleHandSmall = XMMatrixScaling(0.25f, 0.25f, 3.0f);
	XMMATRIX transHandSmall = XMMatrixTranslation(0.0f, 0.25f, 1.5f);
	XMMATRIX rotHandSmall = XMMatrixRotationY(g_Angle/12.0f);
	Cube_Draw(scaleHandSmall*transHandSmall*rotHandSmall);
	XMMATRIX scaleHandLarge = XMMatrixScaling(0.25f, 0.25f, 5.0f);
	XMMATRIX transHandLarge = XMMatrixTranslation(0.0f, 0.0f, 2.5f);
	XMMATRIX rotHandLarge = XMMatrixRotationY(g_Angle*6.0f);
	Cube_Draw(scaleHandLarge*transHandLarge*rotHandLarge);

	
}
