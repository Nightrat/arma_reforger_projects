//! Starts the commander
modded class SCR_GameModeCampaign
{
	protected ref PCC_Commander m_PCC_Commander;
	protected ref PCC_SavedCommander m_PCC_SavedCommander;

	//------------------------------------------------------------------------------------------------
	override protected void OnStarted()
	{
		super.OnStarted();

		if (!IsMaster() || !PCC_Settings.IsActive() || m_PCC_Commander)
			return;

		m_PCC_Commander = new PCC_Commander(this);
		if (m_PCC_SavedCommander)
			m_PCC_Commander.Restore(m_PCC_SavedCommander);

		m_PCC_SavedCommander = null;
	}

	//------------------------------------------------------------------------------------------------
	//! The savegame is read before the match starts
	void PCC_SetSavedCommander(PCC_SavedCommander state)
	{
		m_PCC_SavedCommander = state;
	}

	//------------------------------------------------------------------------------------------------
	//! \return Null on clients and in vanilla scenarios
	PCC_Commander PCC_GetCommander()
	{
		return m_PCC_Commander;
	}

	//------------------------------------------------------------------------------------------------
	override void OnGameEnd()
	{
		super.OnGameEnd();
		m_PCC_Commander = null;
	}
}

//------------------------------------------------------------------------------------------------
//! OPFOR owns the island from the start
modded class SCR_CampaignMilitaryBaseManager
{
	//------------------------------------------------------------------------------------------------
	//! Only runs in a new match. A savegame brings its own base owners.
	override void InitializeBases(notnull array<SCR_CampaignMilitaryBaseComponent> selectedHQs, bool randomizeSupplies)
	{
		if (PCC_Settings.IsActive())
		{
			SCR_CampaignFaction opfor = m_Campaign.GetFactionByEnum(SCR_ECampaignFaction.OPFOR);
			foreach (SCR_CampaignMilitaryBaseComponent base : m_aBases)
			{
				if (base.IsInitialized() && !base.IsHQ() && base.GetType() != SCR_ECampaignBaseType.SOURCE_BASE)
					base.SetFaction(opfor);
			}
		}

		super.InitializeBases(selectedHQs, randomizeSupplies);
	}

	//------------------------------------------------------------------------------------------------
	//! The vanilla patrols of the island become Soviet and are its first garrisons
	override void ProcessRemnantsPresence()
	{
		super.ProcessRemnantsPresence();

		SCR_AmbientPatrolSystem patrolSystem = SCR_AmbientPatrolSystem.GetInstance();
		if (!PCC_Settings.IsActive() || !patrolSystem)
			return;

		SCR_CampaignFaction opfor = m_Campaign.GetFactionByEnum(SCR_ECampaignFaction.OPFOR);
		array<SCR_AmbientPatrolSpawnPointComponent> patrols = {};
		patrolSystem.GetPatrols(patrols);

		int count;
		foreach (SCR_AmbientPatrolSpawnPointComponent patrol : patrols)
		{
			if (patrol.IsEliminated())
				continue;

			SCR_FactionAffiliationComponent affiliation = SCR_FactionAffiliationComponent.Cast(patrol.GetOwner().FindComponent(SCR_FactionAffiliationComponent));
			if (!affiliation)
				continue;

			affiliation.SetAffiliatedFaction(opfor);
			count++;
		}

		Print(string.Format("[PCC] %1 of %2 patrols are Soviet", count, patrols.Count()));
	}

	//------------------------------------------------------------------------------------------------
	//! Runs on clients while joining. Vanilla expects a map icon at every supply depot and stops with an error without one.
	override void InitializeSupplyDepotIcons()
	{
		array<SCR_CampaignSuppliesComponent> allDepots = {};
		allDepots.Copy(m_aRemnantSupplyDepots);
		for (int i = m_aRemnantSupplyDepots.Count() - 1; i >= 0; i--)
		{
			SCR_CampaignSuppliesComponent depot = m_aRemnantSupplyDepots[i];
			if (!depot || !depot.GetOwner())
				continue;

			SCR_MapDescriptorComponent descriptor = SCR_MapDescriptorComponent.Cast(depot.GetOwner().FindComponent(SCR_MapDescriptorComponent));
			if (!descriptor || descriptor.Item())
				continue;

			m_aRemnantSupplyDepots.Remove(i);
		}

		const int skipped = allDepots.Count() - m_aRemnantSupplyDepots.Count();
		if (skipped > 0)
			Print(string.Format("[PCC] %1 of %2 supply depots have no map icon", skipped, allDepots.Count()));

		super.InitializeSupplyDepotIcons();
		m_aRemnantSupplyDepots.Copy(allDepots);
	}

	//------------------------------------------------------------------------------------------------
	//! OPFOR starts with all control points and would win after a few minutes
	override void EvaluateControlPoints()
	{
		super.EvaluateControlPoints();

		if (!PCC_Settings.IsActive())
			return;

		SCR_CampaignFaction opfor = m_Campaign.GetFactionByEnum(SCR_ECampaignFaction.OPFOR);
		opfor.SetVictoryTimestamp(null);
		opfor.SetPauseByBlockTimestamp(null);
	}
}

//------------------------------------------------------------------------------------------------
modded class SCR_CampaignMilitaryBaseComponent
{
	//------------------------------------------------------------------------------------------------
	//! Which bases OPFOR can capture must not depend on its random HQ: from HQWest on Arland it only covers one base, and
	//! the commander cannot build antennas. Vanilla makes the same exception for INDFOR. Players still need coverage.
	override bool IsHQRadioTrafficPossible(notnull SCR_CampaignFaction faction, SCR_ERadioCoverageStatus direction = SCR_ERadioCoverageStatus.RECEIVE)
	{
		if (PCC_Settings.IsActive())
		{
			SCR_GameModeCampaign campaign = SCR_GameModeCampaign.GetInstance();
			if (campaign && faction == campaign.GetFactionByEnum(SCR_ECampaignFaction.OPFOR))
				return true;
		}

		return super.IsHQRadioTrafficPossible(faction, direction);
	}

	//------------------------------------------------------------------------------------------------
	//! Includes soldiers that are not spawned because no player is near
	int PCC_GetDefenderCount()
	{
		int count;
		foreach (SCR_AIGroup group : m_aDefendersGroups)
		{
			if (!group)
				continue;

			if (group.IsDormant())
				count += group.GetDormantAliveCount();
			else
				count += group.GetAgentsCount();
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	void PCC_GetDefenderGroups(notnull array<SCR_AIGroup> groups)
	{
		foreach (SCR_AIGroup group : m_aDefendersGroups)
		{
			if (group)
				groups.Insert(group);
		}
	}

	//------------------------------------------------------------------------------------------------
	bool PCC_HasPatrols()
	{
		foreach (SCR_AmbientPatrolSpawnPointComponent patrol : m_aRemnants)
		{
			if (patrol && !patrol.IsEliminated())
				return true;
		}

		return false;
	}
}

//------------------------------------------------------------------------------------------------
//! Players only join BLUFOR. OPFOR has to stay a playable faction, radio coverage and capturing depend on it.
//! The server checks this for every request, the faction menu uses it to hide the button.
modded class SCR_CampaignFaction
{
	//------------------------------------------------------------------------------------------------
	override bool IsAvailableForPlayer(int playerCount = -1)
	{
		if (PCC_Settings.IsActive())
		{
			SCR_GameModeCampaign campaign = SCR_GameModeCampaign.GetInstance();
			if (campaign && this != campaign.GetFactionByEnum(SCR_ECampaignFaction.BLUFOR))
				return false;
		}

		return super.IsAvailableForPlayer(playerCount);
	}
}

//------------------------------------------------------------------------------------------------
//! Conflict bases can only be captured with a player present, so an AI side could never take one.
modded class SCR_CampaignSeizingComponent
{
	protected bool m_bPCC_Initialized;
	protected bool m_bPCC_RequiresPlayer;

	//------------------------------------------------------------------------------------------------
	//! Lifted for bases that OPFOR does not own. Its own bases keep the rule, BLUFOR needs a player there.
	override protected void EvaluatePrevailingFaction()
	{
		if (PCC_Settings.IsActive())
		{
			if (!m_bPCC_Initialized)
			{
				m_bPCC_RequiresPlayer = m_bCapturingRequiresPlayer;
				m_bPCC_Initialized = true;
			}

			SCR_GameModeCampaign campaign = SCR_GameModeCampaign.GetInstance();
			const bool isOpfor = campaign && m_Base && m_Base.GetFaction() == campaign.GetFactionByEnum(SCR_ECampaignFaction.OPFOR);
			m_bCapturingRequiresPlayer = m_bPCC_RequiresPlayer && isOpfor;
		}

		super.EvaluatePrevailingFaction();
	}
}
