modded enum ChimeraMenuPreset
{
	PPS_PlayerMenu
}

//------------------------------------------------------------------------------------------------
//! Cameras of the two previews in Configs/PersistentPlayerSquad/PPS_Preview.conf. They only work as part of an
//! attribute collection, the engine prepares them there.
class PPS_BodyPreviewAttributes : PreviewRenderAttributes
{
}

//------------------------------------------------------------------------------------------------
class PPS_FacePreviewAttributes : PreviewRenderAttributes
{
}

//------------------------------------------------------------------------------------------------
//! Shows the player's own loadout and lets them choose their face, face paint and voice.
//! These are tried on the player's own character, but only on this client until the server accepts them.
class PPS_PlayerMenu : ChimeraMenuBase
{
	protected static const ResourceName PREVIEW_CONFIG = "{6AC062AF9DB9E105}Configs/PersistentPlayerSquad/PPS_Preview.conf";
	protected static const ResourceName PREVIEW_MANAGER = "{9F18C476AB860F3B}Prefabs/World/Game/ItemPreviewManager.et";
	protected static const int MAX_CARRIED = 16;

	protected Widget m_wRoot;
	protected SCR_ChimeraCharacter m_Character;
	protected ItemPreviewManagerEntity m_PreviewManager;
	protected ref ItemAttributeCollection m_Cameras;
	protected ref array<ref PPS_Face> m_aFaces = {};
	protected ref array<ref PPS_Voice> m_aVoices = {};
	protected int m_iFace = -1;			//!< In m_aFaces, -1 = a face that is not in the list
	protected int m_iPaint;				//!< 0 = none, otherwise the number of the pattern
	protected int m_iVoice = -1;		//!< In m_aVoices, -1 = a voice that is not in the list
	protected int m_iState;				//!< PPS_EPlayerView flags
	protected bool m_bHasSaved;			//!< The following four were received from the server
	protected ResourceName m_sSavedHead;
	protected int m_iSavedPaint;
	protected int m_iSavedVoiceId;
	protected int m_iSavedPitch;
	protected ref PPS_IdentityData m_Original;	//!< What everyone else sees and hears

	//------------------------------------------------------------------------------------------------
	override void OnMenuOpen()
	{
		super.OnMenuOpen();

		m_wRoot = GetRootWidget();
		GetButton("PreviousFace").m_OnActivated.Insert(OnPreviousFace);
		GetButton("NextFace").m_OnActivated.Insert(OnNextFace);
		GetButton("PreviousPaint").m_OnActivated.Insert(OnPreviousPaint);
		GetButton("NextPaint").m_OnActivated.Insert(OnNextPaint);
		GetButton("PreviousVoice").m_OnActivated.Insert(OnPreviousVoice);
		GetButton("NextVoice").m_OnActivated.Insert(OnNextVoice);
		GetButton("PlayVoice").m_OnActivated.Insert(OnPlayVoice);
		GetButton("Apply").m_OnActivated.Insert(OnApply);
		GetButton("Back").m_OnActivated.Insert(OnBack);

		ShowText("Footer", string.Empty);
		m_Character = SCR_ChimeraCharacter.Cast(SCR_PlayerController.GetLocalMainEntity());
		if (PPS_Character.IsAlive(m_Character))
		{
			ShowText("Message", "Loading...");
			ReadCurrentIdentity();
			InitPreview();
		}
		else
		{
			m_Character = null;
		}

		UpdateChoices();

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.PPS_SetPlayerWindowOpen(true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuClose()
	{
		GetGame().GetCallqueue().Remove(RefreshPreview);
		if (m_Character && m_Original)
			PPS_Faces.ShowLocally(m_Character, m_Original);

		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (controller)
			controller.PPS_SetPlayerWindowOpen(false);

		super.OnMenuClose();
	}

	//------------------------------------------------------------------------------------------------
	override void OnMenuUpdate(float tDelta)
	{
		super.OnMenuUpdate(tDelta);

		if (m_wRoot.FindAnyWidget("BodyPreview").IsVisible() && !PPS_Character.IsAlive(m_Character))
			Close();
	}

	//------------------------------------------------------------------------------------------------
	//! \param state PPS_EPlayerView flags
	void UpdatePlayer(int state, int secondsSinceSave)
	{
		m_iState = state;
		ShowText("Message", GetMessage());

		string footer;
		if (state & PPS_EPlayerView.SAVES_LOADOUT && !(state & PPS_EPlayerView.FILE_ERROR))
		{
			footer = "Your loadout returns when you rejoin. It is lost when you die.";
			if (secondsSinceSave >= 0)
				footer += string.Format(" Last saved: %1 s ago", secondsSinceSave);
		}

		ShowText("Footer", footer);
		UpdateChoices();
	}

	//------------------------------------------------------------------------------------------------
	//! Parameters like PPS_PlayerManager.SetIdentity
	void UpdateIdentity(ResourceName head, int paint, int voiceId, int pitch)
	{
		const bool isNew = head != m_sSavedHead || paint != m_iSavedPaint || voiceId != m_iSavedVoiceId || pitch != m_iSavedPitch;
		if (m_bHasSaved && isNew && m_Original)
			AcceptIdentity(head, paint, voiceId, pitch);

		m_bHasSaved = true;
		m_sSavedHead = head;
		m_iSavedPaint = paint;
		m_iSavedVoiceId = voiceId;
		m_iSavedPitch = pitch;
		UpdateChoices();
	}

	//------------------------------------------------------------------------------------------------
	//! The server changed the character for everyone, so closing the window must not undo it.
	protected void AcceptIdentity(ResourceName head, int paint, int voiceId, int pitch)
	{
		PPS_Face face = PPS_Faces.FindFace(m_aFaces, head);
		if (face)
		{
			m_Original.m_sHead = PPS_Faces.GetPaintedHead(face, paint);
			m_Original.m_sBody = face.m_sBody;
		}

		if (voiceId != m_Original.m_iVoiceId || pitch != PPS_Voices.FromEnginePitch(m_Original.m_fVoicePitch))
		{
			m_Original.m_iVoiceId = voiceId;
			m_Original.m_fVoicePitch = PPS_Voices.ToEnginePitch(pitch);
		}
	}

	//------------------------------------------------------------------------------------------------
	void UpdateLoadout(notnull PPS_MemberView loadout)
	{
		ShowText("Weapons", PPS_SquadWindow.GetWeapons(loadout, "\n"));
		ShowText("Worn", PPS_SquadWindow.GetItems(loadout.m_aWorn, loadout.m_aWorn.Count(), "\n"));
		ShowText("Carried", PPS_SquadWindow.GetItems(loadout.m_aCarried, MAX_CARRIED, "\n"));
		QueuePreview();
	}

	//------------------------------------------------------------------------------------------------
	protected string GetMessage()
	{
		if (m_iState & PPS_EPlayerView.NO_PLAYER_ID)
			return "The server has no player ID for you yet. Nothing can be saved without it.";

		if (!(m_iState & PPS_EPlayerView.READY) || !m_Character)
			return "Spawn first to see your soldier.";

		if (m_iState & PPS_EPlayerView.FILE_ERROR)
			return "Your save file on the server is damaged. Changes only last until you leave.";

		if (m_iState & PPS_EPlayerView.OTHER_FACE_EDITOR)
			return "This server uses SH-IdentityEditor for faces and voices. Choose them there.";

		if (!(m_iState & PPS_EPlayerView.SAVES_FACE))
			return "Choosing a face and voice is turned off on this server.";

		if (m_aFaces.IsEmpty())
			return "Your faction has no faces to choose from.";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_InputButtonComponent GetButton(string name)
	{
		return SCR_InputButtonComponent.GetInputButtonComponent(name, m_wRoot);
	}

	//------------------------------------------------------------------------------------------------
	protected void ShowText(string name, string text)
	{
		PPS_SquadWindow.ShowText(TextWidget.Cast(m_wRoot.FindAnyWidget(name)), text);
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanChoose()
	{
		return m_Character && !m_aFaces.IsEmpty() && m_bHasSaved && m_iState & PPS_EPlayerView.SAVES_FACE;
	}

	//------------------------------------------------------------------------------------------------
	protected void ReadCurrentIdentity()
	{
		Faction faction = PPS_Character.GetFaction(m_Character);
		if (faction)
			m_aFaces = PPS_Faces.GetFaces(faction);

		m_aVoices = PPS_Voices.GetVoices(m_Character);
		m_Original = PPS_Character.GetIdentity(m_Character);
		m_iFace = m_aFaces.Find(PPS_Faces.FindFace(m_aFaces, m_Original.m_sHead));
		m_iPaint = PPS_Faces.GetPaint(m_aFaces, m_Original.m_sHead);
		m_iVoice = PPS_Voices.FindVoice(m_aVoices, m_Original.m_iVoiceId, PPS_Voices.FromEnginePitch(m_Original.m_fVoicePitch));
	}

	//------------------------------------------------------------------------------------------------
	protected int GetPatternCount()
	{
		if (m_iFace < 0)
			return 0;

		return m_aFaces[m_iFace].m_aPaintedHeads.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateChoices()
	{
		const bool canChoose = CanChoose();
		m_wRoot.FindAnyWidget("Choices").SetVisible(canChoose);
		GetButton("Apply").SetVisible(canChoose);
		GetButton("PlayVoice").SetVisible(canChoose);
		if (!canChoose)
			return;

		GetButton("PreviousPaint").SetEnabled(GetPatternCount() > 0);
		GetButton("NextPaint").SetEnabled(GetPatternCount() > 0);

		const bool savedFace = m_iFace < 0 || m_aFaces[m_iFace].m_sHead == m_sSavedHead;
		const bool savedPaint = m_iPaint == m_iSavedPaint;
		const bool savedVoice = m_iVoice < 0 || (m_aVoices[m_iVoice].m_iId == m_iSavedVoiceId && m_aVoices[m_iVoice].m_iPitch == m_iSavedPitch);
		GetButton("Apply").SetEnabled(!savedFace || !savedPaint || !savedVoice);

		ShowChoice("FaceName", GetFaceName(), savedFace);
		ShowChoice("PaintName", GetPaintName(), savedPaint);
		ShowChoice("VoiceName", GetVoiceName(), savedVoice);
	}

	//------------------------------------------------------------------------------------------------
	protected void ShowChoice(string name, string text, bool saved)
	{
		if (saved)
			text += " (yours)";

		ShowText(name, text);
	}

	//------------------------------------------------------------------------------------------------
	protected string GetFaceName()
	{
		if (m_iFace < 0)
			return "Current face";

		return string.Format("Face %1 of %2", m_iFace + 1, m_aFaces.Count());
	}

	//------------------------------------------------------------------------------------------------
	protected string GetPaintName()
	{
		if (m_iPaint == 0)
			return "No face paint";

		return string.Format("Face paint %1 of %2", m_iPaint, GetPatternCount());
	}

	//------------------------------------------------------------------------------------------------
	protected string GetVoiceName()
	{
		if (m_iVoice < 0)
			return "Current voice";

		// The three pitches of a voice follow each other in the list.
		const string name = string.Format("Voice %1", m_iVoice / 3 + 1);
		switch (m_aVoices[m_iVoice].m_iPitch)
		{
			case 1: return name + ", higher";
			case -1: return name + ", lower";
		}

		return name;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPreviousFace()
	{
		SelectFace(m_iFace - 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnNextFace()
	{
		SelectFace(m_iFace + 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPreviousPaint()
	{
		SelectPaint(m_iPaint - 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnNextPaint()
	{
		SelectPaint(m_iPaint + 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPreviousVoice()
	{
		SelectVoice(m_iVoice - 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnNextVoice()
	{
		SelectVoice(m_iVoice + 1);
	}

	//------------------------------------------------------------------------------------------------
	//! \return The index, or the other end of the list if it is outside
	protected int Wrap(int index, int count)
	{
		if (index < 0)
			return count - 1;

		if (index >= count)
			return 0;

		return index;
	}

	//------------------------------------------------------------------------------------------------
	protected void SelectFace(int index)
	{
		if (!CanChoose())
			return;

		m_iFace = Wrap(index, m_aFaces.Count());
		if (m_iPaint > GetPatternCount())
			m_iPaint = 0;

		ShowChoices();
		QueuePreview();
	}

	//------------------------------------------------------------------------------------------------
	protected void SelectPaint(int paint)
	{
		if (!CanChoose() || GetPatternCount() == 0)
			return;

		m_iPaint = Wrap(paint, GetPatternCount() + 1);
		ShowChoices();
		QueuePreview();
	}

	//------------------------------------------------------------------------------------------------
	protected void SelectVoice(int index)
	{
		if (!CanChoose() || m_aVoices.IsEmpty())
			return;

		m_iVoice = Wrap(index, m_aVoices.Count());
		ShowChoices();
		OnPlayVoice();
	}

	//------------------------------------------------------------------------------------------------
	//! Only on this client
	protected void ShowChoices()
	{
		PPS_IdentityData identity = PPS_Character.GetIdentity(m_Character);
		if (m_iFace >= 0)
		{
			identity.m_sHead = PPS_Faces.GetPaintedHead(m_aFaces[m_iFace], m_iPaint);
			identity.m_sBody = m_aFaces[m_iFace].m_sBody;
		}

		if (m_iVoice >= 0)
		{
			identity.m_iVoiceId = m_aVoices[m_iVoice].m_iId;
			identity.m_fVoicePitch = PPS_Voices.ToEnginePitch(m_aVoices[m_iVoice].m_iPitch);
		}

		PPS_Faces.ShowLocally(m_Character, identity);
		UpdateChoices();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnPlayVoice()
	{
		if (CanChoose())
			PPS_Voices.PlaySample(m_Character);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnApply()
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerController());
		if (!controller || !CanChoose())
			return;

		ResourceName head = m_sSavedHead;
		if (m_iFace >= 0)
			head = m_aFaces[m_iFace].m_sHead;

		int voiceId = m_iSavedVoiceId;
		int pitch = m_iSavedPitch;
		if (m_iVoice >= 0)
		{
			voiceId = m_aVoices[m_iVoice].m_iId;
			pitch = m_aVoices[m_iVoice].m_iPitch;
		}

		controller.PPS_AskSetIdentity(head, m_iPaint, voiceId, pitch);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnBack()
	{
		Close();
	}

	//------------------------------------------------------------------------------------------------
	protected void InitPreview()
	{
		ChimeraWorld world = GetGame().GetWorld();
		m_PreviewManager = world.GetItemPreviewManager();
		if (!m_PreviewManager)
		{
			GetGame().SpawnEntityPrefabLocal(Resource.Load(PREVIEW_MANAGER), world);
			m_PreviewManager = world.GetItemPreviewManager();
		}

		m_Cameras = SCR_ConfigHelperT<ItemAttributeCollection>.GetConfigObject(PREVIEW_CONFIG);
		RefreshPreview();
	}

	//------------------------------------------------------------------------------------------------
	//! A new head or item needs a moment until it is part of the character.
	protected void QueuePreview()
	{
		GetGame().GetCallqueue().Remove(RefreshPreview);
		GetGame().GetCallqueue().CallLater(RefreshPreview, 100);
	}

	//------------------------------------------------------------------------------------------------
	protected void RefreshPreview()
	{
		if (!m_PreviewManager || !m_Cameras || !m_Character)
			return;

		SetPreview("BodyPreview", PPS_BodyPreviewAttributes);
		SetPreview("FacePreview", PPS_FacePreviewAttributes);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetPreview(string name, typename camera)
	{
		ItemPreviewWidget widget = ItemPreviewWidget.Cast(m_wRoot.FindAnyWidget(name));
		widget.SetVisible(true);
		widget.SetResolutionScale(1, 1);
		m_PreviewManager.SetPreviewItem(widget, m_Character, PreviewRenderAttributes.Cast(m_Cameras.FindAttribute(camera)), true);
	}
}
