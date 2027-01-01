//! Keeps a soldier in place. Fighting, healing and running from danger are more important, investigating noises is not.
class PPS_HoldCoverBehavior : SCR_AIBehaviorBase
{
	protected static const float PRIORITY = 64.5; // Between PRIORITY_BEHAVIOR_MOVE_AND_INVESTIGATE and PRIORITY_BEHAVIOR_HEAL

	//------------------------------------------------------------------------------------------------
	void PPS_HoldCoverBehavior(SCR_AIUtilityComponent utility, SCR_AIActivityBase groupActivity)
	{
		m_sBehaviorTree = "AI/BehaviorTrees/Chimera/Soldier/Wait.bt";
		SetPriority(PRIORITY);
	}

	//------------------------------------------------------------------------------------------------
	override int GetCause()
	{
		return SCR_EAIBehaviorCause.SAFE;
	}
}

//------------------------------------------------------------------------------------------------
modded class SCR_AICombatMoveLogic_Attack
{
	//------------------------------------------------------------------------------------------------
	//! Soldiers in a fight move on after a while. Not if they were ordered to stay in cover. They still look for a new one
	//! if theirs no longer protects them from the enemy.
	override protected bool MoveToNextPosCondition()
	{
		if (m_Utility.HasActionOfType(PPS_HoldCoverBehavior))
			return false;

		return super.MoveToNextPosCondition();
	}
}

//------------------------------------------------------------------------------------------------
//! One soldier with the order to take cover
class PPS_CoverOrder
{
	protected static const float SEARCH_RADIUS = 30;
	protected static const float SEARCH_RADIUS_NO_ENEMY = 50;
	protected static const float TILE_STEP = 15; // Small enough to hit every navmesh tile in the area
	protected static const float MAX_LOAD_TIME_MS = 5000;
	protected static const float MAX_RUN_TIME_MS = 30000;
	protected static const float ARRIVED_DISTANCE = 0.9; // The game gives a cover up at 1 m
	protected static const float STOP_DISTANCE = 0.3;
	protected static const float LEFT_DISTANCE = 2.5;
	protected static const float RUN_PRIORITY = 150; // With the priority level of the player above a fight, below running from a grenade
	protected static const float HIGH_COVER = 0.85; // The game's limit for crouching behind it
	protected static const float MIN_ANGLE_COS = 0.7; // 45 degrees between the protected side and the enemy, as in the game
	protected static const float LOOK_TIME = 3;
	protected static const vector EYE_HEIGHT = "0 1.2 0";

	protected SCR_ChimeraAIAgent m_Agent;
	protected SCR_AIGroup m_Group;
	protected vector m_vDirection;
	protected vector m_vPlace;
	protected vector m_vThreat;
	protected float m_fRunUntil;
	protected float m_fLoadUntil;
	protected ref array<vector> m_aLoadingTiles = {};
	protected ref PPS_HoldCoverBehavior m_Hold;
	protected ref SCR_AIMoveIndividuallyBehavior m_Run;
	protected ref SCR_AICharacterStanceSetting_Range m_Prone;

	//------------------------------------------------------------------------------------------------
	//! \param[in] direction Where to expect the enemy if the group does not know of any
	void PPS_CoverOrder(notnull SCR_ChimeraAIAgent agent, notnull SCR_AIGroup group, vector direction)
	{
		m_Agent = agent;
		m_Group = group;
		m_vDirection = direction;
		m_Hold = new PPS_HoldCoverBehavior(agent.m_UtilityComponent, null);
		agent.m_UtilityComponent.AddAction(m_Hold);
		TakeCover();
	}

	//------------------------------------------------------------------------------------------------
	SCR_AIGroup GetGroup()
	{
		return m_Group;
	}

	//------------------------------------------------------------------------------------------------
	//! \return False if the order no longer applies
	bool Update()
	{
		ChimeraCharacter character = GetCharacter();
		if (!character || !m_Group || m_Agent.GetParentGroup() != m_Group || character.IsInVehicle())
			return false;

		CharacterControllerComponent controller = character.GetCharacterController();
		if (controller.GetLifeState() == ECharacterLifeState.DEAD)
			return false;

		const vector position = character.GetOrigin();
		if (m_Run)
		{
			// A finished run is removed, not always with the state COMPLETED.
			if (!m_Agent.m_UtilityComponent.HasActionOfType(SCR_AIMoveIndividuallyBehavior) || GetGame().GetWorld().GetWorldTime() > m_fRunUntil)
				Arrive(character);

			return true;
		}

		if (!m_aLoadingTiles.IsEmpty())
		{
			if (AreTilesLoaded(character) || GetGame().GetWorld().GetWorldTime() > m_fLoadUntil)
				Search(character);

			return true;
		}

		SCR_AIUtilityComponent utility = m_Agent.m_UtilityComponent;
		const bool isIdle = utility.GetExecutedAction() == m_Hold && controller.GetLifeState() == ECharacterLifeState.ALIVE;
		if (utility.m_CombatMoveState.IsInValidCover())
		{
			StayProne(false);
			m_vPlace = position; // Also if the soldier has chosen a better one during the fight.
			if (isIdle && utility.m_CombatMoveState.m_bExposedInCover)
				Hide(character);
		}
		else if (isIdle && (!m_Prone || vector.Distance(position, m_vPlace) > LEFT_DISTANCE))
		{
			TakeCover(); // The cover is lost, for example after running from a grenade.
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Cancel()
	{
		StopRun();
		StayProne(false);
		if (m_Hold)
			m_Hold.Complete();

		m_Hold = null;
	}

	//------------------------------------------------------------------------------------------------
	protected ChimeraCharacter GetCharacter()
	{
		if (!m_Agent || !m_Agent.m_UtilityComponent)
			return null;

		return ChimeraCharacter.Cast(m_Agent.GetControlledEntity());
	}

	//------------------------------------------------------------------------------------------------
	protected void StopRun()
	{
		if (!m_Run)
			return;

		const EAIActionState state = m_Run.GetActionState();
		if (state != EAIActionState.COMPLETED && state != EAIActionState.FAILED)
			m_Run.Complete();

		m_Run = null;
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeCover()
	{
		ChimeraCharacter character = GetCharacter();
		if (!character)
			return;

		StayProne(false);
		m_vPlace = character.GetOrigin();
		// The search skips reserved covers, but the one the soldier already has may be the best.
		m_Agent.m_UtilityComponent.m_CombatMoveState.ReleaseCover();
		RequestTiles(character);
		if (m_aLoadingTiles.IsEmpty())
			Search(character);
	}

	//------------------------------------------------------------------------------------------------
	//! Large maps load the navmesh and its covers only where soldiers have moved. Elsewhere no cover is found, not even
	//! next to a wall.
	protected void RequestTiles(notnull ChimeraCharacter character)
	{
		m_aLoadingTiles.Clear();
		m_fLoadUntil = GetGame().GetWorld().GetWorldTime() + MAX_LOAD_TIME_MS;
		NavmeshWorldComponent navmesh = GetNavmesh(character);
		if (!navmesh)
			return;

		const vector center = character.GetOrigin();
		for (float x = -SEARCH_RADIUS_NO_ENEMY; x <= SEARCH_RADIUS_NO_ENEMY; x += TILE_STEP)
		{
			for (float z = -SEARCH_RADIUS_NO_ENEMY; z <= SEARCH_RADIUS_NO_ENEMY; z += TILE_STEP)
			{
				const vector position = center + Vector(x, 0, z);
				if (!navmesh.IsTileLoaded(position) && (navmesh.IsTileRequested(position) || navmesh.LoadTileIn(position)))
					m_aLoadingTiles.Insert(position);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool AreTilesLoaded(notnull ChimeraCharacter character)
	{
		NavmeshWorldComponent navmesh = GetNavmesh(character);
		if (!navmesh)
			return true;

		foreach (vector position : m_aLoadingTiles)
		{
			if (!navmesh.IsTileLoaded(position))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected NavmeshWorldComponent GetNavmesh(notnull ChimeraCharacter character)
	{
		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(character.FindComponent(AIPathfindingComponent));
		if (!pathfinding)
			return null;

		return pathfinding.GetNavmeshComponent();
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindBestCover(notnull ChimeraCharacter character)
	{
		// Preferably a cover from which the enemy can be shot at.
		if (FindThreat(character.GetOrigin(), m_vThreat))
			return FindCover(character, SEARCH_RADIUS, MIN_ANGLE_COS, true) || FindCover(character, SEARCH_RADIUS, MIN_ANGLE_COS, false);

		// The direction is only a guess, so a cover that protects from another one is better than none.
		return FindCover(character, SEARCH_RADIUS_NO_ENEMY, MIN_ANGLE_COS, false) || FindCover(character, SEARCH_RADIUS_NO_ENEMY, -1, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void Search(notnull ChimeraCharacter character)
	{
		m_aLoadingTiles.Clear();
		m_vPlace = character.GetOrigin();
		if (!FindBestCover(character))
		{
			StayOutsideCover(character);
			return;
		}

		SCR_AIUtilityComponent utility = m_Agent.m_UtilityComponent;
		m_vPlace = utility.m_CombatMoveState.GetAssignedCover().GetPosition();
		m_fRunUntil = GetGame().GetWorld().GetWorldTime() + MAX_RUN_TIME_MS;
		m_Run = new SCR_AIMoveIndividuallyBehavior(utility, null, m_vPlace, RUN_PRIORITY, SCR_AIActionBase.PRIORITY_LEVEL_PLAYER, null, STOP_DISTANCE);
		utility.AddAction(m_Run);
	}

	//------------------------------------------------------------------------------------------------
	protected void Arrive(notnull ChimeraCharacter character)
	{
		StopRun();

		SCR_AICombatMoveState moveState = m_Agent.m_UtilityComponent.m_CombatMoveState;
		SCR_AICoverLock cover = moveState.GetAssignedCover();
		const vector position = character.GetOrigin();
		const bool inCover = cover && cover.IsValid() && vector.Distance(position, cover.GetPosition()) < ARRIVED_DISTANCE;
		m_vPlace = position;

		m_Agent.m_UtilityComponent.m_LookAction.LookAt(m_vThreat, SCR_AILookAction.PRIO_UNKNOWN_TARGET, LOOK_TIME);
		if (!inCover)
		{
			moveState.ReleaseCover();
			StayOutsideCover(character);
			return;
		}

		// One left over from a fight would give the cover up again.
		moveState.CancelRequest();
		moveState.m_bInCover = true;
		Hide(character);
	}

	//------------------------------------------------------------------------------------------------
	//! Behind the cover. The soldiers get up by themselves to shoot.
	protected void Hide(notnull ChimeraCharacter character)
	{
		SCR_AICombatMoveState moveState = m_Agent.m_UtilityComponent.m_CombatMoveState;
		SCR_AICoverLock cover = moveState.GetAssignedCover();
		moveState.m_bExposedInCover = false;
		if (cover.m_vCoverTallestPos[1] - cover.m_vCoverPos[1] > HIGH_COVER)
			SetStance(character, ECharacterStance.CROUCH);
		else
			SetStance(character, ECharacterStance.PRONE);
	}

	//------------------------------------------------------------------------------------------------
	protected void StayOutsideCover(notnull ChimeraCharacter character)
	{
		// Also replaces a movement the soldier has started during the fight.
		m_Agent.m_UtilityComponent.m_CombatMoveState.ApplyRequestChangeStanceOutsideCover(ECharacterStance.PRONE);
		StayProne(true);
		SetStance(character, ECharacterStance.PRONE);
	}

	//------------------------------------------------------------------------------------------------
	//! Otherwise the soldiers get up as soon as they start to fight or hear shots.
	protected void StayProne(bool enable)
	{
		if (enable == (m_Prone != null) || !m_Agent)
			return;

		SCR_AICharacterSettingsComponent settings = SCR_AICharacterSettingsComponent.Cast(m_Agent.FindComponent(SCR_AICharacterSettingsComponent));
		if (!settings)
			return;

		if (enable)
		{
			// This origin comes before COMMANDING, which the stance chosen by the player uses.
			m_Prone = SCR_AICharacterStanceSetting_Range.Create(SCR_EAISettingOrigin.WAYPOINT, SCR_EAIBehaviorCause.DANGER_MEDIUM, ECharacterStance.PRONE, ECharacterStance.PRONE);
			settings.AddCharacterSetting(m_Prone, false);
		}
		else
		{
			settings.RemoveSetting(m_Prone);
			m_Prone = null;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void SetStance(notnull ChimeraCharacter character, ECharacterStance stance)
	{
		CharacterControllerComponent controller = character.GetCharacterController();
		if (controller.GetLifeState() != ECharacterLifeState.ALIVE)
			return;

		// The player may have ordered a lower one.
		SCR_AICharacterSettingsComponent settings = SCR_AICharacterSettingsComponent.Cast(m_Agent.FindComponent(SCR_AICharacterSettingsComponent));
		if (settings)
		{
			SCR_AICharacterStanceSettingBase setting = SCR_AICharacterStanceSettingBase.Cast(settings.GetCurrentSetting(SCR_AICharacterStanceSettingBase));
			if (setting)
				stance = setting.GetStance(stance);
		}

		SCR_AIStanceHandling.SetStance(controller, stance);
	}

	//------------------------------------------------------------------------------------------------
	//! \return True if the group knows of an enemy, false if the threat is only a guess
	protected bool FindThreat(vector position, out vector threat)
	{
		threat = position + m_vDirection * 100 + EYE_HEIGHT;

		SCR_AIGroupUtilityComponent groupUtility = SCR_AIGroupUtilityComponent.Cast(m_Group.FindComponent(SCR_AIGroupUtilityComponent));
		if (!groupUtility || !groupUtility.m_Perception)
			return false;

		float nearest = float.MAX;
		foreach (SCR_AITargetInfo target : groupUtility.m_Perception.m_aTargets)
		{
			if (!target || (target.m_eCategory != EAITargetInfoCategory.DETECTED && target.m_eCategory != EAITargetInfoCategory.IDENTIFIED))
				continue;

			const float distance = vector.DistanceSq(target.m_vWorldPos, position);
			if (distance >= nearest)
				continue;

			nearest = distance;
			threat = target.m_vWorldPos + EYE_HEIGHT;
		}

		return nearest != float.MAX;
	}

	//------------------------------------------------------------------------------------------------
	//! Reserves the cover for this soldier.
	protected bool FindCover(notnull ChimeraCharacter character, float radius, float minAngleCos, bool seesThreat)
	{
		AIWorld aiWorld = GetGame().GetAIWorld();
		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(character.FindComponent(AIPathfindingComponent));
		if (!aiWorld || !pathfinding)
			return false;

		ChimeraCoverManagerComponent covers = ChimeraCoverManagerComponent.Cast(aiWorld.FindComponent(ChimeraCoverManagerComponent));
		if (!covers)
			return false;

		CoverQueryProperties query = new CoverQueryProperties();
		query.m_vSectorPos = character.GetOrigin();
		query.m_fSectorDistMax = radius;
		query.m_vThreatPos = m_vThreat;
		query.m_fCoverToThreatAngleCosMin = minAngleCos;
		query.m_bCheckVisibility = seesThreat;
		query.m_iMaxCoversToCheck = SCR_AIFindCover.MAX_COVERS_HIGH_PRIORITY;
		query.m_vNearestPolyHalfExtend = SCR_AIFindCover.NEAREST_POLY_HALF_EXTEND;
		query.m_fNmAreaCostScale = SCR_AIFindCover.NAVMESH_AREA_COST_SCALE;

		vector position, tallestPosition;
		int tileX, tileY, coverId;
		if (!covers.GetBestCover("Soldiers", pathfinding, query, position, tallestPosition, tileX, tileY, coverId))
			return false;

		m_Agent.m_UtilityComponent.m_CombatMoveState.AssignCover(new SCR_AICoverLock(tileX, tileY, coverId, position, tallestPosition));
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! Every soldier runs to the nearest cover, also out of a fight, and stays there until the next order.
[BaseContainerProps(), SCR_BaseGroupCommandTitleField("m_sCommandName")]
class PPS_FindCoverCommand : PPS_SquadCommand
{
	protected static const int UPDATE_INTERVAL_MS = 250;

	protected ref array<ref PPS_CoverOrder> m_aOrders = {};

	//------------------------------------------------------------------------------------------------
	override bool Apply(notnull SCR_AIGroup group, int playerId, vector targetPosition)
	{
		CancelOrders(group);

		// They would go on with the previous order as soon as they have reached their cover.
		array<AIWaypoint> waypoints = {};
		group.GetWaypoints(waypoints);
		foreach (AIWaypoint waypoint : waypoints)
		{
			group.RemoveWaypoint(waypoint);
		}

		const vector direction = GetDirection(group, playerId, targetPosition);
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!soldier || !soldier.m_UtilityComponent || !character || character.IsInVehicle())
				continue;

			if (character.GetCharacterController().GetLifeState() == ECharacterLifeState.ALIVE)
				m_aOrders.Insert(new PPS_CoverOrder(soldier, group, direction));
		}

		GetGame().GetCallqueue().Remove(UpdateOrders);
		GetGame().GetCallqueue().CallLater(UpdateOrders, UPDATE_INTERVAL_MS, true);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Where the player looks
	protected vector GetDirection(notnull SCR_AIGroup group, int playerId, vector targetPosition)
	{
		vector direction = vector.Forward;
		IEntity player = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
		if (player)
		{
			direction = player.GetTransformAxis(2);
			if (targetPosition != vector.Zero)
				direction = targetPosition - player.GetOrigin();
		}

		direction[1] = 0;
		return direction.Normalized();
	}

	//------------------------------------------------------------------------------------------------
	protected void CancelOrders(SCR_AIGroup group)
	{
		for (int i = m_aOrders.Count() - 1; i >= 0; i--)
		{
			if (m_aOrders[i].GetGroup() != group)
				continue;

			m_aOrders[i].Cancel();
			m_aOrders.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateOrders()
	{
		array<AIWaypoint> waypoints = {};
		for (int i = m_aOrders.Count() - 1; i >= 0; i--)
		{
			// Every other order to move has a waypoint.
			PPS_CoverOrder order = m_aOrders[i];
			if (order.GetGroup() && order.GetGroup().GetWaypoints(waypoints) == 0 && order.Update())
				continue;

			order.Cancel();
			m_aOrders.Remove(i);
		}

		if (m_aOrders.IsEmpty())
			GetGame().GetCallqueue().Remove(UpdateOrders);
	}
}
