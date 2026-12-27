// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteStage.h"
#include "../Engine/Surface.h"
#include <algorithm>
#include <cmath>

namespace OpenXcom::SpriteStudio
{
// Reverse-project a pixel onto a tiled practice floor. The stage never
// touches frame pixels, palette entries, game maps or battle simulation.
void drawStage(Surface &page, Rect v, Scene scene, int angle, int zoom, int foot, int ground, const Colors &palette)
{
	auto shade = [&](int r, int g, int b) {
		int best = 1000000, index = 1;
		for (int i = 1; i < 256; ++i)
		{
			auto c = palette[i];
			int d = (r-c.r)*(r-c.r) + (g-c.g)*(g-c.g) + (b-c.b)*(b-c.b);
			if (d < best) { best = d; index = i; }
		}
		return Uint8(index);
	};
	const auto seam = shade(16, 22, 38), plate = shade(51, 65, 87), ridge = shade(75, 92, 113);
	const auto dark = shade(29, 42, 64), beam = shade(63, 193, 205), light = shade(165, 221, 240);
	const bool fps = scene == Scene::FPS, iso = scene == Scene::Classic;
	const double yaw = (1 + (iso ? 0 : angle)) * 0.7853981634;
	const double c = std::cos(yaw), s = std::sin(yaw);
	const int tile = std::clamp(zoom * 23, 24, v.w / 2);
	const int horizon = std::min(v.h * 2/5, ground-1);
	for (int y = 0; y < v.h; ++y)
	{
		auto *line = page.getRaw(v.x, v.y+y);
		for (int x = 0; x < v.w; ++x)
		{
			int u = x - foot;
			if (fps && y < horizon + v.h/10)
			{
				int span = v.w/5, panel = (x + span/2) % span;
				bool side = panel < 4 || panel > span - 5;
				auto color = side ? seam : y < horizon ? dark : plate;
				if (y < v.h/9 || y > horizon + v.h/10-5) color = seam;
				if (y == v.h/9 || y == horizon) color = ridge;
				if (!side && y > v.h/9+3 && y < v.h/9+8) color = y == v.h/9+4 ? light : beam;
				if (panel < 2 && y > horizon/2 && y < horizon/2+9) color = beam;
				line[x] = color;
				continue;
			}
			double scale = fps ? double(ground-horizon)/(y-horizon) : 1.;
			double a = u*scale/tile, b = (y-ground)*scale/(tile*(iso ? 0.5 : 0.68));
			double i = fps ? a : a*c - b*s, j = fps ? b : a*s + b*c;
			int ix = int(std::floor(i+0.5)), iy = int(std::floor(j+0.5));
			double du = std::abs(i-ix), dv = std::abs(j-iy), edge = std::max(du, dv);
			auto color = (ix+iy)&1 ? dark : plate;
			if (edge > 0.48) color = seam;
			else if (edge > 0.46) color = ridge;
			else if (du > 0.39 && dv > 0.39) color = seam;
			if (!ix && !iy && edge > 0.42 && edge < 0.45 && std::min(du,dv) > 0.23) color = beam;
			if (a*a+4*b*b < 0.16) color = seam;
			line[x] = color;
		}
	}
}
}
