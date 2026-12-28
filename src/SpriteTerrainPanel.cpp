// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteViewer.h"
#include "../Engine/Action.h"
#include "../Engine/FileMap.h"
#include "../Engine/Game.h"
#include "../Mod/MapData.h"
#include <stdexcept>

namespace OpenXcom::SpriteStudio
{
using std::string;
using std::to_string;
using Error=std::runtime_error;
namespace
{
string stem(const string &sheet) { return sheet.substr(8,sheet.size()-12); }
string kind(const MapData *part)
{
	if (!part) return "Missing";
	if (part->isUFODoor()) return "Sliding door";
	if (part->isDoor()) return "Swing door";
	if (part->isGravLift()) return "Grav lift";
	switch (part->getObjectType())
	{
	case O_FLOOR: return "Floor";
	case O_WESTWALL: return "West wall";
	case O_NORTHWALL: return "North wall";
	default: return "Object";
	}
}

void thumbnail(Surface &dst,Surface *art,Rect r)
{
	if (!art) return;
	int scale=std::min(r.w*100/32,r.h*100/40);
	int w=32*scale/100,h=40*scale/100;
	for (int y=0;y<h;++y)
		for (int x=0;x<w;++x)
			if (auto ink=*art->getRaw(x*32/w,y*40/h))
				*dst.getRaw(r.x+(r.w-w)/2+x,r.y+(r.h-h)/2+y)=ink;
}
}

void SpriteViewer::openTerrain()
{
	auto &t=_terrain;
	if (t.sheets.empty())
		for (const auto &entry:_library.entries(View::Sheets))
			if (terrainSheet(entry.sheet) && FileMap::fileExists("TERRAIN/"+stem(entry.sheet)+".MCD"))
				t.sheets.push_back(entry.sheet);
	if (t.sheets.empty()) throw Error("No matching MCD, PCK and TAB files in this profile");
	auto source=key();
	auto current=t.sheet;
	show(Panel::Terrain);
	_terrainSets=true;
	if (terrainSheet(source.sheet) && std::find(t.sheets.begin(),t.sheets.end(),source.sheet)!=t.sheets.end())
	{
		loadTerrain(source.sheet);
		if (current==source.sheet && !t.matches.empty() && t.resolve(t.record).frame==source.frame) return;
		// Prefer the record we came from if several records share the artwork.
		for (int i=0;i<t.size();++i)
		{
			int id=(t.record+i)%t.size();
			for (int f=0;f<8;++f)
				if (t.part(id)->getSprite(f)==source.frame)
				{
					t.mode=0; t.filter(); t.select(id); t.tick=f;
					t.first=std::max(0,id-3);
					return;
				}
		}
	}
	else if (!current.empty()) loadTerrain(current);
	else
	{
		auto found=std::find(t.sheets.begin(),t.sheets.end(),"Terrain/URBAN.PCK");
		loadTerrain(found==t.sheets.end()?t.sheets.front():*found);
		// Start on an animated door where possible, even with custom sets.
		for (int i=0;i<t.size();++i)
			if (t.part(i)->isUFODoor()) { t.select(i); t.first=std::max(0,i-3); break; }
	}
}

void SpriteViewer::loadTerrain(const string &sheet)
{
	_terrainSets=true;
	_terrain.load(_game,sheet,_edits);
	_terrainSets=false;
	_terrain.query.clear();
	_scroll=0;
}

void SpriteViewer::paintTerrain()
{
	auto &t=_terrain;
	if (t.matches.empty()) return;
	auto frame=t.resolve(t.record);
	if (!t.image(frame.frame)) throw Error("Missing PCK frame");
	t.playing=false;
	switchTo(Key::raw(t.sheet,frame.frame));
	_message="Painting a shared PCK frame. Click Terrain to see it in context.";
}

void SpriteViewer::adjustTerrain(int field,int amount)
{
	auto &t=_terrain;
	if (t.matches.empty()) return;
	auto picture=_library.original(Key::raw(t.sheet,0));
	picture.files={t.sheet};
	if (!_backups.protect(picture,_colors,_message)) return;
	t.adjust(field,amount);
	_message="MCD change in memory. Rules exports this set. Save All keeps all sets.";
}

void SpriteViewer::writeTerrainRules()
{
	if (!_terrain.size()) return;
	auto rules=_terrain.rules();
	if (rules.empty()) throw Error("This set has no MCD changes");
	auto dir=freshFolder("TerrainRules");
	writeText(dir/"Terrain.rul",rules);
	writeMetadata(dir);
	_message="Saved   SpriteExports/"+dir.filename().u8string()+"/Terrain.rul";
}

void SpriteViewer::terrainEvent(Action *action)
{
	auto &e=*action->getDetails();
	if (e.type!=SDL_MOUSEBUTTONDOWN && e.type!=SDL_KEYDOWN) return;
	auto &t=_terrain;
	_message.clear();
	if (e.type==SDL_MOUSEBUTTONDOWN)
	{
		action->setMouseAction(e.button.x,e.button.y,0,0);
		int x=int(action->getAbsoluteXMouse()),y=int(action->getAbsoluteYMouse());
		if (e.button.button==SDL_BUTTON_WHEELUP || e.button.button==SDL_BUTTON_WHEELDOWN)
		{
			int delta=e.button.button==SDL_BUTTON_WHEELUP ? -1 : 1;
			if (_terrainSets) _scroll+=delta*5;
			else if (x>=_w-120) t.layer=std::clamp(t.layer-delta,0,11);
			else t.first+=delta*3;
		}
		else if (e.button.button==SDL_BUTTON_LEFT)
			for (const auto &item:_menuItems)
				if (item.rect.contains(x,y))
				{
					auto run=item.run;
					run();
					break;
				}
	}
	else
	{
		auto key=e.key.keysym;
		if (key.sym==SDLK_ESCAPE)
		{
			if (_terrainSets && t.size()) _terrainSets=false;
			else show(Panel::Closed);
		}
		else if (_terrainSets)
		{
			if (key.sym==SDLK_BACKSPACE && !t.query.empty()) t.query.pop_back();
			else if (key.unicode>=32 && key.unicode<127 && t.query.size()<40) t.query+=searchChar(char(key.unicode));
			_scroll=0;
		}
		else if (!t.matches.empty())
		{
			const int pos=int(std::find(t.matches.begin(),t.matches.end(),t.record)-t.matches.begin());
			switch (key.sym)
			{
			case SDLK_UP: case SDLK_DOWN:
				t.select(t.matches[std::clamp(pos+(key.sym==SDLK_UP?-1:1),0,int(t.matches.size())-1)]);
				t.first=std::max(0,pos-3);
				break;
			case SDLK_LEFT: case SDLK_RIGHT:
				t.playing=false; t.tick=(t.tick+(key.sym==SDLK_LEFT?7:1))%8; break;
			case SDLK_SPACE: t.playing=!t.playing; t.next=SDL_GetTicks()+125; break;
			case SDLK_LEFTBRACKET: case SDLK_RIGHTBRACKET:
				t.angle=(t.angle+(key.sym==SDLK_LEFTBRACKET?7:1))%8; break;
			case SDLK_RETURN: case SDLK_KP_ENTER: paintTerrain(); break;
			case SDLK_z: case SDLK_y: t.undo(key.sym==SDLK_y); break;
			case SDLK_s: if (key.mod & (KMOD_CTRL|KMOD_META)) saveAll(); break;
			default: break;
			}
		}
	}
	draw();
}

void SpriteViewer::drawTerrain()
{
	auto &t=_terrain;
	const int rail=std::min(152,_w/5),a=rail+5,b=_w-122,w=b-a-6;
	box({0,0,_w,_h},_paper);
	auto add=[&](int x,int y,int width,const string &label,std::function<void()> run,bool active=false) {
		button(x,y,width,ActionButton,label,active);
		_menuItems.push_back({{x,y,width,11},std::move(run)});
	};
	auto status=[&](const string &hint){ text(4,_h-10,_w-8,_message.empty()?hint:_message,_accent); };
	add(3,3,rail-4,t.sheet.empty()?"Choose set":stem(t.sheet)+"  >",
		[this]{_terrainSets=!_terrainSets; _terrain.playing=false; _scroll=0;},_terrainSets);
	text(a,4,w-84,"TERRAIN   /   "+to_string(t.size())+" records",_accent);
	add(b-86,3,36,"Rules",[this]{writeTerrainRules();},!t.changes.empty());
	add(b-48,3,45,"Save all",[this]{saveAll();});
	add(b,3,30,"Undo",[&t]{t.undo(false);});
	add(b+32,3,30,"Redo",[&t]{t.undo(true);});
	add(b+64,3,55,"Back   Esc",[this]{show(Panel::Closed);});
	box({2,16,_w-4,1},_accent);
	if (_terrainSets)
	{
		text(7,22,_w-14,"Choose terrain    /    Type a set name     "+t.query+"_",_accent);
		int y=38;
		std::vector<string> found;
		for (auto &name:t.sheets) if (stem(name).find(t.query)!=string::npos) found.push_back(name);
		const int cols=_w/143,rows=(_h-55)/14;
		_scroll=std::clamp(_scroll,0,std::max(0,(int(found.size())+cols-1)/cols-rows));
		for (int i=0;i<rows*cols && i+_scroll*cols<int(found.size());++i)
		{
			auto name=found[i+_scroll*cols];
			add(5+i%cols*(_w/cols),y+i/cols*14,_w/cols-9,stem(name),[this,name]{loadTerrain(name);},name==t.sheet);
		}
		status(to_string(found.size())+" sets   Wheel scrolls   Backspace clears one letter");
		return;
	}
	static const char *filters[]={"All","Doors","Animated","Breaks"};
	for (int i=0;i<4;++i)
		add(3+i%2*(rail/2),20+i/2*13,rail/2-3,filters[i],[&t,i]{
			t.mode=i; t.first=0; t.playing=false; t.filter();
			auto pos=std::find(t.matches.begin(),t.matches.end(),t.record);
			if (pos!=t.matches.end()) t.first=std::max(0,int(pos-t.matches.begin())-3);
		},t.mode==i);
	if (t.matches.empty()) { status("No matching records. Choose All or a different set."); return; }
	const int rows=(_h-64)/24;
	t.first=std::clamp(t.first,0,std::max(0,int(t.matches.size())-rows));
	for (int i=0;i<rows && i+t.first<int(t.matches.size());++i)
	{
		int id=t.matches[i+t.first],y=48+24*i;
		auto *p=t.part(id);
		Rect r{3,y,rail-3,23};
		box(r,id==t.record?_panel:_dark);
		if (id==t.record) box({3,y,2,23},_accent);
		thumbnail(*_page,t.image(p->getSprite(0)),{6,y,20,23});
		text(28,y+2,rail-30,"#"+to_string(id)+(t.changes.count({t.sheet,id})?" *":""),_accent);
		text(28,y+12,rail-30,kind(p),_white);
		_menuItems.push_back({r,[&t,id]{t.select(id);}});
	}
	auto *p=t.part(t.record);
	auto f=t.resolve(t.record);
	auto v=t.values(t.record);
	for (int i=0;i<3;++i)
	{
		const char *views[]={"Classic","3DIso","FPS"};
		add(a+40*i,20,38,views[i],[&t,i]{t.scene=Scene(i+1);t.collision=false;},int(t.scene)==i+1 && !t.collision);
	}
	add(a+120,20,48,"Collision",[&t]{t.collision=!t.collision;},t.collision);
	add(a+170,20,w-170,"Orbit "+to_string(t.angle),[&t]{t.angle=(t.angle+1)%8;});
	add(a,34,52,"Compare",[&t]{t.compare=!t.compare;},t.compare);
	add(a+54,34,40,"Join",[&t]{t.adjoining=!t.adjoining;},t.adjoining);
	add(a+96,34,22,t.alongY?"Y":"X",[&t]{t.alongY=!t.alongY;});
	for (int i=0;i<2;++i)
	{
		int pin=i?t.right:t.left;
		add(a+120+i*((w-120)/2),34,(w-120)/2-2,(i?"B ":"A ")+(pin<0?string("Auto"):to_string(pin)),
			[&t,i]{int &pin=i?t.right:t.left;pin=pin<0?t.record:-1;t.adjoining=true;},pin>=0);
	}
	text(a,49,w,"#"+to_string(t.record)+"   "+kind(p)+"   Art "+to_string(f.frame)+
		"   Alt "+to_string(p->getAltMCD())+"   Y "+to_string(p->getYOffset()),_white);
	const int film=_h-74;
	int n=t.compare ? 2 : 1;
	for (int i=0;i<n;++i)
	{
		Rect stage{a+i*(w/n),71,w/n-1,film-74};
		box(stage,_dark);
		auto tile=t.resolve(t.record,i);
		string caption=i ? (!v[Destroyed] ? "Removed" : "Destroyed #"+to_string(v[Destroyed])) :
			"Intact #"+to_string(t.record);
		if ((i && v[Destroyed] && !tile.part) || (!i && !tile.part)) caption="Invalid MCD link";
		else if (tile.part && !t.image(tile.frame)) caption="Missing PCK "+to_string(tile.frame);
		text(stage.x+1,60,stage.w-2,caption,i?_muted:_accent);
		try { t.preview(_game,*_page,stage,i,_colors,_panel,_muted,_accent); }
		catch (const std::exception &error)
		{
			t.playing=false;
			text(stage.x+2,stage.y+3,stage.w-4,error.what(),_white);
		}
	}
	for (int i=0;i<8;++i)
	{
		int width=w/8,x=a+width*i;
		Rect cell{x,film,width-1,40};
		box(cell,i==t.tick?_panel:_dark);
		int frame=p->getSprite(i);
		if (p->isDoor() && !p->isUFODoor() && i>=4 && t.part(p->getAltMCD())) frame=t.part(p->getAltMCD())->getSprite(i);
		thumbnail(*_page,t.image(frame),{x,film,width-1,29});
		text(x+4,film+29,width-4,to_string(frame),i==t.tick?_accent:_white);
		if (i==t.tick) box({x,film,width-1,1},_accent);
		_menuItems.push_back({cell,[&t,i]{t.playing=false;t.tick=i;}});
	}
	add(a,film+43,36,t.playing?"Stop":"Play",[&t]{t.playing=!t.playing;t.next=SDL_GetTicks()+125;},t.playing);
	add(a+38,film+43,16,"<",[&t]{t.playing=false;t.tick=(t.tick+7)%8;});
	add(a+56,film+43,16,">",[&t]{t.playing=false;t.tick=(t.tick+1)%8;});
	add(a+75,film+43,56,"Paint frame",[this]{paintTerrain();});
	text(a+135,film+44,w-135,"Tick "+to_string(t.tick+1)+"/8",_muted);

	auto adjuster=[&](int y,int field,const string &name) {
		auto it=t.changes.find({t.sheet,t.record});
		bool changed=it!=t.changes.end() && it->second.count(field);
		text(b,y+1,59,name,changed?_accent:_muted);
		text(b+60,y+1,25,to_string(v[field]),_white);
		for (int i=0;i<2;++i)
			add(b+86+i*16,y,15,i?"+":"-",[this,field,i]{
				int amount=(SDL_GetModState()&KMOD_SHIFT) && field!=NoFloor && field!=StopSight ? 10 : 1;
				adjustTerrain(field,i?amount:-amount);
			});
	};
	static const char *names[]={"Walk TU","Fly TU","Slide TU","Armour","HE block","Fuel","Flammable","Explosive","Height","Destroyed","No floor","Stop LOS"};
	text(b,21,119,"MCD properties",_accent);
	for (int i=0;i<LoftStart;++i) adjuster(33+i*12,i,names[i]);
	text(b,181,119,"Collision   Z "+to_string(t.layer*2)+"-"+to_string(t.layer*2+1),_accent);
	adjuster(193,LoftStart+t.layer,"LOFT");
	for (int i=0;i<12;++i)
		add(b+16*(i%4),209+13*(i/4),15,to_string(i),[&t,i]{t.layer=i;},i==t.layer);
	for (int y=0;y<16;++y)
		for (int x=0;x<16;++x)
			box({b+69+x*3,209+y*3,3,3},t.solid(t.record,x,y,t.layer*2)?_accent:_panel);
	text(b,249,67,"Layer "+to_string(t.layer),_white);
	text(b,263,118,"Light  "+to_string(p->getLightSource())+"   Wall  "+to_string(p->getBigWall()),_muted);
	text(b,275,118,"Sound  "+to_string(p->getFootstepSound())+"   Type  "+to_string(int(p->getSpecialType())),_muted);
	status("Space play   Enter paint   [ ] orbit   A/B pin current neighbour   Shift +/- x10   Wheel lists or layers");
}
}
