// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "SpriteStorage.h"

namespace OpenXcom::SpriteStudio
{
struct Rect
{
	int x, y, w, h;
	bool contains(int a, int b) const { return a >= x && b >= y && a < x + w && b < y + h; }
};
enum class Scene { Pixels, Classic, Iso3D, FPS };
void drawStage(Surface &page, Rect viewport, Scene scene, int angle, int zoom, int foot, int ground, const Colors &palette);
}
