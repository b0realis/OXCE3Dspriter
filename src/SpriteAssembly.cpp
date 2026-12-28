// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteViewer.h"
#include "../Engine/Surface.h"
#include "../Engine/Game.h"
#include "../Mod/Mod.h"
#include "../Mod/Unit.h"
#include "../Mod/RuleItem.h"
#include <sstream>
#include <stdexcept>

namespace OpenXcom::SpriteStudio
{
using std::to_string;
using Error=std::runtime_error;

bool SpriteViewer::handView() const
{
	return _view==View::Hands || (_view==View::Loose && _library.document().kind==Document::Hand);
}

bool SpriteViewer::fourView() const
{
	return _linkedUnit || (_view==View::Loose && _library.document().kind==Document::Four)
		|| (_view==View::Unit && row()>=0 && _library.large(row()));
}

int SpriteViewer::listLines() const
{
	if (_view==View::Inventory) return std::max(2,_lines-11);
	if (!handView() && !fourView()) return _lines;
	return std::max(2,_lines-(_h>=380 && _rail>=136 ? 17 : 11));
}

namespace
{
// The source order is fixed by the engine, but its frame numbers depend
// on the drawing routine, animation tick and the mod's selection script.
const Layer &hull(const Picture &p,int part)
{
	for (auto &layer : p.layers)
		if (layer.role==BODYPART_LARGE_TORSO+part) return layer;
	throw Error("No hull cell for this pose. Try Idle or inspect Layers.");
}
}

void SpriteViewer::quadrant(int part)
{
	if (!fourView() || part<0 || part>=4) return;
	if (_view==View::Loose)
	{
		_frame=part*8+_frame%8;
		load();
		return;
	}
	auto actor=_linkedUnit ? *_linkedUnit : key();
	actor.fps=false; // FPS art is an independent atlas, never a hull tile.
	auto source=_library.original(actor);
	auto cell=hull(source,part).id;
	if (!_linkedUnit)
	{
		_returnScene=_scene;
		_returnLarge=_largeOnly;
	}
	_returnPose=actor;
	_returnPose->fps=_returnScene==Scene::FPS || _returnScene==Scene::Pixels;
	switchTo(cell);
	_linkedUnit=actor;
	_start=_end=_frame;
	_message="Hull tile "+to_string(part+1)+"   1 to 4 switch tiles    R returns to the unit";
}

// Prefer a selected soldier. A vehicle cannot hold the strip.
void SpriteViewer::handModel()
{
	const auto &units=_library.entries(View::Unit);
	if (!units.empty() && (!_selection.model || _library.large(_selection.model)))
		for (int i=0;i<int(units.size());++i)
			if (_library.routine(i)==0 || _library.routine(i)==13) { _selection.model=i; break; }
}

Picture SpriteViewer::assembly(int direction)
{
	if (fourView())
	{
		if (_linkedUnit) return _library.original(*_linkedUnit);
		if (_view==View::Unit)
		{
			if (!_selection.fps) return _original;
			auto id=key();
			id.fps=false;
			return _library.original(id);
		}
		// A new four-tile body has four rows, each with eight facings.
		// Keep every overlapping pixel in its original tile.
		Picture result;
		result.width=result.height=64;
		result.pixels.resize(64*64);
		for (int part=0;part<4;++part)
		{
			auto id=keyFor(8*part+(direction<0 ? _frame%8 : direction),0);
			auto f=edited(id,_library.original(id));
			if (f.pixels.size()!=32*40) throw Error("Invalid tile size");
			int x=16+(part%2-part/2)*16, y=8+(part%2+part/2)*8;
			for (int j=0;j<40;++j) for (int i=0;i<32;++i)
				if (auto c=f.pixels[j*32+i]) result.pixels[(j+y)*64+x+i]=c;
		}
		return result;
	}
	const auto &hands=_library.entries(View::Hands);
	if (hands.empty() || _library.entries(View::Unit).empty() || row()<0) return {};
	auto &item=hands.at(_hand);
	Selection person{_handPose,_selection.model,-1,false,_selection.left};
	person.handItem=item.gun;
	if (item.gun->isFixed() && !item.gun->getFixedShow())
	{
		auto pose=_library.read(View::Unit,person.model,_frame,0,person);
		pose.details="Hidden by rule";
		return pose;
	}
	Edits preview;
	if (_view==View::Loose)
	{
		for (int i=0;i<8;++i)
		{
			auto id=keyFor(i,0);
			preview.emplace(Key::raw(item.sheet,item.first+i),edited(id,_library.original(id)));
		}
		person.preview=&preview;
	}
	// Aimed and left-hand weapons can use a different direction. Find
	// the facing that actually uses the cell under the pencil.
	Picture result;
	for (int d=0;d<8;++d)
	{
		auto pose=_library.read(View::Unit,person.model,(_frame+d)%8,0,person);
		for (auto &part : pose.layers)
			if (part.id.sheet==item.sheet && part.id.frame==item.first+_frame) return pose;
		if (!d) result=std::move(pose);
	}
	result.details="No matching hand";
	return result;
}

void SpriteViewer::drawAssembly()
{
	if (_view==View::Inventory && row()>=0) { drawInventory(); return; }
	if ((!handView() && !fourView()) || row()<0) return;
	int x=2, y=34+10*listLines();
	int z=_h>=380 && _rail>=136 ? 2 : 1;
	int left=(_rail-64*z)/2;
	box({x,y,_rail-4,64*z},_dark);
	try
	{
		auto p=assembly();
		for (int v=0;v<64*z;++v) for (int u=0;u<64*z;++u)
		{
			int a=p.width/2-32+u/z,b=p.height/2-32+v/z;
			if (a>=0 && b>=0 && a<p.width && b<p.height && p.pixels[b*p.width+a])
				_page->setPixel(left+u,y+v,p.pixels[b*p.width+a]);
		}
		if (p.details=="No matching hand" || p.details=="Hidden by rule") text(4,y+2,_rail-8,p.details,_accent);
		y+=64*z+2;
		if (handView())
		{
			int half=(_rail-5)/2;
			button(x,y,half,Side,_selection.left?"Left":"Right");
			button(x+half+1,y,half,HandPose,poses[int(_handPose)]);
			button(x,y+13,half,NewHand,"New strip");
			button(x+half+1,y+13,half,Tiles,"Register");
		}
		else
		{
			for (int i=0;i<4;++i)
			{
				bool active=_view==View::Loose && _frame/8==i;
				if (_linkedUnit)
					for (auto &layer : p.layers)
						if (layer.role==BODYPART_LARGE_TORSO+i && layer.id==key()) active=true;
				button(x+i*((_rail-4)/4),y,(_rail-4)/4-1,Tool(Q0+i),to_string(i+1),active);
			}
			button(x,y+13,_rail-5,Join,"Export 4 tiles");
		}
	}
	catch (const std::exception &e) {text(4,y,_rail-8,e.what(),_accent,true);}
}

void SpriteViewer::saveRig()
{
	Document parts,joined;
	parts.cellW=32; parts.cellH=40; parts.w=256; parts.h=160;
	joined.cellW=joined.cellH=joined.h=64; joined.w=512;
	for (auto *doc : {&parts,&joined})
	{
		doc->colors=_colors;
		doc->pixels.resize(doc->w*doc->h);
	}
	if (_view==View::Loose) parts=currentSheet(true);
	std::ostringstream layout;
	layout<<"facing,tile,sheet,frame,x,y\n";
	for (int d=0;d<8;++d)
	{
		if (_view==View::Loose)
		{
			joined.put(d,assembly(d).pixels);
			continue;
		}
		auto id=_linkedUnit ? *_linkedUnit : key();
		id.fps=false; id.frame=d;
		auto p=_library.original(id);
		if (p.width!=64 || p.height!=64) throw Error("Choose a body pose without firing effects");
		joined.put(d,p.pixels);
		for (int i=0;i<4;++i)
		{
			const auto &part=hull(p,i);
			if (part.w!=32 || part.h!=40) throw Error("Nonstandard cell size. Export the source sheet.");
			parts.put(i*8+d,edited(part.id,_library.original(part.id)).pixels);
			layout<<d<<','<<i<<','<<part.id.sheet<<','<<part.id.frame<<','<<part.x<<','<<part.y<<'\n';
		}
	}
	auto dir=freshFolder("FourTiles");
	writeNew(dir/"tiles.png",encodeImage(parts));
	writeNew(dir/"preview.png",encodeImage(joined));
	if (_view!=View::Loose) writeText(dir/"frames.csv",layout.str());
	_message="SpriteExports/"+dir.filename().u8string()+"   tiles.png and preview.png";
}

// A 2x2 sheet is a transport layout, not necessarily the game's frame
// order. Resolve each destination through the model's real drawing routine.
void SpriteViewer::applyRig()
{
	const int model=_selection.model;
	if (_view!=View::Loose || !fourView() || !_library.large(model))
		throw Error("Choose a 2x2 unit, then return to File > Document");
	Key actor;
	actor.view=View::Unit;
	actor.row=model;
	_plan.clear();
	for (int d=0;d<8;++d)
	{
		actor.frame=d;
		auto pose=_library.original(actor);
		for (int i=0;i<4;++i)
		{
			auto id=keyFor(8*i+d,0);
			if (_sparse && !_edits.count(id)) continue;
			auto &part=hull(pose,i);
			if (part.w!=32 || part.h!=40) throw Error("Incompatible hull dimensions");
			auto cell=edited(id,_library.original(id));
			auto [it,inserted]=_plan.emplace(part.id,cell);
			if (!inserted && !(it->second==cell))
				throw Error("Different tiles share a source frame. Apply fewer cells.");
		}
	}
	for (auto it=_plan.begin();it!=_plan.end();)
		if (edited(it->first,_library.original(it->first))==it->second) it=_plan.erase(it);
		else ++it;
	applyPlan();
	actor.frame=_frame%8;
	switchTo(actor);
	_message="Idle hull applied   Choose a changed tile to undo the group";
}

void SpriteViewer::exportHand()
{
	if (!handView() || _item.empty()) throw Error("Enter an item ID");
	if (!_game->getMod()->getItem(_item) && !_items.changes.count(_item)) throw Error("Create the item in Items first");
	auto doc=currentSheet(true);
	if (doc.count()!=8 || (_view==View::Hands && (last()!=7 || _start)))
		throw Error("Register all eight directions together");
	doc.alpha.clear();
	writeItems(&doc);
}
}
