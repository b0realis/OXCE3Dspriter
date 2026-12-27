// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteLibrary.h"
#include "../Battlescape/Explosion.h"
#include "../Mod/RuleDamageType.h"
#include "../Savegame/BattleItem.h"
#include <cmath>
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
#include "../Mod/RuleSoldier.h"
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
	if (!FileMap::fileExists(file))
		for (const char *dir : {"UFOGRAPH/", "GEOGRAPH/", "TERRAIN/"})
			if (FileMap::fileExists(dir + sheet)) return dir + sheet;
	return file;
}

Picture copy(const Surface &s, int x, int y, int w, int h, int count)
{
	Picture picture;
	picture.width = w;
	picture.height = h;
	picture.count = count;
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
		auto label = [&](int row, const std::string &role, int size) {
			if (row < 0 || row >= (int)_rows.size()) return;
			Entry &entry = _rows[row];
			entry.anchor = size == 1 ? 24 : 32;
			if (entry.name == to_string(row)) entry.name += " " + sheet.substr(0, sheet.find_last_of('.')) + " " + role;
			entry.search += " " + sheet + " " + role;
		};
		for (const auto &art : group.second)
		{
			label(art.body, "body", art.size);
			for (int row : art.mounts) label(row, "mount", art.size);
			for (int row : art.walk) label(row, "walk", art.size);
			for (int row : art.hover) label(row, "hover", art.size);
		}
	}

	std::set<const Armor *> listed;
	auto add = [&](const std::string &name, const Unit *unit, const Armor *armor) {
		if (!armor || armor->getSpriteSheet().empty()) return;
		_units.push_back({name, name + " " + armor->getType() + " " + armor->getSpriteSheet(), unit, armor, armor->getSpriteSheet()});
		listed.insert(armor);
	};
	for (const auto &[id, unit] : mod->getUnitsByType())
		add(id, unit, unit->getArmor());
	for (const auto &id : mod->getArmorsList())
	{
		auto *armor = mod->getArmor(id);
		if (!listed.count(armor)) add(id, nullptr, armor);
	}
	effects();
}

Library::~Library() = default;

Picture Library::atlas() const
{
	return _rows.empty() ? Picture{} : copy(*_atlas, 0, 0, 512, _atlas->getHeight(), 8);
}

const std::vector<Entry> &Library::entries(View view) const
{
	switch (view)
	{
	case View::Atlas: return _rows;
	case View::Effects: return _effects;
	case View::Sheets: return _sheets;
	case View::Guns: return _guns;
	default: return _units;
	}
}

namespace
{
struct Impact
{
	std::string sheet;
	int start, length;
};

Impact impact(const RuleItem *item)
{
	const bool big = item->getDamageType() && !item->getDamageType()->isDirect();
	int length = item->getHitAnimationFrames();
	return {big ? "X1.PCK" : "SMOKE.PCK", item->getHitAnimation(),
		length > 0 ? length : big ? Explosion::EXPLODE_FRAMES : Explosion::BULLET_FRAMES};
}

const RuleItem *ammunition(const RuleItem *gun)
{
	const auto &ammo = *gun->getCompatibleAmmoForSlot(0);
	return ammo.empty() || !ammo.front() ? gun : ammo.front();
}
}

void Library::effects()
{
	// Lazy packs may have no SurfaceSet until first requested.
	std::set<std::string> names;
	for (const auto &[id, set] : _mod->getSpriteSets()) if (set && set->getTotalFrames()) names.insert(id);
	for (const auto &[name, packs] : _mod->getExtraSprites())
		for (auto *pack : packs) if (!pack->getSingleImage()) names.insert(name);
	for (const auto &name : names) _sheets.push_back({name, name, nullptr, nullptr, name});

	auto clip = [&](std::string title, const std::string &sheet, int start, int count) {
		if (start < 0 || !names.count(sheet)) return;
		// Land and water packs have independent offsets and can be sparse.
		// Don't manufacture a twin clip in a set that has no matching art.
		auto *set = _mod->getSurfaceSet(sheet, false);
		if (!set || start >= int(set->getTotalFrames())) return;
		count = std::min(count, int(set->getTotalFrames())-start);
		while (count && !set->getFrame(start)) { ++start; --count; }
		if (!count) return;
		_effects.push_back({title, title + " " + sheet, nullptr, nullptr, sheet, start, count});
	};
	clip("Ground fire", "SMOKE.PCK", 0, 4);
	clip("Unit on fire", "SMOKE.PCK", 4, 4);
	clip("Smoke", "SMOKE.PCK", Mod::SMOKE_OFFSET, 4);
	clip("Underwater smoke", "SMOKE.PCK", Mod::UNDERWATER_SMOKE_OFFSET, 4);
	clip("Explosion", "X1.PCK", 0, Explosion::EXPLODE_FRAMES);
	for (const auto &id : _mod->getItemsList())
	{
		auto *item = _mod->getItem(id, false);
		if (!item) continue;
		auto type = item->getBattleType();
		if (type == BT_FIREARM || type == BT_MELEE)
			_guns.push_back({id, id, nullptr, nullptr, "HANDOB.PCK", 0, 0, item});
		if (type == BT_NONE || type == BT_CORPSE) continue;
		auto hit = impact(item);
		clip("Impact " + id, hit.sheet, hit.start, hit.length);
		clip("Miss " + id, hit.sheet, item->getHitMissAnimation(), item->getHitMissAnimationFrames() > 0 ?
			item->getHitMissAnimationFrames() : hit.length);
		auto strike = [&](const char *name, int first, int frames) {
			clip(name + id, "HIT.PCK", first, frames > 0 ? frames : Explosion::HIT_FRAMES);
		};
		strike("Melee ", item->getMeleeAnimation(), item->getMeleeAnimationFrames());
		strike("Melee miss ", item->getMeleeMissAnimation(), item->getMeleeMissAnimationFrames());
		strike("Psi ", item->getPsiAnimation(), item->getPsiAnimationFrames());
		strike("Psi miss ", item->getPsiMissAnimation(), item->getPsiMissAnimationFrames());
		clip("Projectile " + id, "Projectiles", item->getBulletSprite(), 35);
		clip("Underwater " + id, "UnderwaterProjectiles", item->getBulletSprite(), 35);
	}
}

Picture Library::read(View view, int row, int frame, int phase, Selection selected)
{
	if (row < 0 || row >= (int)entries(view).size()) return {};
	const auto &rules = _mod->getFirstPerson();
	if (view == View::Atlas)
	{
		auto p = copy(*_atlas, (frame % 8) * 64, row * 32, 64, 32, 8);
		p.feetX = 32;
		// Atlas art is inserted at row 16 of the 64-row unit buffer.
		p.feetY = _rows[row].anchor;
		p.files = {rules.turretAtlas().file};
		p.source = path(p.files.front());
		p.details = "Atlas 512 x " + to_string(_atlas->getHeight()) + "   Cell " + to_string(frame % 8 * 64) + ", " + to_string(row * 32);
		return p;
	}

	PreserveRandom guard;
	if (view == View::Guns) { selected.gun = row; selected.pose = Pose::Fire; }
	if (view == View::Guns && _units.empty()) return {};
	const Entry &entry = view == View::Guns ? _units.at(selected.model) : entries(view)[row];
	const Armor *armor = entry.armor;
	const auto &sheet = entry.sheet;
	auto *set = _mod->getSurfaceSet(sheet, false);
	Picture p;
	p.source = sheet;
	if (!set || !set->getTotalFrames())
	{
		p.details = "No frames in " + sheet;
		return p;
	}
	if (!actorView(view))
	{
		int count = int(set->getTotalFrames()) - entry.first;
		if (entry.length) count = std::min(count, entry.length);
		if (count <= 0) { p.details = "Missing sequence in " + sheet; return p; }
		int index = entry.first + frame % count;
		if (auto *s = set->getFrame(index)) p = copy(*s, 0, 0, s->getWidth(), s->getHeight(), count);
		p.count = count;
		if (view == View::Frames && p.height == 40) p.feetY = 32;
		p.files = {source(_mod, sheet, set, index)};
		p.source = path(p.files.front());
		p.details = sheet + "   Frame " + to_string(index) + "   " + to_string(count) + " frames";
		return p;
	}

	const int size = armor->getSize();
	if (_mod->getUnitsByType().empty() || size < 1 || size > 2) return p;
	StatAdjustment difficulty{};
	const Unit *rule = entry.unit ? entry.unit : _mod->getUnitsByType().begin()->second;
	BattleUnit actor(_mod, rule, FACTION_HOSTILE, 81000, nullptr, armor, &difficulty, 0, nullptr);
	const auto pose = selected.pose;
	const RuleItem *gun = selected.gun >= 0 ? _guns.at(selected.gun).gun : nullptr;
	auto *ammo = gun ? ammunition(gun) : nullptr;
	auto hit = ammo ? impact(ammo) : Impact{"", -1, 0};
	if (gun && gun->getBattleType() == BT_MELEE)
		hit = {"HIT.PCK", gun->getMeleeAnimation(), gun->getMeleeAnimationFrames() > 0 ? gun->getMeleeAnimationFrames() : Explosion::HIT_FRAMES};
	const bool fire = pose == Pose::Fire;
	int steps = 8;
	if (pose == Pose::Death) steps = std::max(1, armor->getDeathFrames());
	if (fire) steps = 9 + (hit.start < 0 ? 0 : hit.length);
	phase %= steps;
	int direction = (frame + (pose == Pose::Turn ? phase : 0)) % 8;
	actor.setDirection(direction);
	if (entry.unit) actor.setTurretType(turret(_mod, entry));
	std::unique_ptr<BattleItem> held;
	int itemId = 1;
	if (gun && pose != Pose::Death)
	{
		held = std::make_unique<BattleItem>(gun, &itemId);
		held->setSlot(_mod->getInventoryRightHand());
		held->moveToOwner(&actor);
	}
	actor.aim(pose == Pose::Aim || (fire && phase >= 1 && phase < steps-1));
	actor.kneel(pose == Pose::Kneel);
	if (pose == Pose::Burn) actor.setFire(1);
	const int walk = pose == Pose::Walk && armor->allowsMoving() ? phase : -1;
	Surface buffer(64, 64);
	buffer.clear();
	const bool hover = actor.getOriginalMovementType() == MT_FLY;
	const bool custom = selected.fps && pose != Pose::Death &&
		FirstPerson::drawTurretFrame(_battle.get(), &actor, 0, buffer, hover ? phase : walk + 1);
	p.files = {custom ? rules.turretAtlas().file : source(_mod, sheet, set, 0)};
	p.source = path(p.files.front());
	p.count = 8;
	p.steps = steps;
	std::string missing;
	if (!custom)
	{
		UnitSprite sprite(&buffer, _mod, _battle.get(), phase % 8, false, 0, 0);
		if (walk >= 0) sprite.setWalkOverride(walk);
		if (pose == Pose::Death) sprite.setFallOverride(phase);
		try
		{
			for (int part = 0; part < size * size; ++part)
				sprite.draw(&actor, part, 16 + (part % 2 - part / 2) * 16, 8 + (part % 2 + part / 2) * 8, 0, GraphSubset(64, 64), false);
		}
		catch (const std::exception &error)
		{
			// A broken pose is precisely what an author may be looking for.
			// Keep its tick and a paintable blank instead of dropping the clip.
			missing = error.what();
			buffer.clear();
		}
	}

	// A firing preview is a short visual sequence, with the selected weapon's
	// own projectile and impact. No game action, damage or simulation runs.
	p.width = fire ? 160 : 64;
	p.height = fire ? 96 : 64;
	p.pixels.resize(p.width * p.height);
	if (fire) p.effects.resize(p.pixels.size());
	p.armor = armor->getType();
	p.shape = {armor->getLoftempsSet(), actor.getStandHeight(), actor.getKneelHeight(), actor.getFloatHeight()};
	p.kneeling = pose == Pose::Kneel;
	// Armour-only entries use a generic model. Resolve inherited dimensions
	// from an eligible soldier instead of the mannequin's arbitrary unit type.
	if (!entry.unit)
	{
		const auto &types = armor->getUnitsRaw();
		const auto &ids = _mod->getSoldiersList();
		auto *soldier = !types.empty() ? types.front() : ids.empty() ? nullptr : _mod->getSoldier(ids.front());
		if (soldier)
		{
			if (armor->getStandHeight() < 0) p.shape.stand = soldier->getStandHeight();
			if (armor->getKneelHeight() < 0) p.shape.kneel = soldier->getKneelHeight();
			if (armor->getFloatHeight() < 0) p.shape.lift = soldier->getFloatHeight();
		}
	}
	auto layer = [&](const Surface &s, int cx, int cy, bool fx = false) {
		for (int y = 0; y < s.getHeight(); ++y)
			for (int x = 0; x < s.getWidth(); ++x)
			{
				int u = cx + x - s.getWidth()/2, v = cy + y - s.getHeight()/2;
				if (u >= 0 && u < p.width && v >= 0 && v < p.height && s.getPixel(x,y))
				{
					p.pixels[v*p.width+u] = s.getPixel(x,y);
					if (fx) p.effects[v*p.width+u] = 1;
				}
			}
	};
	int dx = 0, dy = 0;
	if (fire)
	{
		const double angle = (direction - 1) * 0.7853981633974483;
		dx = int(33 * std::cos(angle));
		dy = int(14 * std::sin(angle));
	}
	int x = p.width/2 - dx, y = p.height/2 - dy;
	layer(buffer, x, y);
	p.feetX = x;
	// Match startCard's registration point, independent of walk phase.
	p.feetY = y + (size == 2 ? 16 : 8);
	if (gun)
	{
		auto effect = [&](const std::string &name, int index, int u, int v) {
			auto *parts = _mod->getSurfaceSet(name, false);
			if (!parts || index < 0) return;
			if (auto *s = parts->getFrame(index))
			{
				layer(*s, u, v, true);
				p.files.push_back(source(_mod, name, parts, index));
			}
		};
		if (auto *hands = _mod->getSurfaceSet("HANDOB.PCK", false))
			p.files.push_back(source(_mod, "HANDOB.PCK", hands, gun->getHandSprite()+direction));
		if (fire && phase >= 2 && phase < 8)
		{
			int bullet = ammo->getBulletSprite() >= 0 ? ammo->getBulletSprite() : gun->getBulletSprite();
			if (bullet >= 0)
				for (int i = 0; i < 8; ++i)
				{
					int t = 8 * phase - i;
					effect(ammo->isWaterOnly() ? "UnderwaterProjectiles" : "Projectiles", bullet + i,
						x + dx*t/30, y + dy*t/30 - 2);
				}
		}
		if (fire && phase >= 8 && phase < steps-1) effect(hit.sheet, hit.start+phase-8, x+2*dx, y+2*dy);
	}
	p.details = (custom ? "FPS  " : "UnitSprite  ") + sheet + "   " + armor->getType() + "   " + poses[int(pose)];
	if (!missing.empty()) p.details = missing;
	if (gun) p.details += "  " + gun->getType() + "  " + ammo->getType();
	return p;
}
}
