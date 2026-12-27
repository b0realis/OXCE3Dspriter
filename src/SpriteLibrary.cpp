// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteLibrary.h"
#include "FirstPersonSpriteHits.h"
#include "../Battlescape/UnitSprite.h"
#include "../Engine/FileMap.h"
#include "../Engine/GraphSubset.h"
#include "../Engine/RNG.h"
#include "../Engine/SurfaceSet.h"
#include "../Engine/Unicode.h"
#include "../Mod/Armor.h"
#include "../Mod/ExtraSprites.h"
#include "../Mod/Mod.h"
#include "../Mod/RuleItem.h"
#include "../Mod/Unit.h"
#include "../Savegame/BattleUnit.h"
#include "../Savegame/SavedBattleGame.h"
#include <algorithm>
#include <set>

namespace OpenXcom::SpriteStudio
{
using std::to_string;

namespace
{
// Even a preview battle can pick a random hidden-movement background.
struct PreserveRandom
{
	RNG::RandomState saved = RNG::globalRandomState();
	~PreserveRandom() { RNG::globalRandomState() = saved; }
};

std::string path(const std::string &name)
{
	return FileMap::fileExists(name) ? FileMap::at(name)->fullpath : name;
}

// Follow ExtraSprites' load order, including sheets split into a grid and
// individual files in a directory. A later pack can replace just one frame.
std::string source(Mod *mod, const std::string &sheet, const SurfaceSet *set, int frame)
{
	std::string file = "UNITS/" + sheet;
	auto it = mod->getExtraSprites().find(sheet);
	if (it != mod->getExtraSprites().end())
	{
		for (auto *pack : it->second)
		{
			if (pack->getSingleImage()) continue;
			int index = frame;
			if (index >= set->getMaxSharedFrames()) index -= pack->getModOwner()->offset;
			for (const auto &[start, name] : *pack->getSprites())
			{
				if (name.empty() || index < start) continue;
				if (name.back() == '/')
				{
					const auto &files = FileMap::getVFolderContents(name);
					std::vector<std::string> images;
					std::copy_if(files.begin(), files.end(), std::back_inserter(images), ExtraSprites::isImageFile);
					std::sort(images.begin(), images.end(), Unicode::naturalCompare);
					if (index - start < (int)images.size()) file = name + images[index - start];
				}
				else
				{
					int count = pack->getSubX() && pack->getSubY() ?
						(pack->getWidth() / pack->getSubX()) * (pack->getHeight() / pack->getSubY()) : 1;
					if (index - start < count) file = name;
				}
			}
		}
	}
	return path(file);
}

Picture copy(const Surface &s, int x, int y, int w, int h, int count)
{
	Picture picture{w, h, count, {}, {}, {}};
	picture.pixels.resize(size_t(w) * h);
	for (int line = 0; line < h; ++line)
		std::copy_n(s.getRaw(x, y + line), w, picture.pixels.data() + line * w);
	return picture;
}

int turret(Mod *mod, const Entry &entry)
{
	int type = -1;
	auto check = [&](const RuleItem *item) {
		if (item && item->getTurretType() >= 0) type = item->getTurretType();
	};
	check(mod->getItem(entry.name, false));
	for (auto item : entry.armor->getBuiltInWeapons()) check(item);
	for (const auto &level : entry.unit->getBuiltInWeapons())
		for (auto item : level) check(item);
	return type;
}
}

Library::Library(Mod *mod, Language *lang) : _mod(mod), _atlas(FirstPerson::turretPicture(mod->getFirstPerson()))
{
	PreserveRandom guard;
	_battle = std::make_unique<SavedBattleGame>(mod, lang, true);
	if (_atlas && _atlas->getWidth() == 512 && _atlas->getHeight() % 32 == 0)
		_rows.resize(_atlas->getHeight() / 32);
	for (int row = 0; row < (int)_rows.size(); ++row)
		_rows[row].name = _rows[row].search = to_string(row);

	// Include every physical row, even unused layers from inactive campaigns.
	for (const auto &group : mod->getFirstPerson().turretSprites())
	{
		const auto &sheet = group.first;
		auto label = [&](int row, const std::string &role) {
			if (row < 0 || row >= (int)_rows.size()) return;
			Entry &entry = _rows[row];
			if (entry.name == to_string(row)) entry.name += " " + sheet.substr(0, sheet.find_last_of('.')) + " " + role;
			entry.search += " " + sheet + " " + role;
		};
		for (const auto &art : group.second)
		{
			label(art.body, "body");
			for (int row : art.mounts) label(row, "mount");
			for (int row : art.walk) label(row, "walk");
			for (int row : art.hover) label(row, "hover");
		}
	}

	std::set<const Armor *> listed;
	auto add = [&](const std::string &name, const Unit *unit, const Armor *armor) {
		if (!armor || armor->getSpriteSheet().empty()) return;
		_units.push_back({name, name + " " + armor->getType() + " " + armor->getSpriteSheet(), unit, armor, armor->allowsMoving()});
		listed.insert(armor);
	};
	for (const auto &[id, unit] : mod->getUnitsByType())
		add(id, unit, unit->getArmor());
	for (const auto &id : mod->getArmorsList())
	{
		auto *armor = mod->getArmor(id);
		if (!listed.count(armor)) add(id, nullptr, armor);
	}
}

Library::~Library() = default;

Picture Library::atlas() const
{
	return _rows.empty() ? Picture{} : copy(*_atlas, 0, 0, 512, _atlas->getHeight(), 8);
}

Picture Library::read(View view, int row, int frame, int phase, bool fps)
{
	if (row < 0 || row >= (int)entries(view).size()) return {};
	const auto &rules = _mod->getFirstPerson();
	if (view == View::Atlas)
	{
		auto p = copy(*_atlas, (frame % 8) * 64, row * 32, 64, 32, 8);
		p.source = path(rules.turretAtlas().file);
		p.details = "Atlas 512 x " + to_string(_atlas->getHeight()) + "   Cell " + to_string(frame % 8 * 64) + ", " + to_string(row * 32);
		return p;
	}

	PreserveRandom guard;
	const auto &entry = _units[row];
	const Armor *armor = entry.armor;
	const auto &sheet = armor->getSpriteSheet();
	auto *set = _mod->getSurfaceSet(sheet, false);
	Picture p;
	p.source = sheet;
	if (!set || !set->getTotalFrames())
	{
		p.details = "No frames in " + sheet;
		return p;
	}
	if (view == View::Frames)
	{
		int count = (int)set->getTotalFrames();
		frame %= count;
		if (auto *s = set->getFrame(frame))
			p = copy(*s, 0, 0, s->getWidth(), s->getHeight(), count);
		p.count = count; // Empty slots are legal in sparse mod packs.
		p.source = source(_mod, sheet, set, frame);
		p.details = sheet + "   " + to_string(count) + " frames";
		return p;
	}

	// Soldier-only armour has no Unit rule. Borrow a stat block for the
	// mannequin, never its weapon or a soldier from the player's campaign.
	const int size = armor->getSize();
	if (!entry.movable) phase = 0;
	if (_mod->getUnitsByType().empty() || size < 1 || size > 2) return p;
	StatAdjustment difficulty{};
	const Unit *rule = entry.unit ? entry.unit : _mod->getUnitsByType().begin()->second;
	BattleUnit actor(_mod, rule, FACTION_HOSTILE, 81000, nullptr, armor, &difficulty, 0, nullptr);
	actor.setDirection(frame % 8);
	if (entry.unit) actor.setTurretType(turret(_mod, entry));
	Surface buffer(64, 64);
	buffer.clear();
	bool custom = fps && FirstPerson::drawTurretFrame(_battle.get(), &actor, 0, buffer, phase);
	if (!custom)
	{
		UnitSprite sprite(&buffer, _mod, _battle.get(), phase, false, 0, 0);
		if (phase) sprite.setWalkOverride(phase - 1);
		// A mod may omit a particular direction or walk phase. Keep the
		// navigation and file information available for diagnosing that slot.
		try
		{
			for (int part = 0; part < size * size; ++part)
				sprite.draw(&actor, part, 16 + (part % 2 - part / 2) * 16, 8 + (part % 2 + part / 2) * 8, 0, GraphSubset(64, 64), false);
		}
		catch (const std::exception &error)
		{
			p.count = 8;
			p.details = error.what();
			p.source = source(_mod, sheet, set, 0);
			return p;
		}
	}
	p = copy(buffer, 0, 0, 64, 64, 8);
	p.source = custom ? path(rules.turretAtlas().file) : source(_mod, sheet, set, 0);
	p.details = (custom ? "FPS  " : "UnitSprite  ") + sheet + "   " + armor->getType() + "   Routine " + to_string(armor->getDrawingRoutine());
	return p;
}
}
