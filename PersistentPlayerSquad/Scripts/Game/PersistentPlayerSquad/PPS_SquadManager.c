enum PPS_ESessionState
{
	WAITING,	//!< Player is not ready yet: no character, no group or not the group leader
	RESTORING,	//!< Saved members are being spawned
	ACTIVE		//!< Squad is tracked and saved
}

//------------------------------------------------------------------------------------------------
class PPS_Member
{
	SCR_ChimeraCharacter m_Character;
	ref PPS_MemberData m_LastData; //!< Newest snapshot, used if the entity vanished during a disconnect
	bool m_bHiddenFromSaveGame;
}

//------------------------------------------------------------------------------------------------
//! One connected player and the AI that belong to them.
class PPS_Session
{
	int m_iPlayerId;
	string m_sPlayerUid;
	string m_sFaction;
	string m_sSquadName;	//!< Given by the player
	PPS_ESessionState m_eState = PPS_ESessionState.WAITING;
	ref array<ref PPS_Member> m_aMembers = {};
	ref array<ref PPS_MemberData> m_aPending = {};			//!< Still to be spawned
	ref array<ref PPS_MemberData> m_aUnavailable = {};		//!< Cannot be spawned now (missing mod, squad full), kept in the file
	ref PPS_MemberData m_SpawningData;
	SCR_ChimeraCharacter m_SpawningCharacter;
	bool m_bSpawningEquipped;	//!< Identity and equipment are restored, health is next
	float m_fNextSave;
	bool m_bDirty;
	bool m_bReadOnly;	//!< Save file is unreadable, do not overwrite it
	float m_fLastSave = -1;
}

//------------------------------------------------------------------------------------------------
//! Server only. Gives AI squad members an owner (the player who leads the group when they join), saves them
//! while the player is connected, removes them on disconnect and brings them back when the player returns.
class PPS_SquadManager
{
	protected static const int TICK_MS = 500;
	protected static const float MIN_SAVE_INTERVAL = 5;
	protected static const float MISSING_ID_WARNING_DELAY = 30;
	protected static const float WINDOW_UPDATE_INTERVAL = 2;

	protected ref PPS_Config m_Config;
	protected bool m_bCanSaveConfig;
	protected bool m_bConfigChanged;
	protected ref PPS_PlayerManager m_Players;
	protected ref map<int, ref PPS_Session> m_mSessions = new map<int, ref PPS_Session>();
	protected ref map<int, float> m_mMissingIdWarnings = new map<int, float>(); //!< Player id, time to log the warning (-1 = logged)
	protected ref map<int, ref array<string>> m_mSentMembers = new map<int, ref array<string>>(); //!< Player id, what their open window shows
	protected float m_fNextWindowUpdate;

	//------------------------------------------------------------------------------------------------
	void PPS_SquadManager()
	{
		m_Config = PPS_Storage.LoadConfig(m_bCanSaveConfig);
		m_Players = new PPS_PlayerManager(m_Config);
		if (m_Config.m_bEnabled)
			GetGame().GetCallqueue().CallLater(Tick, TICK_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	void ~PPS_SquadManager()
	{
		// No saving here: during world cleanup members are already gone and the file would lose them.
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Tick);
	}

	//------------------------------------------------------------------------------------------------
	//! \return The live settings, null if the addon is turned off
	PPS_Config GetConfig()
	{
		if (!m_Config.m_bEnabled)
			return null;

		return m_Config;
	}

	//------------------------------------------------------------------------------------------------
	PPS_PlayerManager GetPlayers()
	{
		return m_Players;
	}

	//------------------------------------------------------------------------------------------------
	//! A Game Master changed the live settings. Written to the file in the next tick, together with other changes.
	void OnSettingChanged(string name, string from, string to, int playerId)
	{
		PrintFormat("[PPS] %1 (player %2) changed setting '%3': %4 -> %5", GetGame().GetPlayerManager().GetPlayerName(playerId), playerId, name, from, to);
		m_bConfigChanged = true;

		m_Players.OnSettingChanged();

		// A shorter autosave interval starts now.
		foreach (int sessionPlayerId, PPS_Session session : m_mSessions)
		{
			session.m_fNextSave = Math.Min(session.m_fNextSave, GetTime() + m_Config.m_iAutosaveSeconds);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SaveChangedConfig()
	{
		if (!m_bConfigChanged)
			return;

		m_bConfigChanged = false;
		if (m_bCanSaveConfig)
			PPS_Storage.SaveConfig(m_Config);
		else
			Print("[PPS] Changed settings are only active until the server restarts, because config.json must not be overwritten.", LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! Must run before the game mode cleans up the player and their group.
	void OnPlayerDisconnected(int playerId)
	{
		m_mMissingIdWarnings.Remove(playerId);
		m_mSentMembers.Remove(playerId);
		m_Players.OnPlayerDisconnected(playerId);

		PPS_Session session = m_mSessions.Get(playerId);
		if (!session)
			return;

		CloseSquad(session);
		m_mSessions.Remove(playerId);
	}

	//------------------------------------------------------------------------------------------------
	protected void Tick()
	{
		SaveChangedConfig();

		array<int> playerIds = {};
		GetGame().GetPlayerManager().GetPlayers(playerIds);
		foreach (int playerId : playerIds)
		{
			UpdatePlayer(playerId);
		}

		if (GetTime() < m_fNextWindowUpdate)
			return;

		m_fNextWindowUpdate = GetTime() + WINDOW_UPDATE_INTERVAL;
		foreach (int playerId : playerIds)
		{
			UpdateWindow(playerId);
			m_Players.UpdateWindow(playerId);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A new window is empty, so everything has to be sent again.
	void OnWindowOpened(int playerId)
	{
		m_mSentMembers.Remove(playerId);
		UpdateWindow(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Sends the squad to a player who has the squad window open. Members only if something changed.
	protected void UpdateWindow(int playerId)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!controller || !controller.PPS_IsWindowOpen())
			return;

		PPS_Session session = m_mSessions.Get(playerId);
		if (!session)
		{
			controller.PPS_SendSquad(PPS_ESquadViewState.NO_PLAYER_ID, string.Empty, 0, -1);
			return;
		}

		array<string> members = GetMemberViews(session);
		int secondsSinceSave = -1;
		if (session.m_fLastSave >= 0)
			secondsSinceSave = GetTime() - session.m_fLastSave;

		controller.PPS_SendSquad(GetViewState(session), session.m_sSquadName, members.Count(), secondsSinceSave);

		array<string> sent = m_mSentMembers.Get(playerId);
		foreach (int i, string member : members)
		{
			if (!sent || i >= sent.Count() || sent[i] != member)
				controller.PPS_SendMember(i, member);
		}

		m_mSentMembers.Set(playerId, members);
	}

	//------------------------------------------------------------------------------------------------
	protected array<string> GetMemberViews(notnull PPS_Session session)
	{
		array<string> members = {};
		foreach (PPS_Member member : session.m_aMembers)
		{
			if (PPS_Character.IsAlive(member.m_Character))
				members.Insert(PPS_MemberView.ToJson(PPS_SquadView.BuildMember(member.m_Character, m_Config)));
		}

		return members;
	}

	//------------------------------------------------------------------------------------------------
	protected PPS_ESquadViewState GetViewState(notnull PPS_Session session)
	{
		switch (session.m_eState)
		{
			case PPS_ESessionState.WAITING:		return PPS_ESquadViewState.NOT_READY;
			case PPS_ESessionState.RESTORING:	return PPS_ESquadViewState.RESTORING;
		}

		return PPS_ESquadViewState.ACTIVE;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdatePlayer(int playerId)
	{
		PPS_Session session = m_mSessions.Get(playerId);
		if (!session)
		{
			const string uid = GetPlayerUid(playerId);
			if (uid.IsEmpty())
				return;

			m_mMissingIdWarnings.Remove(playerId);
			session = new PPS_Session();
			session.m_iPlayerId = playerId;
			session.m_sPlayerUid = uid;
			m_mSessions.Set(playerId, session);
		}

		m_Players.Update(playerId, session.m_sPlayerUid);

		SCR_GroupsManagerComponent groupsManager = SCR_GroupsManagerComponent.GetInstance();
		if (!groupsManager)
			return;

		SCR_AIGroup group = groupsManager.GetPlayerGroup(playerId);
		if (group && group.GetFaction())
		{
			// Each faction has its own squad.
			const string faction = group.GetFaction().GetFactionKey();
			if (session.m_sFaction != faction)
			{
				CloseSquad(session);
				session.m_sFaction = faction;
			}
		}

		if (session.m_eState == PPS_ESessionState.WAITING)
			TryOpenSquad(session, group);

		UpdateSquad(session, group);
	}

	//------------------------------------------------------------------------------------------------
	//! \return empty while the player has no usable id
	protected string GetPlayerUid(int playerId)
	{
		const UUID uid = SCR_PlayerIdentityUtils.GetPlayerIdentityId(playerId);
		if (!uid.IsNull())
			return uid;

		WarnMissingId(playerId);

		// Only once the id is overdue, so a late real id is never replaced by the name.
		const string name = GetGame().GetPlayerManager().GetPlayerName(playerId);
		if (!m_Config.m_bTestUseNameWithoutId || name.IsEmpty() || m_mMissingIdWarnings.Get(playerId) != -1)
			return string.Empty;

		// Hashed, a name can contain characters that are not allowed in file names.
		const string testUid = string.Format("test_%1", Math.AbsInt(name.Hash()));
		PrintFormat("[PPS] TEST MODE: squad of player %1 (%2) is stored by name as %3. Do not use this on a public server.", playerId, name, testUid, level: LogLevel.WARNING);
		return testUid;
	}

	//------------------------------------------------------------------------------------------------
	//! Authentication takes a moment after connecting, so this only logs once the id is overdue. Once per connection.
	protected void WarnMissingId(int playerId)
	{
		float warnAt;
		if (!m_mMissingIdWarnings.Find(playerId, warnAt))
		{
			m_mMissingIdWarnings.Set(playerId, GetTime() + MISSING_ID_WARNING_DELAY);
			return;
		}

		if (warnAt < 0 || GetTime() < warnAt)
			return;

		m_mMissingIdWarnings.Set(playerId, -1);
		PrintFormat("[PPS] Player %1 (%2) has no identity id, so their squad, face and loadout cannot be saved or restored. Is the server connected to the Bohemia backend?", playerId, GetGame().GetPlayerManager().GetPlayerName(playerId), level: LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	protected void TryOpenSquad(notnull PPS_Session session, SCR_AIGroup group)
	{
		if (!group || !group.IsPlayerLeader(session.m_iPlayerId) || !GetSpawnAnchor(session.m_iPlayerId))
			return;

		if (!group.GetSlave())
		{
			RequestSlaveGroup(session.m_iPlayerId, group);
			if (!group.GetSlave())
				return; // Game mode without AI commanding
		}

		OpenSquad(session);
	}

	//------------------------------------------------------------------------------------------------
	protected void OpenSquad(notnull PPS_Session session)
	{
		PPS_SquadData squad;
		session.m_bReadOnly = !PPS_Storage.LoadSquad(session.m_sPlayerUid, session.m_sFaction, squad);
		if (session.m_bReadOnly)
			PrintFormat("[PPS] Squad of player %1 will not be saved until its file is repaired or removed", session.m_iPlayerId, level: LogLevel.ERROR);

		session.m_eState = PPS_ESessionState.ACTIVE;
		session.m_fNextSave = GetTime() + m_Config.m_iAutosaveSeconds;
		if (!squad)
			return;

		session.m_sSquadName = squad.m_sName;
		if (squad.m_aMembers.IsEmpty())
			return;

		session.m_aPending = squad.m_aMembers;
		session.m_eState = PPS_ESessionState.RESTORING;
		PrintFormat("[PPS] Restoring %1 squad member(s) of player %2 (%3)", session.m_aPending.Count(), session.m_iPlayerId, session.m_sFaction);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateSquad(notnull PPS_Session session, SCR_AIGroup group)
	{
		if (session.m_eState == PPS_ESessionState.WAITING)
			return;

		SyncMembers(session, group);
		SyncSquadName(session, group);
		AddCombatTime(session);

		if (session.m_eState == PPS_ESessionState.RESTORING)
			ContinueRestore(session, group, GetSpawnAnchor(session.m_iPlayerId));

		const float now = GetTime();
		if (session.m_bDirty)
		{
			session.m_bDirty = false;
			session.m_fNextSave = Math.Min(session.m_fNextSave, now + MIN_SAVE_INTERVAL);
		}

		if (now >= session.m_fNextSave)
			Save(session);
	}

	//------------------------------------------------------------------------------------------------
	//! Takes over a name from the vanilla group menu, and names the group again when the player returns. Vanilla
	//! removes the name when the leader changes.
	protected void SyncSquadName(notnull PPS_Session session, SCR_AIGroup group)
	{
		if (!group || !group.IsPlayerLeader(session.m_iPlayerId))
			return;

		if (group.m_iPPS_NameAuthor == session.m_iPlayerId)
		{
			if (group.m_sPPS_Name == session.m_sSquadName)
				return;

			session.m_sSquadName = group.m_sPPS_Name;
			session.m_bDirty = true;
			return;
		}

		if (!session.m_sSquadName.IsEmpty() && group.m_sPPS_Name.IsEmpty())
			group.SetCustomName(session.m_sSquadName, session.m_iPlayerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Everything is sent by the client, so it can be anything.
	//! \param id See PPS_MemberView.m_iId, or PPS_Names.SQUAD_ID
	void Rename(int playerId, int id, string name)
	{
		PPS_Session session = m_mSessions.Get(playerId);
		if (!session || session.m_eState == PPS_ESessionState.WAITING)
			return;

		if (id == PPS_Names.SQUAD_ID)
			RenameSquad(session, name);
		else
			RenameMember(session, id, name);

		UpdateWindow(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! An empty name brings back the one from the game.
	protected void RenameSquad(notnull PPS_Session session, string name)
	{
		SCR_AIGroup group = GetGroup(session.m_iPlayerId);
		if (!group || !group.IsPlayerLeader(session.m_iPlayerId) || !PPS_Names.Clean(name))
			return;

		group.SetCustomName(name, session.m_iPlayerId);
		SyncSquadName(session, group);
	}

	//------------------------------------------------------------------------------------------------
	protected void RenameMember(notnull PPS_Session session, int id, string name)
	{
		foreach (PPS_Member member : session.m_aMembers)
		{
			if (!PPS_Character.IsAlive(member.m_Character) || PPS_SquadView.GetId(member.m_Character) != id)
				continue;

			PPS_IdentityData identity = PPS_Character.GetIdentity(member.m_Character);
			if (!PPS_Names.SetFullName(identity, name))
				return;

			PPS_Character.RestoreIdentity(member.m_Character, identity);
			session.m_bDirty = true;
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_AIGroup GetGroup(int playerId)
	{
		SCR_GroupsManagerComponent groupsManager = SCR_GroupsManagerComponent.GetInstance();
		if (!groupsManager)
			return null;

		return groupsManager.GetPlayerGroup(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Called once per tick
	protected void AddCombatTime(notnull PPS_Session session)
	{
		if (!m_Config.m_bExperience)
			return;

		const float amount = m_Config.m_fExperiencePerCombatMinute * TICK_MS / 60000;
		foreach (PPS_Member member : session.m_aMembers)
		{
			if (member.m_Character && PPS_Experience.IsInCombat(member.m_Character))
				PPS_Experience.Add(member.m_Character, amount, m_Config);
		}
	}

	//------------------------------------------------------------------------------------------------
	void OnCharacterKilled(notnull SCR_InstigatorContextData context)
	{
		if (!m_Config.m_bEnabled)
			return;

		m_Players.OnCharacterKilled(context.GetVictimEntity());
		if (!m_Config.m_bExperience || !PPS_Experience.IsEnemyKill(context))
			return;

		SCR_ChimeraCharacter killer = SCR_ChimeraCharacter.Cast(context.GetKillerEntity());
		if (!PPS_Character.IsAlive(killer) || !IsOwned(killer))
			return;

		killer.m_iPPS_Kills++;
		PPS_Experience.Add(killer, m_Config.m_fExperiencePerKill, m_Config);
	}

	//------------------------------------------------------------------------------------------------
	//! Drops dead and dismissed members and claims newly recruited ones.
	protected void SyncMembers(notnull PPS_Session session, SCR_AIGroup group)
	{
		for (int i = session.m_aMembers.Count() - 1; i >= 0; i--)
		{
			PPS_Member member = session.m_aMembers[i];
			const bool alive = PPS_Character.IsAlive(member.m_Character);
			if (alive && member.m_Character.IsRecruited())
			{
				if (!member.m_bHiddenFromSaveGame)
					member.m_bHiddenFromSaveGame = HideFromSaveGame(member.m_Character);

				continue;
			}

			if (alive && member.m_bHiddenFromSaveGame)
				PersistenceSystem.GetInstance().ReloadConfig(member.m_Character);

			session.m_aMembers.Remove(i);
			session.m_bDirty = true;
		}

		if (!group || !group.IsPlayerLeader(session.m_iPlayerId) || !group.GetSlave())
			return;

		array<SCR_ChimeraCharacter> characters = group.GetSlave().GetAIMembers();
		foreach (SCR_ChimeraCharacter character : characters)
		{
			if (!PPS_Character.IsAlive(character) || !character.IsRecruited() || IsOwned(character))
				continue;

			AddMember(session, character);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void AddMember(notnull PPS_Session session, notnull SCR_ChimeraCharacter character)
	{
		PPS_Member member = new PPS_Member();
		member.m_Character = character;
		member.m_bHiddenFromSaveGame = HideFromSaveGame(character);
		session.m_aMembers.Insert(member);
		session.m_bDirty = true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOwned(notnull SCR_ChimeraCharacter character)
	{
		foreach (int playerId, PPS_Session session : m_mSessions)
		{
			foreach (PPS_Member member : session.m_aMembers)
			{
				if (member.m_Character == character)
					return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! One step per tick, so a full squad does not spawn in a single frame.
	protected void ContinueRestore(notnull PPS_Session session, SCR_AIGroup group, IEntity anchor)
	{
		if (!group || !group.GetSlave() || !anchor)
			return;

		// Spawned last tick and initialized by now.
		if (session.m_SpawningData)
		{
			if (PPS_Character.IsAlive(session.m_SpawningCharacter))
			{
				if (!session.m_bSpawningEquipped)
				{
					PPS_Character.RestoreIdentityAndEquipment(session.m_SpawningCharacter, session.m_SpawningData, m_Config);
					session.m_bSpawningEquipped = true;
					return;
				}

				if (m_Config.m_bPersistHealth)
					PPS_Character.RestoreHealth(session.m_SpawningCharacter, session.m_SpawningData);

				AddToGroup(session.m_SpawningCharacter, group.GetSlave());
				if (m_Config.m_bPersistSkill)
					PPS_Character.RestoreSkill(session.m_SpawningCharacter, session.m_SpawningData);

				AddMember(session, session.m_SpawningCharacter);
			}
			else
			{
				session.m_aUnavailable.Insert(session.m_SpawningData);
			}

			session.m_SpawningData = null;
			session.m_SpawningCharacter = null;
		}

		if (session.m_aPending.IsEmpty())
		{
			session.m_eState = PPS_ESessionState.ACTIVE;
			PrintFormat("[PPS] Squad of player %1 restored: %2 member(s), %3 unavailable", session.m_iPlayerId, session.m_aMembers.Count(), session.m_aUnavailable.Count());
			return;
		}

		PPS_MemberData data = session.m_aPending[0];
		session.m_aPending.RemoveOrdered(0);

		SCR_CommandingManagerComponent commanding = SCR_CommandingManagerComponent.GetInstance();
		if (commanding && commanding.GetMaxAIPerGroup() != -1 && group.GetSlave().GetAIMembers().Count() >= commanding.GetMaxAIPerGroup())
		{
			session.m_aUnavailable.Insert(data);
			return;
		}

		SCR_ChimeraCharacter character = SpawnCharacter(data.m_sPrefab, anchor);
		if (!character)
		{
			PrintFormat("[PPS] Could not spawn %1, the member stays in the save file", data.m_sPrefab, level: LogLevel.WARNING);
			session.m_aUnavailable.Insert(data);
			return;
		}

		HideFromSaveGame(character);
		session.m_SpawningData = data;
		session.m_SpawningCharacter = character;
		session.m_bSpawningEquipped = false;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_ChimeraCharacter SpawnCharacter(ResourceName prefab, notnull IEntity anchor)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return null;

		const vector center = anchor.GetOrigin();
		vector position;
		if (!SCR_WorldTools.FindEmptyTerrainPosition(position, center, m_Config.m_fSpawnRadius) || Math.AbsFloat(position[1] - center[1]) > 4)
			position = center; // Upper floor, ship or no space: directly at the player

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = position;

		IEntity entity = GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params);
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(entity);
		if (entity && !character)
			SCR_EntityHelper.DeleteEntityAndChildren(entity);

		return character;
	}

	//------------------------------------------------------------------------------------------------
	//! Same steps as SCR_PlayerControllerGroupComponent.AddAIToSlaveGroup
	protected void AddToGroup(notnull SCR_ChimeraCharacter character, notnull SCR_AIGroup slaveGroup)
	{
		AIControlComponent control = AIControlComponent.Cast(character.FindComponent(AIControlComponent));
		if (control && !control.IsAIActivated())
			control.ActivateAI();

		if (!slaveGroup.IsAIActivated())
			slaveGroup.ActivateAI();

		slaveGroup.AddAgentFromControlledEntity(character);

		RplComponent groupRpl = RplComponent.Cast(slaveGroup.FindComponent(RplComponent));
		RplComponent characterRpl = character.GetRplComponent();
		if (groupRpl && characterRpl)
			SCR_GroupsManagerComponent.GetInstance().AskAddAiMemberToGroup(groupRpl.Id(), characterRpl.Id());
	}

	//------------------------------------------------------------------------------------------------
	protected void RequestSlaveGroup(int playerId, notnull SCR_AIGroup group)
	{
		PlayerController controller = GetGame().GetPlayerManager().GetPlayerController(playerId);
		RplComponent groupRpl = RplComponent.Cast(group.FindComponent(RplComponent));
		if (!controller || !groupRpl)
			return;

		SCR_PlayerControllerGroupComponent groupController = SCR_PlayerControllerGroupComponent.Cast(controller.FindComponent(SCR_PlayerControllerGroupComponent));
		if (groupController)
			groupController.RPC_AskCreateSlaveGroup(groupRpl.Id());
	}

	//------------------------------------------------------------------------------------------------
	//! \return The player's own living character, or null if members cannot be spawned next to it right now
	protected IEntity GetSpawnAnchor(int playerId)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!controller)
			return null;

		ChimeraCharacter character = ChimeraCharacter.Cast(controller.GetMainEntity());
		if (!PPS_Character.IsAlive(character) || character.IsInVehicle())
			return null;

		return character;
	}

	//------------------------------------------------------------------------------------------------
	//! The savegame would spawn the member again in addition to this addon. Vanilla uses the same switches
	//! to keep player characters from spawning on their own.
	//! \return True if done, false if the character is not tracked (yet)
	protected bool HideFromSaveGame(notnull IEntity character)
	{
		PersistenceSystem persistence = PersistenceSystem.GetInstance();
		if (!persistence || !persistence.IsTracked(character))
			return false;

		EntityPersistenceConfig config = EntityPersistenceConfig.Cast(persistence.GetConfig(character));
		if (!config)
			return false;

		config.m_bSelfSpawn = false;
		config.m_bStorageRoot = false;
		return persistence.SetConfig(character, config);
	}

	//------------------------------------------------------------------------------------------------
	protected void Save(notnull PPS_Session session)
	{
		session.m_fNextSave = GetTime() + m_Config.m_iAutosaveSeconds;
		if (session.m_eState == PPS_ESessionState.WAITING || session.m_bReadOnly)
			return;

		PPS_SquadData squad = new PPS_SquadData();
		squad.m_sPlayerId = session.m_sPlayerUid;
		squad.m_sFaction = session.m_sFaction;
		squad.m_sName = session.m_sSquadName;

		foreach (PPS_Member member : session.m_aMembers)
		{
			// The entity can vanish between two ticks when the server shuts down.
			if (member.m_Character)
			{
				if (!PPS_Character.IsAlive(member.m_Character))
					continue;

				member.m_LastData = PPS_Character.Capture(member.m_Character);
			}

			if (member.m_LastData)
				squad.m_aMembers.Insert(member.m_LastData);
		}

		if (session.m_SpawningData)
			squad.m_aMembers.Insert(session.m_SpawningData);

		foreach (PPS_MemberData pending : session.m_aPending)
		{
			squad.m_aMembers.Insert(pending);
		}

		foreach (PPS_MemberData unavailable : session.m_aUnavailable)
		{
			squad.m_aMembers.Insert(unavailable);
		}

		if (PPS_Storage.SaveSquad(squad))
			session.m_fLastSave = GetTime();
	}

	//------------------------------------------------------------------------------------------------
	//! Saves the squad, removes it from the world and resets the session.
	protected void CloseSquad(notnull PPS_Session session)
	{
		Save(session);

		if (!session.m_bReadOnly)
		{
			foreach (PPS_Member member : session.m_aMembers)
			{
				if (PPS_Character.IsAlive(member.m_Character))
					SCR_EntityHelper.DeleteEntityAndChildren(member.m_Character);
			}
		}

		if (session.m_SpawningCharacter)
			SCR_EntityHelper.DeleteEntityAndChildren(session.m_SpawningCharacter);

		session.m_sSquadName = string.Empty;
		session.m_aMembers.Clear();
		session.m_aPending = {};
		session.m_aUnavailable.Clear();
		session.m_SpawningData = null;
		session.m_SpawningCharacter = null;
		session.m_bDirty = false;
		session.m_bReadOnly = false;
		session.m_fLastSave = -1;
		session.m_eState = PPS_ESessionState.WAITING;
	}

	//------------------------------------------------------------------------------------------------
	protected float GetTime()
	{
		return System.GetTickCount() * 0.001;
	}
}
