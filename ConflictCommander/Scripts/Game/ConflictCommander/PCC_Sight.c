//! Keeps Soviet soldiers from appearing or vanishing where a player could see it
class PCC_Sight
{
	protected static const float EYE_HEIGHT = 1.7;
	protected static const float NEAR_COVER = 15;		//!< Cover this close to a player does not count, one step is enough to look past it [m]
	protected static const float GROUP_SIZE = 12;		//!< [m]
	protected static const int DIRECTIONS = 8;
	protected static const ref array<float> SEARCH_DISTANCES = {40, 80, 130, 200, 300, 400};

	static ref PCC_SelfTest s_SelfTest;					//!< Adds a pretended player

	//------------------------------------------------------------------------------------------------
	protected static void GetEyes(notnull out array<vector> eyes)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<int> playerIds = {};
		playerManager.GetPlayers(playerIds);
		foreach (int playerId : playerIds)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(playerManager.GetPlayerControlledEntity(playerId));
			if (character)
				eyes.Insert(character.EyePosition());
		}

		if (!s_SelfTest)
			return;

		array<vector> positions = {};
		s_SelfTest.GetPlayerPositions(positions);
		foreach (vector position : positions)
		{
			eyes.Insert(position + Vector(0, EYE_HEIGHT, 0));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsPointVisible(vector point, vector eye)
	{
		BaseWorld world = GetGame().GetWorld();
		const float distance = vector.Distance(eye, point);
		if (distance <= NEAR_COVER * 2)
			return true;

		vector start = eye + (point - eye) * (NEAR_COVER / distance);
		start[1] = Math.Max(start[1], world.GetSurfaceY(start[0], start[2]) + EYE_HEIGHT);

		TraceParam trace = new TraceParam();
		trace.Start = start;
		trace.End = point;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		trace.LayerMask = EPhysicsLayerDefs.Projectile;
		return world.TraceMove(trace, null) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	//! \return True if a player could see a soldier at this position, or is closer than the minimum distance
	static bool IsVisible(vector position, float minDistance = 0, float groupSize = 0)
	{
		array<vector> eyes = {};
		GetEyes(eyes);
		if (eyes.IsEmpty())
			return false;

		BaseWorld world = GetGame().GetWorld();
		array<vector> offsets = {vector.Zero};
		if (groupSize > 0)
			offsets = {vector.Zero, Vector(groupSize, 0, 0), Vector(-groupSize, 0, 0), Vector(0, 0, groupSize), Vector(0, 0, -groupSize)};

		foreach (vector eye : eyes)
		{
			const float distance = vector.DistanceXZ(eye, position);
			if (distance < minDistance)
				return true;

			if (distance > PCC_Settings.SIGHT_DISTANCE)
				continue;

			foreach (vector offset : offsets)
			{
				vector point = position + offset;
				if (groupSize > 0)
					point[1] = world.GetSurfaceY(point[0], point[2]);

				point[1] = point[1] + EYE_HEIGHT;
				if (IsPointVisible(point, eye))
					return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Enough room for a whole squad out of sight, between the minimum and maximum distance to the nearest player
	//! \param anyDistance Ignore the maximum
	static bool CanSpawn(vector position, bool anyDistance = false)
	{
		if (!anyDistance && GetNearestEyeDistance(position) > PCC_Settings.Get().GetSpawnDistanceMax())
			return false;

		return !IsVisible(position, PCC_Settings.Get().m_fSpawnDistanceMin + GROUP_SIZE, GROUP_SIZE);
	}

	//------------------------------------------------------------------------------------------------
	static float GetNearestEyeDistance(vector position)
	{
		array<vector> eyes = {};
		GetEyes(eyes);
		float nearest = float.MAX;
		foreach (vector eye : eyes)
		{
			nearest = Math.Min(nearest, vector.DistanceXZ(eye, position));
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in,out] position Wanted position, moved to the nearest hidden one
	//! \return False if there is none
	static bool FindHiddenPosition(inout vector position, bool anyDistance = false)
	{
		if (CanSpawn(position, anyDistance))
			return true;

		const float firstAngle = Math.RandomFloat(0, Math.PI2);
		foreach (float distance : SEARCH_DISTANCES)
		{
			for (int i = 0; i < DIRECTIONS; i++)
			{
				const float angle = firstAngle + i * Math.PI2 / DIRECTIONS;
				vector candidate = position + Vector(Math.Cos(angle) * distance, 0, Math.Sin(angle) * distance);
				candidate[1] = GetGame().GetWorld().GetSurfaceY(candidate[0], candidate[2]);
				if (!PCC_Squad.IsOnLand(candidate) || !CanSpawn(candidate, anyDistance))
					continue;

				position = candidate;
				return true;
			}
		}

		return false;
	}
}

//------------------------------------------------------------------------------------------------
//! The vanilla patrols only look at the distance
modded class SCR_AIGroup
{
	//------------------------------------------------------------------------------------------------
	protected bool PCC_IsPatrol()
	{
		if (m_eLifecyclePolicy != SCR_EAIGroupLifecyclePolicy.ProximityDriven || !Replication.IsServer() || !PCC_Settings.IsActive())
			return false;

		SCR_GameModeCampaign campaign = SCR_GameModeCampaign.GetInstance();
		return campaign && GetFaction() && GetFaction() == campaign.GetFactionByEnum(SCR_ECampaignFaction.OPFOR);
	}

	//------------------------------------------------------------------------------------------------
	//! Starts at a hidden place nearby and walks to its post. Without one, the group asks again every second.
	override void RequestSpawn(int slotsWanted = -1, float observerRange = 0)
	{
		if (GetAgentsCount() == 0 && PCC_IsPatrol())
		{
			vector position = GetOrigin();
			if (!PCC_Sight.FindHiddenPosition(position))
				return;

			if (vector.DistanceXZ(position, GetOrigin()) > 1)
			{
				SetOrigin(position);
				if (PCC_Sight.s_SelfTest)
					PCC_Sight.s_SelfTest.OnRelocated();
			}
		}

		super.RequestSpawn(slotsWanted, observerRange);
	}

	//------------------------------------------------------------------------------------------------
	//! Patrols use the distances of this addon. Soldiers out of range stay as long as a player can see them, for example
	//! through a scope.
	override protected void LifecycleTick()
	{
		if (PCC_IsPatrol())
		{
			m_fSpawnDistance = PCC_Settings.Get().GetSpawnDistanceMax();
			m_fDespawnDistance = PCC_Settings.Get().GetDespawnDistance();
		}

		if (GetAgentsCount() > 0 && PCC_IsPatrol() && !HasObserverInRange(m_fDespawnDistance) && PCC_Sight.IsVisible(GetCenterOfMass()))
			return;

		super.LifecycleTick();
	}

	//------------------------------------------------------------------------------------------------
	override protected bool SpawnGroupMember(bool snapToTerrain, int index, ResourceName res, bool editMode, bool isLast)
	{
		const bool done = super.SpawnGroupMember(snapToTerrain, index, res, editMode, isLast);
		if (!PCC_Sight.s_SelfTest || !done)
			return done;

		array<AIAgent> agents = {};
		GetAgents(agents);
		if (!agents.IsEmpty() && agents[agents.Count() - 1].GetControlledEntity())
			PCC_Sight.s_SelfTest.OnSoldierSpawned(agents[agents.Count() - 1].GetControlledEntity().GetOrigin());

		return done;
	}
}
