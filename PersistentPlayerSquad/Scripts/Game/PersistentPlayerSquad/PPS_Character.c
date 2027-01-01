//! Converts a living character to data and back.
class PPS_Character
{
	//------------------------------------------------------------------------------------------------
	static bool IsAlive(IEntity character)
	{
		if (!character)
			return false;

		CharacterControllerComponent controller = CharacterControllerComponent.Cast(character.FindComponent(CharacterControllerComponent));
		return controller && !controller.IsDead();
	}

	//------------------------------------------------------------------------------------------------
	static Faction GetFaction(notnull IEntity character)
	{
		FactionAffiliationComponent affiliation = FactionAffiliationComponent.Cast(character.FindComponent(FactionAffiliationComponent));
		if (!affiliation)
			return null;

		return affiliation.GetAffiliatedFaction();
	}

	//------------------------------------------------------------------------------------------------
	//! Everything is always captured, the config only decides what gets restored.
	static PPS_MemberData Capture(notnull IEntity character)
	{
		PPS_MemberData data = new PPS_MemberData();
		data.m_sPrefab = SCR_ResourceNameUtils.GetPrefabName(character);
		if (data.m_sPrefab.IsEmpty())
			return null;

		data.m_Identity = GetIdentity(character);
		PPS_Equipment.Capture(character, data);
		CaptureHealth(character, data);
		CaptureSkill(character, data);
		return data;
	}

	//------------------------------------------------------------------------------------------------
	//! Call at least one frame after spawning, the engine assigns the random faction identity in between.
	static void RestoreIdentityAndEquipment(notnull IEntity character, notnull PPS_MemberData data, notnull PPS_Config config)
	{
		if (config.m_bPersistIdentity)
			RestoreIdentity(character, data.m_Identity);

		if (config.m_bPersistEquipment)
		{
			const int failed = PPS_Equipment.Restore(character, data);
			if (failed > 0)
				PrintFormat("[PPS] %1 item(s) of %2 %3 could not be restored", failed, data.m_Identity.m_sName, data.m_Identity.m_sSurname, level: LogLevel.WARNING);
		}
	}

	//------------------------------------------------------------------------------------------------
	static PPS_IdentityData GetIdentity(notnull IEntity character)
	{
		PPS_IdentityData data = new PPS_IdentityData();
		CharacterIdentityComponent component = CharacterIdentityComponent.Cast(character.FindComponent(CharacterIdentityComponent));
		if (!component || !component.GetIdentity())
			return data;

		Identity identity = component.GetIdentity();
		data.m_sName = identity.GetName();
		data.m_sAlias = identity.GetAlias();
		data.m_sSurname = identity.GetSurname();

		VisualIdentity visual = identity.GetVisualIdentity();
		if (visual)
		{
			data.m_sHead = visual.GetHead();
			data.m_sBody = visual.GetBody();
		}

		SoundIdentity sound = identity.GetSoundIdentity();
		if (sound)
		{
			data.m_iVoiceId = sound.GetVoiceID();
			data.m_fVoicePitch = PPS_Voices.GetEnginePitch(character, sound);
		}

		return data;
	}

	//------------------------------------------------------------------------------------------------
	static void RestoreIdentity(notnull IEntity character, PPS_IdentityData data)
	{
		CharacterIdentityComponent component = CharacterIdentityComponent.Cast(character.FindComponent(CharacterIdentityComponent));
		if (!data || !component || !component.GetIdentity())
			return;

		// Build new objects. The current ones can be the instances shared by the whole faction.
		Identity current = component.GetIdentity();
		Identity identity = new Identity();
		identity.SetName(data.m_sName);
		identity.SetAlias(data.m_sAlias);
		identity.SetSurname(data.m_sSurname);

		VisualIdentity currentVisual = current.GetVisualIdentity();
		if (currentVisual)
		{
			VisualIdentity visual = new VisualIdentity();
			visual.SetMeshConfig(currentVisual.GetMeshConfig());
			visual.SetHead(PickValidPrefab(data.m_sHead, currentVisual.GetHead()));
			visual.SetBody(PickValidPrefab(data.m_sBody, currentVisual.GetBody()));
			identity.SetVisualIdentity(visual);
		}

		SoundIdentity sound = new SoundIdentity();
		sound.SetVoiceID(data.m_iVoiceId);
		sound.SetPitch(data.m_fVoicePitch);
		identity.SetSoundIdentity(sound);

		component.SetIdentity(identity);
	}

	//------------------------------------------------------------------------------------------------
	protected static ResourceName PickValidPrefab(ResourceName wanted, ResourceName fallback)
	{
		if (wanted.IsEmpty())
			return fallback;

		Resource resource = Resource.Load(wanted);
		if (resource && resource.IsValid())
			return wanted;

		return fallback;
	}

	//------------------------------------------------------------------------------------------------
	protected static void CaptureHealth(notnull IEntity character, notnull PPS_MemberData data)
	{
		SCR_CharacterDamageManagerComponent damageManager = SCR_CharacterDamageManagerComponent.Cast(character.FindComponent(SCR_CharacterDamageManagerComponent));
		if (!damageManager)
			return;

		array<HitZone> hitZones = {};
		damageManager.GetAllHitZones(hitZones);
		foreach (HitZone hitZone : hitZones)
		{
			PPS_HitZoneData hitZoneData = new PPS_HitZoneData();
			hitZoneData.m_sName = hitZone.GetName();
			hitZoneData.m_fHealth = hitZone.GetHealthScaled();
			hitZoneData.m_bBleeding = damageManager.FindDamageEffectOnHitZone(SCR_BleedingDamageEffect, hitZone) != null;

			// Only wounds are stored, everything else is at full health.
			if (hitZoneData.m_fHealth < 1 || hitZoneData.m_bBleeding)
				data.m_aHitZones.Insert(hitZoneData);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Call at least one frame after RestoreIdentityAndEquipment. Applied tourniquets have to be in place, and
	//! restored personal belongings must be registered or vanilla adds another set to unconscious characters.
	static void RestoreHealth(notnull IEntity character, notnull PPS_MemberData data)
	{
		SCR_CharacterDamageManagerComponent damageManager = SCR_CharacterDamageManagerComponent.Cast(character.FindComponent(SCR_CharacterDamageManagerComponent));
		if (!damageManager || !data.m_aHitZones || data.m_aHitZones.IsEmpty())
			return;

		foreach (PPS_HitZoneData hitZoneData : data.m_aHitZones)
		{
			HitZone hitZone = damageManager.GetHitZoneByName(hitZoneData.m_sName);
			if (hitZone)
				hitZone.SetHealthScaled(hitZoneData.m_fHealth);
		}

		// Bleeding rate depends on the health of the hit zone, so this has to be a second pass.
		bool bleeding;
		foreach (PPS_HitZoneData hitZoneData : data.m_aHitZones)
		{
			if (!hitZoneData.m_bBleeding)
				continue;

			SCR_CharacterHitZone hitZone = SCR_CharacterHitZone.Cast(damageManager.GetHitZoneByName(hitZoneData.m_sName));
			if (!hitZone)
				continue;

			damageManager.AddBleedingEffectOnHitZone(hitZone);
			bleeding = true;
		}

		// Normally started by taking damage. While bleeding, vanilla starts it once the bleeding stops.
		if (!bleeding)
			damageManager.RegenPhysicalHitZones();

		damageManager.UpdateConsciousness();
	}

	//------------------------------------------------------------------------------------------------
	protected static void CaptureSkill(notnull IEntity character, notnull PPS_MemberData data)
	{
		SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(character.FindComponent(SCR_AICombatComponent));
		if (!combat)
			return;

		data.m_iSkill = combat.GetAISkill();
		data.m_fPerceptionFactor = combat.GetPerceptionFactor();

		SCR_ChimeraCharacter member = SCR_ChimeraCharacter.Cast(character);
		if (!member)
			return;

		data.m_fExperience = member.m_fPPS_Experience;
		data.m_iKills = member.m_iPPS_Kills;
	}

	//------------------------------------------------------------------------------------------------
	//! Call at least one frame after spawning, the perception factor needs the initialized AI.
	static void RestoreSkill(notnull IEntity character, notnull PPS_MemberData data)
	{
		SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(character.FindComponent(SCR_AICombatComponent));
		if (!combat)
			return;

		if (data.m_iSkill != EAISkill.NONE)
			combat.SetAISkill(data.m_iSkill);

		if (data.m_fPerceptionFactor >= 0 && !float.AlmostEqual(data.m_fPerceptionFactor, combat.GetPerceptionFactor()))
			combat.SetPerceptionFactor(data.m_fPerceptionFactor);

		// The skill and perception above already contain the rewards for this experience.
		SCR_ChimeraCharacter member = SCR_ChimeraCharacter.Cast(character);
		if (!member)
			return;

		member.m_fPPS_Experience = data.m_fExperience;
		member.m_iPPS_Kills = data.m_iKills;
	}
}
