// SPDX-License-Identifier: GPL-3.0-or-later
// Included only in the opt-in test build, after the initial viewer draw.
// Use a disposable profile. No system clipboard operations or game writes.
{
	auto require=[](bool pass,const char *label) {
		if (!pass) throw std::runtime_error(std::string("Spriter test failed: ")+label);
	};
	// Optional because real mod catalogues can contain thousands of entries.
	// Missing art belongs in the report. It must not abort the remaining scan.
	if (std::getenv("SPRITER_AUDIT"))
	{
		int sampled=0, missing=0, large=0, complete=0, matched=0, hidden=0;
		const auto &units=_library.entries(View::Unit);
		for (int i=0;i<int(units.size());++i)
		{
			for (int d=0;d<8;++d) for (bool fps : {false,true})
			{
				auto p=_library.read(View::Unit,i,d,d,{Pose::Walk,i,-1,fps});
				++sampled;
				if (p.layers.empty())
				{
					++missing;
					std::fprintf(stderr,"Unresolved %s d%d %s   %s\n",units[i].name.c_str(),d,
						fps ? "FPS" : "Classic",p.details.c_str());
				}
				if (!fps && _library.large(i))
				{
					++large;
					int mask=0;
					for (auto &layer:p.layers)
						if (layer.role>=BODYPART_LARGE_TORSO && layer.role<BODYPART_LARGE_TORSO+4)
							mask|=1<<(layer.role-BODYPART_LARGE_TORSO);
					if (mask==15) ++complete;
				}
			}
			require(_library.read(View::Unit,i,3,0,{Pose::Death,i,-1,false}).steps>0,"death duration");
		}
		command(HandObs);
		for (int i=0;i<int(_matches.size());++i)
		{
			select(i,0);
			for (_frame=0;_frame<8;++_frame)
			{
				auto p=assembly();
				if (p.details=="Hidden by rule") { ++hidden; break; }
				if (p.pixels.empty() || p.details=="No matching hand")
				{
					std::fprintf(stderr,"Unresolved item %s d%d\n",_library.entries(View::Hands)[row()].name.c_str(),_frame);
					break;
				}
				if (_frame==7) ++matched;
			}
		}
		std::fprintf(stderr,"Audit: %d walk samples, %d unresolved, %d/%d complete hulls, "
			"%d/%d HandObs matched, %d hidden\n",sampled,missing,complete,large,matched,int(_matches.size()),hidden);
		command(Atlas);
	}
	// Even a duration-only adjustment must survive a cancelled Open.
	auto folder=freshFolder("Roundtrip");
	if (!_library.entries(View::Unit).empty())
	{
		auto empty=freshFolder("CheckEmpty");
		saveSession(empty,{},_library,_palettes,gameColors());
		_path=(empty/"session.spriter").u8string();
		_library.deathFrames(0,7);
		bool blocked=false;
		try { openPath(); } catch (const std::exception &) { blocked=true; }
		require(blocked && _replace && _library.deathFrames(0)==7,"protect death-only edits");
		_replace=false;
		_library.setDeathOverrides({});
	}
	Document sheet;
	sheet.w=256; sheet.h=40; sheet.cellW=32; sheet.cellH=40;
	sheet.colors=_colors;
	sheet.colors[72]=sheet.colors[9];
	sheet.pixels.resize(256*40);
	for (int i=0;i<256*40;++i) sheet.pixels[i]=Uint8(i*73+(i/89));
	auto same=[](const Image &a,const Image &b) {
		return a.w==b.w && a.h==b.h && a.transparent==b.transparent && a.pixels==b.pixels &&
			std::equal(a.colors.begin(),a.colors.end(),b.colors.begin(),
				[](auto c,auto d){return c.r==d.r && c.g==d.g && c.b==d.b;});
	};
	auto unusual=sheet;
	unusual.alpha.assign(256,255);
	unusual.alpha[0]=0;
	unusual.alpha[255]=75;
	auto animated=encodeImage(sheet);
	animated.insert(animated.begin()+33,{0,0,0,8,'a','c','T','L',0,0,0,2,0,0,0,0,0,0,0,0});
	bool refusedAnimation=false;
	try {decodeImage(animated);} catch (const std::exception &e) {
		refusedAnimation=std::string(e.what()).find("Animated PNG")!=std::string::npos;
	}
	require(refusedAnimation,"animated PNG refusal");
	auto png=decodeImage(encodeImage(unusual));
	require(same(png,unusual) && png.alpha==unusual.alpha,"preserve PNG alpha");
	bool unsafe=false;
	try {encodeImage(unusual,true);} catch (const std::exception &) {unsafe=true;}
	require(unsafe,"prevent alpha loss");
	for (bool gif : {false,true})
	{
		auto bytes=encodeImage(sheet,gif);
		require(same(sheet,decodeImage(bytes)),"indexed round trip");
		if (gif)
		{
			auto second=bytes;
			second.pop_back();
			second.insert(second.end(),bytes.begin()+781,bytes.end());
			bool rejected=false;
			try {decodeImage(second);} catch(const std::exception &) {rejected=true;}
			require(rejected,"animated GIF refusal");
		}
	}
	sheet.transparent=72;
	auto swap=sheet;
	swap.useZero();
	require(!swap.transparent && swap.pixels[0]==72 && swap.pixels[8]==0,"normalize transparency");
	sheet.transparent=0;
	_path=(folder/"original.png").u8string();
	writeNew(fs::u8path(_path),encodeImage(sheet));
	openPath();
	acceptImage();
	require(_pic.count==8 && same(sheet,currentSheet(true)),"original layout");
	_frame=3;
	load();
	_area.rectangle(32,0,33);
	region(Op::Copy);
	region(Op::Clear);
	require(_edits.size()==1,"single frame edit");
	region(Op::Paste);
	require(_edits.empty(),"clipboard restoration");
	region(Op::Mirror);
	auto changed=currentSheet(true);
	for (int i=0;i<8;i++) require((sheet.cell(i)==changed.cell(i))==(i!=3),"changed neighbour");
	_path=(folder/"edited.gif").u8string();
	saveAs();
	require(same(changed,readImage(_path)),"save as GIF");
	bool refused=false;
	try {saveAs();} catch (const std::exception &){refused=true;}
	require(refused,"existing destination");
	show(Panel::Batch);
	_batch=Batch::Ramp;
	_brightness=1;
	planBatch();
	require(_plan.size()==8,"preview");
	applyPlan();
	require(_edits.size()==8,"apply");
	undo(false);
	require(same(currentSheet(true),changed),"group undo");
	undo(true);
	require(_edits.size()==8,"group redo");
	undo(false);
	_batch=Batch::Mirror;
	_source=3; _target=4;
	planBatch();
	applyPlan();
	Frame mirror{changed.cell(3),{}};
	flip(mirror,32,false);
	require(currentSheet(true).cell(4)==mirror.pixels,"mirror to another facing");
	_frame=4;load();undo(false);
	require(same(currentSheet(true),changed),"mirror undo");
	show(Panel::Closed);
	auto snapshot=freshFolder("CheckSession");
	saveSession(snapshot,{_edits,_shapes,_tints,_library.document(),_paletteIndex},_library,_palettes,gameColors());
	auto backup=readSession(snapshot/"session.spriter",_library,_palettes);
	require(backup.edits==_edits && same(backup.document,sheet),"session");
	_path=(snapshot/"session.spriter").u8string();
	refused=false;
	try {openPath();} catch(const std::exception &){refused=true;}
	require(refused && _edits.size()==1,"discard warning");
	openPath();
	require(same(currentSheet(true),changed),"resume");
	require(same(sheet,readImage((folder/"original.png").u8string())),"original intact");
	show(Panel::Batch);
	_batch=Batch::Shift; _mx=1;
	planBatch();
	require(_clipped>0,"alignment clip check");
	show(Panel::Closed);
	// Independent hull quadrants must survive reassembly, including overlaps.
	command(NewFour);
	_replace=true;
	acceptImage();
	for (int part=0;part<4;++part)
	{
		quadrant(part);
		require(_frame==8*part,"quadrant order");
		_ink=Uint8(80+part);
		region(Op::Fill);
	}
	auto joined=assembly(0);
	for (int i=0;i<4;++i)
		require(std::count(joined.pixels.begin(),joined.pixels.end(),80+i)>0,"assembled hull tile");
	auto next=assembly(1);
	require(std::all_of(next.pixels.begin(),next.pixels.end(),[](auto p){return !p;}),"untouched facing");
	command(NewHand);
	_replace=true;
	acceptImage();
	require(handView() && _pic.count==8 && _edits.empty(),"new strip");
	_frame=3;
	load();
	_ink=74;
	_area.rectangle(32,16*32+15,18*32+18);
	region(Op::Fill);
	require(currentSheet(true).cell(3).at(16*32+15)==74,"hand strip edit");
	auto rig=freshFolder("CheckHand");
	saveSession(rig,{_edits,_shapes,_tints,_library.document(),_paletteIndex,true,
		_sheet,_firstCell,_library.deathOverrides(),_selection.model},_library,_palettes,gameColors());
	auto session=readSession(rig/"session.spriter",_library,_palettes);
	require(session.document.kind==Document::Hand && session.document.handName==_library.document().handName
		&& session.edits==_edits && session.model==_selection.model,"hand binding");
	_area={};
	// Keep materialised rules and independent BIGOBS artwork in one workspace.
	// Use a real item as a donor, never assume a particular mod has a rifle.
	command(ItemMenu);
	draw();
	require(!_items.catalog.empty(),"item catalogue");
	std::string donor;
	for (auto &row:_items.catalog)
	{
		auto image=_library.inventoryPicture(row.id);
		if (image.width==32 && image.height==48 &&
			std::any_of(image.pixels.begin(),image.pixels.end(),[](auto p){return p!=0;}))
		{
			donor=row.id;
			break;
		}
	}
	require(!donor.empty(),"equipment source");
	selectItem(donor);
	selectProperty("weight");
	auto originalWeight=_items.value;
	_items.value="unfinished";
	SDL_Event quit{};
	quit.type=SDL_QUIT;
	Action closing(&quit,1,1,0,0);
	dispatch(&closing);
	require(_menu==Panel::Items && _items.value=="unfinished" && !_confirm,"protect typed property");
	selectProperty("weight");
	applyProperty(1);
	require(_items.edit("weight")!=nullptr,"staged weight");
	undoItem();
	require(_items.value==originalWeight && _items.changes.empty(),"undo property");
	auto invalid=[&](const std::string &key,const std::string &value){
		selectProperty(key);
		_items.value=value;
		bool rejected=false;
		try { applyProperty(); } catch (const std::exception &) { rejected=true; }
		require(rejected && _items.changes.empty(),"invalid property");
	};
	invalid("weight","abc");
	invalid("battleType","12");
	invalid("compatibleAmmo","STR_CLIP");
	invalid("name","ok\n  - type: X");
	invalid("confSnap.ammoSlot","4");
	invalid("damageType","-1");
	invalid("tuThrow","99999");
	selectProperty("");
	const std::string draft="STR_SPRITER_TEST_ITEM";
	_items.newId=draft;
	createItem();
	switchTo(Key::inventory(draft));
	_ink=9;
	region(Op::Fill);
	command(Reset);
	command(ItemMenu);
	undoItem();
	require(_library.inventoryRow(draft)<0,"undo draft creation");
	_items.newId=draft;
	createItem();
	switchTo(Key::inventory(draft));
	undo(false);
	require(_pic.pixels==Pixels(32*48) && !_edits.count(key()),"reused ID has fresh history");
	command(ItemMenu);
	selectProperty("costSnap.energy");
	_items.value="null";
	applyProperty(1);
	require(_items.value=="1","increment unset cost");
	auto set=[&](const std::string &key,const std::string &value){
		selectProperty(key);
		_items.value=value;
		applyProperty();
	};
	set("battleType","1");
	set("compatibleAmmo","[STR_SPRITER_UNKNOWN_CLIP]");
	bool missing=false;
	try {writeItems();} catch (const std::exception &) {missing=true;}
	require(missing,"reject missing ammo");
	applyProperty(0,true);
	set("clipSize","-1");
	set("costSnap.energy","7");
	set("tuSnap","31");
	set("confAuto.shots","5");
	set("confAuto.followProjectiles","false");
	auto yaml=itemRules(_items.changes);
	require(yaml.find("costSnap:\n      energy: 7")!=std::string::npos &&
		yaml.find("confAuto:\n      followProjectiles: false\n      shots: 5")!=std::string::npos &&
		yaml.find("weight:")==std::string::npos,"sparse nested item overrides");

	switchTo(Key::inventory(donor));
	draw();
	auto source=_pic.pixels;
	command(CopyIcon);
	switchTo(Key::inventory(draft));
	draw();
	require(_pic.pixels==Pixels(32*48),"empty equipment art");
	command(PasteIcon);
	require(_pic.pixels==source && _edits.count(key()),"complete inventory paste");
	command(ClearIcon);
	require(_pic.pixels==Pixels(32*48),"blank equipment canvas");

	// On a transparent cell we can sample the actual display index of
	// each guide. The slot guide wins at intersections, even on a 4x3 mesh.
	require(_slotGrid && !_grid.visible,"independent grid defaults");
	command(GridOptions);
	command(Grid4);
	command(GridLink);
	command(GridShort);
	command(GridLight);
	for (int i=0;i<20;++i) command(GridBold);
	command(Fit);
	draw();
	require(_grid.visible && _grid.width==4 && _grid.height==3 && _grid.opacity==100,"rectangular mesh");
	auto screenAt=[&](int x,int y){return *_page->getRaw(_x+x*_zoom,_y+y*_zoom);};
	require(screenAt(16,1)==_muted && screenAt(1,16)==_muted,"slot grid stays at 16 pixels");
	command(SlotGrid);
	draw();
	require(!_slotGrid && _grid.visible && screenAt(16,1)==_gridBlend[_paper],"only mesh remains");
	require(screenAt(4,1)==_gridBlend[_paper] && screenAt(1,3)==_gridBlend[_panel],"mesh spacing");
	require(pixel(_canvas.x,_canvas.y)==-1 && pixel(_x+_zoom,_y+_zoom)==33,"ruler margins exclude paint");
	int px=_x+10*_zoom+1, py=_y+20*_zoom+1;
	zoomAt(px,py,1);
	draw();
	require(pixel(px,py)==20*32+10,"zoom holds source pixel under pointer");
	command(Fit);
	command(GridNumbers);
	command(Grid);
	draw();
	require(!_slotGrid && !_grid.visible && screenAt(16,1)==_panel,"both guides off");
	command(Grid);
	command(GridInk);
	for (int i=0;i<20;++i) command(GridFaint);
	draw();
	for (int i=0;i<256;++i) require(_gridBlend[i]==i,"transparent mesh");
	command(GridBold);
	command(GridOptions);
	require(_pic.pixels==Pixels(32*48),"guides leave pixels unchanged");
	command(Undo);
	require(_pic.pixels==source,"equipment undo");
	_ink=Uint8(_pic.pixels[0]==42 ? 43 : 42);
	_area.rectangle(32,0,0);
	region(Op::Fill);
	require(_pic.pixels[0]==_ink && _library.inventoryPicture(donor).pixels==source,"independent equipment art");
	command(ItemMenu);
	require(_items.id==draft,"inventory to rule");
	writeItems();
	require(_message.find("/Items.rul")!=std::string::npos,"new item submod");
	auto saved=freshFolder("CheckItems");
	saveSession(saved,{_edits,_shapes,_tints,_library.document(),_paletteIndex,true,
		_sheet,_firstCell,_library.deathOverrides(),_selection.model,_items.changes,_grid,_slotGrid},_library,_palettes,gameColors());
	auto reopened=readSession(saved/"session.spriter",_library,_palettes);
	require(reopened.items==_items.changes && reopened.edits==_edits,"restore item and artwork");
	_grid={};
	_slotGrid=true;
	_path=(saved/"session.spriter").u8string();
	_replace=true;
	openPath();
	switchTo(Key::inventory(draft));
	require(_pic.pixels[0]==_ink && _items.changes.at(draft).at("tuSnap")=="31","resume draft and equipment");
	require(_grid.visible && !_slotGrid && !_grid.linked && !_grid.numbers &&
		_grid.width==4 && _grid.height==3 && _grid.opacity==5,"resume independent rulers");
	std::fprintf(stderr,"PASS Spriter authoring round trip\n");
}
