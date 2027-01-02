//! What the commander remembers about its attacks on a base
class PCC_AttackRecord
{
	bool m_bActive;			//!< Squads are on their way or fighting
	int m_iFailures;		//!< Since OPFOR last held the base
	float m_fLastFailure;	//!< [s]
}

//------------------------------------------------------------------------------------------------
//! Leads OPFOR: reinforces bases under attack and counterattacks lost ones.
//! Only knows what its own bases report, never where players are. Player positions are used solely to decide
//! which squads need real soldiers and to keep them from appearing in sight, see PCC_Sight.
class PCC_Commander
{
	protected static const ref array<ResourceName> ATTACK_SQUADS = {
		"{E552DABF3636C2AD}Prefabs/Groups/OPFOR/Group_USSR_RifleSquad.et",
		"{30ED11AA4F0D41E5}Prefabs/Groups/OPFOR/Group_USSR_FireGroup.et"
	};
	protected static const ref array<ResourceName> DEFENCE_SQUADS = {
		"{30ED11AA4F0D41E5}Prefabs/Groups/OPFOR/Group_USSR_FireGroup.et",
		"{657590C1EC9E27D3}Prefabs/Groups/OPFOR/Group_USSR_LightFireTeam.et"
	};

	protected SCR_GameModeCampaign m_Campaign;
	protected SCR_CampaignFaction m_Opfor;
	protected SCR_CampaignFaction m_Blufor;
	protected ref array<ref PCC_Squad> m_aSquads = {};
	protected ref map<SCR_CampaignMilitaryBaseComponent, float> m_mLastReinforced = new map<SCR_CampaignMilitaryBaseComponent, float>();

	protected ref map<SCR_CampaignMilitaryBaseComponent, ref PCC_AttackRecord> m_mAttacks = new map<SCR_CampaignMilitaryBaseComponent, ref PCC_AttackRecord>();
	protected SCR_CampaignMilitaryBaseComponent m_SavingFor;	//!< Only to log it once

	protected float m_fManpower;
	protected float m_fTime;			//!< Time with players on the server [s]
	protected float m_fNextThink;
	protected float m_fNextCounterattack;
	protected int m_iNextSquadId = 1;

	protected ref PCC_DebugMarkers m_DebugMarkers = new PCC_DebugMarkers();
	protected ref PCC_SelfTest m_SelfTest;

	//------------------------------------------------------------------------------------------------
	void PCC_Commander(notnull SCR_GameModeCampaign campaign)
	{
		m_Campaign = campaign;
		PCC_Settings.Load();
		m_fManpower = PCC_Settings.Get().m_fManpowerStart;
		m_fNextCounterattack = PCC_Settings.Get().m_fCounterattackMinutes * 30;
		m_Opfor = campaign.GetFactionByEnum(SCR_ECampaignFaction.OPFOR);
		m_Blufor = campaign.GetFactionByEnum(SCR_ECampaignFaction.BLUFOR);

		if (System.IsCLIParam("pccSelfTest"))
			{
			m_SelfTest = new PCC_SelfTest(this, campaign);
			PCC_Sight.s_SelfTest = m_SelfTest;
		}

		GetGame().GetCallqueue().CallLater(Update, PCC_Settings.SQUAD_TICK * 1000, true);
		LogBases();
	}

	//------------------------------------------------------------------------------------------------
	void ~PCC_Commander()
	{
		PCC_Sight.s_SelfTest = null;
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Update);
	}

	//------------------------------------------------------------------------------------------------
	void OnSettingChanged(string name, float from, float to, int playerId)
	{
		Log(string.Format("%1 (player %2) changed setting '%3': %4 -> %5", GetGame().GetPlayerManager().GetPlayerName(playerId), playerId, name, from, to));
		PCC_Settings.Save();

		// A shorter interval starts now.
		m_fNextCounterattack = Math.Min(m_fNextCounterattack, m_fTime + PCC_Settings.Get().m_fCounterattackMinutes * 60);
		UpdateDebugMarkers();
	}

	//------------------------------------------------------------------------------------------------
	void UpdateDebugMarkers()
	{
		m_DebugMarkers.Update(m_aSquads, m_Campaign);
	}

	//------------------------------------------------------------------------------------------------
	//! For the self-test
	bool TestDebugMarkers()
	{
		return m_DebugMarkers.Test(m_aSquads, m_Campaign);
	}

	//------------------------------------------------------------------------------------------------
	protected void Update()
	{
		float timeSlice = PCC_Settings.SQUAD_TICK;
		if (m_SelfTest)
			timeSlice = m_SelfTest.Update(timeSlice);

		array<vector> players = {};
		GetPlayerPositions(players);

		// The war stands still on an empty server.
		if (players.IsEmpty())
			return;

		m_fTime += timeSlice;
		m_fManpower = Math.Min(PCC_Settings.Get().m_fManpowerMax, m_fManpower + GetManpowerPerMinute(players.Count()) * timeSlice / 60);

		UpdateSquads(timeSlice, players);
		UpdateAttacks();
		UpdateDebugMarkers();

		if (m_fTime < m_fNextThink)
			return;

		m_fNextThink = m_fTime + PCC_Settings.THINK_INTERVAL;
		ReinforceBases(players);
		Counterattack(players);
		UpdateDebugMarkers();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateSquads(float timeSlice, notnull array<vector> players)
	{
		for (int i = m_aSquads.Count() - 1; i >= 0; i--)
		{
			PCC_Squad squad = m_aSquads[i];
			const bool enemyAtTarget = squad.GetTarget() && HasEnemies(squad.GetTarget());
			squad.Update(timeSlice, GetNearestDistance(squad.GetPosition(), players), enemyAtTarget);

			if (squad.IsAlive())
				TakeBase(squad, enemyAtTarget);

			if (squad.IsAlive())
				continue;

			Log(string.Format("Squad %1 is destroyed", squad.GetId()));
			squad.Delete();
			m_aSquads.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! An attack has failed when all its squads are gone and OPFOR does not own the base
	protected void UpdateAttacks()
	{
		foreach (SCR_CampaignMilitaryBaseComponent base, PCC_AttackRecord record : m_mAttacks)
		{
			if (!base)
				continue;

			if (base.GetFaction() == m_Opfor)
			{
				record.m_bActive = false;
				record.m_iFailures = 0;
				continue;
			}

			if (!record.m_bActive || CountSquads(base) > 0)
				continue;

			record.m_bActive = false;
			record.m_iFailures++;
			record.m_fLastFailure = m_fTime;
			Log(string.Format("Attack on %1 failed, %2 in a row", GetName(base), record.m_iFailures));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Real squads capture bases by the normal rules. This covers relays, which vanilla AI groups do not take on
	//! their own, and bases far from all players.
	protected void TakeBase(notnull PCC_Squad squad, bool enemyAtTarget)
	{
		SCR_CampaignMilitaryBaseComponent target = squad.GetTarget();
		if (!target || target.IsHQ() || target.GetFaction() == m_Opfor || enemyAtTarget)
			return;

		if (squad.GetTimeAtTarget() < PCC_Settings.TAKEOVER_TIME)
			return;

		if (!squad.IsVirtual())
		{
			if (target.GetType() == SCR_ECampaignBaseType.RELAY)
				target.SetFaction(m_Opfor);

			return;
		}

		const int defenders = target.PCC_GetDefenderCount();
		const int strength = squad.GetStrength();
		squad.ApplyVirtualLosses(Math.Ceil(defenders * 0.7));
		if (defenders >= strength)
		{
			Log(string.Format("Squad %1 failed to take %2 from %3 defenders", squad.GetId(), GetName(target), defenders));
			return;
		}

		Log(string.Format("Squad %1 took %2", squad.GetId(), GetName(target)));
		target.SetFaction(m_Opfor);
	}

	//------------------------------------------------------------------------------------------------
	protected void ReinforceBases(notnull array<vector> players)
	{
		array<SCR_CampaignMilitaryBaseComponent> bases = {};
		m_Campaign.GetBaseManager().GetBases(bases, m_Opfor);

		const int wanted = 1 + players.Count() / 3;
		foreach (SCR_CampaignMilitaryBaseComponent base : bases)
		{
			if (!base.IsInitialized() || base.IsHQ() || !IsUnderAttack(base) || CountSquads(base) >= wanted)
				continue;

			float last;
			if (m_mLastReinforced.Find(base, last) && m_fTime - last < PCC_Settings.Get().m_fReinforceMinutes * 60)
				continue;

			if (SendSquad(base, DEFENCE_SQUADS, players))
				m_mLastReinforced.Set(base, m_fTime);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Counterattack(notnull array<vector> players)
	{
		if (m_fTime < m_fNextCounterattack)
			return;

		SCR_CampaignMilitaryBaseComponent target = SelectTarget();
		if (!target)
			return;

		const int wanted = GetAttackSquads(target, players.Count());
		int sent = CountSquads(target);

		// After a failure all squads have to go together. Reinforcements may use up the manpower, so it does not wait forever.
		const int missing = (wanted - sent) * PCC_Settings.SQUAD_SIZE;
		const bool isPatient = m_fTime < m_fNextCounterattack + PCC_Settings.Get().m_fCounterattackMinutes * 60;
		if (GetFailures(target) > 0 && isPatient && (missing > m_fManpower || CountSoldiers() + missing > GetSoldierLimit(players.Count())))
		{
			if (m_SavingFor != target)
				Log(string.Format("Saving manpower for %1 squads to attack %2", wanted, GetName(target)));

			m_SavingFor = target;
			return;
		}

		while (sent < wanted && SendSquad(target, ATTACK_SQUADS, players))
		{
			sent++;
		}

		// Without enough manpower it tries again at the next opportunity.
		if (sent == 0)
			return;

		PCC_AttackRecord record = m_mAttacks.Get(target);
		if (!record)
		{
			record = new PCC_AttackRecord();
			m_mAttacks.Set(target, record);
		}

		record.m_bActive = true;
		m_SavingFor = null;
		m_fNextCounterattack = m_fTime + PCC_Settings.Get().m_fCounterattackMinutes * 60;
		Log(string.Format("Counterattack on %1 with %2 squads", GetName(target), sent));
	}

	//------------------------------------------------------------------------------------------------
	//! One more squad for each failed attack, as far as the commander can ever afford it
	protected int GetAttackSquads(notnull SCR_CampaignMilitaryBaseComponent target, int playerCount)
	{
		const int normal = Math.ClampInt(1 + playerCount / 2, 1, 3);
		const int affordable = Math.Min(PCC_Settings.Get().m_fManpowerMax, GetSoldierLimit(playerCount)) / PCC_Settings.SQUAD_SIZE;
		const int stronger = Math.Min(normal + GetFailures(target), PCC_Settings.ATTACK_SQUADS_MAX);
		return Math.Max(normal, Math.Min(stronger, affordable));
	}

	//------------------------------------------------------------------------------------------------
	//! Fades with time, so the commander comes back later
	protected float GetFailurePenalty(notnull SCR_CampaignMilitaryBaseComponent base)
	{
		PCC_AttackRecord record = m_mAttacks.Get(base);
		if (!record || record.m_iFailures == 0)
			return 0;

		const float memory = PCC_Settings.Get().m_fCounterattackMinutes * 60 * PCC_Settings.FAILURE_MEMORY;
		const float remaining = 1 - (m_fTime - record.m_fLastFailure) / memory;
		return Math.Max(0, record.m_iFailures * PCC_Settings.FAILURE_PENALTY * remaining);
	}

	//------------------------------------------------------------------------------------------------
	//! Lost bases are ranked by value, minus the distance from the nearest own base and minus failed attacks.
	//! \return Null if there is none, or if the commander rather waits than repeat a failed attack so soon
	protected SCR_CampaignMilitaryBaseComponent SelectTarget()
	{
		array<SCR_CampaignMilitaryBaseComponent> bases = {};
		m_Campaign.GetBaseManager().GetBases(bases);

		SCR_CampaignMilitaryBaseComponent best;
		float bestScore = -float.MAX;
		foreach (SCR_CampaignMilitaryBaseComponent base : bases)
		{
			if (!base.IsInitialized() || base.IsHQ() || base.GetFaction() == m_Opfor || base.GetType() == SCR_ECampaignBaseType.SOURCE_BASE)
				continue;

			float score = 30;
			if (base.IsControlPoint())
				score = 60;
			else if (base.GetType() == SCR_ECampaignBaseType.RELAY)
				score = 20;

			score -= GetDistanceToOwnBase(base) * 0.02;
			const float penalty = GetFailurePenalty(base);
			score -= penalty;
			if (penalty > 0 && score <= 0)
				continue;

			if (score <= bestScore)
				continue;

			bestScore = score;
			best = base;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Uses a squad that is no longer needed where it is, or raises a new one at the nearest safe base
	protected bool SendSquad(notnull SCR_CampaignMilitaryBaseComponent target, notnull array<ResourceName> prefabs, notnull array<vector> players)
	{
		PCC_Squad squad = FindSpareSquad(target);
		if (squad)
		{
			squad.SetTarget(target);
			Log(string.Format("Squad %1 (%2 soldiers) is redirected to %3", squad.GetId(), squad.GetStrength(), GetName(target)));
			return true;
		}

		SCR_CampaignMilitaryBaseComponent source = FindSource(target, players);
		if (!source)
			return false;

		squad = PCC_Squad.Create(prefabs.GetRandomElement(), source.GetOwner().GetOrigin(), m_iNextSquadId);
		if (!squad)
			return false;

		const int cost = squad.GetStrength();
		if (cost > m_fManpower || CountSoldiers() + cost > GetSoldierLimit(players.Count()))
		{
			squad.Delete();
			return false;
		}

		m_iNextSquadId++;
		m_fManpower -= cost;
		m_aSquads.Insert(squad);
		squad.SetTarget(target);
		Log(string.Format("Squad %1 (%2 soldiers) moves from %3 to %4, manpower left: %5", squad.GetId(), cost, GetName(source), GetName(target), Math.Floor(m_fManpower)));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Nearest squad at a quiet base that has other defenders
	protected PCC_Squad FindSpareSquad(notnull SCR_CampaignMilitaryBaseComponent target)
	{
		const vector position = target.GetOwner().GetOrigin();
		PCC_Squad best;
		float bestDistance = float.MAX;
		foreach (PCC_Squad squad : m_aSquads)
		{
			SCR_CampaignMilitaryBaseComponent current = squad.GetTarget();
			if (!current || current == target || current.GetFaction() != m_Opfor || IsUnderAttack(current) || !squad.IsAtTarget())
				continue;

			if (CountSquads(current) < 2 && !current.PCC_HasPatrols())
				continue;

			const float distance = vector.DistanceXZ(squad.GetPosition(), position);
			if (distance >= bestDistance)
				continue;

			bestDistance = distance;
			best = squad;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_CampaignMilitaryBaseComponent FindSource(notnull SCR_CampaignMilitaryBaseComponent target, notnull array<vector> players)
	{
		array<SCR_CampaignMilitaryBaseComponent> bases = {};
		m_Campaign.GetBaseManager().GetBases(bases, m_Opfor);

		const vector position = target.GetOwner().GetOrigin();
		SCR_CampaignMilitaryBaseComponent best;
		float bestDistance = float.MAX;
		foreach (SCR_CampaignMilitaryBaseComponent base : bases)
		{
			if (!base.IsInitialized() || base == target || base.GetType() == SCR_ECampaignBaseType.RELAY || IsUnderAttack(base))
				continue;

			const vector basePosition = base.GetOwner().GetOrigin();
			if (GetNearestDistance(basePosition, players) < PCC_Settings.Get().m_fSpawnDistanceMin)
				continue;

			const float distance = vector.DistanceXZ(basePosition, position);
			if (distance >= bestDistance)
				continue;

			bestDistance = distance;
			best = base;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected float GetDistanceToOwnBase(notnull SCR_CampaignMilitaryBaseComponent target)
	{
		array<SCR_CampaignMilitaryBaseComponent> bases = {};
		m_Campaign.GetBaseManager().GetBases(bases, m_Opfor);

		float nearest = float.MAX;
		foreach (SCR_CampaignMilitaryBaseComponent base : bases)
		{
			if (base.IsInitialized() && base.GetType() != SCR_ECampaignBaseType.RELAY)
				nearest = Math.Min(nearest, vector.DistanceXZ(base.GetOwner().GetOrigin(), target.GetOwner().GetOrigin()));
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsUnderAttack(notnull SCR_CampaignMilitaryBaseComponent base)
	{
		return base.IsBeingCaptured() || base.AreEnemiesPresent() || base.GetCaptureState() != SCR_EBaseCaptureState.NONE;
	}

	//------------------------------------------------------------------------------------------------
	//! \return True if living BLUFOR soldiers, players or AI, stand in the base
	protected bool HasEnemies(notnull SCR_CampaignMilitaryBaseComponent base)
	{
		TagSystem tagSystem = TagSystem.Cast(GetGame().GetWorld().FindSystem(TagSystem));
		if (!tagSystem)
			return false;

		array<IEntity> characters = {};
		tagSystem.GetTagsInRange(characters, base.GetOwner().GetOrigin(), Math.Max(base.GetRadius(), PCC_Settings.ARRIVAL_DISTANCE), ETagCategory.Character);
		foreach (IEntity entity : characters)
		{
			SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(entity);
			if (!character || character.GetFaction() != m_Blufor)
				continue;

			CharacterControllerComponent controller = character.GetCharacterController();
			if (controller && !controller.IsDead())
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountSquads(notnull SCR_CampaignMilitaryBaseComponent target)
	{
		int count;
		foreach (PCC_Squad squad : m_aSquads)
		{
			if (squad.GetTarget() == target)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountSoldiers()
	{
		int count;
		foreach (PCC_Squad squad : m_aSquads)
		{
			count += squad.GetStrength();
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected int GetSoldierLimit(int playerCount)
	{
		return PCC_Settings.Get().m_iSoldiersMax + PCC_Settings.Get().m_iSoldiersMaxPerPlayer * playerCount;
	}

	//------------------------------------------------------------------------------------------------
	//! Shrinks with every base that OPFOR has lost
	float GetManpowerPerMinute(int playerCount)
	{
		const float full = PCC_Settings.Get().m_fManpowerPerMinute + PCC_Settings.Get().m_fManpowerPerMinuteAndPlayer * playerCount;
		const float min = PCC_Settings.Get().m_fManpowerMinPercent / 100;
		return full * (min + (1 - min) * GetHeldShare());
	}

	//------------------------------------------------------------------------------------------------
	//! \return Share of the bases in OPFOR hands, without headquarters and relays [0..1]
	protected float GetHeldShare()
	{
		array<SCR_CampaignMilitaryBaseComponent> bases = {};
		m_Campaign.GetBaseManager().GetBases(bases);

		float total, held;
		foreach (SCR_CampaignMilitaryBaseComponent base : bases)
		{
			if (!base.IsInitialized() || base.IsHQ() || base.GetType() != SCR_ECampaignBaseType.BASE)
				continue;

			total++;
			if (base.GetFaction() == m_Opfor)
				held++;
		}

		if (total == 0)
			return 1;

		return held / total;
	}

	//------------------------------------------------------------------------------------------------
	//! \return Failed attacks on a base since OPFOR last held it
	int GetFailures(notnull SCR_CampaignMilitaryBaseComponent base)
	{
		PCC_AttackRecord record = m_mAttacks.Get(base);
		if (!record)
			return 0;

		return record.m_iFailures;
	}

	//------------------------------------------------------------------------------------------------
	protected void GetPlayerPositions(notnull out array<vector> positions)
	{
		PlayerManager playerManager = GetGame().GetPlayerManager();
		array<int> playerIds = {};
		playerManager.GetPlayers(playerIds);
		foreach (int playerId : playerIds)
		{
			IEntity character = playerManager.GetPlayerControlledEntity(playerId);
			if (character)
				positions.Insert(character.GetOrigin());
		}

		if (m_SelfTest)
			m_SelfTest.GetPlayerPositions(positions);
	}

	//------------------------------------------------------------------------------------------------
	protected static float GetNearestDistance(vector position, notnull array<vector> others)
	{
		float nearest = float.MAX;
		foreach (vector other : others)
		{
			nearest = Math.Min(nearest, vector.DistanceXZ(position, other));
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	PCC_SavedCommander GetSavedState()
	{
		PCC_SavedCommander state = new PCC_SavedCommander();
		state.m_fManpower = m_fManpower;
		state.m_fTime = m_fTime;
		state.m_fNextCounterattack = m_fNextCounterattack;
		state.m_iNextSquadId = m_iNextSquadId;

		foreach (PCC_Squad squad : m_aSquads)
		{
			if (!squad.GetTarget() || squad.GetStrength() == 0)
				continue;

			state.m_aSquadIds.Insert(squad.GetId());
			state.m_aSquadPrefabs.Insert(squad.GetPrefab());
			state.m_aSquadStrengths.Insert(squad.GetStrength());
			state.m_aSquadPositions.Insert(squad.GetPosition());
			state.m_aSquadTargets.Insert(squad.GetTarget().GetOwner().GetOrigin());
		}

		foreach (SCR_CampaignMilitaryBaseComponent base, PCC_AttackRecord record : m_mAttacks)
		{
			if (!base)
				continue;

			state.m_aAttackBases.Insert(base.GetOwner().GetOrigin());
			state.m_aAttackFailures.Insert(record.m_iFailures);
			state.m_aAttackLastFailures.Insert(record.m_fLastFailure);
			state.m_aAttackActive.Insert(record.m_bActive);
		}

		foreach (SCR_CampaignMilitaryBaseComponent base, float time : m_mLastReinforced)
		{
			if (!base)
				continue;

			state.m_aReinforcedBases.Insert(base.GetOwner().GetOrigin());
			state.m_aReinforcedTimes.Insert(time);
		}

		if (m_SelfTest)
			LogState("Saved");

		return state;
	}

	//------------------------------------------------------------------------------------------------
	//! Continues a match from the savegame
	void Restore(notnull PCC_SavedCommander state)
	{
		m_fManpower = state.m_fManpower;
		m_fTime = state.m_fTime;
		m_fNextCounterattack = state.m_fNextCounterattack;
		m_iNextSquadId = state.m_iNextSquadId;

		foreach (int i, vector position : state.m_aAttackBases)
		{
			SCR_CampaignMilitaryBaseComponent base = FindBase(position);
			if (!base)
				continue;

			PCC_AttackRecord record = new PCC_AttackRecord();
			record.m_iFailures = state.m_aAttackFailures[i];
			record.m_fLastFailure = state.m_aAttackLastFailures[i];
			record.m_bActive = state.m_aAttackActive[i];
			m_mAttacks.Set(base, record);
		}

		foreach (int i, vector position : state.m_aReinforcedBases)
		{
			SCR_CampaignMilitaryBaseComponent base = FindBase(position);
			if (base)
				m_mLastReinforced.Set(base, state.m_aReinforcedTimes[i]);
		}

		foreach (int i, string prefab : state.m_aSquadPrefabs)
		{
			SCR_CampaignMilitaryBaseComponent target = FindBase(state.m_aSquadTargets[i]);
			if (!target)
				continue;

			PCC_Squad squad = PCC_Squad.Create(prefab, state.m_aSquadPositions[i], state.m_aSquadIds[i]);
			if (!squad)
				continue;

			squad.ApplyVirtualLosses(squad.GetStrength() - state.m_aSquadStrengths[i]);
			squad.SetTarget(target);
			m_aSquads.Insert(squad);
		}

		LogState("Continues the saved match");
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_CampaignMilitaryBaseComponent FindBase(vector position)
	{
		array<SCR_CampaignMilitaryBaseComponent> bases = {};
		m_Campaign.GetBaseManager().GetBases(bases);
		foreach (SCR_CampaignMilitaryBaseComponent base : bases)
		{
			if (vector.DistanceXZ(base.GetOwner().GetOrigin(), position) < 5)
				return base;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void LogState(string title)
	{
		Log(string.Format("%1: manpower %2, next counterattack in %3 s, next squad number %4", title, Math.Round(m_fManpower), Math.Round(m_fNextCounterattack - m_fTime), m_iNextSquadId));
		foreach (PCC_Squad squad : m_aSquads)
		{
			if (squad.GetTarget())
				Log(string.Format("- squad %1 with %2 soldiers at %3 on the way to %4", squad.GetId(), squad.GetStrength(), squad.GetPosition().ToString(false), GetName(squad.GetTarget())));
		}

		foreach (SCR_CampaignMilitaryBaseComponent base, PCC_AttackRecord record : m_mAttacks)
		{
			if (base)
				Log(string.Format("- %1: %2 failed attacks, last %3 s ago, attack running: %4", GetName(base), record.m_iFailures, Math.Round(m_fTime - record.m_fLastFailure), record.m_bActive));
		}
	}

	//------------------------------------------------------------------------------------------------
	float GetManpower()
	{
		return m_fManpower;
	}

	//------------------------------------------------------------------------------------------------
	array<ref PCC_Squad> GetSquads()
	{
		return m_aSquads;
	}

	//------------------------------------------------------------------------------------------------
	static string GetName(notnull SCR_CampaignMilitaryBaseComponent base)
	{
		return base.GetOwner().GetName();
	}

	//------------------------------------------------------------------------------------------------
	static void Log(string text)
	{
		Print("[PCC] " + text);
	}

	//------------------------------------------------------------------------------------------------
	void LogBases()
	{
		array<SCR_CampaignMilitaryBaseComponent> bases = {};
		m_Campaign.GetBaseManager().GetBases(bases);
		foreach (SCR_CampaignMilitaryBaseComponent base : bases)
		{
			if (!base.IsInitialized())
				continue;

			FactionKey owner;
			if (base.GetFaction())
				owner = base.GetFaction().GetFactionKey();

			Log(string.Format("Base %1: %2, %3, HQ %4, control point %5, patrols %6, BLUFOR radio %7, OPFOR radio %8", GetName(base), owner, typename.EnumToString(SCR_ECampaignBaseType, base.GetType()), base.IsHQ(), base.IsControlPoint(), base.PCC_HasPatrols(), base.IsHQRadioTrafficPossible(m_Blufor), base.IsHQRadioTrafficPossible(m_Opfor)));
		}
	}
}
