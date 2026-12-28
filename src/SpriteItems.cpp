// SPDX-License-Identifier: GPL-3.0-or-later
#include "SpriteItems.h"
#include "../Engine/Yaml.h"
#include "../Mod/Mod.h"
#include "../Mod/RuleItem.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace OpenXcom::SpriteStudio
{
using std::string;
using std::to_string;
using Node = YAML::YamlNodeReader;
using Error = std::runtime_error;

namespace
{
// Keep only the last definition of each field. Never retain readers into
// a parser arena, which is freed as soon as the engine finishes a file.
struct Source { string value, location; };
std::unordered_map<const RuleItem*,std::map<string,Source>> sources;

bool identifier(const string &s)
{
	return !s.empty() && s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.")==string::npos;
}

string scalar(const string &s)
{
	if (identifier(s) && s!="-" && s!="---" && s!="..." && s!="null") return s;
	string out="\"";
	for (unsigned char ch : s)
	{
		switch (ch)
		{
		case '\n': out+="\\n"; break;
		case '\r': out+="\\r"; break;
		case '\t': out+="\\t"; break;
		case '"': case '\\': out+='\\'; out+=ch; break;
		default:
			if (ch<32)
			{
				const char *hex="0123456789abcdef";
				out+="\\x"; out+=hex[ch/16]; out+=hex[ch%16];
			}
			else out+=ch;
		}
	}
	return out+'"';
}

// Re-emit a single value. Even session imports cannot inject a second rule,
// a document boundary, or an adjacent property into an exported file.
string flow(const Node &node, bool strict=false, int depth=0)
{
	if (strict && node.hasValTag()) throw Error("Enter a value without YAML tags");
	if (depth>32) throw Error("Item property nested too deeply");
	if (node.hasNullVal()) return "null";
	if (node.hasVal()) return scalar(string(node.val()));
	bool map=node.isMap();
	string out=map ? "{" : "[";
	for (const auto &n:node.children())
	{
		if (out.size()>1) out+=", ";
		if (map) out+=scalar(string(n.key()))+": ";
		out+=flow(n,strict,depth+1);
	}
	return out+(map ? "}" : "]");
}

// Collapse alternative spellings to the same control. Never write both
// tuSnap and costSnap.time, or both compatibleAmmo and ammo.0.compatibleAmmo.
string canonical(const string &key)
{
	if (key=="autoShots") return "confAuto.shots";
	if (key=="flatRate") return "flatUse.time";
	if (key=="psiTargetMatrix") return "targetMatrix";
	if (key.compare(0,7,"ammo.0.")==0) return key.substr(7);
	if (key.compare(0,4,"cost")!=0 && key.compare(0,4,"flat")!=0) return key;
	for (string action : {"Aimed","Auto","Snap","Melee","Use","MindControl","Panic","Throw","Prime","Unprime"})
	{
		if (key=="cost"+action+".time") return "tu"+action;
		if (key=="flat"+action) return key+".time";
	}
	return key;
}

bool nested(const string &key)
{
	return key=="damageAlter" || key=="meleeAlter" || key=="ammo" || key=="ai" ||
		key=="inventoryMoveCost" || key=="fuseTriggerEvents" || key.compare(0,5,"ammo.")==0 ||
		key.compare(0,4,"conf")==0 || (key.compare(0,4,"cost")==0 && key!="costBuy" && key!="costSell") ||
		key.compare(0,4,"flat")==0;
}

void collect(std::map<string,Source> &out, const Node &node, const string &prefix, const string &file)
{
	for (const auto &n : node.children())
	{
		string key=prefix+string(n.key());
		if (key=="type" || key=="refNode" || key=="delete" || !identifier(key)) continue;
		if (n.isMap() && nested(key))
			collect(out,n,key+".",file);
		else
		{
			string location=file;
			if (!file.empty()) location+=":"+to_string(n.getLocationInFile().line);
			if (n.hasValTag()) location+=" "+n.getValTag();
			out[canonical(key)]={flow(n),std::move(location)};
		}
	}
}

std::vector<Property> schema()
{
	std::vector<Property> result;
	auto add=[&](const string &group,Kind kind,const string &keys,const string &prefix=""){
		std::istringstream input(keys);
		for (string key;input>>key;) result.push_back({prefix+key,group,kind,{},{}});
	};
	using K=Kind;
	add("Item",K::Text,"name nameAsAmmo ufopediaType");
	add("Item",K::Integer,"battleType weight invWidth invHeight armor defaultInvSlotX defaultInvSlotY inventoryMoveCost.basePercent turretType");
	add("Item",K::Toggle,"twoHanded blockBothHands fixedWeapon fixedWeaponShow underwaterOnly landOnly isConsumable isAmmoRechargeable isFireExtinguisher specialUseEmptyHand specialUseEmptyHandShow hiddenOnMinimap");
	add("Item",K::Text,"defaultInventorySlot");
	add("Item",K::List,"categories supportedInventorySections");
	add("Combat",K::Integer,"power damageType blastRadius clipSize meleePower meleeType powerForAnimation maxRange minRange aimRange snapRange autoRange dropoff kneelBonus oneHandedPenalty noLOSAccuracyPenalty bulletSpeed explosionSpeed waypoints sprayWaypoints shotgunPellets shotgunBehavior shotgunSpread shotgunChoke");
	add("Combat",K::Decimal,"powerRangeThreshold powerRangeReduction");
	add("Combat",K::Toggle,"hidePower ignoreAmmoPower strengthApplied skillApplied arcingShot LOSRequired psiRequired manaRequired");
	add("Combat",K::Integer,"throwRange underwaterThrowRange throwDropoffRange underwaterThrowDropoffRange throwDropoff fuseType explodeInventory specialChance specialType targetMatrix ai.useDelay ai.meleeHitCount experienceTrainingMode manaExperience");
	add("Combat",K::Toggle,"defaultBehavior throwTrigger throwExplode proximityTrigger proximityExplode","fuseTriggerEvents.");
	for (int i=0;i<RuleItem::AmmoSlotMax;++i)
	{
		auto prefix=i ? "ammo."+to_string(i)+"." : "";
		add("Ammo",K::List,"compatibleAmmo",prefix);
		add("Ammo",K::Integer,"tuLoad tuUnload",prefix);
	}
	for (string name : {"Snap","Aimed","Auto","Melee","Use","Throw","Prime","Unprime","MindControl","Panic"})
	{
		if (name!="Prime" && name!="Unprime") add("Actions",K::Integer,"accuracy"+name);
		add("Actions",K::Integer,"tu"+name);
		add("Actions",K::Integer,"energy morale health stun mana","cost"+name+".");
		if (name!="MindControl" && name!="Panic")
			add("Actions",K::Toggle,"time energy morale health stun mana","flat"+name+".");
		if (name!="Snap" && name!="Aimed" && name!="Auto" && name!="Melee") continue;
		auto prefix="conf"+name+".";
		add("Actions",K::Integer,"shots spendPerShot ammoSlot ammoZombieUnitChanceOverride ammoSpawnUnitChanceOverride ammoSpawnItemChanceOverride",prefix);
		add("Actions",K::Toggle,"arcing followProjectiles",prefix);
		add("Actions",K::Text,"name shortName",prefix);
	}
	add("Actions",K::Integer,"accuracyCloseQuarters");
	add("Art",K::Resource,"handSprite bigSprite floorSprite bulletSprite specialIconSprite customItemPreviewIndex hitAnimation hitMissAnimation meleeAnimation meleeMissAnimation psiAnimation psiMissAnimation vaporColor vaporColorSurface");
	add("Art",K::Integer,"hitAnimFrames hitMissAnimFrames meleeAnimFrames meleeMissAnimFrames psiAnimFrames psiMissAnimFrames vaporDensity vaporProbability vaporDensitySurface vaporProbabilitySurface");
	add("Art",K::Resource,"fireSound reloadSound primeSound unprimeSound hitSound hitMissSound meleeSound meleeHitSound meleeMissSound psiSound psiMissSound explosionHitSound");
	add("Base",K::Integer,"costBuy costSell transferTime monthlyBuyLimit monthlySalary monthlyMaintenance listOrder loadOrder recoveryPoints prisonType attraction vehicleFixedAmmoSlot");
	add("Base",K::Decimal,"size");
	add("Base",K::Toggle,"recover recoverCorpse ignoreInBaseDefense ignoreInCraftEquip liveAlien");
	add("Base",K::List,"requires requiresBuy requiresBuyBaseFunc");
	add("Base",K::Text,"requiresBuyCountry monthlyBuyLimitMessage sellActionMessage");
	add("Base",K::Map,"recoveryDividers recoveryTransformations");
	add("More",K::Integer,"painKiller heal stimulant woundRecovery healthRecovery stunRecovery energyRecovery manaRecovery moraleRecovery medikitType medikitTargetMatrix spawnUnitFaction zombieUnitFaction spawnUnitChance zombieUnitChance spawnItemChance");
	add("More",K::Decimal,"painKillerRecovery");
	add("More",K::Toggle,"medikitTargetSelf medikitTargetImmune convertToCivilian");
	add("More",K::Text,"medikitBackground painKillerActionName stimulantActionName healActionName medikitActionName psiAttackName primeActionName primeActionMessage unprimeActionName unprimeActionMessage spawnUnit spawnItem zombieUnit");
	add("More",K::Map,"zombieUnitByArmorMale zombieUnitByArmorFemale zombieUnitByType scriptValues scripts");
	// OXCE accepts a mapping or a stat-bonus script here.
	add("More",K::Value,"damageBonus meleeBonus accuracyMultiplier meleeMultiplier throwMultiplier closeQuartersMultiplier");
	for (string prefix : {"damageAlter.","meleeAlter."})
	{
		add("Damage",K::Integer,"FixRadius RandomType ResistType FireThreshold SmokeThreshold TileDamageMethod TileDamageLimit",prefix);
		add("Damage",K::Toggle,"FireBlastCalc IgnoreDirection IgnoreSelfDestruct IgnorePainImmunity IgnoreNormalMoraleLose IgnoreOverKill RandomHealth RandomMana RandomArmor RandomArmorPre RandomWound RandomItem RandomTile RandomStun RandomEnergy RandomTime RandomMorale",prefix);
		add("Damage",K::Decimal,"ArmorEffectiveness RadiusEffectiveness RadiusReduction ToHealth ToMana ToArmor ToArmorPre ToWound ToItem ToTile ToStun ToEnergy ToTime ToMorale",prefix);
	}
	return result;
}

string boolean(bool b) { return b ? "true" : "false"; }
Properties resolved(const RuleItem &r)
{
	// Use deterministic getters only. Picking a random sound or rolling a
	// damage bonus here would make inspecting an item change the result.
	Properties p{
		{"name",scalar(r.getName())},{"battleType",to_string(r.getBattleType())},
		{"weight",to_string(r.getWeight())},{"armor",to_string(r.getArmor())},
		{"invWidth",to_string(r.getInventoryWidth())},{"invHeight",to_string(r.getInventoryHeight())},
		{"twoHanded",boolean(r.isTwoHanded())},{"fixedWeapon",boolean(r.isFixed())},
		{"underwaterOnly",boolean(r.isWaterOnly())},{"landOnly",boolean(r.isLandOnly())},
		{"costBuy",to_string(r.getBuyCost())},{"costSell",to_string(r.getSellCost())},
		{"recover",boolean(r.isRecoverable())},{"transferTime",to_string(r.getTransferTime())},
		{"power",to_string(r.getPower())},{"clipSize",to_string(r.getClipSize())},
		{"tuUse",to_string(r.getCostUse().Time)},{"tuThrow",to_string(r.getCostThrow().Time)},
		{"tuPrime",to_string(r.getCostPrime().Time)},{"tuUnprime",to_string(r.getCostUnprime().Time)},
		{"accuracyUse",to_string(r.getAccuracyUse())},{"accuracyThrow",to_string(r.getAccuracyThrow())},
		{"accuracyMindControl",to_string(r.getAccuracyMind())},{"accuracyPanic",to_string(r.getAccuracyPanic())},
		{"snapRange",to_string(r.getSnapRange())},{"aimRange",to_string(r.getAimRange())},
		{"minRange",to_string(r.getMinRange())},{"autoRange",to_string(r.getAutoRange())},
		{"maxRange",to_string(r.getMaxRange())},{"dropoff",to_string(r.getDropoff())},
		{"shotgunPellets",to_string(r.getShotgunPellets())},{"shotgunSpread",to_string(r.getShotgunSpread())},
		{"shotgunChoke",to_string(r.getShotgunChoke())},{"shotgunBehavior",to_string(r.getShotgunBehaviorType())},
		{"fuseType",to_string(r.getFuseTimerType())}
	};
	auto action=[&](string name,const RuleItemAction *a,RuleItemUseCost cost, RuleItemUseFlat flat){
		p["accuracy"+name]=to_string(a->accuracy);
		p["tu"+name]=to_string(cost.Time);
		p["flat"+name+".time"]=boolean(flat.Time);
		string prefix="conf"+name+".";
		p[prefix+"shots"]=to_string(a->shots);
		p[prefix+"spendPerShot"]=to_string(a->spendPerShot);
		p[prefix+"ammoSlot"]=to_string(a->ammoSlot);
		p[prefix+"arcing"]=boolean(a->arcing);
		p[prefix+"followProjectiles"]=boolean(a->followProjectiles);
	};
	action("Snap",r.getConfigSnap(),r.getCostSnap(),r.getFlatSnap());
	action("Aimed",r.getConfigAimed(),r.getCostAimed(),r.getFlatAimed());
	action("Auto",r.getConfigAuto(),r.getCostAuto(),r.getFlatAuto());
	action("Melee",r.getConfigMelee(),r.getCostMelee(),r.getFlatMelee());
	for (int slot=0;slot<RuleItem::AmmoSlotMax;++slot)
	{
		string prefix=slot ? "ammo."+to_string(slot)+"." : "";
		string ammo="[";
		for (auto *item:*r.getCompatibleAmmoForSlot(slot))
			if (item) ammo+=(ammo.size()>1 ? ", "+scalar(item->getType()) : scalar(item->getType()));
		p[prefix+"compatibleAmmo"]=ammo+"]";
		p[prefix+"tuLoad"]=to_string(r.getTULoad(slot));
		p[prefix+"tuUnload"]=to_string(r.getTUUnload(slot));
	}
	return p;
}
}

void captureItem(const RuleItem *item,const Node &node)
{
	string file;
	try
	{
		auto name=node.getLocationInFile().name;
		if (name.len) file.assign(name.str,name.len);
	}
	catch (const std::exception &) {} // A rule made in memory has no file.
	collect(sources[item],node,"",file);
}

void forgetItem(const RuleItem *item) { sources.erase(item); }

std::vector<Property> itemFields(const RuleItem *rule)
{
	static const auto catalog=schema();
	auto fields=catalog;
	if (!rule) return fields;
	auto values=resolved(*rule);
	auto it=sources.find(rule);
	std::map<string,Source> extra;
	if (it!=sources.end()) extra=it->second;
	for (auto &f:fields)
	{
		auto src=extra.find(f.key);
		if (src!=extra.end())
		{
			f.value=std::move(src->second.value);
			f.source=std::move(src->second.location);
			extra.erase(src);
		}
		auto live=values.find(f.key);
		if (live!=values.end() && (f.value.empty() || f.key.find("compatibleAmmo")!=string::npos))
			f.value=live->second;
	}
	for (auto &[key,src]:extra)
		fields.push_back({key,"More",Kind::Value,std::move(src.value),std::move(src.location)});
	return fields;
}

const char *battleName(int type)
{
	static const char *names[]={"Other","Firearm","Ammo","Melee","Grenade","Proximity","Medikit","Scanner","Mind probe","Psi amp","Flare","Corpse"};
	return type>=0 && type<=BT_CORPSE ? names[type] : "All types";
}

namespace
{
int number(const string &s)
{
	int n;
	auto parsed=std::from_chars(s.data(),s.data()+s.size(),n);
	if (parsed.ec!=std::errc{} || parsed.ptr!=s.data()+s.size()) throw Error("Enter a whole number");
	return n;
}

void within(int value,int lo,int hi);

void resource(const Node &v)
{
	if (v.isMap())
	{
		if (v.childrenCount()!=2 || !v["mod"].hasVal() || v["mod"].val().empty() || !v["index"].hasVal())
			throw Error("Use {mod: ID, index: N}");
		within(number(string(v["index"].val())),-1,10000000);
	}
	else if (v.hasVal()) within(number(string(v.val())),-1,10000000);
	else throw Error("Enter a resource number or {mod: ID, index: N}");
}

void within(int value,int lo,int hi)
{
	if (value<lo || value>hi) throw Error("Allowed range "+to_string(lo)+" to "+to_string(hi));
}

struct Branch
{
	string leaf;
	std::map<string,Branch> children;
	void append(const string &key,const string &value)
	{
		if (!identifier(key) || key.front()=='.' || key.back()=='.' || key.find("..")!=string::npos)
			throw Error("Invalid item key");
		auto pos=key.find('.');
		auto &child=children[key.substr(0,pos)];
		if (pos==string::npos) child.leaf=value;
		else child.append(key.substr(pos+1),value);
		if (!child.leaf.empty() && !child.children.empty()) throw Error("Conflicting fields "+key);
	}
	void write(std::ostream &out,const string &indent) const
	{
		for (const auto &[name,child]:children)
		{
			out<<indent<<scalar(name)<<":";
			if (!child.leaf.empty()) out<<" "<<child.leaf;
			out<<"\n";
			if (!child.children.empty()) child.write(out,indent+"  ");
		}
	}
};
}

string checkedValue(const Property &field,const string &input)
{
	if (input.empty() || input.size()>65536 || input.find_first_of("\r\n\0",0,3)!=string::npos)
		throw Error("Use one YAML value, up to 64 KiB");
	YAML::YamlRootNodeReader doc(YAML::YamlString{"v: "+input},"Item value",false);
	if (!doc.isMap() || doc.childrenCount()!=1 || !doc["v"]) throw Error("Enter exactly one value");
	auto v=doc["v"];
	auto s=flow(v,true);
	const auto &key=field.key;
	switch (field.kind)
	{
	case Kind::Integer:
	{
		if (s=="null" && (key.find("Chance")!=string::npos || key.compare(0,4,"cost")==0)) break;
		int n=number(s);
		if (key=="battleType") within(n,0,BT_CORPSE);
		if (key=="damageType" || key=="meleeType" || key.find(".ResistType")!=string::npos) within(n,0,DAMAGE_TYPES-1);
		if (key=="fuseType") within(n,BFT_NONE,BFT_FIX_MAX);
		if (key=="clipSize" && n< -1) throw Error("Use -1, zero or a positive clip size");
		if (key=="invWidth" || key=="invHeight") within(n,0,255);
		if (key.find(".ammoSlot")!=string::npos) within(n,RuleItem::AmmoSlotSelfUse,RuleItem::AmmoSlotMax-1);
		if ((key.compare(0,2,"tu")==0 && key!="turretType" && key!="tuLoad" && key!="tuUnload") ||
			(key.find("cost")==0 && key.find('.')!=string::npos))
			within(n,-32768,32767);
		break;
	}
	case Kind::Toggle:
		if (s!="true" && s!="false" && s!="True" && s!="False" && s!="TRUE" && s!="FALSE" &&
			!(s=="null" && key.compare(0,4,"flat")==0))
			throw Error("Choose true or false");
		break;
	case Kind::Decimal:
		if (!v.hasVal() || !std::isfinite(v.readVal<float>())) throw Error("Enter a finite number");
		break;
	case Kind::List:
		if (!v.isSeq()) throw Error("Enter a list such as [STR_RIFLE_CLIP]");
		for (const auto &entry:v.children())
			if (!entry.hasVal() || entry.hasNullVal() || entry.val().empty()) throw Error("Each entry needs an ID");
		break;
	case Kind::Map:
		if (!v.isMap()) throw Error("Enter a mapping in braces");
		break;
	case Kind::Resource:
		if (v.isSeq() && (key.find("Sound")!=string::npos || key=="customItemPreviewIndex"))
			for (const auto &entry:v.children()) resource(entry);
		else resource(v);
		break;
	case Kind::Text:
		if (!v.hasVal()) throw Error("Enter a name or ID");
		break;
	case Kind::Value: break;
	}
	return s;
}

void checkItems(const ItemChanges &items,const Mod &mod,bool exporting)
{
	for (const auto &item:items)
	{
		const auto &id=item.first;
		const auto &changes=item.second;
		auto rule=mod.getItem(id);
		if (!rule && (!identifier(id) || !changes.count("battleType") || id=="STR_NONE"))
			throw Error("Unknown item "+id+" in this profile");
		auto fields=itemFields(rule);
		for (const auto &pair:changes)
		{
			const auto &key=pair.first;
			const auto &value=pair.second;
			auto found=std::find_if(fields.begin(),fields.end(),[&](const auto &f){return f.key==key;});
			if (found==fields.end()) throw Error("Unknown field "+id+"  "+key);
			checkedValue(*found,value);
			if (exporting && key.find("compatibleAmmo")!=string::npos)
			{
				YAML::YamlRootNodeReader doc(YAML::YamlString{"v: "+value},"Ammo",false);
				for (const auto &entry:doc["v"].children())
				{
					string ammo(entry.val());
					if (!mod.getItem(ammo) && !items.count(ammo)) throw Error(id+"  Missing ammo "+ammo);
				}
			}
		}

		if (!exporting) continue; // Allow an unfinished weapon in a saved workspace.
		// Mirror RuleItem::afterLoad for the common broken weapon case.
		auto integer=[&](const string &key,int fallback){
			return changes.count(key) ? number(changes.at(key)) : fallback;
		};
		int type=integer("battleType",rule ? int(rule->getBattleType()) : BT_NONE);
		if ((type!=BT_FIREARM && type!=BT_MELEE) || integer("clipSize",rule ? rule->getClipSize() : 0)!=0) continue;
		for (string name:{"Snap","Auto","Aimed","Melee"})
		{
			string path="conf"+name+".ammoSlot";
			int slot=name=="Melee" && type!=BT_MELEE ? -1 : 0;
			if (rule && (name!="Melee" || !changes.count("battleType")))
				for (const auto &f:fields) if (f.key==path) slot=number(f.value);
			slot=integer(path,slot);
			if (slot<0) continue;
			string key=slot ? "ammo."+to_string(slot)+".compatibleAmmo" : "compatibleAmmo";
			if (changes.count(key) ? changes.at(key)=="[]" : !rule || rule->getCompatibleAmmoForSlot(slot)->empty())
				throw Error(id+"  Set "+key+" or clipSize -1 for unlimited");
		}
	}
}

string itemRules(const ItemChanges &items)
{
	if (items.empty()) throw Error("No item edits to write");
	std::ostringstream out;
	out<<"items:\n";
	for (const auto &[id,changes]:items)
	{
		if (id.empty() || changes.empty()) throw Error("Missing item ID or properties");
		out<<"  - type: "<<scalar(id)<<"\n";
		Branch tree;
		for (const auto &[key,value]:changes)
		{
			if (key.size()>256 || key=="refNode" || key=="type" || key=="delete") throw Error("Invalid field");
			tree.append(key,checkedValue({key,"",Kind::Value,{},{}},value));
		}
		tree.write(out,"    ");
	}
	return out.str();
}

const string *ItemEditor::edit(const string &field) const
{
	auto it=changes.find(id);
	if (it==changes.end()) return nullptr;
	auto value=it->second.find(field);
	return value==it->second.end() ? nullptr : &value->second;
}

void ItemEditor::change(const string &field,const string &data)
{
	auto old=edit(field);
	if (old ? *old==data : data.empty()) return;
	history.push_back({id,field,old ? *old : ""});
	if (history.size()>128) history.erase(history.begin());
	auto &props=changes[id];
	if (data.empty()) props.erase(field);
	else props[field]=data;
	if (props.empty()) changes.erase(id);
}

void ItemEditor::undo()
{
	if (history.empty()) throw Error("No item edit to undo");
	auto step=history.back();
	history.pop_back();
	id=step.id;
	key=step.key;
	auto &props=changes[id];
	if (step.previous.empty()) props.erase(key);
	else props[key]=step.previous;
	if (props.empty()) changes.erase(id);
}
}
