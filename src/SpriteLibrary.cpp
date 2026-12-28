// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteLibrary.h"
#include "../Battlescape/Explosion.h"
#include "../Mod/RuleDamageType.h"
#include "../Savegame/BattleItem.h"
#include <cmath>
#include <climits>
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
#include <filesystem>
#include <stdexcept>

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
}

// Single images and frame sets occupy different namespaces in OXCE.
// Resolve the final replacement without loading the rest of the catalogue.
Surface *Library::image(const std::string &sheet)
{
	auto name=sheet.substr(6);
	auto it=_mod->getExtraSprites().find(name);
	if (it!=_mod->getExtraSprites().end())
		for (auto *pack:it->second)
			if (pack->getSingleImage() && pack->getSprites()->empty())
				throw std::runtime_error("Missing image file for "+name);
	auto *s=_mod->getSurface(name,false);
	if (!s || !s->getSurface() || s->getSurface()->format->BitsPerPixel!=8 ||
		s->getWidth()<1 || s->getHeight()<1 || 1LL*s->getWidth()*s->getHeight()>32000000)
		throw std::runtime_error("No editable indexed image for "+name);
	return s;
}

std::string Library::imageSource(const std::string &name) const
{
	auto it=_mod->getExtraSprites().find(name);
	if (it!=_mod->getExtraSprites().end())
		for (auto p=it->second.rbegin();p!=it->second.rend();++p)
			if ((*p)->getSingleImage() && !(*p)->getSprites()->empty())
				return (*p)->getSprites()->begin()->second;
	// TFTD stores several inventory and tactical screens as BDY, while the
	// engine exposes them under the corresponding SPK, PCK or SCR names.
	auto bdy="UFOGRAPH/"+name.substr(0,name.find_last_of('.'))+".BDY";
	if (FileMap::fileExists("UFOGRAPH/"+name) && name.size()>=4 && name.substr(name.size()-4)==".SPK")
		return "UFOGRAPH/"+name;
	if (FileMap::fileExists(bdy)) return bdy;
	for (auto folder:{"UFOGRAPH/","GEOGRAPH/","GEODATA/"})
		if (FileMap::fileExists(folder+name)) return folder+name;
	return {}; // Engine-generated variant. Backups save its decoded pixels.
}

SurfaceSet *Library::frames(const std::string &sheet)
{
	if (!terrainSheet(sheet)) return _mod->getSurfaceSet(sheet,false);
	if (_terrainName==sheet) return _terrain.get();

	// Terrain is loaded only during battle generation in the game. Use
	// the same decoder and keep just the current tileset in memory.
	if (sheetRow(sheet)<0) throw std::runtime_error("Unknown terrain sheet");
	auto tab=sheet.substr(0,sheet.size()-4)+".TAB";
	auto stream=FileMap::getIStream(tab);
	stream->seekg(0,std::ios::end);
	auto size=stream->tellg();
	if (size<2 || size>65536 || size%2) throw std::runtime_error("Invalid terrain TAB size");
	auto tiles=std::make_unique<SurfaceSet>(32,40);
	// A lone 16-bit offset is one frame. The engine's 16/32-bit detection
	// reads four bytes, so use its single-frame path for this short table.
	tiles->loadPck(sheet,size==2 ? "" : tab);
	_terrainName=sheet;
	_terrain=std::move(tiles);
	return _terrain.get();
}

// Follow ExtraSprites' load order, including sheets split into a grid and
// individual files in a directory. A later pack can replace just one frame.
std::string Library::source(const std::string &sheet, const SurfaceSet *set, int frame, SheetLayout *layout)
{
	if (terrainSheet(sheet)) return sheet;
	std::string file = "UNITS/" + sheet;
	auto it = _mod->getExtraSprites().find(sheet);
	if (it != _mod->getExtraSprites().end())
	{
		for (auto *pack : it->second)
		{
			if (pack->getSingleImage()) continue;
			int index = frame;
			if (index >= set->getMaxSharedFrames())
			{
				index -= pack->getModOwner()->offset;
				if (index < set->getMaxSharedFrames()) continue;
			}
			for (const auto &[start, name] : *pack->getSprites())
			{
				if (name.empty() || index < start) continue;
				if (name.back() == '/')
				{
					// The mod list is fixed for the session. Sort this pack once,
					// rather than on every animation tick and exported frame.
					auto [folder, added] = _folders.try_emplace(name);
					auto &images = folder->second;
					if (added)
					{
						const auto &files = FileMap::getVFolderContents(name);
						std::copy_if(files.begin(), files.end(), std::back_inserter(images), ExtraSprites::isImageFile);
						std::sort(images.begin(), images.end(), Unicode::naturalCompare);
					}
					if (index - start < (int)images.size())
					{
						file = name + images[index - start];
						if (layout) layout->sliced=false;
					}
				}
				else
				{
					bool split = pack->getSubX()>0 && pack->getSubY()>0;
					int cols = split ? pack->getWidth()/pack->getSubX() : 1;
					int rows = split ? pack->getHeight()/pack->getSubY() : 1;
					long long count=1LL*cols*rows;
					if (index-start >= count || count>INT_MAX) continue;
					file = name;
					if (!layout) continue;
					layout->sliced=split && count>1;
					if (layout->sliced && !layout->fullSet)
					{
						layout->columns=cols;
						layout->count=int(count);
						layout->width=pack->getSubX();
						layout->height=pack->getSubY();
						layout->first=start;
						layout->shared=set->getMaxSharedFrames();
						layout->offset=pack->getModOwner()->offset;
						layout->current=index-start;
					}
				}
			}
		}
	}
	if (!FileMap::fileExists(file))
		for (const char *dir : {"UFOGRAPH/", "GEOGRAPH/", "TERRAIN/"})
			if (FileMap::fileExists(dir + sheet)) return dir + sheet;
	return file;
}

SheetLayout Library::layout(const Key &key, bool fullSet)
{
	SheetLayout grid;
	grid.source=key;
	grid.columns=8;
	if (key.view==View::Loose)
	{
		grid.title=_loose.at(0).name;
		grid.columns=_document.columns();
		grid.count=_document.count();
		grid.width=_document.cellW;
		grid.height=_document.cellH;
		grid.current=key.frame;
	}
	else if (key.view==View::Atlas)
	{
		grid.title="FPS art";
		grid.image=_atlas;
		grid.count=int(_rows.size())*8;
		grid.width=64;
		grid.height=32;
		grid.current=key.row*8+key.frame;
	}
	else if (key.view==View::Inventory)
	{
		// Different items can share a BIGOBS index. Keep private artwork
		// addressable by item, including drafts with no assigned frame yet.
		grid.title="Equipment";
		grid.set=_mod->getSurfaceSet("BIGOBS.PCK",false);
		grid.width=32;
		grid.height=48;
		grid.count=int(_inventory.size());
		grid.current=inventoryRow(key.sheet);
	}
	else
	{
		if (singleImage(key.sheet))
		{
			grid.title=key.sheet;
			grid.image=image(key.sheet);
			grid.columns=grid.count=1;
			grid.width=grid.image->getWidth();
			grid.height=grid.image->getHeight();
			return grid;
		}
		auto *set=frames(key.sheet);
		if (!set || !set->getTotalFrames()) throw std::runtime_error("No frames in "+key.sheet);
		grid.set=set;
		grid.title=key.sheet;
		grid.fullSet=fullSet;
		auto file=source(key.sheet,set,key.frame,&grid);
		if (grid.sliced && !fullSet)
			grid.title=std::filesystem::u8path(file).filename().u8string();
		else
		{
			// A later single-frame override takes precedence over an earlier sheet.
			grid.first=grid.offset=0;
			grid.current=key.frame;
			grid.count=int(set->getTotalFrames());
			grid.columns=std::min(8,grid.count);
			grid.width=set->getWidth();
			grid.height=set->getHeight();
		}
	}
	if (grid.current<0 || grid.current>=grid.count || grid.width<1 || grid.height<1)
		throw std::runtime_error("No sheet for the selected frame");
	return grid;
}

namespace
{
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
	// Searching is incremental. Normalize each label just once.
	for (auto *list : {&_units, &_rows, &_effects, &_sheets, &_guns, &_hands, &_inventory})
		for (auto &entry : *list)
			for (char &c : entry.search)
				c = searchChar(c);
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
	case View::Loose: return _loose;
	case View::Effects: return _effects;
	case View::Sheets: return _sheets;
	case View::Guns: return _guns;
	case View::Hands: return _hands;
	case View::Inventory: return _inventory;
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
	for (const auto &[id,s] : _mod->getSpriteImages()) if (s) names.insert("Image/"+id);
	for (const auto &[name, packs] : _mod->getExtraSprites())
		for (auto *pack : packs) names.insert(pack->getSingleImage() ? "Image/"+name : name);
	for (auto file : FileMap::filterFiles(FileMap::getVFolderContents("TERRAIN"),"PCK"))
	{
		for (char &c:file) c=searchChar(c);
		if (FileMap::fileExists("TERRAIN/"+file.substr(0,file.size()-4)+".TAB"))
			names.insert("Terrain/"+file);
	}
	for (const auto &name : names) _sheets.push_back({name, name, nullptr, nullptr, name});

	auto clip = [&](std::string title, const std::string &sheet, int start, int count) {
		if (start < 0 || count <= 0 || !names.count(sheet)) return;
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
	auto *handSet=_mod->getSurfaceSet("HANDOB.PCK",false);
	for (const auto &id : _mod->getItemsList())
	{
		auto *item = _mod->getItem(id, false);
		if (!item) continue;
		_inventory.push_back({id,id,nullptr,nullptr,"BIGOBS.PCK",item->getBigSprite(),1,item});
		auto type = item->getBattleType();
		int first=item->getHandSprite();
		if (handSet && first>=0 && size_t(first)+8<=handSet->getTotalFrames() &&
			item->getBattleType()!=BT_CORPSE && handSet->getFrame(first))
			_hands.push_back({id,id+" "+to_string(first),nullptr,nullptr,"HANDOB.PCK",first,8,item});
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

void Library::open(Document doc)
{
	_loose.clear();
	_document = std::move(doc);
	if (!_document.fits()) return;
	auto name = std::filesystem::u8path(_document.path).filename().u8string();
	if (name.empty()) name = "Untitled";
	_loose.push_back({name, name, nullptr, nullptr, {}});
	for (char &c : _loose.front().search) c = searchChar(c);
}

int Library::sheetRow(const std::string &name) const
{
	auto it = std::lower_bound(_sheets.begin(),_sheets.end(),name,
		[](const Entry &e,const std::string &s) { return e.sheet < s; });
	return it != _sheets.end() && it->sheet == name ? int(it-_sheets.begin()) : -1;
}

bool Library::hasSource(const Layer &part)
{
	const Key &id=part.id;
	if (id.view!=View::Sheets || id.frame<0 || sheetRow(id.sheet)<0) return false;
	auto *set=frames(id.sheet);
	if (!set || id.frame>=int(set->getTotalFrames())) return false;
	auto *cell=set->getFrame(id.frame);
	return cell && part.w==cell->getWidth() && part.h==cell->getHeight();
}

int Library::shared(const std::string &name) const
{
	auto *set = _mod->getSurfaceSet(name,false);
	return set ? set->getMaxSharedFrames() : 0;
}

int Library::localIndex(const std::string &name, int frame, std::string &owner)
{
	owner.clear();
	if (frame < shared(name)) return frame;
	auto it = _mod->getExtraSprites().find(name);
	if (it != _mod->getExtraSprites().end())
		for (auto *pack : it->second)
		{
			auto *mod = pack->getModOwner();
			if (frame >= int(mod->offset) && frame - int(mod->offset) < int(mod->size))
			{
				owner = mod->name;
				int local = frame - int(mod->offset);
				return local >= shared(name) ? local : -1;
			}
		}
	return -1;
}

int Library::deathFrames(int model) const
{
	auto it=_deathSteps.find(model);
	return it==_deathSteps.end() ? std::max(1,_units.at(model).armor->getDeathFrames()) : it->second;
}

bool Library::large(int model) const { return _units.at(model).armor->getSize()==2; }

int Library::routine(int model) const { return _units.at(model).armor->getDrawingRoutine(); }
int Library::weaponStart(int gun) const { return _guns.at(gun).gun->getHandSprite(); }

int Library::inventoryRow(const std::string &id) const
{
	for (int i=0;i<int(_inventory.size());++i) if (_inventory[i].name==id) return i;
	return -1;
}

void Library::inventoryDrafts(const std::vector<std::string> &ids)
{
	while (!_inventory.empty() && !_inventory.back().gun) _inventory.pop_back();
	for (const auto &id:ids)
	{
		std::string search=id;
		for (char &c:search) c=searchChar(c);
		_inventory.push_back({id,search,nullptr,nullptr,"BIGOBS.PCK",-1,1});
	}
}

Picture Library::inventoryPicture(const std::string &id)
{
	const auto *item=_mod->getItem(id);
	int index=item ? item->getBigSprite() : -1;
	auto *set=_mod->getSurfaceSet("BIGOBS.PCK",false);
	if (index>=0 && set && set->getFrame(index))
	{
		auto p=original(Key::raw("BIGOBS.PCK",index));
		if (!p.pixels.empty())
		{
			p.count=1;
			p.details="BIGOBS.PCK   "+to_string(index)+"   Private copy for "+id;
			return p;
		}
	}
	Picture blank;
	blank.width=32; blank.height=48; blank.count=1;
	blank.pixels.resize(32*48);
	blank.details="New BIGOBS.PCK image   "+id;
	return blank;
}

Picture Library::original(const Key &k)
{
	if (k.view==View::Inventory) return inventoryPicture(k.sheet);
	int row = k.view == View::Sheets ? sheetRow(k.sheet) : k.row;
	return read(k.view,row,k.frame,k.tick,{k.pose,k.row,k.gun,k.fps,k.left});
}

Picture Library::read(View view, int row, int frame, int phase, Selection selected)
{
	if (row < 0 || row >= (int)entries(view).size()) return {};
	if (view==View::Inventory) return inventoryPicture(_inventory[row].name);
	if (view == View::Loose)
	{
		Picture p;
		p.width = _document.cellW;
		p.height = _document.cellH;
		p.count = _document.count();
		int index = frame % p.count;
		p.pixels = _document.cell(index);
		p.source = _document.path;
		p.details = "Source " + to_string(_document.w) + "x" + to_string(_document.h) +
			"   Cell " + to_string(index%_document.columns()*p.width) + ", " + to_string(index/_document.columns()*p.height);
		return p;
	}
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
	if (view==View::Sheets && singleImage(sheet))
	{
		auto *s=image(sheet);
		auto picture=copy(*s,0,0,s->getWidth(),s->getHeight(),1);
		auto file=imageSource(sheet.substr(6));
		if (!file.empty()) picture.files.push_back(file);
		picture.source=file.empty() ? sheet : path(file);
		picture.details=sheet+"   Single image";
		return picture;
	}
	auto *set = frames(sheet);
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
		p.files = {source(sheet, set, index)};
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
	const RuleItem *gun = selected.handItem ? selected.handItem : selected.gun >= 0 ? _guns.at(selected.gun).gun : nullptr;
	auto *ammo = gun ? ammunition(gun) : nullptr;
	auto hit = ammo ? impact(ammo) : Impact{"", -1, 0};
	if (gun && gun->getBattleType() == BT_MELEE)
		hit = {"HIT.PCK", gun->getMeleeAnimation(), gun->getMeleeAnimationFrames() > 0 ? gun->getMeleeAnimationFrames() : Explosion::HIT_FRAMES};
	const bool fire = pose == Pose::Fire;
	int steps = 8;
	if (pose == Pose::Death) steps = deathFrames(view==View::Unit ? row : selected.model);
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
		held->setSlot(selected.left ? _mod->getInventoryLeftHand() : _mod->getInventoryRightHand());
		held->moveToOwner(&actor);
	}
	actor.aim(pose == Pose::Aim || (fire && phase >= 1 && phase < steps-1));
	actor.kneel(pose == Pose::Kneel);
	if (pose == Pose::Burn) actor.setFire(1);
	const int walk = pose == Pose::Walk && armor->allowsMoving() ? phase : -1;
	Surface buffer(64, 64);
	buffer.clear();
	const bool hover = actor.getOriginalMovementType() == MT_FLY;
	int cells[2] = {-1,-1};
	const bool custom = selected.fps && pose != Pose::Death &&
		FirstPerson::drawTurretFrame(_battle.get(), &actor, 0, buffer, hover ? phase : walk + 1, cells);
	auto changed = [&](const Key &key) -> const Pixels * {
		if (selected.preview)
		{
			auto it=selected.preview->find(key);
			if (it!=selected.preview->end()) return &it->second.pixels;
		}
		if (!_edits || _edits->empty()) return nullptr;
		auto it = _edits->find(key);
		return it == _edits->end() ? nullptr : &it->second.pixels;
	};
	auto file = [&](const std::string &name) {
		if (std::find(p.files.begin(),p.files.end(),name)==p.files.end()) p.files.push_back(name);
	};
	p.count = 8;
	p.steps = steps;
	std::string missing;
	if (custom)
	{
		file(rules.turretAtlas().file);
		// Redraw the two cells only when an override touches this pose.
		bool repaint = false;
		for (int i=0; i<2 && cells[i]>=0; ++i)
		{
			Key key = Key::atlas(cells[i]);
			p.layers.push_back({key,i ? "Mount" : "Body",0,16,64,32,100+i});
			if (changed(key)) repaint = true;
		}
		if (repaint)
		{
			buffer.clear();
			for (const auto &layer : p.layers)
			{
				const auto *pixels = changed(layer.id);
				for (int y=0; y<32; ++y)
				{
					auto *src = pixels ? pixels->data()+64*y : _atlas->getRaw(layer.id.frame*64,layer.id.row*32+y);
					auto *dst = buffer.getRaw(0,16+y);
					for (int x=0; x<64; ++x) if (src[x]) dst[x] = src[x];
				}
			}
		}
	}
	else
	{
		UnitSprite sprite(&buffer, _mod, _battle.get(), phase % 8, false, 0, 0);
		// Visit each part in actual draw order. A scratch surface lives until
		// the next blit. We never write to the engine's shared sprite sets.
		std::unique_ptr<Surface> scratch;
		sprite.setSourceVisitor([&](const Surface *src,int index,int role,int x,int y) -> const Surface * {
			const bool hand = role == BODYPART_ITEM_RIGHTHAND || role == BODYPART_ITEM_LEFTHAND;
			static const char *names[] = {"Head","Torso","Right arm","Left arm","Right leg","Left leg",
				"Legs","Falling","Right item","Left item","Floor","Inventory"};
			std::string label = role >= BODYPART_LARGE_TURRET ? "Turret" :
				role >= BODYPART_LARGE_PROPULSION ? "Drive " + to_string(role-BODYPART_LARGE_PROPULSION) :
				role >= BODYPART_LARGE_TORSO ? "Hull " + to_string(role-BODYPART_LARGE_TORSO) :
				role >= 0 ? names[role] : "Body";
			Key key = Key::raw(hand ? "HANDOB.PCK" : sheet,index);
			int w = src->getWidth(), h = src->getHeight();
			p.layers.push_back({key,label,x,y,w,h,role});
			file(source(key.sheet,hand ? _mod->getSurfaceSet("HANDOB.PCK",false) : set,index));
			auto *pixels = changed(key);
			if (!pixels || pixels->size()!=size_t(w)*h) return src;
			if (!scratch || scratch->getWidth()!=w || scratch->getHeight()!=h) scratch = std::make_unique<Surface>(w,h);
			for (int j=0; j<h; ++j) std::copy_n(pixels->data()+j*w,w,scratch->getRaw(0,j));
			return scratch.get();
		});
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
	for (auto &part : p.layers) { part.x += x-32; part.y += y-32; }
	if (p.files.empty()) file(source(sheet,set,0));
	p.source = path(p.files.front());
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
				auto key = Key::raw(name,index);
				int w = s->getWidth(), h = s->getHeight();
				p.layers.push_back({key,"Effect",u-w/2,v-h/2,w,h,102});
				if (auto *data = changed(key); data && data->size()==size_t(w)*h)
				{
					Surface temp(w,h);
					for (int j=0; j<h; ++j) std::copy_n(data->data()+j*w,w,temp.getRaw(0,j));
					layer(temp,u,v,true);
				}
				else layer(*s, u, v, true);
				file(source(name, parts, index));
			}
		};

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
