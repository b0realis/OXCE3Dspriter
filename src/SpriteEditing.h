// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <deque>
#include <iterator>
#include <utility>
#include <vector>

namespace OpenXcom::SpriteStudio
{
using Pixels = std::vector<unsigned char>;

// Match the ASCII identifiers used by the rules, independent of locale.
inline char searchChar(char c)
{
	return c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
}

// Keep the classification of shot effects attached to the artwork. Both
// planes must move together, including when restoring an earlier edit.
struct Frame
{
	Pixels pixels, effects;

	bool operator==(const Frame &other) const
	{
		return pixels == other.pixels && effects == other.effects;
	}

	bool solid(int i) const { return pixels[i] && (effects.empty() || !effects[i]); }

	Frame shifted(int width, int dx, int dy) const
	{
		Frame result{Pixels(pixels.size()), Pixels(effects.size())};
		const int height = int(pixels.size() / width);
		for (int y = std::max(0, -dy); y < std::min(height, height-dy); ++y)
			for (int x = std::max(0, -dx); x < std::min(width, width-dx); ++x)
			{
				int from = y*width+x, to = (y+dy)*width+x+dx;
				result.pixels[to] = pixels[from];
				if (!effects.empty()) result.effects[to] = effects[from];
			}
		return result;
	}
};

// One bounded history across the session. Undo only the selected frame
// (or armour), without throwing away its history when the artist plays a clip.
template<class Key, class Value>
class History
{
	struct Change { Key key; Value before; };
	std::deque<Change> _undo, _redo;
public:
	void record(const Key &key, const Value &before)
	{
		_redo.erase(std::remove_if(_redo.begin(), _redo.end(),
			[&](const auto &c) { return c.key == key; }), _redo.end());
		if (_undo.size() + _redo.size() >= 32)
			(_redo.empty() ? _undo : _redo).pop_front();
		_undo.push_back({key, before});
	}

	bool restore(const Key &key, Value &current, bool redo)
	{
		auto &from = redo ? _redo : _undo, &to = redo ? _undo : _redo;
		auto it = std::find_if(from.rbegin(), from.rend(), [&](const auto &c) { return c.key == key; });
		if (it == from.rend()) return false;
		std::swap(current, it->before);
		to.push_back(std::move(*it));
		from.erase(std::next(it).base());
		return true;
	}
};

// A manual seek can leave the B..N loop. Re-enter it from the correct end.
inline int stepInLoop(int current, int delta, int first, int last)
{
	if (current < first || current > last) return delta > 0 ? first : last;
	if (current + delta > last) return first;
	if (current + delta < first) return last;
	return current + delta;
}
}
