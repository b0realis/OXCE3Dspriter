// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "SpriteCollision.h"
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
class RuleItem;

State *makeSpriteViewer();

namespace SpriteStudio
{
enum class View { Atlas, Unit, Frames, Effects, Sheets, Guns };
enum class Pose { Idle, Walk, Turn, Kneel, Aim, Fire, Death, Burn, Count };
inline constexpr const char *poses[] = {"Idle", "Walk", "Turn", "Kneel", "Aim", "Fire", "Death", "Burn"};
inline bool actorView(View v) { return v == View::Unit || v == View::Guns; }

struct Picture
{
	int width = 0, height = 0, count = 0;
	std::vector<unsigned char> pixels;
	std::string source, details;
	int steps = 1;
	std::vector<std::string> files; // original virtual paths, including ZIP members
	int feetX = -1, feetY = -1;
	std::string armor;
	Shape shape;
	bool kneeling = false;
	std::vector<unsigned char> effects; // projectiles and impacts are outside the unit mask
};

struct Entry
{
	std::string name, search;
	const Unit *unit = nullptr;
	const Armor *armor = nullptr;
	std::string sheet;
	int first = 0, length = 0;
	const RuleItem *gun = nullptr;
	int anchor = 31;
};

// A model and its chosen weapon survive tab changes. A direction is distinct
// from an animation tick, so turning a dying unit never resets its pose.
struct Selection
{
	Pose pose = Pose::Idle;
	int model = 0, gun = -1;
	bool fps = true;
};

class Library
{
	Mod *_mod;
	std::unique_ptr<SavedBattleGame> _battle;
	std::vector<Entry> _rows, _units, _effects, _sheets, _guns;
	const Surface *_atlas;
	void effects();
public:
	Library(Mod *mod, Language *lang);
	~Library();
	const std::vector<Entry> &entries(View view) const;
	Picture read(View view, int row, int frame, int phase, Selection selection = {});
	Picture atlas() const;
};
}
}
