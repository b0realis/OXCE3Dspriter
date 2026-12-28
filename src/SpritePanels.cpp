// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteViewer.h"
#include "../Engine/Action.h"
#include "../Engine/Options.h"
#include "../Engine/Surface.h"
#include <stdexcept>

namespace OpenXcom::SpriteStudio
{
using std::string;
using std::to_string;

void SpriteViewer::show(Panel menu)
{
	if (_parts && menu==Panel::Layers) returnToPose();
	pause();
	_peek=_find=_info=_pasting=_selecting=_replace=false;
	_menuItems.clear();
	_field=nullptr;
	_scroll=0;
	_message.clear();
	_plan.clear();
	_previews.clear();
	if (menu!=Panel::Layout) _pending={};
	if (menu==Panel::Open)
	{
		std::error_code ec;
		chooseFolder(fs::is_directory(_folder,ec) ? _folder : exports());
		_field=&_path;
	}
	if (menu==Panel::Save)
	{
		if (!_pic.count) throw std::runtime_error("Select a sprite first");
		_path=filename(true)+"-copy.png";
		_field=&_path;
	}
	if (menu==Panel::Mod && _view==View::Inventory) { openItems(); return; }
	if (menu==Panel::Mod)
	{
		targetSheet();
		auto &hands=_library.entries(View::Hands);
		_item=handView() && !hands.empty() ? hands.at(_hand).name : "";
		if (_view==View::Loose && handView() && _items.changes.count(_items.id)) _item=_items.id;
	}
	if (_layer>=int(_pic.layers.size())) _layer=0;
	if (menu==Panel::Layers && !_pic.layers.empty()) selectLayer(_layer);
	if (menu==Panel::Batch)
	{
		if (!_pic.count) throw std::runtime_error("Select a sprite first");
		_affected=0;
		_mx=_my=_brightness=_reviewStart=_activeCell=0;
		_fromRamp=_toRamp=-1;
		_batch=Batch::Shift;
		_offsets.clear();
		_individual=_allDirections=_allLayers=_flat=false;
		_source=facing();
		_target=(_source+1)%std::max(1,_pic.count);
	}
	_menu=menu;
}

void SpriteViewer::panelEvent(Action *action)
{
	if (_menu==Panel::Terrain) { terrainEvent(action); return; }
	if (_menu==Panel::Overview) { overviewEvent(action); return; }
	auto &e=*action->getDetails();
	if (e.type!=SDL_MOUSEBUTTONDOWN && e.type!=SDL_KEYDOWN) return;
	_message.clear();
	if (e.type==SDL_MOUSEBUTTONDOWN)
	{
		action->setMouseAction(e.button.x,e.button.y,0,0);
		int x=int(action->getAbsoluteXMouse()), y=int(action->getAbsoluteYMouse());
		_mouseX=x; _mouseY=y;
		if (_menu==Panel::Items && x<std::min(212,_w/3) && (e.button.button==SDL_BUTTON_WHEELUP || e.button.button==SDL_BUTTON_WHEELDOWN))
			_items.first+=e.button.button==SDL_BUTTON_WHEELUP ? -5 : 5;
		else if (e.button.button==SDL_BUTTON_WHEELUP) _scroll-=4;
		else if (e.button.button==SDL_BUTTON_WHEELDOWN) _scroll+=4;
		else if (e.button.button==SDL_BUTTON_LEFT)
			for (auto &item : _menuItems) if (item.rect.contains(x,y))
			{
				// Changing panels discards the old menu, including this item.
				auto run=item.run;
				run();
				break;
			}
	}
	else
	{
		auto key=e.key.keysym;
		if (_menu==Panel::Items) itemKey(key);
		else if (key.sym==SDLK_ESCAPE) show(Panel::Closed);
		else if (key.sym==SDLK_RETURN || key.sym==SDLK_KP_ENTER)
		{
			if (_menu==Panel::Open) openPath();
			else if (_menu==Panel::Layout) acceptImage();
			else if (_menu==Panel::Save) saveAs();
			else if (_menu==Panel::Batch) planBatch();
		}
		else if (key.sym==SDLK_UP) --_scroll;
		else if (key.sym==SDLK_DOWN) ++_scroll;
		else if (_field)
		{
			_replace=false;
			if (key.sym==SDLK_DELETE || (key.sym==SDLK_a && key.mod&(KMOD_CTRL|KMOD_META))) _field->clear();
			else if (key.sym==SDLK_BACKSPACE && !_field->empty())
			{
				size_t n=_field->size()-1;
				while (n && ((*_field)[n]&0xc0)==0x80) --n;
				_field->resize(n);
			}
			else if (key.unicode>=32 && key.unicode<127 && _field->size()<1024)
				_field->push_back(char(key.unicode));
		}
	}
	draw();
}

void SpriteViewer::drawFilmstrip(int x,int y,int width)
{
	int size=width/8;
	for (int n=0; n<int(_previews.size()); ++n)
	{
		const auto &p=_previews[n];
		int left=x+size*n, cx=left+size/2, bottom=y+44;
		box({left,y,size-1,54},_dark);
		double z=std::min(double(size-3)/p.width,48.0/p.height);
		int foot=p.feetY<0 ? p.height-1 : p.feetY;
		int top=bottom-int(z*foot);
		for (int j=0; j<54; ++j) for (int i=0; i<size-1; ++i)
		{
			int u=int(std::floor((left+i-cx)/z+p.width/2.0)),v=int(std::floor((y+j-top)/z));
			if (u>=0 && v>=0 && u<p.width && v<p.height && p.pixels[v*p.width+u])
				_page->setPixel(left+i,y+j,p.pixels[v*p.width+u]);
		}
		for (int i=0; i<size-1; i+=3) _page->setPixel(left+i,bottom,_accent);
		for (int j=0; j<54; j+=4) _page->setPixel(cx,y+j,_muted);
		auto source=_previewFrames[n];
		int slot=n+_reviewStart;
		if (_individual && _activeSource==source) box({left,y,size-1,1},_accent);
		_menuItems.push_back({{left,y,size,54},[this,slot,source]{_activeCell=slot; _activeSource=source; _individual=true;}});
	}
}

void SpriteViewer::drawPanel()
{
	_buttons.clear();
	_menuItems.clear();
	if (_menu==Panel::Items) { drawItems(); return; }
	if (_menu==Panel::Terrain) { drawTerrain(); return; }
	if (_menu==Panel::Overview) { drawOverview(); return; }
	int w=std::min(552,_w-24), x=(_w-w)/2, y=std::max(4,(_h-288)/2);
	box({0,0,_w,_h},_paper);
	box({x-5,y-3,w+10,18},_dark);
	static const char *names[]={"","Workspace","Open image or session","Sheet layout","Save a copy",
		"Replacement art","Edit pixels","Source layers","Sequence tools","Colour mapping"};
	auto line=[&](int v,const string &label,Uint8 color,int u=0,int width=0){
		text(x+u,y+v,width ? width : w-u,label,color);
	};
	auto add=[&](int u,int v,int width,const string &label,std::function<void()> run,bool active=false){
		button(x+u,y+v,width,ActionButton,label,active);
		_menuItems.push_back({{x+u,y+v,width,11},std::move(run)});
	};
	auto field=[&](int u,int v,int width,string &value){
		string label=value+(_field==&value ? "_" : "");
		if (int(label.size())>width/5)
		{
			size_t pos=label.size()-width/5;
			while (pos<label.size() && (label[pos]&0xc0)==0x80) ++pos;
			label="..."+label.substr(pos);
		}
		add(u,v,width,label,[this,p=&value]{_field=p;},_field==&value);
	};
	auto go=[&](int u,int v,int width,const string &label,Panel panel){
		add(u,v,width,label,[this,panel]{show(panel);});
	};
	line(2,names[int(_menu)],_accent);
	go(w-68,1,68,"Back  Esc",Panel::Closed);
	const auto &doc=_library.document();
	bool looseView=_view==View::Loose;
	switch (_menu)
	{
	case Panel::Terrain: case Panel::Items: case Panel::Overview: break;
	case Panel::Files:
		line(25,"Artwork",_accent);
		go(0,39,103,"Open   Ctrl O",Panel::Open);
		add(107,39,103,"New   Ctrl N",[this]{newSheet();});
		if (doc.fits())
		{
			add(214,39,103,"Document",[this]{loose();});
			if (!doc.path.empty()) add(321,39,103,"Reload",[this]{
				auto &d=_library.document();
				_path=d.path;
				openPath();
				_cw=to_string(d.cellW); _ch=to_string(d.cellH);
				_pending.kind=d.kind;
			});
		}
		line(65,"Blank template from a loaded drawing routine",_accent);
		if (!_library.entries(View::Unit).empty()) add(0,79,103,"Selected unit",[this]{newSheet(_selection.model);});
		for (int i=0;i<3;++i)
		{
			const int routines[]={0,13,2};
			const char *labels[]={"Soldier","Aquanaut","Tank"};
			int model=-1;
			const auto &units=_library.entries(View::Unit);
			for (int j=0;j<int(units.size());++j)
				if (_library.routine(j)==routines[i])
				{
					if (model<0) model=j;
					if (units[j].sheet=="XCOM_0.PCK" || units[j].sheet=="TDXCOM_0.PCK" || units[j].sheet=="TANKS.PCK")
					{
						model=j;
						break;
					}
				}
			if (model>=0) add((i+1)*107,79,103,labels[i],[this,model]{newSheet(model);});
		}
		add(0,93,103,"New HandOb",[this]{command(NewHand);});
		add(107,93,103,"New 2x2",[this]{command(NewFour);});
		add(214,93,103,"Backup",[this]{show(Panel::Closed); protect();});
		add(321,93,103,"Info",[this]{show(Panel::Closed); command(Info);});
		line(107,"Output   Original files stay untouched",_accent);
		go(0,121,103,"Save As",Panel::Save);
		if (raw()) go(107,121,103,"Mod / Apply",Panel::Mod);
		add(214,121,103,"Save All",[this]{saveAll();});
		go(321,121,103,"Palette",Panel::Palette);
		line(151,"Save All   "+to_string(_edits.size())+" frames   "+to_string(_shapes.size())+" armour edits   "+
			to_string(_tints.size())+" palettes"+(doc.fits() ? "   + document" : ""),_white);
		line(166,"Open session.spriter to resume with the same profile.",_muted);
		line(190,"Output folder",_accent);
		line(204,exports().u8string(),_white);
		{
			const bool full=Options::fullscreen;
			const Size current{Options::displayWidth,Options::displayHeight};
			auto label=[](Size s){ return to_string(s.w)+"x"+to_string(s.h); };
			line(220,"Display   "+label(current),_accent);
			add(128,219,95,"Fit screen   F10",[this]{fitDisplay();});
			add(227,219,108,full ? "Window   F11" : "Fullscreen   F11",[this]{toggleFullscreen();},full);
			int i=0;
			for (Size size:WindowSizes)
			{
				if (!(size==fitted(size))) continue;
				add(i%5*(w/5),232+i/5*13,w/5-3,label(size),[this,size]{setDisplay(size,false);},!full && size==current);
				++i;
			}
		}
		break;
	case Panel::Open:
		line(22,_folder.u8string(),_muted);
		field(0,37,w-74,_path);
		add(w-70,37,70,"Open",[this]{openPath();});
		add(0,52,54,"Up",[this]{chooseFolder(_folder.parent_path());});
		add(58,52,92,"SpriteExports",[this]{chooseFolder(exports());});
		add(154,52,128,_convert ? "Convert RGB" : "Indexed only",[this]{_convert=!_convert;},_convert);
		line(53,"Wheel to scroll",_muted,302);
		_scroll=std::clamp(_scroll,0,std::max(0,int(_files.size())-14));
		for (int i=_scroll; i<std::min(_scroll+14,int(_files.size())); ++i)
		{
			auto &file=_files[i];
			string name=file.filename().u8string();
			std::error_code ec;
			add(0,70+13*(i-_scroll),w,(fs::is_directory(file,ec) ? "+  " : "")+name,[this,i]{
				_path=_files[i].filename().u8string();
				_replace=false;
				_field=&_path;
				if (fs::is_directory(_files[i])) openPath();
			},_path==name);
		}
		break;
	case Panel::Layout:
	{
		bool blank=_pending.path.empty();
		line(26,blank ? "New indexed sheet    Palette   "+_palettes[_paletteIndex] :
			to_string(_pending.w)+" x "+to_string(_pending.h)+"    "+_pending.path,_white);
		auto preset=[&](int col,string name,int a,int b){
			add(col*110,48,107,name,[this,a,b,col]{
				_cw=to_string(a); _ch=to_string(b);
				_template=-1;
				_pending.kind=col==1 ? Document::Hand : Document::Grid;
				if (_pending.path.empty()) { _cols=col==3 ? "1" : "8"; _rows="1"; }
			});
		};
		preset(0,"Unit   32 x 40",32,40);
		preset(1,"Weapon strip",32,40);
		preset(2,"FPS   64 x 32",64,32);
		preset(3,"Single",blank ? 32 : _pending.w,blank ? 40 : _pending.h);
		line(77,"Cell width",_muted);
		line(77,"Cell height",_muted,110);
		field(0,91,104,_cw); field(110,91,104,_ch);
		if (blank)
		{
			line(77,"Columns",_muted,220); line(77,"Rows",_muted,330);
			field(220,91,104,_cols); field(330,91,104,_rows);
		}
		if (_pending.kind!=Document::Grid) line(117,_pending.kind==Document::Hand ?
			"HandOb   8 directions" : "2x2 body   4 rows x 8 directions",_accent);
		else if (_template>=0) line(117,"Routine "+to_string(_library.routine(_template))+"   "+_library.entries(View::Unit).at(_template).sheet,_accent);
		if (!_pending.alpha.empty()) line(134,"Extra alpha preserved in PNG. Only index 0 is transparent in game.",_accent);
		else if (_pending.transparent!=0) line(134,_pending.transparent<0 ?
			"No alpha. Index 0 becomes transparent in preview." : "Transparent index "+to_string(_pending.transparent)+" will swap with index 0.",_accent);
		if (!blank && _pending.w==256 && _pending.h==160)
			add(0,191,146,"Use as 2x2 body",[this]{_pending.kind=Document::Four;_cw="32";_ch="40";},_pending.kind==Document::Four);
		line(155,"Click a value to edit. Delete clears the field. Enter accepts.",_muted);
		if (doc.fits()) line(177,"Accept replaces the open document. Use Save All to keep a copy.",_white);
		add(0,204,120,_replace ? "Replace document" : "Accept",[this]{acceptImage();},true);
		add(126,204,126,_replace ? "Replace + overview" : "Accept + overview",[this]{acceptImage();openOverview();});
		break;
	}
	case Panel::Save:
		line(26,"New filename or absolute path   Delete clears the field",_muted);
		field(0,43,w,_path);
		for (string ext : {".png",".gif"})
			add(ext==".png" ? 0 : 110,64,106,ext,[this,ext]{_path=fs::u8path(_path).replace_extension(ext).u8string();});
		line(96,looseView ? "Preserves every cell, empty slots and the original column layout." :
			actorView(_view) ? "Flat preview of the current pose. Use Layers to edit its source." :
			raw() ? "Selected B to N range." : "Eight directions of the current atlas row.",_white);
		line(111,"Uses the displayed palette. GIF is a static sheet.",_muted);
		line(138,"Destination",_accent);
		text(x,y+154,w,(exports()/fs::u8path(_path)).u8string(),_white,true);
		add(0,211,95,"Save As",[this]{saveAs();},true);
		break;
	case Panel::Mod:
		if (looseView && doc.kind==Document::Four)
		{
			line(25,"Four-tile body   8 directions   Idle",_accent);
			line(47,"Pick a unit in 2x2, then return via File > Document.",_white);
			line(64,"Spriter resolves the hull frames. Turrets and engines stay separate.",_white);
			add(0,90,134,_sparse ? "Changed cells only" : "Full sheet",[this]{_sparse=!_sparse;},_sparse);
			line(111,"Shared cells may affect other poses. Conflicting writes are blocked.",_muted);
			auto &units=_library.entries(View::Unit);
			if (!units.empty() && _library.large(_selection.model))
			{
				line(135,"Target   "+units.at(_selection.model).name,_accent);
				add(0,157,120,"Apply in memory",[this]{applyRig();});
			}
			line(184,"Use Sheets to export changed cells at their original indices.",_white);
			add(0,205,120,"Export 4 tiles",[this]{saveRig();show(Panel::Closed);});
			break;
		}
		if (!looseView && (terrainSheet(_rawSheet) || singleImage(_rawSheet)))
		{
			bool terrain=terrainSheet(_rawSheet);
			line(25,_rawSheet,_accent);
			line(48,terrain ? "Export the entire PCK and TAB together, including unchanged frames." :
				"Export this picture as an indexed PNG with a single-image rule.",_white);
			line(67,terrain ? "The map still uses the original MCD. Indices 254 and 255 are reserved." :
				"The replacement uses the same dimensions and resource name.",_white);
			line(88,"A new folder in SpriteExports keeps the original files intact.",_muted);
			add(0,116,132,terrain ? "Export PCK + TAB" : "Export image mod",[this]{modCopy();},true);
			break;
		}
		line(25,"Target sprite set",_muted);
		line(25,"First absolute frame",_muted,w-153);
		field(0,40,w-160,looseView ? _sheet : _rawSheet);
		field(w-153,40,153,looseView ? _firstCell : _rawFirst);
		if (looseView)
		{
			if (_selection.gun>=0) add(0,58,108,"Equipped weapon",[this]{
				_sheet="HANDOB.PCK"; _firstCell=to_string(_library.weaponStart(_selection.gun));
			});
			if (!_library.entries(View::Unit).empty()) add(112,58,108,"Selected unit",[this]{
				_sheet=_library.entries(View::Unit).at(_selection.model).sheet; _firstCell="0";
			});
			add(224,58,108,"FPS atlas",[this]{_sheet="FPS"; _firstCell="0";});
		}
		add(0,90,134,_sparse ? "Changed cells only" : "Full sheet",[this]{_sparse=!_sparse;},_sparse);
		line(110,_sparse ? "Numbered PNGs protect unedited neighbours." : "Full replacement includes transparent cells and padding.",_white);
		if (!doc.alpha.empty() && looseView) line(121,"Game export uses only index zero for transparency.",_accent);
		line(135,"Apply updates the session only. Inspect the result in Units or Guns.",_muted);
		line(151,"Export writes Sprites.rul plus indexed PNGs under SpriteExports.",_muted);
		line(167,"Private frames belong to the owning mod. FPS mappings stay separate.",_muted);
		if (handView())
		{
			line(220,"New strip   Assign a private set of 8 frames to this item",_accent);
			field(0,236,w-137,_item);
			add(w-132,236,132,"Register new strip",[this]{exportHand();});
		}
		if (looseView) add(0,192,111,"Apply in memory",[this]{applySheet();});
		if (!looseView || _sheet!="FPS") add(115,192,111,"Export mod",[this]{modCopy();});
		break;
	case Panel::Tools:
	{
		line(25,"Select    Drag inside to move    Esc clears the selection",_accent);
		const char *labels[]={"Box   S","Colour","Connected","Lasso"};
		for (int i=0;i<4;i++) add(110*i,43,106,labels[i],[this,i]{selectTool(Pick(i));},_tool==Choose && int(_pick)==i);
		line(68,_area ? "Apply to selected pixels" : "No selection. Actions affect the whole frame.",_white);
		const char *ops[]={"Cut","Copy","Paste","Clear","Fill with ink","Mirror","Flip"};
		for (int i=0;i<7;++i) add(110*(i%4),86+16*(i/4),106,ops[i],[this,i]{region(Op(i));});
		add(330,102,106,"Deselect",[this]{_area={}; _tool=Art; show(Panel::Closed);});
		add(0,131,126,"Copy system PNG",[this]{region(Op::Copy,0,0,true);});
		add(130,131,126,"Paste system PNG",[this]{region(Op::Paste,0,0,true);});
		line(152,"Ctrl C / V uses indexed pixels. Hold Shift for the system clipboard.",_muted);
		go(0,183,106,"Palette",Panel::Palette);
		go(110,183,106,"Sequence   M",Panel::Batch);
		go(220,183,106,"Layers   L",Panel::Layers);
		if (_returnPose) add(330,183,106,"Return   R",[this]{returnToPose();});
		break;
	}
	case Panel::Layers:
	{
		if (!actorView(_view) || row()<0 || _library.entries(View::Unit).empty())
		{
			line(33,"Choose Units or Guns to inspect a pose.",_white);
			if (_returnPose) add(0,56,110,"Return   R",[this]{returnToPose();});
			break;
		}
		line(22,"Back to front    Ctrl + click a visible pixel to isolate its source",_muted);
		add(0,38,103,_selection.left ? "Left hand" : "Right hand",[this]{
			_selection.left=!_selection.left; load(); show(Panel::Layers);
		});
		auto death=_library.deathFrames(_selection.model);
		line(39,"Death frames   "+to_string(death),_white,123);
		for (int d : {-1,1}) add(d<0?235:256,38,20,d<0?"-":"+",[this,death,d]{
			int count=std::clamp(death+d,1,64);
			for (const auto &[id,f] : _edits)
				if (id.view==View::Unit && id.row==_selection.model && id.pose==Pose::Death && id.tick>=count)
					throw std::runtime_error("Reset edits to later death frames first.");
			_library.deathFrames(_selection.model,count); load(); show(Panel::Layers);
		});
		if (!_pic.shape.loft.empty()) add(290,38,126,"Height / Classic",[this]{show(Panel::Closed); command(ClassicBox);});
		if (_pic.layers.empty())
		{
			line(69,"Preview only. No raw cells resolved for this pose.",_white);
			text(x,y+88,w,_pic.details,_accent,true);
			break;
		}
		_scroll=std::clamp(_scroll,0,std::max(0,int(_pic.layers.size())-10));
		for (int i=_scroll; i<std::min(_scroll+10,int(_pic.layers.size())); ++i)
		{
			const auto &part=_pic.layers[i];
			string sheet=part.id.view==View::Atlas ? "FPS "+to_string(part.id.row) : part.id.sheet;
			add(0,60+13*(i-_scroll),w-145,part.name+"   "+sheet+"  #"+to_string(part.id.frame)+
				"   @ "+to_string(part.x)+","+to_string(part.y),[this,i]{selectLayer(i);},i==_layer);
		}
		if (_solo.width && _solo.height)
		{
			int z=std::max(1,std::min(132/_solo.width,121/_solo.height));
			for (int j=0; j<std::min(121,_solo.height*z); ++j) for (int i=0; i<std::min(132,_solo.width*z); ++i)
				if (auto c=_solo.pixels[(j/z)*_solo.width+i/z]) _page->setPixel(x+w-135+i,y+60+j,c);
		}
		line(193,_solo.source,_white);
		line(206,_solo.details,_accent);
		line(220,_edits.count(key()) ? "Flat edit hides source changes here. Reset the pose to reveal them." :
			"Script colours and transforms are preview only. Edit the raw cell.",_muted);
		const int cell=w/5;
		add(0,240,cell-3,"Isolate",[this]{show(Panel::Closed); _layerOnly=true; _area={};});
		add(cell,240,cell-3,"Edit source",[this]{editLayer();});
		add(2*cell,240,cell-3,"Count uses",[this]{previewUses();});
		go(3*cell,240,cell-3,"Sequence",Panel::Batch);
		if (_pic.layers[_layer].id.view==View::Sheets)
			add(4*cell,240,cell-3,"Edit parts",[this]{openParts(_layer);},true);
		break;
	}
	case Panel::Palette:
	{
		if (!_pasting && !looseView)
		{
			line(26,"Open a document to compare its palette with the active game palette.",_white);
			go(0,50,112,"Open",Panel::Open);
			break;
		}
		auto &image=_pasting ? _clipboard : static_cast<const Image &>(doc);
		auto dest=_pasting ? _colors : gameColors();
		const auto mapped=matchPalette(image.colors,dest);
		auto display=_fallback ? gameColors() : _colors;
		auto available=matchPalette(dest,display);
		auto embedded=matchPalette(image.colors,display);
		line(25,_pasting ? "Clipboard" : "Embedded",_accent);
		line(25,_pasting ? "Current" : _palettes[_paletteIndex],_accent,135);
		int approx=0,changed=0;
		auto rgb=[](SDL_Color c){return to_string(c.r)+" "+to_string(c.g)+" "+to_string(c.b);};
		for (int i=0;i<256;++i)
		{
			box({x+7*(i%16),y+42+7*(i/16),6,6},embedded[i]);
			box({x+135+7*(i%16),y+42+7*(i/16),6,6},available[i]);
			if (rgb(image.colors[i])!=rgb(dest[mapped[i]]) && i) ++approx;
			if (mapped[i]!=i) ++changed;
		}
		_menuItems.push_back({{x,y+42,112,112},[this,x,y]{
			_ink=Uint8((_mouseX-x)/7+16*((_mouseY-y-42)/7));
		}});
		line(45,"Index   "+to_string(_ink)+"   to   "+to_string(mapped[_ink]),_white,266);
		line(62,"Source   "+rgb(image.colors[_ink]),_white,266);
		line(76,"Target   "+rgb(dest[mapped[_ink]]),_white,266);
		line(96,to_string(changed)+" entries move",_accent,266);
		line(110,to_string(approx)+" inexact RGB matches",_accent,266);
		line(128,"Zero stays transparent",_muted,266);
		line(164,_fallback ? "Low contrast. Game palette used for preview. Save As keeps embedded colours." :
			"Swatches approximate the current display. Click a source colour for exact RGB.",_muted);
		if (_pasting)
		{
			for (int i : {0,1}) add(i*145,196,141,i ? "Paste nearest RGB" : "Paste indices",[this,i]{
				_matchPaste=i; region(Op::Paste);
			});
		}
		else
		{
			for (int i : {0,1}) add(i*126,192,122,i ? "View game" : "View embedded",[this,i]{
				_useImage=!i; palette(0); State::init();
			},_useImage==!i);
			add(252,192,122,"Preview remap",[this]{show(Panel::Batch); _batch=Batch::Remap; planBatch();});
			line(216,"View changes display and output palette. Remap changes indices on Apply.",_white);
		}
		break;
	}
	case Panel::Batch:
	{
		bool actor=actorView(_view);
		const char *names[]={"Align","Clone","Mirror","Swap arms","Remap","Ramp"};
		for (int i=0;i<6;++i)
		{
			if ((i==3 && !actor) || (i==4 && !looseView)) continue;
			add(i*74,23,71,names[i],[this,i]{
				_batch=Batch(i); _reviewStart=0; _plan.clear(); _previews.clear();
			},i==int(_batch));
		}
		auto change=[this]{_offsets.clear(); _plan.clear(); _previews.clear(); _reviewStart=0; _individual=false;};
		if (actor)
		{
			add(0,41,134,_flat ? "Flat preview" : _allLayers ? "All layers" :
				_pic.layers.empty() ? "No layer" : _pic.layers.at(_layer).name,[this,change]{
					if (_flat) _flat=false;
					else if (_allLayers) { _allLayers=false; _flat=true; }
					else _allLayers=true;
					change();
				});
			add(138,41,109,_allDirections ? "8 directions" : "One direction",[this,change]{_allDirections=!_allDirections;change();});
			go(251,41,89,"Pick layer",Panel::Layers);
			line(42,poses[int(key().pose)],_accent,349);
		}
		else line(42,raw() ? "Range   "+to_string(_start)+" to "+to_string(last())+"     Set with B and N" :
			"Current FPS row   All eight directions",_white);
		auto step=[&](int u,string label,int &value,int lo,int hi){
			line(64,label+"  "+(value==-1 && lo==-1 ? "*" : to_string(value)),_white,u);
			for (int d : {-1,1}) add(u+(d<0?81:102),63,20,d<0?"-":"+",[this,v=&value,lo,hi,d]{
				*v=std::clamp(*v+d*((hi>100 && SDL_GetModState()&KMOD_SHIFT) ? 10 : 1),lo,hi);
				_plan.clear();
				if (_batch==Batch::Shift && _affected && _affected<=128) planBatch();
				else _previews.clear();
			});
		};
		if (_batch==Batch::Shift)
		{
			int &a=_individual ? _offsets.try_emplace(_activeSource,_mx,_my).first->second.first : _mx;
			int &b=_individual ? _offsets.at(_activeSource).second : _my;
			step(0,"X",a,-256,256); step(133,"Y",b,-256,256);
			add(284,63,138,_individual ? "Slot "+to_string(_activeCell)+" / All" : "Reset offsets",[this]{
				if (_individual) _individual=false;
				else { _offsets.clear(); _mx=_my=0; _plan.clear(); _previews.clear(); }
			});
		}
		else if (_batch==Batch::Ramp)
		{
			step(0,"From",_fromRamp,-1,15); step(140,"To",_toRamp,-1,15); step(280,"Shade",_brightness,-15,15);
		}
		else if (_batch==Batch::Mirror || _batch==Batch::Clone)
		{
			step(0,"Source",_source,0,_pic.count-1); step(136,"Target",_target,0,_pic.count-1);
			line(64,"Check asymmetric equipment",_accent,265);
		}
		else line(64,_batch==Batch::Swap ? "Exchange right and left arm source cells." : "Embedded to game palette. Check colours before applying.",_white);
		if (!_previews.empty())
		{
			drawFilmstrip(x,y+88,w);
			line(151,to_string(_affected)+" uses    "+to_string(_plan.size())+" changed cells    "+
				to_string(_clipped)+" clipped    Strip starts at "+to_string(_reviewStart),_clipped ? _accent : _white);
			for (int d : {-8,8}) if (_reviewStart+d>=0 && _reviewStart+d<_affected)
				add(d<0?0:80,169,76,d<0?"Previous":"Next",[this,d]{_reviewStart+=d; planBatch();});
		}
		line(187,_batch==Batch::Shift ? "Click a preview to nudge that slot. Dotted lines mark centre and ground." :
			_batch==Batch::Ramp ? "* means all source ramps or keep original destination. Negative shade brightens." :
			"Each shared source changes once. Review equipment before applying.",_muted);
		line(203,"Apply is one undo step. Clipping blocks the operation.",_muted);
		add(0,227,104,"Preview",[this]{planBatch();});
		if (!_plan.empty() && !_clipped) add(109,227,104,"Apply",[this]{
			auto id=_plan.begin()->first;
			if (_plan.count(key())) id=key();
			int count=int(_plan.size());
			applyPlan();
			if (_batch==Batch::Remap) _useImage=false;
			if (actorView(_view) && id.view!=View::Unit) { _returnPose=key(); _returnScene=_scene; _returnLarge=_largeOnly; }
			switchTo(id);
			_message=to_string(count)+" cells updated   Z to undo   J cycles edits";
		},true);
		break;
	}
	default: break;
	}
	text(x,y+262,w,_message,_accent,true);
}
}
