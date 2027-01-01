//! Key bindings of the two windows and the messages between the server and the owning player.
modded class SCR_PlayerController
{
	protected static const string PPS_TOGGLE_ACTION = "PPS_ToggleSquadWindow";
	protected static const string PPS_TOGGLE_PLAYER_ACTION = "PPS_TogglePlayerWindow";
	protected static const string PPS_RENAME_ACTION = "PPS_RenameSquad";
	protected static const int PPS_KEY_DELAY_MS = 50;

	protected bool m_bPPS_WindowOpen;				//!< Server: the player wants updates
	protected ref PPS_SquadWindow m_PPS_Window;		//!< Owner only
	protected bool m_bPPS_PlayerWindowOpen;			//!< Server: the player wants updates
	protected int m_iPPS_PlayerKeyTime;				//!< Owner only
	protected ref SCR_ScriptProfanityFilterRequestCallback m_PPS_NameFilter;	//!< Owner only
	protected ref array<int> m_aPPS_RenamedIds;		//!< Owner only, waiting for the filter

	//------------------------------------------------------------------------------------------------
	void ~SCR_PlayerController()
	{
		if (GetGame() && GetGame().GetInputManager())
		{
			GetGame().GetInputManager().RemoveActionListener(PPS_TOGGLE_ACTION, EActionTrigger.DOWN, PPS_OnToggleKey);
			GetGame().GetInputManager().RemoveActionListener(PPS_TOGGLE_PLAYER_ACTION, EActionTrigger.DOWN, PPS_OnTogglePlayerKey);
			GetGame().GetInputManager().RemoveActionListener(PPS_RENAME_ACTION, EActionTrigger.DOWN, PPS_StartRenaming);
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void UpdateLocalPlayerController()
	{
		super.UpdateLocalPlayerController();

		if (!m_bIsLocalPlayerController || !GetGame().GetInputManager())
			return;

		GetGame().GetInputManager().AddActionListener(PPS_TOGGLE_ACTION, EActionTrigger.DOWN, PPS_OnToggleKey);
		GetGame().GetInputManager().AddActionListener(PPS_TOGGLE_PLAYER_ACTION, EActionTrigger.DOWN, PPS_OnTogglePlayerKey);
		GetGame().GetInputManager().AddActionListener(PPS_RENAME_ACTION, EActionTrigger.DOWN, PPS_StartRenaming);
	}

	//------------------------------------------------------------------------------------------------
	//! Shift+F11 also counts as F11, so this waits to see if the other action follows.
	protected void PPS_OnToggleKey()
	{
		GetGame().GetCallqueue().CallLater(PPS_ToggleWindowByKey, PPS_KEY_DELAY_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void PPS_ToggleWindowByKey()
	{
		if (System.GetTickCount(m_iPPS_PlayerKeyTime) > PPS_KEY_DELAY_MS * 4)
			PPS_ToggleWindow();
	}

	//------------------------------------------------------------------------------------------------
	protected void PPS_OnTogglePlayerKey()
	{
		m_iPPS_PlayerKeyTime = System.GetTickCount();
		PPS_TogglePlayerWindow();
	}

	//------------------------------------------------------------------------------------------------
	void PPS_TogglePlayerWindow()
	{
		MenuManager menuManager = GetGame().GetMenuManager();
		MenuBase menu = menuManager.FindMenuByPreset(ChimeraMenuPreset.PPS_PlayerMenu);
		if (menu)
			menu.Close();
		else if (!menuManager.IsAnyMenuOpen())
			menuManager.OpenMenu(ChimeraMenuPreset.PPS_PlayerMenu);
	}

	//------------------------------------------------------------------------------------------------
	void PPS_ToggleWindow()
	{
		if (PPS_GetSquadMenu())
			PPS_GetSquadMenu().CloseCompletely();
		else
			PPS_ShowWindow(m_PPS_Window == null);
	}

	//------------------------------------------------------------------------------------------------
	void PPS_ShowWindow(bool show)
	{
		if (show)
			m_PPS_Window = new PPS_SquadWindow();
		else
			m_PPS_Window = null;

		PPS_SetWindowOpen(show);
	}

	//------------------------------------------------------------------------------------------------
	//! Turns the open squad window into a menu with input fields for the names.
	void PPS_StartRenaming()
	{
		if (!m_PPS_Window || GetGame().GetMenuManager().IsAnyMenuOpen())
			return;

		m_PPS_Window = null;
		GetGame().GetMenuManager().OpenMenu(ChimeraMenuPreset.PPS_SquadMenu);
	}

	//------------------------------------------------------------------------------------------------
	protected PPS_SquadMenu PPS_GetSquadMenu()
	{
		return PPS_SquadMenu.Cast(GetGame().GetMenuManager().FindMenuByPreset(ChimeraMenuPreset.PPS_SquadMenu));
	}

	//------------------------------------------------------------------------------------------------
	//! \return The normal squad window or the one for renaming
	protected PPS_SquadWindow PPS_GetWindow()
	{
		if (PPS_GetSquadMenu())
			return PPS_GetSquadMenu().GetWindow();

		return m_PPS_Window;
	}

	//------------------------------------------------------------------------------------------------
	void PPS_SetWindowOpen(bool open)
	{
		Rpc(PPS_RpcAsk_SetWindowOpen, open);
	}

	//------------------------------------------------------------------------------------------------
	//! Other players see the names, so they go through the profanity filter of the platform first.
	//! \param ids See PPS_MemberView.m_iId, or PPS_Names.SQUAD_ID
	void PPS_AskRename(notnull array<int> ids, notnull array<string> names)
	{
		m_aPPS_RenamedIds = ids;
		m_PPS_NameFilter = new SCR_ScriptProfanityFilterRequestCallback();
		m_PPS_NameFilter.m_OnResult.Insert(PPS_OnNamesFiltered);
		if (!GetGame().GetPlatformService().FilterProfanityAsync(names, m_PPS_NameFilter))
			PPS_OnNamesFiltered(names);
	}

	//------------------------------------------------------------------------------------------------
	protected void PPS_OnNamesFiltered(array<string> names)
	{
		foreach (int i, string name : names)
		{
			if (m_aPPS_RenamedIds.IsIndexValid(i))
				Rpc(PPS_RpcAsk_Rename, m_aPPS_RenamedIds[i], name);
		}
	}

	//------------------------------------------------------------------------------------------------
	bool PPS_IsWindowOpen()
	{
		return m_bPPS_WindowOpen;
	}

	//------------------------------------------------------------------------------------------------
	void PPS_SetPlayerWindowOpen(bool open)
	{
		Rpc(PPS_RpcAsk_SetPlayerWindowOpen, open);
	}

	//------------------------------------------------------------------------------------------------
	bool PPS_IsPlayerWindowOpen()
	{
		return m_bPPS_PlayerWindowOpen;
	}

	//------------------------------------------------------------------------------------------------
	//! See PPS_PlayerManager.SetIdentity
	void PPS_AskSetIdentity(ResourceName head, int paint, int voiceId, int pitch)
	{
		Rpc(PPS_RpcAsk_SetIdentity, head, paint, voiceId, pitch);
	}

	//------------------------------------------------------------------------------------------------
	//! \param state PPS_EPlayerView flags
	//! \param secondsSinceSave -1 = not saved yet
	void PPS_SendPlayer(int state, int secondsSinceSave)
	{
		Rpc(PPS_RpcDo_UpdatePlayer, state, secondsSinceSave);
	}

	//------------------------------------------------------------------------------------------------
	//! What the server has for the player. Parameters like PPS_PlayerManager.SetIdentity
	void PPS_SendPlayerIdentity(ResourceName head, int paint, int voiceId, int pitch)
	{
		Rpc(PPS_RpcDo_UpdatePlayerIdentity, head, paint, voiceId, pitch);
	}

	//------------------------------------------------------------------------------------------------
	void PPS_SendLoadout(string json)
	{
		Rpc(PPS_RpcDo_UpdateLoadout, json);
	}

	//------------------------------------------------------------------------------------------------
	//! \param secondsSinceSave -1 = not saved yet
	void PPS_SendSquad(PPS_ESquadViewState state, string squadName, int memberCount, int secondsSinceSave)
	{
		Rpc(PPS_RpcDo_UpdateSquad, state, squadName, memberCount, secondsSinceSave);
	}

	//------------------------------------------------------------------------------------------------
	void PPS_SendMember(int index, string json)
	{
		Rpc(PPS_RpcDo_UpdateMember, index, json);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void PPS_RpcAsk_SetWindowOpen(bool open)
	{
		m_bPPS_WindowOpen = open;

		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (open && gameMode)
			gameMode.PPS_OnWindowOpened(GetPlayerId());
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void PPS_RpcAsk_Rename(int id, string name)
	{
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (gameMode)
			gameMode.PPS_Rename(GetPlayerId(), id, name);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void PPS_RpcAsk_SetPlayerWindowOpen(bool open)
	{
		m_bPPS_PlayerWindowOpen = open;

		PPS_PlayerManager players = PPS_GetPlayers();
		if (open && players)
			players.OnWindowOpened(GetPlayerId());
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void PPS_RpcAsk_SetIdentity(ResourceName head, int paint, int voiceId, int pitch)
	{
		PPS_PlayerManager players = PPS_GetPlayers();
		if (players)
			players.SetIdentity(GetPlayerId(), head, paint, voiceId, pitch);
	}

	//------------------------------------------------------------------------------------------------
	protected PPS_PlayerManager PPS_GetPlayers()
	{
		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(GetGame().GetGameMode());
		if (!gameMode)
			return null;

		return gameMode.PPS_GetPlayers();
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void PPS_RpcDo_UpdatePlayerIdentity(ResourceName head, int paint, int voiceId, int pitch)
	{
		PPS_PlayerMenu menu = PPS_PlayerMenu.Cast(GetGame().GetMenuManager().FindMenuByPreset(ChimeraMenuPreset.PPS_PlayerMenu));
		if (menu)
			menu.UpdateIdentity(head, paint, voiceId, pitch);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void PPS_RpcDo_UpdatePlayer(int state, int secondsSinceSave)
	{
		PPS_PlayerMenu menu = PPS_PlayerMenu.Cast(GetGame().GetMenuManager().FindMenuByPreset(ChimeraMenuPreset.PPS_PlayerMenu));
		if (menu)
			menu.UpdatePlayer(state, secondsSinceSave);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void PPS_RpcDo_UpdateLoadout(string json)
	{
		PPS_PlayerMenu menu = PPS_PlayerMenu.Cast(GetGame().GetMenuManager().FindMenuByPreset(ChimeraMenuPreset.PPS_PlayerMenu));
		PPS_MemberView loadout = PPS_MemberView.FromJson(json);
		if (menu && loadout)
			menu.UpdateLoadout(loadout);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void PPS_RpcDo_UpdateSquad(PPS_ESquadViewState state, string squadName, int memberCount, int secondsSinceSave)
	{
		if (PPS_GetWindow())
			PPS_GetWindow().UpdateSquad(state, squadName, memberCount, secondsSinceSave);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void PPS_RpcDo_UpdateMember(int index, string json)
	{
		if (!PPS_GetWindow())
			return;

		PPS_MemberView member = PPS_MemberView.FromJson(json);
		if (!member)
		{
			PrintFormat("[PPS] Unreadable data of squad member %1, %2 characters", index, json.Length(), level: LogLevel.WARNING);
			return;
		}

		PPS_GetWindow().UpdateMember(index, member);
	}
}
