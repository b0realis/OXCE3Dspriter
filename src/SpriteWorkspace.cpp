// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteViewer.h"
#include "../Engine/Game.h"
#include "../Engine/Palette.h"
#include "../Mod/Mod.h"
#include <stdexcept>

namespace OpenXcom::SpriteStudio
{
using std::to_string;
using Error = std::runtime_error;
namespace
{
int number(const std::string &value)
{
	if (value.empty() || value.size()>8 || value.find_first_not_of("0123456789")!=std::string::npos)
		throw Error("Enter a non-negative number");
	return std::stoi(value);
}
}

Colors SpriteViewer::gameColors() const
{
	auto it = _tints.find(_paletteIndex);
	if (it!=_tints.end()) return it->second;
	Colors colors{};
	if (auto *pal = _game->getMod()->getPalette(_palettes[_paletteIndex],false))
		std::copy_n(pal->getColors(),256,colors.begin());
	else for (int i=0; i<256; ++i) colors[i]={Uint8(i),Uint8(i),Uint8(i),0};
	return colors;
}

void SpriteViewer::switchTo(const Key &id)
{
	int index = id.view==View::Inventory ? _library.inventoryRow(id.sheet) :
		id.view==View::Sheets ? _library.sheetRow(id.sheet) : id.row;
	if (index<0 || index>=int(_library.entries(id.view).size())) throw Error("Source unavailable");
	_largeOnly=false;
	_linkedUnit.reset();
	_view=id.view;
	auto &doc=_library.document();
	if (_view==View::Loose && doc.kind==Document::Hand)
	{
		handModel();
		auto &hands=_library.entries(View::Hands);
		for (int i=0;i<int(hands.size());++i)
			if (hands[i].name==doc.handName) { _hand=i; break; }
		if (!hands.empty()) bindHand(_hand);
	}
	if (actorView(_view))
	{
		_selection={id.pose,index,id.gun,id.fps,id.left};
		_scene=id.fps ? Scene::FPS : Scene::Classic;
	}
	else _scene=Scene::Pixels;
	_tool=Art;
	_filter.clear();
	_find=_info=false;
	auto ink=_ink;
	palette(0);
	_ink=ink;
	State::init();
	filter(index,id.frame,id.tick);
	show(Panel::Closed);
}

void SpriteViewer::loose()
{
	Key k;
	k.view=View::Loose;
	switchTo(k);
}

void SpriteViewer::chooseFolder(fs::path dir)
{
	std::vector<fs::path> result;
	for (const auto &it : fs::directory_iterator(dir,fs::directory_options::skip_permission_denied))
	{
		auto ext=it.path().extension().u8string();
		for (char &c : ext) c=searchChar(c);
		if (it.path().filename().u8string().front()=='.') continue;
		std::error_code ec;
		if (it.is_directory(ec) || ext==".PNG" || ext==".GIF" || ext==".SPRITER") result.push_back(it.path());
	}
	std::sort(result.begin(),result.end());
	_folder=dir;
	_files=std::move(result);
	_scroll=0;
	_path.clear();
	_field=nullptr;
}

// Replacing a session discards the same work as closing the editor.
bool SpriteViewer::hasWork() const
{
	return !_terrain.changes.empty() || !_items.changes.empty() || _library.document().fits() || !_library.deathOverrides().empty()
		|| !_edits.empty() || !_shapes.empty() || !_tints.empty();
}

void SpriteViewer::openPath()
{
	auto path=_folder / fs::u8path(_path);
	if (fs::is_directory(path)) { chooseFolder(path); _replace=false; return; }
	if (!fs::is_regular_file(path)) throw Error("Choose a PNG, GIF or session.spriter");
	auto ext=path.extension().u8string();
	for (char &c : ext) c=searchChar(c);
	if (ext==".SPRITER")
	{
		if (!_replace && hasWork())
		{
			_replace=true;
			throw Error("Replace this session? Click Open again to discard current edits.");
		}
		auto s=readSession(path,_library,_palettes);
		checkItems(s.items,*_game->getMod(),false);
		for (const auto &[id,pixels]:s.edits)
			if (id.view==View::Inventory && !_game->getMod()->getItem(id.sheet) && !s.items.count(id.sheet))
				throw Error("Missing inventory item "+id.sheet);
		_library.open(std::move(s.document));
		_items={};
		_items.changes=std::move(s.items);
		_terrain=TerrainEditor();
		_terrain.changes=std::move(s.terrain);
		_grid=s.grid;
		_slotGrid=s.slotGrid;
		_gridDirty=true;
		_gridOptions=false;
		syncInventory();
		_library.setDeathOverrides(std::move(s.death));
		if (s.model>=0) _selection.model=s.model;
		_sheet=std::move(s.target);
		_firstCell=std::move(s.first);
		_edits=std::move(s.edits);
		_shapes=std::move(s.shapes);
		_tints=std::move(s.tints);
		_paletteIndex=s.palette;
		_pixelHistory={};
		_history={};
		_returnPose.reset();
		_parts.reset();
		_looseBackup=false;
		_useImage=s.embedded;
		if (_library.document().fits()) loose();
		else if (!_edits.empty()) switchTo(_edits.begin()->first);
		else if (!_items.changes.empty())
		{
			switchTo(Key{});
			openItems();
			selectItem(_items.changes.begin()->first);
			_items.editedOnly=true;
			_items.first=0;
			_items.group="Edits";
		}
		else switchTo(Key{});
		_message="Session restored   J cycles edited frames";
		return;
	}
	auto colors=gameColors();
	Document doc;
	static_cast<Image &>(doc)=readImage(path.u8string(),_convert ? &colors : nullptr);
	doc.path=path.u8string();
	_pending=std::move(doc);
	_template=-1;
	_cw=to_string(_pending.w);
	_ch=to_string(_pending.h);
	if (_pending.w==512 && _pending.h%32==0 && _pending.h%40!=0) { _cw="64"; _ch="32"; }
	else if (_pending.w%32==0 && _pending.h%40==0) { _cw="32"; _ch="40"; }
	if (_pending.w==256 && _pending.h==40 && (_view==View::Hands || _selection.gun>=0))
		_pending.kind=Document::Hand;
	_cols=to_string(_pending.w/number(_cw));
	_rows=to_string(_pending.h/number(_ch));
	show(Panel::Layout);
}

// Templates borrow the actual routine and frame count from the active mod.
// The last row is padded for editing, never applied beyond the live set.
void SpriteViewer::newSheet(int model, Document::Kind kind)
{
	_pending={};
	_template=model;
	_pending.kind=kind;
	_cw="32"; _ch="40"; _cols="8"; _rows=kind==Document::Four ? "4" : "1";
	if (model>=0)
	{
		auto p=_library.read(View::Frames,model,0,0);
		if (!p.count) throw Error("No frames in model");
		if (p.width && p.height) { _cw=to_string(p.width); _ch=to_string(p.height); }
		_rows=to_string((p.count+7)/8);
	}
	show(Panel::Layout);
}

void SpriteViewer::acceptImage()
{
	if (!_replace && _library.document().fits())
	{
		_replace=true;
		throw Error("Replace open document? Click Accept again to discard its edits.");
	}
	auto &doc=_pending;
	doc.cellW=number(_cw);
	doc.cellH=number(_ch);
	if (doc.path.empty())
	{
		long long w=1LL*number(_cols)*doc.cellW, h=1LL*number(_rows)*doc.cellH;
		if (w<=0 || h<=0 || w>65535 || h>65535 || w*h>32000000) throw Error("Choose smaller dimensions");
		doc.w=int(w); doc.h=int(h);
		doc.colors=gameColors();
		doc.pixels.assign(doc.w*doc.h,0);
	}
	if (!doc.fits()) throw Error("Use whole cells and at most 32768 frames");
	if (doc.kind!=Document::Grid && (doc.cellW!=32 || doc.cellH!=40 ||
		doc.columns()!=8 || doc.count()!=(doc.kind==Document::Hand ? 8 : 32)))
		throw Error("Use 8 columns of 32 x 40 cells for this layout");
	doc.sourceZero=doc.transparent;
	doc.useZero();
	if (_library.document().fits())
	{
		for (auto it=_edits.begin(); it!=_edits.end(); )
			if (it->first.view==View::Loose) it=_edits.erase(it); else ++it;
		_pixelHistory.forget(View::Loose);
	}
	if (_template>=0)
	{
		_selection.model=_template;
		_sheet=_library.entries(View::Unit)[_template].sheet;
		_firstCell="0";
	}
	else if (doc.kind==Document::Four)
	{
		_sheet="LARGE.PCK"; _firstCell="0";
	}
	else if (doc.cellW==64 && doc.cellH==32)
	{
		_sheet="FPS";
		_firstCell=to_string(_view==View::Atlas && row()>=0 && doc.count()<=8 ? row()*8 : 0);
	}
	else if (doc.kind==Document::Hand)
	{
		_sheet="HANDOB.PCK";
		const auto &hands=_library.entries(View::Hands);
		if (_view!=View::Hands && _selection.gun>=0)
		{
			auto gun=_library.entries(View::Guns).at(_selection.gun).gun;
			for (int i=0;i<int(hands.size());++i) if (hands[i].gun==gun) _hand=i;
		}
		if (!hands.empty()) doc.handName=hands.at(_hand).name;
		_firstCell=hands.empty() ? "0" : to_string(hands.at(_hand).first);
	}
	else if (row()>=0 && _view!=View::Loose && _view!=View::Atlas)
	{
		auto &e=_library.entries(_view)[row()];
		_sheet=e.sheet;
		_firstCell=to_string(raw() ? e.first+_frame : 0);
	}
	else { _sheet="NEWUNIT.PCK"; _firstCell="0"; }
	_library.open(std::move(doc));
	_pending={};
	_looseBackup=false;
	_useImage=true;
	loose();
	_message="Working copy   File for Save As or live preview";
}

void SpriteViewer::saveAll()
{
	auto dir=freshFolder("Session");
	saveSession(dir,{_edits,_shapes,_tints,_library.document(),_paletteIndex,_useImage,
		_sheet,_firstCell,_library.deathOverrides(),_selection.model,_items.changes,_grid,_slotGrid,_terrain.changes},_library,_palettes,gameColors());
	show(Panel::Closed);
	_message="Saved   SpriteExports/"+dir.filename().u8string()+"/session.spriter";
}

Document SpriteViewer::currentSheet(bool range)
{
	if (!_pic.count || row()<0) throw Error("Select a sprite first");
	if (_view==View::Loose)
	{
		Document doc=_library.document();
		doc.colors=_colors;
		for (const auto &[id,edit] : _edits) if (id.view==View::Loose) doc.put(id.frame,edit.pixels);
		return doc;
	}
	int first=raw() && range ? _start : 0;
	int count=!range ? 1 : raw() ? last()-first+1 : actorView(_view) ? _pic.steps : 8;
	if (count<=0 || count>32768) throw Error("Set a shorter range with B and N");
	Document doc;
	for (int i=0;i<count;++i)
	{
		auto id=range ? keyFor(actorView(_view) ? facing() : first+i,actorView(_view) ? i : 0) : key();
		auto p=_library.original(id);
		if (p.pixels.empty()) continue;
		if (!doc.w)
		{
			doc.cellW=p.width; doc.cellH=p.height;
			int cols=std::min(count,8), rows=(count+cols-1)/cols;
			if (p.pixels.size()>32000000u/(cols*rows)) throw Error("Set a shorter range with B and N");
			doc.w=cols*p.width; doc.h=rows*p.height;
			if (!doc.fits()) throw Error("Sheet too large");
			doc.colors=_colors;
			doc.pixels.resize(doc.w*doc.h);
		}
		if (p.width!=doc.cellW || p.height!=doc.cellH) throw Error("Mixed frame sizes");
		auto it=_edits.find(id);
		doc.put(i,it==_edits.end() ? p.pixels : it->second.pixels);
	}
	if (!doc.fits()) throw Error("No artwork in this range");
	return doc;
}

void SpriteViewer::saveAs()
{
	if (_path.empty()) throw Error("Enter a new filename");
	fs::path file=fs::u8path(_path);
	if (file.is_relative()) file=exports()/file;
	auto ext=file.extension().u8string();
	for (char &c : ext) c=searchChar(c);
	if (ext!=".GIF" && ext!=".PNG") throw Error("Choose .png or .gif");
	auto doc=currentSheet(true);
	// Undo the display-only swap for the artist's original palette.
	if (_view==View::Loose && _useImage && doc.sourceZero!=0)
	{
		doc.transparent=doc.sourceZero;
		doc.useZero();
		doc.transparent=doc.sourceZero;
	}
	writeNew(file,encodeImage(doc,ext==".GIF"));
	show(Panel::Closed);
	_message="Saved   "+file.u8string();
}

void SpriteViewer::targetSheet()
{
	if (_view==View::Loose) return;
	if (_view==View::Inventory) throw Error("Use Write .rul for independent equipment art");
	if (!raw() || row()<0) throw Error("Choose Frames, Sheets, Effects or a loose image");
	auto &entry=_library.entries(_view)[row()];
	_rawSheet=entry.sheet;
	_rawFirst=to_string(entry.first+_start);
}

void SpriteViewer::modCopy()
{
	const auto &sheet=_view==View::Loose ? _sheet : _rawSheet;
	if (sheet=="FPS") throw Error("Use Apply, then FPS art > Sheet for the atlas");
	if (terrainSheet(sheet))
	{
		if (_view!=View::Sheets || row()<0 || sheet!=key().sheet)
			throw Error("Apply the artwork in memory first, then export from Terrain in Sheets");
		auto where=exportTerrain(_library,sheet,_edits);
		show(Panel::Closed);
		_message="SpriteExports/"+where;
		return;
	}
	auto doc=currentSheet(true);
	int count=_view==View::Loose ? doc.count() : last()-_start+1;
	int start=number(_view==View::Loose ? _firstCell : _rawFirst);
	std::vector<int> chosen;
	if (_sparse || count!=doc.count())
	{
		for (int i=0;i<count;++i)
		{
			auto id=keyFor(_view==View::Loose ? i : _start+i,0);
			if (!_sparse || _edits.count(id)) chosen.push_back(i);
		}
		if (chosen.empty()) throw Error("No changed cells. Choose full sheet to export all.");
	}
	int row=_library.sheetRow(sheet);
	if (row>=0)
	{
		auto p=_library.read(View::Sheets,row,start,0);
		if (start>=p.count || start+(chosen.empty()?count:chosen.back()+1)>p.count || (p.width && (doc.cellW!=p.width || doc.cellH!=p.height)))
			throw Error("Target size or frame out of range");
	}
	doc.alpha.clear(); // OXCE uses only index zero for transparency.
	auto where=exportRules(_library,sheet,start,doc,chosen);
	show(Panel::Closed);
	_message="SpriteExports/"+where;
}

void SpriteViewer::applySheet()
{
	if (_view!=View::Loose) throw Error("Open a loose sheet first");
	int start=number(_firstCell);
	if (start>10000000) throw Error("Check first frame");
	auto &doc=_library.document();
	if (_sheet!="FPS" && _library.sheetRow(_sheet)<0) throw Error("Select an existing target for preview");
	_plan.clear();
	for (int i=0; i<doc.count(); ++i)
	{
		if (_sparse && !_edits.count(keyFor(i,0))) continue;
		Key id=_sheet=="FPS" ? Key::atlas(start+i) : Key::raw(_sheet,start+i);
		Picture p=_library.original(id);
		if (p.pixels.empty() || id.frame>=p.count || doc.cellW!=p.width || doc.cellH!=p.height)
			throw Error("Target empty or different size at "+to_string(start+i));
		Frame f=edited(keyFor(i,0),Frame{doc.cell(i),{}});
		if (!(edited(id,p)==f)) _plan.emplace(id,std::move(f));
	}
	applyPlan();
	if (doc.kind==Document::Hand && _sheet=="HANDOB.PCK" && _selection.gun<0)
	{
		command(HandObs);
		show(Panel::Closed);
		return;
	}
	Key k;
	k.view=View::Unit;
	k.row=_selection.model;
	k.frame=3;
	k.pose=_sheet=="HANDOB.PCK" ? Pose::Fire : Pose::Idle;
	k.gun=_selection.gun;
	k.left=_selection.left;
	k.fps=_sheet=="FPS";
	if (!k.fps && _sheet!="HANDOB.PCK")
	{
		auto &list=_library.entries(View::Unit);
		if (!list.empty() && list[k.row].sheet!=_sheet)
		{
			auto it=std::find_if(list.begin(),list.end(),[&](const auto &e) {return e.sheet==_sheet;});
			if (it==list.end()) { switchTo(Key::raw(_sheet,start)); return; }
			k.row=int(it-list.begin());
		}
	}
	if (_library.entries(View::Unit).empty()) switchTo(_sheet=="FPS" ? Key::atlas(start) : Key::raw(_sheet,start));
	else switchTo(k);
	_message="Applied in memory   File > Document returns to the sheet";
}
}
