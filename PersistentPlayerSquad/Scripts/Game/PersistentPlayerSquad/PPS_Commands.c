//! Additional orders in the vanilla command menu, see Configs/Commanding.
[BaseContainerProps(), SCR_BaseGroupCommandTitleField("m_sCommandName")]
class PPS_SquadCommand : SCR_BaseGroupCommand
{
	//------------------------------------------------------------------------------------------------
	//! Runs on the server and on all clients.
	override bool Execute(IEntity cursorTarget, IEntity groupEnt, vector targetPosition, int playerID, bool isClient)
	{
		SCR_AIGroup group = SCR_AIGroup.Cast(groupEnt);
		if (!isClient && (!group || !IsCommander(playerID, group) || !Apply(group, playerID, targetPosition)))
			return false;

		PrepareSound(playerID);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server only.
	bool Apply(notnull SCR_AIGroup group, int playerId, vector targetPosition)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Called before the player's voice line is played.
	protected void PrepareSound(int playerId);

	//------------------------------------------------------------------------------------------------
	//! The group is sent by the client, so it can be any group.
	static bool IsCommander(int playerId, notnull SCR_AIGroup group)
	{
		SCR_GroupsManagerComponent groupsManager = SCR_GroupsManagerComponent.GetInstance();
		if (!groupsManager)
			return false;

		SCR_AIGroup playerGroup = groupsManager.GetPlayerGroup(playerId);
		return playerGroup && playerGroup.IsPlayerLeader(playerId) && playerGroup.GetSlave() == group;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShown()
	{
		return CanBeShownInCurrentLifeState() && CanRoleShow();
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseGroupCommandTitleField("m_sCommandName")]
class PPS_FormationCommand : PPS_SquadCommand
{
	[Attribute(SCR_EAIGroupFormation.Wedge.ToString(), UIWidgets.ComboBox, enums: ParamEnumArray.FromEnum(SCR_EAIGroupFormation))]
	protected SCR_EAIGroupFormation m_eFormation;

	[Attribute("0", desc: "Voice line: 0 line, 1 wedge, 2 column, 3 double column")]
	protected int m_iVoiceLine;

	//------------------------------------------------------------------------------------------------
	override bool Apply(notnull SCR_AIGroup group, int playerId, vector targetPosition)
	{
		SCR_AIGroupSettingsComponent settings = SCR_AIGroupSettingsComponent.Cast(group.FindComponent(SCR_AIGroupSettingsComponent));
		AIGroupMovementComponent movement = AIGroupMovementComponent.Cast(group.FindComponent(AIGroupMovementComponent));
		if (!settings || !movement)
			return false;

		// Move orders read the formation from the settings, otherwise they go back to a wedge.
		settings.AddSetting(SCR_AIGroupFormationSetting.Create(SCR_EAISettingOrigin.COMMANDING, m_eFormation), false, true);

		// Following does not read the settings, and a running move order only does when it starts.
		const string name = typename.EnumToString(SCR_EAIGroupFormation, m_eFormation);
		AIFormationComponent formation = AIFormationComponent.Cast(group.FindComponent(AIFormationComponent));
		if (formation)
			formation.SetFormation(name);

		for (int i = 0; movement.GetMoveHandlerAgentCount(i) != -1; i++)
		{
			movement.SetFormationDefinition(i, name);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void PrepareSound(int playerId)
	{
		IEntity character = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
		if (!character)
			return;

		SignalsManagerComponent signals = SignalsManagerComponent.Cast(character.FindComponent(SignalsManagerComponent));
		if (signals)
			signals.SetSignalValue(signals.AddOrFindSignal("Formation"), m_iVoiceLine);
	}
}

//------------------------------------------------------------------------------------------------
//! The soldiers still choose their stance, but not a higher one than allowed.
[BaseContainerProps(), SCR_BaseGroupCommandTitleField("m_sCommandName")]
class PPS_StanceCommand : PPS_SquadCommand
{
	[Attribute(ECharacterStance.STAND.ToString(), UIWidgets.ComboBox, "Highest allowed stance", enums: ParamEnumArray.FromEnum(ECharacterStance))]
	protected ECharacterStance m_eHighestStance;

	//------------------------------------------------------------------------------------------------
	override bool Apply(notnull SCR_AIGroup group, int playerId, vector targetPosition)
	{
		SCR_AIGroupSettingsComponent settings = SCR_AIGroupSettingsComponent.Cast(group.FindComponent(SCR_AIGroupSettingsComponent));
		if (!settings)
			return false;

		if (m_eHighestStance == ECharacterStance.STAND)
		{
			settings.RemoveSettingsOfTypeAndOrigin(SCR_AICharacterStanceSettingBase, SCR_EAISettingOrigin.COMMANDING);
			ChangeStance(group);
			return true;
		}

		// The group passes it on to its members, also to those who join later. Not for DANGER_HIGH: soldiers have to
		// get up to run away from a grenade.
		settings.AddSetting(SCR_AICharacterStanceSetting_Range.Create(SCR_EAISettingOrigin.COMMANDING, SCR_EAIBehaviorCause.DANGER_MEDIUM, ECharacterStance.PRONE, m_eHighestStance), false, true);
		ChangeStance(group);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The soldiers only look at the settings when they start something new, which can take a while.
	protected void ChangeStance(notnull SCR_AIGroup group)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!soldier || !soldier.m_InfoComponent || !character || character.IsInVehicle())
				continue;

			CharacterControllerComponent controller = character.GetCharacterController();
			if (!controller || controller.GetLifeState() != ECharacterLifeState.ALIVE)
				continue;

			// The values rise from standing to prone.
			const ECharacterStance current = controller.GetStance();
			ECharacterStance stance = Math.Max(current, m_eHighestStance);
			if (m_eHighestStance == ECharacterStance.STAND)
				stance = SCR_AIStanceHandling.GetStanceFromThreat(soldier.m_InfoComponent.GetThreatState());

			if (stance != current)
				SCR_AIStanceHandling.SetStance(controller, stance);
		}
	}
}

//------------------------------------------------------------------------------------------------
class PPS_Withdrawal
{
	SCR_AIGroup m_Group;
	IEntity m_Leader;
	int m_iPlayerId;
	EAIGroupCombatMode m_ePreviousMode;
	int m_iSecondsLeft;
}

//------------------------------------------------------------------------------------------------
//! Breaks off a fight. Soldiers in danger ignore every move order as long as they may shoot, so they hold fire until
//! they have reached the player. Then they follow as usual, with the fire mode they had before.
[BaseContainerProps(), SCR_BaseGroupCommandTitleField("m_sCommandName")]
class PPS_FallBackCommand : SCR_FollowGroupCommand
{
	protected static const int CHECK_INTERVAL_MS = 1000;
	protected static const int MAX_SECONDS = 30;
	protected static const float ARRIVED_DISTANCE = 20;

	protected ref array<ref PPS_Withdrawal> m_aWithdrawals = {};

	//------------------------------------------------------------------------------------------------
	override bool Execute(IEntity cursorTarget, IEntity groupEnt, vector targetPosition, int playerID, bool isClient)
	{
		SCR_AIGroup group = SCR_AIGroup.Cast(groupEnt);
		if (!isClient && (!group || !PPS_SquadCommand.IsCommander(playerID, group)))
			return false;

		if (!super.Execute(cursorTarget, groupEnt, targetPosition, playerID, isClient))
			return false;

		if (!isClient)
			StartWithdrawal(group, GetGame().GetPlayerManager().GetPlayerControlledEntity(playerID), playerID);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server only. The group must already have the order to follow the leader.
	void StartWithdrawal(notnull SCR_AIGroup group, IEntity leader, int playerId)
	{
		SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(group.FindComponent(SCR_AIGroupUtilityComponent));
		if (!utility)
			return;

		PPS_Withdrawal withdrawal;
		foreach (PPS_Withdrawal running : m_aWithdrawals)
		{
			if (running.m_Group == group)
				withdrawal = running;
		}

		if (!withdrawal)
		{
			withdrawal = new PPS_Withdrawal();
			withdrawal.m_Group = group;
			withdrawal.m_ePreviousMode = utility.GetCombatModeExternal();
			m_aWithdrawals.Insert(withdrawal);
		}

		withdrawal.m_Leader = leader;
		withdrawal.m_iPlayerId = playerId;
		withdrawal.m_iSecondsLeft = MAX_SECONDS;
		utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);

		GetGame().GetCallqueue().Remove(UpdateWithdrawals);
		GetGame().GetCallqueue().CallLater(UpdateWithdrawals, CHECK_INTERVAL_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateWithdrawals()
	{
		for (int i = m_aWithdrawals.Count() - 1; i >= 0; i--)
		{
			PPS_Withdrawal withdrawal = m_aWithdrawals[i];
			withdrawal.m_iSecondsLeft--;
			if (withdrawal.m_Group && !IsOver(withdrawal))
				continue;

			m_aWithdrawals.Remove(i);
			if (withdrawal.m_Group)
				EndWithdrawal(withdrawal);
		}

		if (m_aWithdrawals.IsEmpty())
			GetGame().GetCallqueue().Remove(UpdateWithdrawals);
	}

	//------------------------------------------------------------------------------------------------
	//! \return False if the player has given another order
	protected bool HasOrder(notnull PPS_Withdrawal withdrawal)
	{
		array<AIWaypoint> waypoints = {};
		if (withdrawal.m_Group.GetWaypoints(waypoints) == 0)
			return false;

		SCR_EntityWaypoint waypoint = SCR_EntityWaypoint.Cast(waypoints[0]);
		return waypoint && waypoint.GetEntity() == withdrawal.m_Leader && waypoint.GetPriorityLevel() == SCR_AIActionBase.PRIORITY_LEVEL_PLAYER;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOver(notnull PPS_Withdrawal withdrawal)
	{
		// A new order, or the leader is gone.
		if (withdrawal.m_iSecondsLeft <= 0 || !withdrawal.m_Leader || !HasOrder(withdrawal))
			return true;

		const vector leaderPosition = withdrawal.m_Leader.GetOrigin();
		array<AIAgent> agents = {};
		withdrawal.m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter member = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!member)
				continue;

			// The unconscious cannot come, the others must not wait for them without shooting.
			CharacterControllerComponent controller = member.GetCharacterController();
			if (controller && controller.GetLifeState() == ECharacterLifeState.ALIVE && vector.Distance(member.GetOrigin(), leaderPosition) > ARRIVED_DISTANCE)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void EndWithdrawal(notnull PPS_Withdrawal withdrawal)
	{
		// Unless the player has chosen another fire mode in the meantime.
		SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(withdrawal.m_Group.FindComponent(SCR_AIGroupUtilityComponent));
		if (utility && utility.GetCombatModeExternal() == EAIGroupCombatMode.HOLD_FIRE)
			utility.SetCombatMode(withdrawal.m_ePreviousMode);

		if (!HasOrder(withdrawal))
			return;

		// The forced order would still keep them from fighting next to the player.
		SCR_CommandingManagerComponent commanding = SCR_CommandingManagerComponent.GetInstance();
		if (!commanding)
			return;

		SCR_BaseRadialCommand follow = commanding.FindCommand("follow");
		if (follow)
			follow.Execute(null, withdrawal.m_Group, vector.Zero, withdrawal.m_iPlayerId, false);
	}
}
