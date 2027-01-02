//! One squad of the commander. Near players it has real soldiers, elsewhere it is a position and a number.
//! The group entity exists the whole time, only its members come and go.
class PCC_Squad
{
	protected static const ResourceName WAYPOINT_ATTACK = "{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et";
	protected static const ResourceName WAYPOINT_DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";

	protected SCR_AIGroup m_Group;
	protected AIWaypoint m_Waypoint;
	protected SCR_CampaignMilitaryBaseComponent m_Target;
	protected bool m_bDefend;
	protected bool m_bAlive;
	protected bool m_bHadMembers;
	protected vector m_vPosition;
	protected float m_fTimeAtTarget;
	protected int m_iId;
	protected ResourceName m_sPrefab;

	//------------------------------------------------------------------------------------------------
	static PCC_Squad Create(ResourceName prefab, vector position, int id)
	{
		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
		{
			Print("[PCC] Cannot load " + prefab, LogLevel.ERROR);
			return null;
		}

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = position;

		SCR_AIGroup.IgnoreSpawning(true);
		SCR_AIGroup group = SCR_AIGroup.Cast(GetGame().SpawnEntityPrefab(resource, GetGame().GetWorld(), params));
		if (!group)
		{
			SCR_AIGroup.IgnoreSpawning(false);
			return null;
		}

		PCC_Squad squad = new PCC_Squad(group, position, id);
		squad.m_sPrefab = prefab;
		return squad;
	}

	//------------------------------------------------------------------------------------------------
	void PCC_Squad(SCR_AIGroup group, vector position, int id)
	{
		m_Group = group;
		m_vPosition = position;
		m_iId = id;
		m_bAlive = true;

		m_Group.SetDeleteWhenEmpty(false);
		m_Group.SetLifecyclePolicy(SCR_EAIGroupLifecyclePolicy.Manual);
		m_Group.SetDormantCounts(m_Group.m_aUnitPrefabSlots.Count(), 0);
	}

	//------------------------------------------------------------------------------------------------
	bool IsAlive()
	{
		return m_bAlive;
	}

	//------------------------------------------------------------------------------------------------
	bool IsVirtual()
	{
		return !m_Group || m_Group.GetAgentsCount() == 0;
	}

	//------------------------------------------------------------------------------------------------
	int GetId()
	{
		return m_iId;
	}

	//------------------------------------------------------------------------------------------------
	ResourceName GetPrefab()
	{
		return m_sPrefab;
	}

	//------------------------------------------------------------------------------------------------
	int GetStrength()
	{
		if (!m_bAlive || !m_Group)
			return 0;

		if (m_Group.GetAgentsCount() > 0)
			return m_Group.GetAgentsCount();

		return Math.Max(0, m_Group.GetDormantAliveCount());
	}

	//------------------------------------------------------------------------------------------------
	vector GetPosition()
	{
		return m_vPosition;
	}

	//------------------------------------------------------------------------------------------------
	SCR_CampaignMilitaryBaseComponent GetTarget()
	{
		return m_Target;
	}

	//------------------------------------------------------------------------------------------------
	bool IsAtTarget()
	{
		return m_Target && vector.DistanceXZ(m_vPosition, m_Target.GetOwner().GetOrigin()) < PCC_Settings.ARRIVAL_DISTANCE;
	}

	//------------------------------------------------------------------------------------------------
	bool IsDefending()
	{
		return m_bDefend;
	}

	//------------------------------------------------------------------------------------------------
	//! \return False if the squad has no waypoint at the moment
	bool GetWaypointPosition(out vector position)
	{
		if (!m_Waypoint)
			return false;

		position = m_Waypoint.GetOrigin();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void SetTarget(notnull SCR_CampaignMilitaryBaseComponent target)
	{
		m_Target = target;
		m_fTimeAtTarget = 0;
		UpdateWaypoint(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Attack the target if the enemy owns it, otherwise defend it
	protected void UpdateWaypoint(bool force = false)
	{
		if (!m_Target || !m_Group)
			return;

		const bool defend = m_Target.GetFaction() == m_Group.GetFaction();
		array<AIWaypoint> waypoints = {};
		m_Group.GetWaypoints(waypoints);

		// The attack waypoint ends after some time, then the squad needs a new one.
		if (!force && defend == m_bDefend && !waypoints.IsEmpty())
			return;

		DeleteWaypoint();
		m_bDefend = defend;

		ResourceName prefab = WAYPOINT_ATTACK;
		if (defend)
			prefab = WAYPOINT_DEFEND;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = m_Target.GetOwner().GetOrigin();

		m_Waypoint = AIWaypoint.Cast(GetGame().SpawnEntityPrefab(Resource.Load(prefab), GetGame().GetWorld(), params));
		if (!m_Waypoint)
			return;

		HideFromSaveGame(m_Waypoint);
		m_Group.AddWaypoint(m_Waypoint);
	}

	//------------------------------------------------------------------------------------------------
	protected void DeleteWaypoint()
	{
		if (!m_Waypoint)
			return;

		if (m_Group)
			m_Group.RemoveWaypoint(m_Waypoint);

		SCR_EntityHelper.DeleteEntityAndChildren(m_Waypoint);
		m_Waypoint = null;
	}

	//------------------------------------------------------------------------------------------------
	//! \param playerDistance Distance to the nearest player
	//! \param enemyAtTarget True if living enemies stand at the target, so the fight there must be a real one
	void Update(float timeSlice, float playerDistance, bool enemyAtTarget)
	{
		if (!m_bAlive)
			return;

		if (!m_Group)
		{
			m_bAlive = false;
			return;
		}

		HideFromSaveGame(m_Group);
		UpdateWaypoint();

		const bool enemyNear = enemyAtTarget && m_Target && vector.DistanceXZ(m_vPosition, m_Target.GetOwner().GetOrigin()) < PCC_Settings.Get().GetSpawnDistanceMax();

		if (m_Group.GetAgentsCount() > 0)
		{
			m_bHadMembers = true;
			m_vPosition = m_Group.GetCenterOfMass();
			HideMembersFromSaveGame();

			if (playerDistance > PCC_Settings.Get().GetDespawnDistance() && !enemyNear && !PCC_Sight.IsVisible(m_vPosition))
				m_Group.DespawnMembers();
		}
		else if (m_bHadMembers && !m_Group.IsDormant())
		{
			m_bAlive = false;
			return;
		}
		else if ((playerDistance < PCC_Settings.Get().GetSpawnDistanceMax() || enemyNear) && IsOnLand(m_vPosition))
		{
			SpawnSoldiers(enemyNear);
		}
		else
		{
			MoveVirtually(timeSlice);
		}

		// Only counts while the enemy owns the base, so a base lost again is not retaken at once.
		if (IsAtTarget() && m_Target.GetFaction() != m_Group.GetFaction())
			m_fTimeAtTarget += timeSlice;
		else
			m_fTimeAtTarget = 0;
	}

	//------------------------------------------------------------------------------------------------
	//! \param farFromPlayers True for a fight against AI soldiers, which needs no player near
	//! Only out of sight. Without a hidden place nearby the squad waits where it is and tries again.
	protected void SpawnSoldiers(bool farFromPlayers)
	{
		vector position = m_vPosition;
		if (!PCC_Sight.FindHiddenPosition(position, farFromPlayers))
		{
			// A request from before may still wait in the queue of the game.
			ChimeraAIWorld aiWorld = ChimeraAIWorld.Cast(GetGame().GetAIWorld());
			if (aiWorld)
				aiWorld.PurgeSpawnRequestsForGroup(m_Group);

			return;
		}

		if (PCC_Sight.s_SelfTest && vector.DistanceXZ(position, m_vPosition) > 1)
			PCC_Sight.s_SelfTest.OnRelocated();

		m_vPosition = position;
		MoveGroup();
		m_Group.RequestSpawn();
	}

	//------------------------------------------------------------------------------------------------
	float GetTimeAtTarget()
	{
		return m_fTimeAtTarget;
	}

	//------------------------------------------------------------------------------------------------
	//! Losses of a fight that no player saw
	void ApplyVirtualLosses(int losses)
	{
		if (!m_Group || !IsVirtual())
			return;

		const int strength = GetStrength() - losses;
		if (strength <= 0)
		{
			m_bAlive = false;
			return;
		}

		m_Group.SetDormantCounts(strength, m_Group.m_aUnitPrefabSlots.Count() - strength);
	}

	//------------------------------------------------------------------------------------------------
	//! Straight towards the target. Roads and hills do not matter where nobody is looking.
	protected void MoveVirtually(float timeSlice)
	{
		if (!m_Target)
			return;

		const vector target = m_Target.GetOwner().GetOrigin();
		const float distance = vector.DistanceXZ(m_vPosition, target);
		const float step = PCC_Settings.VIRTUAL_SPEED * timeSlice;

		if (distance <= step)
			m_vPosition = target;
		else
			m_vPosition = m_vPosition + (target - m_vPosition) * (step / distance);

		MoveGroup();
	}

	//------------------------------------------------------------------------------------------------
	protected void MoveGroup()
	{
		m_vPosition[1] = Math.Max(0, GetGame().GetWorld().GetSurfaceY(m_vPosition[0], m_vPosition[2]));
		m_Group.SetOrigin(m_vPosition);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsOnLand(vector position)
	{
		BaseWorld world = GetGame().GetWorld();
		position[1] = world.GetSurfaceY(position[0], position[2]);
		return position[1] > 0.5 && !ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, position);
	}

	//------------------------------------------------------------------------------------------------
	//! The commander saves and restores its squads itself. Groups from the savegame would stand around without orders.
	protected static void HideFromSaveGame(IEntity entity)
	{
		PersistenceSystem persistence = PersistenceSystem.GetInstance();
		if (entity && persistence && persistence.IsTracked(entity))
			persistence.StopTracking(entity);
	}

	//------------------------------------------------------------------------------------------------
	protected void HideMembersFromSaveGame()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (agent)
				HideFromSaveGame(agent.GetControlledEntity());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Removes the squad without a trace. Bodies of fallen soldiers stay.
	void Delete()
	{
		m_bAlive = false;
		DeleteWaypoint();

		if (!m_Group)
			return;

		m_Group.DespawnMembers();
		SCR_EntityHelper.DeleteEntityAndChildren(m_Group);
		m_Group = null;
	}
}
