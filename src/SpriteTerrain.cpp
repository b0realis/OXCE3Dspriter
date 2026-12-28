// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteTerrain.h"
#include "FirstPersonView.h"
#include "../Engine/FileMap.h"
#include "../Engine/Game.h"
#include "../Engine/SurfaceSet.h"
#include "../Mod/Mod.h"
#include "../Mod/MapDataSet.h"
#include "../Mod/MapData.h"
#include "../Mod/RuleDamageType.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>

namespace OpenXcom::SpriteStudio
{
using std::string;
using Error=std::runtime_error;
TerrainEditor::TerrainEditor()=default;
TerrainEditor::~TerrainEditor()=default;
TerrainEditor &TerrainEditor::operator=(TerrainEditor &&) noexcept=default;

MapData *TerrainEditor::part(int i) const
{
	return _data && i>=0 && i<int(_data->getSize()) ? _data->getObject(i) : nullptr;
}

Surface *TerrainEditor::image(int frame) const
{
	return _data && frame>=0 ? _data->getSurfaceset()->getFrame(frame) : nullptr;
}

TileValues TerrainEditor::values(int index) const
{
	auto *p=part(index);
	if (!p) throw Error("No such MCD record");
	TileValues v={p->getTUCost(MT_WALK),p->getTUCost(MT_FLY),p->getTUCost(MT_SLIDE),
		p->getArmor(),p->getBlock(DT_HE),p->getFuel(),p->getFlammable(),p->getExplosive(),
		p->getTerrainLevel(),p->getDieMCD(),p->isNoFloor(),p->getBlock(DT_NONE)!=0};
	for (int z=0;z<12;++z) v[LoftStart+z]=p->getLoftID(z);
	return v;
}

void TerrainEditor::reset()
{
	_camera.reset();
	_data.reset();
	_original.clear();
	matches.clear();
	sheet.clear();
	playing=false;
}

void TerrainEditor::load(Game *game,const string &name,const Edits &art)
{
	if (std::find(sheets.begin(),sheets.end(),name)==sheets.end()) throw Error("Unknown terrain set");
	const bool same=sheet==name;
	reset();
	const auto stem=name.substr(8,name.size()-12);
	auto check=[&](const char *ext,int bytes,int limit) {
		auto in=FileMap::getIStream("TERRAIN/"+stem+ext);
		in->seekg(0,std::ios::end);
		auto n=in->tellg();
		if (n<=0 || n%bytes || n>bytes*limit) throw Error("Invalid terrain file "+stem+ext);
	};
	check(".MCD",62,4096);
	check(".TAB",2,32768);
	auto *mod=game->getMod();
	// This private set includes the active master's patches. Previewing a
	// painted frame must never alter the source kept by the pixel editor.
	auto data=std::make_unique<MapDataSet>(stem);
	data->loadData(mod->getMCDPatch(stem),false);
	for (const auto &[id,edit]:art)
		if (id.view==View::Sheets && id.sheet==name && edit.pixels.size()==32*40)
			if (auto *sprite=data->getSurfaceset()->getFrame(id.frame))
				for (int y=0;y<40;++y) std::copy_n(&edit.pixels[y*32],32,sprite->getRaw(0,y));
	_data=std::move(data);
	sheet=name;
	_lofts=mod->getVoxelData();
	if (!same)
	{
		record=first=tick=0;
		left=right=-1;
		alongY=false;
		mode=0;
	}
	try
	{
		for (int i=0;i<int(_data->getSize());++i)
		{
			_original.push_back(values(i));
			if (changes.count({sheet,i})) apply(i);
		}
		if (auto it=changes.lower_bound({sheet,size()});it!=changes.end() && it->first.first==sheet)
			throw Error("Session refers to a missing MCD record");
		filter();
	}
	catch (...) { reset(); throw; }
}

void TerrainEditor::select(int index)
{
	if (!part(index)) return;
	record=index;
	alongY=part(index)->getObjectType()==O_WESTWALL;
	tick=0;
	playing=false;
}

void TerrainEditor::filter()
{
	matches.clear();
	for (int i=0;i<size();++i)
	{
		auto *p=part(i);
		bool animate=false;
		for (int t=1;t<8;++t) if (p->getSprite(t)!=p->getSprite(0)) animate=true;
		if (mode==1 && !p->isDoor() && !p->isUFODoor()) continue;
		if (mode==2 && !animate && !p->isDoor()) continue;
		if (mode==3 && !p->getDieMCD()) continue;
		matches.push_back(i);
	}
	if (!matches.empty() && std::find(matches.begin(),matches.end(),record)==matches.end()) select(matches.front());
}

TileFrame TerrainEditor::resolve(int index,bool broken) const
{
	auto *p=part(index);
	if (!p) return {};
	if (broken)
	{
		index=p->getDieMCD();
		if (!index || !(p=part(index))) return {};
	}
	// A swinging door swaps the whole record, often changing wall axis.
	// A UFO door slides through its own frames. Craft ramps skip 3..6.
	int phase=tick;
	if (p->isDoor() && !p->isUFODoor() && tick>=4)
	{
		index=p->getAltMCD();
		if (!(p=part(index))) return {};
	}
	return {p,p->getSprite(phase),index,p->isUFODoor() && phase!=0};
}

void TerrainEditor::advance()
{
	tick=(tick+1)%8;
	auto *p=part(record);
	// Match Tile::animate during playback. Single-stepping can still
	// inspect and paint all eight slots of a ramp, including unused ones.
	if (p && p->isUFODoor() && p->getSpecialType()==START_POINT && tick==3) tick=7;
}

bool TerrainEditor::solid(int index,int x,int y,int z) const
{
	auto *p=part(index);
	if (!p || unsigned(x)>=16 || unsigned(y)>=16 || unsigned(z)>=24) return false;
	// TileEngine stores the west edge in the high bit, with two voxels per layer.
	int id=p->getLoftID(z/2);
	return id>=0 && id<loftCount() && ((*_lofts)[id*16+y] & (1u<<(15-x)));
}

void TerrainEditor::apply(int index)
{
	_camera.reset();
	auto *p=part(index);
	auto v=_original.at(index);
	if (auto it=changes.find({sheet,index});it!=changes.end())
		for (auto [field,value]:it->second)
		{
			if ((field>=LoftStart && value>=loftCount()) || (field==Destroyed && value>=int(_data->getSize())))
				throw Error("MCD session reference unavailable in this profile");
			v.at(field)=value;
		}
	p->setTUCosts(v[WalkTU],v[FlyTU],v[SlideTU]);
	p->setArmor(v[Armour]);
	p->setHEBlock(v[HEBlock]);
	p->setFuel(v[Fuel]);
	p->setFlammable(v[Flammable]);
	p->setExplosive(v[Explosion]);
	p->setTerrainLevel(v[Level]);
	p->setDieMCD(v[Destroyed]);
	p->setNoFloor(v[NoFloor]);
	p->setStopLOS(v[StopSight]);
	for (int i=0;i<12;++i) p->setLoftID(v[LoftStart+i],i);
}

void TerrainEditor::adjust(int field,int amount)
{
	auto v=values(record);
	int lo=field==Level ? -24 : field==Armour ? 1 : 0;
	int hi=field>=LoftStart ? loftCount()-1 : field==Destroyed ? size()-1 :
		field==NoFloor || field==StopSight ? 1 : field==Level ? 0 : 255;
	if (hi<lo) return;
	auto next=int(std::clamp<long long>(static_cast<long long>(v.at(field))+amount,lo,hi));
	if (next==v[field]) return;
	TileId id{sheet,record};
	auto &patch=changes[id];
	_history.record(id,patch);
	if (next==_original[record][field]) patch.erase(field);
	else patch[field]=next;
	if (patch.empty()) changes.erase(id);
	apply(record);
}

void TerrainEditor::undo(bool redo)
{
	TileId id{sheet,record};
	auto &patch=changes[id];
	bool ok=_history.restore(id,patch,redo);
	if (patch.empty()) changes.erase(id);
	if (ok) apply(record);
}

string TerrainEditor::rules() const
{
	static const char *names[]={"TUWalk","TUFly","TUSlide","armor","HEBlock","fuel",
		"flammability","explosive","terrainHeight","deathTile","noFloor","stopLOS"};
	static_assert(sizeof(names)/sizeof(*names)==LoftStart);
	const auto stem=sheet.substr(8,sheet.size()-12);
	if (stem.find_first_of("'\r\n")!=string::npos) throw Error("Unsafe terrain name");
	std::ostringstream out;
	bool started=false;
	for (const auto &[id,patch]:changes)
	{
		if (id.first!=sheet || patch.empty()) continue;
		if (!started) out<<"MCDPatches:\n  - type: '"<<stem<<"'\n    data:\n";
		started=true;
		out<<"      - MCDIndex: "<<id.second<<"\n";
		for (auto [field,value]:patch)
		{
			if (field>=LoftStart)
			{
				auto v=values(id.second);
				out<<"        LOFTS: [";
				for (int i=0;i<12;++i) out<<(i?", ":"")<<v[LoftStart+i];
				out<<"]\n";
				break;
			}
			out<<"        "<<names[field]<<": ";
			if (field==NoFloor || field==StopSight) out<<(value?"true":"false");
			else out<<value;
			out<<"\n";
		}
	}
	return out.str();
}


// Stage up to three real tile records side by side. Classic uses 32x40
// sprites. Both 3D cameras sample the same engine-built voxel volumes.
void TerrainEditor::preview(Game *game,Surface &page,Rect area,bool broken,const Colors &colors,
	Uint8 floor,Uint8 seam,Uint8 accent)
{
	const int span=adjoining ? 1 : 0;
	std::array<TileFrame,3> tiles{};
	for (int k=-span;k<=span;++k)
	{
		int pin=k<0 ? left : k>0 ? right : -1;
		tiles[1+k]=resolve(pin<0 ? record : pin,broken && !k);
	}
	const int cx=area.x+area.w/2,cy=area.y+area.h/2;
	if (scene==Scene::Classic && !collision)
	{
		int scale=std::max(1,std::min(area.w/(32+span*32),area.h/(40+span*16)));
		for (int k=-span;k<=span;++k)
		{
			auto tile=tiles[k+1];
			auto *art=image(tile.frame);
			if (!art) continue;
			int ox=cx+((alongY ? -k : k)*16-16)*scale;
			int oy=cy+(k*8-20-tile.part->getYOffset())*scale;
			for (int y=0;y<40;++y)
				for (int x=0;x<32;++x)
				{
					auto ink=*art->getRaw(x,y);
					if (!ink) continue;
					int x0=ox+x*scale,y0=oy+y*scale;
					for (int j=y0;j<y0+scale;++j)
						if (j>=area.y && j<area.y+area.h && x0>=area.x && x0+scale<=area.x+area.w)
							std::fill_n(page.getRaw(x0,j),scale,ink);
				}
		}
		return;
	}

	using Model=FirstPersonView::VoxelModel;
	std::array<const Model*,3> models{};
	if (!collision)
	{
		if (!_camera)
		{
			_camera=std::make_unique<FirstPersonView>(game,1,1,0,0);
			_camera->setPalette(colors.data());
		}
		for (int i=0;i<3;++i)
			if (auto *p=tiles[i].part; p && image(tiles[i].frame))
			{
				bool wall=p->getObjectType()==O_WESTWALL || p->getObjectType()==O_NORTHWALL;
				models[i]=_camera->previewTile(p,tiles[i].frame,tiles[i].sliding && wall);
			}
	}
	const int w=adjoining && !alongY ? 48 : 16, h=adjoining && alongY ? 48 : 16;
	auto voxel=[&](int x,int y,int z)->Uint8 {
		const int i=adjoining ? (alongY ? y : x)/16 : 1;
		x%=16; y%=16;
		if (collision)
		{
			if (tiles[i].sliding || !solid(tiles[i].record,x,y,z)) return 0;
			return z/2==layer ? accent : Uint8(16+(23-z)/3);
		}
		auto *m=models[i];
		if (!m) return 0;
		auto c=m->color[z][y][x];
		return !c && m->ghost ? m->ghost->color[z][y][x] : c;
	};

	// Cast from an orthographic orbit or a perspective eye. Step directly
	// to voxel boundaries, so even one-voxel doors are visible at an angle.
	using Vec=std::array<double,3>;
	const bool fps=scene==Scene::FPS;
	const double yaw=angle*0.7853981633974483, elevation=fps ? 0.22 : 0.5235987755982988;
	const double s=std::sin(yaw),c=std::cos(yaw),sn=std::sin(elevation),cs=std::cos(elevation);
	const Vec forward={-s*cs,-c*cs,-sn}, side={c,-s,0}, down={s*sn,c*sn,-cs};
	const Vec center={w*.5,h*.5,10};
	const int dims[]={w,h,24};
	const double distance=fps ? (adjoining ? 55 : 36) : 64;
	// Fit the projected corners, including the near edge in perspective.
	double scale=1e6;
	for (int x:{-w/2,w/2}) for (int y:{-h/2,h/2}) for (int z:{-10,14})
	{
		double depth=fps ? 1+(x*forward[0]+y*forward[1]+z*forward[2])/distance : 1;
		scale=std::min(scale,(area.w-4)*depth/(2*std::abs(x*c-y*s)+1));
		scale=std::min(scale,(area.h-4)*depth/(2*std::abs((x*s+y*c)*sn-z*cs)+1));
	}
	for (int py=area.y;py<area.y+area.h;++py)
	{
		auto *dst=page.getRaw(0,py);
		for (int px=area.x;px<area.x+area.w;++px)
		{
			Vec origin,dir,next,step;
			int pos[3],sign[3];
			double entry=0,exitTime=200;
			for (int a=0;a<3;++a)
			{
				const double offset=((px-cx+.5)*side[a]+(py-cy+.5)*down[a])/scale;
				origin[a]=center[a]-distance*forward[a]+(fps ? 0 : offset);
				dir[a]=forward[a]+(fps ? offset/distance : 0);
				if (std::abs(dir[a])<1e-10) dir[a]=1e-10;
				double t0=-origin[a]/dir[a],t1=(dims[a]-origin[a])/dir[a];
				entry=std::max(entry,std::min(t0,t1));
				exitTime=std::min(exitTime,std::max(t0,t1));
			}
			if (dir[2]<0)
			{
				double t=-origin[2]/dir[2];
				double x=origin[0]+t*dir[0],y=origin[1]+t*dir[1];
				if (x>=-16 && y>=-16 && x<w+16 && y<h+16)
					dst[px]=(std::fmod(x+16,16)<.3 || std::fmod(y+16,16)<.3) ? seam : floor;
			}
			if (entry+1e-6>=exitTime) continue;
			for (int a=0;a<3;++a)
			{
				pos[a]=std::clamp(int(origin[a]+(entry+1e-6)*dir[a]),0,dims[a]-1);
				sign[a]=dir[a]>0 ? 1 : -1;
				step[a]=std::abs(1/dir[a]);
				next[a]=(pos[a]+(dir[a]>0)-origin[a])/dir[a];
			}
			for (;;)
			{
				if (auto ink=voxel(pos[0],pos[1],pos[2])) { dst[px]=ink; break; }
				// Cross all tied boundaries together, including exact tile corners.
				double t=std::min({next[0],next[1],next[2]});
				if (t+1e-8>=exitTime) break;
				bool outside=false;
				for (int a=0;a<3;++a)
					if (next[a]<=t+1e-8)
					{
						pos[a]+=sign[a];
						next[a]+=step[a];
						if (pos[a]<0 || pos[a]>=dims[a]) outside=true;
					}
				if (outside) break;
			}
		}
	}
}
}
