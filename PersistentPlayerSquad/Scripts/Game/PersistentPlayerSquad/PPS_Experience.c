//! Experience is kept on the character, so it survives dismissing and recruiting again. Server only.
modded class SCR_ChimeraCharacter
{
	float m_fPPS_Experience;
	int m_iPPS_Kills;
}

//------------------------------------------------------------------------------------------------
//! Squad members gain experience from kills and combat time. It raises their skill and perception.
class PPS_Experience
{
	//! The aiming code only knows these levels, values in between have no effect.
	protected static const ref array<int> SKILLS = {
		EAISkill.NOOB,
		EAISkill.ROOKIE,
		EAISkill.REGULAR,
		EAISkill.VETERAN,
		EAISkill.EXPERT,
		EAISkill.CYLON
	};

	protected static const FactionKey CIVILIANS = "CIV";

	//------------------------------------------------------------------------------------------------
	//! \return True if an AI killed an enemy soldier. Kills by a Game Master controlling the AI do not count.
	static bool IsEnemyKill(notnull SCR_InstigatorContextData context)
	{
		if (context.GetVictimKillerRelation() != SCR_ECharacterDeathStatusRelations.KILLED_BY_ENEMY_AI)
			return false;

		SCR_ChimeraCharacter victim = SCR_ChimeraCharacter.Cast(context.GetVictimEntity());
		return victim && victim.GetFactionKey() != CIVILIANS;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsInCombat(notnull SCR_ChimeraCharacter character)
	{
		CharacterControllerComponent controller = character.GetCharacterController();
		if (!controller || controller.GetLifeState() != ECharacterLifeState.ALIVE)
			return false;

		AIControlComponent control = AIControlComponent.Cast(character.FindComponent(AIControlComponent));
		if (!control || !control.IsAIActivated())
			return false;

		SCR_ChimeraAIAgent agent = SCR_ChimeraAIAgent.Cast(control.GetAIAgent());
		return agent && agent.m_InfoComponent && agent.m_InfoComponent.GetThreatState() >= EAIThreatState.ALERTED;
	}

	//------------------------------------------------------------------------------------------------
	//! Rewards are added to the current values, so changes made by a Game Master are kept.
	static void Add(notnull SCR_ChimeraCharacter character, float amount, notnull PPS_Config config)
	{
		SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(character.FindComponent(SCR_AICombatComponent));
		if (!combat || amount <= 0)
			return;

		const float before = character.m_fPPS_Experience;
		const float after = before + amount;
		character.m_fPPS_Experience = after;

		const int perceptionGain = GetPerceptionBonus(after, config) - GetPerceptionBonus(before, config);
		if (perceptionGain > 0)
			combat.SetPerceptionFactor(combat.GetPerceptionFactor() + perceptionGain * 0.01);

		if (before < config.m_fExperienceFirstLevel && after >= config.m_fExperienceFirstLevel)
			RaiseSkill(character, combat, config);

		if (before < config.m_fExperienceSecondLevel && after >= config.m_fExperienceSecondLevel)
			RaiseSkill(character, combat, config);
	}

	//------------------------------------------------------------------------------------------------
	//! \return Experience needed for the next level, -1 if there is none
	static int GetNextLevel(float experience, int skill, notnull PPS_Config config)
	{
		if (GetNextSkill(skill, config) == skill)
			return -1;

		if (experience < config.m_fExperienceFirstLevel)
			return Math.Ceil(config.m_fExperienceFirstLevel);

		if (experience < config.m_fExperienceSecondLevel)
			return Math.Ceil(config.m_fExperienceSecondLevel);

		return -1;
	}

	//------------------------------------------------------------------------------------------------
	protected static void RaiseSkill(notnull SCR_ChimeraCharacter character, notnull SCR_AICombatComponent combat, notnull PPS_Config config)
	{
		const int current = combat.GetAISkill();
		const int next = GetNextSkill(current, config);
		if (next == current)
			return;

		combat.SetAISkill(next);
		PrintFormat("[PPS] Squad member reached %1 experience, skill %2 -> %3", Math.Floor(character.m_fPPS_Experience), current, next);
	}

	//------------------------------------------------------------------------------------------------
	//! \return The next level up to the configured maximum, or the same skill if there is none
	protected static int GetNextSkill(int skill, notnull PPS_Config config)
	{
		foreach (int next : SKILLS)
		{
			if (next > skill && next <= config.m_iExperienceMaxSkill)
				return next;
		}

		return skill;
	}

	//------------------------------------------------------------------------------------------------
	protected static int GetPerceptionBonus(float experience, notnull PPS_Config config)
	{
		if (config.m_fExperiencePerPerceptionPercent <= 0)
			return 0;

		return Math.Min(config.m_iExperienceMaxPerceptionBonus, Math.Floor(experience / config.m_fExperiencePerPerceptionPercent));
	}
}
