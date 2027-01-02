//! Memory of the commander in the savegame. Bases are stored by position, because not all of them have names.
//! Entries with the same index in the arrays of a group belong together.
class PCC_SavedCommander
{
	float m_fManpower;
	float m_fTime;
	float m_fNextCounterattack;
	int m_iNextSquadId = 1;

	ref array<int> m_aSquadIds = {};
	ref array<string> m_aSquadPrefabs = {};
	ref array<int> m_aSquadStrengths = {};
	ref array<vector> m_aSquadPositions = {};
	ref array<vector> m_aSquadTargets = {};

	ref array<vector> m_aAttackBases = {};
	ref array<int> m_aAttackFailures = {};
	ref array<float> m_aAttackLastFailures = {};
	ref array<bool> m_aAttackActive = {};

	ref array<vector> m_aReinforcedBases = {};
	ref array<float> m_aReinforcedTimes = {};
}

//------------------------------------------------------------------------------------------------
//! Stored as one text value next to the vanilla state of the match, so other versions of this addon can still read it
modded class SCR_GameModeCampaignSerializer
{
	protected static const string PCC_KEY = "pccCommander";

	//! The binary save format returns unrelated data when a value is missing, so the text has to start with this.
	protected static const string PCC_MARKER = "PCC1:";

	//------------------------------------------------------------------------------------------------
	override protected ESerializeResult Serialize(notnull IEntity entity, notnull SaveContext context)
	{
		const ESerializeResult result = super.Serialize(entity, context);
		SCR_GameModeCampaign campaign = SCR_GameModeCampaign.Cast(entity);
		if (result == ESerializeResult.ERROR || !campaign || !campaign.PCC_GetCommander())
			return result;

		JsonSaveContext json = new JsonSaveContext();
		json.EnableTypeDiscriminator(false);
		if (json.WriteValue("commander", campaign.PCC_GetCommander().GetSavedState()))
			context.WriteValue(PCC_KEY, PCC_MARKER + json.SaveToString());

		return result;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool Deserialize(notnull IEntity entity, notnull LoadContext context)
	{
		if (!super.Deserialize(entity, context))
			return false;

		// Missing in saves from before this existed and in vanilla matches.
		string text;
		SCR_GameModeCampaign campaign = SCR_GameModeCampaign.Cast(entity);
		if (!campaign || !context.ReadValue(PCC_KEY, text) || !text.StartsWith(PCC_MARKER))
			return true;

		JsonLoadContext json = new JsonLoadContext();
		json.EnableTypeDiscriminator(false);
		PCC_SavedCommander state;
		if (json.LoadFromString(text.Substring(PCC_MARKER.Length(), text.Length() - PCC_MARKER.Length())) && json.ReadValue("commander", state) && state)
			campaign.PCC_SetSavedCommander(state);
		else
			Print("[PCC] Could not read the commander from the savegame, it starts fresh.", LogLevel.WARNING);

		return true;
	}
}
