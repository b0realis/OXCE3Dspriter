// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <map>
#include <string>
#include <vector>

namespace OpenXcom
{
class RuleItem;
class Mod;
namespace YAML { class YamlNodeReader; }
namespace SpriteStudio
{
// A RuleItem loses the source spelling and mod-relative offsets after loading.
// Observe each layer in the engine's own load order, including refNode parents.
void captureItem(const RuleItem *item, const YAML::YamlNodeReader &node);
void forgetItem(const RuleItem *item);

using Properties = std::map<std::string,std::string>;
using ItemChanges = std::map<std::string,Properties>;
enum class Kind { Integer, Decimal, Toggle, Text, List, Map, Resource, Value };
struct Property
{
	std::string key, group;
	Kind kind;
	std::string value, source;
};
std::vector<Property> itemFields(const RuleItem *rule);
std::string checkedValue(const Property &field, const std::string &input);
std::string itemRules(const ItemChanges &items);
void checkItems(const ItemChanges &items, const Mod &mod, bool exporting=true);
const char *battleName(int type);

struct ItemEditor
{
	struct Row { std::string id, name, search; int type; };
	std::vector<Row> catalog;
	std::vector<int> matches, visible;
	std::vector<Property> fields;
	ItemChanges changes;
	std::string id, search, group="Used", filter, key, value, newId;
	int first=0, type=-1;
	bool editedOnly=false;
	size_t caret=0;
	struct Step { std::string id, key, previous; };
	std::vector<Step> history;
	const std::string *edit(const std::string &field) const;
	void change(const std::string &field, const std::string &data);
	void undo();
};
}
}
