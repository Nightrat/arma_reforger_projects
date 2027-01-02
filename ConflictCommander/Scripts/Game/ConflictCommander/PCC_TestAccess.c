//! For test servers only: with the server start parameter -pccGameMaster everyone who joins gets the Game Master rights of
//! an admin. Without the parameter nothing changes. Other admin rights are not included.
modded class SCR_GameModeCampaign
{
	//------------------------------------------------------------------------------------------------
	override protected void OnPlayerRegistered(int playerId)
	{
		super.OnPlayerRegistered(playerId);

		if (!IsMaster() || !System.IsCLIParam("pccGameMaster"))
			return;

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
