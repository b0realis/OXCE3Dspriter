// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteSession.h"
#include "../Engine/Options.h"
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace OpenXcom::SpriteStudio
{
using Error = std::runtime_error;
using std::to_string;

fs::path exports()
{
	auto path = fs::u8path(Options::getUserFolder()) / "SpriteExports";
	fs::create_directories(path);
	return path;
}

fs::path freshFolder(const std::string &name)
{
	auto base = exports();
	for (int i=1; i<=10000; ++i)
	{
		auto path = base / (name+"-"+to_string(i));
		if (fs::create_directory(path)) return path;
	}
	throw Error("No free export folder");
}

void writeNew(const fs::path &file, const Pixels &data)
{
	if (data.empty()) throw Error("Nothing to save");
	if (fs::exists(fs::symlink_status(file))) throw Error("File exists. Choose a new name.");
	std::ofstream out(file,std::ios::binary);
	out.write(reinterpret_cast<const char *>(data.data()),data.size());
	out.close();
	if (!out) throw Error("Could not save file. Check space and permissions.");
}

void writeText(const fs::path &file, const std::string &data)
{
	writeNew(file,Pixels(data.begin(),data.end()));
}

void backupLoose(const fs::path &file)
{
	if (file.empty()) return;
	auto folder = freshFolder("Original");
	fs::copy_file(file,folder/file.filename());
}

namespace
{
// Session paths are always generated locally. A manifest can neither name
// an external file to open nor redirect the next Save into an existing mod.
std::string identity(Library &lib, const Key &k)
{
	if (k.view==View::Loose) return "Loose";
	if (k.view==View::Sheets || k.view==View::Inventory) return k.sheet;
	std::string name = lib.entries(k.view).at(k.row).name;
	if (k.gun>=0) name += " / " + lib.entries(View::Guns).at(k.gun).name;
	return name;
}

void check(bool valid)
{
	if (!valid) throw Error("Session incomplete or incompatible with this profile");
}

Image loadPart(const fs::path &root, const std::string &name)
{
	auto file = root / (name+".png");
	check(fs::is_regular_file(fs::symlink_status(file)));
	return readImage(file.u8string());
}
}

void saveSession(const fs::path &folder, const Session &s, Library &lib,
	const std::vector<std::string> &palettes, const Colors &colors)
{
	if (s.edits.size()>32768) throw Error("Too many frames for a session");
	size_t bytes=0;
	for (const auto &item : s.edits) bytes+=item.second.pixels.size();
	if (bytes>128*1024*1024) throw Error("Session exceeds 128 MiB of edited pixels");
	std::ostringstream out;
	out << "Spriter 1 " << std::quoted(palettes.at(s.palette)) << ' ' << std::quoted(Options::getActiveMaster()) << '\n';
	out<<"slots "<<s.slotGrid<<'\n';
	auto &grid=s.grid;
	out<<"grid "<<grid.visible<<' '<<grid.numbers<<' '<<grid.linked<<' '<<grid.width<<' '<<grid.height<<' '
		<<grid.opacity<<' '<<int(grid.color.r)<<' '<<int(grid.color.g)<<' '<<int(grid.color.b)<<'\n';
	for (const auto &[id,patch]:s.terrain)
		for (auto [key,value]:patch)
			out<<"tile "<<std::quoted(id.first)<<' '<<id.second<<' '<<key<<' '<<value<<'\n';
	for (const auto &[id,properties] : s.items)
		for (const auto &[key,value] : properties)
			out<<"property "<<std::quoted(id)<<' '<<std::quoted(key)<<' '<<std::quoted(value)<<'\n';
	for (const auto &[model,steps] : s.death)
		out << "death " << model << ' ' << steps << ' ' << std::quoted(lib.entries(View::Unit).at(model).name) << '\n';
	if (s.document.fits())
	{
		writeNew(folder/"source.png",encodeImage(s.document));
		if (s.model>=0 && !lib.entries(View::Unit).empty())
			out << "model " << s.model << ' ' << std::quoted(lib.entries(View::Unit).at(s.model).name) << '\n';
		if (!s.document.handName.empty()) out << "hand " << std::quoted(s.document.handName) << '\n';
		out << "source " << s.document.cellW << ' ' << s.document.cellH << ' '
			<< s.document.sourceZero << ' ' << int(s.document.kind) << ' ' << s.embedded << ' ' << std::quoted(s.target) << ' ' << std::quoted(s.first) << '\n';
	}
	for (const auto &[number,tint] : s.tints)
	{
		Image palette{256,1,Pixels(256),tint};
		for (int i=0; i<256; ++i) palette.pixels[i] = Uint8(i);
		writeNew(folder/("palette-"+to_string(number)+".png"),encodeImage(palette));
		out << "palette " << number << ' ' << std::quoted(palettes.at(number)) << '\n';
	}
	int n = 0;
	for (const auto &[k,f] : s.edits)
	{
		auto base = lib.original(k);
		check(!f.pixels.empty() && f.pixels.size()==base.pixels.size());
		std::string id = "frame-"+to_string(++n);
		Image img{base.width,base.height,f.pixels,k.view==View::Loose ? s.document.colors : colors};
		writeNew(folder/(id+".png"),encodeImage(img));
		if (!f.effects.empty())
		{
			img.pixels = f.effects;
			writeNew(folder/(id+"-fx.png"),encodeImage(img));
		}
		out << "frame " << int(k.view) << ' ' << k.row << ' ' << k.frame << ' ' << k.tick << ' '
			<< int(k.pose) << ' ' << k.gun << ' ' << k.fps << ' ' << k.left << ' '
			<< std::quoted(k.sheet) << ' ' << std::quoted(identity(lib,k)) << '\n';
	}
	n = 0;
	for (const auto &[id,v] : s.shapes)
	{
		out << "armor " << std::quoted(id) << ' ' << v.stand << ' ' << v.kneel << ' ' << v.lift << ' ' << v.loft.size();
		for (int t : v.loft) out << ' ' << t;
		out << '\n';
		writeText(folder/("armor-"+to_string(++n)+".rul"),v.rules(id));
	}
	// The manifest is the commit marker for a complete snapshot.
	out<<"end\n";
	if (out.tellp()>8*1024*1024) throw Error("Session manifest exceeds 8 MiB");
	writeText(folder/"session.spriter",out.str());
}

Session readSession(const fs::path &file, Library &lib, const std::vector<std::string> &palettes)
{
	check(fs::file_size(file)<=8*1024*1024);
	std::ifstream in(file);
	auto root = file.parent_path();
	Session s;
	std::string kind,name;
	int version;
	check(bool(in >> kind >> version >> std::quoted(name)) && kind=="Spriter" && version==1);
	s.palette = int(std::find(palettes.begin(),palettes.end(),name)-palettes.begin());
	check(s.palette < int(palettes.size()));
	check(bool(in >> std::quoted(name)) && name==Options::getActiveMaster());
	size_t total = 0;
	while (in >> kind)
	{
		if (kind=="end") return s;
		if (kind=="tile")
		{
			int index,key,value;
			check(bool(in>>std::quoted(name)>>index>>key>>value));
			check(terrainSheet(name) && lib.sheetRow(name)>=0 && index>=0 && index<4096);
			check(key>=0 && key<TileFields);
			int limit=key>=LoftStart ? 65535 : key==Destroyed ? 4095 :
				key==NoFloor || key==StopSight ? 1 : key==Level ? 0 : 255;
			check(value>=(key==Level ? -24 : key==Armour ? 1 : 0) && value<=limit);
			check(s.terrain[{name,index}].emplace(key,value).second);
		}
		else if (kind=="slots") check(bool(in>>s.slotGrid));
		else if (kind=="grid")
		{
			auto &g=s.grid;
			int r,b,green;
			check(bool(in>>g.visible>>g.numbers>>g.linked>>g.width>>g.height>>g.opacity>>r>>green>>b));
			check(g.width>0 && g.width<=PixelGrid::Limit && g.height>0 && g.height<=PixelGrid::Limit);
			check((!g.linked || g.width==g.height) && g.opacity>=0 && g.opacity<=100);
			for (int value:{r,green,b}) check(value>=0 && value<=255);
			g.color={Uint8(r),Uint8(green),Uint8(b),0};
		}
		else if (kind=="property")
		{
			std::string key,value;
			check(bool(in>>std::quoted(name)>>std::quoted(key)>>std::quoted(value)));
			total+=name.size()+key.size()+value.size();
			check(total<=128*1024*1024 && !name.empty() && key.size()<=256 && !key.empty() && s.items.size()<100000);
			check(s.items[name].emplace(key,checkedValue({key,"",Kind::Value,{},{}},value)).second);
		}
		else if (kind=="death")
		{
			int model,steps;
			check(bool(in >> model >> steps >> std::quoted(name)) && model>=0 && steps>0 && steps<=64);
			check(lib.entries(View::Unit).at(model).name==name);
			s.death[model]=steps;
		}
		else if (kind=="model")
		{
			check(bool(in >> s.model >> std::quoted(name)) && s.model>=0);
			check(lib.entries(View::Unit).at(s.model).name==name);
		}
		else if (kind=="hand")
		{
			check(bool(in >> std::quoted(s.document.handName)));
			const auto &hands=lib.entries(View::Hands);
			check(std::any_of(hands.begin(),hands.end(),[&](const auto &e){return e.name==s.document.handName;}));
		}
		else if (kind=="source")
		{
			int layout=0;
			check(!s.document.fits() && bool(in >> s.document.cellW >> s.document.cellH >> s.document.sourceZero >> layout
				>> s.embedded >> std::quoted(s.target) >> std::quoted(s.first)));
			check(layout>=0 && layout<=2);
			s.document.kind=Document::Kind(layout);
			check(s.document.sourceZero>=-1 && s.document.sourceZero<256);
			static_cast<Image &>(s.document) = loadPart(root,"source");
			check(s.document.fits());
			if (layout!=Document::Grid)
				check(s.document.cellW==32 && s.document.cellH==40 && s.document.columns()==8 &&
					s.document.count()==(layout==Document::Hand ? 8 : 32));
		}
		else if (kind=="palette")
		{
			int p;
			check(bool(in >> p >> std::quoted(name)) && p>=0 && p<int(palettes.size()) && palettes[p]==name);
			check(!s.tints.count(p));
			s.tints[p] = loadPart(root,"palette-"+to_string(p)).colors;
		}
		else if (kind=="armor")
		{
			Shape v;
			int n;
			check(bool(in >> std::quoted(name) >> v.stand >> v.kneel >> v.lift >> n) && (n==0 || n==1 || n==4));
			for (int value : {v.stand,v.kneel,v.lift}) check(value>=-1 && value<=25);
			v.loft.resize(n);
			for (int &t : v.loft) check(bool(in >> t) && t>=0 && t<=65535);
			check(!v.empty() && !v.rules(name).empty());
			s.shapes.emplace(name,v);
		}
		else if (kind=="frame")
		{
			Key k;
			int view,pose;
			check(bool(in >> view >> k.row >> k.frame >> k.tick >> pose >> k.gun >> k.fps >> k.left
				>> std::quoted(k.sheet) >> std::quoted(name)));
			k.view = View(view);
			k.pose = Pose(pose);
			check((k.view==View::Unit || k.view==View::Atlas || k.view==View::Loose || k.view==View::Sheets || k.view==View::Inventory)
				&& k.row>=0 && k.frame>=0 && k.frame<10000000 && k.tick>=0 && k.tick<32768
				&& pose>=0 && pose<int(Pose::Count) && k.gun>=-1 && identity(lib,k)==name);
			if (k.view!=View::Unit) check(k.gun==-1 && !k.left && !k.fps && !k.tick && pose==0);
			if (k.view==View::Inventory)
				check(!k.sheet.empty() && !k.row && !k.frame);
			else if (k.view!=View::Sheets) check(k.sheet.empty());
			if (k.view==View::Loose || k.view==View::Sheets) check(k.row==0);
			check(!s.edits.count(k) && s.edits.size()<32768);
			Picture p;
			if (k.view==View::Loose)
			{
				check(s.document.fits());
				p.width=s.document.cellW;
				p.height=s.document.cellH;
				p.count=s.document.count();
			}
			else
			{
				p=lib.original(k);
				check(!p.pixels.empty());
			}
			// A shorter preview must not make previously edited death ticks unreadable.
			check(k.frame<p.count && k.tick<(k.pose==Pose::Death ? std::max(p.steps,64) : p.steps));
			auto id = "frame-"+to_string(s.edits.size()+1);
			auto img = loadPart(root,id);
			check(img.w==p.width && img.h==p.height);
			total += img.pixels.size();
			check(total<=128*1024*1024);
			auto &f = s.edits[k];
			f.pixels=std::move(img.pixels);
			if (!p.effects.empty())
			{
				auto mask = loadPart(root,id+"-fx");
				check(mask.w==p.width && mask.h==p.height && *std::max_element(mask.pixels.begin(),mask.pixels.end())<=1);
				f.effects=std::move(mask.pixels);
			}
		}
		else check(false);
	}
	throw Error("Incomplete Spriter session");
}

void writeMetadata(const fs::path &dir)
{
	auto master=Options::getActiveMaster();
	if (master.empty() || master.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-.")!=std::string::npos)
		throw Error("Invalid master ID");
	std::string id="Spriter-"+dir.filename().u8string();
	writeText(dir/"metadata.yml","name: "+id+"\nid: "+id+"\nversion: '1.0'\nmaster: '"+master+"'\n");
}

// Terrain is addressed by MCD frame number and loaded as one PCK/TAB
// pair. Never renumber it, even when only one tile in a loop was edited.
std::string exportTerrain(Library &lib,const std::string &sheet,const Edits &edits)
{
	if (!terrainSheet(sheet) || lib.sheetRow(sheet)<0) throw Error("Select a terrain set");
	auto file=sheet.substr(8);
	if (file.find_first_of("/\\:")!=std::string::npos || file.size()<5 || file.substr(file.size()-4)!=".PCK")
		throw Error("Invalid terrain filename");
	Pixels pck,tab;
	int count=lib.layout(Key::raw(sheet,0)).count;
	for (int i=0;i<count;++i)
	{
		auto id=Key::raw(sheet,i);
		auto edit=edits.find(id);
		auto original=lib.original(id);
		const auto &pixels=edit==edits.end() ? original.pixels : edit->second.pixels;
		if (pixels.size()!=32*40) throw Error("Invalid tile at frame "+to_string(i));
		// OXCE accepts little-endian 32-bit offsets, including sets over 64 KiB.
		for (int shift=0;shift<32;shift+=8) tab.push_back(Uint8(pck.size()>>shift));
		size_t pos=0;
		while (pos<pixels.size() && !pixels[pos]) ++pos;
		pck.push_back(Uint8(pos/32));
		pos-=pos%32;
		while (pos<pixels.size())
		{
			if (pixels[pos]>=254) throw Error("PCK reserves colours 254 and 255. Repaint frame "+to_string(i));
			if (pixels[pos]) { pck.push_back(pixels[pos++]); continue; }
			size_t start=pos;
			while (pos<pixels.size() && !pixels[pos] && pos-start<255) ++pos;
			if (pos==pixels.size()) break;
			pck.push_back(254);
			pck.push_back(Uint8(pos-start));
		}
		pck.push_back(255);
	}
	auto dir=freshFolder("Terrain");
	fs::create_directory(dir/"TERRAIN");
	writeNew(dir/"TERRAIN"/fs::u8path(file),pck);
	writeNew(dir/"TERRAIN"/fs::u8path(file.substr(0,file.size()-4)+".TAB"),tab);
	writeMetadata(dir);
	return dir.filename().u8string()+"/TERRAIN/"+file+" + TAB";
}

std::string exportRules(Library &lib, const std::string &sheet, int first,
	const Document &img, const std::vector<int> &cells)
{
	if (singleImage(sheet))
	{
		auto name=sheet.substr(6);
		if (lib.sheetRow(sheet)<0 || first!=0 || !img.fits() || img.count()!=1 ||
			std::any_of(name.begin(),name.end(),[](unsigned char c){ return c<32; }))
			throw Error("Choose one image at frame zero");
		auto original=lib.layout(Key::raw(sheet,0));
		if (img.w!=original.width || img.h!=original.height) throw Error("Single image size mismatch");
		auto dir=freshFolder("Image");
		auto art=dir.filename().u8string()+".png";
		std::ostringstream rules;
		rules << "extraSprites:\n  - type: " << std::quoted(name) << "\n    singleImage: true\n"
			<< "    width: " << img.w << "\n    height: " << img.h << "\n    files:\n      0: SpriterArt/" << art << '\n';
		fs::create_directory(dir/"SpriterArt");
		writeNew(dir/"SpriterArt"/art,encodeImage(img));
		writeText(dir/"Sprites.rul",rules.str());
		writeMetadata(dir);
		return dir.filename().u8string()+"/Sprites.rul";
	}
	if (!img.fits() || sheet.empty() || first<0 || first>10000000 ||
		sheet.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-.")!=std::string::npos)
		throw Error("Check target sheet and starting frame");
	bool exists = lib.sheetRow(sheet)>=0;
	std::string owner;
	// A sparse selection may start far inside a private range, while
	// the sheet itself starts at shared frame zero.
	int anchor=cells.empty() ? 0 : cells.front();
	if (anchor<0 || anchor>=img.count()) throw Error("Invalid cell");
	int local=exists ? lib.localIndex(sheet,first+anchor,owner) : first+anchor;
	int start=local-anchor;
	if (local<0) throw Error("Unknown mod offset. Choose a shared frame or new sheet.");
	auto verify = [&](int i) {
		std::string other;
		if (i<0 || i>=img.count() || start+i<0 || (exists && (lib.localIndex(sheet,first+i,other)!=start+i || other!=owner)))
			throw Error("Range crosses mod offsets. Export a smaller range.");
	};
	if (cells.empty()) for (int i=0; i<img.count(); ++i) verify(i);
	else for (int i : cells) verify(i);
	// A standalone submod gets a new offset. Never promise that a private
	// sprite index will still refer to the parent mod's frame there.
	auto dir = freshFolder(owner.empty() ? "Replacement" : "Owner-fragment");
	std::ostringstream rules;
	rules << "extraSprites:\n  - type: '" << sheet << "'\n";
	if (cells.empty())
	{
		rules << "    width: " << img.w << "\n    height: " << img.h
			<< "\n    subX: " << img.cellW << "\n    subY: " << img.cellH
			<< "\n    files:\n      " << start << ": SpriterArt/sheet.png\n";
		fs::create_directory(dir/"SpriterArt");
		writeNew(dir/"SpriterArt/sheet.png",encodeImage(img));
	}
	else
	{
		rules << "    width: " << img.cellW << "\n    height: " << img.cellH << "\n    files:\n";
		fs::create_directory(dir/"SpriterArt");
		for (int i : cells)
		{
			std::string path = "SpriterArt/frame-"+to_string(start+i)+".png";
			rules << "      " << start+i << ": " << path << '\n';
			writeNew(dir/path,encodeImage({img.cellW,img.cellH,img.cell(i),img.colors}));
		}
	}
	writeText(dir/"Sprites.rul",rules.str());
	if (!owner.empty())
		writeText(dir/"OWNER.txt","Apply in a working copy of "+owner+" at its original mod offset.\n");
	else writeMetadata(dir);
	return dir.filename().u8string() + (owner.empty() ? "   Sprites.rul" : "   For "+owner+" only");
}

namespace
{
bool overlaps(const Edits &a, const Edits &b)
{
	for (const auto &item : a) if (b.count(item.first)) return true;
	return false;
}
}

void EditHistory::forget(View view, const std::string &sheet)
{
	for (auto *stack : {&past,&future})
		stack->erase(std::remove_if(stack->begin(),stack->end(),[&](const auto &patch) {
			return std::any_of(patch.begin(),patch.end(),[&](const auto &entry) {
				return entry.first.view==view && entry.first.sheet==sheet;
			});
		}),stack->end());
}

void EditHistory::record(Edits before)
{
	future.erase(std::remove_if(future.begin(),future.end(),[&](const auto &e){return overlaps(e,before);}),future.end());
	if (past.size()+future.size()>=32) (future.empty() ? past : future).pop_front();
	past.push_back(std::move(before));
}

bool EditHistory::restore(const Key &key, Edits &current, bool redo)
{
	auto &from = redo ? future : past, &to = redo ? past : future;
	auto it = std::find_if(from.rbegin(),from.rend(),[&](const auto &e){return e.count(key);});
	if (it==from.rend()) return false;
	// Never roll back a later individual stroke on a different batch member.
	for (auto j=from.rbegin(); j!=it; ++j) if (overlaps(*j,*it)) return false;
	for (auto &[id,f] : *it)
	{
		std::swap(current[id],f);
		if (current[id].pixels.empty()) current.erase(id);
	}
	to.push_back(std::move(*it));
	from.erase(std::next(it).base());
	return true;
}
}
