// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteStorage.h"
#include "../Engine/CrossPlatform.h"
#include "../Engine/FileMap.h"
#include "../Engine/Options.h"
#include <exception>
#include <iterator>
#include <algorithm>
#include <cctype>

namespace OpenXcom::SpriteStudio
{
using std::to_string;

// Keep the index even when two palette entries have identical RGB values.
// Only index zero is transparent. The destination never comes from mod data.
std::string savePng(const Picture &p, const Colors &colors, std::string name)
{
	if (p.pixels.empty()) return "Empty frame";
	if (p.width <= 0 || p.height <= 0 || size_t(p.width)*p.height != p.pixels.size()) return "Invalid frame size";
	try { return saveFile(name,".png",encodeImage({p.width,p.height,p.pixels,colors})); }
	catch (const std::exception &e) { return e.what(); }
}

std::string saveFile(std::string name, std::string extension, const Pixels &data)
{
	if (data.empty()) return "No data to export";
	const std::string dir = Options::getUserFolder() + "SpriteExports/";
	if (!CrossPlatform::folderExists(dir) && !CrossPlatform::createFolder(dir)) return "Cannot create SpriteExports";
	for (int i = 0; i < 10000; ++i)
	{
		std::string file = name + (i ? "-" + to_string(i) : "") + extension;
		if (!CrossPlatform::fileExists(dir + file))
			return CrossPlatform::writeFile(dir + file, data) ? "Saved  SpriteExports/" + file : "Write failed";
	}
	return "Export folder full";
}

// A virtual path can name a ZIP member. Read its original bytes through the
// engine and never use a mod-supplied path as a destination.
bool Backups::copyFile(const std::string &name)
{
	if (_saved.count(name)) return true;
	auto stream = FileMap::getIStream(name);
	if (!stream || !*stream) return false;
	Pixels data{std::istreambuf_iterator<char>(*stream), {}};
	if (stream->bad() || data.empty()) return false;
	auto file = name.substr(name.find_last_of("/\\") + 1);
	for (char &c : file)
		if (!std::isalnum(static_cast<unsigned char>(c)) && c != '.') c = '_';
	if (!CrossPlatform::writeFile(_dir + to_string(_saved.size()) + "-" + file, data)) return false;
	_saved.insert(name);
	return true;
}

bool Backups::protect(const Picture &p, const Colors &colors, std::string &status)
{
	status = "Backup failed. Check free space and SpriteExports permissions.";
	if (p.pixels.empty()) return false;
	try
	{
		if (_dir.empty())
		{
			std::string root = Options::getUserFolder() + "SpriteExports/";
			for (int i = 0; i < 2; ++i)
			{
				if (!CrossPlatform::folderExists(root) && !CrossPlatform::createFolder(root)) return false;
				if (!i) root += "Backups/";
			}
			int id = 1;
			while (CrossPlatform::folderExists(root + to_string(id))) ++id;
			std::string dir = root + to_string(id) + "/";
			if (!CrossPlatform::createFolder(dir)) return false;
			_dir = dir;
		}
		bool found = false;
		for (const auto &name : p.files)
		{
			if (!FileMap::fileExists(name)) continue;
			found = true;
			if (!copyFile(name)) return false;
			auto tab = name.substr(0, name.find_last_of('.')) + ".TAB";
			if (FileMap::fileExists(tab) && !copyFile(tab)) return false;
			auto mcd = name.substr(0, name.find_last_of('.')) + ".MCD";
			if (FileMap::fileExists(mcd) && !copyFile(mcd)) return false;
		}
		if (!found) // Generated particles may have no backing image.
		{
			if (!_saved.count(p.details))
			{
				status = savePng(p, colors, "original-frame");
				if (status.find("Saved") != 0) return false;
				_saved.insert(p.details);
			}
			status = "Generated frame backed up in SpriteExports";
		}
		else status = "Originals saved in SpriteExports/Backups   " + to_string(_saved.size()) + " files";
		return true;
	}
	catch (const std::exception &e) { status = e.what(); return false; }
}
}
