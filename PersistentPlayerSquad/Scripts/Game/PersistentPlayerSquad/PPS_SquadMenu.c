modded enum ChimeraMenuPreset
{
	PPS_SquadMenu
}

//------------------------------------------------------------------------------------------------
//! The squad window while the player renames the squad or its members. Only a menu can have a cursor and input fields.
class PPS_SquadMenu : ChimeraMenuBase
{
	protected ref PPS_SquadWindow m_Window;
	protected bool m_bShowWindow = true; //!< Continue with the normal squad window

	//------------------------------------------------------------------------------------------------
	override void OnMenuOpen()
	{
		super.OnMenuOpen();

		m_Window = new PPS_SquadWindow(GetRootWidget());
		SCR_InputButtonComponent.GetInputButtonComponent("Apply", GetRootWidget()).m_OnActivated.Insert(OnApply);
		SCR_InputButtonComponent.GetInputButtonComponent("Back", GetRootWidget()).m_OnActivated.Insert(OnBack);

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.PPS_SetWindowOpen(true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		m_Window = null;

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.PPS_ShowWindow(m_bShowWindow);

		super.OnMenuClose();
	}

	//------------------------------------------------------------------------------------------------
	PPS_SquadWindow GetWindow()
	{
		return m_Window;
	}

	//------------------------------------------------------------------------------------------------
	void CloseCompletely()
	{
		m_bShowWindow = false;
		Close();
	}

	//------------------------------------------------------------------------------------------------
	//! The keys of the buttons are also letters of names.
	protected void OnApply()
	{
		if (!m_Window || m_Window.IsTyping())
			return;

		array<int> ids = {};
		array<string> names = {};
		m_Window.GetChangedNames(ids, names);

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller && !ids.IsEmpty())
			controller.PPS_AskRename(ids, names);

		Close();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnBack()
	{
		if (!m_Window || !m_Window.IsTyping())
			Close();
	}
}
