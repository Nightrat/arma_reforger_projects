//! One face a player can choose.
class PPS_Face
{
	ResourceName m_sHead;
	ResourceName m_sBody;
	ref array<ResourceName> m_aPaintedHeads = {}; //!< The same face with each pattern of face paint
}

//------------------------------------------------------------------------------------------------
//! The faces a character can have.
class PPS_Faces
{
	//! SH-IdentityEditor also saves the faces of players. Both at once would overwrite each other.
	protected static const string OTHER_EDITOR = "670C0B8CA7F8E101";
	protected static const int MAX_PATTERNS = 10;

	//------------------------------------------------------------------------------------------------
	static bool IsOtherEditorLoaded()
	{
		array<string> addons = {};
		GameProject.GetLoadedAddons(addons);
		return addons.Contains(OTHER_EDITOR);
	}

	//------------------------------------------------------------------------------------------------
	//! \return Every face of all factions once, starting with this faction
	static array<ref PPS_Face> GetFaces(notnull Faction faction)
	{
		array<ref PPS_Face> faces = {};
		AddFaces(faces, faction);

		array<Faction> factions = {};
		GetGame().GetFactionManager().GetFactionsList(factions);
		foreach (Faction other : factions)
		{
			if (other != faction)
				AddFaces(faces, other);
		}

		return faces;
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddFaces(notnull array<ref PPS_Face> faces, notnull Faction faction)
	{
		if (!faction.GetFactionIdentity())
			return;

		array<ref VisualIdentity> identities = {};
		faction.GetFactionIdentity().GetVisualIdentities(identities);
		foreach (VisualIdentity identity : identities)
		{
			if (!identity || identity.GetHead().IsEmpty())
				continue;

			PPS_Face face = FindFace(faces, identity.GetHead());
			if (!face)
			{
				face = new PPS_Face();
				face.m_sHead = identity.GetHead();
				face.m_sBody = identity.GetBody();
				faces.Insert(face);
			}

			// Not every faction has painted versions of its faces.
			if (face.m_aPaintedHeads.IsEmpty())
				AddPaintedHeads(face, identity);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddPaintedHeads(notnull PPS_Face face, notnull VisualIdentity identity)
	{
		for (int i = 0; i < MAX_PATTERNS; i++)
		{
			// Behind the last pattern, the engine returns the normal head.
			const ResourceName head = identity.GetHeadCamo(i);
			if (head.IsEmpty() || head == face.m_sHead || face.m_aPaintedHeads.Contains(head))
				return;

			face.m_aPaintedHeads.Insert(head);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Also finds the face by its painted versions
	static PPS_Face FindFace(notnull array<ref PPS_Face> faces, ResourceName head)
	{
		if (head.IsEmpty())
			return null;

		foreach (PPS_Face face : faces)
		{
			if (face.m_sHead == head || face.m_aPaintedHeads.Contains(head))
				return face;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! \return 0 = no face paint, otherwise the number of the pattern
	static int GetPaint(notnull array<ref PPS_Face> faces, ResourceName head)
	{
		PPS_Face face = FindFace(faces, head);
		if (!face)
			return 0;

		return face.m_aPaintedHeads.Find(head) + 1;
	}

	//------------------------------------------------------------------------------------------------
	//! \param paint See GetPaint. The face stays unpainted if it does not have this pattern.
	static ResourceName GetPaintedHead(notnull PPS_Face face, int paint)
	{
		if (face.m_aPaintedHeads.IsIndexValid(paint - 1))
			return face.m_aPaintedHeads[paint - 1];

		return face.m_sHead;
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName GetHead(notnull IEntity character)
	{
		PPS_IdentityData data = PPS_Character.GetIdentity(character);
		return data.m_sHead;
	}

	//------------------------------------------------------------------------------------------------
	//! Shows a face and uses a voice without telling anyone else. Used by the owning client to try them.
	static void ShowLocally(notnull IEntity character, notnull PPS_IdentityData data)
	{
		CharacterIdentityComponent component = CharacterIdentityComponent.Cast(character.FindComponent(CharacterIdentityComponent));
		if (!component || !component.GetIdentity() || !component.GetIdentity().GetVisualIdentity())
			return;

		// New objects, because the current ones can be shared with the faction.
		VisualIdentity current = component.GetIdentity().GetVisualIdentity();
		if (current.GetHead() != data.m_sHead || current.GetBody() != data.m_sBody)
		{
			VisualIdentity visual = new VisualIdentity();
			visual.SetMeshConfig(current.GetMeshConfig());
			visual.SetHead(data.m_sHead);
			visual.SetBody(data.m_sBody);
			component.GetIdentity().SetVisualIdentity(visual);
		}

		SoundIdentity sound = new SoundIdentity();
		sound.SetVoiceID(data.m_iVoiceId);
		sound.SetPitch(data.m_fVoicePitch);
		component.GetIdentity().SetSoundIdentity(sound);

		component.CommitChanges();
	}
}
