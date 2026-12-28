// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteViewer.h"
#include "../Engine/Action.h"
#include "../Engine/Surface.h"
#include "../Engine/SurfaceSet.h"
#include <algorithm>
#include <stdexcept>

namespace OpenXcom::SpriteStudio
{
using std::string;
using std::to_string;

// Use the same integer cell rectangles for drawing and picking. Leave any
// padding in the last row inert, including when the view is scrolled.
int SpriteViewer::SheetWindow::hit(int px,int py,int left,int top,const SheetLayout &g) const
{
	if (px<x || py<y || px>=x+across*w || py>=y+down*h) return -1;
	int index=(top+(py-y)/h)*g.columns+left+(px-x)/w;
	return index<g.count ? index : -1;
}

int SpriteViewer::sheetFit() const
{
	const auto &g=_sheetView;
	return std::clamp(std::min((_w-16)/g.columns*1000/g.width,(_h-70)/g.rows()*1000/g.height),1,8000);
}

SpriteViewer::SheetWindow SpriteViewer::sheetWindow() const
{
	const auto &g=_sheetView;
	// Never shrink a slice below a clickable target. Very large sets scroll.
	int w=std::max(4,g.width*_scale/1000), h=std::max(4,g.height*_scale/1000);
	if (w>_w-16) { h=std::max(4,int(1LL*h*(_w-16)/w)); w=_w-16; }
	if (h>_h-70) { w=std::max(4,int(1LL*w*(_h-70)/h)); h=_h-70; }
	int across=std::min(g.columns,(_w-16)/w), down=std::min(g.rows(),(_h-70)/h);
	return {(_w-across*w)/2,40+(_h-70-down*h)/2,w,h,across,down};
}

void SpriteViewer::focusCell(int index)
{
	const auto &g=_sheetView;
	auto v=sheetWindow();
	_cell=std::clamp(index,0,g.count-1);
	_column=std::clamp(_column,_cell%g.columns-v.across+1,_cell%g.columns);
	_row=std::clamp(_row,_cell/g.columns-v.down+1,_cell/g.columns);
	_column=std::clamp(_column,0,g.columns-v.across);
	_row=std::clamp(_row,0,g.rows()-v.down);
}

void SpriteViewer::openOverview(bool fullSet)
{
	if (row()<0) throw std::runtime_error("Select a sprite first");
	auto id=key();
	if (actorView(_view))
	{
		// A pose is a composition. Prefer its isolated part, otherwise use
		// the visible body (or weapon in Guns) as the entry point.
		const auto &body=_library.entries(View::Unit).at(_selection.model).sheet;
		id=Key::raw(body,0);
		bool found=false;
		for (const auto &part:_pic.layers)
		{
			if (_view==View::Guns && part.id.sheet=="HANDOB.PCK") { id=part.id; break; }
			if (!found && (part.id.view==View::Atlas || part.id.sheet==body))
			{
				id=part.id;
				found=true;
			}
		}
		if (_layerOnly && _layer>=0 && _layer<int(_pic.layers.size())) id=_pic.layers[_layer].id;
	}
	_sheetView=_library.layout(id,fullSet);
	// Favour the whole sheet when legible. Open tall atlases at native size.
	int fit=sheetFit();
	_scale=fit<400 ? 1000 : std::min(fit,3000);
	auto v=sheetWindow();
	_row=_sheetView.current/_sheetView.columns-v.down/2;
	_column=_sheetView.current%_sheetView.columns-v.across/2;
	focusCell(_sheetView.current);
	show(Panel::Overview);
}

void SpriteViewer::enterCell()
{
	const auto &g=_sheetView;
	int frame=g.frame(_cell);
	if (g.set && g.source.view==View::Sheets && !g.set->getFrame(frame))
	{
		_message="No source image at frame "+to_string(frame);
		return;
	}
	const auto &entry=_library.entries(_view)[row()];
	command(Art);
	if (_view==View::Loose || (raw() && _view!=View::Inventory && g.source.sheet==entry.sheet &&
		frame>=entry.first && frame-entry.first<_pic.count))
	{
		// Stay in this animation or HandOb strip when possible.
		show(Panel::Closed);
		_frame=_view==View::Loose ? frame : frame-entry.first;
		_phase=0;
		load();
	}
	else if (_view==View::Atlas || _view==View::Inventory)
	{
		show(Panel::Closed);
		int target=_view==View::Atlas ? frame/8 : frame;
		int direction=_view==View::Atlas ? (frame%8+8-(_scene==Scene::Iso3D ? _angle : 0))%8 : 0;
		auto it=std::find(_matches.begin(),_matches.end(),target);
		if (it==_matches.end()) { _filter.clear(); filter(target,direction); }
		else select(int(it-_matches.begin()),direction);
	}
	else
	{
		if (actorView(_view))
		{
			_returnPose=key();
			_returnScene=_scene;
			_returnLarge=_largeOnly;
		}
		switchTo(g.source.view==View::Atlas ? Key::atlas(frame) : Key::raw(g.source.sheet,frame));
		if (_returnPose) _message="Editing source   R returns to the assembled pose";
	}
}

void SpriteViewer::overviewKey(SDLKey sym)
{
	const auto &g=_sheetView;
	auto v=sheetWindow();
	switch (sym)
	{
	case SDLK_f: case SDLK_ESCAPE: show(Panel::Closed); return;
	case SDLK_RETURN: case SDLK_KP_ENTER: enterCell(); return;
	case SDLK_g: _linesOn=!_linesOn; return;
	case SDLK_i: _labels=!_labels; return;
	case SDLK_s: if (g.sliced) openOverview(!g.fullSet); return;
	case SDLK_LEFT: focusCell(_cell-1); return;
	case SDLK_RIGHT: focusCell(_cell+1); return;
	case SDLK_UP: focusCell(_cell-g.columns); return;
	case SDLK_DOWN: focusCell(_cell+g.columns); return;
	case SDLK_PAGEUP: focusCell(_cell-v.down*g.columns); return;
	case SDLK_PAGEDOWN: focusCell(_cell+v.down*g.columns); return;
	case SDLK_HOME: focusCell(0); return;
	case SDLK_END: focusCell(g.count-1); return;
	case SDLK_EQUALS: case SDLK_PLUS: case SDLK_KP_PLUS: _scale=std::min(8000,_scale*3/2+1); break;
	case SDLK_MINUS: case SDLK_KP_MINUS: _scale=std::max(1,_scale*2/3); break;
	case SDLK_1: _scale=1000; break;
	case SDLK_0: _scale=sheetFit(); break;
	default: return;
	}
	focusCell(_cell);
}

void SpriteViewer::overviewEvent(Action *action)
{
	auto &e=*action->getDetails();
	if (e.type==SDL_KEYDOWN)
	{
		_message.clear();
		overviewKey(e.key.keysym.sym);
		draw();
		return;
	}
	bool move=e.type==SDL_MOUSEMOTION;
	if (!move && e.type!=SDL_MOUSEBUTTONDOWN) return;
	action->setMouseAction(move ? e.motion.x : e.button.x,move ? e.motion.y : e.button.y,0,0);
	_mouseX=int(action->getAbsoluteXMouse());
	_mouseY=int(action->getAbsoluteYMouse());
	auto v=sheetWindow();
	const auto &g=_sheetView;
	int cell=v.hit(_mouseX,_mouseY,_column,_row,g);
	if (move && (cell<0 || cell==_cell)) return;
	_message.clear();
	if (move) _cell=cell;
	else if (e.button.button==SDL_BUTTON_RIGHT) show(Panel::Closed);
	else if (e.button.button==SDL_BUTTON_WHEELUP || e.button.button==SDL_BUTTON_WHEELDOWN)
	{
		int step=e.button.button==SDL_BUTTON_WHEELUP ? -1 : 1;
		if (SDL_GetModState() & (KMOD_CTRL|KMOD_META)) overviewKey(step<0 ? SDLK_PLUS : SDLK_MINUS);
		else
		{
			if ((SDL_GetModState() & KMOD_SHIFT) || v.down==g.rows())
				_column=std::clamp(_column+step,0,g.columns-v.across);
			else _row=std::clamp(_row+step,0,g.rows()-v.down);
			int index=v.hit(_mouseX,_mouseY,_column,_row,g);
			focusCell(index>=0 ? index : _row*g.columns+_column);
		}
	}
	else if (e.button.button==SDL_BUTTON_LEFT)
	{
		if (cell>=0) { _cell=cell; enterCell(); }
		else if (_mouseY>=v.y && _mouseY<v.y+v.h*v.down && _mouseX>=_w-7 && v.down<g.rows())
			focusCell(int(1LL*(_mouseY-v.y)*g.rows()/(v.h*v.down))*g.columns+_cell%g.columns);
		else if (_mouseX>=v.x && _mouseX<v.x+v.w*v.across && _mouseY>=_h-29 && _mouseY<_h-23 && v.across<g.columns)
			focusCell(_cell/g.columns*g.columns+int(1LL*(_mouseX-v.x)*g.columns/(v.w*v.across)));
		else for (auto &item:_menuItems) if (item.rect.contains(_mouseX,_mouseY))
		{
			auto run=item.run;
			run();
			break;
		}
	}
	draw();
}

void SpriteViewer::drawOverview()
{
	const auto &g=_sheetView;
	auto v=sheetWindow();
	box({0,0,_w,_h},_paper);
	int right=_w-4;
	auto control=[&](int w,const string &label,SDLKey sym,bool on=false){
		right-=w;
		button(right,3,w,ActionButton,label,on);
		_menuItems.push_back({{right,3,w,11},[this,sym]{overviewKey(sym);}});
		right-=2;
	};
	control(55,"Back  Esc",SDLK_ESCAPE);
	control(19,"+",SDLK_PLUS);
	control(19,"-",SDLK_MINUS);
	control(25,"1x",SDLK_1);
	control(28,"Fit",SDLK_0);
	control(30,"IDs",SDLK_i,_labels);
	control(34,"Grid",SDLK_g,_linesOn);
	if (g.sliced) control(63,g.fullSet ? "Slices" : "All frames",SDLK_s);
	text(6,4,right-9,g.title,_accent);
	bool items=g.source.view==View::Inventory;
	bool grid=!g.image && g.source.view==View::Sheets && (!g.sliced || g.fullSet);
	string kind=items ? "Item gallery" : grid ? "Frame grid" :
		to_string(g.columns*g.width)+" x "+to_string(g.rows()*g.height)+" px";
	text(6,19,_w-10,kind+"     "+to_string(g.columns)+" columns x "+to_string(g.rows())+(g.rows()==1 ? " row     " : " rows     ")+
		to_string(g.width)+" x "+to_string(g.height)+" px per cell     "+to_string(g.count)+" cells",_white);

	// Put the coordinates outside the art so they never cover a face or a weapon.
	if (_linesOn && v.w>=18)
		for (int c=0;c<v.across;++c)
		{
			auto label=to_string(_column+c+1);
			text(v.x+c*v.w+std::max(0,(v.w-5*int(label.size()))/2),v.y-11,v.w,label,
				_column+c==_cell%g.columns ? _accent : _muted);
		}
	if (_linesOn && v.h>=11 && v.x>=32)
		for (int r=0;r<v.down;++r)
		{
			auto label=to_string(_row+r+1);
			text(v.x-6-int(label.size())*5,v.y+r*v.h+(v.h-9)/2,30,label,
				_row+r==_cell/g.columns ? _accent : _muted);
		}

	// Borrow just the visible source rectangles. In particular a sparse mod
	// set may have thousands of unused slots before its first real frame.
	const auto &doc=_library.document();
	string detail;
	for (int r=0;r<v.down;++r)
	for (int c=0;c<v.across;++c)
	{
		int cell=(_row+r)*g.columns+_column+c;
		if (cell>=g.count) break;
		int frame=g.frame(cell), x=v.x+c*v.w, y=v.y+r*v.h;
		const Uint8 *pixels=nullptr;
		int w=g.width,h=g.height,pitch=0;
		Key id;
		if (g.image)
		{
			id=g.source.view==View::Atlas ? Key::atlas(frame) : g.source;
			pixels=g.image->getRaw(id.frame*w,id.row*h);
			pitch=g.image->getPitch();
		}
		else if (g.source.view==View::Loose)
		{
			id=g.source;
			id.frame=frame;
			pixels=doc.pixels.data()+(frame/g.columns*h)*doc.w+frame%g.columns*w;
			pitch=doc.w;
		}
		else
		{
			int slot=frame;
			if (items)
			{
				const auto &item=_library.entries(View::Inventory)[frame];
				id=Key::inventory(item.name);
				slot=item.first;
			}
			else id=Key::raw(g.source.sheet,frame);
			if (auto *s=g.set ? g.set->getFrame(slot) : nullptr)
			{
				pixels=s->getRaw(0,0);
				w=s->getWidth(); h=s->getHeight(); pitch=s->getPitch();
			}
		}
		auto edit=_edits.find(id);
		bool changed=edit!=_edits.end() && edit->second.pixels.size()==size_t(w)*h;
		if (changed) { pixels=edit->second.pixels.data(); pitch=w; }
		if (pixels || items)
		{
			auto paint=[&](Rect area){
				for (int j=0;j<area.h;++j)
				{
					auto *dst=_page->getRaw(area.x,area.y+j);
					auto *src=pixels ? pixels+(j*h/area.h)*pitch : nullptr;
					for (int i=0;i<area.w;++i)
					{
						Uint8 color=src ? src[i*w/area.w] : 0;
						dst[i]=color ? color : ((i/5+j/5)%2 ? _dark : _paper);
					}
				}
			};
			paint({x,y,v.w,v.h});
			// A tall sheet leaves room for an unobstructed close-up beside it.
			if (cell==_cell && w>0 && h>0)
			{
				int zoom=std::min({(v.x-24)/w,(_h-100)/h,6});
				if (zoom*w>v.w && zoom*h>v.h)
				{
					int left=_w-(v.x+zoom*w)/2, top=(_h-zoom*h)/2;
					paint({left,top,w*zoom,h*zoom});
					text(left,top-12,w*zoom,"#"+to_string(frame),_accent);
				}
			}
		}
		else box({x+v.w/3,y+v.h/2,v.w/3,1},_muted);
		if (_linesOn || cell==_cell || cell==g.current)
		{
			Uint8 ink=cell==_cell ? _white : cell==g.current ? _accent : _panel;
			box({x,y,v.w,1},ink);
			box({x,y,1,v.h},ink);
			if (cell==_cell || cell==g.current || c==v.across-1) box({x+v.w-1,y,1,v.h},ink);
			if (cell==_cell || cell==g.current || r==v.down-1) box({x,y+v.h-1,v.w,1},ink);
		}
		if (_labels && v.h>=18)
		{
			string label=to_string(frame);
			int length=6*int(label.size())+3;
			if (length<v.w-2)
			{
				box({x+1,y+1,length,10},_paper);
				text(x+2,y+1,length-1,label,cell==g.current ? _accent : _white);
			}
		}
		if (changed) box({x+v.w-4,y+1,3,3},_accent);
		if (cell==_cell)
		{
			detail=(items ? "Item " : "Frame ")+to_string(frame)+"    Row "+to_string(cell/g.columns+1)+
				"   Column "+to_string(cell%g.columns+1);
			if (!items && !grid) detail+="    x "+to_string(cell%g.columns*g.width)+"   y "+to_string(cell/g.columns*g.height);
			if (changed) detail+="    Edited";
			else if (!pixels && !items) detail+="    Missing";
			if (items) detail+="    "+id.sheet;
			if (g.source.view==View::Atlas) detail+="    Atlas ID "+_library.entries(View::Atlas)[id.row].name;
		}
	}
	auto thumb=[](int start,int count,int total,int pixels){
		int length=std::max(3,int(1LL*pixels*count/total));
		return std::pair{int(1LL*start*(pixels-length)/(total-count)),length};
	};
	if (v.down<g.rows())
	{
		auto [pos,length]=thumb(_row,v.down,g.rows(),v.h*v.down);
		box({_w-6,v.y,4,v.h*v.down},_panel);
		box({_w-6,v.y+pos,4,length},_accent);
	}
	if (v.across<g.columns)
	{
		auto [pos,length]=thumb(_column,v.across,g.columns,v.w*v.across);
		box({v.x,_h-28,v.w*v.across,4},_panel);
		box({v.x+pos,_h-28,length,4},_accent);
	}
	text(6,_h-22,_w-10,detail,_accent);
	text(6,_h-11,_w-10,_message.empty() ?
		"Click or Enter to edit     Arrows to move     Wheel to scroll     Shift for sideways     +/- zoom" : _message,_white);
}
}
