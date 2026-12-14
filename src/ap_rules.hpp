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
/// \file  ap_rules.hpp
/// \brief Archipelago: unlockable rules system, inspired by rule builder

#pragma once

#include "core/string.h"
#include "core/json.hpp"

namespace rrap {

class Rule
{
public:
	virtual ~Rule() = default;
	virtual void load_json_args(const srb2::JsonObject obj) {}; // NOP
	virtual bool achieved(player_t *player) const = 0;
	virtual bool possible() const = 0;
	virtual srb2::String describe() const { return ""; }
	virtual srb2::String describe_prefix() const { return ""; }
};

class RuleFactory
{
private:
	RuleFactory();

	// lil wacky but keep our registry of rules out of the header
	struct Registry;
	std::unique_ptr<Registry> _registry;

public:
	static RuleFactory& get();
	std::unique_ptr<Rule> make_rule(const srb2::JsonObject obj) const;
};

} // namespace rrap
