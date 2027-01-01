//! Captures and restores everything a character carries: clothing, gear, weapons, attachments, magazines
//! and the contents of all of them. Same storage walk as SCR_PlayerArsenalLoadout, but it also keeps ammo
//! counts and skips items that fail instead of giving up on the rest of the character.
class PPS_Equipment
{
	//------------------------------------------------------------------------------------------------
	static void Capture(notnull IEntity character, notnull PPS_LoadoutData data)
	{
		data.m_aEquipment = CaptureStorages(character);

		data.m_iActiveWeaponSlot = -1;
		BaseWeaponManagerComponent weaponManager = BaseWeaponManagerComponent.Cast(character.FindComponent(BaseWeaponManagerComponent));
		if (!weaponManager)
			return;

		WeaponSlotComponent slot = weaponManager.GetCurrentSlot();
		if (slot)
			data.m_iActiveWeaponSlot = slot.GetWeaponSlotIndex();
	}

	//------------------------------------------------------------------------------------------------
	//! \return Number of items that could not be restored
	static int Restore(notnull IEntity character, notnull PPS_LoadoutData data)
	{
		InventoryStorageManagerComponent manager = InventoryStorageManagerComponent.Cast(character.FindComponent(InventoryStorageManagerComponent));
		if (!manager)
			return 1;

		const int failed = RestoreStorages(character, data.m_aEquipment, manager);
		EquipWeapon(character, data.m_iActiveWeaponSlot);
		return failed;
	}

	//------------------------------------------------------------------------------------------------
	protected static void EquipWeapon(notnull IEntity character, int slotIndex)
	{
		BaseWeaponManagerComponent weaponManager = BaseWeaponManagerComponent.Cast(character.FindComponent(BaseWeaponManagerComponent));
		CharacterControllerComponent controller = CharacterControllerComponent.Cast(character.FindComponent(CharacterControllerComponent));
		if (slotIndex < 0 || !weaponManager || !controller)
			return;

		array<WeaponSlotComponent> slots = {};
		weaponManager.GetWeaponsSlots(slots);
		foreach (WeaponSlotComponent slot : slots)
		{
			if (slot.GetWeaponSlotIndex() == slotIndex && slot.GetWeaponEntity())
			{
				controller.TryEquipRightHandItem(slot.GetWeaponEntity(), EEquipItemType.EEquipTypeWeapon, true);
				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static array<ref PPS_StorageData> CaptureStorages(notnull IEntity owner)
	{
		array<ref PPS_StorageData> result = {};
		array<BaseInventoryStorageComponent> storages = {};
		GetStorages(owner, storages);
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			PPS_StorageData storageData = new PPS_StorageData();
			storageData.m_sId = GetStorageId(owner, storage);

			array<InventoryItemComponent> items = GetSortedItems(storage);
			foreach (InventoryItemComponent item : items)
			{
				IEntity entity = item.GetOwner();
				PPS_ItemData itemData = new PPS_ItemData();
				itemData.m_sPrefab = SCR_ResourceNameUtils.GetPrefabName(entity);
				if (itemData.m_sPrefab.IsEmpty())
					continue;

				itemData.m_iSlot = item.GetParentSlot().GetID();
				BaseMagazineComponent magazine = BaseMagazineComponent.Cast(entity.FindComponent(BaseMagazineComponent));
				if (magazine)
					itemData.m_iAmmo = magazine.GetAmmoCount();

				itemData.m_aStorages = CaptureStorages(entity);
				storageData.m_aItems.Insert(itemData);
			}

			// Empty storages are kept too: they tell Restore to remove the prefab's default content.
			result.Insert(storageData);
		}

		return result;
	}

	//------------------------------------------------------------------------------------------------
	protected static int RestoreStorages(notnull IEntity owner, array<ref PPS_StorageData> storagesData, notnull InventoryStorageManagerComponent manager)
	{
		if (!storagesData || storagesData.IsEmpty())
			return 0;

		int failed;
		array<BaseInventoryStorageComponent> candidates = {};
		GetStorages(owner, candidates);
		foreach (PPS_StorageData storageData : storagesData)
		{
			// Each storage is used once, so two storages sharing an id are matched in order.
			BaseInventoryStorageComponent storage;
			foreach (BaseInventoryStorageComponent candidate : candidates)
			{
				if (GetStorageId(owner, candidate) == storageData.m_sId)
				{
					storage = candidate;
					break;
				}
			}

			if (!storage)
			{
				failed += storageData.m_aItems.Count();
				continue;
			}

			candidates.RemoveItem(storage);
			failed += RestoreStorage(storage, storageData, manager);
		}

		return failed;
	}

	//------------------------------------------------------------------------------------------------
	protected static int RestoreStorage(notnull BaseInventoryStorageComponent storage, notnull PPS_StorageData storageData, notnull InventoryStorageManagerComponent manager)
	{
		map<int, IEntity> existing = new map<int, IEntity>();
		array<InventoryItemComponent> items = {};
		storage.GetOwnedItems(items, false);
		foreach (InventoryItemComponent item : items)
		{
			existing.Set(item.GetParentSlot().GetID(), item.GetOwner());
		}

		// Items that are already right stay, everything else goes first to free up slots and volume.
		map<int, IEntity> kept = new map<int, IEntity>();
		foreach (PPS_ItemData itemData : storageData.m_aItems)
		{
			IEntity entity = existing.Get(itemData.m_iSlot);
			if (entity && SCR_ResourceNameUtils.GetPrefabName(entity) == itemData.m_sPrefab)
			{
				kept.Set(itemData.m_iSlot, entity);
				existing.Remove(itemData.m_iSlot);
			}
		}

		foreach (int slot, IEntity obsolete : existing)
		{
			if (obsolete && !manager.TryDeleteItem(obsolete))
				PrintFormat("[PPS] Could not remove default item %1", SCR_ResourceNameUtils.GetPrefabName(obsolete), level: LogLevel.WARNING);
		}

		int failed;
		foreach (PPS_ItemData itemData : storageData.m_aItems)
		{
			IEntity entity = kept.Get(itemData.m_iSlot);
			if (!entity)
				entity = SpawnItem(itemData, storage, manager);

			if (!entity)
			{
				PrintFormat("[PPS] Could not restore item %1", itemData.m_sPrefab, level: LogLevel.WARNING);
				failed++;
				continue;
			}

			BaseMagazineComponent magazine = BaseMagazineComponent.Cast(entity.FindComponent(BaseMagazineComponent));
			if (magazine && itemData.m_iAmmo >= 0 && magazine.GetAmmoCount() != itemData.m_iAmmo)
				magazine.SetAmmoCount(itemData.m_iAmmo);

			failed += RestoreStorages(entity, itemData.m_aStorages, manager);
		}

		return failed;
	}

	//------------------------------------------------------------------------------------------------
	protected static IEntity SpawnItem(notnull PPS_ItemData itemData, notnull BaseInventoryStorageComponent storage, notnull InventoryStorageManagerComponent manager)
	{
		// Prefab is gone, e.g. the mod it came from was removed from the server.
		Resource resource = Resource.Load(itemData.m_sPrefab);
		if (!resource || !resource.IsValid())
			return null;

		if (manager.TrySpawnPrefabToStorage(itemData.m_sPrefab, storage, itemData.m_iSlot))
		{
			IEntity entity = storage.Get(itemData.m_iSlot);
			if (entity)
				return entity;
		}

		// Slot is not usable, any free place in the same storage will do.
		array<InventoryItemComponent> before = {};
		storage.GetOwnedItems(before, false);
		if (!manager.TrySpawnPrefabToStorage(itemData.m_sPrefab, storage))
			return null;

		array<InventoryItemComponent> after = {};
		storage.GetOwnedItems(after, false);
		foreach (InventoryItemComponent item : after)
		{
			if (!before.Contains(item))
				return item.GetOwner();
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Same storage types the arsenal saves, plus applied tourniquets and saline bags. Those two set the
	//! medical state of the limb themselves when the item enters the slot.
	protected static bool IsPersistentStorage(notnull BaseInventoryStorageComponent storage)
	{
		const typename type = storage.Type();
		return type == SCR_CharacterInventoryStorageComponent
			|| type == SCR_UniversalInventoryStorageComponent
			|| type == EquipedWeaponStorageComponent
			|| type == ClothNodeStorageComponent
			|| type == SCR_EquipmentStorageComponent
			|| type == SCR_WeaponAttachmentsStorageComponent
			|| type == SCR_FilteredInventoryStorageComponent
			|| type == SCR_TourniquetStorageComponent
			|| type == SCR_SalineStorageComponent;
	}

	//------------------------------------------------------------------------------------------------
	//! Always in component order, storages that share an id are told apart by it.
	protected static void GetStorages(notnull IEntity owner, notnull array<BaseInventoryStorageComponent> storages)
	{
		array<Managed> components = {};
		owner.FindComponents(BaseInventoryStorageComponent, components);
		foreach (Managed component : components)
		{
			AddStorage(BaseInventoryStorageComponent.Cast(component), storages);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddStorage(notnull BaseInventoryStorageComponent storage, notnull array<BaseInventoryStorageComponent> storages)
	{
		if (IsPersistentStorage(storage) && !storages.Contains(storage))
			storages.Insert(storage);

		// Storages can be nested in other storage components.
		array<GenericComponent> children = {};
		storage.FindComponents(BaseInventoryStorageComponent, children);
		foreach (GenericComponent child : children)
		{
			AddStorage(BaseInventoryStorageComponent.Cast(child), storages);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static string GetStorageId(notnull IEntity owner, notnull BaseInventoryStorageComponent storage)
	{
		BaseContainer source = storage.GetComponentSource(owner);
		if (!source)
			return storage.ClassName();

		return storage.ClassName() + ":" + SCR_ResourceNameUtils.GetPrefabGUID(source.GetResourceName());
	}

	//------------------------------------------------------------------------------------------------
	//! Attachments that need another attachment (bayonet needs a flash hider) must come after it.
	protected static array<InventoryItemComponent> GetSortedItems(notnull BaseInventoryStorageComponent storage)
	{
		array<InventoryItemComponent> items = {};
		storage.GetOwnedItems(items, false);
		if (!SCR_WeaponAttachmentsStorageComponent.Cast(storage))
			return items;

		array<InventoryItemComponent> independent = {};
		array<InventoryItemComponent> dependent = {};
		foreach (InventoryItemComponent item : items)
		{
			SCR_WeaponAttachmentObstructionAttributes attributes = SCR_WeaponAttachmentObstructionAttributes.Cast(item.FindAttribute(SCR_WeaponAttachmentObstructionAttributes));
			if (attributes && !attributes.GetRequiredAttachmentTypes().IsEmpty())
				dependent.Insert(item);
			else
				independent.Insert(item);
		}

		independent.InsertAll(dependent);
		return independent;
	}
}
