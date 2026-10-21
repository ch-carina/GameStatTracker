/*----------------------------------------------------
 HEADER COMMENT

 shader3D.h 
 draw 3D shaders 
                                   Author: Carina Chao
                                   Date: 2026/09/14
 ----------------------------------------------------*/
#ifndef SHADER3D_H
#define	SHADER3D_H

#include <d3d11.h>
#include <DirectXMath.h>

bool Shader3D_Initialize();
void Shader3D_Finalize();

void Shader3D_SetWorldMatrix(const DirectX::XMMATRIX& matrix);
void Shader3D_SetViewMatrix(const DirectX::XMMATRIX& matrix);
void Shader3D_SetProjectMatrix(const DirectX::XMMATRIX& matrix);

void Shader3D_Begin();

#endif // SHADER3D_H
