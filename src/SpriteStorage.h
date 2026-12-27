// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "SpriteLibrary.h"
#include <SDL.h>
#include <array>
#include <set>

namespace OpenXcom::SpriteStudio
{
using Colors = std::array<SDL_Color, 256>;
std::string saveFile(std::string name, std::string extension, const std::vector<unsigned char> &data);
std::string savePng(const Picture &picture, const Colors &colors, std::string name);

class Backups
{
	std::string _dir;
	std::set<std::string> _saved;
	bool copyFile(const std::string &name);
public:
	bool protect(const Picture &picture, const Colors &colors, std::string &status);
};
}
