// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "SpriteSession.h"
#include "SpriteDisplay.h"
#include "SpriteStage.h"
#include "SpriteTools.h"
#include "../Engine/State.h"
#include "../Engine/Font.h"
#include <functional>
#include <optional>

namespace OpenXcom::SpriteStudio
{
enum class Panel { Closed, Files, Open, Layout, Save, Mod, Tools, Layers, Batch, Palette, Items, Overview, Terrain };
enum class Op { Cut, Copy, Paste, Clear, Fill, Mirror, Flip, Move };
enum class Batch { Shift, Clone, Mirror, Swap, Remap, Ramp };
enum Tool { Atlas, Units, Frames, Effects, Sheets, Guns, Info, Export, Sheet, Backup, Close, Prev, Next, CyclePose, Play,
	PixelMode, Classic, Iso3D, FPS, Rotate, StepBack, StepNext, PaletteNext, Red, Green, Blue, Erase, Undo, Reset, Smaller, Fit, Bigger, Search, Grid,
	Art, Ground, ClassicBox, RealBox, Stand, Kneel, Lift, Part, Loft, Rules, Mask, Onion, Speed, BrowseEdits, FileMenu, EditMenu, LayerMenu, Choose, ActionButton, HandObs, Large, NewHand, NewFour, Side, HandPose, Tiles, Q0, Q1, Q2, Q3, Join, ItemMenu, CopyIcon, PasteIcon, ClearIcon, WriteItems, SlotGrid,
	GridOptions, GridInk, GridLight, GridDark, GridAccent, GridFaint, GridBold,
	GridNarrow, GridWide, GridShort, GridTall, GridLink, GridNumbers, Grid1, Grid4, Grid8, Grid16, BrowseSheet, ImagesOnly, TerrainOnly, TerrainTab,
	Parts, PartGuide, BackToPose };

class SpriteViewer final : public State
{
	Library _library;
	View _view = View::Atlas;
	const Font *_font;
	Surface *_page;
	int _w, _h, _rail, _swatch, _right, _lines;
	Rect _canvas;
	void layoutDisplay();
	void fitDisplay();
	void toggleFullscreen();
	void setDisplay(Size size,bool fullscreen);
	bool displayEvent(const SDL_Event &event);
	struct Button { Rect box; Tool tool; };
	std::vector<Button> _buttons;
	std::vector<int> _matches;
	int _index = 0, _first = 0, _frame = 3, _phase = 0;
	Selection _selection;
	Tool _tool = Art;
	int _part = 0;
	Rect _footprint{};
	bool _clear = false;
	std::map<std::string, Shape> _shapes;
	History<std::string, Shape> _history;
	int groundX() const;
	int groundY() const;
	Shape shape() const;
	void adjustShape(Tool tool, int delta);
	void drawTools(int x, int y, int width);
	void guides(Rect v);
	Scene _scene = Scene::Pixels;
	Backups _backups;
	int _angle = 0, _start = 0, _end = -1;
	bool _play = false, _info = false, _find = false;
	PixelGrid _grid;
	Mapping _gridBlend{};
	bool _gridDirty=true, _gridOptions=false;
	Rect viewport() const;
	int fitZoom(Rect v) const;
	void drawRulers(Rect v,int stepX,int stepY);
	void drawGridOptions(int x,int y,int width);
	void adjustGrid(Tool tool);
	bool _onion = false, _peek = false;
	int _speed = 1;
	Pixels _previous;
	Uint32 _nextTick = 0;
	std::string _filter, _message;
	std::vector<std::string> _palettes;
	int _paletteIndex = 0;
	Colors _colors{}, _baseColors{};
	std::map<int, Colors> _tints;
	std::array<Pixels, 8> _strip;
	int _stripRow = -1;
	Uint8 _ink = 1, _paper, _panel, _accent, _white, _muted, _dark;
	Picture _pic;
	Picture _original;
	int _zoom = 0, _dx = 0, _dy = 0, _x = 0, _y = 0;
	int _mouseX = -1, _mouseY = -1;
	bool _painting = false, _recorded = false, _panning = false, _confirm = false;
	// Edits are session-local. Only changed frames take extra storage.
	std::map<Key, Frame> _edits;
	EditHistory _pixelHistory;
	Panel _menu = Panel::Closed;
	struct MenuItem { Rect rect; std::function<void()> run; };
	std::vector<MenuItem> _menuItems;
	std::string *_field = nullptr;
	std::string _path, _cw, _ch, _cols, _rows, _sheet, _firstCell, _rawSheet, _rawFirst;
	fs::path _folder;
	std::vector<fs::path> _files;
	int _scroll = 0;
	Document _pending;
	bool _fallback = false, _useImage = true, _looseBackup = false, _convert = false, _replace = false;
	bool _sparse = true, _layerOnly = false;
	int _layer = 0;
	Picture _solo;
	// In Parts the active picture is always the real sheet cell. The assembled
	// pose is a read-only reference, never a flattened editing target.
	struct PartView { Picture pose; int index; bool dirty=false; };
	std::optional<PartView> _parts;
	bool _partGuide=true;
	void openParts(int index);
	void pickPart(int index);
	void stepPart(int direction,int tick);
	void drawParts();
	int firstPart() const;
	int partHeight() const { return _rail>=136 && _h>=380 ? 128 : 88; }
	int partRows() const;
	void refreshParts();
	void editSource(Key actor,Picture pose,int index);
	int _template = -1;
	int _pasteAt=-1;
	bool _pasting=false, _matchPaste=false;
	std::map<Key,std::pair<int,int>> _offsets;
	Key _activeSource;
	int _reviewStart=0;
	bool _largeOnly=false, _returnLarge=false;
	int _hand=0;
	Pose _handPose=Pose::Idle;
	std::optional<Key> _linkedUnit;
	bool handView() const;
	bool fourView() const;
	int listLines() const;
	void quadrant(int part);
	void drawAssembly();
	Picture assembly(int facing=-1);
	void applyRig();
	void handModel();
	void bindHand(int index);
	void saveRig();
	void exportHand();
	std::string _item;
	ItemEditor _items;
	bool pendingProperty() const;
	void openItems();
	bool _slotGrid=true;
	Frame _copiedIcon;
	std::string _copiedItem;
	void drawInventory();
	void editInventory(Tool tool);
	void writeItems(const Document *hand=nullptr);
	void syncInventory();
	bool changedItem(const std::string &id) const;
	void createItem();
	void undoItem();
	void itemCatalog();
	void selectItem(const std::string &id);
	void selectProperty(const std::string &key);
	void applyProperty(int delta=0, bool reset=false);
	void drawItems();
	TerrainEditor _terrain;
	bool _terrainSets=false;
	void openTerrain();
	void loadTerrain(const std::string &sheet);
	void terrainEvent(Action *action);
	void drawTerrain();
	void paintTerrain();
	void writeTerrainRules();
	void adjustTerrain(int field,int amount);
	void itemKey(SDL_keysym key);
	bool _flat=false, _individual=false;
	std::vector<Key> _previewFrames;
	void previewUses();
	std::optional<Key> _returnPose;
	Pick _pick = Pick::Box;
	Marquee _area;
	bool _selecting = false;
	int _dragAt = -1;
	Image _clipboard;
	Pixels _clipEffects;
	Batch _batch = Batch::Shift;
	int _mx=0, _my=0, _fromRamp=-1, _toRamp=-1, _brightness=0;
	int _source=0, _target=0, _activeCell=0;
	bool _allDirections = false, _allLayers = false;
	std::map<Key,Frame> _plan;
	std::vector<Picture> _previews;
	int _clipped=0, _affected=0;
	Colors gameColors() const;
	void show(Panel menu);
	void drawPanel();
	SheetLayout _sheetView;
	int _cell=0, _column=0, _row=0, _scale=1000;
	bool _linesOn=true, _labels=false;
	struct SheetWindow
	{
		int x, y, w, h, across, down;
		int hit(int x, int y, int left, int top, const SheetLayout &sheet) const;
	};
	SheetWindow sheetWindow() const;
	void openOverview(bool fullSet=false);
	int sheetFit() const;
	void overviewKey(SDLKey sym);
	void focusCell(int index);
	void enterCell();
	void drawOverview();
	void overviewEvent(Action *action);
	void panelEvent(Action *action);
	void chooseFolder(fs::path path);
	bool hasWork() const;
	void openPath();
	void newSheet(int model = -1,Document::Kind kind=Document::Grid);
	void acceptImage();
	void switchTo(const Key &key);
	void loose();
	void saveAll();
	void saveAs();
	Document currentSheet(bool range);
	void targetSheet();
	void applySheet();
	void modCopy();
	void inspect(int pixel);
	void selectLayer(int index);
	void editLayer();
	void returnToPose();
	Scene _returnScene=Scene::Pixels;
	void selectTool(Pick mode);
	void region(Op op, int dx=0, int dy=0, bool external=false);
	void applyPlan();
	void planBatch();
	void drawFilmstrip(int x,int y,int width);
	Frame edited(const Key &id,const Frame &base) const;
	void snapshot(const Key &id, Edits &before) const;
	void dispatch(Action *action);
	int row() const { return _matches.empty() ? -1 : _matches[_index]; }
	bool raw() const { return _view != View::Atlas && !actorView(_view); }
	int facing() const { return raw() ? _frame : (_frame + (_scene == Scene::Iso3D ? _angle : 0)) % 8; }
	Key keyFor(int frame, int step) const
	{
		// Frames, Sheets and Effects may point at exactly the same raw frame.
		// Guns is another route to a unit's composed firing pose.
		if (_view==View::Inventory && row()>=0) return Key::inventory(_library.entries(_view)[row()].name);
		if (_view == View::Loose) return {View::Loose,0,frame,0,Pose::Idle,-1,false,{}};
		if (raw() && row() >= 0)
		{
			const auto &e = _library.entries(_view)[row()];
			return {View::Sheets, 0, e.first + frame, 0, Pose::Idle, -1, false, e.sheet};
		}
		if (!actorView(_view)) return {_view, row(), frame, 0, Pose::Idle, -1, false, {}};
		return {View::Unit, _selection.model, frame, step, _view == View::Guns ? Pose::Fire : _selection.pose,
			_selection.gun, _selection.fps, {}, _selection.left};
	}
	Key key() const { return keyFor(facing(), _phase); }
	int last() const { return _end < 0 ? _pic.count-1 : _end; }
	int delay() const { return (_view == View::Atlas ? 400 : 220) >> _speed; }
	void advance(int delta);
	void pause();
	void onion();
	void zoomAt(int x, int y, int delta);
	std::string filename(bool sequence) const;
	void drawStatus();
	bool protect();
	void load();
	void filter(int index = 0, int frame = -1, int phase = 0);
	void select(int index, int frame = -1, int phase = 0);
	void nextEdit();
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

}
