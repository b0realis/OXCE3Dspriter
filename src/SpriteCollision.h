// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>
#include <vector>

namespace OpenXcom::SpriteStudio
{
// OXCE extrudes a 16x16 template per occupied tile. A shared armour can
// inherit different heights on different units, so export only overrides.
struct Shape
{
	std::vector<int> loft;
	int stand = -1, kneel = -1, lift = -1;
	bool empty() const { return loft.empty() && stand < 0 && kneel < 0 && lift < 0; }
	void apply(const Shape &changes);
	bool occupied(const std::vector<unsigned short> &data, int x, int y) const;
	int side() const { return loft.size() == 4 ? 32 : 16; }
	int part(int x, int y) const;
	std::string rules(const std::string &armor) const;
};
}
