// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/SpriteCollision.h"
#include <cassert>

using OpenXcom::SpriteStudio::Shape;

int main()
{
	// A top-left bit in template one and a bottom-right bit in template two.
	std::vector<unsigned short> data(4 * 16);
	data[16] = 0x8000;
	data[47] = 0x0001;
	Shape small{{1}, 22, 14, 0};
	assert(small.side() == 16 && small.occupied(data, 0, 0));
	assert(!small.occupied(data, 15, 0) && !small.occupied(data, 16, 0));

	Shape large{{0,1,2,3}, 23, 12, 0};
	assert(large.side() == 32);
	assert(large.part(0,0) == 1 && large.part(16,0) == 0);
	assert(large.part(0,16) == 3 && large.part(16,16) == 2);
	assert(large.occupied(data, 0, 0) && large.occupied(data, 31, 31));
	assert(!large.occupied(data, -1, 0) && !large.occupied(data, 0, 32));
	assert(!large.occupied({}, 0, 0));

	Shape changes;
	changes.stand = 24;
	large.apply(changes);
	assert(large.stand == 24 && large.kneel == 12 && large.loft[1] == 1);
	assert(changes.rules("TEST'S") == "armors:\n  - type: 'TEST''S'\n    standHeight: 24\n");
	assert(changes.rules("TEST\nOTHER").empty());
	assert(large.rules("T").find("loftempsSet: [0, 1, 2, 3]") != std::string::npos);
}
