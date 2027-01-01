//! Reads and writes the json files in the server profile.
class PPS_Storage
{
	protected static const string ROOT = "$profile:PersistentPlayerSquad";
	protected static const string SQUADS = ROOT + "/squads";
	protected static const string PLAYERS = ROOT + "/players";
	protected static const string CONFIG = ROOT + "/config.json";

	//------------------------------------------------------------------------------------------------
	//! \param[out] canSave False if the file must not be overwritten
	static PPS_Config LoadConfig(out bool canSave)
	{
		FileIO.MakeDirectory(ROOT);
		FileIO.MakeDirectory(SQUADS);
		FileIO.MakeDirectory(PLAYERS);

		canSave = true;
		PPS_Config config = new PPS_Config();
		if (!FileIO.FileExists(CONFIG))
		{
			config.m_iVersion = PPS_Config.VERSION;
			SaveConfig(config);
			return config;
		}

		JsonLoadContext load = new JsonLoadContext();
		load.EnableTypeDiscriminator(false);
		PPS_Config loaded;
		if (!load.LoadFromFile(CONFIG) || !load.ReadValue("config", loaded) || !loaded)
		{
			// Leave the broken file alone so the admin can fix the typo.
			Print("[PPS] Could not read " + CONFIG + ", using default settings.", LogLevel.ERROR);
			canSave = false;
			return config;
		}

		loaded.m_iAutosaveSeconds = Math.Max(5, loaded.m_iAutosaveSeconds);
		loaded.m_fSpawnRadius = Math.Max(2, loaded.m_fSpawnRadius);

		if (loaded.m_iVersion > PPS_Config.VERSION)
		{
			Print("[PPS] " + CONFIG + " was written by a newer version of the addon and will not be changed.", LogLevel.WARNING);
			canSave = false;
		}
		else if (loaded.m_iVersion < PPS_Config.VERSION)
		{
			canSave = UpdateConfig(loaded);
		}

		return loaded;
	}

	//------------------------------------------------------------------------------------------------
	//! Brings the file of an older addon version up to date. Settings that were missing already have their default.
	//! \return False if there is no backup, the old file is kept then
	protected static bool UpdateConfig(notnull PPS_Config config)
	{
		const int oldVersion = Math.Max(1, config.m_iVersion);
		const string backup = CONFIG + ".bak.json";
		if (!FileIO.CopyFile(CONFIG, backup))
		{
			Print("[PPS] Could not back up " + CONFIG + ", it was not updated.", LogLevel.ERROR);
			return false;
		}

		// Conversions of renamed or changed settings go here: if (oldVersion < 3) ...

		config.m_iVersion = PPS_Config.VERSION;
		if (SaveConfig(config))
			PrintFormat("[PPS] Updated %1 from version %2 to %3, the previous file is %4", CONFIG, oldVersion, PPS_Config.VERSION, backup);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	static bool SaveConfig(notnull PPS_Config config)
	{
		const string tempPath = CONFIG + ".tmp.json";
		JsonSaveContext save = new JsonSaveContext();
		save.EnableTypeDiscriminator(false);
		if (!save.WriteValue("config", config) || !save.SaveToFile(tempPath) || !FileIO.CopyFile(tempPath, CONFIG))
		{
			Print("[PPS] Could not write " + CONFIG, LogLevel.ERROR);
			return false;
		}

		FileIO.DeleteFile(tempPath);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetSquadPath(string playerUid, string faction)
	{
		return string.Format("%1/%2_%3.json", SQUADS, playerUid, faction);
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetPlayerPath(string playerUid, string faction)
	{
		return string.Format("%1/%2_%3.json", PLAYERS, playerUid, faction);
	}

	//------------------------------------------------------------------------------------------------
	static bool SaveSquad(notnull PPS_SquadData squad)
	{
		JsonSaveContext context = new JsonSaveContext();
		context.EnableTypeDiscriminator(false);
		return context.WriteValue("squad", squad) && WriteFile(context, GetSquadPath(squad.m_sPlayerId, squad.m_sFaction));
	}

	//------------------------------------------------------------------------------------------------
	static bool SavePlayer(notnull PPS_PlayerData player)
	{
		JsonSaveContext context = new JsonSaveContext();
		context.EnableTypeDiscriminator(false);
		return context.WriteValue("player", player) && WriteFile(context, GetPlayerPath(player.m_sPlayerId, player.m_sFaction));
	}

	//------------------------------------------------------------------------------------------------
	//! Writes to a temporary file first and keeps the previous save as .bak.json
	protected static bool WriteFile(notnull JsonSaveContext context, string path)
	{
		const string tempPath = path + ".tmp.json";
		if (!context.SaveToFile(tempPath))
		{
			Print("[PPS] Failed to write " + tempPath, LogLevel.ERROR);
			return false;
		}

		if (FileIO.FileExists(path))
			FileIO.CopyFile(path, path + ".bak.json");

		if (!FileIO.CopyFile(tempPath, path))
		{
			Print("[PPS] Failed to write " + path, LogLevel.ERROR);
			return false;
		}

		FileIO.DeleteFile(tempPath);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \param[out] squad Null when the player has no saved squad
	//! \return False if there is a save but it is unreadable
	static bool LoadSquad(string playerUid, string faction, out PPS_SquadData squad)
	{
		squad = null;
		const string path = GetSquadPath(playerUid, faction);
		if (!FileIO.FileExists(path))
			return true;

		squad = ReadSquad(path);
		if (squad)
			return true;

		Print("[PPS] Unreadable squad file " + path + ", trying the backup.", LogLevel.ERROR);
		FileIO.CopyFile(path, path + ".corrupt.json");
		squad = ReadSquad(path + ".bak.json");
		return squad != null;
	}

	//------------------------------------------------------------------------------------------------
	protected static PPS_SquadData ReadSquad(string path)
	{
		if (!FileIO.FileExists(path))
			return null;

		JsonLoadContext context = new JsonLoadContext();
		context.EnableTypeDiscriminator(false);
		PPS_SquadData squad;
		if (!context.LoadFromFile(path) || !context.ReadValue("squad", squad) || !squad || !squad.m_aMembers)
			return null;

		if (squad.m_iVersion > PPS_SquadData.VERSION)
		{
			Print("[PPS] " + path + " was written by a newer version of the addon.", LogLevel.ERROR);
			return null;
		}

		return squad;
	}

	//------------------------------------------------------------------------------------------------
	//! \param[out] player Null when nothing is saved for the player
	//! \return False if there is a save but it is unreadable
	static bool LoadPlayer(string playerUid, string faction, out PPS_PlayerData player)
	{
		player = null;
		const string path = GetPlayerPath(playerUid, faction);
		if (!FileIO.FileExists(path))
			return true;

		player = ReadPlayer(path);
		if (player)
			return true;

		Print("[PPS] Unreadable player file " + path + ", trying the backup.", LogLevel.ERROR);
		FileIO.CopyFile(path, path + ".corrupt.json");
		player = ReadPlayer(path + ".bak.json");
		return player != null;
	}

	//------------------------------------------------------------------------------------------------
	protected static PPS_PlayerData ReadPlayer(string path)
	{
		if (!FileIO.FileExists(path))
			return null;

		JsonLoadContext context = new JsonLoadContext();
		context.EnableTypeDiscriminator(false);
		PPS_PlayerData player;
		if (!context.LoadFromFile(path) || !context.ReadValue("player", player) || !player || !player.m_Identity || !player.m_aEquipment)
			return null;

		if (player.m_iVersion > PPS_PlayerData.VERSION)
		{
			Print("[PPS] " + path + " was written by a newer version of the addon.", LogLevel.ERROR);
			return null;
		}

		return player;
	}
}
