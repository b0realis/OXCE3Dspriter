// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/SpriteTools.h"
#include "../src/SpriteCollision.h"
#include <cassert>

using namespace OpenXcom::SpriteStudio;

int main()
{
	assert(searchChar('z') == 'Z' && searchChar('_') == '_' && searchChar('4') == '4');

	// A shot's bright pixel is visible but never part of the soldier's mask.
	Frame shot{{1, 7, 0, 0, 0, 0}, {0, 1, 0, 0, 0, 0}};
	assert(shot.solid(0) && !shot.solid(1) && !shot.solid(2));
	Frame moved = shot.shifted(3, 1, 1);
	assert(moved.solid(4) && moved.pixels[5] == 7 && !moved.solid(5));
	assert(moved.shifted(3, -1, -1) == shot);
	Frame flat{{1, 0, 0, 1}, {}};
	assert(flat.shifted(2, 0, -1).pixels == Pixels({0, 1, 0, 0}));
	assert(flat.shifted(2, 1, 0).effects.empty());

	Marquee m;
	Frame stencil{{9, 0, 9, 9, 9, 0, 0, 0, 9}, {}};
	m.select(stencil.pixels,3,0,Pick::Area);
	assert(m.w==2 && m.h==2 && m.has(4,3) && !m.has(8,3));
	assert(m.extract(stencil,3).pixels == Pixels({9,0,9,9}));
	m.select(stencil.pixels,3,0,Pick::Colour);
	assert(m.has(2,3) && m.has(8,3) && !m.has(5,3));
	m.select(stencil.pixels,3,0,Pick::Lasso);
	m.drag(3,2); m.drag(3,6); m.finish(3,3);
	assert(m.has(4,3) && !m.has(8,3));
	m.select(shot.pixels,3,1,Pick::Box); m.drag(3,3);
	Frame block=m.extract(shot,3);
	flip(block,2,false); flip(block,2,true);
	assert(block.pixels==Pixels({0,0,7,1}) && block.effects==Pixels({0,0,1,0}));
	assert(ramp(0,0,5,4)==0 && ramp(7,0,0,-12)==1);
	assert(ramp(33,2,6,40)==111 && ramp(33,3,4,0)==33);
	assert(ramp(254,-1,-1,-19)==240);

	// Edits elsewhere must neither change this frame nor invalidate its redo.
	History<int, Frame> history;
	history.record(5, shot);
	history.record(6, flat);
	assert(!history.restore(7, moved, false));
	assert(history.restore(5, moved, false) && moved == shot);
	history.record(6, flat);
	assert(history.restore(5, moved, true) && moved == shot.shifted(3, 1, 1));
	assert(history.restore(5, moved, false));
	history.record(5, moved);
	assert(!history.restore(5, moved, true));

	History<int, int> bounded;
	for (int i=0; i<40; ++i) bounded.record(1, i);
	int value = 40;
	for (int i=39; i>=8; --i) assert(bounded.restore(1, value, false) && value == i);
	assert(!bounded.restore(1, value, false));
	for (int i=9; i<=40; ++i) assert(bounded.restore(1, value, true) && value == i);

	History<std::string, Shape> rules;
	Shape overrides;
	rules.record("A", overrides);
	overrides.kneel = 15;
	assert(rules.restore("A", overrides, false) && overrides.empty());
	assert(rules.restore("A", overrides, true) && overrides.kneel == 15);

	assert(stepInLoop(4, -1, 4, 7) == 7);
	assert(stepInLoop(7,  1, 4, 7) == 4);
	assert(stepInLoop(2,  1, 4, 7) == 4);
	assert(stepInLoop(9, -1, 4, 7) == 7);
	assert(stepInLoop(4,  1, 4, 4) == 4);
}
