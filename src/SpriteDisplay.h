// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>

namespace OpenXcom::SpriteStudio
{
struct Size
{
	int w, h;
	bool fits(Size space) const { return w<=space.w && h<=space.h; }
	bool operator==(Size other) const { return w==other.w && h==other.h; }
};

inline constexpr Size WindowSizes[]={
	{640,400},{800,500},{960,600},{1024,640},{1152,720},
	{1280,720},{1280,800},{1440,900},{1600,900},{1920,1080}
};

// SDL 1.2 reports desktop dimensions before the first window opens.
// Leave room for the title bar, menu bar, Dock or taskbar.
inline Size fitWindow(Size wanted,Size desktop)
{
	const int w=std::max(480,desktop.w-std::max(48,desktop.w/16));
	const int h=std::max(300,desktop.h-std::max(100,desktop.h/8));
	return {std::clamp(wanted.w,480,w),std::clamp(wanted.h,300,h)};
}

// Keep the usual 2x pixels where possible. On a smaller desktop fit
// the whole minimum layout, using the same scale along both axes.
inline Size editorSize(Size display)
{
	const double scale=std::min({2.,display.w/480.,display.h/300.});
	return {std::max(480,int(display.w/scale)),std::max(300,int(display.h/scale))};
}

Size fitted(Size wanted);
void startDisplay();
void saveDisplay();
}
