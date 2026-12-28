// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "SpriteStage.h"
#include <array>
#include <map>
#include <memory>

namespace OpenXcom
{
class MapData;
class MapDataSet;
class Game;
class FirstPersonView;

namespace SpriteStudio
{
// Property numbers are persisted in sessions. Only changed values are
// exported, except for LOFTS which OXCE reads from layer zero upwards.
enum TileField { WalkTU, FlyTU, SlideTU, Armour, HEBlock, Fuel, Flammable,
	Explosion, Level, Destroyed, NoFloor, StopSight, LoftStart, TileFields=LoftStart+12 };
using TileValues=std::array<int,TileFields>;
using TileId=std::pair<std::string,int>;
using TileDelta=std::map<int,int>;
using TileChanges=std::map<TileId,TileDelta>;

struct TileFrame
{
	MapData *part=nullptr;
	int frame=-1, record=-1;
	bool sliding=false;
};

class TerrainEditor
{
	std::unique_ptr<MapDataSet> _data;
	std::unique_ptr<FirstPersonView> _camera;
	std::vector<TileValues> _original;
	History<TileId,TileDelta> _history;
	const std::vector<Uint16> *_lofts=nullptr;
	void apply(int index);
public:
	TerrainEditor();
	~TerrainEditor();
	TerrainEditor &operator=(TerrainEditor &&) noexcept;
	std::vector<std::string> sheets;
	std::string sheet, query;
	TileChanges changes;
	std::vector<int> matches;
	int record=0, first=0, tick=0, angle=1, layer=0, mode=0;
	int left=-1, right=-1; // -1 follows the active record
	Scene scene=Scene::Classic;
	bool compare=false, adjoining=false, alongY=false, collision=false, playing=false;
	Uint32 next=0;
	void load(Game *game,const std::string &name,const Edits &art);
	void reset();
	void filter();
	void advance();
	void select(int index);
	int size() const { return int(_original.size()); }
	int loftCount() const { return _lofts ? int(_lofts->size()/16) : 0; }
	MapData *part(int index) const;
	Surface *image(int frame) const;
	TileFrame resolve(int index,bool broken=false) const;
	bool solid(int index,int x,int y,int z) const;
	TileValues values(int index) const;
	void adjust(int field,int amount);
	void undo(bool redo);
	std::string rules() const;
	void preview(Game *game,Surface &page,Rect area,bool broken,const Colors &colors,Uint8 floor,Uint8 seam,Uint8 accent);
};
}
}
