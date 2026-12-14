// DR. ROBOTNIK'S RING RACERS
//-----------------------------------------------------------------------------
// Copyright (C) 2026 by Sally "TehRealSalt" Cochenour.
// Copyright (C) 2026 by Kart Krew.
// Copyright (C) 2020 by Sonic Team Junior.
// Copyright (C) 2000 by DooM Legacy Team.
// Copyright (C) 1996 by id Software, Inc.
//
// This program is free software distributed under the
// terms of the GNU General Public License, version 2.
// See the 'LICENSE' file for more details.
//-----------------------------------------------------------------------------
/// \file  ap_rules.cpp
/// \brief Archipelago: unlockable rules system, inspired by rule builder

#include "ap_rules.hpp"

#include <string>
#include <unordered_map>

#include "core/string.h"
#include "core/hash_map.hpp"
#include "core/json.hpp"
#include "core/vector.hpp"

#include "ap_main.h"

#include "k_grandprix.h" // grandprixinfo
#include "k_battle.h" // battleprisons
#include "k_specialstage.h" // specialstageinfo
#include "k_follower.h"
#include "k_podium.h"
#include "k_kart.h"
#include "k_objects.h"
#include "g_game.h" // G_FindMapByNameOrCode
#include "doomstat.h" // gamemap, KARTSPEED
#include "m_cond.h" // M_NotFreePlay
#include "r_skins.h"
#include "z_zone.h"

using namespace rrap;

static bool RRAP_Helper_HasItem(const char *item_name)
{
	rrap_item_t *item = RRAP_GetItemByName(item_name);
	return (item && item->received());
}

static bool RRAP_Helper_MapReachable(INT32 input_map_id)
{
	if (input_map_id < 0 || input_map_id >= nummapheaders)
	{
		return false;
	}

	// TODO: recreate regions & entrances as a concept in the client,
	// and load them from the JSON, so that we don't need to hardcode
	// these connections both here & in the apworld
	struct map_id_remapping_s {
		INT32 map_id;
		bool have_access_item;
	};
	static bool special_ids_calculated = false;
	static srb2::HashMap<INT32, map_id_remapping_s> map_id_remap;
	if (!special_ids_calculated)
	{
		map_id_remap.try_emplace(
			G_FindMapByNameOrCode("RR_TestTrack", 0) - 1,
			map_id_remapping_s{ G_FindMapByNameOrCode("RR_SunbeamParadiseControls", 0) - 1, true }
		);
		map_id_remap.try_emplace(
			G_FindMapByNameOrCode("RR_HiddenPalace", 0) - 1,
			map_id_remapping_s{ G_FindMapByNameOrCode("RR_MysticCave", 0) - 1, true }
		);
		map_id_remap.try_emplace(
			G_FindMapByNameOrCode("RR_Route1980", 0) - 1,
			map_id_remapping_s{ G_FindMapByNameOrCode("RR_VirtualHighway", 0) - 1, true }
		);
		map_id_remap.try_emplace(
			G_FindMapByNameOrCode("RR_AdventureExample", 0) - 1,
			map_id_remapping_s{ G_FindMapByNameOrCode("RR_EspressoLane", 0) - 1, false }
		);
		special_ids_calculated = true;
	}

	INT32 check_map_id = input_map_id;

	auto remap = map_id_remap.find(input_map_id);
	if (remap != map_id_remap.end())
	{
		check_map_id = remap->second.map_id;

		if (remap->second.have_access_item
			&& RRAP_SimplifyMapAccess()
			&& !M_MapLocked(input_map_id + 1))
		{
			// we still want to check the original map's locked status,
			// if we simplified map access and have an access item related to us
			return true;
		}
	}

	return !M_MapLocked(check_map_id + 1);
}

class Rule_True : public Rule
{
	bool achieved(player_t *player) const override { return true; }
	bool possible() const override { return true; }
};

class Rule_False : public Rule
{
	bool achieved(player_t *player) const override { return false; }
	bool possible() const override { return false; }
};

class Rule_AtLeast : public Rule
{
	srb2::Vector<std::unique_ptr<Rule>> children;
	int count;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		count = args.at("count").get<int>();

		srb2::JsonArray children_array = obj.at("children").get<srb2::JsonArray>();
		for (const auto& value : children_array)
		{
			// make all of our children
			srb2::JsonObject child = value.as_object();
			children.push_back(RuleFactory::get().make_rule(child));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (count <= 0)
		{
			return true;
		}

		int num_achieved = 0;
		for (const auto& child : children)
		{
			if (child->achieved(player))
			{
				num_achieved++;

				if (num_achieved >= count)
				{
					return true;
				}
			}
		}

		return false;
	}

	bool possible() const override
	{
		if (count <= 0)
		{
			return true;
		}

		int num_possible = 0;
		for (const auto& child : children)
		{
			if (child->possible())
			{
				num_possible++;

				if (num_possible >= count)
				{
					return true;
				}
			}
		}

		return false;
	}

	srb2::String describe() const override
	{
		srb2::Vector<srb2::String> all_text;
		for (const auto& child : children)
		{
			srb2::String text = child->describe();
			if (!text.empty())
			{
				all_text.push_back(text);
			}
		}

		if (all_text.empty())
		{
			return "";
		}

		const int count = all_text.size();
		if (count == 1)
		{
			return all_text[0];
		}

		srb2::String formatted = srb2::format("at least one of: {}", all_text[0]);
		for (int i = 1; i < count; i++)
		{
			if (i == count - 1)
			{
				formatted = srb2::format("{} or {}", formatted, all_text[i]);
			}
			else
			{
				formatted = srb2::format("{}, {}", formatted, all_text[i]);
			}
		}

		return formatted;
	}
};

class Rule_And : public Rule
{
	srb2::Vector<std::unique_ptr<Rule>> children;

	void load_json_args(const srb2::JsonObject obj) override
	{
		srb2::JsonArray children_array = obj.at("children").get<srb2::JsonArray>();
		for (const auto& value : children_array)
		{
			// make all of our children
			srb2::JsonObject child = value.as_object();
			children.push_back(RuleFactory::get().make_rule(child));
		}
	}

	bool achieved(player_t *player) const override
	{
		bool all_achieved = true;

		for (const auto& child : children)
		{
			if (!child->achieved(player))
			{
				all_achieved = false;
				break;
			}
		}

		return all_achieved;
	}

	bool possible() const override
	{
		bool all_possible = true;

		for (const auto& child : children)
		{
			if (!child->possible())
			{
				all_possible = false;
				break;
			}
		}

		return all_possible;
	}

	srb2::String describe() const override
	{
		srb2::Vector<srb2::String> all_text;
		srb2::String prefix_text = "";

		for (const auto& child : children)
		{
			if (all_text.empty() && prefix_text.empty())
			{
				prefix_text = child->describe_prefix();

				if (!prefix_text.empty())
				{
					continue;
				}
			}

			srb2::String text = child->describe();
			if (!text.empty())
			{
				all_text.push_back(text);
			}
		}

		if (all_text.empty())
		{
			return prefix_text;
		}

		srb2::String formatted = all_text[0];
		if (!prefix_text.empty())
		{
			formatted = srb2::format("{}: {}", prefix_text, formatted);
		}

		const int count = all_text.size();
		for (int i = 1; i < count; i++)
		{
			if (i == count - 1)
			{
				formatted = srb2::format("{} & {}", formatted, all_text[i]);
			}
			else
			{
				formatted = srb2::format("{}, {}", formatted, all_text[i]);
			}
		}

		return formatted;
	}
};

class Rule_Or : public Rule
{
	srb2::Vector<std::unique_ptr<Rule>> children;

	void load_json_args(const srb2::JsonObject obj) override
	{
		srb2::JsonArray children_array = obj.at("children").get<srb2::JsonArray>();
		for (const auto& value : children_array)
		{
			// make all of our children
			srb2::JsonObject child = value.as_object();
			children.push_back(RuleFactory::get().make_rule(child));
		}
	}

	bool achieved(player_t *player) const override
	{
		for (const auto& child : children)
		{
			if (child->achieved(player))
			{
				return true;
			}
		}

		return false;
	}

	bool possible() const override
	{
		for (const auto& child : children)
		{
			if (child->possible())
			{
				return true;
			}
		}

		return false;
	}

	srb2::String describe() const override
	{
		srb2::Vector<srb2::String> all_text;
		for (const auto& child : children)
		{
			srb2::String text = child->describe();
			if (!text.empty())
			{
				all_text.push_back(text);
			}
		}

		if (all_text.empty())
		{
			return "";
		}

		const int count = all_text.size();
		if (count == 1)
		{
			return all_text[0];
		}

		srb2::String formatted = all_text[0];
		for (int i = 1; i < count; i++)
		{
			formatted = srb2::format("{} - OR {}", formatted, all_text[i]);
		}

		return formatted;
	}
};

class Rule_Has : public Rule
{
	srb2::String item_name;
	UINT32 count = 1;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		item_name = args.at("item_name").get<srb2::String>();

		if (args.contains("count"))
		{
			count = args.at("count").get<UINT32>();
		}
	}

	bool achieved(player_t *player) const override
	{
		if (count <= 0)
		{
			return true;
		}

		rrap_item_t *item = RRAP_GetItemByName(item_name.c_str());
		if (!item)
		{
			return false;
		}

		return (item->received() >= count);
	}

	bool possible() const override
	{
		return false;
	}

	srb2::String describe() const override
	{
		if (count <= 0)
		{
			return "";
		}

		rrap_item_t *item = RRAP_GetItemByName(item_name.c_str());
		if (!item)
		{
			return "";
		}

		return srb2::format("unlock {}", item->label());
	}
};

class Rule_HasAll : public Rule
{
	srb2::Vector<srb2::String> item_names;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::JsonArray items_array = args.at("item_names").get<srb2::JsonArray>();
		for (auto &item_value : items_array)
		{
			srb2::String item_name = item_value.get<srb2::String>();
			item_names.emplace_back(item_name);
		}
	}

	bool achieved(player_t *player) const override
	{
		for (auto &item_name : item_names)
		{
			rrap_item_t *item = RRAP_GetItemByName(item_name.c_str());
			if (!item)
			{
				return false;
			}

			if (!item->received())
			{
				return false;
			}
		}

		return true;
	}

	bool possible() const override
	{
		return false;
	}

	srb2::String describe() const override
	{
		srb2::Vector<srb2::String> labels;
		for (auto &item_name : item_names)
		{
			rrap_item_t *item = RRAP_GetItemByName(item_name.c_str());
			if (item)
			{
				labels.push_back(item->label());
			}
		}

		if (labels.empty())
		{
			return "";
		}

		const int count = labels.size();
		srb2::String formatted = srb2::format("unlock {}", labels[0]);
		for (int i = 1; i < count; i++)
		{
			if (i == count - 1)
			{
				formatted = srb2::format("{} & {}", formatted, labels[i]);
			}
			else
			{
				formatted = srb2::format("{}, {}", formatted, labels[i]);
			}
		}

		return formatted;
	}
};

class Rule_HasAny : public Rule
{
	srb2::Vector<srb2::String> item_names;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::JsonArray items_array = args.at("item_names").get<srb2::JsonArray>();
		for (auto &item_value : items_array)
		{
			srb2::String item_name = item_value.get<srb2::String>();
			item_names.emplace_back(item_name);
		}
	}

	bool achieved(player_t *player) const override
	{
		for (auto &item_name : item_names)
		{
			rrap_item_t *item = RRAP_GetItemByName(item_name.c_str());
			if (item && item->received())
			{
				return true;
			}
		}

		return false;
	}

	bool possible() const override
	{
		return false;
	}

	srb2::String describe() const override
	{
		srb2::Vector<srb2::String> labels;
		for (auto &item_name : item_names)
		{
			rrap_item_t *item = RRAP_GetItemByName(item_name.c_str());
			if (item)
			{
				labels.push_back(item->label());
			}
		}

		if (labels.empty())
		{
			return "";
		}

		const int count = labels.size();
		srb2::String formatted = srb2::format("unlock {}", labels[0]);
		for (int i = 1; i < count; i++)
		{
			if (i == count - 1)
			{
				formatted = srb2::format("{} or {}", formatted, labels[i]);
			}
			else
			{
				formatted = srb2::format("{}, {}", formatted, labels[i]);
			}
		}

		return formatted;
	}
};

class Rule_PlayTime : public Rule
{
	tic_t ticks;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		if (args.contains("seconds"))
		{
			ticks = args.at("seconds").get<tic_t>() * TICRATE;
		}
		else
		{
			ticks = args.at("ticks").get<tic_t>();
		}
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return (gamedata->totalplaytime >= ticks);
	}

	bool possible() const override
	{
		// Always keep out of logic on the tracker
		return false;
	}

	srb2::String describe() const override
	{
		INT32 hrs = G_TicsToHours(ticks);
		INT32 mins = G_TicsToMinutes(ticks, false);
		INT32 secs = G_TicsToSeconds(ticks);
		return srb2::format("play the game for {}:{:02}:{:02}", hrs, mins, secs);
	}
};

class Rule_RoundsPlayed : public Rule
{
	UINT32 count;
	UINT8 gt;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		count = args.at("count").get<UINT32>();
		gt = GDGT_MAX;

		if (args.contains("gametype"))
		{
			srb2::String gt_name = args.at("gametype").get<srb2::String>();
			static srb2::HashMap<srb2::String, UINT8> name_to_gt = {
				{ "Race", GDGT_RACE },
				{ "Battle", GDGT_BATTLE },
				{ "Prisons", GDGT_PRISONS },
				{ "Special", GDGT_SPECIAL },
				{ "Custom", GDGT_CUSTOM },
			};

			if (name_to_gt.find(gt_name) != name_to_gt.end())
			{
				gt = name_to_gt[gt_name];
			}
			else
			{
				throw std::runtime_error(srb2::format("invalid gametype name '{}'", gt_name));
			}
		}
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		if (gt == GDGT_MAX)
		{
			UINT32 sum = 0;

			for (UINT8 i = 0; i < GDGT_MAX; i++)
			{
				sum += gamedata->roundsplayed[i];
			}

			return (sum >= count);
		}

		return (gamedata->roundsplayed[gt] >= count);
	}

	bool possible() const override
	{
		// only allow modes that are playable in singleplayer unmodified
		switch (gt)
		{
			case GDGT_RACE:
			case GDGT_PRISONS:
			case GDGT_SPECIAL:
			case GDGT_MAX:
				break;

			default:
				return false;
		}

		// This is always "possible", but we want to pace them out.
		UINT32 rounds_unlocked = 0;

		cupheader_t *cup = nullptr;
		for (cup = kartcupheaders; cup != nullptr; cup = cup->next)
		{
			if (M_CupLocked(cup))
			{
				continue;
			}

			if (gt == GDGT_RACE || gt == GDGT_MAX)
			{
				rounds_unlocked += cup->numlevels;
			}

			if (gt == GDGT_PRISONS || gt == GDGT_BATTLE || gt == GDGT_MAX)
			{
				rounds_unlocked += cup->numbonus;
			}

			if (gt == GDGT_SPECIAL || gt == GDGT_MAX)
			{
				INT32 special_map_id = cup->cachedlevels[CUPCACHE_SPECIAL];
				if (special_map_id < nummapheaders)
				{
					rounds_unlocked++;
				}
			}

			if (rounds_unlocked >= count)
			{
				return true;
			}
		}

		return false;
	}

	srb2::String describe() const override
	{
		srb2::String formatted = srb2::format("clear {}", count);

		if (gt != GDGT_MAX)
		{
			srb2::String gt_name = "";

			switch (gt)
			{
				case GDGT_RACE:
					gt_name = "Race";
					break;
				case GDGT_PRISONS:
					gt_name = "Prison";
					break;
				case GDGT_BATTLE:
					gt_name = "Battle";
					break;
				case GDGT_SPECIAL:
					gt_name = "Special";
					break;
				case GDGT_CUSTOM:
					gt_name = "custom gametype";
					break;
			}

			if (!gt_name.empty())
			{
				formatted = srb2::format("{} {}", formatted, gt_name);
			}
		}

		if (count == 1)
		{
			return srb2::format("{} round", formatted);
		}

		return srb2::format("{} rounds", formatted);
	}
};

class Rule_TotalRings : public Rule
{
	UINT32 count;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		count = args.at("count").get<UINT32>();
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return (gamedata->totalrings >= count);
	}

	bool possible() const override
	{
		// Always possible, but pace it out.
		// ~200 rings can be pretty easily gotten in one race
		constexpr UINT32 rings_per_race = 200;
		UINT32 rings_unlocked = 0;

		cupheader_t *cup = nullptr;
		for (cup = kartcupheaders; cup != nullptr; cup = cup->next)
		{
			if (M_CupLocked(cup))
			{
				continue;
			}

			rings_unlocked += rings_per_race * cup->numlevels;

			if (rings_unlocked >= count)
			{
				return true;
			}
		}

		return false;
	}

	srb2::String describe() const override
	{
		srb2::String rings_str;

		if (count >= 1000000)
		{
			rings_str = srb2::format("{},{:03},{:03}", (count / 1000000), (count / 1000) % 1000, (count % 1000));
		}
		else if (count >= 1000)
		{
			rings_str = srb2::format("{},{:03}", (count / 1000), (count % 1000));
		}
		else
		{
			rings_str = srb2::format("{}", count);
		}

		return srb2::format("collect {} rings", rings_str);
	}
};

class Rule_TotalTumbleTime : public Rule
{
	tic_t ticks;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		if (args.contains("seconds"))
		{
			ticks = args.at("seconds").get<tic_t>() * TICRATE;
		}
		else
		{
			ticks = args.at("ticks").get<tic_t>();
		}
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return (gamedata->totaltumbletime >= ticks);
	}

	bool possible() const override
	{
		// Always possible, but pace it out.
		// 1 second per cup is pulled out of my ass
		constexpr tic_t ticks_per_cup = TICRATE;
		tic_t ticks_unlocked = 0;

		cupheader_t *cup = nullptr;
		for (cup = kartcupheaders; cup != nullptr; cup = cup->next)
		{
			if (M_CupLocked(cup))
			{
				continue;
			}

			ticks_unlocked += ticks_per_cup;

			if (ticks_unlocked >= ticks)
			{
				return true;
			}
		}

		return false;
	}

	srb2::String describe() const override
	{
		INT32 mins = G_TicsToMinutes(ticks, true);
		INT32 secs = G_TicsToSeconds(ticks);
		INT32 css = G_TicsToCentiseconds(ticks);
		return srb2::format("tumble through the air for {}:{:02}.{:02}", mins, secs, css);
	}
};

class Rule_OverallTime : public Rule
{
	UINT32 ticks;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		ticks = args.at("ticks").get<UINT32>();
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return M_GotLowEnoughTime(ticks);
	}

	bool possible() const override
	{
		if (!(RRAP_Helper_HasItem("Time Attack Mode") && RRAP_Helper_HasItem("Prison Break Mode")))
		{
			return false;
		}

		for (INT32 i = 0; i < nummapheaders; ++i)
		{
			if (!mapheaderinfo[i] || (mapheaderinfo[i]->menuflags & LF2_NOTIMEATTACK))
			{
				continue;
			}

			// Check for unlock, NOT reachable!
			if (M_MapLocked(i + 1))
			{
				return false;
			}
		}

		return true;
	}

	srb2::String describe() const override
	{
		INT32 hrs = G_TicsToHours(ticks);
		INT32 mins = G_TicsToMinutes(ticks, false);
		INT32 secs = G_TicsToSeconds(ticks);
		return srb2::format("get overall time of {}:{:02}:{:02}", hrs, mins, secs);
	}
};

class Rule_MapRuleBase : public Rule
{
	virtual UINT8 get_mv_type() const = 0;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::String map_name = args.at("map_name").get<srb2::String>();
		map_id = G_FindMapByNameOrCode(map_name.c_str(), 0) - 1;

		if (map_id <= 0)
		{
			throw std::runtime_error(srb2::format("invalid map id '{}'", map_name));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		UINT8 mv_type = get_mv_type();

		return (
			map_id < nummapheaders
			&& mapheaderinfo[map_id]
			&& (mapheaderinfo[map_id]->records.mapvisited & mv_type) == mv_type
		);
	}

public:
	INT32 map_id;

	bool possible() const override
	{
		return RRAP_Helper_MapReachable(map_id);
	}
};

static srb2::String RRAP_Helper_BuildConditionTitle(UINT16 map)
{
	char *ref = nullptr; // free it if it needed zone memory
	auto _ = srb2::finally([ref]() { Z_Free(ref); });

	std::string title = "";

	if (mapheaderinfo[map]->menuttl[0])
	{
		if (mapheaderinfo[map]->typeoflevel & TOL_TUTORIAL)
		{
			return srb2::format("the {} Tutorial", mapheaderinfo[map]->menuttl);
		}

		title = mapheaderinfo[map]->menuttl;
	}
	else
	{
		ref = G_BuildMapTitle(map + 1);
		title = ref;
	}

	std::transform(
		title.begin(), title.end(), title.begin(),
		[](unsigned char c) { return std::toupper(c); }
	);

	return title;
}

class Rule_MapVisited : public Rule_MapRuleBase
{
	UINT8 get_mv_type() const override
	{
		return MV_VISITED;
	}

	srb2::String describe() const override
	{
		srb2::String title = RRAP_Helper_BuildConditionTitle(map_id);
		return srb2::format("visit {}", title);
	}
};

class Rule_MapBeaten : public Rule_MapRuleBase
{
	UINT8 get_mv_type() const override
	{
		return MV_BEATEN;
	}

	srb2::String describe() const override
	{
		srb2::String title = RRAP_Helper_BuildConditionTitle(map_id);
		return srb2::format("finish a round on {}", title);
	}
};

class Rule_MapEncore : public Rule_MapRuleBase
{
	UINT8 get_mv_type() const override
	{
		return MV_ENCORE;
	}

	bool possible() const override
	{
		if (RRAP_Helper_HasItem("Encore Mode"))
		{
			return Rule_MapRuleBase::possible();
		}

		return false;
	}

	srb2::String describe() const override
	{
		srb2::String title = RRAP_Helper_BuildConditionTitle(map_id);
		return srb2::format("ENCORE MODE: finish a round on {}", title);
	}
};

class Rule_MapSPBAttack : public Rule_MapRuleBase
{
	UINT8 get_mv_type() const override
	{
		return MV_SPBATTACK;
	}

	bool possible() const override
	{
		if (RRAP_Helper_HasItem("Time Attack Mode") && RRAP_Helper_HasItem("SPB Attack Mode"))
		{
			return Rule_MapRuleBase::possible();
		}

		return false;
	}

	srb2::String describe() const override
	{
		srb2::String title = RRAP_Helper_BuildConditionTitle(map_id);
		return srb2::format("SPB ATTACK: conquer {}", title);
	}
};

class Rule_MapMysticMelody : public Rule_MapRuleBase
{
	UINT8 get_mv_type() const override
	{
		return MV_MYSTICMELODY;
	}

	bool possible() const override
	{
		if (RRAP_Helper_HasItem("Follower: Mystic Melody"))
		{
			return Rule_MapRuleBase::possible();
		}

		return false;
	}

	srb2::String describe() const override
	{
		srb2::String title = RRAP_Helper_BuildConditionTitle(map_id);
		return srb2::format("play a melody for the ancient shrine in {}", title);
	}
};

class Rule_MapTime : public Rule
{
	INT32 map_id;
	UINT32 ticks;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::String map_name = args.at("map_name").get<srb2::String>();
		map_id = G_FindMapByNameOrCode(map_name.c_str(), 0) - 1;

		if (map_id <= 0)
		{
			throw std::runtime_error(srb2::format("invalid map id '{}'", map_name));
		}

		ticks = args.at("ticks").get<UINT32>();
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return (G_GetBestTime(map_id) <= ticks);
	}

	bool possible() const override
	{
		// check unlocked, NOT reachable!
		if (!M_MapLocked(map_id))
		{
			return false;
		}

		if ((mapheaderinfo[map_id]->typeoflevel & TOL_RACE) == TOL_RACE)
		{
			return RRAP_Helper_HasItem("Time Attack Mode");
		}
		else if ((mapheaderinfo[map_id]->typeoflevel & TOL_BATTLE) == TOL_BATTLE)
		{
			return RRAP_Helper_HasItem("Prison Break Mode");
		}

		return false;
	}

	srb2::String describe() const override
	{
		srb2::String title = RRAP_Helper_BuildConditionTitle(map_id);

		INT32 mins = G_TicsToMinutes(ticks, true);
		INT32 secs = G_TicsToSeconds(ticks);
		INT32 css = G_TicsToCentiseconds(ticks);

		return srb2::format("beat {} in {}:{:02}.{:02}", title, mins, secs, css);
	}
};

class Rule_CharacterWins : public Rule
{
	INT32 skin_id = -1;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::String skin_name = args.at("skin_name").get<srb2::String>();
		skin_id = R_SkinAvailableEx(skin_name.c_str(), false);
		if (skin_id < 0)
		{
			throw std::runtime_error(srb2::format("invalid skin '{}'", skin_name));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		UINT8 count = RRAP_GetCharacterWinsCount();
		if (count == 0)
		{
			return false;
		}

		return (skins[skin_id]->records.wins >= count);
	}

	bool possible() const override
	{
		UINT8 count = RRAP_GetCharacterWinsCount();
		if (count == 0)
		{
			return false;
		}

		rrap_item_t *item = RRAP_GetItem(skins[skin_id]->ap_item_id);
		return (item && item->received());
	}

	srb2::String describe() const override
	{
		UINT8 count = RRAP_GetCharacterWinsCount();
		if (count == 0)
		{
			// don't show this condition if it's not enabled
			return "";
		}

		srb2::String real_name = skins[skin_id]->realname;
		srb2::String round_s = ((count == 1) ? "" : "s");

		return srb2::format("win {} round{} as {}", count, round_s, real_name);
	}
};

// copied and edited from G_MapNumber
static cupheader_t *RRAP_Helper_GetCupName(srb2::String cup_name)
{
	const char *c_str = cup_name.c_str();
	UINT32 hash = quickncasehash(c_str, MAXCUPNAME);

	cupheader_t *cup = nullptr;
	for (cup = kartcupheaders; cup != nullptr; cup = cup->next)
	{
		if (hash != cup->namehash)
		{
			continue;
		}

		if (strcasecmp(cup->name, c_str) != 0)
		{
			continue;
		}

		return cup;
	}

	return nullptr;
};

class Rule_AllCupRecords : public Rule
{
	INT32 last_cup_id = -1;
	UINT8 placement = 0;
	UINT8 difficulty = KARTSPEED_EASY;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		last_cup_id = -1;
		placement = 0;
		difficulty = KARTSPEED_EASY;

		if (args.contains("last_cup_name"))
		{
			srb2::String cup_name = args.at("last_cup_name").get<srb2::String>();
			if (cup_name != "All")
			{
				cupheader_t *cup = RRAP_Helper_GetCupName(cup_name);
				if (!cup)
				{
					throw std::runtime_error(srb2::format("invalid cup '{}'", cup_name));
				}

				last_cup_id = cup->id;
			}
		}

		if (args.contains("trophy"))
		{
			srb2::String trophy_name = args.at("trophy").get<srb2::String>(); // todo: lowercase
			static srb2::HashMap<srb2::String, UINT8> name_to_placement = {
				{ "Any", 0 },
				{ "Gold", 1 },
				{ "Silver", 2 },
				{ "Bronze", 3 }
			};

			if (name_to_placement.find(trophy_name) != name_to_placement.end())
			{
				placement = name_to_placement[trophy_name];
			}
			else
			{
				throw std::runtime_error(srb2::format("invalid trophy name '{}'", trophy_name));
			}
		}

		if (args.contains("difficulty"))
		{
			srb2::String difficulty_name = args.at("difficulty").get<srb2::String>(); // todo: lowercase
			static srb2::HashMap<srb2::String, UINT8> name_to_difficulty = {
				{ "Normal", KARTSPEED_NORMAL },
				{ "Hard", KARTSPEED_HARD },
				{ "Master", KARTGP_MASTER }
			};

			if (name_to_difficulty.find(difficulty_name) != name_to_difficulty.end())
			{
				difficulty = name_to_difficulty[difficulty_name];
			}
			else
			{
				throw std::runtime_error(srb2::format("invalid difficulty name '{}'", difficulty_name));
			}
		}
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		if (gamestate == GS_LEVEL)
		{
			// this one could be laggy with many cups available
			return false;
		}

		INT32 required_id = last_cup_id;
		if (required_id == -1) // stop at all basegame cup
		{
			required_id = basenumkartcupheaders;
		}

		cupheader_t *cup;
		for (cup = kartcupheaders; cup; cup = cup->next)
		{
			// Ok, achieved up to the desired cup.
			if (cup->id == required_id)
			{
				return true;
			}

			cupwindata_t *windata = &cup->windata[difficulty];

			// Did you actually get it?
			if (windata->best_placement == 0)
			{
				return false;
			}

			// Sufficient placement?
			if (placement && windata->best_placement > placement)
			{
				return false;
			}
		}

		// If we ended up here, check we were looking for all cups achieved.
		return (required_id == basenumkartcupheaders);
	}

	bool possible() const override
	{
		if (gamestate == GS_LEVEL)
		{
			// this one could be laggy with many cups available
			return false;
		}

		switch (difficulty)
		{
			case KARTGP_MASTER:
				if (!RRAP_Helper_HasItem("GP Master Mode"))
				{
					return false;
				}
				/* FALLTHRU */
			case KARTSPEED_HARD:
				if (!RRAP_Helper_HasItem("Gear 3 + GP Vicious Mode"))
				{
					return false;
				}
				/* FALLTHRU */
			default:
				break;
		}

		INT32 required_id = last_cup_id;
		if (required_id == -1) // stop at all basegame cup
		{
			required_id = basenumkartcupheaders;
		}

		cupheader_t *cup;
		for (cup = kartcupheaders; cup; cup = cup->next)
		{
			// Ok, achieved up to the desired cup.
			if (cup->id == required_id)
			{
				return true;
			}

			// Can't set a placement on a required cup.
			if (M_CupLocked(cup))
			{
				return false;
			}
		}

		// If we ended up here, check we were looking for all cups achieved.
		return (required_id == basenumkartcupheaders);
	}

	srb2::String describe() const override
	{
		srb2::String goal_text = "complete";
		switch (placement)
		{
			case 1:
				goal_text = "get Gold over";
				break;
			case 2:
				goal_text = "get Silver or better over";
				break;
			case 3:
				goal_text = "get Bronze or better over";
				break;
		}

		srb2::String formatted;
		if (last_cup_id == -1)
		{
			formatted = srb2::format("GRAND PRIX: {} every Cup", goal_text);
		}
		else
		{
			srb2::String cup_s = ((last_cup_id == 1) ? "" : "s");
			formatted = srb2::format("GRAND PRIX: {} the first {} Cup{}", goal_text, last_cup_id, cup_s);
		}

		srb2::String difficulty_text = "";
		switch (difficulty)
		{
			case KARTGP_MASTER:
				difficulty_text = "Master";
				break;

			case KARTSPEED_HARD:
				difficulty_text = "Vicious";
				break;

			case KARTSPEED_NORMAL:
				difficulty_text = "Intense";
				break;
		}

		if (!difficulty_text.empty())
		{
			formatted = srb2::format("{} on {}", formatted, difficulty_text);
		}

		return formatted;
	}
};

static UINT16 RRAP_Helper_PossibleEmeraldBits()
{
	// NOTE: this function should be discarded once emeralds are items
	cupheader_t *cup;
	UINT16 ret = 0, seen = 0;

	for (cup = kartcupheaders; cup; cup = cup->next)
	{
		// Don't use custom material
		if (cup->id >= basenumkartcupheaders)
		{
			break;
		}

		// Does it not *have* an emerald?
		if (cup->emeraldnum == 0 || cup->emeraldnum > 14)
		{
			continue;
		}

		UINT16 emerald = 1 << (cup->emeraldnum - 1);

		// Only count the first reference.
		if (seen & emerald)
		{
			continue;
		}

		// We've seen it, prevent future repetitions.
		seen |= emerald;

		// *Can* you actually get it?
		if (M_CupLocked(cup))
		{
			continue;
		}

		// Wa hoo !
		ret |= emerald;
	}

	return ret;
}

class Rule_EmeraldRuleBase : public Rule
{
	UINT8 difficulty = KARTSPEED_NORMAL;

	void load_json_args(const srb2::JsonObject obj) override
	{
		difficulty = KARTSPEED_NORMAL;

		if (obj.find("args") == obj.end())
		{
			return;
		}

		const auto& args = obj.at("args");

		if (args.contains("difficulty"))
		{
			srb2::String difficulty_name = args.at("difficulty").get<srb2::String>(); // todo: lowercase
			static srb2::HashMap<srb2::String, UINT8> name_to_difficulty = {
				{ "Normal", KARTSPEED_NORMAL },
				{ "Hard", KARTSPEED_HARD },
				{ "Master", KARTGP_MASTER }
			};

			if (name_to_difficulty.find(difficulty_name) != name_to_difficulty.end())
			{
				difficulty = name_to_difficulty[difficulty_name];
			}
			else
			{
				throw std::runtime_error(srb2::format("invalid difficulty name '{}'", difficulty_name));
			}
		}
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		if (gamestate == GS_LEVEL)
		{
			// this one could be laggy with many cups available
			return false;
		}

		UINT16 bits = M_CheckCupEmeralds(difficulty);
		return have_correct_bits(bits);
	}

	bool possible() const override
	{
		if (gamestate == GS_LEVEL)
		{
			// this one could be laggy with many cups available
			return false;
		}

		switch (difficulty)
		{
			case KARTGP_MASTER:
				if (!RRAP_Helper_HasItem("GP Master Mode"))
				{
					return false;
				}
				/* FALLTHRU */
			case KARTSPEED_HARD:
				if (!RRAP_Helper_HasItem("Gear 3 + GP Vicious Mode"))
				{
					return false;
				}
				/* FALLTHRU */
			default:
				break;
		}

		UINT16 bits = RRAP_Helper_PossibleEmeraldBits();
		return have_correct_bits(bits);
	}

	srb2::String describe() const override
	{
		srb2::String formatted = srb2::format("GRAND PRIX: collect all {} Emeralds", emerald_describe());

		srb2::String difficulty_text = "";
		switch (difficulty)
		{
			case KARTGP_MASTER:
				difficulty_text = "Master";
				break;

			case KARTSPEED_HARD:
				difficulty_text = "Vicious";
				break;

			case KARTSPEED_NORMAL:
				difficulty_text = "Intense";
				break;
		}

		if (!difficulty_text.empty())
		{
			formatted = srb2::format("{} on {}", formatted, difficulty_text);
		}

		return formatted;
	}

	virtual bool have_correct_bits(UINT16 bits) const = 0;
	virtual srb2::String emerald_describe() const = 0;
};

class Rule_AllChaos : public Rule_EmeraldRuleBase
{
	bool have_correct_bits(UINT16 bits) const override
	{
		return ALLCHAOSEMERALDS(bits);
	}

	srb2::String emerald_describe() const override
	{
		return "7 Chaos";
	}
};

class Rule_AllSuper : public Rule_EmeraldRuleBase
{
	bool have_correct_bits(UINT16 bits) const override
	{
		return ALLSUPEREMERALDS(bits);
	}

	srb2::String emerald_describe() const override
	{
		return "7 Super";
	}
};

class Rule_AllEmeralds : public Rule_EmeraldRuleBase
{
	bool have_correct_bits(UINT16 bits) const override
	{
		return ALLEMERALDS(bits);
	}

	srb2::String emerald_describe() const override
	{
		return "14";
	}
};

class Rule_TotalMedals : public Rule
{
	INT32 count;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		count = args.at("count").get<INT32>();
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return M_GotEnoughMedals(count);
	}

	bool possible() const override
	{
		INT32 possible_medals = 0;
		INT32 i;

		for (i = 0; i < numemblems; ++i)
		{
			// Not init in SOC
			if (emblemlocations[i].type == ET_NONE)
			{
				continue;
			}

			// Not explicitly a medal
			if ((emblemlocations[i].type == ET_GLOBAL)
				&& (emblemlocations[i].flags & GE_NOTMEDAL))
			{
				continue;
			}

			// Determine if it is reachable
			boolean reachable = false;
			INT32 map_id = M_EmblemMapNum(&emblemlocations[i]);
			if (map_id >= nummapheaders || !mapheaderinfo[map_id])
			{
				reachable = RRAP_Helper_MapReachable(map_id);
			}

			if (!reachable)
			{
				continue;
			}

			// Add to counter. Hit our threshold?
			if (++possible_medals >= count)
			{
				// We did!
				return true;
			}
		}

		return false;
	}

	srb2::String describe() const override
	{
		return srb2::format("get {} Medals", count);
	}
};

class Rule_Emblem : public Rule
{
	// TODO: This rule freaking sucks to work with.
	// Go and overhaul all locations that use this.
	// Probably as a pass to add Medalsanity.

	INT32 emblem_id;
	INT32 map_id;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		emblem_id = args.at("emblem_id").get<INT32>() - 1;

		map_id = -1;
		if (emblem_id >= 0 && emblem_id < numemblems && emblemlocations[emblem_id].type != ET_NONE)
		{
			map_id = M_EmblemMapNum(&emblemlocations[emblem_id]);
		}

		if (map_id < 0 || map_id >= nummapheaders || !mapheaderinfo[map_id])
		{
			throw std::runtime_error(srb2::format("invalid emblem id {} (map id {})", emblem_id, map_id));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return gamedata->collected[emblem_id];
	}

	bool possible() const override
	{
		if (!RRAP_Helper_MapReachable(map_id))
		{
			return false;
		}

		switch (emblemlocations[emblem_id].type)
		{
			case ET_MAP:
			{

				if (emblemlocations[emblem_id].flags & ME_ENCORE)
				{
					if (!RRAP_Helper_HasItem("Encore Mode"))
					{
						return false;
					}
				}

				if (emblemlocations[emblem_id].flags & ME_SPBATTACK)
				{
					if (!(RRAP_Helper_HasItem("Time Attack Mode") && RRAP_Helper_HasItem("SPB Attack Mode")))
					{
						return false;
					}
				}

				break;
			}

			case ET_TIME:
			{
				// TODO: test if prison break is needed instead
				if (!RRAP_Helper_HasItem("Time Attack Mode"))
				{
					return false;
				}

				break;
			}
		}

		return true;
	}

	srb2::String describe() const override
	{
		srb2::String map_title = RRAP_Helper_BuildConditionTitle(map_id);
		UINT16 medal_color = emblemlocations[emblem_id].color;

		switch (emblemlocations[emblem_id].type)
		{
			case ET_MAP:
			{
				if (emblemlocations[emblem_id].flags & ME_SPBATTACK)
				{
					return srb2::format("SPB ATTACK: conquer {}", map_title);
				}
				else if (emblemlocations[emblem_id].flags & ME_ENCORE)
				{
					return srb2::format("ENCORE MODE: finish a round on {}", map_title);
				}

				return srb2::format("finish a round on {}", map_title);
			}

			case ET_TIME:
			{
				srb2::String medal_title = skincolors[medal_color].name;
				return srb2::format("TIME ATTACK: get the {} time on {}", medal_title, map_title);
			}

			case ET_GLOBAL:
			{
				srb2::String formatted;

				if (emblemlocations[emblem_id].flags & GE_NOTMEDAL)
				{
					formatted = srb2::format("{}: find a secret", map_title);
				}
				else
				{
					srb2::String medal_title = skincolors[medal_color].name;
					formatted = srb2::format("{}: find the {} Medal", map_title, medal_title);
				}

				if (emblemlocations[emblem_id].flags & GE_TIMED)
				{
					INT32 ticks = emblemlocations[emblem_id].var;

					INT32 mins = G_TicsToMinutes(ticks, true);
					INT32 secs = G_TicsToSeconds(ticks);
					INT32 css = G_TicsToCentiseconds(ticks);

					formatted = srb2::format("{} before {}:{:02}.{:02}", formatted, mins, secs, css);
				}

				return formatted;
			}

			default:
			{
				break;
			}
		}

		return srb2::format("{}: find a secret", map_title);
	}
};

class Rule_UnlockPercent : public Rule
{
	static constexpr INT32 TEST_TAG = -1;

	INT32 percent;
	INT32 secret_type;
	srb2::String tag;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		percent = args.at("percent").get<INT32>();
		tag = args.at("group").get<srb2::String>();

		static srb2::HashMap<srb2::String, UINT8> name_to_type = {
			//{ "Extra Medals", SECRET_EXTRAMEDAL },
			{ "Cups", SECRET_CUP },
			{ "Maps", SECRET_MAP },
			{ "Alt. Music", SECRET_ALTMUSIC },
			{ "Drivers", SECRET_SKIN },
			{ "Followers", SECRET_FOLLOWER },
			{ "Spray Cans", SECRET_COLOR },
			{ "Guest Drivers", TEST_TAG },
		};

		if (name_to_type.find(tag) != name_to_type.end())
		{
			secret_type = name_to_type[tag];
		}
		else
		{
			throw std::runtime_error(srb2::format("unexpected group name '{}'", tag));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		// Don't let netgame sessions intefere
		// or have this give a performance hit
		// (This is formulated this way to
		// perfectly eclipse M_CheckNetUnlockByID)
		if (netgame || demo.playback || Playing())
		{
			return false;
		}

		INT64 total = 0;
		INT64 unlocked = 0;

		if (secret_type == TEST_TAG)
		{
			// RRAP-specific, check all guest drivers
			RRAP_CountItemsByTag(tag.c_str(), &total, &unlocked);
		}
		else if (secret_type == SECRET_MAP)
		{
			// Special case for maps
			for (INT32 i = 0; i < basenummapheaders; i++)
			{
				if (!mapheaderinfo[i] || (mapheaderinfo[i]->menuflags & LF2_HIDEINMENU))
				{
					continue;
				}

				total++;

				if (!RRAP_SimplifyMapAccess())
				{
					// Check for completion
					if ((mapheaderinfo[i]->menuflags & LF2_FINISHNEEDED)
						&& !(mapheaderinfo[i]->records.mapvisited & MV_BEATEN))
					{
						continue;
					}
				}

				// Check for unlock, NOT reachable!
				if (M_MapLocked(i + 1))
				{
					continue;
				}

				unlocked++;
			}
		}
		else
		{
			RRAP_CountItemsByType(secret_type, &total, &unlocked);
		}

		if (!total)
		{
			return false;
		}

		// No need to do a pesky divide
		return ((100 * unlocked) >= (total * percent));
	}

	bool possible() const override
	{
		return false;
	}

	srb2::String describe() const override
	{
		return srb2::format("CHALLENGES: get {}\% of {}", percent, tag);
	}
};

class Rule_Addon : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return ((gamedata->everloadedaddon == true) && M_SecretUnlocked(SECRET_ADDONS, true));
	}

	bool possible() const override
	{
		// always possible, but never in-logic
		return false;
	}

	srb2::String describe() const override
	{
		return "load a custom addon";
	}
};

class Rule_Credits : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return (gamedata->everfinishedcredits == true);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "watch the developer credits all the way from start to finish";
	}
};

class Rule_Replay : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return (gamedata->eversavedreplay == true);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "save a replay after finishing a round";
	}
};

class Rule_Crash : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		if (gamedata->evercrashed)
		{
			if (gamedata->musicstate < GDMUSIC_LOSERCLUB)
			{
				gamedata->musicstate = GDMUSIC_LOSERCLUB;
			}

			return true;
		}

		return false;
	}

	bool possible() const override
	{
		// always possible, but never in-logic
		return false;
	}

	srb2::String describe() const override
	{
		return "re-launch the game after a crash";
	}
};

class Rule_TutorialSkip : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return (gamedata->finishedtutorialchallenge == true);
	}

	bool possible() const override
	{
		// TODO: Once map shuffle is a thing, make sure the right tutorials are accessible.
		return true;
	}

	srb2::String describe() const override
	{
		return "successfully skip the Tutorial";
	}
};

class Rule_TutorialDone : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return (gamedata->tutorialdone == true);
	}

	bool possible() const override
	{
		// Always possible; we pretend to do Tails' Way on save file creation.
		return true;
	}

	srb2::String describe() const override
	{
		return "complete the Tutorial";
	}
};

class Rule_PlaygroundRoute : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return (gamedata->playgroundroute == true);
	}

	bool possible() const override
	{
		// Never possible; there isn't a way to "do" Eggman's Way right now.
		// Keeping it around in case this changes later.
		return false;
	}

	srb2::String describe() const override
	{
		return ""; //"pick the Playground";
	}
};

class Rule_IsGrandPrix : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (grandprixinfo.gp == true);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "in GRAND PRIX";
	}

	srb2::String describe_prefix() const override
	{
		return "GRAND PRIX";
	}
};

class Rule_IsBonusRound : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return ((grandprixinfo.gp == true) && (grandprixinfo.eventmode == GPEVENT_BONUS));
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		//return "in a BONUS ROUND";
		return "in GRAND PRIX";
	}

	srb2::String describe_prefix() const override
	{
		//return "BONUS ROUND";
		return "GRAND PRIX";
	}
};

class Rule_IsTimeAttack : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (modeattacking != ATTACKING_NONE && !(skins[player->skin]->flags & SF_HIVOLT));
	}

	bool possible() const override
	{
		return RRAP_Helper_HasItem("Time Attack Mode");
	}

	srb2::String describe() const override
	{
		return "in TIME ATTACK";
	}

	srb2::String describe_prefix() const override
	{
		return "TIME ATTACK";
	}
};

class Rule_IsPrisonBreak : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return ((gametyperules & GTR_PRISONS) && battleprisons);
	}

	bool possible() const override
	{
		// can be reached via Grand Prix, even w/o Prison Break Mode
		return true;
	}

	srb2::String describe() const override
	{
		return "in PRISON BREAK";
	}

	srb2::String describe_prefix() const override
	{
		return "PRISON BREAK";
	}
};

class Rule_IsSealedStar : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (specialstageinfo.valid == true);
	}

	bool possible() const override
	{
		// can be reached via Grand Prix, even w/o Special Mode
		return true;
	}

	srb2::String describe() const override
	{
		return "in a SEALED STAR";
	}

	srb2::String describe_prefix() const override
	{
		return "SEALED STARS";
	}
};

class Rule_IsMap : public Rule
{
	INT32 map_id;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::String map_name = args.at("map_name").get<srb2::String>();
		map_id = G_FindMapByNameOrCode(map_name.c_str(), 0) - 1;

		if (map_id <= 0)
		{
			throw std::runtime_error(srb2::format("invalid map name '{}'", map_name));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (gamemap == map_id + 1);
	}

	bool possible() const override
	{
		return RRAP_Helper_MapReachable(map_id);
	}

	srb2::String describe() const override
	{
		srb2::String title = RRAP_Helper_BuildConditionTitle(map_id);
		return srb2::format("play on {}", title);
	}

	srb2::String describe_prefix() const override
	{
		return RRAP_Helper_BuildConditionTitle(map_id);
	}
};

class Rule_IsCharacter : public Rule
{
	INT32 skin_id = -1;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::String skin_name = args.at("skin_name").get<srb2::String>();
		skin_id = R_SkinAvailableEx(skin_name.c_str(), false);
		if (skin_id < 0)
		{
			throw std::runtime_error(srb2::format("invalid skin '{}'", skin_name));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			player->roundconditions.switched_skin == false
			&& player->skin == skin_id
		);
	}

	bool possible() const override
	{
		rrap_item_t *item = RRAP_GetItem(skins[skin_id]->ap_item_id);
		return (item && item->received());
	}

	srb2::String describe() const override
	{
		srb2::String real_name = skins[skin_id]->realname;
		return srb2::format("play as {}", real_name);
	}
};

class Rule_IsEngineClass : public Rule
{
	engineclass_t engine_class;
	srb2::String engine_class_name;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		engine_class_name = args.at("engine_class").get<srb2::String>();

		static srb2::HashMap<srb2::String, engineclass_t> name_to_class = {
			{ "A", ENGINECLASS_A },
			{ "B", ENGINECLASS_B },
			{ "C", ENGINECLASS_C },
			{ "D", ENGINECLASS_D },
			{ "E", ENGINECLASS_E },
			{ "F", ENGINECLASS_F },
			{ "G", ENGINECLASS_G },
			{ "H", ENGINECLASS_H },
			{ "I", ENGINECLASS_I },
			{ "J", ENGINECLASS_J },
			{ "R", ENGINECLASS_R }
		};

		if (name_to_class.find(engine_class_name) != name_to_class.end())
		{
			engine_class = name_to_class[engine_class_name];
		}
		else
		{
			throw std::runtime_error(srb2::format("unexpected engine class '{}'", engine_class_name));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			player->roundconditions.switched_skin == false
			&& player->skin < numskins
			&& R_GetEngineClass(
				skins[player->skin]->kartspeed,
				skins[player->skin]->kartweight,
				skins[player->skin]->flags
			) == engine_class
		);
	}

	bool possible() const override
	{
		for (INT32 i = 0; i < numskins; i++)
		{
			rrap_item_t *item = RRAP_GetItem(skins[i]->ap_item_id);
			if (item && item->received())
			{
				engineclass_t this_class = R_GetEngineClass(
					skins[i]->kartspeed,
					skins[i]->kartweight,
					skins[i]->flags
				);

				if (this_class == engine_class)
				{
					return true;
				}
			}
		}

		return false;
	}

	srb2::String describe() const override
	{
		return srb2::format("play with engine class {}", engine_class_name);
	}
};

class Rule_IsFollower : public Rule
{
	INT32 follower_id = -1;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::String follower_name = args.at("follower_name").get<srb2::String>();
		follower_id = K_FollowerAvailable(follower_name.c_str());
		if (follower_id < 0)
		{
			throw std::runtime_error(srb2::format("invalid follower '{}'", follower_name));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->followerskin == follower_id);
	}

	bool possible() const override
	{
		rrap_item_t *item = RRAP_GetItem(followers[follower_id].ap_item_id);
		return (item && item->received());
	}

	srb2::String describe() const override
	{
		srb2::String real_name = followers[follower_id].name;
		return srb2::format("have {} in tow", real_name);
	}
};

class Rule_IsDifficulty : public Rule
{
	UINT8 difficulty_level;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::String difficulty_name = args.at("difficulty").get<srb2::String>(); // todo: lowercase
		static srb2::HashMap<srb2::String, UINT8> name_to_level = {
			{ "Normal", KARTSPEED_NORMAL },
			{ "Hard", KARTSPEED_HARD },
			{ "Master", KARTGP_MASTER }
		};

		if (name_to_level.find(difficulty_name) != name_to_level.end())
		{
			difficulty_level = name_to_level[difficulty_name];
		}
		else
		{
			throw std::runtime_error(srb2::format("invalid difficulty name '{}'", difficulty_name));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		if (grandprixinfo.gp == false)
		{
			return false;
		}

		if (difficulty_level == KARTGP_MASTER)
		{
			return (grandprixinfo.masterbots == true);
		}

		return (grandprixinfo.gamespeed >= difficulty_level);
	}

	bool possible() const override
	{
		// menu flow requires hard unlocked before master is accessible
		switch (difficulty_level)
		{
			case KARTGP_MASTER:
				if (!RRAP_Helper_HasItem("GP Master Mode"))
				{
					return false;
				}
				/* FALLTHRU */
			case KARTSPEED_HARD:
				if (!RRAP_Helper_HasItem("Gear 3 + GP Vicious Mode"))
				{
					return false;
				}
				/* FALLTHRU */
			default:
				break;
		}

		return true;
	}

	srb2::String describe() const override
	{
		srb2::String difficulty_text = "";
		switch (difficulty_level)
		{
			case KARTGP_MASTER:
				difficulty_text = "Master";
				break;

			case KARTSPEED_HARD:
				difficulty_text = "Vicious";
				break;

			case KARTSPEED_NORMAL:
				difficulty_text = "Intense";
				break;
		}

		if (!difficulty_text.empty())
		{
			return srb2::format("on {} mode", difficulty_text);
		}

		return "";
	}
};

class Rule_IsGear : public Rule
{
	UINT8 gear;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		gear = args.at("gear").get<UINT8>() - 1;

		if (gear < KARTSPEED_NORMAL || gear > KARTSPEED_HARD)
		{
			throw std::runtime_error(srb2::format("invalid gear speed '{}'", gear));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (gamespeed >= gear);
	}

	bool possible() const override
	{
		switch (gear)
		{
			case KARTSPEED_HARD:
				if (!RRAP_Helper_HasItem("Gear 3 + GP Vicious Mode"))
				{
					return false;
				}
				/* FALLTHRU */
			default:
				break;
		}

		return true;
	}

	srb2::String describe() const override
	{
		return srb2::format("in Gear {}", gear + 1);
	}
};

class Rule_PodiumCup : public Rule
{
	cupheader_t *cup = nullptr;
	UINT8 grade = GRADE_E;
	UINT8 placement = 0;

	void load_json_args(const srb2::JsonObject obj) override
	{
		cup = nullptr;
		grade = GRADE_E;
		placement = 0;

		if (obj.find("args") == obj.end())
		{
			return;
		}

		const auto& args = obj.at("args");

		if (args.contains("cup_name"))
		{
			srb2::String cup_name = args.at("cup_name").get<srb2::String>();
			if (cup_name != "Any")
			{
				cup = RRAP_Helper_GetCupName(cup_name);
				if (!cup)
				{
					throw std::runtime_error(srb2::format("invalid cup '{}'", cup_name));
				}
			}
		}

		if (args.contains("grade"))
		{
			srb2::String grade_str = args.at("grade").get<srb2::String>();
			static srb2::HashMap<srb2::String, UINT8> string_to_grade = {
				{ "D", GRADE_D },
				{ "C", GRADE_C },
				{ "B", GRADE_B },
				{ "A", GRADE_A },
				{ "S", GRADE_S }
			};

			if (string_to_grade.find(grade_str) != string_to_grade.end())
			{
				grade = string_to_grade[grade_str];
			}
			else
			{
				throw std::runtime_error(srb2::format("invalid grade string '{}'", grade_str));
			}
		}

		if (args.contains("trophy"))
		{
			if (grade != GRADE_E)
			{
				throw std::runtime_error(srb2::format("can't specify both grade and trophy in PodiumCup rule"));
			}

			srb2::String trophy_name = args.at("trophy").get<srb2::String>(); // todo: lowercase
			static srb2::HashMap<srb2::String, UINT8> name_to_placement = {
				{ "Any", 0 },
				{ "Gold", 1 },
				{ "Silver", 2 },
				{ "Bronze", 3 }
			};

			if (name_to_placement.find(trophy_name) != name_to_placement.end())
			{
				placement = name_to_placement[trophy_name];
			}
			else
			{
				throw std::runtime_error(srb2::format("invalid trophy name '{}'", trophy_name));
			}
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		if (grandprixinfo.gp == false || K_PodiumSequence() == false)
		{
			return false;
		}

		if (grandprixinfo.cup == nullptr || (cup != nullptr && grandprixinfo.cup != cup))
		{
			return false;
		}

		if (grade > GRADE_E)
		{
			if (K_PodiumGrade() < grade)
			{
				return false;
			}
		}
		else if (placement != 0)
		{
			if (K_GetPodiumPosition(player) > placement)
			{
				return false;
			}
		}

		return true;
	}

	bool possible() const override
	{
		if (cup)
		{
			return !M_CupLocked(cup);
		}

		return true;
	}

	srb2::String describe() const override
	{
		srb2::String requirement_text = "complete";

		if (grade > GRADE_E)
		{
			switch (grade)
			{
				case GRADE_D: { requirement_text = "get grade D or better in"; break; }
				case GRADE_C: { requirement_text = "get grade C or better in"; break; }
				case GRADE_B: { requirement_text = "get grade B or better in"; break; }
				case GRADE_A: { requirement_text = "get grade A or better in"; break; }
				case GRADE_S: { requirement_text = "get grade S in"; break; }
				default: { break; }
			}
		}
		else if (placement != 0)
		{
			switch (placement)
			{
				case 1: { requirement_text = "get Gold in"; break; }
				case 2: { requirement_text = "get Silver or better in"; break; }
				case 3: { requirement_text = "get Bronze or better in"; break; }
				default: { break; }
			}
		}

		srb2::String cup_name = "any Cup";
		if (cup)
		{
			cup_name = srb2::format("{} CUP", cup->realname);
		}

		return srb2::format("{} {}", requirement_text, cup_name);
	}
};

class Rule_PodiumPrize : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			grandprixinfo.gp == true
			&& K_PodiumSequence() == true
			&& grandprixinfo.rank.specialWon == true
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "collect the prize";
	}
};

class Rule_PodiumNoContinues : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			grandprixinfo.gp == true
			&& K_PodiumSequence() == true
			&& grandprixinfo.rank.continuesUsed == 0
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "without using any continues";
	}
};

class Rule_FinishCool : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			player->exiting
			&& !(player->pflags & PF_NOCONTEST)
			&& M_NotFreePlay()
			&& !K_IsPlayerLosing(player)
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "finish in good standing";
	}
};

class Rule_FinishPerfect : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			player->exiting
			&& !(player->pflags & PF_NOCONTEST)
			&& M_NotFreePlay()
			&& (gamespeed != KARTSPEED_EASY)
			&& (player->tally.active == true)
			&& (player->tally.totalExp > 0) // Only true if not Time Attack
			&& (
				(player->tally.exp >= player->tally.totalExp)
				|| (K_InRaceDuel() && player->duelscore == DUELWINNINGSCORE)
			)
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "finish a perfect round (excluding Gear 1)";
	}
};

class Rule_FinishAllPrisons : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			battleprisons
			&& !(player->pflags & PF_NOCONTEST)
			//&& M_NotFreePlay()
			&& numtargets >= maptargets
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "break every Prison Egg";
	}
};

class Rule_Survive : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			player->exiting
			&& !(player->pflags & PF_NOCONTEST)
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "survive";
	}
};

class Rule_NoContest : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->pflags & PF_NOCONTEST);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "NO CONTEST";
	}
};

class Rule_SmashUFO : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			specialstageinfo.valid == true
			&& (
				P_MobjWasRemoved(specialstageinfo.ufo)
				|| specialstageinfo.ufo->health <= 1
			)
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "smash the UFO Catcher";
	}
};

class Rule_ChasedBySPB : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		// The PERFECT implementation would check spbplace, iterate over trackercap, etc.
		// But the game already has this handy-dandy SPB signal for us...
		// It's only MAYBE invalid in modded context. And mods can already cheat...
		return ((player->pflags & PF_RINGLOCK) == PF_RINGLOCK);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "while chased by a Self-Propelled Bomb";
	}
};

class Rule_MapDestroyObjects : public Rule
{
	INT32 map_id;
	srb2::String objects_label;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::String map_name = args.at("map_name").get<srb2::String>();
		map_id = G_FindMapByNameOrCode(map_name.c_str(), 0) - 1;

		if (map_id <= 0)
		{
			throw std::runtime_error(srb2::format("invalid map id '{}'", map_name));
		}

		objects_label = args.at("objects_label").get<srb2::String>();
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			gamemap == (map_id + 1)
			&& numchallengedestructibles == UINT16_MAX
		);
	}

	bool possible() const override
	{
		return RRAP_Helper_MapReachable(map_id);
	}

	srb2::String describe() const override
	{
		srb2::String title = RRAP_Helper_BuildConditionTitle(map_id);
		return srb2::format("{}: destroy all the {}", title, objects_label);
	}
};

class Rule_MakeRetire : public Rule
{
	INT32 skin_id = -1;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::String skin_name = args.at("skin_name").get<srb2::String>();
		skin_id = R_SkinAvailableEx(skin_name.c_str(), false);
		if (skin_id < 0)
		{
			throw std::runtime_error(srb2::format("invalid skin '{}'", skin_name));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		// You can't "make" someone retire in coop.
		if (K_Cooperative() == true)
		{
			return false;
		}

		// The following is basically UCRP_FINISHCOOL,
		// but without the M_NotFreePlay check since this
		// condition is already dependent on other players.
		if ((player->exiting
			&& !(player->pflags & PF_NOCONTEST)
			&& !K_IsPlayerLosing(player)) == false)
		{
			return false;
		}

		UINT8 i;
		for (i = 0; i < MAXPLAYERS; i++)
		{
			if (playeringame[i] == false)
			{
				continue;
			}

			// This player is ME!
			if (player == players + i)
			{
				continue;
			}

			// This player didn't NO CONTEST.
			if (!(players[i].pflags & PF_NOCONTEST))
			{
				continue;
			}

			// This player doesn't have the right skin.
			if (players[i].skin != skin_id)
			{
				continue;
			}

			// Okay, the right player is dead!
			break;
		}

		return (i != MAXPLAYERS);
	}

	bool possible() const override
	{
		// Sometimes characters might have a rival that can get this a bit earlier...
		// ... but make sure that we can roll it randomly, or enforce it in Match Race.
		rrap_item_t *item = RRAP_GetItem(skins[skin_id]->ap_item_id);
		return (item && item->received());
	}

	srb2::String describe() const override
	{
		srb2::String real_name = skins[skin_id]->realname;
		return srb2::format("make {} retire", real_name);
	}
};

static srb2::String RRAP_Helper_Nth(int position)
{
	switch (position)
	{
		case 1:
			return "1st";
		case 2:
			return "2nd";
		case 3:
			return "3rd";
		default:
			return srb2::format("{}th", position);
	}
}

class Rule_FinishPlace : public Rule
{
	UINT8 placement;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		placement = args.at("placement").get<UINT8>();
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			player->exiting
			&& !(player->pflags & PF_NOCONTEST)
			&& M_NotFreePlay()
			&& player->position != 0
			&& player->position <= placement
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		srb2::String place_text = RRAP_Helper_Nth(placement);
		srb2::String formatted = srb2::format("finish in {}", place_text);

		if (placement > 1)
		{
			formatted = srb2::format("{} or better", formatted);
		}

		return formatted;
	}
};

class Rule_FinishPlaceExact : public Rule
{
	UINT8 placement;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		placement = args.at("placement").get<UINT8>();
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			player->exiting
			&& !(player->pflags & PF_NOCONTEST)
			&& M_NotFreePlay()
			&& player->position == placement
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		srb2::String place_text = RRAP_Helper_Nth(placement);
		return srb2::format("finish in {}", place_text);
	}
};

class Rule_FinishGrade : public Rule
{
	UINT8 grade;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::String grade_str = args.at("grade").get<srb2::String>();
		static srb2::HashMap<srb2::String, UINT8> string_to_grade = {
			{ "E", GRADE_E },
			{ "D", GRADE_D },
			{ "C", GRADE_C },
			{ "B", GRADE_B },
			{ "A", GRADE_A }
		};

		if (string_to_grade.find(grade_str) != string_to_grade.end())
		{
			grade = string_to_grade[grade_str];
		}
		else
		{
			throw std::runtime_error(srb2::format("invalid grade string '{}'", grade_str));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			player->exiting
			&& !(player->pflags & PF_NOCONTEST)
			&& M_NotFreePlay()
			&& (player->tally.active == true)
			&& (player->tally.state >= TALLY_ST_GRADE_APPEAR)
			&& (player->tally.state <= TALLY_ST_DONE)
			&& (player->tally.rank >= grade)
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		srb2::String grade_text = "";
		switch (grade)
		{
			case GRADE_E: { grade_text = "E"; break; }
			case GRADE_D: { grade_text = "D"; break; }
			case GRADE_C: { grade_text = "C"; break; }
			case GRADE_B: { grade_text = "B"; break; }
			case GRADE_A: { grade_text = "A"; break; }
		}

		srb2::String formatted = srb2::format("get grade {}", grade_text);
		if (grade < GRADE_A)
		{
			formatted = srb2::format("{} or better", formatted);
		}

		return formatted;
	}
};

class Rule_FinishTime : public Rule
{
	tic_t ticks;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		if (args.contains("seconds"))
		{
			ticks = args.at("seconds").get<UINT32>() * TICRATE;
		}
		else
		{
			ticks = args.at("ticks").get<UINT32>();
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			player->exiting
			&& !(player->pflags & PF_NOCONTEST)
			&& (!battleprisons || numtargets >= maptargets)
			//&& M_NotFreePlay()
			&& player->realtime <= ticks
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		INT32 mins = G_TicsToMinutes(ticks, true);
		INT32 secs = G_TicsToSeconds(ticks);
		INT32 css = G_TicsToCentiseconds(ticks);
		return srb2::format("finish in {}:{:02}.{:02}", mins, secs, css);
	}
};

class Rule_FinishTimeExact : public Rule
{
	tic_t ticks;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		if (args.contains("seconds"))
		{
			ticks = args.at("seconds").get<UINT32>() * TICRATE;
		}
		else
		{
			ticks = args.at("ticks").get<UINT32>();
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			player->exiting
			&& !(player->pflags & PF_NOCONTEST)
			&& (!battleprisons || numtargets >= maptargets)
			//&& M_NotFreePlay()
			&& (player->realtime / TICRATE) == (ticks / TICRATE)
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		INT32 mins = G_TicsToMinutes(ticks, true);
		INT32 secs = G_TicsToSeconds(ticks);
		INT32 css = G_TicsToCentiseconds(ticks);
		return srb2::format("finish in exactly {}:{:02}.{:02}", mins, secs, css);
	}
};

class Rule_FinishTimeLeft : public Rule
{
	tic_t ticks;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		if (args.contains("seconds"))
		{
			ticks = args.at("seconds").get<tic_t>() * TICRATE;
		}
		else
		{
			ticks = args.at("ticks").get<tic_t>();
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			timelimitintics
			&& player->exiting
			&& !(player->pflags & PF_NOCONTEST)
			&& (!battleprisons || numtargets >= maptargets)
			&& !K_CanChangeRules(false) // too easy to change cv_timelimit
			&& player->realtime < timelimitintics
			&& (timelimitintics + extratimeintics + secretextratime - player->realtime) >= ticks
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		INT32 mins = G_TicsToMinutes(ticks, true);
		INT32 secs = G_TicsToSeconds(ticks);
		INT32 css = G_TicsToCentiseconds(ticks);
		return srb2::format("finish with {}:{:02}.{:02} remaining", mins, secs, css);
	}
};

class Rule_Rings : public Rule
{
	int count;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		count = args.at("count").get<int>();
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->hudrings >= count);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		if (count == 20)
		{
			return "have exactly 20 rings";
		}

		return srb2::format("have at least {} rings", count);
	}
};

class Rule_RingsExact : public Rule
{
	int count;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		count = args.at("count").get<int>();
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->hudrings == count);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return srb2::format("have exactly {} rings", count);
	}
};

class Rule_Speedometer : public Rule
{
	INT32 percent;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		percent = args.at("percent").get<INT32>();
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->roundconditions.maxspeed >= percent);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return srb2::format("reach {}\% on the speedometer", percent);
	}
};

class Rule_DraftDuration : public Rule
{
	tic_t ticks;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		if (args.contains("seconds"))
		{
			ticks = args.at("seconds").get<tic_t>() * TICRATE;
		}
		else
		{
			ticks = args.at("ticks").get<tic_t>();
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->roundconditions.continuousdraft_best >= ticks);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		INT32 secs = G_TicsToSeconds(ticks);
		return srb2::format("consistently tether off other racers for {} seconds", secs);
	}
};

class Rule_GrowConsecutiveBeams : public Rule
{
	UINT8 count;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		count = args.at("count").get<UINT8>();
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->roundconditions.best_consecutive_grow_lasers >= count);
	}

	bool possible() const override
	{
		// TODO: require Shrink once items are randomized
		return true;
	}

	srb2::String describe() const override
	{
		return srb2::format("touch the blue beams from your own Shrink at least {} times before returning to normal size", count);
	}
};

class Rule_Trigger : public Rule
{
	UINT8 flag;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		UINT8 bit = args.at("trigger").get<UINT8>();
		flag = (1 << bit);
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return !!(player->roundconditions.unlocktriggers & flag);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "do something special";
	}
};

class Rule_FallOff : public Rule
{
	bool requirement;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		requirement = args.at("requirement").get<bool>();
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			(requirement == true || player->exiting || (player->pflags & PF_NOCONTEST))
			&& player->roundconditions.fell_off == (requirement == true)
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		if (requirement)
		{
			return "fall off the course";
		}
		else
		{
			return "don't fall off the course";
		}
	}
};

class Rule_TouchOffroad : public Rule
{
	bool requirement;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		requirement = args.at("requirement").get<bool>();
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			(requirement == true || player->exiting || (player->pflags & PF_NOCONTEST))
			&& player->roundconditions.touched_offroad == (requirement == true)
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		if (requirement)
		{
			return "touch offroad";
		}
		else
		{
			return "don't touch any offroad";
		}
	}
};

class Rule_TouchSneakerPanel : public Rule
{
	bool requirement;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		requirement = args.at("requirement").get<bool>();
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			(requirement == true || player->exiting || (player->pflags & PF_NOCONTEST))
			&& player->roundconditions.touched_sneakerpanel == (requirement == true)
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		if (requirement)
		{
			return "touch a Sneaker Panel";
		}
		else
		{
			return "don't touch any Sneaker Panels";
		}
	}
};

class Rule_RingDebt : public Rule
{
	bool requirement;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		requirement = args.at("requirement").get<bool>();
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			!(gametyperules & GTR_SPHERES)
			&& (requirement == true || player->exiting || (player->pflags & PF_NOCONTEST))
			&& player->roundconditions.debt_rings == (requirement == true)
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		if (requirement)
		{
			return "go into Ring debt";
		}
		else
		{
			return "don't go into Ring debt";
		}
	}
};

class Rule_Faulted : public Rule
{
	bool requirement;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		requirement = args.at("requirement").get<bool>();
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			(requirement == true || player->latestlap >= 1)
			&& player->roundconditions.faulted == (requirement == true)
		);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		if (requirement)
		{
			return "FAULT during POSITION";
		}
		else
		{
			return "don't FAULT during POSITION";
		}
	}
};

class Rule_TripwireHyuu : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->roundconditions.tripwire_hyuu);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "go through Tripwire while afflicted by Hyudoro";
	}
};

class Rule_WhipHyuu : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->roundconditions.whip_hyuu);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "Insta-Whip a racer while afflicted by Hyudoro";
	}
};

class Rule_SPBNeuter : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->roundconditions.spb_neuter);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "shock a Self-Propelled Bomb into submission";
	}
};

class Rule_LandmineDunk : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->roundconditions.landmine_dunk);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "dunk a Land Mine on another racer's head";
	}
};

class Rule_HitMidair : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->roundconditions.hit_midair);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "hit another racer with a projectile while you're both in the air";
	}
};

class Rule_HitDrafterLookback : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->roundconditions.hit_drafter_lookback);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "hit a racer tethering off you while looking back at them";
	}
};

class Rule_GiantRacerShrunkenOrbi : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->roundconditions.giant_foe_shrunken_orbi);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "hit a giant racer with a shrunken Orbinaut";
	}
};

class Rule_ReturnMarkToSender : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->roundconditions.returntosender_mark);
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "blow up a racer with their own Eggmark";
	}
};

class Rule_AllAncientGears : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return Obj_AllAncientGearsCollected();
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "collect all Ancient Gears";
	}
};

class Rule_TrackHazard : public Rule
{
	bool requirement = true;
	INT16 race_lap = -1;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		requirement = true;
		race_lap = -1;

		if (args.contains("requirement"))
		{
			requirement = args.at("requirement").get<bool>();
		}

		if (args.contains("race_lap"))
		{
			race_lap = args.at("race_lap").get<INT16>();
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		if (!(gametyperules & GTR_CIRCUIT))
		{
			// Prison Break/Versus

			if (!player->exiting && requirement == false)
			{
				return false;
			}

			return (((player->roundconditions.hittrackhazard[0] & 1) == 1) == (requirement == true));
		}

		INT16 required_lap = race_lap;
		if (required_lap < 0)
		{
			// Prevents lowered numlaps from activating it
			// (this also handles exiting, for all-laps situations)
			required_lap = std::max<INT16>(mapheaderinfo[gamemap - 1]->numlaps, numlaps);
		}

		// requirement is used as an offset here
		// so if you need to get hit on lap x, the
		// condition can fire while that lap is active
		// but if you need to NOT get hit on lap X,
		// it only fires once the lap is complete
		if (player->latestlap <= (required_lap - (requirement ? 1 : 0)))
		{
			return false;
		}

		UINT8 required_bit = 1 << (required_lap & 7);
		required_lap /= 8;

		if (race_lap == -1)
		{
			if (requirement == false)
			{
				// The "don't get hit on any lap" check is trivial.
				for (; required_lap > 0; required_lap--)
				{
					if (player->roundconditions.hittrackhazard[required_lap] != 0)
					{
						return false;
					}
				}

				return (player->roundconditions.hittrackhazard[0] == 0);
			}

			// The following is my attempt at a major optimisation.
			// The naive version was MAX_LAP bools, which is ridiculous.

			// Check the highest relevant byte for all necessary bits.
			// We only do this if an == 0xFF/0xFE check wouldn't satisfy.
			if (required_bit != (1<<7))
			{
				// Last bit MAYBE not needed, POSITION doesn't count.
				const UINT8 final_bit = (required_lap == 0) ? 1 : 0;
				while (required_bit != final_bit)
				{
					if (!(player->roundconditions.hittrackhazard[required_lap] & required_bit))
					{
						return false;
					}

					required_bit /= 2;
				}

				if (required_lap == 0)
				{
					return true;
				}

				required_lap--;
			}

			// All bytes between the top and the bottom need to be checked for saturation.
			for (; required_lap > 0; required_lap--)
			{
				if (player->roundconditions.hittrackhazard[required_lap] != 0xFF)
				{
					return false;
				}
			}

			// Last bit not needed, POSITION doesn't count.
			return (player->roundconditions.hittrackhazard[0] == 0xFE);
		}

		return (((player->roundconditions.hittrackhazard[required_lap] & required_bit) == required_bit) == (requirement == true));
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		srb2::String requirement_text;
		if (requirement)
		{
			requirement_text = "touch a course hazard";
		}
		else
		{
			requirement_text = "don't touch any course hazards";
		}

		if (race_lap == -1)
		{
			if (requirement)
			{
				return srb2::format("{} on every lap", requirement_text);
			}

			return requirement_text;
		}
		else if (race_lap == -2)
		{
			return srb2::format("{} on the final lap", requirement_text);
		}
		else if (race_lap == 0)
		{
			return srb2::format("{} during POSITION", requirement_text);
		}

		return srb2::format("{} on lap {}", requirement_text, race_lap);
	}
};

class Rule_TargetAttackMethod : public Rule
{
	targetdamaging_t attack_method;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::String method_name = args.at("attack_method").get<srb2::String>(); // todo: lowercase
		static srb2::HashMap<srb2::String, targetdamaging_t> name_to_method = {
			{ "Boost", UFOD_BOOST },
			{ "Whip", UFOD_WHIP },
			{ "Banana", UFOD_BANANA },
			{ "Orbinaut", UFOD_ORBINAUT },
			{ "Jawz", UFOD_JAWZ },
			{ "SPB", UFOD_SPB },
			{ "Gachabom", UFOD_GACHABOM },
		};

		if (name_to_method.find(method_name) != name_to_method.end())
		{
			attack_method = name_to_method[method_name];
		}
		else
		{
			throw std::runtime_error(srb2::format("invalid attack method name '{}'", method_name));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (player->roundconditions.targetdamaging == attack_method);
	}

	bool possible() const override
	{
		// TODO: would depend on randomized items later
		return true;
	}

	srb2::String describe() const override
	{
		srb2::String method_text = "";
		switch (attack_method)
		{
			// See targetdamaging_t
			case UFOD_BOOST:
				method_text = "boost power";
				break;
			case UFOD_WHIP:
				method_text = "Insta-Whip";
				break;
			case UFOD_BANANA:
				method_text = "Bananas";
				break;
			case UFOD_ORBINAUT:
				method_text = "Orbinauts";
				break;
			case UFOD_JAWZ:
				method_text = "Jawz";
				break;
			case UFOD_SPB:
				method_text = "Self-Propelled Bombs";
				break;
			case UFOD_GACHABOM:
				method_text = "Gachaboms";
				break;
			default:
				return "";
		}

		return srb2::format("only use {}", method_text);
	}
};

class Rule_GachabomMiser : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			player->roundconditions.targetdamaging == UFOD_GACHABOM
			&& player->roundconditions.gachabom_miser != 0xFF
		);
	}

	bool possible() const override
	{
		// TODO: would depend on randomized items later
		return true;
	}

	srb2::String describe() const override
	{
		return "use exactly one Gachabom repeatedly";
	}
};

class Rule_WetPlayer : public Rule
{
	INT32 wet_flag = MFE_UNDERWATER;
	srb2::String label;

	void load_json_args(const srb2::JsonObject obj) override
	{
		wet_flag = MFE_UNDERWATER;
		label = "water";

		if (obj.find("args") == obj.end())
		{
			return;
		}

		const auto& args = obj.at("args");

		if (args.contains("wet_level"))
		{
			srb2::String flag_name = args.at("wet_level").get<srb2::String>(); // todo: lowercase
			static srb2::HashMap<srb2::String, UINT8> name_to_flag = {
				{ "Standard", 0 },
				{ "Strict", MFE_TOUCHWATER },
			};

			if (name_to_flag.find(flag_name) != name_to_flag.end())
			{
				wet_flag |= name_to_flag[flag_name];
			}
			else
			{
				throw std::runtime_error(srb2::format("invalid wet level '{}'", flag_name));
			}
		}

		if (args.contains("label"))
		{
			label = args.at("label").get<srb2::String>();
		}
	}

	bool achieved(player_t *player) const override
	{
		if (!player)
		{
			return false;
		}

		return (
			((player->roundconditions.wet_player & wet_flag) == 0)
			&& !player->roundconditions.fell_off // Levels with water tend to texture their pits as water too
		);
	}

	bool possible() const override
	{
		// TODO: require item that can let you waterplane later?
		return true;
	}

	srb2::String describe() const override
	{
		if (wet_flag & MFE_TOUCHWATER)
		{
			return srb2::format("don't touch any {}", label);
		}

		return srb2::format("don't go into {}", label);
	}
};

class Rule_HasPrisonEggCD : public Rule
{
	UINT32 count;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");
		count = args.at("count").get<UINT32>();
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return (gamedata->numprisoneggpickups >= count);
	}

	bool possible() const override
	{
		// These are always "possible", but we want to pace them out.
		UINT32 bonus_rounds_unlocked = 0;

		cupheader_t *cup = nullptr;
		for (cup = kartcupheaders; cup != nullptr; cup = cup->next)
		{
			if (M_CupLocked(cup))
			{
				continue;
			}

			bonus_rounds_unlocked += cup->numbonus;

			if (bonus_rounds_unlocked >= count)
			{
				return true;
			}
		}

		return false;
	}

	srb2::String describe() const override
	{
		srb2::String cd_s = ((count == 1) ? "" : "s");
		return srb2::format("GRAND PRIX: grab {} CD{} from Prison Eggs", count, cd_s);
	}
};

class Rule_MapSprayCan : public Rule
{
	INT32 map_id;

	void load_json_args(const srb2::JsonObject obj) override
	{
		const auto& args = obj.at("args");

		srb2::String map_name = args.at("map_name").get<srb2::String>();
		map_id = G_FindMapByNameOrCode(map_name.c_str(), 0) - 1;

		if (map_id <= 0)
		{
			throw std::runtime_error(srb2::format("invalid map id '{}'", map_name));
		}
	}

	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return mapheaderinfo[map_id]->records.spraycan;
	}

	bool possible() const override
	{
		return RRAP_Helper_MapReachable(map_id);
	}

	srb2::String describe() const override
	{
		srb2::String title = RRAP_Helper_BuildConditionTitle(map_id);
		return srb2::format("find the Spray Can in {}", title);
	}
};

class Rule_RtRPassword : public Rule
{
	bool achieved(player_t *player) const override
	{
		if (player)
		{
			return false;
		}

		return RRAP_GetRtRPassword();
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "enter a secret password";
	}
};

class Rule_FirstBoot : public Rule
{
	bool achieved(player_t *player) const override
	{
		return true;
	}

	bool possible() const override
	{
		return true;
	}

	srb2::String describe() const override
	{
		return "complete the First Boot";
	}
};

struct RuleFactory::Registry
{
	using RuleMaker = std::function< std::unique_ptr<Rule>() >;

	template<class T>
	static RuleMaker maker()
	{
		return []() -> std::unique_ptr<Rule>
		{
			return std::make_unique<T>();
		};
	}

	// had to use std instead of srb2 here...
	std::unordered_map<std::string, RuleMaker> type_map
	{
		//
		// Archipelago rules
		//
		// I've only implemented ones that we need, but
		// the ones that aren't shall remain reserved names.
		// If any names overlap with RR rules, then the RR rules
		// should be renamed first.
		//
		{ "True_",  maker<Rule_True>() },
		{ "False_", maker<Rule_False>() },

		{ "AtLeast", maker<Rule_AtLeast>() },
		{ "And",     maker<Rule_And>() },
		{ "Or",      maker<Rule_Or>() },

		{ "Has",               maker<Rule_Has>() },
		{ "HasAll",            maker<Rule_HasAll>() },
		{ "HasAny",            maker<Rule_HasAny>() },
		//{ "HasAllCounts",      maker<Rule_False>() },
		//{ "HasAnyCount",       maker<Rule_False>() },
		//{ "HasFromList",       maker<Rule_False>() },
		//{ "HasFromListUnique", maker<Rule_False>() },
		//{ "HasGroup",          maker<Rule_False>() },
		//{ "HasGroupUnique",    maker<Rule_False>() },

		//{ "CanReachLocation", maker<Rule_False>() }, // these might be tougher to implement on our side
		//{ "CanReachRegion",   maker<Rule_False>() },
		//{ "CanReachEntrance", maker<Rule_False>() },

		//
		// Ring Racers rules
		//
		{ "PlayTime",        maker<Rule_PlayTime>() },
		{ "RoundsPlayed",    maker<Rule_RoundsPlayed>() },
		{ "TotalRings",      maker<Rule_TotalRings>() },
		{ "TotalTumbleTime", maker<Rule_TotalTumbleTime>() },

		//{ "GameClear",   maker<Rule_GameClear>() }, // Do not use. Credits after cups have been disabled.
		{ "OverallTime", maker<Rule_OverallTime>() },

		{ "MapVisited",      maker<Rule_MapVisited>() },
		{ "MapBeaten",       maker<Rule_MapBeaten>() },
		{ "MapEncore",       maker<Rule_MapEncore>() },
		{ "MapSPBAttack",    maker<Rule_MapSPBAttack>() },
		{ "MapMysticMelody", maker<Rule_MapMysticMelody>() },
		{ "MapTime",         maker<Rule_MapTime>() },

		{ "CharacterWins", maker<Rule_CharacterWins>() },

		{ "AllCupRecords", maker<Rule_AllCupRecords>() },

		{ "AllChaos",    maker<Rule_AllChaos>() },
		{ "AllSuper",    maker<Rule_AllSuper>() },
		{ "AllEmeralds", maker<Rule_AllEmeralds>() },

		{ "TotalMedals", maker<Rule_TotalMedals>() },
		{ "Emblem",      maker<Rule_Emblem>() },

		//{ "Unlockable", maker<Rule_False>() }, // Do not use. Use Has instead.
		//{ "ConditionSet", maker<Rule_False>() }, // Do not use. Explicitly define all of a location's rules instead.

		{ "UnlockPercent", maker<Rule_UnlockPercent>() },

		{ "Addon",           maker<Rule_Addon>() },
		{ "Credits",         maker<Rule_Credits>() },
		{ "Replay",          maker<Rule_Replay>() },
		{ "Crash",           maker<Rule_Crash>() },
		{ "TutorialSkip",    maker<Rule_TutorialSkip>() },
		{ "TutorialDone",    maker<Rule_TutorialDone>() },
		{ "PlaygroundRoute", maker<Rule_PlaygroundRoute>() },

		//{ "Password", maker<Rule_Password>() }, // Unimplemented, see RtRPassword for Ring the Racer's

		//{ "SprayCan", maker<Rule_False>() }, // Do not use. Use MapSprayCan instead.

		//{ "PrisonEggCD", maker<Rule_False>() }, // Do not use. Use HasPrisonEggCD instead.

		{ "IsGrandPrix",   maker<Rule_IsGrandPrix>() },
		{ "IsBonusRound",  maker<Rule_IsBonusRound>() },
		{ "IsTimeAttack",  maker<Rule_IsTimeAttack>() },
		{ "IsPrisonBreak", maker<Rule_IsPrisonBreak>() },
		{ "IsSealedStar",  maker<Rule_IsSealedStar>() },

		{ "IsMap", maker<Rule_IsMap>() },

		{ "IsCharacter",   maker<Rule_IsCharacter>() },
		{ "IsEngineClass", maker<Rule_IsEngineClass>() },
		{ "IsFollower",    maker<Rule_IsFollower>() },
		{ "IsDifficulty",  maker<Rule_IsDifficulty>() },
		{ "IsGear",        maker<Rule_IsGear>() },

		{ "PodiumCup",         maker<Rule_PodiumCup>() },
		{ "PodiumEmerald",     maker<Rule_PodiumPrize>() }, // alias
		{ "PodiumPrize",       maker<Rule_PodiumPrize>() },
		{ "PodiumNoContinues", maker<Rule_PodiumNoContinues>() },

		{ "FinishCool",       maker<Rule_FinishCool>() },
		{ "FinishPerfect",    maker<Rule_FinishPerfect>() },
		{ "FinishAllPrisons", maker<Rule_FinishAllPrisons>() },
		{ "Survive",          maker<Rule_Survive>() },
		{ "NoContest",        maker<Rule_NoContest>() },

		{ "SmashUFO",          maker<Rule_SmashUFO>() },
		{ "ChasedBySPB",       maker<Rule_ChasedBySPB>() },
		{ "MapDestroyObjects", maker<Rule_MapDestroyObjects>() },

		{ "MakeRetire", maker<Rule_MakeRetire>() },

		{ "FinishPlace",      maker<Rule_FinishPlace>() },
		{ "FinishPlaceExact", maker<Rule_FinishPlaceExact>() },

		{ "FinishGrade", maker<Rule_FinishGrade>() },

		{ "FinishTime",      maker<Rule_FinishTime>() },
		{ "FinishTimeExact", maker<Rule_FinishTimeExact>() },
		{ "FinishTimeLeft",  maker<Rule_FinishTimeLeft>() },

		{ "Rings",      maker<Rule_Rings>() },
		{ "RingsExact", maker<Rule_RingsExact>() },

		{ "Speedometer",          maker<Rule_Speedometer>() },
		{ "DraftDuration",        maker<Rule_DraftDuration>() },
		{ "GrowConsecutiveBeams", maker<Rule_GrowConsecutiveBeams>() },

		{ "Trigger", maker<Rule_Trigger>() },

		{ "FallOff",           maker<Rule_FallOff>() },
		{ "TouchOffroad",      maker<Rule_TouchOffroad>() },
		{ "TouchSneakerPanel", maker<Rule_TouchSneakerPanel>() },
		{ "RingDebt",          maker<Rule_RingDebt>() },
		{ "Faulted",           maker<Rule_Faulted>() },

		{ "TripwireHyuu",           maker<Rule_TripwireHyuu>() },
		{ "WhipHyuu",               maker<Rule_WhipHyuu>() },
		{ "SPBNeuter",              maker<Rule_SPBNeuter>() },
		{ "LandmineDunk",           maker<Rule_LandmineDunk>() },
		{ "HitMidair",              maker<Rule_HitMidair>() },
		{ "HitDrafterLookback",     maker<Rule_HitDrafterLookback>() },
		{ "GiantRacerShrunkenOrbi", maker<Rule_GiantRacerShrunkenOrbi>() },
		{ "ReturnMarkToSender",     maker<Rule_ReturnMarkToSender>() },
		{ "AllAncientGears",        maker<Rule_AllAncientGears>() },

		{ "TrackHazard", maker<Rule_TrackHazard>() },

		{ "TargetAttackMethod", maker<Rule_TargetAttackMethod>() },
		{ "GachabomMiser",      maker<Rule_GachabomMiser>() },

		{ "WetPlayer", maker<Rule_WetPlayer>() },

		//
		// Ring Racers Archipelago-only rules!
		//
		{ "HasPrisonEggCD", maker<Rule_HasPrisonEggCD>() },
		{ "MapSprayCan", maker<Rule_MapSprayCan>() },
		{ "RtRPassword", maker<Rule_RtRPassword>() },
		{ "FirstBoot", maker<Rule_FirstBoot>() },
	};
};

RuleFactory::RuleFactory() : _registry(std::make_unique<Registry>()) {}

RuleFactory& RuleFactory::get()
{
	static RuleFactory singleton;
	return singleton;
}

std::unique_ptr<Rule> RuleFactory::make_rule(const srb2::JsonObject obj) const
{
	const auto type = obj.at("rule").get<srb2::String>();

	const auto it = _registry->type_map.find(type);
	if (it == _registry->type_map.end())
	{
		throw std::runtime_error(srb2::format("invalid rule type '{}'", type));
	}

	auto rule = it->second();
	rule->load_json_args(obj);
	return rule;
}
