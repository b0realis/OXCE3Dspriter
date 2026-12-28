// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteViewer.h"
#include "../Engine/Surface.h"
#include <stdexcept>

namespace OpenXcom::SpriteStudio
{
using std::to_string;

// The far arm can become the near arm on the next facing. Track the engine
// role, not the draw index. Repeated roles use their ordinal within the pose.
int matchingLayer(const Picture &from,const Layer &part,const Picture &to,int role)
{
	int occurrence=0;
	for (const auto &prior:from.layers)
	{
		if (&prior==&part) break;
		if (prior.role==part.role) ++occurrence;
	}
	for (int i=0;i<int(to.layers.size());++i)
		if (to.layers[i].role==role && occurrence--==0) return i;
	return -1;
}

void SpriteViewer::openParts(int index)
{
	if (!actorView(_view) || _pic.layers.empty()) return;
	_returnScene=_scene;
	_returnLarge=_largeOnly;
	if (index<0 || index>=int(_pic.layers.size())) index=0;
	// _original includes sheet edits but excludes any flat pose override.
	editSource(key(),_original,index);
}

void SpriteViewer::editSource(Key actor,Picture pose,int index)
{
	const auto &source=pose.layers.at(index);
	const Key &id=source.id;
	if (id.view!=View::Sheets) throw std::runtime_error("Use Layers > Edit source for the FPS atlas");
	// A normal sheet browser wraps the frame number. Never let a broken
	// mod reference silently send a brush stroke to a different cell.
	if (!_library.hasSource(source)) throw std::runtime_error("Part unavailable in this sheet");
	if (_parts && key().sheet==id.sheet)
	{
		_frame=id.frame;
		_parts.reset();
		load();
	}
	else switchTo(id);
	if (!(key()==id) || _pic.width!=source.w || _pic.height!=source.h || _pic.pixels.empty())
		throw std::runtime_error("Part unavailable in this sheet");

	_returnPose=std::move(actor);
	_layer=index;
	_parts=PartView{std::move(pose),index};
	_start=_end=_frame;
	onion();
	if (_edits.count(*_returnPose)) _message="Flat pose override   R then Reset to reveal the source edits";
}

void SpriteViewer::pickPart(int index)
{
	if (!_parts || index<0 || index>=int(_parts->pose.layers.size())) return;
	pause();
	editSource(*_returnPose,_parts->pose,index);
}

void SpriteViewer::stepPart(int direction,int tick)
{
	Key actor=*_returnPose;
	actor.frame=(actor.frame+8+direction)%8;
	const auto &pose=_parts->pose;
	actor.tick=stepInLoop(actor.tick,tick,0,pose.steps-1);
	auto next=_library.original(actor);
	const auto &part=pose.layers[_parts->index];
	int index=matchingLayer(pose,part,next,part.role);
	if (index<0)
	{
		pause();
		_message=part.name+" missing on that frame   R to choose another part";
		return;
	}
	editSource(actor,std::move(next),index);
}

void SpriteViewer::refreshParts()
{
	if (!_parts || !_parts->dirty) return;
	Picture pose;
	try { pose=_library.original(*_returnPose); }
	catch (const std::exception &error)
	{
		_parts.reset();
		_message=error.what();
		return;
	}
	int i=_parts->index;
	if (i>=int(pose.layers.size()) || !(pose.layers[i].id==key()))
	{
		_parts.reset();
		_message="Pose changed   R to reselect a part";
		return;
	}
	_parts->pose=std::move(pose);
	_parts->dirty=false;
}

int SpriteViewer::partRows() const
{
	return (_h-96-partHeight())/13;
}

int SpriteViewer::firstPart() const
{
	return std::clamp(_parts->index-partRows()/2,0,std::max(0,int(_parts->pose.layers.size())-partRows()));
}

void SpriteViewer::drawParts()
{
	const auto &actor=*_returnPose;
	const auto &p=_parts->pose;
	const int w=_rail-5, half=w/2;
	button(2,19,half-1,BackToPose,"Pose   R");
	button(2+half,19,w-half,PartGuide,"Guide",_partGuide);
	int first=firstPart();
	for (int i=first;i<std::min(first+partRows(),int(p.layers.size()));++i)
	{
		const auto &part=p.layers[i];
		const int y=33+(i-first)*13;
		bool on=i==_parts->index;
		box({2,y,w,12},on ? _accent : _panel);
		auto ink=on ? _paper : _white;
		text(5,y+1,w-42,part.name,ink);
		text(_rail-42,y+1,39,(_edits.count(part.id) ? "*#" : "#")+to_string(part.id.frame),ink);
	}
	// Keep the preview centred on the actor even in a 160px firing scene.
	const int h=partHeight(), top=_h-44-h;
	const bool large=_library.large(actor.row);
	const int z=h/(large ? 64 : 42);
	box({2,top,w,h},_dark);
	for (int y=0;y<h;++y) for (int x=0;x<w;++x)
	{
		int u=p.feetX+x/z-w/(2*z), v=p.feetY+y/z-(large ? 48 : 32);
		if (u>=0 && v>=0 && u<p.width && v<p.height)
			if (auto ink=p.pixels[v*p.width+u]) _page->setPixel(2+x,top+y,ink);
	}
	text(4,top-12,w-4,_edits.count(actor) ? "Source   Flat override" : "Assembled",_accent);
	text(4,_h-40,w-4,std::string(poses[int(actor.pose)])+"   Dir "+to_string(actor.frame)+
		"   "+to_string(actor.tick+1)+"/"+to_string(p.steps),_white);
}
}
