//! A voice and how high it sounds.
class PPS_Voice
{
	int m_iId;
	int m_iPitch; //!< -1 = lower, 0 = normal, 1 = higher
}

//------------------------------------------------------------------------------------------------
//! The voices a character can have.
class PPS_Voices
{
	protected static const int SAMPLE_PRIORITY = 50; //!< Below sounds of pain in SCR_ECommunicationSoundEventPriority
	protected static const float PITCH = 0.9; //!< About what the vanilla factions use for higher and lower voices

	//------------------------------------------------------------------------------------------------
	//! \return Every voice of the character's faction in normal, higher and lower
	static array<ref PPS_Voice> GetVoices(notnull IEntity character)
	{
		array<ref PPS_Voice> voices = {};
		Faction faction = PPS_Character.GetFaction(character);
		if (!faction || !faction.GetFactionIdentity())
			return voices;

		array<ref SoundIdentity> identities = {};
		faction.GetFactionIdentity().GetSoundIdentities(identities);
		foreach (SoundIdentity identity : identities)
		{
			if (!identity || FindVoice(voices, identity.GetVoiceID(), 0) >= 0)
				continue;

			AddVoice(voices, identity.GetVoiceID(), 0);
			AddVoice(voices, identity.GetVoiceID(), 1);
			AddVoice(voices, identity.GetVoiceID(), -1);
		}

		return voices;
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddVoice(notnull array<ref PPS_Voice> voices, int id, int pitch)
	{
		PPS_Voice voice = new PPS_Voice();
		voice.m_iId = id;
		voice.m_iPitch = pitch;
		voices.Insert(voice);
	}

	//------------------------------------------------------------------------------------------------
	//! \return Index or -1
	static int FindVoice(notnull array<ref PPS_Voice> voices, int id, int pitch)
	{
		foreach (int i, PPS_Voice voice : voices)
		{
			if (voice.m_iId == id && voice.m_iPitch == pitch)
				return i;
		}

		return -1;
	}

	//------------------------------------------------------------------------------------------------
	//! \param pitch See PPS_Voice.m_iPitch
	static float ToEnginePitch(int pitch)
	{
		return pitch * PITCH;
	}

	//------------------------------------------------------------------------------------------------
	//! \return See PPS_Voice.m_iPitch
	static int FromEnginePitch(float pitch)
	{
		if (pitch > PITCH * 0.5)
			return 1;

		if (pitch < PITCH * -0.5)
			return -1;

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	//! SoundIdentity.GetPitch() returns an int, so 0.9 would become 0. The sound signal has the real value.
	static float GetEnginePitch(notnull IEntity character, notnull SoundIdentity sound)
	{
		SignalsManagerComponent signals = SignalsManagerComponent.Cast(character.FindComponent(SignalsManagerComponent));
		if (!signals)
			return sound.GetPitch();

		const int index = signals.FindSignal("IdentityPitch");
		if (index < 0)
			return sound.GetPitch();

		return signals.GetSignalValue(index);
	}

	//------------------------------------------------------------------------------------------------
	//! Only heard on this machine
	static void PlaySample(notnull IEntity character)
	{
		SCR_CommunicationSoundComponent sound = SCR_CommunicationSoundComponent.Cast(character.FindComponent(SCR_CommunicationSoundComponent));
		if (!sound)
			return;

		array<string> lines = {SCR_SoundEvent.SOUND_REPORTS_STATUS_CLEAR, SCR_SoundEvent.SOUND_REPORTS_STATUS_ENGAGING};
		sound.SoundEventPriority(lines.GetRandomElement(), SAMPLE_PRIORITY, true);
	}
}
