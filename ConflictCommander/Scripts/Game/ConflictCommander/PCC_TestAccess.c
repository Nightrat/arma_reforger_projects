//! For test servers only, without the start parameters nothing changes:
//! -pccPassword <text>     Players whose game was not started with the same parameter are kicked. A server without Bohemia's
//!                         backend has no password of its own. It is sent unencrypted and appears in the logs.
//! -pccGameMaster          Everyone who joins, with the right password, gets the Game Master rights of an admin.
//!                         Other admin rights are not included.
//! -pccAutosave <minutes>  Saves more often than the game does by itself, a server without a config file has no setting for it.
modded class SCR_GameModeCampaign
{
	protected static const int PCC_PASSWORD_SECONDS = 20;

	//------------------------------------------------------------------------------------------------
	override protected void OnStarted()
	{
		super.OnStarted();

		string minutes;
		if (IsMaster() && System.GetCLIParam("pccAutosave", minutes) && minutes.ToFloat() > 0)
			GetGame().GetCallqueue().CallLater(PCC_Autosave, minutes.ToFloat() * 60000, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void PCC_Autosave()
	{
		SaveGameManager manager = GetGame().GetSaveGameManager();
		const bool isTest = System.IsCLIParam("pccSelfTest");
		if (!manager || !manager.IsSavingAllowed() || manager.IsBusy() || (!isTest && GetGame().GetPlayerManager().GetPlayerCount() == 0))
			return;

		manager.RequestSavePoint(ESaveGameType.AUTO);
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnPlayerRegistered(int playerId)
	{
		super.OnPlayerRegistered(playerId);

		if (IsMaster())
			PCC_CheckPassword(playerId, PCC_PASSWORD_SECONDS);
	}

	//------------------------------------------------------------------------------------------------
	//! Waits for the password, it can arrive shortly after the player
	protected void PCC_CheckPassword(int playerId, int secondsLeft)
	{
		if (System.IsCLIParam("pccPassword"))
		{
			PlayerController controller = GetGame().GetPlayerManager().GetPlayerController(playerId);
			if (!controller)
				return;

			SCR_PlayerControllerGroupComponent component = SCR_PlayerControllerGroupComponent.Cast(controller.FindComponent(SCR_PlayerControllerGroupComponent));
			if (!component || !component.PCC_HasPassword())
			{
				if (secondsLeft > 0)
				{
					GetGame().GetCallqueue().CallLater(PCC_CheckPassword, 1000, false, playerId, secondsLeft - 1);
					return;
				}

				PCC_Commander.Log(string.Format("Player %1 (%2) has no or a wrong password and is kicked", playerId, GetGame().GetPlayerManager().GetPlayerName(playerId)));
				GetGame().GetPlayerManager().KickPlayer(playerId, PlayerManagerKickReason.KICK);
				return;
			}

			PCC_Commander.Log(string.Format("Player %1 has the right password", playerId));
		}

		if (System.IsCLIParam("pccGameMaster"))
			PCC_GiveGameMaster(playerId);
	}

	//------------------------------------------------------------------------------------------------
	protected void PCC_GiveGameMaster(int playerId)
	{
		SCR_EditorManagerCore core = SCR_EditorManagerCore.Cast(SCR_EditorManagerCore.GetInstance(SCR_EditorManagerCore));
		if (!core)
			return;

		SCR_EditorManagerEntity manager = core.GetEditorManager(playerId);
		if (!manager)
			return;

		// BASE like a vote for Game Master. ROLE is reset whenever a role of the player changes.
		manager.AddEditorModes(EEditorModeAccess.BASE, core.GetBaseModes(EEditorModeFlag.ADMIN, true));
		GetGame().GetCallqueue().CallLater(PCC_LogGameMaster, 10000, false, playerId);
	}

	//------------------------------------------------------------------------------------------------
	protected void PCC_LogGameMaster(int playerId)
	{
		PCC_Commander.Log(string.Format("Test server: player %1 is Game Master: %2", playerId, GetGame().GetPlayerManager().HasPlayerRole(playerId, EPlayerRole.GAME_MASTER)));
	}
}

//------------------------------------------------------------------------------------------------
modded class SCR_PlayerController
{
	protected static const int PCC_PASSWORD_ATTEMPTS = 6;

	//------------------------------------------------------------------------------------------------
	//! Called on the player's own machine until the local controller is known
	override protected void UpdateLocalPlayerController()
	{
		super.UpdateLocalPlayerController();

		if (!m_bIsLocalPlayerController || Replication.IsServer())
			return;

		SCR_PlayerControllerGroupComponent component = SCR_PlayerControllerGroupComponent.Cast(FindComponent(SCR_PlayerControllerGroupComponent));
		if (component)
			component.PCC_SendPassword(PCC_PASSWORD_ATTEMPTS);
	}
}

//------------------------------------------------------------------------------------------------
//! Only used to send the password to the server
modded class SCR_PlayerControllerGroupComponent
{
	protected bool m_bPCC_HasPassword;	//!< Server only

	//------------------------------------------------------------------------------------------------
	//! Repeated, because the server ignores messages that arrive before it has made the player owner of the controller
	void PCC_SendPassword(int attempts)
	{
		string password;
		if (attempts <= 0 || !System.GetCLIParam("pccPassword", password))
			return;

		Rpc(PCC_RpcAsk_Password, password);
		GetGame().GetCallqueue().CallLater(PCC_SendPassword, 2000, false, attempts - 1);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void PCC_RpcAsk_Password(string password)
	{
		string expected;
		System.GetCLIParam("pccPassword", expected);
		m_bPCC_HasPassword = !expected.IsEmpty() && password == expected;
	}

	//------------------------------------------------------------------------------------------------
	bool PCC_HasPassword()
	{
		return m_bPCC_HasPassword;
	}
}
