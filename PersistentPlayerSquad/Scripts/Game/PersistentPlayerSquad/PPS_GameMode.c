//! Entry point. Works in every scenario based on SCR_BaseGameMode, no scenario edits needed.
modded class SCR_BaseGameMode
{
	protected ref PPS_SquadManager m_PPS_SquadManager;

	//------------------------------------------------------------------------------------------------
	override protected void OnGameStart()
	{
		super.OnGameStart();

		if (!Replication.IsServer() || !GetGame().InPlayMode())
			return;

		m_PPS_SquadManager = new PPS_SquadManager();
		GetOnControllableDestroyed().Insert(PPS_OnControllableDestroyed);
	}

	//------------------------------------------------------------------------------------------------
	protected void PPS_OnControllableDestroyed(notnull SCR_InstigatorContextData context)
	{
		if (m_PPS_SquadManager)
			m_PPS_SquadManager.OnCharacterKilled(context);
	}

	//------------------------------------------------------------------------------------------------
	//! \return Null on clients and if the addon is turned off
	PPS_Config PPS_GetConfig()
	{
		if (!m_PPS_SquadManager)
			return null;

		return m_PPS_SquadManager.GetConfig();
	}

	//------------------------------------------------------------------------------------------------
	void PPS_OnSettingChanged(string name, string from, string to, int playerId)
	{
		if (m_PPS_SquadManager)
			m_PPS_SquadManager.OnSettingChanged(name, from, to, playerId);
	}

	//------------------------------------------------------------------------------------------------
	void PPS_OnWindowOpened(int playerId)
	{
		if (m_PPS_SquadManager)
			m_PPS_SquadManager.OnWindowOpened(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! \param id See PPS_MemberView.m_iId, or PPS_Names.SQUAD_ID
	void PPS_Rename(int playerId, int id, string name)
	{
		if (m_PPS_SquadManager)
			m_PPS_SquadManager.Rename(playerId, id, name);
	}

	//------------------------------------------------------------------------------------------------
	//! \return Null on clients
	PPS_PlayerManager PPS_GetPlayers()
	{
		if (!m_PPS_SquadManager)
			return null;

		return m_PPS_SquadManager.GetPlayers();
	}

	//------------------------------------------------------------------------------------------------
	override void OnPlayerSpawnFinalize_S(SCR_SpawnRequestComponent requestComponent, SCR_SpawnHandlerComponent handlerComponent, SCR_SpawnData data, IEntity entity)
	{
		super.OnPlayerSpawnFinalize_S(requestComponent, handlerComponent, data, entity);

		// Vanilla hands over characters that already exist this way, for example from a savegame.
		if (m_PPS_SquadManager && !SCR_PossessSpawnData.Cast(data))
			m_PPS_SquadManager.GetPlayers().OnPlayerSpawned(requestComponent.GetPlayerId(), entity);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPlayerDisconnected(int playerId, KickCauseCode cause, int timeout)
	{
		// Before super, which may delete the player's group.
		if (m_PPS_SquadManager)
			m_PPS_SquadManager.OnPlayerDisconnected(playerId);

		super.OnPlayerDisconnected(playerId, cause, timeout);
	}
}
