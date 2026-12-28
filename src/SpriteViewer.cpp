// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteViewer.h"
#include "../Engine/Action.h"
#include "../Engine/CrossPlatform.h"
#include "../Engine/Font.h"
#include "../Engine/Game.h"
#include "../Engine/Options.h"
#include "../Engine/Palette.h"
#include "../Engine/State.h"
#include "../Engine/Unicode.h"
#include "../Mod/Mod.h"
#include "../Mod/RuleInventory.h"
#include "SpriteStage.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <tuple>
#include <stdexcept>
#include <exception>
#ifdef SPRITER_TEST_AUTHORING
#include "../Mod/Unit.h"
#include "../Engine/Screen.h"
#include <cstdio>
#include <cstdlib>
#endif

namespace OpenXcom
{
namespace SpriteStudio
{
using std::to_string;

SpriteViewer::SpriteViewer() :
	_library(_game->getMod(), _game->getLanguage()), _font(_game->getMod()->getFont("FONT_SMALL"))
{
	layoutDisplay();
	_library.observe(_edits);
	add(_page = new Surface(_w, _h));
	for (const auto &[name, pal] : _game->getMod()->getPalettes())
		if (pal && pal->getColorCount() >= 256) _palettes.push_back(name);
	if (_palettes.empty()) _palettes.push_back("Greyscale");
	auto p = std::find(_palettes.begin(), _palettes.end(), "PAL_BATTLESCAPE");
	if (p != _palettes.end()) _paletteIndex = int(p - _palettes.begin());
	// A new strip should have a useful mannequin before the first search.
	const auto &items=_library.entries(View::Hands);
	for (int i=0;i<int(items.size());++i)
		if (items[i].name=="STR_RIFLE" || items[i].name=="STR_JET_HARPOON") { _hand=i; break; }
	palette(0);
	filter();
	draw();
#ifdef SPRITER_TEST_AUTHORING
#include "authoring.inc"
	std::exit(0);
#endif
}

void SpriteViewer::palette(int delta)
{
	_gridDirty = true;
	int count = (int)_palettes.size();
	_paletteIndex = (_paletteIndex + count + delta) % count;
	if (_view==View::Loose && _useImage) _colors = _library.document().colors;
	else if (auto *pal = _game->getMod()->getPalette(_palettes[_paletteIndex], false))
		std::copy_n(pal->getColors(), 256, _colors.begin());
	else
		for (int i = 0; i < 256; ++i) _colors[i] = {Uint8(i), Uint8(i), Uint8(i), 0};
	_baseColors = _colors;
	if (_view!=View::Loose || !_useImage)
		if (auto it = _tints.find(_paletteIndex); it != _tints.end()) _colors = it->second;
	setCustomPalette(_colors.data(), Mod::BATTLESCAPE_CURSOR);
	_page->setPalette(_colors.data());
	// Pick readable UI colours from the selected mod's palette, without
	// reserving any indices which the artist might want to inspect.
	auto nearest = [&](int r, int g, int b) {
		int best = 1000000, index = 1;
		for (int i = 1; i < 256; ++i)
		{
			auto c = _colors[i];
			int d = (r-c.r)*(r-c.r) + (g-c.g)*(g-c.g) + (b-c.b)*(b-c.b);
			if (d < best) { best = d; index = i; }
		}
		return Uint8(index);
	};
	_paper = nearest(10, 14, 24);
	_panel = nearest(34, 48, 65);
	_accent = nearest(63, 225, 209);
	_white = nearest(255, 255, 255);
	_muted = nearest(143, 166, 192);
	_dark = nearest(19, 30, 43);
	// On a one-colour sheet the UI would disappear. Use the profile
	// palette for display only. Never change the copy saved by Save As.
	_fallback=_view==View::Loose && _useImage && (_white==_paper || _accent==_paper);
	if (_fallback)
	{
		auto image=_colors;
		_useImage=false;
		palette(0);
		_useImage=true;
		_fallback=true;
		_colors=_baseColors=image;
	}
	if (!delta) _ink = _white;
}

void SpriteViewer::tint(Tool channel, int delta)
{
	if (!_ink) return;
	if (_view==View::Loose && _useImage) { _message="Image palette locked. Use Edit > Palette to switch."; return; }
	auto &color = _colors[_ink];
	auto &value = channel == Red ? color.r : channel == Green ? color.g : color.b;
	if (SDL_GetModState() & KMOD_SHIFT) delta *= 8;
	int next = std::clamp(int(value) + delta, 0, 255);
	if (next == value || !protect()) return;
	value = Uint8(next);
	_gridDirty = true;
	auto same = [](const SDL_Color &a, const SDL_Color &b) { return a.r == b.r && a.g == b.g && a.b == b.b; };
	if (std::equal(_colors.begin(), _colors.end(), _baseColors.begin(), same)) _tints.erase(_paletteIndex);
	else _tints[_paletteIndex] = _colors;
	setCustomPalette(_colors.data(), Mod::BATTLESCAPE_CURSOR);
	_page->setPalette(_colors.data());
	State::init();
	_message = "RGB   Left +1   Right -1   Shift x8   Right-click Palette to reset";
}

void SpriteViewer::load()
{
	_painting = _panning = _selecting = false;
	_dragAt = -1;
	_area = {};
	_layerOnly = false;
	try
	{
		_selection.fps = _scene == Scene::FPS || _scene == Scene::Pixels;
		_pic = _library.read(_view, row(), facing(), _phase, _selection);
		if (!_pic.count) _play = false;
		else _frame %= _pic.count;
		_phase %= _pic.steps;
		if (_part >= int(_pic.shape.loft.size())) _part = 0;
		if (_tool == ClassicBox && _pic.shape.loft.empty()) _tool = Art;
		_original = _pic;
		// An empty search retains the last model for the Guns tab. Never
		// attach that model's edited pixels to a zero-size placeholder.
		if (!_pic.pixels.empty())
		{
			if (auto it = _edits.find(key()); it != _edits.end()) static_cast<Frame &>(_pic) = it->second;
		}
	}
	catch (const std::exception &error)
	{
		_pic = {};
		_original = {};
		_pic.details = error.what();
		_play = false;
	}
	if (_parts)
	{
		if (!(key()==_parts->pose.layers[_parts->index].id)) _parts.reset();
		else _parts->dirty=true;
	}
	// Playback only needs the active frame. Fetch a reference when paused.
	onion();
}

void SpriteViewer::pause()
{
	if (!_play) return;
	_play = false;
	onion();
}

void SpriteViewer::onion() try
{
	_previous.clear();
	if (!_onion || _play || _pic.pixels.empty()) return;
	if (_parts)
	{
		auto actor=*_returnPose;
		const auto &pose=_parts->pose;
		const auto &part=pose.layers[_parts->index];
		actor.tick=stepInLoop(actor.tick,-1,0,pose.steps-1);
		auto prev=_library.original(actor);
		int i=matchingLayer(pose,part,prev,part.role);
		if (i>=0 && prev.layers[i].w==_pic.width && prev.layers[i].h==_pic.height)
		{
			const auto &id=prev.layers[i].id;
			_previous=edited(id,_library.original(id)).pixels;
			if (_previous.size()!=_pic.pixels.size()) _previous.clear();
		}
		return;
	}
	const bool actor = actorView(_view);
	int frame = actor ? facing() : stepInLoop(facing(), -1, _start, last());
	int tick = actor ? stepInLoop(_phase, -1, 0, _pic.steps-1) : 0;
	if (frame == facing() && tick == _phase) return;
	auto it = _edits.find(keyFor(frame, tick));
	if (it != _edits.end()) _previous = it->second.pixels;
	else
	{
		auto prev = _library.read(_view, row(), frame, tick, _selection);
		if (prev.width == _pic.width && prev.height == _pic.height)
			_previous = std::move(prev.pixels);
	}
	if (_previous.size() != _pic.pixels.size()) _previous.clear();
}
catch (const std::exception &) { _message = "Previous frame unavailable"; }

void SpriteViewer::nextEdit()
{
	if (_edits.empty()) { _message = "No changed frames"; return; }
	auto it = row() < 0 ? _edits.begin() : _edits.upper_bound(key());
	if (it == _edits.end()) it = _edits.begin();
	switchTo(it->first);
	_message = "Changed frame   J for next   Hold Tab for original";
}

void SpriteViewer::filter(int index, int frame, int phase)
{
	_matches.clear();
	const auto &entries = _library.entries(_view);
	for (int i = 0; i < (int)entries.size(); ++i)
		if ((!_largeOnly || _library.large(i)) && (_filter.empty() || entries[i].search.find(_filter) != std::string::npos)) _matches.push_back(i);
	_first = 0;
	select(index, frame, phase);
}

void SpriteViewer::bindHand(int index)
{
	_hand=index;
	auto *gun=_library.entries(View::Hands).at(index).gun;
	auto &guns=_library.entries(View::Guns);
	_selection.gun=-1;
	for (int i=0;i<int(guns.size());++i) if (guns[i].gun==gun) { _selection.gun=i; break; }
}

void SpriteViewer::select(int index, int frame, int phase)
{
	_parts.reset();
	_index = std::clamp(index, 0, std::max(0, (int)_matches.size() - 1));
	if (_linkedUnit && (row()<0 || row()!=_library.sheetRow(_library.entries(View::Unit).at(_linkedUnit->row).sheet)))
		_linkedUnit.reset();
	int lines=listLines();
	_first = std::clamp(_first, std::max(0, _index - lines + 1), _index);
	if (row() >= 0)
	{
		if (_view == View::Unit || _view == View::Frames) _selection.model = row();
		if (_view == View::Guns) _selection.gun = row();
		if (_view == View::Hands) bindHand(row());
	}
	if (frame >= 0) _frame = frame;
	else if (raw()) _frame = 0;
	_phase = phase;
	_start = _zoom = 0;
	_end = -1;
	_dx = _dy = 0;
	load();
}

std::string SpriteViewer::filename(bool sequence) const
{
	const auto &e = _library.entries(_view)[row()];
	std::string name = e.name;
	if (actorView(_view))
	{
		name = _library.entries(View::Unit)[_selection.model].name + "-" +
			poses[int(_view == View::Guns ? Pose::Fire : _selection.pose)];
		if (_selection.gun >= 0) name += "-" + _library.entries(View::Guns)[_selection.gun].name + (_selection.left ? "-L" : "");
		name += _selection.fps ? "-eye" : "-iso";
	}
	// A readable label is useful outside the editor. It must remain a single
	// filename even for mod IDs containing slashes or other path syntax.
	for (char &c : name)
		if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9') && c != '-') c = '_';
	name = "sprite-" + name.substr(0, 88);
	if (!raw()) return name + "-d" + to_string(facing());
	if (sequence) return name + "-f" + to_string(e.first + _start) + "-" + to_string(e.first + last());
	return name + "-f" + to_string(e.first + _frame);
}

void SpriteViewer::exportPng(bool all)
{
	if (row() < 0 || !_pic.count || (!all && _pic.pixels.empty())) { _message = "Select a non-empty frame"; return; }
	std::string name = filename(all);
	if (!all) { _message = savePng(_pic, _colors, name + (actorView(_view) ? "-t" + to_string(_phase+1) : "")); return; }
	try
	{
		if (_view == View::Atlas)
		{
			Picture atlas = _library.atlas();
			for (const auto &[id, edit] : _edits)
			{
				const auto &[view, r, f, phase, pose, gun, fps, sheet, left] = id;
				if (view != View::Atlas) continue;
				for (int y = 0; y < 32; ++y)
					std::copy_n(edit.pixels.data() + y * 64, 64, atlas.pixels.data() + (r * 32 + y) * 512 + f * 64);
			}
			_message = savePng(atlas, _colors, "Turrets");
			return;
		}
		auto doc=currentSheet(true);
		Picture result;
		result.width=doc.w;
		result.height=doc.h;
		result.pixels=std::move(doc.pixels);
		_message=savePng(result,_colors,name+"-sheet");
	}
	catch (const std::exception &e) { _message = e.what(); }
}

bool SpriteViewer::protect()
{
	if (_view == View::Loose)
	{
		if (!_looseBackup) backupLoose(fs::u8path(_library.document().path));
		_looseBackup = true;
		_message = "In memory   Ctrl/Cmd+S saves a copy";
		return true;
	}
	return _backups.protect(_original, _colors, _message);
}

bool SpriteViewer::remember()
{
	pause();
	if (!protect()) return false;
	Edits before;
	snapshot(key(),before);
	_pixelHistory.record(std::move(before));
	return true;
}

void SpriteViewer::storeEdit()
{
	if (_parts) _parts->dirty=true;
	if (_pic == _original) _edits.erase(key());
	else _edits[key()] = _pic;
}

void SpriteViewer::undo(bool redo)
{
	if (row()<0) return;
	if (_pixelHistory.restore(key(), _edits, redo)) load();
	else _message = redo ? "Nothing to redo on this frame" : "Nothing to undo on this frame";
}

void SpriteViewer::shift(int dx, int dy)
{
	if (_pic.pixels.empty() || (!dx && !dy)) return;
	const int w = _pic.width, h = _pic.height;
	if (_tool == Ground)
	{
		for (int y=0; y<h; ++y)
			for (int x=0; x<w; ++x)
				if (_pic.pixels[y*w+x] && (x+dx<0 || x+dx>=w || y+dy<0 || y+dy>=h))
				{
					_message = "That move would clip the artwork. Use a smaller offset.";
					return;
				}
	}
	auto moved = _pic.shifted(w, dx, dy);
	if (moved == _pic || !remember()) return;
	static_cast<Frame &>(_pic) = std::move(moved);
	storeEdit();
}

int SpriteViewer::pixel(int x, int y) const
{
	if (!_zoom || _pic.pixels.empty() || !viewport().contains(x, y) || x < _x || y < _y) return -1;
	x = (x - _x) / _zoom;
	y = (y - _y) / _zoom;
	return x < _pic.width && y < _pic.height ? y * _pic.width + x : -1;
}

void SpriteViewer::stroke(int x, int y, bool replace)
{
	const int at = pixel(x, y);
	if (at < 0) return;
	pause();
	if (replace && _tool != RealBox)
	{
		Uint8 old = _pic.pixels[at];
		if (old == _ink || !remember()) return;
		std::replace(_pic.pixels.begin(), _pic.pixels.end(), old, _ink);
	}
	else
	{
		// Interpolate between mouse events, with one undo step per drag.
		int from = _painting ? pixel(_mouseX, _mouseY) : at;
		if (from < 0) from = at;
		int ax = from % _pic.width, ay = from / _pic.width;
		int dx = at % _pic.width - ax, dy = at / _pic.width - ay;
		int n = std::max({1, std::abs(dx), std::abs(dy)});
		_painting = true;
		bool changed = false;
		for (int i = 0; i <= n; ++i)
		{
			int index = (ay + std::lround(double(dy)*i/n))*_pic.width + ax + std::lround(double(dx)*i/n);
			// A realistic sprite hit is a non-zero pixel. Adding a hit over
			// existing art must preserve that pixel's original palette index.
			if (_tool == RealBox && ((!_pic.effects.empty() && _pic.effects[index]) ||
				(!_clear && _ink && _pic.pixels[index]))) continue;
			Uint8 ink = _tool == RealBox && _clear ? 0 : _ink;
			if (_pic.pixels[index] == ink) continue;
			// Don't burn a history slot or clear redo for a no-op drag.
			if (!_recorded && !remember()) { _painting = false; return; }
			_recorded = changed = true;
			_pic.pixels[index] = ink;
		}
		if (!changed) return;
	}
	storeEdit();
}

void SpriteViewer::box(Rect r, Uint8 color)
{
	int end = std::min(_w, r.x + r.w);
	r.x = std::max(0, r.x);
	if (end <= r.x) return;
	for (int y = std::max(0, r.y); y < std::min(_h, r.y + r.h); ++y)
		std::fill_n(_page->getRaw(r.x, y), end - r.x, color);
}

void SpriteViewer::text(int x, int y, int width, const std::string &str, Uint8 color, bool wrap)
{
	int left = x;
	for (auto ch : Unicode::convUtf8ToUtf32(str))
	{
		if (y>=_h) return;
		int step = _font->getCharSize(ch).w;
		if (x + step > left + width || ch == '\n')
		{
			if (!wrap) return;
			y += 10;
			x = left;
		}
		if (y>=_h) return;
		if (ch == '\n') continue;
		if (ch != ' ')
		{
			auto glyph = _font->getChar(ch);
			auto r = *glyph.getCrop();
			for (int j = 0; j < r.h; ++j)
				for (int i = 0; i < r.w; ++i)
					{
						// Font shades above two are the shadow, not the letter.
						Uint8 shade = glyph.getSurface()->getPixel(r.x + i, r.y + j);
						if (shade && shade <= 2) _page->setPixel(x + i, y + j, color);
					}
		}
		x += step;
	}
}

void SpriteViewer::button(int x, int y, int w, Tool tool, const std::string &title, bool active)
{
	Rect r{x, y, w, 11};
	_buttons.push_back({r, tool});
	box(r, active ? _accent : _panel);
	int span = 0;
	for (auto c : Unicode::convUtf8ToUtf32(title)) span += _font->getCharSize(c).w;
	text(x + std::max(2, (w - span) / 2), y + 1, w - 3, title, active ? _paper : _white);
}

// A contact strip makes a reversed facing, stray pixel or jumping foot
// visible without having to spin the sprite. Click any cell to inspect it.
int SpriteViewer::stripHeight() const
{
	if ((handView() || (_view==View::Loose && fourView())) && row()>=0 && _canvas.w>=256) return 46;
	return _view == View::Atlas && row() >= 0 && _canvas.w >= 8 * 32 && _h >= 260 ?
		(_canvas.w >= 512 ? 32 : 16) + 6 : 0;
}

void SpriteViewer::drawStrip()
{
	if (!stripHeight()) return;
	int cell = _canvas.w / 8, y = _canvas.y + _canvas.h - stripHeight();
	if (_view!=View::Atlas)
	{
		for (int dir=0;dir<8;++dir)
		{
			auto id=keyFor((_frame/8)*8+dir,0);
			auto frame=edited(id,_library.original(id));
			int left=_canvas.x+dir*cell;
			box({left,y,cell-1,42},_panel);
			if (frame.pixels.size()==32*40)
				for (int j=0;j<40;++j) for (int i=0;i<32;++i)
					if (auto c=frame.pixels[j*32+i]) _page->setPixel(left+(cell-32)/2+i,y+1+j,c);
			if (_edits.count(id)) box({left+1,y+1,3,3},_accent);
			if (_frame%8==dir) box({left,y+43,cell-1,2},_accent);
		}
		return;
	}
	int step = cell < 64 ? 2 : 1;
	for (int dir = 0; dir < 8; ++dir)
	{
		if (_stripRow != row()) _strip[dir] = _library.read(View::Atlas, row(), dir, 0).pixels;
		auto edit = _edits.find(keyFor(dir, 0));
		const Pixels &pixels = edit == _edits.end() ? _strip[dir] : edit->second.pixels;
		int left = _canvas.x + cell * dir;
		box({left, y, cell - 1, stripHeight() - 3}, _panel);
		if (edit != _edits.end()) box({left+1, y+1, 3, 3}, _accent);
		if (facing() == dir) box({left, y + stripHeight() - 2, cell - 1, 2}, _accent);
		for (int j = 0; j < 32; j += step)
			for (int i = 0; i < 64; i += step)
				if (Uint8 c = pixels[j*64+i]) _page->setPixel(left + (cell - 64 / step) / 2 + i / step, y + 1 + j / step, c);
	}
	_stripRow = row();
}

int SpriteViewer::groundX() const
{
	return _pic.feetX >= 0 ? _pic.feetX : _pic.width/2;
}

int SpriteViewer::groundY() const
{
	return _pic.feetY >= 0 ? _pic.feetY : _pic.height-1;
}

Shape SpriteViewer::shape() const
{
	auto result = _pic.shape;
	auto it = _shapes.find(_pic.armor);
	if (it != _shapes.end()) result.apply(it->second);
	return result;
}

void SpriteViewer::adjustShape(Tool tool, int delta)
{
	auto value = shape();
	if (value.loft.empty()) return;
	if (tool == Part) { _part = (_part + int(value.loft.size()) + delta) % int(value.loft.size()); return; }
	auto existing = _shapes.find(_pic.armor);
	Shape before = existing == _shapes.end() ? Shape{} : existing->second;
	auto changes = before;
	switch (tool)
	{
	case Stand: changes.stand = std::clamp(value.stand+delta, 1, std::max(1,25-value.lift)); break;
	case Kneel: changes.kneel = std::clamp(value.kneel+delta, 0, std::max(0,25-value.lift)); break;
	case Lift: changes.lift = std::clamp(value.lift+delta, 0, std::max(0,25-std::max(value.stand,value.kneel))); break;
	case Loft:
	{
		int count = int(_game->getMod()->getVoxelData()->size()/16);
		changes.loft = value.loft;
		if (count) changes.loft[_part] = (value.loft[_part]+count+delta)%count;
		break;
	}
	default: break;
	}
	Shape adjusted = value;
	adjusted.apply(changes);
	if (adjusted.stand == value.stand && adjusted.kneel == value.kneel && adjusted.lift == value.lift &&
		adjusted.loft == value.loft) return;
	if (!protect()) return;
	_history.record(_pic.armor, before);
	_shapes[_pic.armor] = std::move(changes);
	_message = "Classic   " + _pic.armor + "   Left +1   Right -1   Rules saves an armour override";
}

void SpriteViewer::drawTools(int x, int y, int width)
{
	int half = width/2;
	button(x,y,half-1,Art,"Art",_tool == Art);
	button(x+half,y,half,Ground,"Ground",_tool == Ground);
	if (!_pic.shape.loft.empty()) button(x,y+12,half-1,ClassicBox,_shapes.count(_pic.armor) ? "Classic *" : "Classic",_tool == ClassicBox);
	button(x+half,y+12,half,RealBox,"Realistic",_tool == RealBox);
	if (_tool == ClassicBox && !_pic.shape.loft.empty())
	{
		auto s = shape();
		button(x,y+25,half-1,Stand,"Stand " + to_string(s.stand));
		button(x+half,y+25,half,Kneel,"Kneel " + to_string(s.kneel));
		button(x,y+37,half-1,Lift,"Lift " + to_string(s.lift));
		button(x+half,y+37,half,Part,"Part " + to_string(_part));
		button(x,y+49,half-1,Loft,"Loft " + to_string(s.loft[_part]));
		button(x+half,y+49,half,Rules,"Rules");
		text(x,y+62,width,"Left +    Right -",_muted);
	}
	if (_tool == Ground)
		text(x,y+26,width,"Click the sole to align\nArrows nudge 1 px\nX " + to_string(groundX()) + "  Y " + to_string(groundY()),_muted,true);
	if (_tool == RealBox)
	{
		button(x,y+25,width,Mask,"Export mask");
		text(x,y+39,width,"Solid = visible\nLeft adds ink\nRight clears",_muted,true);
	}
}

// A fixed cross marks the sprite origin. Classic's inset is the precise
// top-down footprint. Its projection is a guide at the preview's scale.
void SpriteViewer::guides(Rect v)
{
	int cx = _x + groundX()*_zoom + _zoom/2;
	int cy = _y + std::min(_pic.height-1,groundY())*_zoom + _zoom/2;
	auto dot = [&](int x, int y, Uint8 color) {
		if (v.contains(x,y)) _page->setPixel(x,y,color);
	};
	if (_tool == ClassicBox && !_pic.shape.loft.empty())
	{
		auto s = shape();
		auto &data = *_game->getMod()->getVoxelData();
		const int side = s.side(), step = std::min(4,64/side);
		_footprint = {v.x+3,v.y+3,side*step,side*step};
		// Project each solid column. Adjacent columns share their top and
		// bottom edges, so only the outer contour needs a full-strength line.
		const double angle = (1 + (_scene == Scene::Iso3D ? _angle : 0))*0.7853981634;
		const double c = std::cos(angle), sn = std::sin(angle);
		double slope = _scene == Scene::FPS ? 0. : _scene == Scene::Iso3D ? 0.68 : 0.5;
		int height = _pic.kneeling ? s.kneel : s.stand;
		std::vector<int> top(v.w,v.h), bottom(v.w,-1);
		for (int y=0; y<side; ++y)
			for (int x=0; x<side; ++x)
			{
				if (!s.occupied(data,x,y)) continue;
				double u = x+0.5-side/2, d = y+0.5-side/2;
				int px = cx-v.x + int(std::lround((u*c+d*sn)*1.414214*_zoom));
				int py = cy-v.y + int(std::lround(((d*c-u*sn)*1.414214*slope-s.lift)*_zoom));
				for (int k=std::max(0,px-_zoom/2); k<std::min(v.w,px+_zoom/2+1); ++k)
				{
					top[k] = std::min(top[k],py-height*_zoom);
					bottom[k] = std::max(bottom[k],py);
				}
			}
		for (int i=0; i<v.w; ++i)
			for (int j=std::max(0,top[i]); j<=std::min(v.h-1,bottom[i]); ++j)
			{
				bool edge = j == top[i] || j == bottom[i] || !i || i == v.w-1 ||
					j < top[i-1] || j < top[i+1] || j > bottom[i-1] || j > bottom[i+1];
				if (edge || !((i+j)%7)) dot(v.x+i,v.y+j,_accent);
			}
		box(_footprint,_paper);
		for (int y=0; y<side; ++y)
			for (int x=0; x<side; ++x)
			{
				bool current = s.part(x,y)==_part;
				box({_footprint.x+x*step,_footprint.y+y*step,step-1,step-1},
					s.occupied(data,x,y) ? (current ? _accent : _white) : (current ? _panel : _dark));
			}
	}
	if (_tool == Ground || _tool == ClassicBox)
	{
		for (int i=v.x; i<v.x+v.w; i+=3) dot(i,cy,_accent);
		for (int i=v.y; i<v.y+v.h; i+=3) dot(cx,i,_accent);
		for (int i=-5; i<=5; ++i) { dot(cx+i,cy,_white); dot(cx,cy+i,_white); }
	}
}

int SpriteViewer::fitZoom(Rect v) const
{
	if (_pic.pixels.empty()) return 0;
	int height = _pic.height + (_scene == Scene::Pixels ? 0 : 10);
	return std::clamp(std::min(v.w / _pic.width, v.h / height), 1, 48);
}

void SpriteViewer::drawCanvas()
{
	const Rect v = viewport();
	drawStrip();
	box({_canvas.x, _canvas.y, _canvas.w, _canvas.h - stripHeight()}, _dark);
	if (_pic.pixels.empty())
	{
		std::string reason = row() < 0 ? "No matches" : "Empty frame";
		if (!_pic.details.empty()) reason = _pic.details;
		text(v.x + 5, v.y + 5, v.w - 10, reason, _muted, true);
		return;
	}
	bool staged = _scene != Scene::Pixels;
	if (!_zoom) _zoom = fitZoom(v);
	_x = v.x + (v.w - _pic.width * _zoom) / 2 + _dx;
	_y = v.y + (v.h - _pic.height * _zoom) / 2 + _dy;
	if (staged)
	{
		int foot = _x-v.x + groundX()*_zoom;
		int ground = _pic.feetY < 0 && _tool != Ground ? v.h*3/4 : _y-v.y + groundY()*_zoom;
		drawStage(*_page, v, _scene, _angle, _zoom, foot, std::clamp(ground, v.h/2, v.h-1), _colors);
	}
	const bool grid = _grid.visible && !_peek;
	const int stepX = PixelGrid::interval(_grid.width, _zoom);
	const int stepY = PixelGrid::interval(_grid.height, _zoom);
	if (grid && _gridDirty)
	{
		// Blend once per palette or colour change, never per canvas pixel.
		_gridBlend = _grid.blend(_colors);
		_gridDirty = false;
	}
	if (grid && _grid.numbers) drawRulers(v, stepX, stepY);
	const int left = std::max(_x, v.x);
	const int firstLine = _x + (left - _x + stepX - 1) / stepX * stepX;
	for (int y = std::max(_y, v.y); y < std::min(_y + _pic.height * _zoom, v.y + v.h); ++y)
	{
		auto *line = _page->getRaw(0, y);
		int sy = (y - _y) / _zoom;
		const bool gridRow = grid && (y - _y) % stepY == 0;
		int gridX = firstLine;
		for (int x = left; x < std::min(_x + _pic.width * _zoom, v.x + v.w); ++x)
		{
			int sx = (x - _x) / _zoom;
			int index = sy*_pic.width+sx;
			Uint8 color = _peek ? _original.pixels[index] : _pic.pixels[index];
			if (!_peek && _layerOnly && _layer<int(_pic.layers.size()))
			{
				auto &part=_pic.layers[_layer];
				int u=sx-part.x,vv=sy-part.y;
				color=u>=0 && vv>=0 && u<_solo.width && vv<_solo.height ? _solo.pixels[vv*_solo.width+u] : 0;
			}
			// Only reveal the uncovered parts of the preceding pose. Neither
			// the guide nor the source comparison ever modifies the artwork.
			if (!_peek && (_tool == Art || _tool == Ground) && !color && !_previous.empty() &&
				_previous[index] && !((x+y)&1)) color = _accent;
			// Show the pose through transparent pixels only. Sampling and painting
			// still see the source cell, even where an arm is behind the torso.
			if (_parts && _partGuide && !_peek && !color && !((x+y)&1))
			{
				const auto &pose=_parts->pose;
				const auto &part=pose.layers[_parts->index];
				int u=sx+part.x, v=sy+part.y;
				if (u>=0 && v>=0 && u<pose.width && v<pose.height) color=pose.pixels[v*pose.width+u];
			}
			if (!_peek && _tool == RealBox && _pic.solid(sy*_pic.width+sx))
			{
				bool edge = !sx || !sy || sx==_pic.width-1 || sy==_pic.height-1;
				int pos = sy*_pic.width+sx;
				if (edge || !_pic.solid(pos-1) || !_pic.solid(pos+1) || !_pic.solid(pos-_pic.width) ||
					!_pic.solid(pos+_pic.width) || !((x+y)%5)) color = _accent;
			}
			if (_area && _area.has(index,_pic.width))
			{
				if (sx==_area.x || sy==_area.y || sx+1==_area.x+_area.w || sy+1==_area.y+_area.h ||
					!_area.has(index-1,_pic.width) || !_area.has(index+1,_pic.width) ||
					!_area.has(index-_pic.width,_pic.width) || !_area.has(index+_pic.width,_pic.width))
				{
					if ((x-_x)%_zoom==0 || (y-_y)%_zoom==0) color = (x+y)%4<2 ? _accent : _white;
				}
				else if (!((x+y)%7)) color=_accent;
			}
			if (!color) color = staged ? line[x] : (((sx / 4 + sy / 4) & 1) ? _paper : _panel);
			if (grid && (gridRow || x == gridX))
			{
				color = _gridBlend[color];
				if (x == gridX) gridX += stepX;
			}
			// Slot boundaries stay fixed to the game's cells and take priority in empty space.
			if (_view==View::Inventory && _slotGrid && !_peek &&
				((x-_x)%(RuleInventory::SLOT_W*_zoom)==0 || (y-_y)%(RuleInventory::SLOT_H*_zoom)==0) && !_pic.pixels[index]) color=_muted;
			line[x] = color;
		}
	}
	if (!_peek) guides(v);
}

void SpriteViewer::draw()
{
	_buttons.clear();
	if (_menu!=Panel::Closed) { drawPanel(); return; }
	_footprint = {};
	box({0, 0, _w, _h}, _paper);
	button(2, 2, 37, Atlas, "FPS art", _view == View::Atlas);
	button(40, 2, 32, Units, "Units", _view == View::Unit);
	button(73, 2, 37, Frames, "Frames", _view == View::Frames);
	button(111, 2, 39, Effects, "Effects", _view == View::Effects);
	button(151, 2, 37, Sheets, "Sheets", _view == View::Sheets);
	button(189, 2, 33, Guns, "Guns", _view == View::Guns);
	button(224, 2, 25, FileMenu, "File");
	button(250, 2, 26, EditMenu, "Edit",_tool==Choose);
	button(278,2,40,HandObs,"HandObs",handView());
	button(319,2,32,ItemMenu,"Items",!_items.changes.empty());
	button(352,2,22,Large,"2x2",_largeOnly);
	button(375,2,39,TerrainTab,"Terrain",terrainSheet(key().sheet));
	if (_w>=695) text(419,3,_w-623,"OXCE3Dspriter",_accent);
	if (_w>=618)
	{
		button(_w - 202, 2, 30, Info, "Info", _info);
		button(_w - 171, 2, 45, Backup, "Backup");
	}
	int tools=std::max(415,_w-125), mid=(tools+_w-42)/2;
	if (_w<525)
	{
		button(415,2,21,Export,"PNG");
		button(437,2,22,Sheet,"Set");
		button(460,2,_w-462,Close,_confirm ? "!!" : "X");
	}
	else
	{
		button(tools,2,mid-tools-1,Export,"Export");
		button(mid,2,_w-43-mid,Sheet,"Sheet");
		button(_w - 42, 2, 40, Close, _confirm ? "Discard" : "Close");
	}
	box({2, 15, _w - 4, 1}, _accent);

	if (_info)
	{
		std::string title = row() < 0 ? "No selection" : _library.entries(_view)[row()].name;
		text(7, 21, _w - 14, title, _accent);
		text(7, 35, _w - 14, _pic.details + "\n" + _pic.source + "\n" +
			to_string(_pic.width) + " x " + to_string(_pic.height) + "   " + (_view==View::Loose && _useImage ? "Embedded" : _palettes[_paletteIndex]) +
			"   Indexed, zero transparent\n\n"
			"File   Open / New / Save As / Save All     Edit   Selection / Clipboard\n"
			"K   Items    HandObs   Held items    2x2   1 to 4 edit hull tiles    R returns\n"
			"F   Overview     L   Layers     D   Parts     R   Pose     M   Sequence     S   Box select\n"
			"Up/down   Select     Left/right   Turn or step     Space   Play\n"
			"Click   Paint     Right   Pick     Shift+click   Replace index\n"
			"Shift+arrows   Move pixels     Wheel   Zoom     Middle   Pan\n"
			"Z / Y   Undo / redo     G   Grid   Shift G   Setup     P   Palette     E   Erase\n"
			"O   Previous frame overlay     Hold Tab   Original art     J   Next edited frame\n"
			"Ctrl/Cmd + S   Save As in document or export frame    Add Shift for sheet\n"
			"RGB   Left +1   Right -1   Shift x8   Right-click Palette to reset\n"
			"Export   Current frame     Sheet   Atlas or clip with edits\n"
			"V   Scene     [ ]   Orbit 3DIso     A   Pose     , .   Step     B N   Clip bounds\n"
			"H   Art / ground / Classic / Realistic   Click the sole to align. Rules saves Classic.\n"
			"Backup   Copy originals    Ctrl or Cmd + Alt + S   Save All\n"
			"Output   " + Options::getUserFolder() + "SpriteExports/\n" +
			"Session changes   " + to_string(_edits.size()) + " frames    " + to_string(_shapes.size()) +
			" armours    " + to_string(_tints.size()) + " palettes", _white, true);
		return;
	}
	const auto &entries = _library.entries(_view);
	refreshParts();
	if (_parts) drawParts();
	else
	{
		bool categories=_view==View::Sheets && !_find;
		button(2,19,_rail-3-(categories ? 78 : 0),Search,_filter.empty() && !_find ? "Search /" : _filter+(_find ? "_" : ""),_find);
		if (categories)
		{
			button(_rail-77,19,36,ImagesOnly,"Images",_filter.find("IMAGE/")==0);
			button(_rail-40,19,39,TerrainOnly,"Terrain",_filter.find("TERRAIN/")==0);
		}
		for (int i = 0; i < listLines() && i + _first < (int)_matches.size(); ++i)
		{
			const auto &entry = entries[_matches[i + _first]];
			int y = 33 + i * 10;
			bool on = _index == i + _first;
			if (on) box({2, y - 1, _rail - 3, 10}, _panel);
			text(4, y, _rail - 7, entry.name.substr(entry.name.find("STR_") == 0 ? 4 : 0), on ? _accent : _white);
		}
		drawAssembly();
		text(4, _h - 30, _rail - 6, to_string(_matches.empty() ? 0 : _index + 1) + " / " + to_string(_matches.size()), _muted);
	}

	int x = _right + 2, width = _w - x - 2, half = width / 2;
	button(x, 19, width, PaletteNext, _tints.count(_paletteIndex) ? "Palette * >" : "Palette >");
	for (int i = 0; i < 256; ++i)
	{
		int a = x + (i % 16) * _swatch, b = 33 + (i / 16) * _swatch;
		if (i == _ink) box({a, b, _swatch, _swatch}, _white);
		int edge = i == _ink ? 1 : 0;
		box({a + edge, b + edge, _swatch - 2 * edge, _swatch - 2 * edge}, i ? Uint8(i) : _panel);
	}
	int y = 36 + 16 * _swatch;
	if (_gridOptions) drawGridOptions(x, y, width);
	else
	{
		auto rgb = _colors[_ink];
		box({x, y, 10, 9}, _ink ? _ink : _panel);
		text(x + 13, y, width - 13, _ink ? "#" + to_string(_ink) : "Clear", _white);
		int third = width / 3;
		button(x, y + 9, third - 1, Red, to_string(rgb.r));
		button(x + third, y + 9, third - 1, Green, to_string(rgb.g));
		button(x + third * 2, y + 9, width - third * 2, Blue, to_string(rgb.b));
		button(x, y + 21, half - 1, Erase, "Erase", !_ink);
		button(x + half, y + 21, width - half - 13, Grid, "Grid", _grid.visible);
		button(x + width - 12, y + 21, 12, GridOptions, "...");
		button(x, y + 34, half - 1, Undo, "Undo");
		button(x + half, y + 34, half, Reset, "Reset");
		button(x, y + 47, 15, Smaller, "-");
		button(x + 16, y + 47, width - 32, Fit, "Fit");
		button(x + width - 15, y + 47, 15, Bigger, "+");

		if (_view==View::Inventory) button(x,y+60,width,EditMenu,"Select",_tool==Choose);
		else drawTools(x,y+60,width);
	}
	const Rect &v = _canvas;
	int end = v.x+v.w;
	if (row()>=0) { end-=63; button(end,18,62,BrowseSheet,"Overview   F"); }
	if (!_edits.empty()) { end-=57; button(end,18,56,BrowseEdits,"Edits "+to_string(_edits.size())+" >"); }
	if (actorView(_view))
	{
		end-=44; button(end,18,43,LayerMenu,"Layers");
		if (!_pic.layers.empty() && _pic.layers.front().id.view==View::Sheets)
		{
			end-=42; button(end,18,41,Parts,"Parts");
		}
	}
	if (row() >= 0) text(v.x,19,end-v.x-2,std::string(_peek ? "ORIGINAL   " : _edits.count(key()) ? (actorView(_view) ? "* FLAT   " : "*   ") : "") + entries[row()].name,_accent);
	if (_view==View::Inventory)
	{
		button(v.x,30,62,ItemMenu,"Item rules   K");
		button(v.x+64,30,52,SlotGrid,"Slot grid",_slotGrid);
		text(v.x+121,32,v.w-121,"BIGOBS.PCK   32 x 48",_muted);
		drawCanvas();
		text(v.x,_h-42,v.w,_copiedItem.empty() ? "Copy art keeps the whole picture, including transparent pixels." : "Copied   "+_copiedItem,_white);
		text(v.x,_h-29,v.w,"New frame on export    Tab   Original    "+to_string(_zoom)+"x",_accent);
		text(4,_h-19,_w-8,_palettes[_paletteIndex]+"   "+_pic.details,_muted);
		drawStatus();
		return;
	}
	button(v.x, 30, 36, PixelMode, "Pixels", _scene == Scene::Pixels);
	button(v.x+37, 30, 43, Classic, "Classic", _scene == Scene::Classic);
	button(v.x+81, 30, 38, Iso3D, "3DIso", _scene == Scene::Iso3D);
	button(v.x+120, 30, 29, FPS, "FPS", _scene == Scene::FPS);
	if (_scene == Scene::Iso3D) button(v.x+150, 30, 42, Rotate, "Orbit " + to_string(_angle));
	button(v.x+v.w-41, 30, 41, Onion, "Onion", _onion);
	drawCanvas();
	y = _h - 44;
	button(v.x, y, 14, Prev, "<");
	button(v.x + 16, y, 14, Next, ">");
	button(v.x + 32, y, 29, Play, _play ? "Stop" : "Play", _play);
	const char *rates[] = {"0.5x", "1x", "2x"};
	button(v.x+v.w-36, y, 36, Speed, rates[_speed], _speed != 1);
	bool actor = actorView(_view);
	if (actor)
	{
		if (_view == View::Unit) button(v.x + 63, y, 44, CyclePose, poses[int(_selection.pose)]);
		button(v.x+109, y, 16, StepBack, "-");
		button(v.x+126, y, 16, StepNext, "+");
		text(v.x+146, y+1, v.w-184, to_string(_phase+1)+"/"+to_string(_pic.steps), _accent);
	}
	else if (_parts)
	{
		button(v.x+64,y,18,StepBack,"-");
		button(v.x+84,y,18,StepNext,"+");
		text(v.x+106,y+1,v.w-144,_parts->pose.layers[_parts->index].name,_accent);
	}
	else if (raw()) text(v.x+65, y+1, v.w-103, "B " + to_string(_start) + "    N " + to_string(last()), _accent);
	std::string frame = raw() ? "Frame " : "Dir ";
	text(v.x, y + 14, v.w, frame + to_string(facing()) + "/" + to_string(std::max(0, _pic.count - 1)) + "   " +
		to_string(_pic.width) + "x" + to_string(_pic.height) + "   " + to_string(_zoom) + "x", _white);
	box({2, _h - 21, _w - 4, 1}, _panel);
	text(4, _h - 19, _w - 8, (_fallback ? "Game preview / embedded output" : _view==View::Loose && _useImage ? "Embedded" : _palettes[_paletteIndex]) + "   " + _pic.details, _muted);
	drawStatus();
}

void SpriteViewer::drawStatus()
{
	box({0, _h-10, _w, 10}, _paper);
	int at = pixel(_mouseX, _mouseY);
	std::string status = _view==View::Inventory ? "Equipment art   K opens item rules   Write .rul saves edited pictures with item overrides" : _pic.source;
	if (_area) status = "Selection  "+to_string(_area.w)+" x "+to_string(_area.h)+"    Drag or arrows to move    Edit for tools    Esc clears";
	else if (_layerOnly) status = "Isolated source   Click to edit    L layers    Esc returns";
	else if (_peek) status = "Original artwork   Release Tab to return to your edits";
	else if (at >= 0 && _tool == Ground) status = "Click the sole to centre it at the cross. Arrows move by one pixel.";
	else if (at >= 0 && _tool == ClassicBox) status = "Top view at left. Pick a tile, then Loft. Rules exports the armour.";
	else if (at >= 0 && _tool == RealBox) status = "Left adds solid pixels. Right clears them. Export mask saves the silhouette.";
	else if (at >= 0)
	{
		auto index = _pic.pixels[at];
		auto c = _colors[index];
		status = "X " + to_string(at % _pic.width) + "  Y " + to_string(at / _pic.width) + "  #" +
			to_string(index) + (index ? "   RGB " + to_string(c.r) + " " + to_string(c.g) + " " + to_string(c.b) : "   Transparent");
		if (index != _original.pixels[at]) status += "   Was #" + to_string(_original.pixels[at]);
		status += "     Right click to pick    Tab for original";
	}
	else if (_parts) status="Up/Down   Part     Left/Right   Turn     ,/.   Step     Space   Play     R   Pose";
	text(4, _h - 10, _w - 8, _message.empty() ? status : _message, _accent);
}

void SpriteViewer::command(Tool tool, int delta)
{
	_find = tool == Search;
	_painting = _panning = false;
	if (tool != Play && tool != Speed && (tool < PixelMode || tool > Rotate)) pause();
	if (tool != Close) _confirm = false;
	if (tool != Info) _info = false;
	if (tool == Grid || (tool >= GridOptions && tool <= Grid16))
	{
		// Keep fit-to-window pictures fully visible when the numbered margins change.
		bool fitted = !_dx && !_dy && _zoom == fitZoom(viewport());
		if (tool == Grid && delta > 0) _grid.visible = !_grid.visible;
		else adjustGrid(tool == Grid ? GridOptions : tool);
		if (fitted) _zoom = fitZoom(viewport());
		return;
	}
	switch (tool)
	{
	case Parts: openParts(_layer); break;
	case BackToPose: returnToPose(); break;
	case PartGuide: _partGuide=!_partGuide; break;
	case TerrainTab: openTerrain(); break;
	case BrowseSheet: openOverview(); break;
	case ImagesOnly: case TerrainOnly:
	{
		const char *prefix=tool==ImagesOnly ? "IMAGE/" : "TERRAIN/";
		_filter=_filter.find(prefix)==0 ? "" : prefix;
		_scene=Scene::Pixels;
		filter();
		break;
	}
	case FileMenu: show(Panel::Files); break;
	case EditMenu: show(Panel::Tools); break;
	case LayerMenu: show(Panel::Layers); break;
	case ItemMenu: openItems(); break;
	case CopyIcon: case PasteIcon: case ClearIcon: editInventory(tool); break;
	case WriteItems: writeItems(); break;
	case SlotGrid: _slotGrid=!_slotGrid; break;
	case HandObs:
	{
		auto &hands=_library.entries(View::Hands);
		handModel();
		_scene=Scene::Pixels;
		if (_selection.gun>=0)
			for (int i=0;i<int(hands.size());++i)
				if (hands[i].gun==_library.entries(View::Guns).at(_selection.gun).gun) { _hand=i; break; }
		_linkedUnit.reset();
		_largeOnly=false;
		_view=View::Hands;
		_filter.clear();
		palette(0); State::init(); filter(_hand,0);
		break;
	}
	case Large:
	{
		_linkedUnit.reset();
		_largeOnly=true;
		_view=View::Unit;
		_scene=Scene::Classic;
		_selection.gun=-1;
		_selection.pose=Pose::Idle;
		_filter.clear();
		palette(0); State::init(); filter(0,3);
		break;
	}
	case NewHand: newSheet(-1,Document::Hand); break;
	case NewFour: newSheet(-1,Document::Four); break;
	case Side: _selection.left=!_selection.left; break;
	case HandPose: _handPose=_handPose==Pose::Idle ? Pose::Aim : _handPose==Pose::Aim ? Pose::Kneel : Pose::Idle; break;
	case Tiles: show(Panel::Mod); break;
	case Q0: case Q1: case Q2: case Q3: quadrant(int(tool)-int(Q0)); break;
	case Join: saveRig(); break;
	case Atlas: case Units: case Frames: case Effects: case Sheets: case Guns:
	{
		View next = View(tool);
		bool restricted=_largeOnly;
		_largeOnly=false;
		_linkedUnit.reset();
		bool sameList = (next == View::Unit || next == View::Frames) && (_view == View::Unit || _view == View::Frames);
		bool fromFile = _view==View::Loose;
		_view = next;
		if (fromFile) palette(0);
		_frame = next == View::Frames ? 0 : 3;
		_phase = _zoom = 0;
		if (sameList && !restricted) select(_index);
		else
		{
			_filter.clear();
			filter(next == View::Unit || next == View::Frames ? _selection.model :
				next == View::Guns ? std::max(0, _selection.gun) : 0);
		}
		break;
	}
	case Art: case Ground: case ClassicBox: case RealBox:
		_area={}; _layerOnly=false;
		_tool = tool;
		_clear = false;
		break;
	case Part: case Loft: case Lift: case Stand: case Kneel: adjustShape(tool, delta); break;
	case Rules:
	{
		const auto it = _shapes.find(_pic.armor);
		auto rules = (it != _shapes.end() ? it->second : shape()).rules(_pic.armor);
		_message = saveFile("classic", ".rul", Pixels(rules.begin(), rules.end()));
		break;
	}
	case Mask:
	{
		auto mask = _pic;
		for (int i=0; i<int(mask.pixels.size()); ++i) mask.pixels[i] = _pic.solid(i);
		Colors binary{};
		binary[1] = {255,255,255,0};
		_message = savePng(mask,binary,"silhouette");
		break;
	}
	case BrowseEdits: nextEdit(); break;
	case Backup: protect(); break;
	case Info: _info = !_info; break;
	case Export: case Sheet: exportPng(tool == Sheet); break;
	case Close:
		if (!_confirm && hasWork())
		{
			_message = "Close again to discard session edits. Export first to keep them.";
			_confirm = true;
		}
		else _game->quit();
		break;
	case Play:
		_play = !_play && _pic.count > 0;
		_nextTick = SDL_GetTicks() + delay();
		onion();
		break;
	case Speed:
		_speed = (_speed+3+delta)%3;
		_nextTick = SDL_GetTicks() + delay();
		_message = "Playback speed   Left faster   Right slower";
		break;
	case Onion:
		_onion = !_onion;
		onion();
		_message = _onion ? "Onion   Previous frame in blue while paused   O to hide" : "Onion off";
		break;
	case CyclePose:
		if (_view != View::Unit) break;
		_selection.pose = Pose((int(_selection.pose) + int(Pose::Count) + delta) % int(Pose::Count));
		if (_selection.pose == Pose::Fire && _selection.gun < 0)
		{
			const auto &guns = _library.entries(View::Guns);
			for (int i = 0; i < (int)guns.size(); ++i)
				if (guns[i].name == "STR_RIFLE" || guns[i].name == "STR_JET_HARPOON") { _selection.gun = i; break; }
			if (_selection.gun < 0 && !guns.empty()) _selection.gun = 0;
		}
		_phase = _zoom = 0;
		load();
		break;
	case PixelMode: case Classic: case Iso3D: case FPS:
		_scene = Scene(tool-PixelMode);
		_zoom = _dx = _dy = 0;
		load();
		break;
	case Rotate:
		if (_scene == Scene::Iso3D) { _angle = (_angle+8+delta)%8; load(); }
		break;
	case StepBack: case StepNext: advance(tool == StepNext ? 1 : -1); break;
	case Next: case Prev:
		if (_parts) { stepPart(tool==Next ? 1 : -1,0); break; }
		if (_pic.count)
		{
			_frame = (_frame + _pic.count + (tool == Next ? 1 : -1)) % _pic.count;
			load();
		}
		break;
	case PaletteNext: _useImage=false; palette(delta); State::init(); break;
	case Red: case Green: case Blue: tint(tool, delta); break;
	case Erase: _ink = 0; break;
	case Undo:
		if (_tool == ClassicBox)
		{
			auto &changes = _shapes[_pic.armor];
			if (!_history.restore(_pic.armor, changes, delta < 0)) _message = "No more Classic changes";
			if (changes.empty()) _shapes.erase(_pic.armor);
		}
		else undo(delta < 0);
		break;
	case Reset:
		if (_tool == ClassicBox)
		{
			if (auto it = _shapes.find(_pic.armor); it != _shapes.end())
			{
				_history.record(_pic.armor, it->second);
				_shapes.erase(it);
			}
			break;
		}
		if (!_pic.pixels.empty() && _edits.count(key()) && remember())
		{
			_edits.erase(key());
			if (_parts) _parts->dirty=true;
			static_cast<Frame &>(_pic) = _original;
		}
		break;
	case Smaller: _zoom = std::max(1, _zoom - 1); break;
	case Bigger: _zoom = std::min(48, _zoom + 1); break;
	case Fit: _zoom = _dx = _dy = 0; break;
	default: break;
	}
}

void SpriteViewer::advance(int delta)
{
	if (!_pic.count) return;
	if (_parts) { stepPart(0,delta); return; }
	if (actorView(_view)) _phase = (_phase + _pic.steps + delta) % _pic.steps;
	else
	{
		_frame = stepInLoop(_frame, delta, _start, last());
	}
	load();
}

void SpriteViewer::think()
{
	if (_menu==Panel::Terrain)
	{
		if (_terrain.playing && Sint32(SDL_GetTicks()-_terrain.next)>=0)
		{
			_terrain.advance();
			_terrain.next=SDL_GetTicks()+125;
			draw();
		}
		return;
	}
	if (!_play || Sint32(SDL_GetTicks() - _nextTick) < 0) return;
	_nextTick = SDL_GetTicks() + delay();
	try { advance(1); }
	catch (const std::exception &error) { pause(); _message=error.what(); }
	draw();
}

// Preserve the point under the wheel. The toolbar still zooms from centre.
void SpriteViewer::zoomAt(int x, int y, int delta)
{
	const int next = std::clamp(_zoom+delta, 1, 48);
	const Rect v = viewport();
	if (_zoom && v.contains(x,y) && !_pic.pixels.empty())
	{
		auto anchor = [&](int mouse, int origin, int extent, int size) {
			// Rounding up can move the pointer into the next pixel on zoom-out.
			int scaled = int(std::floor((mouse-origin)*double(next)/_zoom));
			return mouse-scaled-(extent-size*next)/2;
		};
		_dx = anchor(x-v.x, _x-v.x, v.w, _pic.width);
		_dy = anchor(y-v.y, _y-v.y, v.h, _pic.height);
	}
	_zoom = next;
}

void SpriteViewer::handle(Action *action)
{
	try
	{
		auto &e = *action->getDetails();
		if (displayEvent(e)) return;
		if (_menu != Panel::Closed && e.type != SDL_QUIT) panelEvent(action);
		else dispatch(action);
	}
	catch (const std::exception &error)
	{
		_panning = _painting = _selecting = false;
		_message = error.what();
		draw();
	}
}

void SpriteViewer::dispatch(Action *action)
{
	auto &e = *action->getDetails();
	if (e.type == SDL_QUIT)
	{
		// A typed value may not yet be a valid rule. Leave it available for correction.
		if (_menu == Panel::Items && pendingProperty())
			_message = "Set the value or press Esc to cancel it before closing";
		else
		{
			show(Panel::Closed);
			command(Close);
		}
		draw();
		return;
	}
	if (e.type == SDL_ACTIVEEVENT && !e.active.gain && (e.active.state & SDL_APPINPUTFOCUS))
	{
		_panning = _painting = _peek = _selecting = false;
		draw();
		return;
	}
	if (e.type == SDL_KEYUP && e.key.keysym.sym == SDLK_TAB && _peek)
	{
		_peek = false;
		draw();
		return;
	}
	if (e.type == SDL_MOUSEBUTTONUP)
	{
		if (_selecting)
		{
			_selecting=false;
			if (_dragAt>=0)
			{
				action->setMouseAction(e.button.x,e.button.y,0,0);
				int to=pixel(int(action->getAbsoluteXMouse()),int(action->getAbsoluteYMouse()));
				if (to>=0) region(Op::Move,to%_pic.width-_dragAt%_pic.width,to/_pic.width-_dragAt/_pic.width);
				_dragAt=-1;
			}
			else _area.finish(_pic.width,_pic.height);
			draw();
		}
		_panning = _painting = false;
		return;
	}
	if (e.type == SDL_KEYDOWN)
	{
		const auto &key = e.key.keysym;
		if (_peek && key.sym != SDLK_ESCAPE) return;
		const bool shortcut = key.mod & (KMOD_CTRL | KMOD_META);
		_painting = _panning = false;
		_message.clear();
		_peek = false;
		if (key.sym != SDLK_ESCAPE) _confirm = false;
		if (!_find && !_info && shortcut && key.sym==SDLK_o) show(Panel::Open);
		else if (!_find && !_info && shortcut && key.sym==SDLK_n) newSheet();
		else if (shortcut && key.sym == SDLK_f)
		{
			command(Search);
			_filter.clear();
			filter();
		}
		else if (_find)
		{
			if (key.sym == SDLK_ESCAPE || key.sym == SDLK_RETURN) _find = false;
			else
			{
				if (key.sym == SDLK_BACKSPACE && !_filter.empty()) _filter.pop_back();
				else if (key.sym == SDLK_DELETE) _filter.clear();
				else if (!shortcut && key.unicode >= 32 && key.unicode < 127 && _filter.size() < 60)
					_filter += searchChar(char(key.unicode));
				else return;
				filter();
			}
		}
		else if (_info) _info = false;
		else
		{
			const bool move = key.mod & KMOD_SHIFT;
			switch (key.sym)
			{
			case SDLK_ESCAPE:
				if (_gridOptions) _gridOptions = false;
				else if (_area || _tool==Choose || _layerOnly) { _area={}; _tool=Art; _layerOnly=false; }
				else if (_parts) returnToPose();
				else command(Close);
				break;
			case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4: quadrant(key.sym-SDLK_1); break;
			case SDLK_f: command(BrowseSheet); break;
			case SDLK_k: openItems(); break;
			case SDLK_l: show(Panel::Layers); break;
			case SDLK_r: returnToPose(); break;
			case SDLK_m: show(Panel::Batch); break;
			case SDLK_DELETE: region(Op::Clear); break;
			case SDLK_INSERT: region(Op::Fill); break;
			case SDLK_c: if (shortcut) region(Op::Copy,0,0,move); break;
			case SDLK_x: if (shortcut) region(Op::Cut); break;
			case SDLK_d:
				if (shortcut) { _area={}; _tool=Art; }
				else command(_parts ? BackToPose : Parts);
				break;
			case SDLK_TAB: pause(); _peek = !_pic.pixels.empty(); break;
			case SDLK_o: command(Onion); break;
			case SDLK_j: command(BrowseEdits); break;
			case SDLK_s:
				if (!shortcut) selectTool(Pick::Box);
				else if (key.mod & KMOD_ALT) saveAll();
				else if (_view==View::Loose) show(Panel::Save);
				else command(move ? Sheet : Export);
				break;
			case SDLK_h:
				command(_tool == Art ? Ground : _tool == Ground && !_pic.shape.loft.empty() ? ClassicBox :
					_tool == RealBox ? Art : RealBox);
				break;
			case SDLK_SLASH: command(Search); break;
			case SDLK_UP: case SDLK_DOWN:
			{
				int dy = key.sym == SDLK_UP ? -1 : 1;
				if (_area) region(Op::Move,0,dy);
				else if (move || _tool == Ground) shift(0,dy);
				else if (_parts) pickPart(_parts->index+dy);
				else select(_index+dy);
				break;
			}
			case SDLK_LEFT: case SDLK_RIGHT:
				if (_area) region(Op::Move,key.sym==SDLK_LEFT ? -1 : 1,0); else if (move || _tool == Ground) shift(key.sym == SDLK_LEFT ? -1 : 1, 0);
				else command(key.sym == SDLK_LEFT ? Prev : Next);
				break;
			case SDLK_PAGEUP: case SDLK_PAGEDOWN:
				if (_parts) { pickPart(_parts->index+(key.sym==SDLK_PAGEUP ? -1 : 1)); break; }
				if (raw() && _pic.count)
				{
					_frame = std::clamp(_frame + (key.sym == SDLK_PAGEUP ? -10 : 10), 0, _pic.count - 1);
					load();
				}
				else select(_index + (key.sym == SDLK_PAGEUP ? -_lines : _lines));
				break;
			case SDLK_HOME: if (_parts) pickPart(0); else select(0); break;
			case SDLK_END: if (_parts) pickPart(int(_parts->pose.layers.size())-1); else select(int(_matches.size())-1); break;
			case SDLK_SPACE: command(Play); break;
			case SDLK_a: command(CyclePose, move ? -1 : 1); break;
			case SDLK_v:
				if (shortcut) region(Op::Paste,0,0,move);
				else command(Tool(PixelMode + (int(_scene)+1)%4));
				break;
			case SDLK_LEFTBRACKET: case SDLK_RIGHTBRACKET: command(Rotate, key.sym == SDLK_LEFTBRACKET ? -1 : 1); break;
			case SDLK_COMMA: case SDLK_PERIOD: command(key.sym == SDLK_COMMA ? StepBack : StepNext); break;
			case SDLK_b: if (!_parts && raw() && _pic.count) { _start = _frame; if (_end < _start) _end = -1; onion(); } break;
			case SDLK_n: if (!_parts && raw() && _pic.count) { _end = _frame; if (_start > _end) _start = 0; onion(); } break;
			case SDLK_u: if (_view == View::Unit) { _selection.gun = -1; load(); } break;
			case SDLK_z: command(Undo, move ? -1 : 1); break;
			case SDLK_y: command(Undo, -1); break;
			case SDLK_g: command(move ? GridOptions : Grid); break;
			case SDLK_p: command(PaletteNext, move ? -1 : 1); break;
			case SDLK_e: command(Erase); break;
			case SDLK_i: command(Info); break;
			default: return;
			}
		}
	}
	else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEMOTION)
	{
		if (_peek) return;
		bool down = e.type == SDL_MOUSEBUTTONDOWN;
		action->setMouseAction(down ? e.button.x : e.motion.x, down ? e.button.y : e.motion.y, 0, 0);
		int x = int(action->getAbsoluteXMouse()), y = int(action->getAbsoluteYMouse());
		if (down)
		{
			_message.clear();
			_find = _recorded = _painting = _panning = false;
			int b = e.button.button;
			auto hit = std::find_if(_buttons.begin(), _buttons.end(), [&](const Button &item){ return item.box.contains(x, y); });
			if (hit == _buttons.end() || hit->tool != Close) _confirm = false;
			if (b == SDL_BUTTON_WHEELUP || b == SDL_BUTTON_WHEELDOWN)
			{
				int d = b == SDL_BUTTON_WHEELUP ? -1 : 1;
				if (x < _rail && _parts) pickPart(_parts->index+d);
				else if (x < _rail) select(_index + d);
				else zoomAt(x, y, -d);
			}
			else if (hit != _buttons.end() && hit->tool == PaletteNext && b == SDL_BUTTON_RIGHT)
			{
				if (_view==View::Loose && _useImage) return;
				_tints.erase(_paletteIndex);
				palette(0);
				State::init();
			}
			else if (hit != _buttons.end()) command(hit->tool, b == SDL_BUTTON_RIGHT ? -1 : 1);
			else if (_info) _info = false;
			else if (_parts && x<_rail)
			{
				if (y>=33 && y<33+13*partRows()) pickPart(firstPart()+(y-33)/13);
			}
			else if (x < _rail && y >= 33 && y < 33 + 10 * listLines()) select(_first + (y - 33) / 10);
			else if (Rect{_right + 2, 33, 16 * _swatch, 16 * _swatch}.contains(x, y))
				_ink = Uint8((x - _right - 2) / _swatch + 16 * ((y - 33) / _swatch));
			else if (_canvas.contains(x, y) && y >= _canvas.y + _canvas.h - stripHeight())
			{
				int dir=std::min(7,(x-_canvas.x)/(_canvas.w/8));
				_frame=raw() ? (_frame/8)*8+dir : (dir+8-(_scene==Scene::Iso3D ? _angle : 0))%8;
				_play = false;
				load();
			}
			else if (_layerOnly && pixel(x,y)>=0) editLayer();
			else if (b==SDL_BUTTON_LEFT && pixel(x,y)>=0 && actorView(_view) && (SDL_GetModState() & (KMOD_CTRL|KMOD_META)))
				inspect(pixel(x,y));
			else if (_tool==Choose && pixel(x,y)>=0 && b==SDL_BUTTON_LEFT)
			{
				pause();
				_selecting=true;
				int at=pixel(x,y);
				_dragAt = _area.has(at,_pic.width) ? at : -1;
				if (_dragAt<0) _area.select(_pic.pixels,_pic.width,at,_pick);
			}
			else if (b == SDL_BUTTON_MIDDLE && _canvas.contains(x, y)) _panning = true;
			else if (_tool == ClassicBox && _footprint.contains(x,y))
			{
				auto s = shape();
				int step = _footprint.w/s.side();
				_part = s.part((x-_footprint.x)/step,(y-_footprint.y)/step);
			}
			else if (_tool == Ground && pixel(x,y)>=0 && b==SDL_BUTTON_LEFT)
			{
				int at = pixel(x,y);
				shift(groundX()-at%_pic.width,std::min(_pic.height-1,groundY())-at/_pic.width);
			}
			else if (_tool == RealBox && (b == SDL_BUTTON_LEFT || b == SDL_BUTTON_RIGHT))
			{
				_clear = b == SDL_BUTTON_RIGHT;
				stroke(x,y,false);
			}
			else if (b == SDL_BUTTON_RIGHT && pixel(x, y) >= 0) _ink = _pic.pixels[pixel(x, y)];
			else if (b == SDL_BUTTON_LEFT && _tool == Art) stroke(x, y, SDL_GetModState() & KMOD_SHIFT);
		}
		else if (_selecting)
		{
			if (_dragAt<0 && pixel(x,y)>=0) _area.drag(_pic.width,pixel(x,y));
		}
		else if (_panning) { _dx += x - _mouseX; _dy += y - _mouseY; }
		else if (_painting) stroke(x, y, false);
		else
		{
			if (_info || pixel(x, y) == pixel(_mouseX, _mouseY)) return;
			_mouseX = x;
			_mouseY = y;
			// Hover changes one line. Avoid reprojecting the stage, hit
			// volume and sprite for every motion event.
			if (!_confirm)
			{
				_message.clear();
				drawStatus();
			}
			return;
		}
		_mouseX = x;
		_mouseY = y;
	}
	else return;
	draw();
}
}

State *makeSpriteViewer() { return new SpriteStudio::SpriteViewer; }
}
