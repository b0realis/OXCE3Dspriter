// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteViewer.h"
#include "../Engine/Game.h"
#include "../Engine/Options.h"
#include "../Engine/Screen.h"
#include "../Engine/Surface.h"
#include <fstream>

namespace OpenXcom::SpriteStudio
{
namespace
{
constexpr Size DefaultWindow{1280,800};
Size desktop=DefaultWindow, window=DefaultWindow;
bool changed=false;

fs::path preferences()
{
	return fs::u8path(Options::getUserFolder())/"spriter-display.cfg";
}

void configure(Size size,bool full)
{
	const Size logical=editorSize(size);
	Options::fullscreen=full;
	Options::displayWidth=size.w;
	Options::displayHeight=size.h;
	Options::baseXResolution=logical.w;
	Options::baseYResolution=logical.h;
}
}

Size fitted(Size wanted)
{
	return fitWindow(wanted,desktop);
}

// Read the desktop before SDL opens a window. A game's fullscreen resolution
// says nothing about the space available for a decorated editor window.
void startDisplay()
{
	if (auto info=SDL_GetVideoInfo(); info && info->current_w>0 && info->current_h>0)
		desktop={info->current_w,info->current_h};
	Options::allowResize=true;
	Options::rootWindowedMode=Options::borderless=false;
	Options::captureMouse=SDL_GRAB_OFF;
	Options::useScaleFilter=Options::useXBRZFilter=Options::useHQXFilter=Options::useOpenGL=false;
	Options::nonSquarePixelRatio=Options::keepAspectRatio=false;

	std::ifstream in(preferences());
	std::string version;
	Size saved;
	bool full;
	if (!(in>>version>>saved.w>>saved.h>>full) || version!="Spriter1" || saved.w<480 || saved.h<300)
	{
		saved=DefaultWindow;
		full=false;
	}
	window=fitted(saved);
	configure(full ? desktop : window,full);
}

void saveDisplay()
{
	if (changed)
		std::ofstream(preferences())<<"Spriter1 "<<window.w<<' '<<window.h<<' '<<Options::fullscreen<<'\n';
}

void SpriteViewer::layoutDisplay()
{
	_w=Options::baseXResolution;
	_h=Options::baseYResolution;
	_rail=std::min(190,_w/4);
	_swatch=std::clamp(std::min(_w/80,(_h-190)/16),4,10);
	_right=_w-16*_swatch-6;
	_lines=(_h-64)/10;
	_canvas={_rail+3,44,_right-_rail-6,_h-91};
}

void SpriteViewer::setDisplay(Size size,bool full)
{
	if (full) size=desktop;
	if (full==Options::fullscreen && size==Size{Options::displayWidth,Options::displayHeight}) return;
	configure(size,full);
	_game->getScreen()->resetDisplay();
	if (!full) window={Options::displayWidth,Options::displayHeight};
	changed=true;

	// State owns the page. Replace its pixels in place and rebuild hit regions
	// immediately, without reloading art, selection, undo history or dialogs.
	layoutDisplay();
	*_page=Surface(_w,_h);
	_page->setPalette(_palette);
	State::init();
	_painting=_selecting=_panning=_peek=false;
	_mouseX=_mouseY=-1;
	draw();
}

void SpriteViewer::fitDisplay()
{
	setDisplay(fitted(DefaultWindow),false);
}

void SpriteViewer::toggleFullscreen()
{
	setDisplay(window,!Options::fullscreen);
}

bool SpriteViewer::displayEvent(const SDL_Event &event)
{
	if (event.type==SDL_VIDEORESIZE)
	{
		if (!Options::fullscreen && event.resize.w>0 && event.resize.h>0)
			setDisplay({std::max(480,event.resize.w),std::max(300,event.resize.h)},false);
		return true;
	}
	if (event.type!=SDL_KEYDOWN) return false;
	const auto &key=event.key.keysym;
	if (key.sym==SDLK_F10) fitDisplay();
	else if (key.sym==SDLK_F11 || (key.sym==SDLK_RETURN && (key.mod&KMOD_ALT)) ||
		(key.sym==SDLK_f && (key.mod&KMOD_META) && (key.mod&KMOD_CTRL)))
		toggleFullscreen();
	else return false;
	return true;
}
}
