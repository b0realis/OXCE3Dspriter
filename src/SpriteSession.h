// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "SpriteLibrary.h"
#include "SpriteItems.h"
#include "SpriteTerrain.h"
#include <filesystem>

namespace OpenXcom::SpriteStudio
{
namespace fs = std::filesystem;
using Shapes = std::map<std::string,Shape>;
using Tints = std::map<int,Colors>;

struct Session
{
	Edits edits;
	Shapes shapes;
	Tints tints;
	Document document;
	int palette = 0;
	bool embedded = true;
	std::string target{}, first{};
	std::map<int,int> death{};
	int model=-1;
	ItemChanges items{};
	PixelGrid grid{};
	bool slotGrid=true;
	TileChanges terrain{};
};

fs::path exports();
fs::path freshFolder(const std::string &name);
void writeNew(const fs::path &file, const Pixels &data);
void writeText(const fs::path &file, const std::string &data);
void writeMetadata(const fs::path &folder);
void backupLoose(const fs::path &file);
void saveSession(const fs::path &folder, const Session &session, Library &library,
	const std::vector<std::string> &palettes, const Colors &colors);
Session readSession(const fs::path &file, Library &library, const std::vector<std::string> &palettes);
std::string exportTerrain(Library &library, const std::string &sheet, const Edits &edits);
std::string exportRules(Library &library, const std::string &sheet, int first,
	const Document &image, const std::vector<int> &cells = {});

// A patch holds the previous overrides. An empty frame means "use source".
// Undo swaps the patch with the live overrides, so redo is symmetric.
class EditHistory
{
	std::deque<Edits> past, future;
public:
	void record(Edits before);
	void forget(View view, const std::string &sheet = {});
	bool restore(const Key &key, Edits &current, bool redo);
};
}
