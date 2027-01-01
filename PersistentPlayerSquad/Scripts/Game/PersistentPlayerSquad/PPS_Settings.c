//! Server settings in the global attributes of the Game Master. Listed in Configs/Editor/AttributeLists/Edit.conf.
//! The game needs a separate class for every attribute.
class PPS_SettingAccess
{
	//------------------------------------------------------------------------------------------------
	//! \return Null where the settings must not be shown or changed, for example on clients
	static PPS_Config GetConfig(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		// Without a manager this is the savegame, but config.json is the only place for these settings.
		if (!manager || !manager.GetManager() || manager.GetManager().IsLimited())
			return null;

		SCR_BaseGameMode gameMode = SCR_BaseGameMode.Cast(item);
		if (!gameMode)
			return null;

		return gameMode.PPS_GetConfig();
	}

	//------------------------------------------------------------------------------------------------
	static void OnChanged(Managed item, SCR_AttributesManagerEditorComponent manager, SCR_EditorAttributeUIInfo info, string from, string to)
	{
		string name;
		if (info)
			name = info.GetName();

		SCR_BaseGameMode.Cast(item).PPS_OnSettingChanged(name, from, to, manager.GetManager().GetPlayerID());
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_BoolSetting : SCR_BaseEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	protected bool GetValue(notnull PPS_Config config);
	protected void SetValue(notnull PPS_Config config, bool value);

	//------------------------------------------------------------------------------------------------
	override bool IsSerializable()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		PPS_Config config = PPS_SettingAccess.GetConfig(item, manager);
		if (!config)
			return null;

		return SCR_BaseEditorAttributeVar.CreateBool(GetValue(config));
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		PPS_Config config = PPS_SettingAccess.GetConfig(item, manager);
		if (!config || !var || var.GetBool() == GetValue(config))
			return;

		const bool from = GetValue(config);
		SetValue(config, var.GetBool());
		PPS_SettingAccess.OnChanged(item, manager, m_UIInfo, from.ToString(), GetValue(config).ToString());
	}
}

//------------------------------------------------------------------------------------------------
//! Slider that also fits a value from config.json outside its normal range, so opening the menu does not change it.
class PPS_SettingSliderEntry : SCR_BaseEditorAttributeEntrySlider
{
	//------------------------------------------------------------------------------------------------
	void PPS_SettingSliderEntry(SCR_EditorAttributeBaseValues sliderValues)
	{
	}

	//------------------------------------------------------------------------------------------------
	void Include(float value)
	{
		m_fMin = Math.Min(m_fMin, value);
		m_fMax = Math.Max(m_fMax, value);
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_SliderSetting : SCR_BaseValueListEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	protected float GetValue(notnull PPS_Config config);
	protected void SetValue(notnull PPS_Config config, float value);

	//------------------------------------------------------------------------------------------------
	override bool IsSerializable()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override int GetEntries(notnull array<ref SCR_BaseEditorAttributeEntry> outEntries)
	{
		PPS_SettingSliderEntry entry = new PPS_SettingSliderEntry(m_baseValues);
		if (GetVariableOrCopy())
			entry.Include(GetVariableOrCopy().GetFloat());

		outEntries.Insert(entry);
		return outEntries.Count();
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		PPS_Config config = PPS_SettingAccess.GetConfig(item, manager);
		if (!config)
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(GetValue(config));
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		PPS_Config config = PPS_SettingAccess.GetConfig(item, manager);
		if (!config || !var)
			return;

		string format;
		float min, max, step;
		int decimals;
		m_baseValues.GetSliderValues(format, min, max, step, decimals);

		// The slider rounds to its steps, which alone is not a change.
		const float from = GetValue(config);
		if (Math.AbsFloat(var.GetFloat() - from) < step * 0.5)
			return;

		SetValue(config, Math.Max(min, var.GetFloat()));
		PPS_SettingAccess.OnChanged(item, manager, m_UIInfo, from.ToString(), GetValue(config).ToString());
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_MaxSkillSetting : SCR_BaseFloatValueHolderEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	override bool IsSerializable()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Shows the highest level that the configured number allows
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		PPS_Config config = PPS_SettingAccess.GetConfig(item, manager);
		if (!config)
			return null;

		int index;
		foreach (int i, SCR_EditorAttributeFloatStringValueHolder value : m_aValues)
		{
			if (value.GetFloatValue() <= config.m_iExperienceMaxSkill)
				index = i;
		}

		return SCR_BaseEditorAttributeVar.CreateInt(index);
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		PPS_Config config = PPS_SettingAccess.GetConfig(item, manager);
		float value;
		if (!config || !var || !ConvertIndexToValue(var.GetInt(), value) || value == config.m_iExperienceMaxSkill)
			return;

		const int from = config.m_iExperienceMaxSkill;
		config.m_iExperienceMaxSkill = value;
		PPS_SettingAccess.OnChanged(item, manager, m_UIInfo, from.ToString(), config.m_iExperienceMaxSkill.ToString());
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_PersistIdentitySetting : PPS_BoolSetting
{
	override protected bool GetValue(notnull PPS_Config config) { return config.m_bPersistIdentity; }
	override protected void SetValue(notnull PPS_Config config, bool value) { config.m_bPersistIdentity = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_PersistEquipmentSetting : PPS_BoolSetting
{
	override protected bool GetValue(notnull PPS_Config config) { return config.m_bPersistEquipment; }
	override protected void SetValue(notnull PPS_Config config, bool value) { config.m_bPersistEquipment = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_PersistHealthSetting : PPS_BoolSetting
{
	override protected bool GetValue(notnull PPS_Config config) { return config.m_bPersistHealth; }
	override protected void SetValue(notnull PPS_Config config, bool value) { config.m_bPersistHealth = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_PersistSkillSetting : PPS_BoolSetting
{
	override protected bool GetValue(notnull PPS_Config config) { return config.m_bPersistSkill; }
	override protected void SetValue(notnull PPS_Config config, bool value) { config.m_bPersistSkill = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_PersistPlayerIdentitySetting : PPS_BoolSetting
{
	override protected bool GetValue(notnull PPS_Config config) { return config.m_bPersistPlayerIdentity; }
	override protected void SetValue(notnull PPS_Config config, bool value) { config.m_bPersistPlayerIdentity = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_PersistPlayerEquipmentSetting : PPS_BoolSetting
{
	override protected bool GetValue(notnull PPS_Config config) { return config.m_bPersistPlayerEquipment; }
	override protected void SetValue(notnull PPS_Config config, bool value) { config.m_bPersistPlayerEquipment = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_AutosaveSetting : PPS_SliderSetting
{
	override protected float GetValue(notnull PPS_Config config) { return config.m_iAutosaveSeconds; }
	override protected void SetValue(notnull PPS_Config config, float value) { config.m_iAutosaveSeconds = Math.Round(value); }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_SpawnRadiusSetting : PPS_SliderSetting
{
	override protected float GetValue(notnull PPS_Config config) { return config.m_fSpawnRadius; }
	override protected void SetValue(notnull PPS_Config config, float value) { config.m_fSpawnRadius = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_ExperienceSetting : PPS_BoolSetting
{
	override protected bool GetValue(notnull PPS_Config config) { return config.m_bExperience; }
	override protected void SetValue(notnull PPS_Config config, bool value) { config.m_bExperience = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_KillXPSetting : PPS_SliderSetting
{
	override protected float GetValue(notnull PPS_Config config) { return config.m_fExperiencePerKill; }
	override protected void SetValue(notnull PPS_Config config, float value) { config.m_fExperiencePerKill = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_CombatXPSetting : PPS_SliderSetting
{
	override protected float GetValue(notnull PPS_Config config) { return config.m_fExperiencePerCombatMinute; }
	override protected void SetValue(notnull PPS_Config config, float value) { config.m_fExperiencePerCombatMinute = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_FirstLevelSetting : PPS_SliderSetting
{
	override protected float GetValue(notnull PPS_Config config) { return config.m_fExperienceFirstLevel; }
	override protected void SetValue(notnull PPS_Config config, float value) { config.m_fExperienceFirstLevel = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_SecondLevelSetting : PPS_SliderSetting
{
	override protected float GetValue(notnull PPS_Config config) { return config.m_fExperienceSecondLevel; }
	override protected void SetValue(notnull PPS_Config config, float value) { config.m_fExperienceSecondLevel = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_PerceptionXPSetting : PPS_SliderSetting
{
	override protected float GetValue(notnull PPS_Config config) { return config.m_fExperiencePerPerceptionPercent; }
	override protected void SetValue(notnull PPS_Config config, float value) { config.m_fExperiencePerPerceptionPercent = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PPS_PerceptionBonusSetting : PPS_SliderSetting
{
	override protected float GetValue(notnull PPS_Config config) { return config.m_iExperienceMaxPerceptionBonus; }
	override protected void SetValue(notnull PPS_Config config, float value) { config.m_iExperienceMaxPerceptionBonus = Math.Round(value); }
}
