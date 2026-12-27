// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <memory>
#include <string>
#include <vector>

namespace OpenXcom
{
class Armor;
class Language;
class Mod;
class SavedBattleGame;
class State;
class Surface;
class Unit;

State *makeSpriteViewer();

namespace SpriteStudio
{
enum class View { Atlas, Unit, Frames };

struct Picture
{
	int width = 0, height = 0, count = 0;
	std::vector<unsigned char> pixels;
	std::string source, details;
};

// A sheet can have several users with different armour, scripts and weapons.
// Keep just the rules until a row is actually opened.
struct Entry
{
	std::string name, search;
	const Unit *unit = nullptr;
	const Armor *armor = nullptr;
	bool movable = false;
};

class Library
{
	Mod *_mod;
	std::unique_ptr<SavedBattleGame> _battle;
	std::vector<Entry> _rows, _units;
	const Surface *_atlas;
public:
	Library(Mod *mod, Language *lang);
	~Library();
	const std::vector<Entry> &entries(View view) const { return view == View::Atlas ? _rows : _units; }
	Picture read(View view, int row, int frame, int phase, bool fps);
	Picture atlas() const;
};
}
}
