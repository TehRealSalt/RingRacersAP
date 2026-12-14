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
/// \file  ap_main.h
/// \brief Archipelago connectivity

#ifndef __AP_MAIN__
#define __AP_MAIN__

#include "typedef.h"
#include "doomtype.h"
#include "doomdef.h"
#include "doomstat.h"
#include "m_cond.h"

#include "core/string.h"
#ifdef __cplusplus
#include "core/hash_map.hpp"
#include "core/json.hpp"

#include "ap_rules.hpp"
#endif // __cplusplus

#define AP_CLASSIFICATION_FILLER (0b000)
#define AP_CLASSIFICATION_PROGRESSION (0b001)
#define AP_CLASSIFICATION_USEFUL (0b010)
#define AP_CLASSIFICATION_TRAP (0b100)

#define AP_SCOUT_HINT_NONE (0)
#define AP_SCOUT_HINT_FORCED (1)
#define AP_SCOUT_HINT_NEW_ONLY (2)

#define RRAP_LOC_STATUS_CHECKED			(0b00001)
#define RRAP_LOC_STATUS_CHECK_PENDING		(0b00010)
#define RRAP_LOC_STATUS_SCOUTED			(0b00100)
#define RRAP_LOC_STATUS_HINTED_QUIET		(0b01000)
#define RRAP_LOC_STATUS_HINTED_LOUD		(0b10000)

#define RRAP_HINTED_NONE (0)
#define RRAP_HINTED_QUIET (1)
#define RRAP_HINTED_LOUD (2)

#ifdef __cplusplus

class rrap_location_t
{
private:
	INT64 _id = 0;
	srb2::String _name;
	srb2::Vector<srb2::String> _tags;
	boolean _available = false;
	boolean _checked = false;
	boolean _check_pending = false;

	int _hint_check_prog = AP_SCOUT_HINT_NONE;
	boolean _scouted = false;
	int _hinted = RRAP_HINTED_NONE;
	boolean _big_tile = false;

	UINT16 _condition_set_id = 0;
	UINT8 _prison_cd_count = 0;
	INT32 _spray_can_map_id = 0;

	boolean _achieved = false;
	boolean _possible = false;

	srb2::String _label;
	srb2::String _display_item_label;
	srb2::String _display_item_player;
	UINT8 _display_item_class = AP_CLASSIFICATION_FILLER;
	boolean _display_item_offworld = false;
	INT64 _display_item_id = 0;

	std::unique_ptr<rrap::Rule> _rule;

public:
	rrap_location_t() = default;
	rrap_location_t(srb2::JsonValue json);

	INT64 id() const { return _id; }
	srb2::String name() const { return _name; }
	boolean available() const { return _available; }
	boolean checked() const { return _checked; }
	boolean check_pending() const { return _check_pending; }
	boolean scouted() const { return _scouted; }
	int hinted() const { return _hinted; }
	boolean have_full_hint() const { return (_hinted && _scouted); }

	UINT16 condition_set_id() const { return _condition_set_id; }
	UINT8 prison_cd_count() const { return _prison_cd_count; }
	INT32 spray_can_map_id() const { return _spray_can_map_id; }
	boolean is_big_tile() const { return _big_tile; }

	srb2::String label() const { return _label; }
	srb2::String display_item_label() const { return _display_item_label; }
	srb2::String display_item_player() const { return _display_item_player; }
	UINT8 display_item_class() const { return _display_item_class; }
	boolean display_item_offworld() const { return _display_item_offworld; }
	INT64 display_item_id() const { return _display_item_id; }

	boolean achieved() const { return _achieved; }
	boolean possible() const { return _possible; }

	srb2::String describe() const;

	boolean update_achieved(player_t *player);

	void update_available();
	void update_scout_queue(int status);

	void immediate_check();
	void queue_check();

	void send_hint(int hint_level, bool only_prog = false);

	uint8_t get_status()
	{
		int ret = 0;

		if (_checked) ret |= RRAP_LOC_STATUS_CHECKED;
		if (_check_pending) ret |= RRAP_LOC_STATUS_CHECK_PENDING;
		if (_scouted) ret |= RRAP_LOC_STATUS_SCOUTED;

		switch (_hinted)
		{
			case RRAP_HINTED_LOUD:
				ret |= RRAP_LOC_STATUS_HINTED_LOUD;
				break;

			case RRAP_HINTED_QUIET:
				ret |= RRAP_LOC_STATUS_HINTED_QUIET;
				break;

			default:
				break;
		}

		return ret;
	}

	void from_status(uint8_t stat)
	{
		_checked = false;
		_check_pending = false;
		_scouted = false;
		_hinted = RRAP_HINTED_NONE;

		if (stat & RRAP_LOC_STATUS_CHECKED)
		{
			immediate_check();
		}

		if (stat & RRAP_LOC_STATUS_CHECK_PENDING)
		{
			queue_check();
		}

		if (stat & RRAP_LOC_STATUS_SCOUTED)
		{
			send_scout();
		}

		if (stat & (RRAP_LOC_STATUS_HINTED_LOUD | RRAP_LOC_STATUS_HINTED_QUIET))
		{
			send_hint((stat & RRAP_LOC_STATUS_HINTED_LOUD) ? AP_SCOUT_HINT_NEW_ONLY : AP_SCOUT_HINT_NONE);
		}
	}

	void send_scout();
	void update_displayed_item(srb2::String label, INT64 item_id, srb2::String player, UINT8 item_class);

	void unqueue_check()
	{
		_check_pending = false;
	}

	void on_clear()
	{
		_checked = false;
		_check_pending = false;
	}
};

class rrap_item_t
{
private:
	INT64 _id;
	srb2::String _name;
	srb2::Vector<srb2::String> _tags;
	UINT32 _received;

	srb2::Vector<INT64> _progressive_children;
	INT64 _progressive_parent;
	UINT32 _progressive_count;

	UINT16 _unlockable_id;
	INT32 _skin_id;
	INT32 _follower_id;
	INT32 _color_id;
	UINT16 _chao_key_count;

	srb2::String _label;
	INT32 _display_type;
	srb2::String _display_icon;
	UINT16 _display_color;

public:
	rrap_item_t() = default;
	rrap_item_t(srb2::JsonValue json);

	INT64 id() const { return _id; }
	srb2::String name() const { return _name; }

	UINT16 unlockable_id() const { return _unlockable_id; }
	INT32 skin_id() const { return _skin_id; }
	INT32 follower_id() const { return _follower_id; }
	INT32 color_id() const { return _color_id; }
	UINT16 chao_key_count() const { return _chao_key_count; }

	srb2::String label() const { return _label; }

	void update_children();
	void update_from_parent(INT64 parent_id, UINT32 count);
	const rrap_item_t &get_latest_progressive() const;

	UINT32 received(bool recurse = false) const;

	INT32 display_type(bool recurse = false) const;
	srb2::String display_icon(bool recurse = false) const;
	UINT16 display_color(bool recurse = false) const;

	bool has_tag(srb2::String tag) const;

	void receive()
	{
		_received += 1;
	}

	void on_clear()
	{
		_received = 0;
	}
};

// C++ only functions
#include "core/string.h"
#include "core/hash_map.hpp"

void RRAP_SaveCheckStatus(srb2::HashMap<srb2::String, uint8_t> &all_status);
void RRAP_LoadCheckStatus(const srb2::HashMap<srb2::String, uint8_t> &all_status);

#else

// C compatibility interface
struct rrap_location_t;
typedef struct rrap_location_t rrap_location_t;

struct rrap_item_t;
typedef struct rrap_item_t rrap_item_t;

#endif

#ifdef __cplusplus
extern "C" {
#endif

extern boolean g_ap_started;

rrap_location_t *RRAP_GetLocation(INT64 location_id);
rrap_location_t *RRAP_GetLocationByName(const char *location_name);

rrap_item_t *RRAP_GetItem(INT64 item_id);
rrap_item_t *RRAP_GetItemByName(const char *item_name);

void RRAP_LoadArchipelagoJSON(void);

UINT16 RRAP_ItemClassToSkinColor(UINT8 item_class);
UINT8 RRAP_ItemClassToTextColor(UINT8 item_class);
UINT8 RRAP_ItemClassToStars(UINT8 item_class);

boolean RRAP_LocationAvailable(rrap_location_t *location);
boolean RRAP_LocationAchieved(rrap_location_t *location);
boolean RRAP_LocationPossible(rrap_location_t *location);
char *RRAP_LocationLabel(rrap_location_t *location);
char *RRAP_LocationDescription(rrap_location_t *location);
UINT16 RRAP_LocationConditionSet(rrap_location_t *location);
UINT8 RRAP_LocationPrisonCDCount(rrap_location_t *location);
INT32 RRAP_LocationSprayCanMapID(rrap_location_t *location);
boolean RRAP_LocationIsBigTile(rrap_location_t *location);
boolean RRAP_LocationChecked(rrap_location_t *location);
boolean RRAP_LocationCheckPending(rrap_location_t *location);
int RRAP_LocationHinted(rrap_location_t *location);
boolean RRAP_LocationScouted(rrap_location_t *location);
boolean RRAP_LocationFullHint(rrap_location_t *location);

char *RRAP_LocationDisplayItemLabel(rrap_location_t *location);
char *RRAP_LocationDisplayItemPlayer(rrap_location_t *location);
UINT8 RRAP_LocationDisplayItemClass(rrap_location_t *location);
boolean RRAP_LocationDisplayItemIsOffWorld(rrap_location_t *location);
rrap_item_t *RRAP_LocationDisplayItem(rrap_location_t *location);

void RRAP_LocationImmediateCheck(rrap_location_t *location);
void RRAP_LocationQueueCheck(rrap_location_t *location);
void RRAP_LocationUnqueueCheck(rrap_location_t *location);
void RRAP_LocationSendHint(rrap_location_t *location, int hint_level, boolean only_prog);

char *RRAP_ItemLabel(rrap_item_t *item);
UINT32 RRAP_ItemReceived(rrap_item_t *item);
UINT16 RRAP_ItemToUnlockableId(rrap_item_t *item);
INT32 RRAP_ItemToSkinId(rrap_item_t *item);
INT32 RRAP_ItemToFollowerId(rrap_item_t *item);
INT32 RRAP_ItemToColorId(rrap_item_t *item);

INT32 RRAP_ItemDisplayType(rrap_item_t *item);
char *RRAP_ItemDisplayIcon(rrap_item_t *item);
UINT16 RRAP_ItemDisplayColor(rrap_item_t *item);

void RRAP_PopulateChallengeGrid(void);
void RRAP_SanitiseChallengeGrid(void);

UINT8 RRAP_GetCharacterWinsCount(void);
boolean RRAP_SimplifyMapAccess(void);

UINT16 RRAP_ChaoKeyCount(void);
UINT16 RRAP_ChaoKeygenRate(void);
boolean RRAP_Hintgen(void);
boolean RRAP_Scouting(void);
INT64 RRAP_SendRandomHints(INT32 num_hints);

boolean RRAP_TestGoal(void);
boolean RRAP_UpdateAchievedLocations(player_t *player);
int RRAP_TestLocations(void);
boolean RRAP_TryGoalSend(void);
INT64 RRAP_GetNextCheckedLocation(boolean canskipchaokeys);
void RRAP_ChallengesMenuCountPercent(void);
INT64 RRAP_ChallengesMenuRandomFocus(INT32 level);
void RRAP_CountItemsByType(INT32 filter, INT64 *total, INT64 *count);
void RRAP_CountItemsByTag(const char *tag_c_str, INT64 *total, INT64 *count);

void RRAP_LevelChanged(void);
void RRAP_PrisonEggCDMissed(void);
void RRAP_PrisonEggCDGotten(void);

void RRAP_TickMessages(void);
void RRAP_TickQueues(void);

void RRAP_Say(const char *msg);
void RRAP_ConnectFromMenu(int32_t choice);

void D_RegisterArchipelagoCommands();

void RRAP_SetRtRPassword();
boolean RRAP_GetRtRPassword();

#ifdef __cplusplus
} // extern "C"
#endif

#endif
