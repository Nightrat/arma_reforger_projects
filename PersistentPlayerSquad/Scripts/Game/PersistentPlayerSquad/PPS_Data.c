//! Plain data that is written to / read from the squad json files.
//! Member names are the json keys. Renaming one breaks existing files.

//------------------------------------------------------------------------------------------------
class PPS_ItemData
{
	ResourceName m_sPrefab;
	int m_iSlot;
	int m_iAmmo = -1; //!< -1 = not a magazine
	ref array<ref PPS_StorageData> m_aStorages = {};
}

//------------------------------------------------------------------------------------------------
class PPS_StorageData
{
	string m_sId;
	ref array<ref PPS_ItemData> m_aItems = {};
}

//------------------------------------------------------------------------------------------------
class PPS_HitZoneData
{
	string m_sName;
	float m_fHealth; //!< Scaled 0..1
	bool m_bBleeding;
}

//------------------------------------------------------------------------------------------------
class PPS_IdentityData
{
	string m_sName;
	string m_sAlias;
	string m_sSurname;
	ResourceName m_sHead;
	ResourceName m_sBody;
	int m_iVoiceId;
	float m_fVoicePitch;
}

//------------------------------------------------------------------------------------------------
class PPS_LoadoutData
{
	ref array<ref PPS_StorageData> m_aEquipment = {};
	int m_iActiveWeaponSlot = -1;
}

//------------------------------------------------------------------------------------------------
class PPS_MemberData : PPS_LoadoutData
{
	ResourceName m_sPrefab;
	ref PPS_IdentityData m_Identity;
	ref array<ref PPS_HitZoneData> m_aHitZones = {};
	int m_iSkill; //!< EAISkill, NONE = not in the file
	float m_fPerceptionFactor = -1; //!< Negative = not in the file
	float m_fExperience;
	int m_iKills;
}

//------------------------------------------------------------------------------------------------
class PPS_SquadData
{
	static const int VERSION = 1;

	int m_iVersion = VERSION;
	string m_sPlayerId;
	string m_sFaction;
	string m_sName; //!< Given by the player, empty = the name from the game
	ref array<ref PPS_MemberData> m_aMembers = {};
}

//------------------------------------------------------------------------------------------------
//! The player's own character, one file per faction.
class PPS_PlayerData : PPS_LoadoutData
{
	static const int VERSION = 1;

	int m_iVersion = VERSION;
	string m_sPlayerId;
	string m_sFaction;
	ref PPS_IdentityData m_Identity = new PPS_IdentityData(); //!< No head = not known yet. The name is only informative.
	int m_iFacePaint = -1; //!< 0 = none, otherwise the number of the pattern. Negative = never chosen
	bool m_bHasLoadout; //!< False until the first save
}

//------------------------------------------------------------------------------------------------
//! Server settings, $profile:PersistentPlayerSquad/config.json. Created with defaults on first start.
class PPS_Config
{
	//! Raise this when a setting is added, renamed or gets a new meaning. See PPS_Storage.UpdateConfig.
	//! 1 = no version in the file, 2 = version and experience settings,
	//! 3 = face and loadout of players
	static const int VERSION = 3;

	int m_iVersion; //!< 0 = not in the file
	bool m_bEnabled = true;
	bool m_bPersistIdentity = true;
	bool m_bPersistEquipment = true;
	bool m_bPersistHealth = true;
	bool m_bPersistSkill = true; //!< Includes experience
	bool m_bPersistPlayerIdentity = true; //!< Also turns choosing a face on or off
	bool m_bPersistPlayerEquipment = true;
	int m_iAutosaveSeconds = 60;
	float m_fSpawnRadius = 10;
	bool m_bExperience = true;
	float m_fExperiencePerKill = 10;
	float m_fExperiencePerCombatMinute = 2;
	float m_fExperienceFirstLevel = 100;
	float m_fExperienceSecondLevel = 300;
	int m_iExperienceMaxSkill = 80; //!< EAISkill.EXPERT
	float m_fExperiencePerPerceptionPercent = 10;
	int m_iExperienceMaxPerceptionBonus = 30;
	//! Local testing only: names are not verified, so anyone could take over another player's squad.
	bool m_bTestUseNameWithoutId = false;
}
