//! One connected player, or the body they left behind when the connection was lost.
class PPS_PlayerSession
{
	string m_sPlayerUid;
	string m_sFaction;
	SCR_ChimeraCharacter m_Character;		//!< The loadout is saved from this character
	SCR_ChimeraCharacter m_NewCharacter;	//!< Seen in the last tick, taken over in the next one
	ref PPS_PlayerData m_Data;
	bool m_bReadOnly;	//!< Save file is unreadable, do not overwrite it
	float m_fNextSave;
	float m_fLastSave = -1;
}

//------------------------------------------------------------------------------------------------
//! Server only. Saves the face, face paint, voice and loadout of the players themselves.
//! Face, paint and voice are restored whenever the player spawns. The loadout is saved while the player lives, returns with
//! the next spawn and is lost when the player dies.
class PPS_PlayerManager
{
	protected static const float SAVE_DELAY = 5;

	protected ref PPS_Config m_Config;
	protected bool m_bOtherFaceEditor;
	protected ref map<int, ref PPS_PlayerSession> m_mSessions = new map<int, ref PPS_PlayerSession>();
	protected ref array<ref PPS_PlayerSession> m_aLeftBodies = {};	//!< Vanilla keeps the body for a reconnect
	protected ref map<int, SCR_ChimeraCharacter> m_mSpawned = new map<int, SCR_ChimeraCharacter>(); //!< New characters with their default loadout
	protected ref map<string, ref array<ref PPS_Face>> m_mFaces = new map<string, ref array<ref PPS_Face>>(); //!< Faction key, faces
	protected ref map<int, string> m_mSentLoadouts = new map<int, string>(); //!< Player id, what their open window shows

	//------------------------------------------------------------------------------------------------
	void PPS_PlayerManager(notnull PPS_Config config)
	{
		m_Config = config;
		m_bOtherFaceEditor = PPS_Faces.IsOtherEditorLoaded();
		LoadFaces();
		if (m_bOtherFaceEditor)
			Print("[PPS] SH-IdentityEditor is loaded, so it manages the faces of the players. This addon only saves their loadout.");
	}

	//------------------------------------------------------------------------------------------------
	//! Has to happen before players spawn. When vanilla paints the face of a special forces player, it replaces the
	//! face in the list of the faction too.
	protected void LoadFaces()
	{
		FactionManager factionManager = GetGame().GetFactionManager();
		if (!factionManager)
			return;

		array<Faction> factions = {};
		factionManager.GetFactionsList(factions);
		foreach (Faction faction : factions)
		{
			m_mFaces.Set(faction.GetFactionKey(), PPS_Faces.GetFaces(faction));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Not called for characters that already have their own equipment, for example from a savegame.
	void OnPlayerSpawned(int playerId, IEntity character)
	{
		m_mSpawned.Set(playerId, SCR_ChimeraCharacter.Cast(character));
	}

	//------------------------------------------------------------------------------------------------
	//! Must run before the game mode removes the character.
	void OnPlayerDisconnected(int playerId)
	{
		m_mSpawned.Remove(playerId);
		m_mSentLoadouts.Remove(playerId);

		PPS_PlayerSession session = m_mSessions.Get(playerId);
		if (!session)
			return;

		Save(session);
		m_mSessions.Remove(playerId);

		for (int i = m_aLeftBodies.Count() - 1; i >= 0; i--)
		{
			if (!m_aLeftBodies[i].m_Character)
				m_aLeftBodies.Remove(i);
		}

		if (session.m_Character)
			m_aLeftBodies.Insert(session);
	}

	//------------------------------------------------------------------------------------------------
	void OnCharacterKilled(IEntity victim)
	{
		if (!victim)
			return;

		foreach (int playerId, PPS_PlayerSession session : m_mSessions)
		{
			if (session.m_Character == victim)
				LoseLoadout(session);
		}

		foreach (PPS_PlayerSession session : m_aLeftBodies)
		{
			if (session.m_Character == victim)
				LoseLoadout(session);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The body keeps the equipment, so the player must not get it a second time.
	protected void LoseLoadout(notnull PPS_PlayerSession session)
	{
		session.m_Character = null;
		session.m_Data.m_bHasLoadout = false;
		session.m_Data.m_aEquipment = {};
		session.m_Data.m_iActiveWeaponSlot = -1;
		Write(session);
	}

	//------------------------------------------------------------------------------------------------
	//! Called once per tick for every player with an id
	void Update(int playerId, string playerUid)
	{
		PPS_PlayerSession session = m_mSessions.Get(playerId);
		if (!session)
		{
			session = new PPS_PlayerSession();
			session.m_sPlayerUid = playerUid;
			m_mSessions.Set(playerId, session);
			ForgetLeftBodies(playerUid);
		}

		SCR_ChimeraCharacter character = GetCharacter(playerId);
		if (!character)
			return;

		if (character != session.m_Character)
		{
			// The engine assigns the random faction identity in the first frames after spawning.
			if (character != session.m_NewCharacter)
			{
				session.m_NewCharacter = character;
				return;
			}

			TakeOver(playerId, session, character);
			return;
		}

		if (GetTime() >= session.m_fNextSave)
			Save(session);
	}

	//------------------------------------------------------------------------------------------------
	protected void ForgetLeftBodies(string playerUid)
	{
		for (int i = m_aLeftBodies.Count() - 1; i >= 0; i--)
		{
			if (m_aLeftBodies[i].m_sPlayerUid == playerUid)
				m_aLeftBodies.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeOver(int playerId, notnull PPS_PlayerSession session, notnull SCR_ChimeraCharacter character)
	{
		Faction characterFaction = PPS_Character.GetFaction(character);
		if (!characterFaction)
			return;

		// Each faction has its own face and loadout.
		const string faction = characterFaction.GetFactionKey();
		if (!session.m_Data || session.m_sFaction != faction)
			Load(session, faction);

		const bool defaultLoadout = m_mSpawned.Get(playerId) == character;
		m_mSpawned.Remove(playerId);

		if (m_Config.m_bPersistPlayerIdentity && !m_bOtherFaceEditor)
			RestoreIdentity(session, character);

		if (m_Config.m_bPersistPlayerEquipment && defaultLoadout && session.m_Data.m_bHasLoadout)
		{
			const int failed = PPS_Equipment.Restore(character, session.m_Data);
			PrintFormat("[PPS] Loadout of player %1 (%2) restored, %3 item(s) failed", playerId, faction, failed);
		}

		session.m_Character = character;
		session.m_NewCharacter = null;
		session.m_fNextSave = GetTime() + SAVE_DELAY;
	}

	//------------------------------------------------------------------------------------------------
	protected array<ref PPS_Face> GetFaces(notnull PPS_PlayerSession session)
	{
		array<ref PPS_Face> faces = m_mFaces.Get(session.m_sFaction);
		if (!faces)
			faces = {};

		return faces;
	}

	//------------------------------------------------------------------------------------------------
	protected void RestoreIdentity(notnull PPS_PlayerSession session, notnull SCR_ChimeraCharacter character)
	{
		if (!session.m_Data.m_Identity.m_sHead.IsEmpty())
		{
			ApplyIdentity(session, character);
			return;
		}

		// First visit: keep the random face from now on. Face paint is only kept once the player chooses it.
		session.m_Data.m_Identity = PPS_Character.GetIdentity(character);
		PPS_Face face = PPS_Faces.FindFace(GetFaces(session), session.m_Data.m_Identity.m_sHead);
		if (face)
			session.m_Data.m_Identity.m_sHead = face.m_sHead;
	}

	//------------------------------------------------------------------------------------------------
	//! All clients get the saved face, paint and voice. The name of the character stays.
	protected void ApplyIdentity(notnull PPS_PlayerSession session, notnull SCR_ChimeraCharacter character)
	{
		PPS_IdentityData identity = PPS_Character.GetIdentity(character);
		const int paint = GetPaint(session, identity.m_sHead);

		PPS_IdentityData saved = session.m_Data.m_Identity;
		identity.m_sHead = saved.m_sHead;
		identity.m_sBody = saved.m_sBody;
		identity.m_iVoiceId = saved.m_iVoiceId;
		identity.m_fVoicePitch = saved.m_fVoicePitch;

		PPS_Face face = PPS_Faces.FindFace(GetFaces(session), saved.m_sHead);
		if (face)
			identity.m_sHead = PPS_Faces.GetPaintedHead(face, paint);

		PPS_Character.RestoreIdentity(character, identity);
	}

	//------------------------------------------------------------------------------------------------
	//! \return The chosen paint, or what the character wears if the player never chose any
	protected int GetPaint(notnull PPS_PlayerSession session, ResourceName wornHead)
	{
		if (session.m_Data.m_iFacePaint >= 0)
			return session.m_Data.m_iFacePaint;

		return PPS_Faces.GetPaint(GetFaces(session), wornHead);
	}

	//------------------------------------------------------------------------------------------------
	//! Everything is sent by the client, so it can be anything.
	//! \param head Without face paint
	//! \param paint See PPS_Faces.GetPaint
	//! \param pitch See PPS_Voice.m_iPitch
	void SetIdentity(int playerId, ResourceName head, int paint, int voiceId, int pitch)
	{
		PPS_PlayerSession session = m_mSessions.Get(playerId);
		if (!session || !PPS_Character.IsAlive(session.m_Character) || !m_Config.m_bPersistPlayerIdentity || m_bOtherFaceEditor)
			return;

		if (ChangeIdentity(session, head, paint, voiceId, pitch))
		{
			ApplyIdentity(session, session.m_Character);
			session.m_fNextSave = Math.Min(session.m_fNextSave, GetTime() + SAVE_DELAY);
		}

		UpdateWindow(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! \return False if the player cannot have this. Nothing is changed then.
	protected bool ChangeIdentity(notnull PPS_PlayerSession session, ResourceName head, int paint, int voiceId, int pitch)
	{
		PPS_IdentityData saved = session.m_Data.m_Identity;
		PPS_Face face = PPS_Faces.FindFace(GetFaces(session), head);

		// The current face and voice can come from elsewhere and not be in the lists. They can always be kept.
		const bool newFace = head != saved.m_sHead;
		if (newFace && (!face || face.m_sHead != head))
			return false;

		const int currentPaint = GetPaint(session, PPS_Faces.GetHead(session.m_Character));
		if (paint != currentPaint && paint != 0 && (!face || !face.m_aPaintedHeads.IsIndexValid(paint - 1)))
			return false;

		const bool newVoice = voiceId != saved.m_iVoiceId || pitch != PPS_Voices.FromEnginePitch(saved.m_fVoicePitch);
		if (newVoice && PPS_Voices.FindVoice(PPS_Voices.GetVoices(session.m_Character), voiceId, pitch) < 0)
			return false;

		if (newFace)
		{
			saved.m_sHead = face.m_sHead;
			saved.m_sBody = face.m_sBody;
		}

		if (paint != currentPaint)
			session.m_Data.m_iFacePaint = paint;

		if (newVoice)
		{
			saved.m_iVoiceId = voiceId;
			saved.m_fVoicePitch = PPS_Voices.ToEnginePitch(pitch);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A shorter autosave interval starts now.
	void OnSettingChanged()
	{
		foreach (int playerId, PPS_PlayerSession session : m_mSessions)
		{
			session.m_fNextSave = Math.Min(session.m_fNextSave, GetTime() + m_Config.m_iAutosaveSeconds);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A new window is empty, so everything has to be sent again.
	void OnWindowOpened(int playerId)
	{
		m_mSentLoadouts.Remove(playerId);
		UpdateWindow(playerId);
	}

	//------------------------------------------------------------------------------------------------
	//! Sends the state to a player who has the player window open. The loadout only if it changed.
	void UpdateWindow(int playerId)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!controller || !controller.PPS_IsPlayerWindowOpen())
			return;

		PPS_PlayerSession session = m_mSessions.Get(playerId);
		if (!session)
		{
			controller.PPS_SendPlayer(PPS_EPlayerView.NO_PLAYER_ID, -1);
			return;
		}

		if (!PPS_Character.IsAlive(session.m_Character))
		{
			controller.PPS_SendPlayer(0, -1);
			return;
		}

		int state = PPS_EPlayerView.READY;
		if (m_bOtherFaceEditor)
			state |= PPS_EPlayerView.OTHER_FACE_EDITOR;
		else if (m_Config.m_bPersistPlayerIdentity)
			state |= PPS_EPlayerView.SAVES_FACE;

		if (m_Config.m_bPersistPlayerEquipment)
			state |= PPS_EPlayerView.SAVES_LOADOUT;

		if (session.m_bReadOnly)
			state |= PPS_EPlayerView.FILE_ERROR;

		int secondsSinceSave = -1;
		if (session.m_fLastSave >= 0)
			secondsSinceSave = GetTime() - session.m_fLastSave;

		PPS_IdentityData saved = session.m_Data.m_Identity;
		const int paint = GetPaint(session, PPS_Faces.GetHead(session.m_Character));
		controller.PPS_SendPlayerIdentity(saved.m_sHead, paint, saved.m_iVoiceId, PPS_Voices.FromEnginePitch(saved.m_fVoicePitch));
		controller.PPS_SendPlayer(state, secondsSinceSave);

		const string loadout = PPS_MemberView.ToJson(PPS_SquadView.BuildLoadout(session.m_Character));
		if (m_mSentLoadouts.Get(playerId) == loadout)
			return;

		m_mSentLoadouts.Set(playerId, loadout);
		controller.PPS_SendLoadout(loadout);
	}

	//------------------------------------------------------------------------------------------------
	protected void Load(notnull PPS_PlayerSession session, string faction)
	{
		session.m_sFaction = faction;
		session.m_fLastSave = -1;
		session.m_bReadOnly = !PPS_Storage.LoadPlayer(session.m_sPlayerUid, faction, session.m_Data);
		if (session.m_bReadOnly)
			PrintFormat("[PPS] Face and loadout of player %1 will not be saved until the file is repaired or removed", session.m_sPlayerUid, level: LogLevel.ERROR);

		if (session.m_Data)
			return;

		session.m_Data = new PPS_PlayerData();
		session.m_Data.m_sPlayerId = session.m_sPlayerUid;
		session.m_Data.m_sFaction = faction;
	}

	//------------------------------------------------------------------------------------------------
	protected void Save(notnull PPS_PlayerSession session)
	{
		session.m_fNextSave = GetTime() + m_Config.m_iAutosaveSeconds;
		if (!PPS_Character.IsAlive(session.m_Character))
			return;

		PPS_Equipment.Capture(session.m_Character, session.m_Data);
		session.m_Data.m_bHasLoadout = true;
		Write(session);
	}

	//------------------------------------------------------------------------------------------------
	protected void Write(notnull PPS_PlayerSession session)
	{
		if (!session.m_bReadOnly && PPS_Storage.SavePlayer(session.m_Data))
			session.m_fLastSave = GetTime();
	}

	//------------------------------------------------------------------------------------------------
	//! \return The player's own living character, also while they control another one as Game Master
	protected SCR_ChimeraCharacter GetCharacter(int playerId)
	{
		SCR_PlayerController controller = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
		if (!controller)
			return null;

		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(controller.GetMainEntity());
		if (!PPS_Character.IsAlive(character))
			return null;

		return character;
	}

	//------------------------------------------------------------------------------------------------
	protected float GetTime()
	{
		return System.GetTickCount() * 0.001;
	}
}
