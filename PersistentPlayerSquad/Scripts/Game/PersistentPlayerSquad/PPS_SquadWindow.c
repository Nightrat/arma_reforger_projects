//! The player's own AI squad. Normally an overlay that does not disturb playing, with input fields for the names
//! as part of PPS_SquadMenu. Exists only while it is open.
class PPS_SquadWindow
{
	protected static const ResourceName LAYOUT = "{6AC062AF9DB9E101}UI/layouts/PersistentPlayerSquad/PPS_SquadWindow.layout";
	protected static const ResourceName MEMBER_LAYOUT = "{6AC062AF9DB9E102}UI/layouts/PersistentPlayerSquad/PPS_SquadMember.layout";
	protected static const int MEMBERS_PER_COLUMN = 4;
	protected static const int MAX_CARRIED = 10;

	protected static const ref Color COLOR_HEALTHY = new Color(0.35, 0.75, 0.35, 1);
	protected static const ref Color COLOR_WOUNDED = new Color(0.95, 0.65, 0.15, 1);
	protected static const ref Color COLOR_CRITICAL = new Color(0.95, 0.25, 0.2, 1);

	protected Widget m_wRoot;
	protected TextWidget m_wCount;
	protected TextWidget m_wMessage;
	protected TextWidget m_wFooter;
	protected ref array<Widget> m_aMembers = {};
	protected bool m_bRenaming;
	protected ref PPS_NameField m_SquadField;
	protected ref array<ref PPS_NameField> m_aMemberFields = {};			//!< Same order as m_aMembers
	protected ref map<int, string> m_mTyped = new map<int, string>();	//!< Member id, name that is not saved yet

	//------------------------------------------------------------------------------------------------
	//! \param menuRoot Root of the menu for renaming, null = create the overlay
	void PPS_SquadWindow(Widget menuRoot = null)
	{
		m_bRenaming = menuRoot != null;
		m_wRoot = menuRoot;
		if (!m_wRoot)
			m_wRoot = GetGame().GetWorkspace().CreateWidgets(LAYOUT);

		if (!m_wRoot)
		{
			Print("[PPS] Could not create the squad window", LogLevel.ERROR);
			return;
		}

		m_wCount = TextWidget.Cast(m_wRoot.FindAnyWidget("Count"));
		m_wMessage = TextWidget.Cast(m_wRoot.FindAnyWidget("Message"));
		m_wFooter = TextWidget.Cast(m_wRoot.FindAnyWidget("Footer"));
		ShowText(m_wMessage, "Loading...");
		ShowText(m_wFooter, string.Empty);
	}

	//------------------------------------------------------------------------------------------------
	void ~PPS_SquadWindow()
	{
		if (m_wRoot && !m_bRenaming)
			m_wRoot.RemoveFromHierarchy();
	}

	//------------------------------------------------------------------------------------------------
	void UpdateSquad(PPS_ESquadViewState state, string squadName, int memberCount, int secondsSinceSave)
	{
		if (!m_wRoot)
			return;

		while (m_aMembers.Count() > memberCount)
		{
			if (m_bRenaming)
				RemoveLastField();

			const int last = m_aMembers.Count() - 1;
			m_aMembers[last].RemoveFromHierarchy();
			m_aMembers.Remove(last);
		}

		string message;
		switch (state)
		{
			case PPS_ESquadViewState.NO_PLAYER_ID:
				message = "The server has no player ID for you yet. Your squad cannot be saved without it.";
				break;

			case PPS_ESquadViewState.NOT_READY:
				message = "Spawn on foot and lead a group to have your own squad.";
				break;

			case PPS_ESquadViewState.RESTORING:
				message = "Your squad is returning...";
				break;

			case PPS_ESquadViewState.ACTIVE:
				if (memberCount == 0)
					message = "No soldiers. Recruit AI to build your squad.";
				break;
		}

		ShowText(m_wMessage, message);
		m_wCount.SetText(memberCount.ToString());
		if (m_bRenaming)
		{
			UpdateSquadField(state, squadName);
			return;
		}

		if (squadName.IsEmpty())
			squadName = PPS_Names.GetDefaultSquadName();

		ShowText(TextWidget.Cast(m_wRoot.FindAnyWidget("Title")), squadName);

		string footer;
		if (state == PPS_ESquadViewState.ACTIVE && !GetGame().GetMenuManager().IsAnyMenuOpen())
			footer = "<action name='PPS_RenameSquad'/> Rename    ";

		if (secondsSinceSave >= 0)
			footer += string.Format("Last saved: %1 s ago", secondsSinceSave);

		ShowText(m_wFooter, footer);
	}

	//------------------------------------------------------------------------------------------------
	void UpdateMember(int index, notnull PPS_MemberView member)
	{
		if (!m_wRoot || index < 0 || index > m_aMembers.Count())
			return;

		if (index == m_aMembers.Count())
		{
			Widget column = m_wRoot.FindAnyWidget("Column0");
			if (index >= MEMBERS_PER_COLUMN)
				column = m_wRoot.FindAnyWidget("Column1");

			Widget newRow = GetGame().GetWorkspace().CreateWidgets(MEMBER_LAYOUT, column);
			if (!newRow)
				return;

			m_aMembers.Insert(newRow);
			if (m_bRenaming)
				AddMemberField(newRow);
		}

		Widget row = m_aMembers[index];
		TextWidget.Cast(row.FindAnyWidget("Name")).SetText(PPS_Names.GetFullName(member));
		ShowText(TextWidget.Cast(row.FindAnyWidget("Abilities")), GetAbilities(member));

		Color color;
		TextWidget status = TextWidget.Cast(row.FindAnyWidget("Status"));
		status.SetText(GetStatus(member, color));
		status.SetColor(color);

		ShowText(TextWidget.Cast(row.FindAnyWidget("Weapons")), GetWeapons(member));
		ShowText(TextWidget.Cast(row.FindAnyWidget("Worn")), GetItems(member.m_aWorn, member.m_aWorn.Count()));
		if (m_bRenaming)
			UpdateMemberField(m_aMemberFields[index], member);
		else
			ShowText(TextWidget.Cast(row.FindAnyWidget("Carried")), GetItems(member.m_aCarried, MAX_CARRIED));
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateSquadField(PPS_ESquadViewState state, string squadName)
	{
		const bool canRename = state == PPS_ESquadViewState.ACTIVE || state == PPS_ESquadViewState.RESTORING;
		if (!m_SquadField && canRename)
		{
			m_SquadField = new PPS_NameField(m_wRoot.FindAnyWidget("TitleField"));
			m_SquadField.SetPlaceholder(PPS_Names.GetDefaultSquadName());
		}

		if (m_SquadField)
			m_SquadField.Update(squadName);

		ShowText(m_wFooter, "Nicknames in quotes: John \"Ghost\" Smith. Without a name, the squad gets its callsign back.");
		if (!SocialComponent.IsPrivilegedTo(EUserInteraction.UserGeneratedContent))
			ShowText(m_wMessage, "Your account is not allowed to write names.");
	}

	//------------------------------------------------------------------------------------------------
	//! The input field needs the space of the carried items.
	protected void AddMemberField(notnull Widget row)
	{
		row.ClearFlags(WidgetFlags.IGNORE_CURSOR);
		row.FindAnyWidget("Name").SetVisible(false);
		row.FindAnyWidget("Carried").SetVisible(false);
		m_aMemberFields.Insert(new PPS_NameField(row.FindAnyWidget("NameField")));
	}

	//------------------------------------------------------------------------------------------------
	//! Losing a member changes the rows of others. What was typed for them moves along.
	protected void UpdateMemberField(notnull PPS_NameField field, notnull PPS_MemberView member)
	{
		const string name = PPS_Names.GetFullName(member);
		if (field.GetId() == member.m_iId)
		{
			field.Update(name);
			return;
		}

		foreach (PPS_NameField memberField : m_aMemberFields)
		{
			RememberTyped(memberField);
		}

		string typed;
		if (!m_mTyped.Find(member.m_iId, typed))
			typed = string.Empty;

		field.Assign(member.m_iId, name, typed);
	}

	//------------------------------------------------------------------------------------------------
	protected void RememberTyped(notnull PPS_NameField field)
	{
		if (field.GetId() == PPS_Names.SQUAD_ID)
			return;

		if (field.IsChanged())
			m_mTyped.Set(field.GetId(), field.GetValue());
		else
			m_mTyped.Remove(field.GetId());
	}

	//------------------------------------------------------------------------------------------------
	//! Call before the row is removed, its text is gone afterwards.
	protected void RemoveLastField()
	{
		const int last = m_aMemberFields.Count() - 1;
		RememberTyped(m_aMemberFields[last]);
		m_aMemberFields.Remove(last);
	}

	//------------------------------------------------------------------------------------------------
	bool IsTyping()
	{
		if (m_SquadField && m_SquadField.IsTyping())
			return true;

		foreach (PPS_NameField field : m_aMemberFields)
		{
			if (field.IsTyping())
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! \param[out] ids See PPS_MemberView.m_iId, or PPS_Names.SQUAD_ID
	void GetChangedNames(notnull array<int> ids, notnull array<string> names)
	{
		if (!SocialComponent.IsPrivilegedTo(EUserInteraction.UserGeneratedContent))
			return;

		if (m_SquadField && m_SquadField.IsChanged())
		{
			ids.Insert(PPS_Names.SQUAD_ID);
			names.Insert(m_SquadField.GetValue());
		}

		foreach (PPS_NameField field : m_aMemberFields)
		{
			if (!field.IsChanged())
				continue;

			ids.Insert(field.GetId());
			names.Insert(field.GetValue());
		}
	}

	//------------------------------------------------------------------------------------------------
	static void ShowText(TextWidget widget, string text)
	{
		if (!widget)
			return;

		widget.SetText(text);
		widget.SetVisible(!text.IsEmpty());
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetAbilities(notnull PPS_MemberView member)
	{
		array<string> parts = {};
		if (member.m_iSkill != EAISkill.NONE)
			parts.Insert(GetSkill(member.m_iSkill));

		if (member.m_iPerception >= 0)
			parts.Insert(string.Format("Perception %1%%", member.m_iPerception));

		if (member.m_iExperience >= 0)
		{
			if (member.m_iNextLevel > 0)
				parts.Insert(string.Format("%1/%2 XP", member.m_iExperience, member.m_iNextLevel));
			else
				parts.Insert(string.Format("%1 XP", member.m_iExperience));

			if (member.m_iKills == 1)
				parts.Insert("1 kill");
			else
				parts.Insert(string.Format("%1 kills", member.m_iKills));
		}

		return SCR_StringHelper.Join(" | ", parts);
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetSkill(int skill)
	{
		switch (skill)
		{
			case EAISkill.NOOB:		return "Noob";
			case EAISkill.ROOKIE:	return "Rookie";
			case EAISkill.REGULAR:	return "Regular";
			case EAISkill.VETERAN:	return "Veteran";
			case EAISkill.EXPERT:	return "Expert";
			case EAISkill.CYLON:	return "Cylon";
		}

		return string.Format("Skill %1", skill);
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetStatus(notnull PPS_MemberView member, out Color color)
	{
		array<string> parts = {};
		color = COLOR_WOUNDED;

		if (member.m_bUnconscious)
			parts.Insert("Unconscious");

		if (!member.m_aBleeding.IsEmpty())
			parts.Insert("Bleeding: " + GetBodyParts(member.m_aBleeding));

		if (member.m_bUnconscious || !member.m_aBleeding.IsEmpty())
			color = COLOR_CRITICAL;

		if (!member.m_aWounds.IsEmpty())
			parts.Insert("Wounded: " + GetBodyParts(member.m_aWounds));

		if (!member.m_aTourniquets.IsEmpty())
			parts.Insert("Tourniquet: " + GetBodyParts(member.m_aTourniquets));

		if (member.m_iBlood < 100)
			parts.Insert(string.Format("Blood %1%%", member.m_iBlood));

		if (parts.IsEmpty())
		{
			color = COLOR_HEALTHY;
			return "Healthy";
		}

		return SCR_StringHelper.Join(" | ", parts);
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetBodyParts(notnull array<int> bodyParts)
	{
		array<string> names = {};
		foreach (int bodyPart : bodyParts)
		{
			switch (bodyPart)
			{
				case ECharacterHitZoneGroup.HEAD:		names.Insert("head"); break;
				case ECharacterHitZoneGroup.UPPERTORSO:	names.Insert("chest"); break;
				case ECharacterHitZoneGroup.LOWERTORSO:	names.Insert("abdomen"); break;
				case ECharacterHitZoneGroup.LEFTARM:	names.Insert("left arm"); break;
				case ECharacterHitZoneGroup.RIGHTARM:	names.Insert("right arm"); break;
				case ECharacterHitZoneGroup.LEFTLEG:	names.Insert("left leg"); break;
				case ECharacterHitZoneGroup.RIGHTLEG:	names.Insert("right leg"); break;
			}
		}

		return SCR_StringHelper.Join(", ", names);
	}

	//------------------------------------------------------------------------------------------------
	static string GetWeapons(notnull PPS_MemberView member, string separator = ", ")
	{
		if (member.m_aWeapons.IsEmpty())
			return "No weapon";

		array<string> names = {};
		foreach (PPS_WeaponView weapon : member.m_aWeapons)
		{
			string name = WidgetManager.Translate(weapon.m_sName);
			if (weapon.m_iAmmo >= 0)
				name += string.Format(" (%1/%2)", weapon.m_iAmmo, weapon.m_iMaxAmmo);

			names.Insert(name);
		}

		return SCR_StringHelper.Join(separator, names);
	}

	//------------------------------------------------------------------------------------------------
	static string GetItems(notnull array<ref PPS_ItemCountView> items, int limit, string separator = ", ")
	{
		array<string> names = {};
		foreach (PPS_ItemCountView item : items)
		{
			if (names.Count() == limit)
			{
				names.Insert(string.Format("+%1 more", items.Count() - limit));
				break;
			}

			string name = WidgetManager.Translate(item.m_sName);
			if (item.m_iCount > 1)
				name = string.Format("%1x %2", item.m_iCount, name);

			names.Insert(name);
		}

		return SCR_StringHelper.Join(separator, names);
	}
}
