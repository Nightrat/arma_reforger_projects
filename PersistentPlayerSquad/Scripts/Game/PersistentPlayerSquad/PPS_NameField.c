//! Input field for the name of the squad or a member
class PPS_NameField
{
	protected static const ResourceName LAYOUT = "{6AC062AF9DB9E106}UI/layouts/PersistentPlayerSquad/PPS_NameField.layout";

	protected int m_iId = PPS_Names.SQUAD_ID;	//!< See PPS_MemberView.m_iId
	protected string m_sCurrent;				//!< The name on the server
	protected SCR_EditBoxComponent m_EditBox;

	//------------------------------------------------------------------------------------------------
	void PPS_NameField(Widget parent)
	{
		Widget root = GetGame().GetWorkspace().CreateWidgets(LAYOUT, parent);
		m_EditBox = SCR_EditBoxComponent.Cast(root.FindHandler(SCR_EditBoxComponent));

		EditBoxFilterComponent filter = EditBoxFilterComponent.Cast(m_EditBox.GetEditBoxWidget().FindHandler(EditBoxFilterComponent));
		if (filter)
			filter.SetCharacterLimit(PPS_Names.MAX_CHARACTERS);
	}

	//------------------------------------------------------------------------------------------------
	int GetId()
	{
		return m_iId;
	}

	//------------------------------------------------------------------------------------------------
	string GetValue()
	{
		return m_EditBox.GetValue();
	}

	//------------------------------------------------------------------------------------------------
	bool IsTyping()
	{
		return m_EditBox.IsInWriteMode();
	}

	//------------------------------------------------------------------------------------------------
	bool IsChanged()
	{
		return GetValue() != m_sCurrent;
	}

	//------------------------------------------------------------------------------------------------
	//! Shown while the field is empty
	void SetPlaceholder(string text)
	{
		m_EditBox.SetPlaceholderText(text);
	}

	//------------------------------------------------------------------------------------------------
	//! \param typed What the player has already typed for this id, empty = nothing
	void Assign(int id, string name, string typed)
	{
		m_iId = id;
		m_sCurrent = name;
		if (typed.IsEmpty())
			typed = name;

		m_EditBox.SetValue(typed);
	}

	//------------------------------------------------------------------------------------------------
	//! New name from the server. Keeps what the player has typed.
	void Update(string name)
	{
		if (name == m_sCurrent)
			return;

		if (!IsChanged())
			m_EditBox.SetValue(name);

		m_sCurrent = name;
	}
}
