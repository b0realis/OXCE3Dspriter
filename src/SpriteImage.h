// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "SpriteEditing.h"
#include <SDL.h>
#include <array>
#include <string>

namespace OpenXcom::SpriteStudio
{
using Colors = std::array<SDL_Color, 256>;
using Mapping = std::array<unsigned char, 256>;

Uint8 nearestColour(const Colors &palette, SDL_Color color);

// Grid dimensions are source pixels, independent of display zoom and of
// the game's fixed inventory slots. Keep RGB across palette changes.
struct PixelGrid
{
	bool visible=false, numbers=true, linked=true;
	int width=1, height=1, opacity=40;
	SDL_Color color{64,224,208,0};
	static constexpr int Limit=256;
	Mapping blend(const Colors &palette) const;
	static int interval(int pixels,int zoom)
	{
		// Thin the lines in powers of two if adjacent ones would cover the art.
		int step=pixels*zoom;
		while (step>0 && step<3) step*=2;
		return step;
	}
};

struct Image
{
	int w = 0, h = 0;
	Pixels pixels;
	Colors colors{};
	int transparent = 0; // -1 when the source has no transparent entry
	// Preserve PNG-only alpha on Save As, even though the engine previews
	// a single transparent index. Empty for game-compatible images.
	Pixels alpha{};
	void useZero();
};

struct Document : Image
{
	int cellW = 0, cellH = 0;
	std::string path, handName;
	int sourceZero=0;
	enum Kind { Grid, Hand, Four } kind=Grid;
	int columns() const { return w / cellW; }
	int count() const { return columns() * (h / cellH); }
	bool fits() const;
	Pixels cell(int index) const;
	void put(int index, const Pixels &data);
};

Mapping matchPalette(const Colors &from, const Colors &to);
Image decodeImage(const Pixels &bytes, const Colors *convert = nullptr);
Pixels encodeImage(const Image &image, bool gif = false);
Image readImage(const std::string &filename, const Colors *convert = nullptr);
void copyItemText(const std::string &text);
std::string pasteItemText();
bool copyImage(const Image &image);
Image pasteImage(const Colors &to);
}
