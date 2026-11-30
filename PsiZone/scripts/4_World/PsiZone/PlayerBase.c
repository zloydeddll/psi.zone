modded class PlayerBase
{
	// synchronised to clients; the local player draws the HUD and the effects from them
	protected float m_PsiZoneLevel;     // 0..100 accumulated psi
	protected float m_PsiZoneField;     // 0..1 zone field at the player before protection
	protected int m_PsiZoneFlags;       // PsiZoneFlag bits

	override void Init()
	{
		super.Init();
		RegisterNetSyncVariableFloat("m_PsiZoneLevel", 0, 100, 1);
		RegisterNetSyncVariableFloat("m_PsiZoneField", 0, 1, 2);
		RegisterNetSyncVariableInt("m_PsiZoneFlags", 0, 63);
	}

	float PsiZone_GetLevel()
	{
		return m_PsiZoneLevel;
	}

	float PsiZone_GetField()
	{
		return m_PsiZoneField;
	}

	int PsiZone_GetFlags()
	{
		return m_PsiZoneFlags;
	}

	// server: only marks dirty when something visible changed (saves network)
	void PsiZone_SetState(float level, float field, int flags)
	{
		if (!GetGame().IsServer())
			return;
		bool dirty = false;
		if (Math.AbsFloat(level - m_PsiZoneLevel) >= 0.1 || (level == 0 && m_PsiZoneLevel != 0) || (level == 100 && m_PsiZoneLevel != 100))
			dirty = true;
		if (Math.AbsFloat(field - m_PsiZoneField) >= 0.01 || (field == 0 && m_PsiZoneField != 0))
			dirty = true;
		if (flags != m_PsiZoneFlags)
			dirty = true;
		m_PsiZoneLevel = level;
		m_PsiZoneField = field;
		m_PsiZoneFlags = flags;
		if (dirty)
			SetSynchDirty();
	}

	override void OnRPC(PlayerIdentity sender, int rpc_type, ParamsReadContext ctx)
	{
		super.OnRPC(sender, rpc_type, ctx);
		if (rpc_type != PSIZONE_RPC)
			return;

		int msg;
		if (!ctx.Read(msg))
			return;

		if (msg == PsiZoneMsg.VPP_REQUEST || msg == PsiZoneMsg.VPP_CMD)
		{
			if (!GetGame().IsServer())
				return;
			if (sender && (!GetIdentity() || GetIdentity().GetId() != sender.GetId()))
				return;
			PsiZoneVppServer.OnMessage(this, msg, ctx);
			return;
		}

		if (msg == PsiZoneMsg.HELLO)
		{
			if (!GetGame().IsServer())
				return;
			// a client may speak only for himself (sender is null in offline mode)
			if (sender && (!GetIdentity() || GetIdentity().GetId() != sender.GetId()))
				return;
			PsiZone_Server.Get().OnHello(this);
			return;
		}

		if (GetGame().IsClient() || !GetGame().IsMultiplayer())
			PsiZone_Client.Get().OnMessage(this, msg, ctx);
	}

	override void EEKilled(Object killer)
	{
		super.EEKilled(killer);
		if (GetGame().IsServer())
			PsiZone_Server.Get().OnPlayerDied(this);
	}

	// psi tablets: the modifier lives on the server
	bool PsiZone_HasTablets()
	{
		return GetModifiersManager() && GetModifiersManager().IsModifierActive(PsiZoneModifiers.MDF_PSITABLETS);
	}
};
