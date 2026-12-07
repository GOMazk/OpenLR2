#pragma once

#include "structure.h"

int ScreenCapture(uint iGrHandle, int x, int y);
extern int hBackImage;
int SetBackground(int hImage);

int Resize(game* g, double skinX, double skinY, bool bit16);
// \param counter #RESOLUTION value, coming from beatoraja
// https://github.com/exch-bms2/beatoraja/blob/f0f53c15f73e0072d672a3cc348215601f6ed157/src/bms/player/beatoraja/skin/lr2/LR2SkinHeaderLoader.java#L104
void GetConfigResolution(int counter, int* outX, int* outY);
extern int skinSizeX, skinSizeY;
extern int screenSizeX, screenSizeY;
