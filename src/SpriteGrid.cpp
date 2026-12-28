// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteViewer.h"
#include <algorithm>

namespace OpenXcom::SpriteStudio
{
namespace
{
constexpr int Left = 25, Top = 12;
}

Rect SpriteViewer::viewport() const
{
	Rect v = _canvas;
	v.h -= stripHeight();
	// Reserve the same space during Tab comparison so the image stays still.
	if (_grid.visible && _grid.numbers)
	{
		v.x += Left;
		v.w -= Left;
		v.y += Top;
		v.h -= Top;
	}
	return v;
}

// Anchor ticks to source (0,0), even if panning has moved it off screen.
// Skip labels independently of lines so they never run into one another.
void SpriteViewer::drawRulers(Rect v, int stepX, int stepY)
{
	auto axis = [&](bool horizontal, int origin, int size, int start, int end, int step) {
		int major = step;
		while (major < (horizontal ? 28 : 13)) major *= 2;
		int first = std::max(0, (start - origin + step - 1) / step);
		for (int pos = origin + first * step; pos < end && pos <= origin + size * _zoom; pos += step)
		{
			bool label = (pos - origin) % major == 0;
			int mark = label ? 4 : 2;
			if (horizontal)
			{
				box({pos, v.y - mark, 1, mark}, _muted);
				if (label) text(pos + 2, v.y - Top, end - pos - 2, std::to_string((pos - origin) / _zoom), _white);
			}
			else
			{
				box({v.x - mark, pos, mark, 1}, _muted);
				if (label && pos + 5 < end)
					text(v.x - Left, pos - 4, Left - 4, std::to_string((pos - origin) / _zoom), _white);
			}
		}
	};
	axis(true, _x, _pic.width, v.x, v.x + v.w, stepX);
	axis(false, _y, _pic.height, v.y, v.y + v.h, stepY);
}

void SpriteViewer::drawGridOptions(int x, int y, int w)
{
	int half = w / 2, third = w / 3;
	button(x, y, half - 1, Grid, "Grid", _grid.visible);
	button(x + half, y, w - half, GridOptions, "Done");
	box({x, y + 14, 11, 9}, nearestColour(_colors, _grid.color));
	button(x + 13, y + 13, w - 13, GridInk, "Use ink");
	button(x, y + 26, third - 1, GridLight, "White");
	button(x + third, y + 26, third - 1, GridDark, "Black");
	button(x + third * 2, y + 26, w - third * 2, GridAccent, "Cyan");
	auto stepper = [&](int top, Tool minus, Tool plus, const std::string &value) {
		button(x, top, 12, minus, "-");
		text(x + 16, top + 1, w - 29, value, _white);
		button(x + w - 12, top, 12, plus, "+");
	};
	stepper(y + 40, GridFaint, GridBold, std::to_string(_grid.opacity) + "%");
	stepper(y + 54, GridNarrow, GridWide, "X " + std::to_string(_grid.width) + " px");
	stepper(y + 67, GridShort, GridTall, "Y " + std::to_string(_grid.height) + " px");
	button(x, y + 80, w, GridLink, "Link X + Y", _grid.linked);
	int q = w / 4;
	button(x, y + 93, q - 1, Grid1, "1");
	button(x + q, y + 93, q - 1, Grid4, "4");
	button(x + q * 2, y + 93, q - 1, Grid8, "8");
	button(x + q * 3, y + 93, w - q * 3, Grid16, "16");
	button(x, y + 106, w, GridNumbers, "Numbers", _grid.numbers);
	text(x, y + 120, w, "Shift   x8 px", _muted);
}

void SpriteViewer::adjustGrid(Tool tool)
{
	auto &g = _grid;
	const int step = SDL_GetModState() & KMOD_SHIFT ? 8 : 1;
	auto resize = [&](int &axis, int change) {
		axis = std::clamp(axis + change, 1, PixelGrid::Limit);
		if (g.linked) g.width = g.height = axis;
	};
	switch (tool)
	{
	case GridOptions:
		_gridOptions = !_gridOptions;
		if (_gridOptions) g.visible = true;
		return;
	case GridInk:
		if (!_ink) { _message = "Select a non-transparent ink first"; return; }
		g.color = _colors[_ink];
		break;
	case GridLight: g.color = {255,255,255,0}; break;
	case GridDark: g.color = {0,0,0,0}; break;
	case GridAccent: g.color = {64,224,208,0}; break;
	case GridFaint: g.opacity = std::max(0, g.opacity - 5); break;
	case GridBold: g.opacity = std::min(100, g.opacity + 5); break;
	case GridLink: g.linked = !g.linked; if (g.linked) g.height = g.width; break;
	case GridNumbers: g.numbers = !g.numbers; break;
	case GridNarrow: resize(g.width, -step); break;
	case GridWide: resize(g.width, step); break;
	case GridShort: resize(g.height, -step); break;
	case GridTall: resize(g.height, step); break;
	case Grid1: g.width = g.height = 1; break;
	case Grid4: g.width = g.height = 4; break;
	case Grid8: g.width = g.height = 8; break;
	case Grid16: g.width = g.height = 16; break;
	default: return;
	}
	g.visible = true;
	if (tool >= GridInk && tool <= GridBold) _gridDirty = true;
}
}
