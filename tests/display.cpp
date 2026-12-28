// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/SpriteDisplay.h"
#include <cassert>
#include <cmath>

using namespace OpenXcom::SpriteStudio;

int main()
{
	const Size large{3840,2160}, laptop{1280,800};
	assert(fitWindow(laptop,large)==laptop);
	assert((fitWindow(large,laptop)==Size{1200,700}));
	assert((fitWindow({0,-1},large)==Size{480,300}));
	assert((editorSize({1280,720})==Size{640,360}));
	for (Size screen:{Size{640,480},{1024,768},{1366,768},{1512,982},{1080,1920},large})
	{
		for (Size preset:WindowSizes)
		{
			Size window=fitWindow(preset,screen);
			assert(window.w<screen.w && window.h<=screen.h-100);
			assert(fitWindow(window,screen)==window);
		}
	}
	for (int w=480;w<=4096;w+=11)
		for (int h=300;h<=2160;h+=7)
		{
			const auto base=editorSize({w,h});
			assert(base.w>=480 && base.h>=300);
			assert(base.fits({w,h}));
			assert(std::abs(double(w)/base.w-double(h)/base.h)<0.007);
		}
}
