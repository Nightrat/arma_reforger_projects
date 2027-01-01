//! Names players give to their squad and its members.
class PPS_Names
{
	static const int MAX_CHARACTERS = 32;			//!< Limit of the input field
	protected static const int MAX_LENGTH = 128;	//!< In bytes, special characters need up to four
	static const int SQUAD_ID = -1;					//!< Instead of the id of a member

	//------------------------------------------------------------------------------------------------
	//! Removes everything that could break the display of a name. Sent by clients, so it can be anything.
	//! \return False if the name is too long
	static bool Clean(inout string name)
	{
		if (name.Length() > MAX_LENGTH)
			return false;

		// # starts a localization key, < a rich text tag, % a text parameter.
		array<string> forbidden = {"#", "<", ">", "%", "\n", "\r", "\t"};
		foreach (string character : forbidden)
		{
			name.Replace(character, " ");
		}

		while (name.Contains("  "))
		{
			name.Replace("  ", " ");
		}

		name.TrimInPlace();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Splits for example: John "Ghost" Smith. A single word becomes the first name.
	//! \return False if nothing is left, the identity is not changed then
	static bool SetFullName(notnull PPS_IdentityData identity, string name)
	{
		if (!Clean(name))
			return false;

		string alias;
		const int first = name.IndexOf("\"");
		const int last = name.LastIndexOf("\"");
		if (first >= 0 && last > first)
		{
			alias = name.Substring(first + 1, last - first - 1);
			name = name.Substring(0, first) + " " + name.Substring(last + 1, name.Length() - last - 1);
		}

		alias.Replace("\"", "");
		name.Replace("\"", "");
		Clean(alias);
		Clean(name);
		if (name.IsEmpty())
		{
			name = alias;
			alias = string.Empty;
		}

		if (name.IsEmpty())
			return false;

		string surname;
		const int space = name.LastIndexOf(" ");
		if (space > 0)
		{
			surname = name.Substring(space + 1, name.Length() - space - 1);
			name = name.Substring(0, space);
		}

		identity.m_sName = name;
		identity.m_sAlias = alias;
		identity.m_sSurname = surname;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return The name of the local player's squad if they gave it none: from the scenario, or the callsign
	static string GetDefaultSquadName()
	{
		SCR_PlayerControllerGroupComponent groupController = SCR_PlayerControllerGroupComponent.GetLocalPlayerControllerGroupComponent();
		if (!groupController || !groupController.GetPlayersGroup())
			return "My squad";

		SCR_AIGroup group = groupController.GetPlayersGroup();
		if (!group.GetCustomName().IsEmpty())
			return group.GetCustomName();

		string company, platoon, squad, character, format;
		group.GetCallsigns(company, platoon, squad, character, format);
		if (format.IsEmpty())
			return "My squad";

		return WidgetManager.Translate(format, company, platoon, squad, character);
	}

	//------------------------------------------------------------------------------------------------
	//! \return Translated into the language of the player
	static string GetFullName(notnull PPS_MemberView member)
	{
		array<string> parts = {};
		if (!member.m_sName.IsEmpty())
			parts.Insert(WidgetManager.Translate(member.m_sName));

		if (!member.m_sAlias.IsEmpty())
			parts.Insert(string.Format("\"%1\"", WidgetManager.Translate(member.m_sAlias)));

		if (!member.m_sSurname.IsEmpty())
			parts.Insert(WidgetManager.Translate(member.m_sSurname));

		if (parts.IsEmpty())
			return "Unknown";

		return SCR_StringHelper.Join(" ", parts);
	}
}

//------------------------------------------------------------------------------------------------
//! Server: remembers who named the group, also if it was done in the vanilla group menu. The vanilla name is only
//! set after the profanity filter has answered.
modded class SCR_AIGroup
{
	string m_sPPS_Name;
	int m_iPPS_NameAuthor; //!< Player id, 0 = the game

	//------------------------------------------------------------------------------------------------
	override void SetCustomName(string name, int authorID)
	{
		m_sPPS_Name = name;
		m_iPPS_NameAuthor = authorID;
		super.SetCustomName(name, authorID);
	}
}
