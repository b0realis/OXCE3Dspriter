// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteViewer.h"
#include "../Engine/Action.h"
#include "../Engine/Surface.h"
#include "../Engine/Game.h"
#include "../Engine/Language.h"
#include "../Mod/Mod.h"
#include "../Mod/RuleItem.h"
#include <algorithm>
#include <stdexcept>

namespace OpenXcom::SpriteStudio
{
using std::string;
using std::to_string;
using Error=std::runtime_error;
namespace
{
string upper(string s)
{
	for (auto &c:s) c=searchChar(c);
	return s;
}

const Property *selected(const ItemEditor &editor)
{
	for (const auto &f:editor.fields) if (f.key==editor.key) return &f;
	return nullptr;
}

string display(const ItemEditor &editor,const Property &field)
{
	auto change=editor.edit(field.key);
	return change ? *change : field.value;
}

string hint(const Property &f,const string &value)
{
	if (f.key=="battleType")
	{
		for (int i=0;i<=BT_CORPSE;++i) if (value==to_string(i)) return value+"   "+battleName(i);
		return "0 to 11   1 gun, 2 ammo, 3 melee, 4 grenade";
	}
	if (f.key=="damageType" || f.key=="meleeType") return "0 none   1 AP   2 fire   3 HE   4 laser   5 plasma   6 stun   7 melee   8 acid   9 smoke";
	if (f.key=="clipSize") return "-1 unlimited   0 external ammo   positive for a magazine";
	if (f.key=="fuseType") return "-3 none   -2 instant   -1 set timer   0 to 64 fixed";
	if (f.key.find("ammoSlot")!=string::npos) return "-1 self   0 to 3 ammo slot";
	if (f.key.find("compatibleAmmo")!=string::npos) return "Complete list of ammo IDs   [STR_RIFLE_CLIP]   [] clears";
	if (f.key.compare(0,2,"tu")==0 && f.key!="turretType" && f.key!="tuLoad" && f.key!="tuUnload")
	{
		if (value.size()>4 && value.find_first_not_of("0123456789")==string::npos &&
			(value.size()>5 || value>"32767")) return "Outside signed 16-bit range. Leave unchanged or enter a valid cost.";
		return "Time cost   Check the matching flat setting for points or percent";
	}
	if (f.key.compare(0,4,"flat")==0) return "true uses points   false uses a percentage";
	switch (f.kind)
	{
	case Kind::Resource: return "Shared index or {mod: ID, index: N} for private art / sound";
	case Kind::List: return "YAML list   [ID_ONE, ID_TWO]   [] clears";
	case Kind::Map: return "YAML map   {key: value}   Copy / paste with Ctrl or Cmd C / V";
	case Kind::Toggle: return "Boolean   true or false";
	case Kind::Integer: return "Whole number   Shift with - / + changes by 10";
	case Kind::Decimal: return "Decimal   Use a point for fractions";
	case Kind::Text: return "ID or name   Use quotes for special characters";
	case Kind::Value: return "Advanced   One YAML value";
	}
	return {};
}
}

bool SpriteViewer::pendingProperty() const
{
	auto f=selected(_items);
	return f && _items.value!=display(_items,*f);
}

void SpriteViewer::itemCatalog()
{
	auto &e=_items;
	e.catalog.clear();
	auto *mod=_game->getMod();
	for (const auto &id:mod->getItemsList())
	{
		auto *r=mod->getItem(id);
		if (!r) continue;
		string name=_game->getLanguage()->getString(r->getName());
		e.catalog.push_back({id,name,upper(id+" "+name),r->getBattleType()});
	}
	for (const auto &[id,fields]:e.changes)
		if (!mod->getItem(id)) e.catalog.push_back({id,"New item",upper(id),0});
}

void SpriteViewer::openItems()
{
	show(Panel::Items);
	auto &e=_items;
	if (e.catalog.empty()) itemCatalog();
	string id=e.id;
	if ((_view==View::Inventory || _view==View::Hands || _view==View::Guns) && row()>=0)
		id=_library.entries(_view).at(row()).name;
	if (id.empty() && !e.catalog.empty()) id=e.catalog.front().id;
	if (id!=e.id || e.fields.empty())
	{
		e.search.clear();
		e.filter.clear();
		e.type=-1;
		e.editedOnly=false;
		e.group="Used";
		selectItem(id);
		auto it=std::find_if(e.catalog.begin(),e.catalog.end(),[&](const auto &r){return r.id==id;});
		e.first=std::max(0,int(it-e.catalog.begin())-2);
	}
	_field=&e.search;
	e.caret=e.search.size();
}

void SpriteViewer::selectItem(const string &id)
{
	auto &e=_items;
	e.id=id;
	e.fields=itemFields(_game->getMod()->getItem(id));
	_scroll=0;
	selectProperty("");
	_field=nullptr;
}

void SpriteViewer::selectProperty(const string &key)
{
	auto &e=_items;
	e.key=key;
	auto f=selected(e);
	e.value=f ? display(e,*f) : "";
	e.caret=e.value.size();
	_field=f ? &e.value : nullptr;
}

void SpriteViewer::applyProperty(int delta,bool reset)
{
	auto &e=_items;
	auto f=selected(e);
	if (!f || e.id.empty()) throw Error("Select an item and a property");
	bool draft=!_game->getMod()->getItem(e.id);
	string next=e.value;
	if (reset || (!delta && next==f->value))
		next=draft && e.key=="battleType" ? "0" : "";
	else
	{
		if (delta && f->kind==Kind::Toggle) next=delta>0 ? "true" : "false";
		else if (delta && f->kind==Kind::Integer)
		{
			auto base=next.empty() || next=="null" ? "0" : checkedValue(*f,next);
			next=to_string(std::stoll(base)+delta*((SDL_GetModState()&KMOD_SHIFT) ? 10 : 1));
		}
		next=checkedValue(*f,next);
		if (next==f->value) next.clear();
	}
	if (e.key=="bigSprite" && !next.empty() && _edits.count(Key::inventory(e.id)))
		throw Error("Inventory art already supplies bigSprite. Reset the art first.");
	e.change(e.key,next);
	selectProperty(e.key);
	_message=e.id+"   "+e.key+(next.empty() ? "   Reverted" : "   Staged");
}

void SpriteViewer::createItem()
{
	auto &e=_items;
	const string id=e.newId;
	if (id.empty() || id.size()>128 || id=="STR_NONE" || id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")!=string::npos)
		throw Error("Enter a new item ID, e.g. STR_RESCUE_RIFLE");
	if (_game->getMod()->getItem(id) || e.changes.count(id)) throw Error("Item ID already in use");
	e.group="Item"; e.filter.clear(); e.search.clear(); e.newId.clear(); e.editedOnly=false; e.type=-1;
	selectItem(id);
	e.change("battleType","0");
	syncInventory();
	e.catalog.push_back({id,"New item",upper(id),0});
	e.first=int(e.catalog.size())-1;
	selectProperty("battleType");
	_message="New item   Choose its battleType, name and art";
}

void SpriteViewer::itemKey(SDL_keysym k)
{
	auto &e=_items;
	bool ctrl=k.mod&(KMOD_CTRL|KMOD_META);
	if (k.sym==SDLK_ESCAPE)
	{
		if (pendingProperty()) selectProperty(e.key);
		else show(Panel::Closed);
		return;
	}
	if (ctrl && k.sym==SDLK_z)
	{
		if (pendingProperty()) selectProperty(e.key);
		else undoItem();
		return;
	}
	if (ctrl && k.sym==SDLK_s)
	{
		if (pendingProperty()) applyProperty();
		saveAll();
		return;
	}
	if (k.sym==SDLK_RETURN || k.sym==SDLK_KP_ENTER)
	{
		if (_field!=&e.value && pendingProperty()) throw Error("Set or cancel your pending edit first");
		if (_field==&e.value) applyProperty();
		else if (_field==&e.newId) createItem();
		else if (_field==&e.search && !e.matches.empty()) selectItem(e.catalog[e.matches[e.first]].id);
		else if (!e.visible.empty()) selectProperty(e.fields[e.visible[_scroll]].key);
		return;
	}
	if (k.sym==SDLK_UP || k.sym==SDLK_DOWN)
	{
		int step=k.sym==SDLK_UP ? -1 : 1;
		if (_field==&e.search) e.first+=step;
		else _scroll+=step;
		return;
	}
	if (!_field) return;
	auto &s=*_field;
	auto &i=e.caret;
	i=std::min(i,s.size());
	auto left=[&]{if (i) do { --i; } while (i && (s[i]&0xc0)==0x80);};
	auto right=[&]{if (i<s.size()) do { ++i; } while (i<s.size() && (s[i]&0xc0)==0x80);};
	if (ctrl && k.sym==SDLK_c) { copyItemText(s); _message="Copied field"; return; }
	if (ctrl && k.sym==SDLK_a) { s.clear(); i=0; }
	else if (ctrl && k.sym==SDLK_v)
	{
		string paste=pasteItemText();
		if (paste.find_first_of("\r\n\0",0,3)!=string::npos || s.size()+paste.size()>65536) throw Error("Paste one line, up to 64 KiB");
		s.insert(i,paste);
		i+=paste.size();
	}
	else if (k.sym==SDLK_HOME) i=0;
	else if (k.sym==SDLK_END) i=s.size();
	else if (k.sym==SDLK_LEFT) left();
	else if (k.sym==SDLK_RIGHT) right();
	else if (k.sym==SDLK_DELETE) {auto old=i; right(); s.erase(old,i-old); i=old;}
	else if (k.sym==SDLK_BACKSPACE) {auto old=i; left(); s.erase(i,old-i);}
	else if (!ctrl && k.unicode>=32 && k.unicode<127 && s.size()<65536) s.insert(i++,1,char(k.unicode));
	if (_field==&e.search) e.first=0;
	if (_field==&e.filter) _scroll=0;
}

void SpriteViewer::undoItem()
{
	auto &e=_items;
	if (!e.history.empty())
	{
		auto &step=e.history.back();
		if (step.key=="battleType" && step.previous.empty() && !_game->getMod()->getItem(step.id)
			&& _edits.count(Key::inventory(step.id))) throw Error("Reset this item's new inventory art before undoing creation");
	}
	e.undo();
	syncInventory();
	itemCatalog();
	string key=e.key;
	e.search.clear(); e.type=-1; e.editedOnly=false;
	e.filter.clear(); e.group="All";
	if (!_game->getMod()->getItem(e.id) && !e.changes.count(e.id))
	{
		// A later draft may reuse the ID. Its Undo must never recover deleted art.
		_pixelHistory.forget(View::Inventory,e.id);
		selectItem(e.catalog.empty() ? "" : e.catalog.front().id);
		return;
	}
	selectItem(e.id);
	selectProperty(key);
	auto f=selected(e);
	if (f) _scroll=int(f-e.fields.data());
}

void SpriteViewer::drawItems()
{
	auto &e=_items;
	auto &mod=*_game->getMod();
	const int rail=std::min(212,_w/3), x=rail+5, w=_w-x-4;
	auto add=[&](int a,int y,int width,const string &label,std::function<void()> run,bool active=false){
		button(a,y,width,ActionButton,label,active);
		_menuItems.push_back({{a,y,width,11},std::move(run)});
	};
	auto field=[&](int a,int y,int width,string &s){
		bool active=_field==&s;
		box({a,y,width,11},_dark);
		if (active) box({a,y+10,width,1},_accent);
		string val=s;
		if (active)
		{
			size_t i=std::min(e.caret,val.size());
			val.insert(i,"|");
			if (i>size_t(width/6))
			{
				size_t start=i-width/6;
				while (start<i && (val[start]&0xc0)==0x80) ++start;
				val=".."+val.substr(start);
			}
		}
		text(a+2,y+1,width-4,val,active ? _accent : _white);
		_menuItems.push_back({{a,y,width,11},[this,p=&s]{_field=p; _items.caret=p->size();}});
	};
	auto guard=[&](std::function<void()> run){
		return [this,run]{if (pendingProperty()) throw Error("Set the value or press Esc to cancel it first"); run();};
	};
	auto type=[&](const ItemEditor::Row &r){
		auto it=e.changes.find(r.id);
		if (it!=e.changes.end() && it->second.count("battleType")) return std::stoi(it->second.at("battleType"));
		return r.type;
	};
	box({0,0,_w,_h},_paper);
	box({0,0,_w,16},_dark);
	box({0,16,_w,1},_accent);
	box({rail,18,1,_h-32},_panel);
	string search=upper(e.search);
	e.matches.clear();
	for (int i=0;i<int(e.catalog.size());++i)
	{
		auto &r=e.catalog[i];
		if ((e.type<0 || type(r)==e.type) && (!e.editedOnly || changedItem(r.id)) &&
			(search.empty() || r.search.find(search)!=string::npos)) e.matches.push_back(i);
	}
	text(5,4,rail-6,"Items   "+to_string(e.matches.size())+" / "+to_string(e.catalog.size()),_accent);
	add(x,3,44,"Undo",guard([this]{undoItem();}));
	add(x+46,3,57,"Save all",guard([this]{saveAll();}));
	size_t pending=e.changes.size();
	for (const auto &[k,f]:_edits)
		if (k.view==View::Inventory && !e.changes.count(k.sheet)) ++pending;
	add(_w-175,3,111,"Write .rul   "+to_string(pending),guard([this]{writeItems();}),pending>0);
	add(_w-62,3,59,"Back  Esc",guard([this]{show(Panel::Closed);}));

	text(5,21,32,"Find",_muted);
	field(35,20,rail-54,e.search);
	add(rail-18,20,15,"X",[&e]{e.search.clear();e.first=0;});
	add(4,34,rail-77,string(battleName(e.type))+"  >",[&e]{if (++e.type>BT_CORPSE) e.type=-1; e.first=0;},e.type>=0);
	add(rail-71,34,68,"Changed",[&e]{e.editedOnly=!e.editedOnly; e.first=0;},e.editedOnly);
	int count=(_h-94)/20;
	e.first=std::clamp(e.first,0,std::max(0,int(e.matches.size())-count));
	for (int i=0;i<count && e.first+i<int(e.matches.size());++i)
	{
		auto &r=e.catalog[e.matches[e.first+i]];
		int y=48+i*20;
		bool active=e.id==r.id;
		if (active || i%2) box({3,y,rail-6,20},active ? _panel : _dark);
		if (active) box({3,y,2,20},_accent);
		bool changed=changedItem(r.id);
		text(7,y+1,rail-10,(changed ? "* " : "")+r.name,active || changed ? _accent : _white);
		text(7,y+10,rail-10,r.id,_muted);
		_menuItems.push_back({{3,y,rail-6,20},guard([this,id=r.id]{selectItem(id);})});
	}
	if (e.matches.empty()) text(6,54,rail-9,"No matching items",_muted);
	text(5,_h-43,rail-8,"New item ID",_muted);
	field(4,_h-31,rail-52,e.newId);
	add(rail-46,_h-31,43,"Create",guard([this]{createItem();}));

	auto rule=mod.getItem(e.id);
	string title=rule ? string(_game->getLanguage()->getString(rule->getName())) : "New item";
	if (auto staged=e.edit("name")) title=*staged;
	auto bt=e.edit("battleType");
	text(x,20,w-42,title+"    /    "+battleName(bt ? std::stoi(*bt) : rule ? int(rule->getBattleType()) : 0),_accent);
	text(x,31,w-42,e.id,_white);
	if (rule)
	{
		auto hand=rule->getHandSprite();
		int floor=rule->getFloorSprite();
		if (hand>=0 && rule->getBattleType()!=BT_CORPSE) add(x,43,78,"HandObs "+to_string(hand),guard([this,rule]{
			auto &hands=_library.entries(View::Hands);
			for (int i=0;i<int(hands.size());++i) if (hands[i].gun==rule)
			{
				_hand=i; _selection.gun=-1;
				show(Panel::Closed); command(HandObs); return;
			}
			throw Error("No complete hand strip for this item");
		}));
		if (floor>=0) add(x+164,43,68,"Floor "+to_string(floor),guard([this,floor]{switchTo(Key::raw("FLOOROB.PCK",floor));}));
	}
	add(x+80,43,82,"Inventory art",guard([this]{switchTo(Key::inventory(_items.id));}));
	if (!e.id.empty())
	{
		auto key=Key::inventory(e.id);
		auto orig=_library.original(key);
		auto frame=edited(key,orig);
		if (orig.width>0 && orig.height>0 && frame.pixels.size()==size_t(orig.width)*orig.height)
			for (int j=0;j<36;++j)
				for (int i=0;i<24;++i)
					if (auto c=frame.pixels[(j*orig.height/36)*orig.width+i*orig.width/24]) _page->setPixel(_w-37+i,19+j,c);
	}
	int col=x;
	for (string group:{"Used","Item","Combat","Ammo","Actions","Damage","Art","Base","More","All","Edits"})
	{
		int width=int(group.size())*4+(_w>=550 ? 12 : 7);
		add(col,58,width,group,guard([this,group]{
			_items.group=group; _items.filter.clear(); selectProperty(""); _scroll=0;
		}),e.group==group && e.filter.empty());
		col+=width+1;
	}
	text(x,74,46,"Property",_muted);
	field(x+47,72,w-113,e.filter);
	add(_w-68,72,15,"X",guard([this]{_items.filter.clear();_scroll=0;}));
	e.visible.clear();
	string filter=upper(e.filter);
	for (int i=0;i<int(e.fields.size());++i)
	{
		auto &f=e.fields[i];
		bool include=e.group=="Used" ? !f.source.empty() || e.edit(f.key) :
			e.group=="Edits" ? e.edit(f.key)!=nullptr : e.group=="All" || e.group==f.group;
		if (filter.empty() ? include : upper(f.key).find(filter)!=string::npos) e.visible.push_back(i);
	}
	const int lines=(_h-162)/11;
	_scroll=std::clamp(_scroll,0,std::max(0,int(e.visible.size())-lines));
	text(_w-49,74,46,to_string(e.visible.empty() ? 0 : _scroll+1)+" / "+to_string(e.visible.size()),_muted);
	int split=x+std::min(193,w/2);
	for (int i=0;i<lines && _scroll+i<int(e.visible.size());++i)
	{
		auto &f=e.fields[e.visible[_scroll+i]];
		int y=86+i*11;
		bool active=e.key==f.key;
		auto edit=e.edit(f.key);
		if (active || i%2) box({x,y,w,11},active ? _panel : _dark);
		if (active) box({x,y,2,11},_accent);
		text(x+4,y+1,split-x-6,(edit ? "* " : "")+f.key,active || edit ? _accent : _white);
		text(split,y+1,_w-split-5,edit ? *edit : f.value.empty() ? "-" : f.value,edit ? _accent : f.value.empty() ? _muted : _white);
		_menuItems.push_back({{x,y,w,11},guard([this,key=f.key]{selectProperty(key);})});
	}
	if (e.visible.empty()) text(x+3,91,w-5,"No fields here. Choose All or search by key.",_muted);
	int y=_h-74;
	box({x,y,w,1},_panel);
	if (auto f=selected(e))
	{
		text(x,y+3,w,e.key+"    /    "+(f->source.empty() ? (f->value.empty() ? "Not set" : "Engine") : f->source),_accent);
		text(x,y+14,w,"Original   "+(f->value.empty() ? "-" : f->value),_muted);
		field(x,y+26,w-135,e.value);
		if (f->kind==Kind::Toggle || f->kind==Kind::Integer)
		{
			add(_w-137,y+26,26,f->kind==Kind::Toggle ? "false" : "-",[this]{applyProperty(-1);});
			add(_w-109,y+26,26,f->kind==Kind::Toggle ? "true" : "+",[this]{applyProperty(1);});
		}
		add(_w-81,y+26,32,"Set",[this]{applyProperty();},pendingProperty());
		add(_w-47,y+26,43,"Reset",[this]{applyProperty(0,true);});
		text(x,y+40,w,hint(*f,e.value),_white,true);
	}
	else
	{
		text(x,y+7,w,"Select a property to edit it. Search checks all groups.",_white);
		text(x,y+21,w,"Used shows the loaded rules. A dash means no explicit value.",_muted);
		text(x,y+35,w,"Enter sets a value. Write .rul exports all staged items.",_muted);
	}
	box({0,_h-13,_w,13},_dark);
	text(5,_h-11,_w-10,_message.empty() ? "Original files stay intact    * Staged edit    Ctrl / Cmd S saves the workspace" : _message,_accent);
}
}
