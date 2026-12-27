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
#include "../lodepng.h"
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
using Key = std::tuple<View, int, int, int, bool>; // source, row, direction/frame, step, FPS
using Colors = std::array<SDL_Color, 256>;

struct Rect
{
	int x, y, w, h;
	bool contains(int a, int b) const { return a >= x && b >= y && a < x + w && b < y + h; }
};

enum Tool { Atlas, Units, Frames, Info, Export, Sheet, Close, Prev, Next, Pose, Play, Mode,
	PaletteNext, Red, Green, Blue, Erase, Undo, Reset, Smaller, Fit, Bigger, Search, Grid };

std::string upper(std::string text)
{
	for (char &c : text) if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
	return text;
}

// Keep the index even when two palette entries have identical RGB values.
// Only index zero is transparent. The destination never comes from mod data.
std::string savePng(const Picture &p, const Colors &colors, std::string name)
{
	if (p.pixels.empty()) return "Empty frame";
	lodepng::State state;
	state.encoder.auto_convert = 0;
	for (auto *format : {&state.info_png.color, &state.info_raw})
	{
		format->colortype = LCT_PALETTE;
		format->bitdepth = 8;
		for (int i = 0; i < 256; ++i)
		{
			const auto &c = colors[i];
			if (lodepng_palette_add(format, c.r, c.g, c.b, i ? 255 : 0)) return "Palette error";
		}
	}
	Pixels png;
	if (lodepng::encode(png, p.pixels.data(), p.width, p.height, state)) return "PNG error";
	const std::string dir = Options::getUserFolder() + "SpriteExports/";
	if (!CrossPlatform::folderExists(dir) && !CrossPlatform::createFolder(dir)) return "Cannot create SpriteExports";
	for (int i = 0; i < 10000; ++i)
	{
		std::string file = name + (i ? "-" + to_string(i) : "") + ".png";
		if (!CrossPlatform::fileExists(dir + file))
			return CrossPlatform::writeFile(dir + file, png) ? "Saved  SpriteExports/" + file : "Write failed";
	}
	return "Export folder full";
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
	bool _fps = true, _play = false, _info = false, _find = false, _grid = false;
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
	bool walks() const { return _view == View::Unit && row() >= 0 && _library.entries(_view)[row()].movable; }
	Key key() const { return {_view, row(), _frame, _phase, _view == View::Unit && _fps}; }
	void load();
	void filter();
	void select(int index);
	void palette(int delta);
	void tint(Tool channel, int delta);
	int stripHeight() const;
	void drawStrip();
	void command(Tool tool, int delta = 1);
	void exportPng(bool all);
	void remember();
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
	_lines((_h - 64) / 10), _canvas{_rail + 3, 29, _right - _rail - 6, _h - 76}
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
	if (!_ink) return;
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
		if (!walks()) _phase = 0;
		_pic = _library.read(_view, row(), _frame, _phase, _fps);
		if (_pic.pixels.empty() && _view == View::Unit) _play = false;
		if (_pic.count) _frame %= _pic.count;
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
	if (_view == View::Frames) _frame = 0;
	_dx = _dy = 0;
	load();
}

void SpriteViewer::exportPng(bool all)
{
	if (all)
	{
		Picture atlas = _library.atlas();
		for (auto &[id, pixels] : _edits)
		{
			auto [view, r, f, phase, fps] = id;
			if (view != View::Atlas) continue;
			for (int y = 0; y < 32; ++y)
				std::copy_n(pixels.data() + y * 64, 64, atlas.pixels.data() + (r * 32 + y) * 512 + f * 64);
		}
		_message = savePng(atlas, _colors, "Turrets");
		return;
	}
	std::string name = _view == View::Atlas ? "atlas" : _view == View::Frames ? "frame" : _fps ? "fps" : "unit";
	_message = savePng(_pic, _colors, name + "-" + to_string(row()) + "-" + to_string(_frame) + "-" + to_string(_phase));
}

void SpriteViewer::remember()
{
	_play = false;
	if (_undo.size() >= 32) _undo.erase(_undo.begin());
	_undo.push_back(_pic.pixels);
	_redo.clear();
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
	if (_pic.pixels.empty()) return;
	remember();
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
	if (!_painting) remember();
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
		if (_stripRow != row()) _strip[dir] = _library.read(View::Atlas, row(), dir, 0, true).pixels;
		auto edit = _edits.find({View::Atlas, row(), dir, 0, false});
		const Pixels &pixels = edit == _edits.end() ? _strip[dir] : edit->second;
		int left = _canvas.x + cell * dir;
		box({left, y, cell - 1, stripHeight() - 3}, _panel);
		if (_frame == dir) box({left, y + stripHeight() - 2, cell - 1, 2}, _accent);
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
		if (_view == View::Unit && !_pic.details.empty()) reason = _pic.details;
		text(v.x + 5, v.y + 5, v.w - 10, reason, _muted, true);
		return;
	}
	if (!_zoom) _zoom = std::clamp(std::min(v.w / _pic.width, v.h / _pic.height), 1, 48);
	_x = v.x + (v.w - _pic.width * _zoom) / 2 + _dx;
	_y = v.y + (v.h - _pic.height * _zoom) / 2 + _dy;
	for (int y = std::max(_y, v.y); y < std::min(_y + _pic.height * _zoom, v.y + v.h); ++y)
	{
		auto *line = _page->getRaw(0, y);
		int sy = (y - _y) / _zoom;
		for (int x = std::max(_x, v.x); x < std::min(_x + _pic.width * _zoom, v.x + v.w); ++x)
		{
			int sx = (x - _x) / _zoom;
			Uint8 color = _pic.pixels[sy * _pic.width + sx];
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
	text(115, 3, _w - 272, "OXCE3Dspriter", _accent);
	button(_w - 155, 2, 30, Info, "Info", _info);
	button(_w - 124, 2, 40, Export, "Export");
	if (_view == View::Atlas) button(_w - 83, 2, 40, Sheet, "Sheet");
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
			"Export   Current frame     Sheet   FPS atlas with edits\n"
			"Edits stay in this viewer. Enable other mods through Mods.\n"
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
	drawCanvas();
	y = _h - 44;
	button(v.x, y, 14, Prev, "<");
	button(v.x + 16, y, 14, Next, ">");
	button(v.x + 32, y, 29, Play, _play ? "Stop" : "Play", _play);
	if (_view == View::Unit)
	{
		button(v.x + 63, y, 32, Mode, _fps ? "FPS" : "ISO", _fps);
		if (walks()) button(v.x + 97, y, 37, Pose, _phase ? "Step " + to_string(_phase) : "Idle");
	}
	std::string frame = _view == View::Frames ? "Frame " : "Dir ";
	text(v.x, y + 14, v.w, frame + to_string(_frame) + "/" + to_string(std::max(0, _pic.count - 1)) + "   " +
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
	if (tool != Play) _play = false;
	if (tool != Close) _confirm = false;
	if (tool != Info) _info = false;
	switch (tool)
	{
	case Atlas: case Units: case Frames:
	{
		View next = tool == Atlas ? View::Atlas : tool == Units ? View::Unit : View::Frames;
		bool sameList = next != View::Atlas && _view != View::Atlas;
		_view = next;
		_frame = next == View::Frames ? 0 : 3;
		_phase = _zoom = 0;
		if (sameList) select(_index);
		else { _filter.clear(); filter(); }
		break;
	}
	case Info: _info = !_info; break;
	case Export: case Sheet: exportPng(tool == Sheet); break;
	case Close:
		if (!_confirm && (!_edits.empty() || !_tints.empty()))
		{
			_message = "Close again to discard session edits. Export first to keep them.";
			_confirm = true;
		}
		else _game->popState();
		break;
	case Play: _play = !_play; _nextTick = SDL_GetTicks(); break;
	case Pose: _phase = (_phase + 9 + delta) % 9; load(); break;
	case Mode: _fps = !_fps; load(); break;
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
		if (_edits.erase(key()))
		{
			remember();
			_pic.pixels = _original;
		}
		break;
	case Smaller: _zoom = std::max(1, _zoom - 1); break;
	case Bigger: _zoom = std::min(48, _zoom + 1); break;
	case Fit: _zoom = _dx = _dy = 0; break;
	default: break;
	}
}

void SpriteViewer::think()
{
	if (!_play || Sint32(SDL_GetTicks() - _nextTick) < 0) return;
	_nextTick = SDL_GetTicks() + (_view == View::Unit ? 110 : 200);
	if (walks()) _phase = _phase % 8 + 1;
	else if (_pic.count) _frame = (_frame + 1) % _pic.count;
	load();
	draw();
}

void SpriteViewer::handle(Action *action)
{
	auto &e = *action->getDetails();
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
				if (_view == View::Frames && _pic.count)
				{
					_frame = std::clamp(_frame + (key.sym == SDLK_PAGEUP ? -10 : 10), 0, _pic.count - 1);
					load();
				}
				else select(_index + (key.sym == SDLK_PAGEUP ? -_lines : _lines));
				break;
			case SDLK_HOME: select(0); break;
			case SDLK_END: select((int)_matches.size() - 1); break;
			case SDLK_SPACE: command(Play); break;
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
				_frame = std::min(7, (x - _canvas.x) / (_canvas.w / 8));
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
