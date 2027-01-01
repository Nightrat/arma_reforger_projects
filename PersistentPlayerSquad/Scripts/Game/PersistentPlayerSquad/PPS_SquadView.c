//! What the squad window and the player window show. Built on the server and sent to the owning player as json, one message per member.

enum PPS_ESquadViewState
{
	NO_PLAYER_ID,
	NOT_READY,	//!< No character, no group or not the group leader
	RESTORING,
	ACTIVE
}

//------------------------------------------------------------------------------------------------
//! Flags for the player window
enum PPS_EPlayerView
{
	NO_PLAYER_ID = 1,
	READY = 2,				//!< Has a living character that is tracked
	SAVES_FACE = 4,			//!< The face can be chosen
	SAVES_LOADOUT = 8,
	OTHER_FACE_EDITOR = 16,	//!< SH-IdentityEditor is loaded
	FILE_ERROR = 32
}

//------------------------------------------------------------------------------------------------
class PPS_ItemCountView
{
	string m_sName; //!< Localization key, every player sees their own language
	int m_iCount;
}

//------------------------------------------------------------------------------------------------
class PPS_WeaponView
{
	string m_sName;
	int m_iAmmo = -1; //!< Loaded rounds, -1 = no magazine
	int m_iMaxAmmo;
}

//------------------------------------------------------------------------------------------------
class PPS_MemberView
{
	int m_iId;								//!< RplId, to rename the member
	string m_sName;
	string m_sAlias;
	string m_sSurname;
	int m_iSkill;							//!< EAISkill
	int m_iPerception = -1;					//!< Percent, 100 = normal, -1 = unknown
	int m_iExperience = -1;					//!< -1 = turned off
	int m_iNextLevel = -1;					//!< Experience needed, -1 = highest level
	int m_iKills;
	bool m_bUnconscious;
	int m_iBlood = 100;						//!< Percent, in steps of 5 so that bleeding does not cause constant updates
	ref array<int> m_aWounds = {};			//!< ECharacterHitZoneGroup
	ref array<int> m_aBleeding = {};		//!< ECharacterHitZoneGroup
	ref array<int> m_aTourniquets = {};		//!< ECharacterHitZoneGroup
	ref array<ref PPS_WeaponView> m_aWeapons = {};
	ref array<ref PPS_ItemCountView> m_aWorn = {};
	ref array<ref PPS_ItemCountView> m_aCarried = {};

	//------------------------------------------------------------------------------------------------
	static string ToJson(notnull PPS_MemberView view)
	{
		JsonSaveContext context = new JsonSaveContext();
		context.EnableTypeDiscriminator(false);
		context.WriteValue("member", view);
		return context.SaveToString();
	}

	//------------------------------------------------------------------------------------------------
	static PPS_MemberView FromJson(string json)
	{
		JsonLoadContext context = new JsonLoadContext();
		context.EnableTypeDiscriminator(false);
		PPS_MemberView view;
		if (!context.LoadFromString(json) || !context.ReadValue("member", view))
			return null;

		return view;
	}
}

//------------------------------------------------------------------------------------------------
class PPS_SquadView
{
	static const ref array<ECharacterHitZoneGroup> BODY_PARTS = {
		ECharacterHitZoneGroup.HEAD,
		ECharacterHitZoneGroup.UPPERTORSO,
		ECharacterHitZoneGroup.LOWERTORSO,
		ECharacterHitZoneGroup.LEFTARM,
		ECharacterHitZoneGroup.RIGHTARM,
		ECharacterHitZoneGroup.LEFTLEG,
		ECharacterHitZoneGroup.RIGHTLEG
	};

	//------------------------------------------------------------------------------------------------
	static PPS_MemberView BuildMember(notnull SCR_ChimeraCharacter character, notnull PPS_Config config)
	{
		PPS_MemberView view = new PPS_MemberView();
		view.m_iId = GetId(character);
		AddIdentity(character, view);
		AddSkill(character, view, config);
		AddHealth(character, view);
		AddWeapons(character, view);
		AddItems(character, view);
		return view;
	}

	//------------------------------------------------------------------------------------------------
	static int GetId(notnull SCR_ChimeraCharacter character)
	{
		if (!character.GetRplComponent())
			return RplId.Invalid();

		return character.GetRplComponent().Id();
	}

	//------------------------------------------------------------------------------------------------
	//! Only weapons and items
	static PPS_MemberView BuildLoadout(notnull SCR_ChimeraCharacter character)
	{
		PPS_MemberView view = new PPS_MemberView();
		AddWeapons(character, view);
		AddItems(character, view);
		return view;
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddIdentity(notnull SCR_ChimeraCharacter character, notnull PPS_MemberView view)
	{
		CharacterIdentityComponent component = CharacterIdentityComponent.Cast(character.FindComponent(CharacterIdentityComponent));
		if (!component || !component.GetIdentity())
			return;

		view.m_sName = component.GetIdentity().GetName();
		view.m_sAlias = component.GetIdentity().GetAlias();
		view.m_sSurname = component.GetIdentity().GetSurname();
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddSkill(notnull SCR_ChimeraCharacter character, notnull PPS_MemberView view, notnull PPS_Config config)
	{
		SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(character.FindComponent(SCR_AICombatComponent));
		if (!combat)
			return;

		view.m_iSkill = combat.GetAISkill();
		view.m_iPerception = Math.Round(combat.GetPerceptionFactor() * 100);
		if (!config.m_bExperience)
			return;

		view.m_iExperience = Math.Floor(character.m_fPPS_Experience);
		view.m_iNextLevel = PPS_Experience.GetNextLevel(character.m_fPPS_Experience, view.m_iSkill, config);
		view.m_iKills = character.m_iPPS_Kills;
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddHealth(notnull SCR_ChimeraCharacter character, notnull PPS_MemberView view)
	{
		CharacterControllerComponent controller = character.GetCharacterController();
		view.m_bUnconscious = controller && controller.GetLifeState() == ECharacterLifeState.INCAPACITATED;

		SCR_CharacterDamageManagerComponent damageManager = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
		if (!damageManager)
			return;

		if (damageManager.GetBloodHitZone())
			view.m_iBlood = Math.Ceil(damageManager.GetBloodHitZone().GetHealthScaled() * 20) * 5;

		array<HitZone> bleedingHitZones = damageManager.GetBleedingHitZones();
		foreach (ECharacterHitZoneGroup bodyPart : BODY_PARTS)
		{
			if (damageManager.GetGroupHealthScaled(bodyPart) < 0.995)
				view.m_aWounds.Insert(bodyPart);

			if (damageManager.GetGroupTourniquetted(bodyPart))
				view.m_aTourniquets.Insert(bodyPart);

			if (!bleedingHitZones)
				continue;

			foreach (HitZone hitZone : bleedingHitZones)
			{
				SCR_CharacterHitZone characterHitZone = SCR_CharacterHitZone.Cast(hitZone);
				if (!characterHitZone || characterHitZone.GetHitZoneGroup() != bodyPart)
					continue;

				view.m_aBleeding.Insert(bodyPart);
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddWeapons(notnull SCR_ChimeraCharacter character, notnull PPS_MemberView view)
	{
		BaseWeaponManagerComponent weaponManager = BaseWeaponManagerComponent.Cast(character.FindComponent(BaseWeaponManagerComponent));
		if (!weaponManager)
			return;

		array<WeaponSlotComponent> slots = {};
		weaponManager.GetWeaponsSlots(slots);
		foreach (WeaponSlotComponent slot : slots)
		{
			IEntity weapon = slot.GetWeaponEntity();
			if (!weapon)
				continue;

			BaseWeaponComponent weaponComponent = BaseWeaponComponent.Cast(weapon.FindComponent(BaseWeaponComponent));
			if (weaponComponent && (weaponComponent.GetWeaponType() == EWeaponType.WT_FRAGGRENADE || weaponComponent.GetWeaponType() == EWeaponType.WT_SMOKEGRENADE))
			{
				CountItem(view.m_aCarried, weapon);
				continue;
			}

			PPS_WeaponView weaponView = new PPS_WeaponView();
			weaponView.m_sName = GetItemName(weapon);
			if (weaponView.m_sName.IsEmpty())
				continue;

			BaseMagazineComponent magazine = slot.GetCurrentMagazine();
			if (magazine)
			{
				weaponView.m_iAmmo = magazine.GetAmmoCount();
				weaponView.m_iMaxAmmo = magazine.GetMaxAmmoCount();
			}

			view.m_aWeapons.Insert(weaponView);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddItems(notnull SCR_ChimeraCharacter character, notnull PPS_MemberView view)
	{
		SCR_CharacterInventoryStorageComponent clothes = SCR_CharacterInventoryStorageComponent.Cast(character.FindComponent(SCR_CharacterInventoryStorageComponent));
		InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		if (!clothes || !inventory)
			return;

		array<typename> areas = {
			LoadoutHeadCoverArea, LoadoutArmoredVestSlotArea, LoadoutVestArea, LoadoutBackpackArea,
			LoadoutJacketArea, LoadoutPantsArea, LoadoutBootsArea
		};
		array<IEntity> worn = {};
		foreach (typename area : areas)
		{
			IEntity cloth = clothes.GetClothFromArea(area);
			if (!cloth || worn.Contains(cloth))
				continue;

			worn.Insert(cloth);
			CountItem(view.m_aWorn, cloth);
		}

		array<IEntity> items = {};
		inventory.GetItems(items, EStoragePurpose.PURPOSE_DEPOSIT);
		foreach (IEntity item : items)
		{
			if (!worn.Contains(item))
				CountItem(view.m_aCarried, item);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CountItem(notnull array<ref PPS_ItemCountView> list, IEntity item)
	{
		const string name = GetItemName(item);
		if (name.IsEmpty())
			return;

		foreach (PPS_ItemCountView entry : list)
		{
			if (entry.m_sName != name)
				continue;

			entry.m_iCount++;
			return;
		}

		PPS_ItemCountView newEntry = new PPS_ItemCountView();
		newEntry.m_sName = name;
		newEntry.m_iCount = 1;
		list.Insert(newEntry);
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetItemName(IEntity item)
	{
		if (!item)
			return string.Empty;

		InventoryItemComponent component = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
		if (!component || !component.GetUIInfo())
			return string.Empty;

		return component.GetUIInfo().GetName();
	}
}
