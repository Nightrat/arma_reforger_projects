enum PCC_ETestPhase
{
	VIRTUAL = 1,	//!< Retake a base far from all players, without real soldiers
	REAL = 2,		//!< Real soldiers walk into a lost base and capture it by the vanilla rules
	REINFORCE = 3,	//!< BLUFOR soldiers attack a base, a squad is sent and walks there
	SIGHT = 4,		//!< Patrols in view of a pretended player have to appear somewhere else, out of sight
	STRATEGY = 5	//!< After a failed attack the commander has to attack another base first and then return stronger
}

//------------------------------------------------------------------------------------------------
//! Plays one short situation without players for an automated check, started with -pccSelfTest <phase>.
//! See ConflictCommander_selftest.sh.
class PCC_SelfTest
{
	protected static const ResourceName BLUFOR_SQUAD = "{DDF3799FA1387848}Prefabs/Groups/BLUFOR/Group_US_RifleSquad.et";
	protected static const vector FAR_AWAY = "-5000 0 -5000";
	protected static const float SETTLE_TIME = 10;
	protected static const float TIME_FACTOR = 20;
	protected static const float TIMEOUT = 300;
	protected static const int SETTING_COUNT = 11;

	protected PCC_Commander m_Commander;
	protected SCR_GameModeCampaign m_Campaign;
	protected SCR_CampaignMilitaryBaseComponent m_Base;
	protected SCR_AIGroup m_Attackers;
	protected SCR_CampaignMilitaryBaseComponent m_OtherBase;
	protected SCR_CampaignMilitaryBaseComponent m_FirstTarget;
	protected int m_iFirstSquads;
	protected bool m_bOtherAttacked;
	protected vector m_vPlayer = FAR_AWAY;
	protected PCC_ETestPhase m_ePhase;
	protected float m_fRealTime;
	protected bool m_bRunning;
	protected bool m_bDone;
	protected int m_iSpawned;
	protected int m_iSpawnedVisible;
	protected int m_iRelocated;
	protected bool m_bSawSoldiers;
	protected bool m_bSettingsWork;
	protected ref array<SCR_AIGroup> m_aPatrols = {};
	protected float m_fSightEnd;
	protected float m_fFirstDistance;	//!< Where the squad got real soldiers [m]

	//------------------------------------------------------------------------------------------------
	void PCC_SelfTest(notnull PCC_Commander commander, notnull SCR_GameModeCampaign campaign)
	{
		m_Commander = commander;
		m_Campaign = campaign;

		string phase;
		System.GetCLIParam("pccSelfTest", phase);
		m_ePhase = phase.ToInt();
	}

	//------------------------------------------------------------------------------------------------
	//! \return Time to simulate. Runs faster while no real soldiers are involved.
	float Update(float timeSlice)
	{
		m_fRealTime += timeSlice;
		if (m_bDone || m_fRealTime < SETTLE_TIME)
			return timeSlice;

		if (!m_bRunning)
			StartPhase();

		if (!m_Base)
		{
			Finish("FAILED, no suitable base");
			return timeSlice;
		}

		PCC_Squad squad;
		foreach (PCC_Squad candidate : m_Commander.GetSquads())
		{
			if (candidate.GetTarget() == m_Base)
				squad = candidate;
		}

		if (squad && !squad.IsVirtual())
			m_bSawSoldiers = true;

		const bool isOpfor = m_Base.GetFaction() == m_Campaign.GetFactionByEnum(SCR_ECampaignFaction.OPFOR);
		const bool isNear = squad && vector.DistanceXZ(squad.GetPosition(), m_Base.GetOwner().GetOrigin()) < 250;

		switch (m_ePhase)
		{
			case PCC_ETestPhase.VIRTUAL:
				if (isOpfor && m_bSawSoldiers)
					Finish("FAILED, real soldiers were used");
				else if (isOpfor)
					Finish("passed");
				break;

			case PCC_ETestPhase.REAL:
				// The pretended player arrives together with the squad, that saves the long walk.
				if (isNear)
					m_vPlayer = m_Base.GetOwner().GetOrigin() + "300 0 0";

				if (isOpfor && m_bSawSoldiers)
					Finish("passed");
				else if (isOpfor)
					Finish("FAILED, taken without real soldiers");
				break;

			case PCC_ETestPhase.REINFORCE:
				if (!squad || squad.IsVirtual())
					break;

				// The way on foot takes minutes, coming closer is enough.
				if (m_fFirstDistance == 0)
					m_fFirstDistance = vector.DistanceXZ(squad.GetPosition(), m_Base.GetOwner().GetOrigin());
				else if (m_fFirstDistance - vector.DistanceXZ(squad.GetPosition(), m_Base.GetOwner().GetOrigin()) > 150)
					Finish("passed");
				break;

			case PCC_ETestPhase.STRATEGY:
				UpdateStrategy();
				break;

			case PCC_ETestPhase.SIGHT:
				foreach (SCR_AIGroup patrol : m_aPatrols)
				{
					if (patrol && patrol.GetAgentsCount() == 0)
						patrol.RequestSpawn();
				}

				if (m_fRealTime < m_fSightEnd)
					break;

				PCC_Commander.Log(string.Format("TEST %1 soldiers appeared, %2 of them in sight or at a wrong distance, %3 groups had to start elsewhere", m_iSpawned, m_iSpawnedVisible, m_iRelocated));
				if (m_iSpawned > 0 && m_iRelocated > 0 && m_iSpawnedVisible == 0)
					Finish("passed");
				else
					Finish("FAILED");
				break;
		}

		if (!m_bDone && m_fRealTime > TIMEOUT)
			Finish("FAILED, timeout");

		if (!m_bDone && (int)m_fRealTime % 30 == 0)
			LogState(squad);

		if (m_bSawSoldiers || m_bDone || m_ePhase == PCC_ETestPhase.SIGHT)
			return timeSlice;

		return timeSlice * TIME_FACTOR;
	}

	//------------------------------------------------------------------------------------------------
	protected void LogState(PCC_Squad squad)
	{
		string text = "no squad";
		if (squad)
			text = string.Format("squad %1, %2 soldiers, virtual %3, %4 m away", squad.GetId(), squad.GetStrength(), squad.IsVirtual(), Math.Round(vector.DistanceXZ(squad.GetPosition(), m_Base.GetOwner().GetOrigin())));

		PCC_Commander.Log(string.Format("TEST %1 s: %2, capture state %3, manpower %4", m_fRealTime, text, typename.EnumToString(SCR_EBaseCaptureState, m_Base.GetCaptureState()), Math.Floor(m_Commander.GetManpower())));
	}

	//------------------------------------------------------------------------------------------------
	protected void Finish(string result)
	{
		m_bDone = true;
		if (!m_bSettingsWork)
			result = "FAILED because of the settings, otherwise: " + result;

		if (!m_Commander.TestDebugMarkers())
			result = "FAILED because of the debug markers, otherwise: " + result;

		PCC_Commander.Log(string.Format("TEST %1 %2 after %3 s", typename.EnumToString(PCC_ETestPhase, m_ePhase), result, m_fRealTime));
		PCC_Commander.Log("TEST finished");
	}

	//------------------------------------------------------------------------------------------------
	protected void StartPhase()
	{
		m_bRunning = true;
		m_Commander.LogBases();
		m_bSettingsWork = TestSettings();

		// Not saved. Shows the markers during the whole test, Finish checks them.
		PCC_Settings.Get().m_bShowDebugMarker = true;

		SCR_CampaignFaction blufor = m_Campaign.GetFactionByEnum(SCR_ECampaignFaction.BLUFOR);
		SCR_CampaignFaction opfor = m_Campaign.GetFactionByEnum(SCR_ECampaignFaction.OPFOR);
		SCR_CampaignFaction attacker = opfor;
		if (m_ePhase == PCC_ETestPhase.REINFORCE)
			attacker = blufor;

		array<SCR_CampaignMilitaryBaseComponent> bases = {};
		m_Campaign.GetBaseManager().GetBases(bases, opfor);

		if (m_ePhase == PCC_ETestPhase.SIGHT)
			attacker = blufor;

		// Nearest to the HQ of the side that attacks, that side needs radio coverage to capture.
		float nearest = float.MAX;
		foreach (SCR_CampaignMilitaryBaseComponent base : bases)
		{
			if (!base.IsInitialized() || base.IsHQ() || base.GetType() != SCR_ECampaignBaseType.BASE || !base.IsHQRadioTrafficPossible(attacker))
				continue;

			const float distance = vector.DistanceXZ(base.GetOwner().GetOrigin(), attacker.GetMainBase().GetOwner().GetOrigin());
			if (distance >= nearest)
				continue;

			nearest = distance;
			m_Base = base;
		}

		if (!m_Base)
			return;

		PCC_Commander.Log(string.Format("TEST %1 uses %2", typename.EnumToString(PCC_ETestPhase, m_ePhase), PCC_Commander.GetName(m_Base)));
		if (m_ePhase == PCC_ETestPhase.SIGHT)
		{
			PreparePatrols();
			return;
		}

		if (m_ePhase == PCC_ETestPhase.STRATEGY)
		{
			StartStrategy(bases, blufor);
			return;
		}

		if (m_ePhase != PCC_ETestPhase.REINFORCE)
		{
			m_Base.SetFaction(blufor);
			return;
		}

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = m_Base.GetOwner().GetOrigin() + "15 0 0";
		m_Attackers = SCR_AIGroup.Cast(GetGame().SpawnEntityPrefab(Resource.Load(BLUFOR_SQUAD), GetGame().GetWorld(), params));
	}

	//------------------------------------------------------------------------------------------------
	//! Loses two bases of the same kind, so only distance and failures decide between them
	protected void StartStrategy(notnull array<SCR_CampaignMilitaryBaseComponent> bases, notnull SCR_CampaignFaction blufor)
	{
		foreach (SCR_CampaignMilitaryBaseComponent base : bases)
		{
			if (base != m_Base && base.IsInitialized() && !base.IsHQ() && base.GetType() == SCR_ECampaignBaseType.BASE && base.IsControlPoint() == m_Base.IsControlPoint())
				m_OtherBase = base;
		}

		if (!m_OtherBase)
		{
			Finish("FAILED, no second base");
			return;
		}

		const float before = m_Commander.GetManpowerPerMinute(1);
		m_Base.SetFaction(blufor);
		m_OtherBase.SetFaction(blufor);
		const float after = m_Commander.GetManpowerPerMinute(1);
		PCC_Commander.Log(string.Format("TEST also loses %1, manpower per minute %2 -> %3", PCC_Commander.GetName(m_OtherBase), before, after));
		if (after >= before)
			Finish("FAILED, lost bases do not reduce the manpower");
	}

	//------------------------------------------------------------------------------------------------
	//! Destroys the first attack. The next one has to go elsewhere, the one after that has to be larger.
	protected void UpdateStrategy()
	{
		int squads;
		foreach (PCC_Squad squad : m_Commander.GetSquads())
		{
			SCR_CampaignMilitaryBaseComponent target = squad.GetTarget();
			if (target != m_Base && target != m_OtherBase)
				continue;

			if (!m_FirstTarget)
				m_FirstTarget = target;

			if (target == m_FirstTarget)
				squads++;
			else if (m_Commander.GetFailures(m_FirstTarget) > 0)
				m_bOtherAttacked = true;
		}

		if (squads == 0)
			return;

		if (m_iFirstSquads == 0)
		{
			m_iFirstSquads = squads;
			foreach (PCC_Squad squad : m_Commander.GetSquads())
			{
				if (squad.GetTarget() == m_FirstTarget)
					squad.ApplyVirtualLosses(squad.GetStrength());
			}

			return;
		}

		PCC_Commander.Log(string.Format("TEST %1 attacked with %2 squads, then with %3, other base attacked in between: %4", PCC_Commander.GetName(m_FirstTarget), m_iFirstSquads, squads, m_bOtherAttacked));
		if (m_bOtherAttacked && squads > m_iFirstSquads)
			Finish("passed");
		else
			Finish("FAILED");
	}

	//------------------------------------------------------------------------------------------------
	//! Puts the pretended player where the most patrols would appear in sight, and makes them appear
	protected void PreparePatrols()
	{
		SCR_AmbientPatrolSystem patrolSystem = SCR_AmbientPatrolSystem.GetInstance();
		if (!patrolSystem)
			return;

		array<SCR_AmbientPatrolSpawnPointComponent> patrols = {};
		patrolSystem.GetPatrols(patrols);

		vector bestPosition;
		int best = -1;
		for (int i = 0; i < 16; i++)
		{
			const float angle = i * Math.PI2 / 16;
			vector position = m_Base.GetOwner().GetOrigin() + Vector(Math.Cos(angle) * 450, 0, Math.Sin(angle) * 450);
			position[1] = GetGame().GetWorld().GetSurfaceY(position[0], position[2]);
			if (!PCC_Squad.IsOnLand(position))
				continue;

			m_vPlayer = position;
			int visible;
			foreach (SCR_AmbientPatrolSpawnPointComponent patrol : patrols)
			{
				if (IsUsable(patrol) && PCC_Sight.IsVisible(patrol.GetOwner().GetOrigin()))
					visible++;
			}

			if (visible <= best)
				continue;

			best = visible;
			bestPosition = position;
		}

		m_vPlayer = bestPosition;
		ObserversSystem observers = ObserversSystem.Cast(GetGame().GetWorld().FindSystem(ObserversSystem));
		if (observers)
			observers.InsertObserverSP(7301, m_vPlayer[0], m_vPlayer[2], null);

		foreach (SCR_AmbientPatrolSpawnPointComponent patrol : patrols)
		{
			if (!IsUsable(patrol))
				continue;

			if (!patrol.GetIsSpawned())
				patrol.SpawnPatrol();

			if (patrol.GetSpawnedGroup())
				m_aPatrols.Insert(patrol.GetSpawnedGroup());
		}

		m_fSightEnd = m_fRealTime + 50;
		PCC_Commander.Log(string.Format("TEST %1 patrols in range, %2 of them at a visible place", m_aPatrols.Count(), best));
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsUsable(notnull SCR_AmbientPatrolSpawnPointComponent patrol)
	{
		const float distance = vector.DistanceXZ(patrol.GetOwner().GetOrigin(), m_vPlayer);
		return !patrol.IsEliminated() && distance > PCC_Settings.Get().m_fSpawnDistanceMin && distance < PCC_Settings.Get().GetSpawnDistanceMax();
	}

	//------------------------------------------------------------------------------------------------
	//! The list of the Game Master has to contain the settings of this addon next to the vanilla ones
	protected bool TestSettings()
	{
		Resource resource = Resource.Load("{F3D6C6D25642352C}Configs/Editor/AttributeLists/Edit.conf");
		if (!resource || !resource.IsValid())
			return false;

		BaseContainerList attributes = resource.GetResource().ToBaseContainer().GetObjectArray("m_aAttributes");
		int own, working;
		for (int i = 0; i < attributes.Count(); i++)
		{
			if (!attributes.Get(i).GetClassName().StartsWith("PCC_"))
				continue;

			own++;
			Managed setting = BaseContainerTools.CreateInstanceFromContainer(attributes.Get(i));
			PCC_SliderSetting slider = PCC_SliderSetting.Cast(setting);
			PCC_DebugMarkerSetting debugMarker = PCC_DebugMarkerSetting.Cast(setting);
			if ((slider && slider.Test(m_Commander)) || (debugMarker && debugMarker.Test(m_Commander)))
				working++;
			else
				PCC_Commander.Log("TEST setting does not work: " + attributes.Get(i).GetClassName());
		}

		PCC_Commander.Log(string.Format("TEST Game Master has %1 settings, %2 from this addon, %3 of them work", attributes.Count(), own, working));
		return own == SETTING_COUNT && working == own;
	}

	//------------------------------------------------------------------------------------------------
	void OnRelocated()
	{
		m_iRelocated++;
	}

	//------------------------------------------------------------------------------------------------
	void OnSoldierSpawned(vector position)
	{
		m_iSpawned++;
		const float distance = PCC_Sight.GetNearestEyeDistance(position);
		const bool tooFar = m_ePhase == PCC_ETestPhase.SIGHT && distance > PCC_Settings.Get().GetSpawnDistanceMax() + 30;
		if (!tooFar && !PCC_Sight.IsVisible(position, PCC_Settings.Get().m_fSpawnDistanceMin))
			return;

		m_iSpawnedVisible++;
		if (m_bRunning)
			PCC_Commander.Log(string.Format("TEST soldier appeared in sight or at a wrong distance, %1 m away", Math.Round(distance)));
	}

	//------------------------------------------------------------------------------------------------
	void GetPlayerPositions(notnull array<vector> positions)
	{
		positions.Insert(m_vPlayer);
	}
}
