modded class SCR_MissionHeaderCampaign
{
	[Attribute("0", UIWidgets.CheckBox, "OPFOR holds all bases and is led by an AI commander. Players can only join BLUFOR.", category: "Conflict PvE")]
	bool m_bPCC_Enabled;
}

//------------------------------------------------------------------------------------------------
//! Settings in config.json, also editable in the game. See PCC_Attributes.c and Configs/Editor/AttributeLists/Edit.conf.
class PCC_Config
{
	static const float SPAWN_RANGE_MIN = 100;		//!< Smallest difference between both spawn distances [m]

	int m_iVersion = 1;
	float m_fSpawnDistanceMin = 300;				//!< [m]
	float m_fSpawnDistanceMax = 800;				//!< [m]
	float m_fCounterattackMinutes = 8;
	float m_fReinforceMinutes = 3;					//!< For each base
	float m_fManpowerStart = 12;					//!< In soldiers, like all manpower
	float m_fManpowerMax = 30;
	float m_fManpowerPerMinute = 1;
	float m_fManpowerPerMinuteAndPlayer = 0.6;
	float m_fManpowerMinPercent = 25;				//!< Income left when OPFOR has lost all bases, 100 = bases do not matter
	int m_iSoldiersMax = 18;						//!< Soldiers under direct command at the same time
	int m_iSoldiersMaxPerPlayer = 6;
	bool m_bShowDebugMarker = false;				//!< Squads and their waypoints on the map of all players, see PCC_DebugMarkers

	//------------------------------------------------------------------------------------------------
	float GetSpawnDistanceMax()
	{
		return Math.Max(m_fSpawnDistanceMax, m_fSpawnDistanceMin + SPAWN_RANGE_MIN);
	}

	//------------------------------------------------------------------------------------------------
	//! Soldiers further from all players than this are removed
	float GetDespawnDistance()
	{
		return GetSpawnDistanceMax() + 200;
	}

	//------------------------------------------------------------------------------------------------
	//! For values that somebody typed into the file
	void Validate()
	{
		m_fSpawnDistanceMin = Math.Max(50, m_fSpawnDistanceMin);
		m_fSpawnDistanceMax = GetSpawnDistanceMax();
		m_fCounterattackMinutes = Math.Max(0.5, m_fCounterattackMinutes);
		m_fReinforceMinutes = Math.Max(0.5, m_fReinforceMinutes);
		m_fManpowerStart = Math.Max(0, m_fManpowerStart);
		m_fManpowerMax = Math.Max(0, m_fManpowerMax);
		m_fManpowerPerMinute = Math.Max(0, m_fManpowerPerMinute);
		m_fManpowerPerMinuteAndPlayer = Math.Max(0, m_fManpowerPerMinuteAndPlayer);
		m_fManpowerMinPercent = Math.Clamp(m_fManpowerMinPercent, 0, 100);
		m_iSoldiersMax = Math.Max(0, m_iSoldiersMax);
		m_iSoldiersMaxPerPlayer = Math.Max(0, m_iSoldiersMaxPerPlayer);
	}
}

//------------------------------------------------------------------------------------------------
//! Fixed values, the loaded settings and the check whether this addon is used in the running scenario
class PCC_Settings
{
	static const float SQUAD_TICK = 5;				//!< [s]
	static const float THINK_INTERVAL = 30;			//!< [s]
	static const float SIGHT_DISTANCE = 2000;		//!< Nobody recognises a soldier further away than this [m]
	static const float VIRTUAL_SPEED = 1.6;			//!< [m/s]
	static const float ARRIVAL_DISTANCE = 60;		//!< [m]
	static const float TAKEOVER_TIME = 60;			//!< Time a squad needs to take a base without a fight [s]
	static const int ATTACK_SQUADS_MAX = 4;			//!< Even after many failures
	static const int SQUAD_SIZE = 6;				//!< Largest squad, for saving up manpower
	static const float FAILURE_PENALTY = 35;		//!< Value a base loses with each failed attack, a control point is worth 60
	static const float FAILURE_MEMORY = 2.5;		//!< The penalty fades within this many counterattack intervals

	protected static const string ROOT = "$profile:ConflictCommander";
	protected static const string CONFIG = ROOT + "/config.json";

	protected static ref PCC_Config s_Config;
	protected static bool s_bCanSave;

	//------------------------------------------------------------------------------------------------
	//! Scenarios without the switch in the mission header stay vanilla, even with this addon loaded.
	//! -pccEnable turns it on for tests that load a world directly, without a mission header.
	static bool IsActive()
	{
		SCR_MissionHeaderCampaign header = SCR_MissionHeaderCampaign.Cast(GetGame().GetMissionHeader());
		if (header && header.m_bPCC_Enabled)
			return true;

		return System.IsCLIParam("pccEnable");
	}

	//------------------------------------------------------------------------------------------------
	//! Server only
	static PCC_Config Get()
	{
		if (!s_Config)
			Load();

		return s_Config;
	}

	//------------------------------------------------------------------------------------------------
	static void Load()
	{
		s_Config = new PCC_Config();
		s_bCanSave = true;
		if (!FileIO.FileExists(CONFIG))
		{
			Save();
			return;
		}

		JsonLoadContext context = new JsonLoadContext();
		context.EnableTypeDiscriminator(false);
		PCC_Config loaded;
		if (!context.LoadFromFile(CONFIG) || !context.ReadValue("config", loaded) || !loaded)
		{
			// Leave the broken file alone so the admin can fix the typo.
			Print("[PCC] Could not read " + CONFIG + ", using default settings.", LogLevel.ERROR);
			s_bCanSave = false;
			return;
		}

		loaded.Validate();
		s_Config = loaded;
	}

	//------------------------------------------------------------------------------------------------
	static void Save()
	{
		if (!s_bCanSave)
		{
			Print("[PCC] Changed settings are only active until the server restarts, because config.json must not be overwritten.", LogLevel.WARNING);
			return;
		}

		FileIO.MakeDirectory(ROOT);
		JsonSaveContext context = new JsonSaveContext();
		context.EnableTypeDiscriminator(false);
		if (!context.WriteValue("config", s_Config) || !context.SaveToFile(CONFIG))
			Print("[PCC] Could not write " + CONFIG, LogLevel.ERROR);
	}
}
