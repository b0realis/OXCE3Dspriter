// SPDX-License-Identifier: GPL-3.0-or-later
// Included only in the opt-in test build, after the initial viewer draw.
// Use a disposable profile. No system clipboard operations or game writes.
{
	auto require=[](bool pass,const char *label) {
		if (!pass) throw std::runtime_error(std::string("Spriter test failed: ")+label);
	};
	if (std::getenv("SPRITER_DISPLAY"))
	{
		auto screen=_game->getScreen();
		auto size=[&]{return Size{screen->getWidth(),screen->getHeight()};};
		auto send=[&](SDL_Event &event) {
			Action action(&event,screen->getXScale(),screen->getYScale(),0,0);
			handle(&action);
			require(_w>=480 && _h>=300 && _page->getWidth()==_w && _page->getHeight()==_h,"editor bounds");
			require(editorSize(size())==Size{_w,_h},"page matches video mode");
			blit();
			screen->flip();
		};
		auto press=[&](SDLKey key,SDLMod mod=KMOD_NONE) {
			SDL_Event event{}; event.type=SDL_KEYDOWN;
			event.key.keysym.sym=key; event.key.keysym.mod=mod;
			send(event);
		};
		auto resize=[&](int w,int h) {
			SDL_Event event{}; event.type=SDL_VIDEORESIZE;
			event.resize.w=w; event.resize.h=h;
			send(event);
		};
		auto click=[&](int x,int y) {
			SDL_Event event{}; event.type=SDL_MOUSEBUTTONDOWN;
			event.button.button=SDL_BUTTON_LEFT;
			event.button.x=Uint16(x*screen->getXScale()); event.button.y=Uint16(y*screen->getYScale());
			send(event);
		};
		std::fprintf(stderr,"Start %dx%d full=%d\n",size().w,size().h,int(Options::fullscreen));
		const auto before=key();
		const auto pixels=_pic.pixels;
		press(SDLK_F10);
		require(!Options::fullscreen && size()==fitted({1280,800}),"desktop fit");
		resize(20,10); require(size()==Size{480,300},"minimum size");
		resize(0,0); require(size()==Size{480,300},"minimized");
		resize(511,711); require(size()==Size{511,711},"portrait");
		resize(883,527); require(size()==Size{883,527},"odd dimensions");
		click(230,6);
		require(_menu==Panel::Files,"scaled File hit target");
		press(SDLK_F11);
		require(Options::fullscreen && (SDL_GetVideoSurface()->flags&SDL_FULLSCREEN),"fullscreen");
		resize(800,500);
		press(SDLK_RETURN,KMOD_LALT);
		require(_menu==Panel::Files && !Options::fullscreen && size()==Size{883,527},"restore window");
		if (fitted({800,500})==Size{800,500})
		{
			const int width=std::min(552,_w-24);
			click((_w-width)/2+width/5+5,std::max(4,(_h-288)/2)+236);
			require(size()==Size{800,500},"File preset");
		}
		press(SDLK_ESCAPE);
		require(_menu==Panel::Closed && key()==before && _pic.pixels==pixels,"same artwork");
		show(Panel::Open);
		_path="test-pending.png";
		resize(640,400);
		press(SDLK_f,SDLMod(KMOD_LCTRL|KMOD_LMETA));
		require(Options::fullscreen && _field==&_path && _path=="test-pending.png","keep text entry");
		press(SDLK_F11);
		press(SDLK_ESCAPE);
		press(SDLK_F11);
		press(SDLK_F10);
		require(!Options::fullscreen && size()==fitted({1280,800}),"recover window");
		saveDisplay();
		std::fprintf(stderr,"PASS Spriter display %dx%d\n",size().w,size().h);
	}
	if (std::getenv("SPRITER_PARTS"))
	{
		auto roleIndex=[](const Picture &p,int role) {
			for (int i=0;i<int(p.layers.size());++i) if (p.layers[i].role==role) return i;
			return -1;
		};
		const auto &units=_library.entries(View::Unit);
		int model=-1;
		for (int i=0;i<int(units.size());++i)
		{
			if (_library.large(i)) continue;
			auto frame=_library.read(View::Unit,i,3,1,{Pose::Walk,i});
			if (roleIndex(frame,BODYPART_RIGHTARM)<0 || roleIndex(frame,BODYPART_LEFTARM)<0 ||
				roleIndex(frame,BODYPART_LEGS)<0) continue;
			if (model<0) model=i;
			const bool standard=units[i].sheet=="XCOM_0.PCK" || units[i].sheet=="TDXCOM_0.PCK";
			if (standard!=bool(std::getenv("SPRITER_MOD_PARTS"))) { model=i; break; }
		}
		require(model>=0,"multipart walking model");
		std::fprintf(stderr,"Parts model %s   %s\n",units[model].name.c_str(),units[model].sheet.c_str());
		Key walk{View::Unit,model,3,1,Pose::Walk,-1,false,{}};
		switchTo(walk);
		_scene=Scene::Iso3D; _angle=2; _frame=1;
		load();
		auto original=_pic;
		const int arm=roleIndex(_pic,BODYPART_RIGHTARM);
		show(Panel::Layers);
		selectLayer(arm);
		command(Parts);
		draw();
		require(_parts && _menu==Panel::Closed && key()==original.layers[arm].id,"arm source");
		const Key id=key();
		const auto rawPixels=_pic.pixels;
		auto invalid=original.layers[arm];
		invalid.id.frame=_pic.count;
		require(!_library.hasSource(invalid),"invalid part cannot wrap to frame zero");
		auto saveView=[&](const std::string &name) {
			draw();
			Picture p; p.width=_w; p.height=_h;
			for (int y=0;y<_h;++y) p.pixels.insert(p.pixels.end(),_page->getRaw(0,y),_page->getRaw(0,y)+_w);
			require(savePng(p,_colors,name).find("Saved")==0,"parts snapshot");
		};
		saveView("parts");
		command(PartGuide);
		draw();
		require(!_partGuide && _pic.pixels==rawPixels && _edits.empty(),"guide is display only");
		command(PartGuide);
		// Mark a transparent pixel and verify that the pose, the opposite
		// arm and all unrelated source cells stay out of the undo record.
		_ink=_pic.pixels[0]==42 ? 43 : 42;
		_recorded=false;
		stroke(_x,_y,false);
		_painting=false;
		draw();
		require(_edits.size()==1 && _edits.count(id) && _pic.pixels[0]==_ink,"source-only stroke");
		require(_parts && _parts->pose.pixels!=original.pixels && _parts->pose.pixels==_library.original(walk).pixels,"live composition");
		command(Undo); draw();
		require(_parts && _pic.pixels==rawPixels && _parts->pose.pixels==original.pixels && _edits.empty(),"undo limb");
		command(Undo,-1); draw();
		require(_pic.pixels[0]==_ink && _parts->pose.pixels==_library.original(walk).pixels,"redo limb");
		command(Reset); draw();
		require(_edits.empty() && _parts->pose.pixels==original.pixels,"reset limb");
		for (int role:{int(BODYPART_RIGHTARM),int(BODYPART_LEFTARM),int(BODYPART_LEGS)})
		{
			pickPart(roleIndex(_parts->pose,role));
			for (int d=0;d<8;++d)
			{
				for (int t=0;t<8;++t)
				{
					auto expected=_library.original(walk);
					int index=roleIndex(expected,role);
					require(index>=0 && _parts && *_returnPose==walk && key()==expected.layers[index].id,"follow role");
					command(StepNext);
					walk.tick=(walk.tick+1)%8;
				}
				command(Next);
				walk.frame=(walk.frame+1)%8;
			}
		}
		command(Onion);
		auto prev=walk; --prev.tick;
		auto previous=_library.original(prev);
		require(_previous==_library.original(previous.layers.at(roleIndex(previous,BODYPART_LEGS)).id).pixels,"onion follows legs");
		command(Play); _nextTick=SDL_GetTicks(); think(); pause();
		require(_parts && _returnPose->tick==2 && _parts->pose.layers[_parts->index].role==BODYPART_LEGS,"animated legs");
		command(StepBack);
		command(BackToPose);
		require(!_parts && key()==walk && _scene==Scene::Iso3D && _angle==2 && _pic.pixels==original.pixels,"return to rotated pose");
		command(Parts);
		command(LayerMenu);
		require(!_parts && _menu==Panel::Layers && _pic.layers.at(_layer).role==BODYPART_LEGS,"retain active part in layers");
		command(Parts);
		command(Units);
		require(!_parts && _view==View::Unit,"normal browsing after parts");
		if (std::getenv("SPRITER_URBAN"))
		{
			const auto &guns=_library.entries(View::Guns);
			auto rifle=std::find_if(guns.begin(),guns.end(),[](const Entry &e){return e.name=="STR_RIFLE";});
			require(rifle!=guns.end(),"rifle for parts test");
			command(Guns);
			select(int(rifle-guns.begin()),3,2);
			auto firing=key();
			int held=roleIndex(_pic,BODYPART_ITEM_RIGHTHAND);
			require(held>=0,"held weapon");
			openParts(held);
			require(key().sheet=="HANDOB.PCK","weapon sheet");
			pickPart(roleIndex(_parts->pose,BODYPART_RIGHTARM));
			require(key().sheet==units[model].sheet,"return to arm sheet");
			int effect=roleIndex(_parts->pose,102);
			require(effect>=0,"rifle effect");
			pickPart(effect);
			auto projectile=key();
			command(Play); _nextTick=SDL_GetTicks(); stepPart(0,-1);
			require(!_play && _parts && key()==projectile && *_returnPose==firing,"missing effect stops without switching source");
			returnToPose();
			require(key()==firing,"return to armed pose");
		}
		std::fprintf(stderr,"PASS Spriter parts   3 roles x 8 facings x 8 ticks\n");
		std::exit(0);
	}
	if (std::getenv("SPRITER_TERRAIN"))
	{
		auto click=[&](int x,int y) {
			SDL_Event ev{}; ev.type=SDL_MOUSEBUTTONDOWN; ev.button.button=SDL_BUTTON_LEFT;
			ev.button.x=x; ev.button.y=y;
			Action a(&ev,1,1,0,0); handle(&a);
		};
		auto press=[&](SDLKey key) {
			SDL_Event ev{}; ev.type=SDL_KEYDOWN; ev.key.keysym.sym=key;
			Action a(&ev,1,1,0,0); handle(&a);
		};
		click(383,6);
		auto &t=_terrain;
		require(_menu==Panel::Terrain && !t.sheets.empty(),"terrain catalogue");
		int count=0,doors=0,animated=0,loss=0;
		const bool full=std::getenv("SPRITER_ALL_TILES");
		for (const auto &name:t.sheets)
		{
			loadTerrain(name);
			require(t.size()>0,"nonempty terrain");
			for (int i=0;i<t.size();++i)
			{
				t.select(i);
				++count;
				auto first=t.resolve(i);
				bool moves=false;
				for (int frame=0;frame<8;++frame)
				{
					t.tick=frame;
					auto f=t.resolve(i);
					if (f.frame!=first.frame || f.record!=first.record) moves=true;
					if (f.sliding) ++doors;
					if (full && (frame==0 || f.frame!=first.frame))
					{
						t.scene=Scene::Iso3D;
						t.preview(_game,*_page,{1,1,16,20},false,_colors,_panel,_muted,_accent);
					}
				}
				if (moves) ++animated;
				if (t.resolve(i,true).part) ++loss;
			}
			t.tick=0;
			for (auto view:{Scene::Classic,Scene::Iso3D,Scene::FPS})
			{
				t.scene=view;
				t.compare=t.adjoining=true;
				t.preview(_game,*_page,{1,1,64,64},false,_colors,_panel,_muted,_accent);
			}
		}
		std::fprintf(stderr,"Terrain sets %d records %d moving %d sliding ticks %d destruction links %d\n",
			int(t.sheets.size()),count,animated,doors,loss);
		require(count && animated && loss,"animations and destruction");
		if (std::getenv("SPRITER_URBAN"))
		{
			loadTerrain("Terrain/URBAN.PCK");
			t.select(27); t.tick=3;
			press(SDLK_SPACE); t.next=SDL_GetTicks(); think(); press(SDLK_SPACE);
			require(!t.playing && t.tick==4,"door playback and pause");
			require(t.resolve(27).record==28,"hinged door swaps record");
			require(!t.resolve(27,true).part,"no rubble link removes tile");
			t.select(59);
			int a=std::min(152,_w/5)+5;
			click(a+3,24); require(t.scene==Scene::Classic,"classic preview");
			click(a+44,24); require(t.scene==Scene::Iso3D,"3DIso preview");
			click(a+84,24); require(t.scene==Scene::FPS,"FPS preview");
			click(a+3*((_w-128-a)/8)+1,_h-70);
			require(t.tick==3,"animated frame strip");
			require(t.resolve(59).sliding && t.resolve(59,true).record==61,"sliding door and damage link");
			t.first=55;t.angle=2;t.left=1;t.right=1;
			auto snap=[&](const std::string &name) {
				draw();
				Picture picture; picture.width=_w;picture.height=_h;
				for (int y=0;y<_h;++y) picture.pixels.insert(picture.pixels.end(),_page->getRaw(0,y),_page->getRaw(0,y)+_w);
				require(savePng(picture,_colors,name).find("Saved")==0,"terrain snapshot");
			};
			t.scene=Scene::Classic;
			snap("terrain-door");
			t.scene=Scene::Iso3D;t.angle=1;
			snap("terrain-iso");
			t.scene=Scene::FPS;t.angle=2;
			snap("terrain-fps");
			t.collision=true;t.tick=0;
			snap("terrain-loft");
			t.collision=false;
			if (!std::getenv("SPRITER_VERIFY_MCD"))
			{
				loadTerrain("Terrain/FOREST.PCK");
				t.select(41); t.first=37; t.compare=true; t.adjoining=false;
				t.scene=Scene::Iso3D; t.angle=1; snap("terrain-forest");
				loadTerrain("Terrain/U_WALL02.PCK");
				t.select(0); t.tick=3; t.scene=Scene::FPS; t.angle=2;
				t.left=18; t.right=18; t.adjoining=true; t.compare=false;
				snap("terrain-ufo");
				t.scene=Scene::Iso3D; t.angle=1; t.tick=1;
				snap("terrain-ufoiso");
				loadTerrain("Terrain/BARN.PCK"); t.select(17); t.first=12; t.tick=0;
				t.left=6; t.right=6; t.compare=true; t.adjoining=true; snap("terrain-barn");
				t.scene=Scene::Classic; snap("terrain-barnclassic");
				loadTerrain("Terrain/URBAN.PCK"); t.select(59);
			}
			auto base=t.values(59);
			if (std::getenv("SPRITER_VERIFY_MCD"))
			{
				require(base[Armour]==47 && base[LoftStart+5]==3,"reloaded terrain rules");
				std::fprintf(stderr,"PASS Spriter MCD reload\n");
				std::exit(0);
			}
			adjustTerrain(Armour,47-base[Armour]);
			adjustTerrain(LoftStart+5,3-base[LoftStart+5]);
			require(t.values(59)[Armour]==47 && t.values(59)[LoftStart+5]==3,"MCD edits");
			t.undo(false);
			require(t.values(59)[LoftStart+5]==base[LoftStart+5],"LOFT undo");
			t.undo(true);
			require(t.rules().find("LOFTS:")!=std::string::npos,"LOFT redo");
			writeTerrainRules();
			auto frame=t.resolve(59).frame;
			press(SDLK_RETURN);
			require(key()==Key::raw("Terrain/URBAN.PCK",frame),"terrain to frame");
			auto art=_original.pixels;
			art[0]=42;
			_edits[key()].pixels=art;
			openTerrain();
			require(t.record==59 && t.image(frame)->getPixel(0,0)==42,"return to edited tile");
			saveAll();
			auto restored=readSession(exports()/"Session-1"/"session.spriter",_library,_palettes);
			require(restored.terrain==t.changes,"terrain project round trip");
			auto changes=t.changes;
			_folder=exports()/"Session-1";
			_path="session.spriter";
			_replace=true;
			openPath();
			openTerrain();
			loadTerrain("Terrain/URBAN.PCK");
			require(t.changes==changes && t.values(59)[LoftStart+5]==3 && t.image(frame)->getPixel(0,0)==42,
				"restored patch and artwork in preview");
		}
		std::fprintf(stderr,"PASS Spriter terrain\n");
		std::exit(0);
	}
	// Run again with the two exported mods enabled in a disposable profile.
	// Compare every reloaded pixel, including untouched neighbours.
	if (auto *root=std::getenv("SPRITER_VERIFY_RESOURCES"))
	{
		for (std::string resource:{"Image/TAC00.SCR","Terrain/BLANKS.PCK"})
		{
			switchTo(Key::raw(resource,0));
			auto ref=fs::u8path(root)/(terrainSheet(resource) ? "tile-check.png" : "image-check.png");
			require(readImage(ref.u8string()).pixels==currentSheet(true).pixels,"game reload of exported resource");
		}
		std::fprintf(stderr,"PASS Spriter resource reload\n");
		std::exit(0);
	}
	if (std::getenv("SPRITER_RESOURCES"))
	{
		int images=0,terrain=0,unavailable=0;
		for (const auto &entry:_library.entries(View::Sheets))
		{
			if (!singleImage(entry.sheet) && !terrainSheet(entry.sheet)) continue;
			try
			{
				auto id=Key::raw(entry.sheet,0);
				auto info=_library.layout(id);
				id.frame=info.count-1;
				auto end=_library.original(id);
				require(end.count==info.count && end.pixels.size()==size_t(info.width)*info.height,"sheet dimensions");
				if (singleImage(entry.sheet)) ++images; else ++terrain;
			}
			catch (const std::exception &e)
			{
				std::fprintf(stderr,"Unavailable %s: %s\n",entry.sheet.c_str(),e.what());
				++unavailable;
			}
		}
		std::fprintf(stderr,"Checked %d single images and %d terrain sets, %d unavailable\n",images,terrain,unavailable);
		require(images>0 && terrain>0 && !unavailable,"image and tile catalogue");
	}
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
	// Exercise the real event path. Pick the last pixel inside each cell,
	// where rounding or a one-pixel grid shift would select its neighbour.
	auto pressKey=[&](SDLKey sym){
		SDL_Event ev{}; ev.type=SDL_KEYDOWN; ev.key.keysym.sym=sym;
		Action a(&ev,1,1,0,0); handle(&a);
	};
	auto pickCell=[&](int index){
		auto v=sheetWindow();
		int x=v.x+(index%_sheetView.columns-_column+1)*v.w-1;
		int y=v.y+(index/_sheetView.columns-_row+1)*v.h-1;
		require(v.hit(x,y,_column,_row,_sheetView)==index,"cell boundary");
		SDL_Event ev{}; ev.type=SDL_MOUSEBUTTONDOWN; ev.button.button=SDL_BUTTON_LEFT;
		ev.button.x=x; ev.button.y=y;
		Action a(&ev,1,1,0,0); handle(&a);
		require(_menu==Panel::Closed,"overview click opens editor");
	};
	pressKey(SDLK_f);
	require(_menu==Panel::Overview && _cell==_library.inventoryRow(draft),"overview finds private item art");
	pickCell(_cell);
	require(key()==Key::inventory(draft) && _pic.pixels[0]==_ink,"private artwork survives navigation");

	if (!_library.entries(View::Atlas).empty())
	{
		command(Atlas);
		_scene=Scene::Iso3D; _angle=3; load();
		auto original=key();
		pressKey(SDLK_f);
		pressKey(SDLK_END);
		pressKey(SDLK_ESCAPE);
		require(key()==original && _menu==Panel::Closed,"cancel keeps atlas facing");
		pressKey(SDLK_f);
		pressKey(SDLK_END);
		pressKey(SDLK_EQUALS);
		int finalCell=_sheetView.count-1;
		pickCell(finalCell);
		require(key()==Key::atlas(finalCell),"last scrolled atlas cell in rotated scene");
	}
	command(Units); command(Classic);
	if (!_pic.layers.empty())
	{
		auto pose=key();
		pressKey(SDLK_f);
		auto layer=_sheetView.source;
		pickCell(_cell);
		require(key()==layer,"open pose source");
		pressKey(SDLK_r);
		require(key()==pose,"return to assembled pose");
	}
	command(HandObs);
	if (_pic.count==8)
	{
		pressKey(SDLK_f);
		int start=_sheetView.current;
		if (_sheetView.sliced)
		{
			int slot=key().frame;
			pressKey(SDLK_s);
			require(_sheetView.fullSet && _cell==slot,"slice to absolute HandOb frame");
			pressKey(SDLK_s);
			require(!_sheetView.fullSet && _cell==start && _sheetView.frame(start)==slot,"restore HandOb slices");
		}
		if (start+7<_sheetView.count && _sheetView.frame(start+7)==_sheetView.frame(start)+7)
		{
			focusCell(start+7); draw();
			pickCell(start+7);
			require(_view==View::Hands && _frame==7,"stay in HandOb strip");
		}
		else pressKey(SDLK_ESCAPE);
	}
	SheetLayout offsets;
	offsets.first=98; offsets.shared=100; offsets.offset=1000; offsets.columns=3; offsets.count=5;
	require(offsets.frame(1)==99 && offsets.frame(2)==1100,"mod index boundary");
	SheetWindow partial{10,10,5,7,3,2};
	require(partial.hit(20,17,0,0,offsets)==-1 && partial.hit(9,12,0,0,offsets)==-1,"padding has no frame");

	newSheet(); _cols="3"; _rows="2"; _cw="7"; _ch="9"; _replace=true; acceptImage();
	_start=1; _end=4;
	pressKey(SDLK_f);
	require(_sheetView.columns==3 && _sheetView.rows()==2 && _sheetView.width==7 && _sheetView.height==9,"nonstandard slicing");
	pressKey(SDLK_g);
	pressKey(SDLK_i);
	require(_grid.visible && !_slotGrid && !_linesOn && _labels,"overview guides are independent");
	pickCell(4);
	require(_frame==4 && _start==1 && _end==4 && _pic.pixels==Pixels(63),"blank cell and loop markers");
	pressKey(SDLK_f);
	pressKey(SDLK_HOME);
	pressKey(SDLK_RIGHT);
	pressKey(SDLK_RETURN);
	require(_menu==Panel::Closed && _frame==1,"keyboard navigation");
	command(Sheets);
	command(ImagesOnly);
	require(row()>=0 && singleImage(key().sheet),"image filter");
	command(TerrainOnly);
	require(row()>=0 && terrainSheet(key().sheet),"terrain filter");
	for (std::string resource:{"Image/TAC00.SCR","Terrain/BLANKS.PCK"})
	{
		bool terrain=terrainSheet(resource);
		auto id=Key::raw(resource,0);
		switchTo(id);
		require(!_pic.pixels.empty() && _pic.count>0,"classic surface or terrain");
		pressKey(SDLK_f);
		pickCell(_cell);
		require(key()==id && remember(),"open and back up a game resource");
		_pic.pixels.front()=_pic.pixels.front()==41 ? 42 : 41;
		_pic.pixels.back()=93;
		storeEdit();
		if (terrain)
		{
			_pic.pixels.back()=255;
			storeEdit();
			bool blocked=false;
			try {exportTerrain(_library,resource,_edits);}
			catch (const std::exception &e) {blocked=std::string(e.what()).find("254")!=std::string::npos;}
			require(blocked,"reserved PCK colours");
			_pic.pixels.back()=93;
			storeEdit();
		}
		show(Panel::Mod);
		modCopy();
		require(_menu==Panel::Closed && _message.find(terrain ? ".PCK" : ".rul")!=std::string::npos,"resource export");
		std::fprintf(stderr,"Resource %s\n",_message.c_str());
		if (std::getenv("SPRITER_RESOURCES"))
		{
			auto copy=currentSheet(true);
			writeNew(exports()/(terrain ? "tile-check.png" : "image-check.png"),encodeImage(copy));
		}
		command(Undo);
		require(_pic.pixels==_original.pixels,"resource undo");
		command(Undo,-1);
		require(_pic.pixels.back()==93,"resource redo");
	}
	auto restored=freshFolder("CheckResources");
	saveSession(restored,{_edits,{},_tints,_library.document(),_paletteIndex,true,
		_sheet,_firstCell,{},_selection.model,_items.changes,_grid,_slotGrid},_library,_palettes,gameColors());
	require(readSession(restored/"session.spriter",_library,_palettes).edits==_edits,"restore image and terrain edits");
	std::fprintf(stderr,"PASS Spriter authoring round trip\n");
}
