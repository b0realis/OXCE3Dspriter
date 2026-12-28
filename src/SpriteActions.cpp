// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteViewer.h"
#include "../Mod/Unit.h"
#include <stdexcept>

namespace OpenXcom::SpriteStudio
{
using Error = std::runtime_error;
using std::to_string;

Frame SpriteViewer::edited(const Key &id,const Frame &base) const
{
	auto it=_edits.find(id);
	return it==_edits.end() ? base : it->second;
}

void SpriteViewer::snapshot(const Key &id,Edits &before) const
{
	before.emplace(id,edited(id,{}));
}

void SpriteViewer::selectTool(Pick mode)
{
	pause();
	_pick=mode;
	_tool=Choose;
	_area={};
	_layerOnly=false;
	show(Panel::Closed);
	_message="Select pixels   Drag inside to move   Edit for tools   Esc to paint";
}

void SpriteViewer::region(Op op,int dx,int dy,bool external)
{
	if (_pic.pixels.empty()) return;
	pause();
	const int w=_pic.width, h=_pic.height;
	Marquee area=_area;
	if (!area) area.rectangle(w,0,w*h-1);
	Frame next=_pic;
	if (op==Op::Paste)
	{
		if (!_pasting)
		{
			if (external)
			{
				auto image=pasteImage(_colors);
				if (!image.w) throw Error("No PNG on system clipboard");
				_clipboard=std::move(image);
				_clipEffects.clear();
			}
			if (!_clipboard.w) throw Error("Copy an area first");
			_pasteAt=_area ? _area.y*w+_area.x : pixel(_mouseX,_mouseY);
			if (_pasteAt<0 || (_clipboard.w==w && _clipboard.h==h)) _pasteAt=0;
			_matchPaste=false;
			if (external || !std::equal(_colors.begin(),_colors.end(),_clipboard.colors.begin(),
				[](auto a,auto b){return a.r==b.r && a.g==b.g && a.b==b.b;}))
			{
				show(Panel::Palette);
				_pasting=true;
				return;
			}
		}
		Mapping map{};
		if (_matchPaste) map=matchPalette(_clipboard.colors,_colors);
		area={};
		area.x=_pasteAt%w; area.y=_pasteAt/w;
		area.w=_clipboard.w; area.h=_clipboard.h;
		if (area.x+area.w>w || area.y+area.h>h) throw Error("Paste exceeds the frame. Choose a different origin.");
		for (int j=0; j<area.h; ++j) for (int i=0; i<area.w; ++i)
		{
			int src=j*area.w+i, dst=(area.y+j)*w+area.x+i;
			Uint8 value=_clipboard.pixels[src];
			if (!value) continue;
			next.pixels[dst]=_matchPaste ? map[value] : value;
			if (!next.effects.empty()) next.effects[dst]=_clipEffects.empty() ? 0 : _clipEffects[src];
		}
		_area=std::move(area);
		_tool=Choose;
	}
	else
	{
		if (op==Op::Cut || op==Op::Copy)
		{
			auto part=area.extract(_pic,w);
			_clipboard={area.w,area.h,std::move(part.pixels),_colors};
			_clipEffects=std::move(part.effects);
			if (op==Op::Copy)
			{
				show(Panel::Closed);
				_message=!external ? "Copied indexed pixels" : copyImage(_clipboard) ?
					"Copied PNG to clipboard" : "Internal copy only. System clipboard unavailable.";
				return;
			}
		}
		const bool transform=op==Op::Mirror || op==Op::Flip || op==Op::Move;
		if (area.x+dx<0 || area.y+dy<0 || area.x+area.w+dx>w || area.y+area.h+dy>h)
			throw Error("Move would clip the selection");
		// Read from the original plane. Overlapping moves never feed pixels
		// back into themselves, and irregular selections leave holes alone.
		Marquee moved=area;
		moved.x+=dx; moved.y+=dy;
		if (!moved.mask.empty()) std::fill(moved.mask.begin(),moved.mask.end(),0);
		for (int y=area.y; y<area.y+area.h; ++y) for (int x=area.x; x<area.x+area.w; ++x)
		{
			int i=y*w+x;
			if (!area.has(i,w)) continue;
			next.pixels[i]=op==Op::Fill ? _ink : 0;
			if (!next.effects.empty()) next.effects[i]=0;
		}
		if (transform)
		{
			for (int y=area.y; y<area.y+area.h; ++y) for (int x=area.x; x<area.x+area.w; ++x)
			{
				int i=y*w+x;
				if (!area.has(i,w)) continue;
				int u=op==Op::Mirror ? 2*area.x+area.w-1-x : x+dx;
				int v=op==Op::Flip ? 2*area.y+area.h-1-y : y+dy;
				int dst=v*w+u;
				if (!moved.mask.empty()) moved.mask[dst]=1;
				if (!_pic.pixels[i] && op==Op::Move) continue;
				next.pixels[dst]=_pic.pixels[i];
				if (!next.effects.empty()) next.effects[dst]=_pic.effects[i];
			}
			if (_area) _area=std::move(moved);
		}
	}
	show(Panel::Closed);
	if (next==_pic || !remember()) return;
	static_cast<Frame &>(_pic)=std::move(next);
	storeEdit();
}

void SpriteViewer::selectLayer(int index)
{
	_layer=index;
	const auto &part=_pic.layers.at(index);
	_solo=_library.original(part.id);
	static_cast<Frame &>(_solo)=edited(part.id,_solo);
}

void SpriteViewer::inspect(int at)
{
	pause();
	// Resolve overlap in reverse draw order. A script can recolour pixels,
	// so inspect the alpha mask rather than inferring a part from its hue.
	for (int i=int(_pic.layers.size())-1; i>=0; --i)
	{
		auto &part=_pic.layers[i];
		int x=at%_pic.width-part.x, y=at/_pic.width-part.y;
		if (x<0 || y<0 || x>=part.w || y>=part.h) continue;
		selectLayer(i);
		if (x<_solo.width && y<_solo.height && _solo.pixels[y*_solo.width+x])
		{
			_layerOnly=true;
			_area={};
			_message=part.name+"   "+_solo.details;
			return;
		}
	}
	_message="Preview only. No raw pixel at this point.";
}

void SpriteViewer::previewUses()
{
	auto id=_pic.layers.at(_layer).id;
	auto k=key();
	int count=0,posesUsed=0;
	for (int pose=0; pose<int(Pose::Count); ++pose)
	{
		int before=count;
		k.pose=Pose(pose);
		for (k.frame=0; k.frame<8; ++k.frame)
		{
			int steps=1;
			for (k.tick=0; k.tick<steps; ++k.tick)
			{
				auto p=_library.original(k);
				steps=p.steps;
				if (std::any_of(p.layers.begin(),p.layers.end(),[&](const auto &part){return part.id==id;})) ++count;
			}
		}
		if (count>before) ++posesUsed;
	}
	_message="This loadout   "+to_string(posesUsed)+" poses   "+to_string(count)+" frames across eight directions";
}

void SpriteViewer::editLayer()
{
	auto id=_pic.layers.at(_layer).id;
	_returnPose=key();
	_returnScene=_scene;
	_returnLarge=_largeOnly;
	switchTo(id);
	_message="Editing source   R returns to the assembled pose";
}

void SpriteViewer::returnToPose()
{
	if (!_returnPose) return;
	switchTo(*_returnPose);
	if (_returnLarge && _view==View::Unit && _library.large(row()))
	{
		int index=0;
		for (int i=0;i<row();++i) if (_library.large(i)) ++index;
		_largeOnly=true;
		filter(index,_frame,_phase);
	}
	_scene=_returnScene;
	if (_scene==Scene::Iso3D) _frame=(_frame+8-_angle)%8;
	load();
}

void SpriteViewer::applyPlan()
{
	if (_plan.empty()) throw Error("No changed cells");
	Edits before;
	// Validate and back up every source before publishing any overrides.
	std::set<Key> resets;
	for (const auto &[id,f] : _plan)
	{
		auto p=_library.original(id);
		if (p.pixels.empty() || p.pixels.size()!=f.pixels.size() || p.effects.size()!=f.effects.size())
			throw Error("Target geometry changed");
		if (id.view==View::Loose ? !protect() : !_backups.protect(p,gameColors(),_message))
			throw Error(_message);
		snapshot(id,before);
		if (f==p) resets.insert(id);
	}
	_pixelHistory.record(std::move(before));
	for (auto &[id,f] : _plan)
		if (resets.count(id)) _edits.erase(id);
		else _edits[id]=std::move(f);
	_plan.clear();
	_stripRow=-1;
	load();
}

void SpriteViewer::planBatch()
{
	_plan.clear();
	_previews.clear();
	_previewFrames.clear();
	_affected=_clipped=0;
	if (!_pic.count) throw Error("Select a sprite first");
	bool actor=actorView(_view);
	bool copy=_batch==Batch::Clone || _batch==Batch::Mirror;
	bool layers=actor && !_flat;
	bool swap=_batch==Batch::Swap;
	if (swap && !layers) throw Error("Select a composed unit with arms");
	if (_batch==Batch::Remap && _view!=View::Loose) throw Error("Choose an imported sheet");
	Mapping map{};
	if (_batch==Batch::Remap) map=matchPalette(_library.document().colors,gameColors());
	int first=raw() ? _start : 0, end=raw() ? last() : 7;
	if (actor && !_allDirections) first=end=facing();
	if (copy) first=end=_target;
	bool still=actor && (key().pose==Pose::Idle || key().pose==Pose::Aim || key().pose==Pose::Kneel);
	int steps=actor && !still ? _pic.steps : 1;
	if (1LL*(end-first+1)*steps>32768) throw Error("Set a shorter range");
	size_t bytes=0;
	Edits result;
	std::set<Key> visited;
	auto change=[&](const Key &to,const Key &from) {
		auto base=_library.original(to);
		if (base.pixels.empty())
		{
			if (copy) throw Error("Missing target frame");
			return;
		}
		auto p=from==to ? base : _library.original(from);
		if (p.width!=base.width || p.height!=base.height) throw Error("Source and target must have the same size");
		Frame f=edited(from,p);
		if (_batch==Batch::Shift)
		{
			auto it=_offsets.find(to);
			auto [dx,dy]=it==_offsets.end() ? std::make_pair(_mx,_my) : it->second;
			auto moved=f.shifted(p.width,dx,dy);
			if (std::count(moved.pixels.begin(),moved.pixels.end(),0)>std::count(f.pixels.begin(),f.pixels.end(),0))
				++_clipped;
			f=std::move(moved);
		}
		if (_batch==Batch::Mirror) flip(f,p.width,false);
		if (_batch==Batch::Ramp)
			for (auto &v : f.pixels) v=ramp(v,_fromRamp,_toRamp,_brightness);
		if (_batch==Batch::Remap)
			for (auto &v : f.pixels) v=map[v];

		// Repeated body parts in a walk cycle must only move once. Reject
		// conflicting destinations rather than relying on iteration order.
		if (!visited.insert(to).second)
		{
			if (!(f==(result.count(to) ? result.at(to) : edited(to,base))))
				throw Error("Shared cell has conflicting edits. Narrow the scope.");
		}
		else if (!(f==edited(to,base)))
		{
			bytes+=f.pixels.size()+f.effects.size();
			if (bytes>64000000) throw Error("Batch too large. Shorten the range.");
			result.emplace(to,f);
		}
		if (_affected>=_reviewStart && _affected<_reviewStart+8)
		{
			static_cast<Frame &>(p)=std::move(f);
			_previewFrames.push_back(to);
			_previews.push_back(std::move(p));
		}
		++_affected;
	};
	for (int d=first; d<=end; ++d) for (int i=0; i<steps; ++i)
	{
		auto to=keyFor(d,still ? _phase : i), from=keyFor(copy ? _source : d,still ? _phase : i);
		if (!layers) { change(to,from); continue; }
		if (_pic.layers.empty()) throw Error("No captured layers. Choose Flat.");
		auto target=_library.original(to);
		auto source=copy ? _library.original(from) : target;
		for (auto &part : target.layers)
		{
			int role=part.role;
			bool arm=role==BODYPART_RIGHTARM || role==BODYPART_LEFTARM;
			if (swap ? !arm : !_allLayers && role!=_pic.layers.at(_layer).role) continue;
			if ((swap || _batch==Batch::Mirror) && arm) role^=1;
			// Multiple projectiles can share the Effect role. Edits to the
			// same pose must use each particle's own cell, not the first.
			if (!copy && !swap) { change(part.id,part.id); continue; }
			int occurrence=0;
			for (auto &prior : target.layers)
			{
				if (&prior==&part) break;
				if (prior.role==part.role) ++occurrence;
			}
			for (auto &candidate : source.layers)
				if (candidate.role==role && occurrence--==0)
				{
					change(part.id,candidate.id);
					break;
				}
		}
	}
	if (!_affected) throw Error("No matching frames in this pose");
	_plan.swap(result);
}
}
