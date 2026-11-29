// A phantom made of a real infected: server AI, real animations and sounds, runs at its victim, strikes
// once and dissolves. Only the victim sees and hears it: on every other client the body is hidden and
// silent. The network id of the victim is synchronised; each client compares it with its own player.
//
// The server drives it from ModCommandHandlerInside: alerted, sprinting, heading straight to the victim,
// and its own lunge attack once in range. The vanilla fight logic is skipped, so it never attacks
// anybody else; the hit itself is a harmless "Dummy_Light" (the victim's hit reaction and sounds)
// plus the psi damage applied by PsiZone_Server.
class PsiPhantom_Zombie extends ZombieMaleBase
{
	// synchronised
	protected int m_PsiOwnerLow;
	protected int m_PsiOwnerHigh;
	protected bool m_PsiOwnerSet;

	// server
	protected PlayerBase m_PsiTarget;
	protected float m_PsiLife;
	protected float m_PsiMaxLife = 25;
	protected float m_PsiAttackCd;
	protected bool m_PsiHitDone;
	protected bool m_PsiGone;

	// client
	protected bool m_PsiVisible;
	protected bool m_PsiShown = true;
	protected float m_PsiFlicker;
	protected Particle m_PsiMist;

	override void Init()
	{
		super.Init();
		RegisterNetSyncVariableInt("m_PsiOwnerLow");
		RegisterNetSyncVariableInt("m_PsiOwnerHigh");
		RegisterNetSyncVariableBool("m_PsiOwnerSet");
	}

	// ================================================================= server

	void PsiSetup(PlayerBase target, float maxLife)
	{
		m_PsiTarget = target;
		m_PsiMaxLife = maxLife;
		int lo, hi;
		target.GetNetworkID(lo, hi);
		m_PsiOwnerLow = lo;
		m_PsiOwnerHigh = hi;
		m_PsiOwnerSet = true;
		SetSynchDirty();
	}

	PlayerBase PsiGetTarget()
	{
		return m_PsiTarget;
	}

	bool PsiIsGone()
	{
		return m_PsiGone;
	}

	override bool ModCommandHandlerInside(float pDt, int pCurrentCommandID, bool pCurrentCommandFinished)
	{
		if (!GetGame().IsServer() || !m_PsiOwnerSet)
			return super.ModCommandHandlerInside(pDt, pCurrentCommandID, pCurrentCommandFinished);

		// from here on the vanilla logic (mind states, fight with whatever the AI sees) is skipped
		if (m_PsiGone)
			return true;

		m_PsiLife += pDt;
		if (!m_PsiTarget || !m_PsiTarget.IsAlive() || m_PsiLife > m_PsiMaxLife)
		{
			PsiVanish(false);
			return true;
		}

		vector targetPos = m_PsiTarget.GetPosition();
		vector myPos = GetPosition();
		float dist = vector.Distance(targetPos, myPos);

		if (pCurrentCommandID == DayZInfectedConstants.COMMANDID_ATTACK)
		{
			DayZInfectedCommandAttack attack = GetCommand_Attack();
			if (attack && attack.WasHit() && !m_PsiHitDone)
			{
				m_PsiHitDone = true;
				if (dist <= 2.8)
					PsiStrike();
			}
			return true;
		}

		if (pCurrentCommandID != DayZInfectedConstants.COMMANDID_MOVE)
			return true;

		DayZInfectedInputController ic = GetInputController();
		if (!ic)
			return true;

		vector dir = targetPos - myPos;
		dir[1] = 0;
		float yaw = dir.VectorToAngles()[0];
		ic.OverrideAlertLevel(true, true, 4, 1.0);
		ic.OverrideMovementSpeed(true, 3.0);
		ic.OverrideTurnSpeed(true, Math.PI2);
		ic.OverrideHeading(true, yaw * Math.DEG2RAD);

		if (m_PsiAttackCd > 0)
		{
			m_PsiAttackCd -= pDt;
			return true;
		}

		if (dist < 4.0)
		{
			int pitch = GetAttackPitch(m_PsiTarget);
			DayZInfectedAttackType type = GetDayZInfectedType().ChooseAttack(DayZInfectedAttackGroupType.CHASE, dist, pitch);
			if (!type)
				type = GetDayZInfectedType().ChooseAttack(DayZInfectedAttackGroupType.FIGHT, dist, pitch);
			if (type)
			{
				m_ActualTarget = m_PsiTarget;
				m_ActualAttackType = type;
				m_PsiHitDone = false;
				StartCommand_Attack(m_PsiTarget, type.m_Type, type.m_Subtype);
				m_PsiAttackCd = 1.2;
			}
		}
		return true;
	}

	// the lunge reached the victim
	protected void PsiStrike()
	{
		if (!m_PsiTarget)
			return;
		// the victim's own hit reaction (animation, voice, camera) without vanilla damage
		vector hitPos = m_PsiTarget.ModelToWorld(m_PsiTarget.GetDefaultHitPosition());
		DamageSystem.CloseCombatDamageName(this, m_PsiTarget, m_PsiTarget.GetHitComponentForAI(), "Dummy_Light", hitPos);
		PsiZone_Server.Get().OnZombieHit(m_PsiTarget, GetPosition());
		PsiVanish(true);
	}

	// gone: after the hit, when shot, when the victim died / ran too long
	void PsiVanish(bool afterHit)
	{
		if (m_PsiGone || !GetGame().IsServer())
			return;
		m_PsiGone = true;
		PsiZone_Server.Get().OnZombieGone(this, m_PsiTarget, afterHit);
		// a moment later: never delete an entity inside its own command handler
		GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(PsiDelete, 150, false);
	}

	protected void PsiDelete()
	{
		GetGame().ObjectDelete(this);
	}

	override void EEHitBy(TotalDamageResult damageResult, int damageType, EntityAI source, int component, string dmgZone, string ammo, vector modelPos, float speedCoef)
	{
		super.EEHitBy(damageResult, damageType, source, component, dmgZone, ammo, modelPos, speedCoef);
		// a phantom dissolves from any hit
		if (GetGame().IsServer() && m_PsiOwnerSet)
			PsiVanish(false);
	}

	override void EEKilled(Object killer)
	{
		super.EEKilled(killer);
		if (GetGame().IsServer() && m_PsiOwnerSet)
			PsiVanish(false);
	}

	override void EEDelete(EntityAI parent)
	{
		if (GetGame().IsServer() && m_PsiOwnerSet && !m_PsiGone)
		{
			m_PsiGone = true;
			PsiZone_Server.Get().OnZombieGone(this, m_PsiTarget, false);
		}
		PsiClientCleanup();
		super.EEDelete(parent);
	}

	// ================================================================= client

	override void EEInit()
	{
		super.EEInit();
		// hidden until the owner is known: nobody else may get even a glimpse
		if (!GetGame().IsDedicatedServer())
			SetInvisible(true);
	}

	override void OnVariablesSynchronized()
	{
		super.OnVariablesSynchronized();
		PsiUpdateVisibility();
	}

	protected void PsiUpdateVisibility()
	{
		if (GetGame().IsDedicatedServer() || !m_PsiOwnerSet)
			return;
		bool mine = false;
		Man me = GetGame().GetPlayer();
		if (me)
		{
			int lo, hi;
			me.GetNetworkID(lo, hi);
			mine = lo == m_PsiOwnerLow && hi == m_PsiOwnerHigh;
		}
		if (mine == m_PsiVisible)
			return;
		m_PsiVisible = mine;
		SetInvisible(!mine);
		if (mine)
		{
			PsiZoneSettings cfg = PsiZone_Client.Get().GetConfig();
			if (cfg.PhantomTranslucent && cfg.PhantomGhostTexture != "")
				PsiMakeTranslucent(cfg.PhantomGhostTexture);
			int pid = PsiZoneUtil.ParticleId(cfg.PhantomParticle);
			if (pid > 0 && !m_PsiMist)
				m_PsiMist = ParticleManager.GetInstance().PlayOnObject(pid, this, "0 1 0");
			PsiZone_Client.Get().RegisterZombie(this);
		}
		else
		{
			PsiClientCleanup();
		}
	}

	// the body becomes a half transparent ghost: a texture with alpha on every hidden selection
	// (the same trick the game uses for the building holograms)
	protected void PsiMakeTranslucent(string texture)
	{
		TStringArray sels = new TStringArray();
		ConfigGetTextArray("hiddenSelections", sels);
		for (int i = 0; i < sels.Count(); i++)
			SetObjectTexture(i, texture);
	}

	// every frame on the owner's client: a ghost that is not quite there
	void PsiClientFrame(float dt)
	{
		if (!m_PsiVisible)
			return;
		m_PsiFlicker -= dt;
		if (m_PsiFlicker > 0)
			return;
		bool show = Math.RandomFloat01() < 0.88;
		if (show != m_PsiShown)
		{
			m_PsiShown = show;
			SetInvisible(!show);
		}
		if (show)
			m_PsiFlicker = Math.RandomFloatInclusive(0.08, 0.35);
		else
			m_PsiFlicker = Math.RandomFloatInclusive(0.03, 0.09);
	}

	protected void PsiClientCleanup()
	{
		if (m_PsiMist)
		{
			m_PsiMist.Stop();
			m_PsiMist = null;
		}
	}

	bool PsiIsVisibleHere()
	{
		return m_PsiVisible;
	}

	// silence for everybody but the victim
	protected bool PsiMuted()
	{
		return !GetGame().IsDedicatedServer() && m_PsiOwnerSet && !m_PsiVisible;
	}

	override void OnSoundEvent(int event_id, string event_user_string)
	{
		if (PsiMuted())
			return;
		super.OnSoundEvent(event_id, event_user_string);
	}

	override void OnSoundVoiceEvent(int event_id, string event_user_string)
	{
		if (PsiMuted())
			return;
		super.OnSoundVoiceEvent(event_id, event_user_string);
	}

	override void OnStepEvent(int event_id, string event_user_string)
	{
		if (PsiMuted())
			return;
		super.OnStepEvent(event_id, event_user_string);
	}

	override protected void HandleSoundEvents()
	{
		if (PsiMuted() || (!GetGame().IsDedicatedServer() && !m_PsiOwnerSet))
			return;
		super.HandleSoundEvents();
	}
};

// the looks: one script class per vanilla model (config classes of the same names, see config.cpp)
class PsiPhantom_Zombie_Black extends PsiPhantom_Zombie {};
class PsiPhantom_Zombie_Green extends PsiPhantom_Zombie {};
class PsiPhantom_Zombie_Red extends PsiPhantom_Zombie {};
// the mummy body (no glowing eyes: the vanilla mummy light would be seen by everybody)
class PsiPhantom_Mummy extends PsiPhantom_Zombie {};
