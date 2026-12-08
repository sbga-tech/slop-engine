//////////////////////
// There are the defines for how the scriptedmode dynamic HUD is configured

#define MAX_SCRIPTED_TIMERS      4

enum ScriptedTimerStates
{
	SCRIPTED_TIMER_DISABLE,
	SCRIPTED_TIMER_COUNTUP, 
	SCRIPTED_TIMER_COUNTDOWN,
	SCRIPTED_TIMER_STOP,
	SCRIPTED_TIMER_SET,
};

// for tracking which fields are in use for this slot
enum HUDSlot
{
	HUD_SLOT_LEFT_TOP,
	HUD_SLOT_LEFT_BOT,
	HUD_SLOT_MID_TOP,
	HUD_SLOT_MID_BOT,
	HUD_SLOT_RIGHT_TOP,
	HUD_SLOT_RIGHT_BOT,
	HUD_SLOT_TICKER,
	HUD_SLOT_FAR_LEFT,
	HUD_SLOT_FAR_RIGHT,
	HUD_SLOT_MID_BOX,

	HUD_SLOT_SCORE_TITLE,
	HUD_SLOT_SCORE_1,
	HUD_SLOT_SCORE_2,
	HUD_SLOT_SCORE_3,
	HUD_SLOT_SCORE_4,

//  HUD_SLOT_LEFT_BAR,

	NUM_HUD_SLOTS,
	HUD_SLOT_NONE = NUM_HUD_SLOTS
};

// this value is placed in the "int" field if you are using a special
enum HUDSpecials 
{
	HUD_SPECIAL_TIMER0,
	HUD_SPECIAL_TIMER1,
	HUD_SPECIAL_TIMER2,
	HUD_SPECIAL_TIMER3,
	HUD_SPECIAL_COOLDOWN,
	HUD_SPECIAL_ROUNDTIME,
	HUD_SPECIAL_MAPNAME,
	HUD_SPECIAL_MODENAME,

	NUM_HUD_SPECIALS,
	HUD_SPECIAL_NONE = NUM_HUD_SPECIALS
};

enum HUDFlags
{
	HUD_FLAG_PRESTR = (1<<0),
	HUD_FLAG_POSTSTR = (1<<1),
	HUD_FLAG_BEEP = (1<<2),
	HUD_FLAG_BLINK = (1<<3),
	HUD_FLAG_AS_TIME = (1<<4),
	HUD_FLAG_COUNTDOWN_WARN = (1<<5),
	HUD_FLAG_NOBG = (1<<6),
	HUD_FLAG_ALLOWNEGTIMER = (1<<7),
	HUD_FLAG_ALIGN_MASK = (3<<8),
	HUD_FLAG_ALIGN_LEFT = (1<<8),          // really you cant do all 3
	HUD_FLAG_ALIGN_CENTER = (2<<8),
	HUD_FLAG_ALIGN_RIGHT = (3<<8),
	HUD_FLAG_TEAM_MASK = (3<<10),          // do you want to display to a subset of players 
	HUD_FLAG_TEAM_SURVIVORS = (1<<10),     // just survivor team
	HUD_FLAG_TEAM_INFECTED = (2<<10),      // just infected team
	HUD_FLAG_TEAM_INDIVIDUAL = (3<<10),    // this uses the int field for which player to use (as UserID?)
	HUD_FLAG_RAW_MASK = (3<<12),
	HUD_FLAG_RAW_INT = (0<<12),
	HUD_FLAG_RAW_FLOAT = (1<<12),
	HUD_FLAG_RAW_STRING= (2<<12),
	HUD_FLAG_RAW_SPECIAL = (3<<12),
	HUD_FLAG_NOTVISIBLE = (1<<14),
	HUD_FLAG_UNUSED= (1<<15),
};                    // NOTE: we are out of bits! out! make this 32 bits wide in terrorgamerules.cpp if you want more