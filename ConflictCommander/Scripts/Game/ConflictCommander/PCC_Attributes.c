//! Server settings in the global attributes of the Game Master. Listed in Configs/Editor/AttributeLists/Edit.conf.
//! The game needs a separate class for every attribute.

//! Slider that also fits a value from config.json outside its normal range, so opening the menu does not change it.
class PCC_SliderEntry : SCR_BaseEditorAttributeEntrySlider
{
	//------------------------------------------------------------------------------------------------
	void PCC_SliderEntry(SCR_EditorAttributeBaseValues sliderValues)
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
class PCC_SliderSetting : SCR_BaseValueListEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	protected float GetValue(notnull PCC_Config config);
	protected void SetValue(notnull PCC_Config config, float value);

	//------------------------------------------------------------------------------------------------
	//! \return Null where the setting must not be shown or changed
	static PCC_Commander GetCommander(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		// Without a manager this is the savegame, but config.json is the only place for these settings.
		if (!manager || !manager.GetManager() || manager.GetManager().IsLimited())
			return null;

		SCR_GameModeCampaign campaign = SCR_GameModeCampaign.Cast(item);
		if (!campaign)
			return null;

		return campaign.PCC_GetCommander();
	}

	//------------------------------------------------------------------------------------------------
	override bool IsSerializable()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override int GetEntries(notnull array<ref SCR_BaseEditorAttributeEntry> outEntries)
	{
		PCC_SliderEntry entry = new PCC_SliderEntry(m_baseValues);
		if (GetVariableOrCopy())
			entry.Include(GetVariableOrCopy().GetFloat());

		outEntries.Insert(entry);
		return outEntries.Count();
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!GetCommander(item, manager))
			return null;

		return SCR_BaseEditorAttributeVar.CreateFloat(GetValue(PCC_Settings.Get()));
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		PCC_Commander commander = GetCommander(item, manager);
		if (commander && var)
			Apply(commander, var.GetFloat(), playerID);
	}

	//------------------------------------------------------------------------------------------------
	protected void Apply(notnull PCC_Commander commander, float value, int playerID)
	{
		string format;
		float min, max, step;
		int decimals;
		m_baseValues.GetSliderValues(format, min, max, step, decimals);

		// The slider rounds to its steps, which alone is not a change.
		PCC_Config config = PCC_Settings.Get();
		const float from = GetValue(config);
		if (Math.AbsFloat(value - from) < step * 0.5)
			return;

		SetValue(config, Math.Max(min, value));

		string name;
		if (m_UIInfo)
			name = m_UIInfo.GetName();

		commander.OnSettingChanged(name, from, GetValue(config), playerID);
	}

	//------------------------------------------------------------------------------------------------
	//! For the self-test: changes the setting by one step, reads config.json again and restores the old value
	bool Test(notnull PCC_Commander commander)
	{
		string format;
		float min, max, step;
		int decimals;
		m_baseValues.GetSliderValues(format, min, max, step, decimals);

		const float before = GetValue(PCC_Settings.Get());
		Apply(commander, before + step, 0);
		PCC_Settings.Load();
		const float changed = GetValue(PCC_Settings.Get());

		Apply(commander, before, 0);
		PCC_Settings.Load();
		const float restored = GetValue(PCC_Settings.Get());
		return Math.AbsFloat(changed - before - step) < 0.01 && Math.AbsFloat(restored - before) < 0.01;
	}
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PCC_SpawnMinSetting : PCC_SliderSetting
{
	override protected float GetValue(notnull PCC_Config config) { return config.m_fSpawnDistanceMin; }
	override protected void SetValue(notnull PCC_Config config, float value) { config.m_fSpawnDistanceMin = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PCC_SpawnMaxSetting : PCC_SliderSetting
{
	override protected float GetValue(notnull PCC_Config config) { return config.m_fSpawnDistanceMax; }
	override protected void SetValue(notnull PCC_Config config, float value) { config.m_fSpawnDistanceMax = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PCC_CounterattackSetting : PCC_SliderSetting
{
	override protected float GetValue(notnull PCC_Config config) { return config.m_fCounterattackMinutes; }
	override protected void SetValue(notnull PCC_Config config, float value) { config.m_fCounterattackMinutes = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PCC_ReinforceSetting : PCC_SliderSetting
{
	override protected float GetValue(notnull PCC_Config config) { return config.m_fReinforceMinutes; }
	override protected void SetValue(notnull PCC_Config config, float value) { config.m_fReinforceMinutes = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PCC_ManpowerRateSetting : PCC_SliderSetting
{
	override protected float GetValue(notnull PCC_Config config) { return config.m_fManpowerPerMinute; }
	override protected void SetValue(notnull PCC_Config config, float value) { config.m_fManpowerPerMinute = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PCC_ManpowerPlayerSetting : PCC_SliderSetting
{
	override protected float GetValue(notnull PCC_Config config) { return config.m_fManpowerPerMinuteAndPlayer; }
	override protected void SetValue(notnull PCC_Config config, float value) { config.m_fManpowerPerMinuteAndPlayer = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PCC_ManpowerMinSetting : PCC_SliderSetting
{
	override protected float GetValue(notnull PCC_Config config) { return config.m_fManpowerMinPercent; }
	override protected void SetValue(notnull PCC_Config config, float value) { config.m_fManpowerMinPercent = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PCC_ManpowerMaxSetting : PCC_SliderSetting
{
	override protected float GetValue(notnull PCC_Config config) { return config.m_fManpowerMax; }
	override protected void SetValue(notnull PCC_Config config, float value) { config.m_fManpowerMax = value; }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PCC_SoldiersSetting : PCC_SliderSetting
{
	override protected float GetValue(notnull PCC_Config config) { return config.m_iSoldiersMax; }
	override protected void SetValue(notnull PCC_Config config, float value) { config.m_iSoldiersMax = Math.Round(value); }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PCC_SoldiersPlayerSetting : PCC_SliderSetting
{
	override protected float GetValue(notnull PCC_Config config) { return config.m_iSoldiersMaxPerPlayer; }
	override protected void SetValue(notnull PCC_Config config, float value) { config.m_iSoldiersMaxPerPlayer = Math.Round(value); }
}

//------------------------------------------------------------------------------------------------
[BaseContainerProps(), SCR_BaseEditorAttributeCustomTitle()]
class PCC_DebugMarkerSetting : SCR_BaseEditorAttribute
{
	//------------------------------------------------------------------------------------------------
	override bool IsSerializable()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override SCR_BaseEditorAttributeVar ReadVariable(Managed item, SCR_AttributesManagerEditorComponent manager)
	{
		if (!PCC_SliderSetting.GetCommander(item, manager))
			return null;

		return SCR_BaseEditorAttributeVar.CreateBool(PCC_Settings.Get().m_bShowDebugMarker);
	}

	//------------------------------------------------------------------------------------------------
	override void WriteVariable(Managed item, SCR_BaseEditorAttributeVar var, SCR_AttributesManagerEditorComponent manager, int playerID)
	{
		PCC_Commander commander = PCC_SliderSetting.GetCommander(item, manager);
		if (commander && var)
			Apply(commander, var.GetBool(), playerID);
	}

	//------------------------------------------------------------------------------------------------
	protected void Apply(notnull PCC_Commander commander, bool value, int playerID)
	{
		PCC_Config config = PCC_Settings.Get();
		const bool from = config.m_bShowDebugMarker;
		if (value == from)
			return;

		string name;
		if (m_UIInfo)
			name = m_UIInfo.GetName();

		config.m_bShowDebugMarker = value;
		commander.OnSettingChanged(name, from, value, playerID);
	}

	//------------------------------------------------------------------------------------------------
	//! For the self-test, like PCC_SliderSetting.Test
	bool Test(notnull PCC_Commander commander)
	{
		const bool before = PCC_Settings.Get().m_bShowDebugMarker;
		Apply(commander, !before, 0);
		PCC_Settings.Load();
		const bool changed = PCC_Settings.Get().m_bShowDebugMarker;

		Apply(commander, before, 0);
		PCC_Settings.Load();
		return changed != before && PCC_Settings.Get().m_bShowDebugMarker == before;
	}
}
