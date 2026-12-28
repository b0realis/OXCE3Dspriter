// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteImage.h"
#include <cstring>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <objc/message.h>
#include <objc/runtime.h>
#else
#include <cstdio>
#include <cstdlib>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif

namespace OpenXcom::SpriteStudio
{
namespace
{
// Keep the original indexed bitmap on the private clipboard. PNG is the
// portable system representation, including transparency and duplicate RGBs.
constexpr size_t MaxClipboard = 64*1024*1024;
#ifdef _WIN32
bool transfer(Pixels &data, bool write, bool text=false)
{
	UINT format = text ? CF_UNICODETEXT : RegisterClipboardFormatA("PNG");
	if (!format || !OpenClipboard(GetActiveWindow())) return false;
	bool ok = false;
	if (write)
	{
		auto h = GlobalAlloc(GMEM_MOVEABLE, data.size());
		if (auto p = GlobalLock(h))
		{
			std::memcpy(p,data.data(),data.size());
			GlobalUnlock(h);
			ok = EmptyClipboard() && SetClipboardData(format,h);
		}
		if (h && !ok) GlobalFree(h);
	}
	else if (auto h = GetClipboardData(format))
	{
		size_t n = GlobalSize(h);
		if (n && n<=MaxClipboard)
			if (auto *p = static_cast<Uint8 *>(GlobalLock(h)))
			{
				data.assign(p,p+n);
				GlobalUnlock(h);
				ok = true;
			}
	}
	CloseClipboard();
	return ok;
}
#elif defined(__APPLE__)
// SDL 1.2 has no image clipboard. AppKit is already linked by the Mac app.
template<typename Result=id, typename... Args>
Result send(id obj, const char *method, Args... args)
{
	return reinterpret_cast<Result(*)(id,SEL,Args...)>(objc_msgSend)(obj,sel_registerName(method),args...);
}
bool transfer(Pixels &data, bool write, bool text=false)
{
	auto board = send(reinterpret_cast<id>(objc_getClass("NSPasteboard")),"generalPasteboard");
	auto type = send(reinterpret_cast<id>(objc_getClass("NSString")),"stringWithUTF8String:",text?"public.utf8-plain-text":"public.png");
	if (write)
	{
		auto blob = send(reinterpret_cast<id>(objc_getClass("NSData")),"dataWithBytes:length:",data.data(),data.size());
		send<long>(board,"clearContents");
		return send<BOOL>(board,"setData:forType:",blob,type);
	}
	auto blob = send(board,"dataForType:",type);
	auto count = send<size_t>(blob,"length");
	if (!count || count > MaxClipboard) return false;
	auto *p = send<const Uint8 *>(blob,"bytes");
	data.assign(p,p+count);
	return true;
}
#else
// Use the desktop's clipboard helper if installed. No shell, user-supplied
// command, filenames or persistent exchange files.
bool transfer(Pixels &data, bool write, bool text=false)
{
	const char *wayland[] = {write?"wl-copy":"wl-paste","--type",text?"text/plain":"image/png",write ? nullptr : "--no-newline",nullptr};
	const char *x11[] = {"xclip","-selection","clipboard","-t",text?"UTF8_STRING":"image/png",write?"-in":"-out",nullptr};
	auto args = std::getenv("WAYLAND_DISPLAY") ? wayland : x11;
	auto *file = std::tmpfile();
	if (!file) return false;
	bool ok = !write || std::fwrite(data.data(),1,data.size(),file) == data.size();
	std::rewind(file);
	posix_spawn_file_actions_t actions;
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions,fileno(file),write ? STDIN_FILENO : STDOUT_FILENO);
	pid_t child;
	ok = ok && !posix_spawnp(&child,args[0],&actions,nullptr,const_cast<char **>(args),environ);
	posix_spawn_file_actions_destroy(&actions);
	int status = -1;
	ok = ok && waitpid(child,&status,0)==child && status==0;
	if (ok && !write)
	{
		std::fseek(file,0,SEEK_END);
		long size = std::ftell(file);
		ok = size>0 && size_t(size)<=MaxClipboard;
		if (ok)
		{
			data.resize(size_t(size));
			std::rewind(file);
			ok = std::fread(data.data(),1,data.size(),file)==data.size();
		}
	}
	std::fclose(file);
	return ok;
}
#endif
}

void copyItemText(const std::string &text)
{
#ifdef _WIN32
	int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.c_str(),-1,nullptr,0);
	std::wstring wide(n,L'\0');
	if (!n || !MultiByteToWideChar(CP_UTF8,0,text.c_str(),-1,wide.data(),n)) throw std::runtime_error("Invalid text");
	Pixels bytes(wide.size()*sizeof(wchar_t));
	std::memcpy(bytes.data(),wide.data(),bytes.size());
#else
	Pixels bytes(text.begin(),text.end());
#endif
	if (!transfer(bytes,true,true)) throw std::runtime_error("Text clipboard unavailable");
}

std::string pasteItemText()
{
	Pixels bytes;
	if (!transfer(bytes,false,true) || bytes.size()>131074) throw std::runtime_error("No short text on clipboard");
#ifdef _WIN32
	std::wstring wide(bytes.size()/sizeof(wchar_t),L'\0');
	std::memcpy(wide.data(),bytes.data(),wide.size()*sizeof(wchar_t));
	int n=WideCharToMultiByte(CP_UTF8,0,wide.c_str(),-1,nullptr,0,nullptr,nullptr);
	std::string s(n,'\0');
	if (!n || !WideCharToMultiByte(CP_UTF8,0,wide.c_str(),-1,s.data(),n,nullptr,nullptr)) throw std::runtime_error("Invalid text");
	s.pop_back();
	return s;
#else
	return {bytes.begin(),bytes.end()};
#endif
}

bool copyImage(const Image &image)
{
	Pixels bytes = encodeImage(image);
	return transfer(bytes,true);
}

Image pasteImage(const Colors &to)
{
	Pixels bytes;
	if (!transfer(bytes,false)) return {};
	Image image = decodeImage(bytes,&to);
	image.useZero();
	return image;
}
}
