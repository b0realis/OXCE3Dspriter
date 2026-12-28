// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteViewer.h"
#include "../Engine/Game.h"
#include "../Engine/Surface.h"
#include "../Mod/Mod.h"
#include "../Mod/RuleInventory.h"
#include "../Mod/RuleItem.h"
#include <sstream>
#include <stdexcept>

namespace OpenXcom::SpriteStudio
{
using std::string;
using std::to_string;
using Error=std::runtime_error;

bool SpriteViewer::changedItem(const string &id) const
{
	return _items.changes.count(id) || _edits.count(Key::inventory(id));
}

void SpriteViewer::syncInventory()
{
	std::vector<string> drafts;
	for (const auto &[id,fields]:_items.changes)
		if (!_game->getMod()->getItem(id)) drafts.push_back(id);
	_library.inventoryDrafts(drafts);
	if (_view==View::Inventory)
	{
		// Creating or undoing a draft can reorder the end of the list.
		_filter.clear();
		filter(std::max(0,_library.inventoryRow(_items.id)));
	}
}

void SpriteViewer::editInventory(Tool tool)
{
	if (_view!=View::Inventory || row()<0 || _pic.pixels.empty()) return;
	if (tool==CopyIcon)
	{
		_copiedIcon=_pic;
		_copiedItem=key().sheet;
		_message="Copied "+_copiedItem+"   Choose another item and Paste art";
		return;
	}
	if (tool==PasteIcon && _copiedIcon.pixels.size()!=_pic.pixels.size())
		throw Error("Copy an equipment image first");
	if (!remember()) return;
	// Whole-icon paste replaces transparent pixels too. Region paste
	// remains available for overlaying a small part of a donor.
	if (tool==PasteIcon) static_cast<Frame &>(_pic)=_copiedIcon;
	else std::fill(_pic.pixels.begin(),_pic.pixels.end(),0);
	_area={};
	_tool=Art;
	storeEdit();
	_message=tool==PasteIcon ? "Copied from "+_copiedItem+"   Undo restores the previous image" : "Blank canvas   Undo restores the previous image";
}

void SpriteViewer::drawInventory()
{
	auto &entry=_library.entries(_view)[row()];
	auto it=_items.changes.find(entry.name);
	auto slots=[&](const string &key,int base){
		return it!=_items.changes.end() && it->second.count(key) ? std::stoi(it->second.at(key)) : base;
	};
	int w=slots("invWidth",entry.gun ? entry.gun->getInventoryWidth() : 1);
	int h=slots("invHeight",entry.gun ? entry.gun->getInventoryHeight() : 1);
	int y=34+10*listLines();
	int half=(_rail-5)/2;
	text(4,y,_rail-7,"Equipment   "+to_string(w)+" x "+to_string(h)+" slots",_accent);
	y+=11;
	// OXCE draws from the top left of an occupied slot. A hand instead
	// centres that footprint inside a 2x3 area, even for narrow weapons.
	using Inv=RuleInventory;
	int sw=Inv::SLOT_W, sh=Inv::SLOT_H;
	for (int hand=0;hand<2;++hand)
	{
		int x=2+hand*(half+1), left=x+(half-32)/2;
		box({x,y,half,48},_dark);
		int dx=hand ? (Inv::HAND_W-w)*sw/2 : 0;
		int dy=hand ? (Inv::HAND_H-h)*sh/2 : 0;
		for (int j=0;j<48;++j) for (int i=0;i<32;++i)
		{
			int u=i-dx,v=j-dy;
			bool inside=hand || (i<w*sw && j<h*sh);
			auto color=inside ? (i%sw && j%sh ? _panel : _muted) : _dark;
			if (u>=0 && v>=0 && u<_pic.width && v<_pic.height && !_pic.pixels.empty())
				if (auto ink=_pic.pixels[v*_pic.width+u]) color=ink;
			_page->setPixel(left+i,y+j,color);
		}
		text(left,y+49,half-3,hand ? "Hand" : "Slots",_muted);
	}
	y+=60;
	button(2,y,half,CopyIcon,"Copy art");
	button(3+half,y,half,PasteIcon,"Paste art",!_copiedIcon.pixels.empty());
	button(2,y+13,half,ClearIcon,"Blank");
	button(3+half,y+13,half,WriteItems,"Write .rul");
}

// One export transaction links art and properties. Shared source indices
// are never overwritten. OXCE relocates each new frame with this submod.
void SpriteViewer::writeItems(const Document *hand)
{
	auto &mod=*_game->getMod();
	ItemChanges changes=_items.changes;
	// Naked private indices would be relocated into this new submod, where
	// the referenced sprite does not exist. Explicit owner references work.
	for (const auto &[id,fields]:changes)
		for (auto pair:{std::pair{"bigSprite","BIGOBS.PCK"},{"handSprite","HANDOB.PCK"},{"floorSprite","FLOOROB.PCK"}})
		{
			auto it=fields.find(pair.first);
			if (it!=fields.end() && it->second.front()!='{' && std::stoi(it->second)>=_library.shared(pair.second))
				throw Error(id+"  "+pair.first+" needs {mod: ID, index: N} for private art");
		}
	std::map<int,const Frame*> icons;
	int next=_library.shared("BIGOBS.PCK");
	for (const auto &[key,frame]:_edits)
	{
		if (key.view!=View::Inventory) continue;
		auto &properties=changes[key.sheet];
		if (properties.count("bigSprite")) throw Error(key.sheet+"   Reset bigSprite or reset the inventory drawing");
		if (frame.pixels.size()!=32*48) throw Error("Expected a 32 x 48 equipment picture");
		if (next>=1000) throw Error("Too many equipment images for one submod");
		properties["bigSprite"]=to_string(next);
		icons[next++]=&frame;
	}
	int first=_library.shared("HANDOB.PCK");
	if (hand)
	{
		if (!hand->fits() || hand->cellW!=32 || hand->cellH!=40 || hand->count()!=8 || first+8>1000)
			throw Error("Select the complete HandOb strip");
		if (changes[_item].count("handSprite")) throw Error("Reset handSprite before assigning a new strip");
		changes[_item]["handSprite"]=to_string(first);
	}
	checkItems(changes,mod);
	auto rules=itemRules(changes);
	auto dir=freshFolder(hand ? "Replacement" : "Items");
	std::ostringstream out;
	if (hand || !icons.empty())
	{
		fs::create_directory(dir/"SpriterArt");
		out<<"extraSprites:\n";
	}
	if (hand)
	{
		out<<"  - type: HANDOB.PCK\n    width: "<<hand->w<<"\n    height: "<<hand->h
			<<"\n    subX: 32\n    subY: 40\n    files:\n      "<<first<<": SpriterArt/sheet.png\n";
		writeNew(dir/"SpriterArt/sheet.png",encodeImage(*hand));
	}
	if (!icons.empty())
	{
		out<<"  - type: BIGOBS.PCK\n    width: 32\n    height: 48\n    files:\n";
		auto colors=gameColors();
		for (auto &[index,frame]:icons)
		{
			string path="SpriterArt/inventory-"+to_string(index)+".png";
			out<<"      "<<index<<": "<<path<<"\n";
			writeNew(dir/path,encodeImage({32,48,frame->pixels,colors}));
		}
	}
	string file=hand ? "Sprites.rul" : "Items.rul";
	writeText(dir/file,out.str()+rules);
	writeMetadata(dir);
	if (hand) show(Panel::Closed);
	_message="SpriteExports/"+dir.filename().u8string()+"/"+file;
}
}
