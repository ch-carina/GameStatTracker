/*----------------------------------------------------
 HEADER COMMENT

 Create a cube 
                                   Author: Carina Chao
                                   Date: 2026/09/14
 ----------------------------------------------------*/
#ifndef CUBE_H
#define CUBE_H

#include <DirectXMath.h>

void Cube_Initialize();
void Cube_Finalize();
void Cube_Draw(const DirectX::XMMATRIX& world);

#endif // CUBE_H

