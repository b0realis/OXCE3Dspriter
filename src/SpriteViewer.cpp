// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteLibrary.h"
#include "../Engine/Action.h"
#include "../Engine/CrossPlatform.h"
#include "../Engine/Font.h"
#include "../Engine/Game.h"
#include "../Engine/Options.h"
#include "../Engine/Palette.h"
#include "../Engine/State.h"
#include "../Engine/Unicode.h"
#include "../Mod/Mod.h"
#include "SpriteStage.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <tuple>
#include <exception>

namespace OpenXcom
{
namespace
{
using namespace SpriteStudio;
using std::to_string;
using Pixels = std::vector<Uint8>;
using Key = std::tuple<View, int, int, int, Pose, int, bool>;
enum Tool { Atlas, Units, Frames, Effects, Sheets, Guns, Info, Export, Sheet, Backup, Close, Prev, Next, CyclePose, Play,
	PixelMode, Classic, Iso3D, FPS, Rotate, StepBack, StepNext, PaletteNext, Red, Green, Blue, Erase, Undo, Reset, Smaller, Fit, Bigger, Search, Grid };

std::string upper(std::string text)
{
	for (char &c : text) if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
	return text;
}

class SpriteViewer final : public State
{
	Library _library;
	View _view = View::Atlas;
	const Font *_font;
	Surface *_page;
	const int _w, _h, _rail, _swatch, _right, _lines;
	const Rect _canvas;
	struct Button { Rect box; Tool tool; };
	std::vector<Button> _buttons;
	std::vector<int> _matches;
	int _index = 0, _first = 0, _frame = 3, _phase = 0;
	Selection _selection;
	Scene _scene = Scene::Pixels;
	Backups _backups;
	int _angle = 0, _start = 0, _end = -1;
	bool _play = false, _info = false, _find = false, _grid = false;
	Uint32 _nextTick = 0;
	std::string _filter, _message;
	std::vector<std::string> _palettes;
	int _paletteIndex = 0;
	Colors _colors{};
	std::map<int, Colors> _tints;
	std::array<Pixels, 8> _strip;
	int _stripRow = -1;
	Uint8 _ink = 1, _paper, _panel, _accent, _white, _muted, _dark;
	Picture _pic;
	Pixels _original;
	int _zoom = 0, _dx = 0, _dy = 0, _x = 0, _y = 0;
	int _mouseX = -1, _mouseY = -1;
	bool _painting = false, _panning = false, _confirm = false;
	// Edits are session-local. Only changed frames take extra storage.
	std::map<Key, Pixels> _edits;
	std::vector<Pixels> _undo, _redo;
	int row() const { return _matches.empty() ? -1 : _matches[_index]; }
	bool raw() const { return _view != View::Atlas && !actorView(_view); }
	int facing() const { return raw() ? _frame : (_frame + (_scene == Scene::Iso3D ? _angle : 0)) % 8; }
	Key keyFor(int frame, int step) const
	{
		if (!actorView(_view)) return {_view, row(), frame, 0, Pose::Idle, -1, false};
		return {_view, _selection.model, frame, step, _view == View::Guns ? Pose::Fire : _selection.pose,
			_selection.gun, _selection.fps};
	}
	Key key() const { return keyFor(facing(), _phase); }
	void advance(int delta);
	bool protect();
	void load();
	void filter();
	void select(int index);
	void palette(int delta);
	void tint(Tool channel, int delta);
	int stripHeight() const;
	void drawStrip();
	void command(Tool tool, int delta = 1);
	void exportPng(bool all);
	bool remember();
	void storeEdit();
	void undo(bool redo);
	void shift(int dx, int dy);
	int pixel(int x, int y) const;
	void stroke(int x, int y, bool replace);
	void box(Rect r, Uint8 color);
	void text(int x, int y, int width, const std::string &str, Uint8 color, bool wrap = false);
	void button(int x, int y, int w, Tool tool, const std::string &title, bool active = false);
	void drawCanvas();
	void draw();
public:
	SpriteViewer();
	void handle(Action *action) override;
	void think() override;
};

SpriteViewer::SpriteViewer() :
	_library(_game->getMod(), _game->getLanguage()), _font(_game->getMod()->getFont("FONT_SMALL")),
	_w(Options::baseXResolution), _h(Options::baseYResolution), _rail(std::min(190, _w / 4)),
	_swatch(std::clamp(std::min(_w / 80, (_h - 126) / 16), 4, 10)), _right(_w - 16 * _swatch - 6),
	_lines((_h - 64) / 10), _canvas{_rail + 3, 44, _right - _rail - 6, _h - 91}
{
	add(_page = new Surface(_w, _h));
	for (const auto &[name, pal] : _game->getMod()->getPalettes())
		if (pal && pal->getColorCount() >= 256) _palettes.push_back(name);
	if (_palettes.empty()) _palettes.push_back("Greyscale");
	auto p = std::find(_palettes.begin(), _palettes.end(), "PAL_BATTLESCAPE");
	if (p != _palettes.end()) _paletteIndex = int(p - _palettes.begin());
	palette(0);
	filter();
	draw();
}

void SpriteViewer::palette(int delta)
{
	int count = (int)_palettes.size();
	_paletteIndex = (_paletteIndex + count + delta) % count;
	if (auto *pal = _game->getMod()->getPalette(_palettes[_paletteIndex], false))
		std::copy_n(pal->getColors(), 256, _colors.begin());
	else
		for (int i = 0; i < 256; ++i) _colors[i] = {Uint8(i), Uint8(i), Uint8(i), 0};
	if (_tints.count(_paletteIndex)) _colors = _tints.at(_paletteIndex);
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
	if (!delta) _ink = _white;
}

void SpriteViewer::tint(Tool channel, int delta)
{
	if (!_ink || !protect()) return;
	auto &color = _colors[_ink];
	auto &value = channel == Red ? color.r : channel == Green ? color.g : color.b;
	if (SDL_GetModState() & KMOD_SHIFT) delta *= 8;
	value = Uint8(std::clamp(int(value) + delta, 0, 255));
	_tints[_paletteIndex] = _colors;
	setCustomPalette(_colors.data(), Mod::BATTLESCAPE_CURSOR);
	_page->setPalette(_colors.data());
	State::init();
	_message = "RGB   Left +1   Right -1   Shift x8   Right-click Palette to reset";
}

void SpriteViewer::load()
{
	_painting = _panning = false;
	_undo.clear();
	_redo.clear();
	try
	{
		_selection.fps = _scene == Scene::FPS || _scene == Scene::Pixels;
		_pic = _library.read(_view, row(), facing(), _phase, _selection);
		if (!_pic.count) _play = false;
		else _frame %= _pic.count;
		_phase %= _pic.steps;
		_original = _pic.pixels;
		if (auto it = _edits.find(key()); it != _edits.end()) _pic.pixels = it->second;
	}
	catch (const std::exception &error)
	{
		_pic = {};
		_pic.details = error.what();
		_play = false;
	}
}

void SpriteViewer::filter()
{
	_matches.clear();
	const auto &entries = _library.entries(_view);
	for (int i = 0; i < (int)entries.size(); ++i)
		if (upper(entries[i].search).find(_filter) != std::string::npos) _matches.push_back(i);
	_first = 0;
	select(0);
}

void SpriteViewer::select(int index)
{
	_index = std::clamp(index, 0, std::max(0, (int)_matches.size() - 1));
	_first = std::clamp(_first, std::max(0, _index - _lines + 1), _index);
	if (row() >= 0)
	{
		if (_view == View::Unit || _view == View::Frames) _selection.model = row();
		if (_view == View::Guns) _selection.gun = row();
	}
	if (raw()) _frame = 0;
	_start = _zoom = _phase = 0;
	_end = -1;
	_dx = _dy = 0;
	load();
}

void SpriteViewer::exportPng(bool all)
{
	if (row() < 0 || _pic.pixels.empty()) { _message = "Select a non-empty frame"; return; }
	std::string name = "sprite-" + to_string(int(_view)) + "-" + to_string(row()) + "-" + to_string(facing());
	if (!all) { _message = savePng(_pic, _colors, name + "-" + to_string(_phase)); return; }
	try
	{
		if (_view == View::Atlas)
		{
			Picture atlas = _library.atlas();
			for (auto &[id, pixels] : _edits)
			{
				auto [view, r, f, phase, pose, gun, fps] = id;
				if (view != View::Atlas) continue;
				for (int y = 0; y < 32; ++y)
					std::copy_n(pixels.data() + y * 64, 64, atlas.pixels.data() + (r * 32 + y) * 512 + f * 64);
			}
			_message = savePng(atlas, _colors, "Turrets");
			return;
		}
		int first = raw() ? _start : 0;
		int count = raw() ? (_end >= 0 ? _end + 1 : _pic.count) - first : _pic.steps;
		int cols = std::min(count, 8);
		if (count < 1 || count > 32768 || size_t(_pic.width)*_pic.height*count > 32000000)
		{
			_message = "Sheet too large. Set a shorter range with B and N.";
			return;
		}
		Picture result;
		result.width = cols*_pic.width;
		result.height = ((count+cols-1)/cols)*_pic.height;
		result.pixels.resize(size_t(result.width)*result.height);
		for (int i = 0; i < count; ++i)
		{
			int f = raw() ? first+i : facing(), t = raw() ? 0 : i;
			auto cell = _library.read(_view, row(), f, t, _selection);
			if (cell.pixels.empty()) continue;
			if (cell.width != _pic.width || cell.height != _pic.height) { _message = "Mixed sizes. Export individual frames."; return; }
			auto it = _edits.find(keyFor(f, t));
			auto &pixels = it == _edits.end() ? cell.pixels : it->second;
			for (int y = 0; y < cell.height; ++y)
				std::copy_n(pixels.data() + y*cell.width, cell.width, result.pixels.data() +
					(i/cols*cell.height+y)*result.width + i%cols*cell.width);
		}
		_message = savePng(result, _colors, name+"-sheet");
	}
	catch (const std::exception &e) { _message = e.what(); }
}

bool SpriteViewer::protect()
{
	auto original = _pic;
	original.pixels = _original;
	return _backups.protect(original, _colors, _message);
}

bool SpriteViewer::remember()
{
	_play = false;
	if (!protect()) return false;
	if (_undo.size() >= 32) _undo.erase(_undo.begin());
	_undo.push_back(_pic.pixels);
	_redo.clear();
	return true;
}

void SpriteViewer::storeEdit()
{
	if (_pic.pixels == _original) _edits.erase(key());
	else _edits[key()] = _pic.pixels;
}

void SpriteViewer::undo(bool redo)
{
	auto &from = redo ? _redo : _undo, &to = redo ? _undo : _redo;
	if (from.empty()) return;
	to.push_back(std::move(_pic.pixels));
	_pic.pixels = std::move(from.back());
	from.pop_back();
	storeEdit();
}

void SpriteViewer::shift(int dx, int dy)
{
	if (_pic.pixels.empty() || !remember()) return;
	const int w = _pic.width, h = _pic.height;
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x)
			_pic.pixels[y*w+x] = x-dx < 0 || x-dx >= w || y-dy < 0 || y-dy >= h ? 0 : _undo.back()[(y-dy)*w+x-dx];
	storeEdit();
}

int SpriteViewer::pixel(int x, int y) const
{
	if (_pic.pixels.empty() || !_canvas.contains(x, y) || y >= _canvas.y + _canvas.h - stripHeight() || x < _x || y < _y) return -1;
	x = (x - _x) / _zoom;
	y = (y - _y) / _zoom;
	return x < _pic.width && y < _pic.height ? y * _pic.width + x : -1;
}

void SpriteViewer::stroke(int x, int y, bool replace)
{
	const int at = pixel(x, y);
	if (at < 0) return;
	if (!_painting && !remember()) return;
	if (replace)
	{
		Uint8 old = _pic.pixels[at];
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
		for (int i = 0; i <= n; ++i)
			_pic.pixels[(ay + std::lround(double(dy)*i/n))*_pic.width + ax + std::lround(double(dx)*i/n)] = _ink;
		_painting = true;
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
		int step = _font->getCharSize(ch).w;
		if (x + step > left + width || ch == '\n')
		{
			if (!wrap) return;
			y += 10;
			x = left;
		}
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
	return _view == View::Atlas && row() >= 0 && _canvas.w >= 8 * 32 && _h >= 260 ?
		(_canvas.w >= 512 ? 32 : 16) + 6 : 0;
}

void SpriteViewer::drawStrip()
{
	if (!stripHeight()) return;
	int cell = _canvas.w / 8, y = _canvas.y + _canvas.h - stripHeight();
	int step = cell < 64 ? 2 : 1;
	for (int dir = 0; dir < 8; ++dir)
	{
		if (_stripRow != row()) _strip[dir] = _library.read(View::Atlas, row(), dir, 0).pixels;
		auto edit = _edits.find(keyFor(dir, 0));
		const Pixels &pixels = edit == _edits.end() ? _strip[dir] : edit->second;
		int left = _canvas.x + cell * dir;
		box({left, y, cell - 1, stripHeight() - 3}, _panel);
		if (facing() == dir) box({left, y + stripHeight() - 2, cell - 1, 2}, _accent);
		for (int j = 0; j < 32; j += step)
			for (int i = 0; i < 64; i += step)
				if (Uint8 c = pixels[j*64+i]) _page->setPixel(left + (cell - 64 / step) / 2 + i / step, y + 1 + j / step, c);
	}
	_stripRow = row();
}

void SpriteViewer::drawCanvas()
{
	Rect v = _canvas;
	v.h -= stripHeight();
	drawStrip();
	box(v, _dark);
	if (_pic.pixels.empty())
	{
		std::string reason = row() < 0 ? "No matches" : "Empty frame";
		if (!_pic.details.empty()) reason = _pic.details;
		text(v.x + 5, v.y + 5, v.w - 10, reason, _muted, true);
		return;
	}
	bool staged = _scene != Scene::Pixels;
	if (!_zoom) _zoom = std::clamp(std::min(v.w / _pic.width, v.h / (_pic.height + (staged ? 10 : 0))), 1, 48);
	_x = v.x + (v.w - _pic.width * _zoom) / 2 + _dx;
	_y = v.y + (v.h - _pic.height * _zoom) / 2 + _dy;
	if (staged)
	{
		int foot = _pic.feetX < 0 ? v.w/2 : _x-v.x + _pic.feetX*_zoom;
		int ground = _pic.feetY < 0 ? v.h*3/4 : _y-v.y + _pic.feetY*_zoom;
		drawStage(*_page, v, _scene, _angle, _zoom, foot, std::clamp(ground, v.h/2, v.h-1), _colors);
	}
	for (int y = std::max(_y, v.y); y < std::min(_y + _pic.height * _zoom, v.y + v.h); ++y)
	{
		auto *line = _page->getRaw(0, y);
		int sy = (y - _y) / _zoom;
		for (int x = std::max(_x, v.x); x < std::min(_x + _pic.width * _zoom, v.x + v.w); ++x)
		{
			int sx = (x - _x) / _zoom;
			Uint8 color = _pic.pixels[sy * _pic.width + sx];
			if (staged && !color) continue;
			if (!color) color = ((sx / 4 + sy / 4) & 1) ? _paper : _panel;
			if (_grid && _zoom >= 4 && ((x - _x) % _zoom == 0 || (y - _y) % _zoom == 0)) color = _dark;
			line[x] = color;
		}
	}
}

void SpriteViewer::draw()
{
	_buttons.clear();
	box({0, 0, _w, _h}, _paper);
	button(2, 2, 37, Atlas, "FPS art", _view == View::Atlas);
	button(40, 2, 32, Units, "Units", _view == View::Unit);
	button(73, 2, 37, Frames, "Frames", _view == View::Frames);
	button(111, 2, 39, Effects, "Effects", _view == View::Effects);
	button(151, 2, 37, Sheets, "Sheets", _view == View::Sheets);
	button(189, 2, 33, Guns, "Guns", _view == View::Guns);
	text(228, 3, _w - 434, "OXCE3Dspriter", _accent);
	button(_w - 202, 2, 30, Info, "Info", _info);
	button(_w - 171, 2, 45, Backup, "Backup");
	button(_w - 125, 2, 41, Export, "Export");
	button(_w - 83, 2, 40, Sheet, "Sheet");
	button(_w - 42, 2, 40, Close, _confirm ? "Discard" : "Close");
	box({2, 15, _w - 4, 1}, _accent);

	if (_info)
	{
		std::string title = row() < 0 ? "No selection" : _library.entries(_view)[row()].name;
		text(7, 21, _w - 14, title, _accent);
		text(7, 35, _w - 14, _pic.details + "\n" + _pic.source + "\n" +
			to_string(_pic.width) + " x " + to_string(_pic.height) + "   " + _palettes[_paletteIndex] +
			"   Indexed PNG, zero transparent\n\n"
			"Up/down   Select     Left/right   Turn or step     Space   Play\n"
			"Click   Paint     Right   Pick     Shift+click   Replace index\n"
			"Shift+arrows   Move pixels     Wheel   Zoom     Middle   Pan\n"
			"Z / Y   Undo / redo     G   Grid     P   Palette     E   Erase\n"
			"RGB   Left +1   Right -1   Shift x8   Right-click Palette to reset\n"
			"Export   Current frame     Sheet   Atlas or clip with edits\n"
			"V   Scene     [ ]   Orbit 3DIso     A   Pose     , .   Step     B N   Clip bounds\n"
			"Backup   Copy originals     Edits stay here until exported.\n"
			"Output   " + Options::getUserFolder() + "SpriteExports/", _white, true);
		return;
	}
	button(2, 19, _rail - 3, Search, _filter.empty() && !_find ? "Search /" : _filter + (_find ? "_" : ""), _find);
	const auto &entries = _library.entries(_view);
	for (int i = 0; i < _lines && i + _first < (int)_matches.size(); ++i)
	{
		const auto &entry = entries[_matches[i + _first]];
		int y = 33 + i * 10;
		bool on = _index == i + _first;
		if (on) box({2, y - 1, _rail - 3, 10}, _panel);
		text(4, y, _rail - 7, entry.name.substr(entry.name.find("STR_") == 0 ? 4 : 0), on ? _accent : _white);
	}
	text(4, _h - 30, _rail - 6, to_string(_matches.empty() ? 0 : _index + 1) + " / " + to_string(_matches.size()), _muted);

	int x = _right + 2, width = _w - x - 2, half = width / 2;
	button(x, 19, width, PaletteNext, "Palette >");
	for (int i = 0; i < 256; ++i)
	{
		int a = x + (i % 16) * _swatch, b = 33 + (i / 16) * _swatch;
		if (i == _ink) box({a, b, _swatch, _swatch}, _white);
		int edge = i == _ink ? 1 : 0;
		box({a + edge, b + edge, _swatch - 2 * edge, _swatch - 2 * edge}, i ? Uint8(i) : _panel);
	}
	int y = 36 + 16 * _swatch;
	auto rgb = _colors[_ink];
	box({x, y, 10, 9}, _ink ? _ink : _panel);
	text(x + 13, y, width - 13, _ink ? "#" + to_string(_ink) : "Clear", _white);
	int third = width / 3;
	button(x, y + 9, third - 1, Red, to_string(rgb.r));
	button(x + third, y + 9, third - 1, Green, to_string(rgb.g));
	button(x + third * 2, y + 9, width - third * 2, Blue, to_string(rgb.b));
	button(x, y + 21, half - 1, Erase, "Erase", !_ink);
	button(x + half, y + 21, half, Grid, "Grid", _grid);
	button(x, y + 34, half - 1, Undo, "Undo");
	button(x + half, y + 34, half, Reset, "Reset");
	button(x, y + 47, 15, Smaller, "-");
	button(x + 16, y + 47, width - 32, Fit, "Fit");
	button(x + width - 15, y + 47, 15, Bigger, "+");

	const Rect &v = _canvas;
	if (row() >= 0) text(v.x, 19, v.w, entries[row()].name, _accent);
	button(v.x, 30, 36, PixelMode, "Pixels", _scene == Scene::Pixels);
	button(v.x+37, 30, 43, Classic, "Classic", _scene == Scene::Classic);
	button(v.x+81, 30, 38, Iso3D, "3DIso", _scene == Scene::Iso3D);
	button(v.x+120, 30, 29, FPS, "FPS", _scene == Scene::FPS);
	if (_scene == Scene::Iso3D) button(v.x+150, 30, 42, Rotate, "Orbit " + to_string(_angle));
	drawCanvas();
	y = _h - 44;
	button(v.x, y, 14, Prev, "<");
	button(v.x + 16, y, 14, Next, ">");
	button(v.x + 32, y, 29, Play, _play ? "Stop" : "Play", _play);
	bool actor = actorView(_view);
	if (actor)
	{
		if (_view == View::Unit) button(v.x + 63, y, 44, CyclePose, poses[int(_selection.pose)]);
		button(v.x+109, y, 16, StepBack, "-");
		button(v.x+126, y, 16, StepNext, "+");
		text(v.x+146, y+1, v.w-146, to_string(_phase+1)+"/"+to_string(_pic.steps), _accent);
	}
	else if (raw()) text(v.x+65, y+1, v.w-65, "B " + to_string(_start) + "    N " + to_string(_end < 0 ? _pic.count-1 : _end), _accent);
	std::string frame = raw() ? "Frame " : "Dir ";
	text(v.x, y + 14, v.w, frame + to_string(facing()) + "/" + to_string(std::max(0, _pic.count - 1)) + "   " +
		to_string(_pic.width) + "x" + to_string(_pic.height) + "   " + to_string(_zoom) + "x" + (_edits.count(key()) ? "   *" : ""), _white);
	box({2, _h - 21, _w - 4, 1}, _panel);
	text(4, _h - 19, _w - 8, _palettes[_paletteIndex] + "   " + _pic.details, _muted);
	int at = pixel(_mouseX, _mouseY);
	std::string status = _pic.source;
	if (at >= 0)
		status = "X " + to_string(at % _pic.width) + "  Y " + to_string(at / _pic.width) + "  #" +
			to_string(_pic.pixels[at]) + "     Right click to pick    Shift+arrows to move";
	text(4, _h - 10, _w - 8, _message.empty() ? status : _message, _accent);
}

void SpriteViewer::command(Tool tool, int delta)
{
	_find = tool == Search;
	if (tool != Play && (tool < PixelMode || tool > Rotate)) _play = false;
	if (tool != Close) _confirm = false;
	if (tool != Info) _info = false;
	switch (tool)
	{
	case Atlas: case Units: case Frames: case Effects: case Sheets: case Guns:
	{
		View next = View(tool);
		bool sameList = (next == View::Unit || next == View::Frames) && (_view == View::Unit || _view == View::Frames);
		_view = next;
		_frame = next == View::Frames ? 0 : 3;
		_phase = _zoom = 0;
		if (sameList) select(_index);
		else { _filter.clear(); filter(); }
		break;
	}
	case Backup: protect(); break;
	case Info: _info = !_info; break;
	case Export: case Sheet: exportPng(tool == Sheet); break;
	case Close:
		if (!_confirm && (!_edits.empty() || !_tints.empty()))
		{
			_message = "Close again to discard session edits. Export first to keep them.";
			_confirm = true;
		}
		else _game->quit();
		break;
	case Play: _play = !_play; _nextTick = SDL_GetTicks(); break;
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
		if (_pic.count)
		{
			_frame = (_frame + _pic.count + (tool == Next ? 1 : -1)) % _pic.count;
			load();
		}
		break;
	case PaletteNext: palette(delta); State::init(); break;
	case Red: case Green: case Blue: tint(tool, delta); break;
	case Erase: _ink = 0; break;
	case Grid: _grid = !_grid; break;
	case Undo: undo(delta < 0); break;
	case Reset:
		if (_edits.count(key()) && remember())
		{
			_edits.erase(key());
			_pic.pixels = _original;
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
	if (actorView(_view)) _phase = (_phase + _pic.steps + delta) % _pic.steps;
	else
	{
		int last = _end < 0 ? _pic.count-1 : _end;
		_frame += delta;
		if (_frame > last) _frame = _start;
		if (_frame < _start) _frame = last;
	}
	load();
}

void SpriteViewer::think()
{
	if (!_play || Sint32(SDL_GetTicks() - _nextTick) < 0) return;
	_nextTick = SDL_GetTicks() + (_view == View::Atlas ? 200 : 110);
	advance(1);
	draw();
}

void SpriteViewer::handle(Action *action)
{
	auto &e = *action->getDetails();
	if (e.type == SDL_QUIT) { command(Close); draw(); return; }
	if (e.type == SDL_MOUSEBUTTONUP)
	{
		_panning = _painting = false;
		return;
	}
	if (e.type == SDL_KEYDOWN)
	{
		const auto &key = e.key.keysym;
		_message.clear();
		if (key.sym != SDLK_ESCAPE) _confirm = false;
		if (_find)
		{
			if (key.sym == SDLK_ESCAPE || key.sym == SDLK_RETURN) _find = false;
			else
			{
				if (key.sym == SDLK_BACKSPACE && !_filter.empty()) _filter.pop_back();
				else if (key.unicode >= 32 && key.unicode < 127 && _filter.size() < 60)
					_filter = upper(_filter + char(key.unicode));
				filter();
			}
		}
		else if (_info) _info = false;
		else
		{
			const bool move = key.mod & KMOD_SHIFT;
			switch (key.sym)
			{
			case SDLK_ESCAPE: command(Close); break;
			case SDLK_SLASH: command(Search); break;
			case SDLK_UP: case SDLK_DOWN:
			{
				int dy = key.sym == SDLK_UP ? -1 : 1;
				if (move) shift(0, dy); else select(_index + dy);
				break;
			}
			case SDLK_LEFT: case SDLK_RIGHT:
				if (move) shift(key.sym == SDLK_LEFT ? -1 : 1, 0);
				else command(key.sym == SDLK_LEFT ? Prev : Next);
				break;
			case SDLK_PAGEUP: case SDLK_PAGEDOWN:
				if (raw() && _pic.count)
				{
					_frame = std::clamp(_frame + (key.sym == SDLK_PAGEUP ? -10 : 10), 0, _pic.count - 1);
					load();
				}
				else select(_index + (key.sym == SDLK_PAGEUP ? -_lines : _lines));
				break;
			case SDLK_HOME: select(0); break;
			case SDLK_END: select((int)_matches.size() - 1); break;
			case SDLK_SPACE: command(Play); break;
			case SDLK_a: command(CyclePose, move ? -1 : 1); break;
			case SDLK_v: command(Tool(PixelMode + (int(_scene)+1)%4)); break;
			case SDLK_LEFTBRACKET: case SDLK_RIGHTBRACKET: command(Rotate, key.sym == SDLK_LEFTBRACKET ? -1 : 1); break;
			case SDLK_COMMA: case SDLK_PERIOD: command(key.sym == SDLK_COMMA ? StepBack : StepNext); break;
			case SDLK_b: if (raw()) { _start = _frame; if (_end < _start) _end = -1; } break;
			case SDLK_n: if (raw()) { _end = _frame; if (_start > _end) _start = 0; } break;
			case SDLK_u: if (_view == View::Unit) { _selection.gun = -1; load(); } break;
			case SDLK_z: command(Undo, move ? -1 : 1); break;
			case SDLK_y: command(Undo, -1); break;
			case SDLK_g: command(Grid); break;
			case SDLK_p: command(PaletteNext, move ? -1 : 1); break;
			case SDLK_e: command(Erase); break;
			case SDLK_i: command(Info); break;
			default: return;
			}
		}
	}
	else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEMOTION)
	{
		bool down = e.type == SDL_MOUSEBUTTONDOWN;
		action->setMouseAction(down ? e.button.x : e.motion.x, down ? e.button.y : e.motion.y, 0, 0);
		int x = int(action->getAbsoluteXMouse()), y = int(action->getAbsoluteYMouse());
		if (down)
		{
			_message.clear();
			_find = _painting = _panning = false;
			int b = e.button.button;
			auto hit = std::find_if(_buttons.begin(), _buttons.end(), [&](const Button &item){ return item.box.contains(x, y); });
			if (hit == _buttons.end() || hit->tool != Close) _confirm = false;
			if (b == SDL_BUTTON_WHEELUP || b == SDL_BUTTON_WHEELDOWN)
			{
				int d = b == SDL_BUTTON_WHEELUP ? -1 : 1;
				if (x < _rail) select(_index + d);
				else command(d < 0 ? Bigger : Smaller);
			}
			else if (hit != _buttons.end() && hit->tool == PaletteNext && b == SDL_BUTTON_RIGHT)
			{
				_tints.erase(_paletteIndex);
				palette(0);
				State::init();
			}
			else if (hit != _buttons.end()) command(hit->tool, b == SDL_BUTTON_RIGHT ? -1 : 1);
			else if (_info) _info = false;
			else if (x < _rail && y >= 33 && y < 33 + 10 * _lines) select(_first + (y - 33) / 10);
			else if (Rect{_right + 2, 33, 16 * _swatch, 16 * _swatch}.contains(x, y))
				_ink = Uint8((x - _right - 2) / _swatch + 16 * ((y - 33) / _swatch));
			else if (_canvas.contains(x, y) && y >= _canvas.y + _canvas.h - stripHeight())
			{
				_frame = (std::min(7, (x - _canvas.x) / (_canvas.w / 8)) + 8 - (_scene == Scene::Iso3D ? _angle : 0)) % 8;
				_play = false;
				load();
			}
			else if (b == SDL_BUTTON_MIDDLE && _canvas.contains(x, y)) _panning = true;
			else if (b == SDL_BUTTON_RIGHT && pixel(x, y) >= 0) _ink = _pic.pixels[pixel(x, y)];
			else if (b == SDL_BUTTON_LEFT) stroke(x, y, SDL_GetModState() & KMOD_SHIFT);
		}
		else if (_panning) { _dx += x - _mouseX; _dy += y - _mouseY; }
		else if (_painting) stroke(x, y, false);
		else if (pixel(x, y) == pixel(_mouseX, _mouseY)) return;
		_mouseX = x;
		_mouseY = y;
	}
	else return;
	draw();
}
}

State *makeSpriteViewer() { return new SpriteViewer; }
}
