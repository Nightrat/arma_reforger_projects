//! Shows the squads of the commander with their waypoints, and the groups of the vanilla Conflict, on the map of every player, for the setting m_bShowDebugMarker.
//! Server only. The game sends these markers to the clients and does not save them.
class PCC_DebugMarkers
{
	protected static const float MOVE_MIN = 5;			//!< A marker stays where it is for smaller changes [m]
	protected static const float MERGE_DISTANCE = 30;	//!< Closer squads share a marker, their texts would overlap [m]

	protected ref map<string, ref SCR_MapMarkerBase> m_mMarkers = new map<string, ref SCR_MapMarkerBase>();

	//------------------------------------------------------------------------------------------------
	void Update(notnull array<ref PCC_Squad> squads, notnull SCR_GameModeCampaign campaign)
	{
		SCR_MapMarkerManagerComponent manager = SCR_MapMarkerManagerComponent.GetInstance();
		if (!manager)
			return;

		array<string> used = {};
		if (PCC_Settings.Get().m_bShowDebugMarker)
		{
			ShowSquads(manager, squads, used);
			ShowWaypoints(manager, squads, used);
			ShowPatrols(manager, used);
			ShowDefenders(manager, campaign, used);
		}

		for (int i = m_mMarkers.Count() - 1; i >= 0; i--)
		{
			const string key = m_mMarkers.GetKey(i);
			if (used.Contains(key))
				continue;

			manager.RemoveStaticMarker(m_mMarkers.Get(key));
			m_mMarkers.Remove(key);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Dot: real soldiers, circle: simulated
	protected void ShowSquads(notnull SCR_MapMarkerManagerComponent manager, notnull array<ref PCC_Squad> squads, notnull array<string> used)
	{
		array<PCC_Squad> shown = {};
		foreach (PCC_Squad squad : squads)
		{
			if (shown.Contains(squad))
				continue;

			string text;
			foreach (PCC_Squad other : squads)
			{
				if (shown.Contains(other) || other.IsVirtual() != squad.IsVirtual() || vector.DistanceXZ(squad.GetPosition(), other.GetPosition()) > MERGE_DISTANCE)
					continue;

				shown.Insert(other);
				if (!text.IsEmpty())
					text += ", ";

				text += GetSquadText(other);
			}

			SCR_EScenarioFrameworkMarkerCustom icon = SCR_EScenarioFrameworkMarkerCustom.DOT;
			if (squad.IsVirtual())
				icon = SCR_EScenarioFrameworkMarkerCustom.CIRCLE;

			const string key = "squad " + squad.GetId();
			used.Insert(key);
			SetMarker(manager, key, squad.GetPosition(), icon, SCR_EScenarioFrameworkMarkerCustomColor.OPFOR, text);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected string GetSquadText(notnull PCC_Squad squad)
	{
		string order = "attacks";
		if (squad.IsDefending())
			order = "defends";

		string state = "real";
		if (squad.IsVirtual())
			state = "virtual";

		return string.Format("Squad %1 (%2 %3) %4", squad.GetId(), squad.GetStrength(), state, order);
	}

	//------------------------------------------------------------------------------------------------
	//! One marker for all waypoints at the same place. Its text names the squads that are still on their way.
	protected void ShowWaypoints(notnull SCR_MapMarkerManagerComponent manager, notnull array<ref PCC_Squad> squads, notnull array<string> used)
	{
		foreach (PCC_Squad squad : squads)
		{
			vector position;
			if (!squad.GetWaypointPosition(position))
				continue;

			const string key = string.Format("waypoint %1 %2", position.ToString(), squad.IsDefending());
			if (used.Contains(key))
				continue;

			string text;
			foreach (PCC_Squad other : squads)
			{
				vector otherPosition;
				if (!other.GetWaypointPosition(otherPosition) || otherPosition != position || other.IsDefending() != squad.IsDefending())
					continue;

				if (vector.DistanceXZ(other.GetPosition(), position) <= MERGE_DISTANCE)
					continue;

				if (text.IsEmpty())
					text = "Waypoint of squad ";
				else
					text += ", ";

				text += other.GetId().ToString();
			}

			SCR_EScenarioFrameworkMarkerCustom icon = SCR_EScenarioFrameworkMarkerCustom.DESTROY;
			if (squad.IsDefending())
				icon = SCR_EScenarioFrameworkMarkerCustom.DEFEND;

			used.Insert(key);
			SetMarker(manager, key, position, icon, SCR_EScenarioFrameworkMarkerCustomColor.OPFOR, text);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Patrols of the island, also those the game has not created yet because no player came near
	protected void ShowPatrols(notnull SCR_MapMarkerManagerComponent manager, notnull array<string> used)
	{
		SCR_AmbientPatrolSystem patrolSystem = SCR_AmbientPatrolSystem.GetInstance();
		if (!patrolSystem)
			return;

		array<SCR_AmbientPatrolSpawnPointComponent> patrols = {};
		patrolSystem.GetPatrols(patrols);
		foreach (SCR_AmbientPatrolSpawnPointComponent patrol : patrols)
		{
			if (!patrol || patrol.IsEliminated())
				continue;

			const vector post = patrol.GetOwner().GetOrigin();
			const string key = "patrol " + post.ToString();
			if (patrol.GetSpawnedGroup())
			{
				ShowGroup(manager, used, key, "Patrol", patrol.GetSpawnedGroup());
				continue;
			}

			// Without a group it was killed, or it was never there.
			if (patrol.GetIsSpawned())
				continue;

			Faction faction;
			SCR_FactionAffiliationComponent affiliation = SCR_FactionAffiliationComponent.Cast(patrol.GetOwner().FindComponent(SCR_FactionAffiliationComponent));
			if (affiliation)
				faction = affiliation.GetAffiliatedFaction();

			used.Insert(key);
			SetMarker(manager, key, post, SCR_EScenarioFrameworkMarkerCustom.CIRCLE, GetColor(faction), "Patrol (not created yet)");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Soldiers that guard a base, from its barracks
	protected void ShowDefenders(notnull SCR_MapMarkerManagerComponent manager, notnull SCR_GameModeCampaign campaign, notnull array<string> used)
	{
		array<SCR_CampaignMilitaryBaseComponent> bases = {};
		campaign.GetBaseManager().GetBases(bases);
		foreach (SCR_CampaignMilitaryBaseComponent base : bases)
		{
			array<SCR_AIGroup> groups = {};
			base.PCC_GetDefenderGroups(groups);
			foreach (SCR_AIGroup group : groups)
			{
				ShowGroup(manager, used, "defenders " + group.GetID().ToString(), "Defenders", group);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Dot: real soldiers, circle: simulated. A group that has lost all soldiers gets no marker.
	protected void ShowGroup(notnull SCR_MapMarkerManagerComponent manager, notnull array<string> used, string key, string name, notnull SCR_AIGroup group)
	{
		SCR_EScenarioFrameworkMarkerCustom icon = SCR_EScenarioFrameworkMarkerCustom.DOT;
		vector position = group.GetCenterOfMass();
		int strength = group.GetAgentsCount();
		string state = "real";
		if (strength == 0)
		{
			icon = SCR_EScenarioFrameworkMarkerCustom.CIRCLE;
			position = group.GetOrigin();
			strength = group.GetDormantAliveCount();
			state = "virtual";
			if (strength <= 0)
				return;
		}

		used.Insert(key);
		SetMarker(manager, key, position, icon, GetColor(group.GetFaction()), string.Format("%1 (%2 %3)", name, strength, state));
	}

	//------------------------------------------------------------------------------------------------
	//! Different from the red of the commander
	protected SCR_EScenarioFrameworkMarkerCustomColor GetColor(Faction faction)
	{
		SCR_GameModeCampaign campaign = SCR_GameModeCampaign.GetInstance();
		if (!campaign || !faction)
			return SCR_EScenarioFrameworkMarkerCustomColor.WHITE;

		if (faction == campaign.GetFactionByEnum(SCR_ECampaignFaction.OPFOR))
			return SCR_EScenarioFrameworkMarkerCustomColor.REFORGER_ORANGE;

		if (faction == campaign.GetFactionByEnum(SCR_ECampaignFaction.BLUFOR))
			return SCR_EScenarioFrameworkMarkerCustomColor.BLUFOR;

		return SCR_EScenarioFrameworkMarkerCustomColor.INDEPENDENT;
	}

	//------------------------------------------------------------------------------------------------
	//! Markers cannot be changed after they were sent, so a new one replaces the old one. Without a change nothing is sent.
	protected void SetMarker(notnull SCR_MapMarkerManagerComponent manager, string key, vector position, SCR_EScenarioFrameworkMarkerCustom icon, SCR_EScenarioFrameworkMarkerCustomColor color, string text)
	{
		SCR_MapMarkerBase marker = m_mMarkers.Get(key);
		if (marker)
		{
			int shown[2];
			marker.GetWorldPos(shown);
			const bool moved = vector.DistanceXZ(Vector(shown[0], 0, shown[1]), position) >= MOVE_MIN;
			if (!moved && marker.GetIconEntry() == icon && marker.GetColorEntry() == color && marker.GetCustomText() == text)
				return;

			manager.RemoveStaticMarker(marker);
		}

		marker = new SCR_MapMarkerBase();
		marker.SetType(SCR_EMapMarkerType.PLACED_CUSTOM);
		marker.SetWorldPos(Math.Round(position[0]), Math.Round(position[2]));
		marker.SetIconEntry(icon);
		marker.SetColorEntry(color);
		marker.SetCustomText(text);
		marker.SetCanBeRemovedByOwner(false);
		manager.InsertStaticMarker(marker, false, true);
		m_mMarkers.Set(key, marker);
	}

	//------------------------------------------------------------------------------------------------
	//! For the self-test. \return False if a squad or its waypoint has no marker, or if markers stay when they are turned off
	bool Test(notnull array<ref PCC_Squad> squads, notnull SCR_GameModeCampaign campaign)
	{
		SCR_MapMarkerManagerComponent manager = SCR_MapMarkerManagerComponent.GetInstance();
		if (!manager)
			return false;

		PCC_Config config = PCC_Settings.Get();
		const bool before = config.m_bShowDebugMarker;
		config.m_bShowDebugMarker = true;
		Update(squads, campaign);

		bool complete = true;
		foreach (PCC_Squad squad : squads)
		{
			vector waypoint;
			if (!HasMarker(manager, squad.GetPosition(), MERGE_DISTANCE + MOVE_MIN) || (squad.GetWaypointPosition(waypoint) && !HasMarker(manager, waypoint, 2)))
				complete = false;
		}

		// Every patrol with real soldiers needs a marker at the place of its soldiers.
		int groupsMissing, groupsEmpty;
		array<SCR_AmbientPatrolSpawnPointComponent> patrols = {};
		SCR_AmbientPatrolSystem.GetInstance().GetPatrols(patrols);
		foreach (SCR_AmbientPatrolSpawnPointComponent patrol : patrols)
		{
			SCR_AIGroup group = patrol.GetSpawnedGroup();
			if (!group || patrol.IsEliminated())
				continue;

			if (group.GetAgentsCount() == 0 && group.GetDormantAliveCount() <= 0)
				groupsEmpty++;
			else if (group.GetAgentsCount() > 0 && !HasMarker(manager, group.GetCenterOfMass(), MOVE_MIN + 2))
				groupsMissing++;
		}

		if (groupsMissing > 0)
			complete = false;

		int realPatrols, virtualPatrols, waitingPatrols;
		const int shown = m_mMarkers.Count();
		foreach (string key, SCR_MapMarkerBase marker : m_mMarkers)
		{
			const bool isPatrol = key.StartsWith("patrol");
			if (isPatrol && marker.GetIconEntry() == SCR_EScenarioFrameworkMarkerCustom.DOT)
				realPatrols++;
			else if (isPatrol && marker.GetCustomText().Contains("virtual"))
				virtualPatrols++;
			else if (isPatrol)
				waitingPatrols++;

			if (!isPatrol || marker.GetIconEntry() == SCR_EScenarioFrameworkMarkerCustom.DOT)
				PCC_Commander.Log(string.Format("TEST marker '%1': %2", key, marker.GetCustomText()));
		}

		const int all = manager.GetStaticMarkers().Count();
		config.m_bShowDebugMarker = false;
		Update(squads, campaign);
		const int removed = all - manager.GetStaticMarkers().Count();
		config.m_bShowDebugMarker = before;

		PCC_Commander.Log(string.Format("TEST %1 patrol points: markers for %2 real, %3 virtual, %4 not created, %5 groups without soldiers", patrols.Count(), realPatrols, virtualPatrols, waitingPatrols, groupsEmpty));
		PCC_Commander.Log(string.Format("TEST %1 squads, %2 debug markers, %3 removed when turned off, complete: %4", squads.Count(), shown, removed, complete));
		return complete && removed == shown && m_mMarkers.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasMarker(notnull SCR_MapMarkerManagerComponent manager, vector position, float distance)
	{
		foreach (SCR_MapMarkerBase marker : manager.GetStaticMarkers())
		{
			int shown[2];
			marker.GetWorldPos(shown);
			if (vector.DistanceXZ(Vector(shown[0], 0, shown[1]), position) <= distance)
				return true;
		}

		return false;
	}
}
