// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "SpriteCollision.h"
#include "SpriteImage.h"
#include <tuple>
#include <map>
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
class SurfaceSet;
class Unit;
class RuleItem;

State *makeSpriteViewer();

namespace SpriteStudio
{
enum class View { Atlas, Unit, Frames, Effects, Sheets, Guns, Loose, Hands, Inventory };
enum class Pose { Idle, Walk, Turn, Kneel, Aim, Fire, Death, Burn, Count };
inline constexpr const char *poses[] = {"Idle", "Walk", "Turn", "Kneel", "Aim", "Fire", "Death", "Burn"};
inline bool actorView(View v) { return v == View::Unit || v == View::Guns; }

// The same raw frame can be reached from several tabs. Keep its absolute
// index here. Only a composed preview needs pose, weapon and hand.
struct Key
{
	View view = View::Atlas;
	int row = 0, frame = 0, tick = 0;
	Pose pose = Pose::Idle;
	int gun = -1;
	bool fps = false;
	std::string sheet;
	bool left = false;

	auto fields() const { return std::tie(view,row,frame,tick,pose,gun,fps,sheet,left); }
	bool operator<(const Key &other) const { return fields() < other.fields(); }
	bool operator==(const Key &other) const { return fields() == other.fields(); }
	// Key equipment art by item ID, even when two items share a BIGOBS frame.
	static Key inventory(const std::string &id) { return {View::Inventory,0,0,0,Pose::Idle,-1,false,id}; }
	static Key raw(const std::string &name, int index) { return {View::Sheets,0,index,0,Pose::Idle,-1,false,name}; }
	static Key atlas(int cell) { return {View::Atlas,cell/8,cell%8,0,Pose::Idle,-1,false,{}}; }
};

using Edits = std::map<Key,Frame>;
struct Layer
{
	Key id;
	std::string name;
	int x, y, w, h;
	int role;
};

struct Picture : Frame
{
	int width = 0, height = 0, count = 0;
	std::string source, details;
	int steps = 1;
	std::vector<std::string> files; // original virtual paths, including ZIP members
	int feetX = -1, feetY = -1;
	std::string armor;
	Shape shape;
	bool kneeling = false;
	std::vector<Layer> layers;
};

int matchingLayer(const Picture &from,const Layer &part,const Picture &to,int role);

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
	bool fps = true, left = false;
	const RuleItem *handItem=nullptr; // temporary mannequin for a loose strip
	const Edits *preview=nullptr;
};

// Keep otherwise colliding surface, set and terrain names distinct in
// selections, history and sessions. Only catalogued terrain files can open.
inline bool singleImage(const std::string &key) { return key.compare(0,6,"Image/")==0; }
inline bool terrainSheet(const std::string &key) { return key.compare(0,8,"Terrain/")==0; }

// PCK/DAT sets have frame numbers but no original column count. A mod
// image can instead supply its own subdivision and a private index offset.
struct SheetLayout
{
	Key source;
	std::string title;
	const SurfaceSet *set=nullptr;
	const Surface *image=nullptr;
	int width=0, height=0, columns=0, count=0, current=0;
	int first=0, shared=0, offset=0;
	bool sliced=false, fullSet=false;

	int frame(int cell) const
	{
		int local=first+cell;
		return local<shared ? local : local+offset;
	}
	int rows() const { return (count-1)/columns+1; }
};

class Library
{
	Mod *_mod;
	std::unique_ptr<SavedBattleGame> _battle;
	std::vector<Entry> _rows, _units, _effects, _sheets, _guns, _loose, _hands, _inventory;
	Document _document;
	std::map<int,int> _deathSteps;
	const Edits *_edits = nullptr;
	std::map<std::string, std::vector<std::string>> _folders;
	const Surface *_atlas;
	std::unique_ptr<SurfaceSet> _terrain;
	std::string _terrainName;
	SurfaceSet *frames(const std::string &sheet);
	Surface *image(const std::string &sheet);
	std::string imageSource(const std::string &name) const;
	std::string source(const std::string &sheet, const SurfaceSet *set, int frame, SheetLayout *layout=nullptr);
	void effects();
public:
	Library(Mod *mod, Language *lang);
	~Library();
	const std::vector<Entry> &entries(View view) const;
	Picture read(View view, int row, int frame, int phase, Selection selection = {});
	Picture atlas() const;
	SheetLayout layout(const Key &key, bool fullSet=false);
	void observe(const Edits &edits) { _edits = &edits; }
	const Document &document() const { return _document; }
	void open(Document doc);
	int inventoryRow(const std::string &id) const;
	void inventoryDrafts(const std::vector<std::string> &ids);
	Picture inventoryPicture(const std::string &id);
	int sheetRow(const std::string &name) const;
	bool hasSource(const Layer &part);
	Picture original(const Key &id);
	// Shared frames can be redirected by a separate mod. Private frames
	// are local to the owning mod and need a fragment for that mod.
	int shared(const std::string &name) const;
	int localIndex(const std::string &name, int frame, std::string &owner);
	bool large(int model) const;
	int routine(int model) const;
	int deathFrames(int model) const;
	void deathFrames(int model,int count) { _deathSteps[model]=std::clamp(count,1,64); }
	const auto &deathOverrides() const { return _deathSteps; }
	void setDeathOverrides(std::map<int,int> steps) { _deathSteps=std::move(steps); }
	int weaponStart(int gun) const;
};
}
}
