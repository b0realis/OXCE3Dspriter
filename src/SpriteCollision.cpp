// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteCollision.h"
#include <sstream>

namespace OpenXcom::SpriteStudio
{
void Shape::apply(const Shape &changes)
{
	if (!changes.loft.empty()) loft = changes.loft;
	if (changes.stand >= 0) stand = changes.stand;
	if (changes.kneel >= 0) kneel = changes.kneel;
	if (changes.lift >= 0) lift = changes.lift;
}

int Shape::part(int x, int y) const
{
	// Same quadrant order as TileEngine::voxelCheck for large units.
	return loft.size() == 4 ? ((x / 16) ^ 1) + 2 * (y / 16) : 0;
}

bool Shape::occupied(const std::vector<unsigned short> &data, int x, int y) const
{
	if (loft.empty() || x < 0 || y < 0 || x >= side() || y >= side()) return false;
	int id = loft[part(x,y)];
	if (id < 0 || size_t(id) >= data.size()/16) return false;
	return (data[id*16 + y%16] & (1u << (15-x%16))) != 0;
}

std::string Shape::rules(const std::string &armor) const
{
	std::ostringstream out;
	out << "armors:\n  - type: '";
	for (char c : armor)
	{
		if (static_cast<unsigned char>(c) < 32) return {};
		if (c == '\'') out << '\'';
		out << c;
	}
	out << "'\n";
	if (!loft.empty())
	{
		out << "    loftempsSet: [";
		for (size_t i = 0; i < loft.size(); ++i) out << (i ? ", " : "") << loft[i];
		out << "]\n";
	}
	if (stand >= 0) out << "    standHeight: " << stand << "\n";
	if (kneel >= 0) out << "    kneelHeight: " << kneel << "\n";
	if (lift >= 0) out << "    floatHeight: " << lift << "\n";
	return out.str();
}
}
