// A zone as the client knows it (for smooth local effects; the gameplay is decided by the server).
class PsiZone_ClientZone
{
	int Id;
	vector Position;
	float Radius;
	float Strength;
	float GrowLeft;     // seconds left to grow
	float GrowTotal;

	float FieldAt(vector pos, float edgeFade)
	{
		float r = Radius;
		if (GrowLeft > 0 && GrowTotal > 0)
			r = Radius * Math.Clamp(1 - GrowLeft / GrowTotal, 0, 1);
		if (r <= 0)
			return 0;
		float dx = pos[0] - Position[0];
		float dz = pos[2] - Position[2];
		float d2 = dx * dx + dz * dz;
		if (d2 > r * r)
			return 0;
		if (edgeFade <= 0)
			return 1;
		float f = (r - Math.Sqrt(d2)) / (r * edgeFade);
		return Math.Clamp(f, 0, 1);
	}
};

// Client side of the local player: effects, sounds, phantoms, HUD.
class PsiZone_Client
{
	protected static ref PsiZone_Client s_Instance;

	protected ref PsiZoneSettings m_Cfg;
	protected bool m_HasConfig;
	protected float m_HelloTimer;
	protected ref array<ref PsiZone_ClientZone> m_Zones = new array<ref PsiZone_ClientZone>();
	protected ref array<ref PsiZone_Phantom> m_Phantoms = new array<ref PsiZone_Phantom>();
	protected ref PsiZone_Hud m_Hud;
	protected ref array<PsiPhantom_Zombie> m_Zombies = new array<PsiPhantom_Zombie>();

	protected PPERequester_PsiZone m_PPE;
	protected bool m_PPERunning;
	protected float m_Tint;
	protected float m_Psi;
	protected float m_Flash;
	protected float m_Time;

	protected EffectSound m_Ambient;
	protected Particle m_Fog;
	protected float m_WhisperTimer = 10;
	protected float m_HeartTimer;
	protected PlayerBase m_LastPlayer;

	static PsiZone_Client Get()
	{
		if (!s_Instance)
			s_Instance = new PsiZone_Client();
		return s_Instance;
	}

	void PsiZone_Client()
	{
		m_Cfg = new PsiZoneSettings();
		m_Cfg.Defaults();
	}

	static void Destroy()
	{
		if (s_Instance)
			s_Instance.Cleanup();
		s_Instance = null;
	}

	void Cleanup()
	{
		ClearPhantoms();
		StopAmbient();
		StopFog();
		if (m_PPE && m_PPERunning)
			m_PPE.Stop();
		m_PPERunning = false;
		m_Hud = null;
	}

	// ---------------------------------------------------------------- network

	void OnMessage(PlayerBase target, int msg, ParamsReadContext ctx)
	{
		if (msg == PsiZoneMsg.CONFIG)
			ReadConfig(ctx);
		else if (msg == PsiZoneMsg.ZONES)
			ReadZones(ctx);
		else if (msg == PsiZoneMsg.PHANTOM)
			ReadPhantom(ctx);
		else if (msg == PsiZoneMsg.PHANTOM_HIT)
			ReadHit(ctx);
		else if (msg == PsiZoneMsg.PHANTOMS_CLEAR)
			ClearPhantoms();
	}

	protected void ReadConfig(ParamsReadContext ctx)
	{
		PsiZoneSettings c = new PsiZoneSettings();
		if (!ctx.Read(c.EffectsStrength)) return;
		if (!ctx.Read(c.HudAlwaysVisible)) return;
		if (!ctx.Read(c.HudX)) return;
		if (!ctx.Read(c.HudY)) return;
		if (!ctx.Read(c.HudSize)) return;
		if (!ctx.Read(c.DamageStartLevel)) return;
		if (!ctx.Read(c.PhantomMinLevel)) return;
		if (!ctx.Read(c.FogParticle)) return;
		if (!ctx.Read(c.PhantomParticle)) return;
		if (!ctx.Read(c.PhantomMode)) return;
		if (!ctx.Read(c.PhantomTranslucent)) return;
		if (!ctx.Read(c.PhantomGhostTexture)) return;
		if (!ctx.Read(c.UnconsciousVolume)) return;
		if (!ctx.Read(c.KnockoutLevel)) return;
		int n;
		if (!ctx.Read(n)) return;
		c.PhantomModels = new array<string>();
		for (int i = 0; i < n; i++)
		{
			string m;
			if (!ctx.Read(m)) return;
			c.PhantomModels.Insert(m);
		}
		c.Protection = new array<ref PsiZoneProtection>();
		m_Cfg = c;
		m_HasConfig = true;
		// the fog may have changed
		StopFog();
	}

	protected void ReadZones(ParamsReadContext ctx)
	{
		int n;
		if (!ctx.Read(n))
			return;
		array<ref PsiZone_ClientZone> zones = new array<ref PsiZone_ClientZone>();
		for (int i = 0; i < n; i++)
		{
			PsiZone_ClientZone z = new PsiZone_ClientZone();
			if (!ctx.Read(z.Id)) return;
			if (!ctx.Read(z.Position)) return;
			if (!ctx.Read(z.Radius)) return;
			if (!ctx.Read(z.Strength)) return;
			if (!ctx.Read(z.GrowLeft)) return;
			if (!ctx.Read(z.GrowTotal)) return;
			zones.Insert(z);
		}
		m_Zones = zones;
	}

	protected void ReadPhantom(ParamsReadContext ctx)
	{
		int id, model;
		float angle, dist, travel;
		if (!ctx.Read(id)) return;
		if (!ctx.Read(model)) return;
		if (!ctx.Read(angle)) return;
		if (!ctx.Read(dist)) return;
		if (!ctx.Read(travel)) return;

		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		if (!player || !player.IsAlive())
			return;
		string cls = "";
		if (m_Cfg.PhantomModels && model >= 0 && model < m_Cfg.PhantomModels.Count())
			cls = m_Cfg.PhantomModels[model];
		m_Phantoms.Insert(new PsiZone_Phantom(id, cls, m_Cfg.PhantomParticle, angle, dist, travel, player));
	}

	protected void ReadHit(ParamsReadContext ctx)
	{
		int id;
		float dmg;
		if (!ctx.Read(id)) return;
		if (!ctx.Read(dmg)) return;

		for (int i = m_Phantoms.Count() - 1; i >= 0; i--)
		{
			if (m_Phantoms[i].m_Id == id)
			{
				m_Phantoms[i].Destroy();
				m_Phantoms.Remove(i);
			}
		}

		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		if (!player)
			return;
		// no sound of our own: the hit reaction of the game itself plays (zombie mode) and the flash below
		float strength = 0.5;
		if (dmg > 0)
			strength = 1.0;
		m_Flash = Math.Max(m_Flash, strength);
		if (player.GetCurrentCamera())
			player.GetCurrentCamera().SpawnCameraShake(0.6 * strength);
		if (m_Hud)
			m_Hud.OnHit();
	}

	// the client part of the settings, as the server sent it
	PsiZoneSettings GetConfig()
	{
		return m_Cfg;
	}

	// a phantom infected that this client sees (it is ours)
	void RegisterZombie(PsiPhantom_Zombie z)
	{
		if (z && m_Zombies.Find(z) < 0)
			m_Zombies.Insert(z);
	}

	protected void ClearPhantoms()
	{
		foreach (PsiZone_Phantom p : m_Phantoms)
		{
			if (p)
				p.Destroy();
		}
		m_Phantoms.Clear();
	}

	// ---------------------------------------------------------------- frame

	// called from MissionGameplay.OnUpdate; hidden = a menu / map is open
	void Update(float dt, bool hidden)
	{
		PlayerBase player = PlayerBase.Cast(GetGame().GetPlayer());
		if (player != m_LastPlayer)
		{
			// new character (respawn / reconnect): everything starts again
			m_LastPlayer = player;
			m_HasConfig = false;
			m_HelloTimer = 0;
			ClearPhantoms();
		}
		if (!player)
			return;

		if (!m_HasConfig)
		{
			m_HelloTimer -= dt;
			if (m_HelloTimer <= 0)
			{
				m_HelloTimer = 5;
				ScriptRPC rpc = PsiZoneUtil.Begin(PsiZoneMsg.HELLO);
				rpc.Send(player, PSIZONE_RPC, true, null);
			}
		}

		m_Time += dt;
		bool alive = player.IsAlive();

		// zones grow locally between the server updates
		foreach (PsiZone_ClientZone z : m_Zones)
		{
			if (z.GrowLeft > 0)
				z.GrowLeft = Math.Max(0, z.GrowLeft - dt);
		}

		float level = player.PsiZone_GetLevel();
		int flags = player.PsiZone_GetFlags();
		float field = LocalField(player.GetPosition());
		if (!alive)
		{
			level = 0;
			field = 0;
			flags = 0;
		}

		// smooth towards the targets
		float fx = m_Cfg.EffectsStrength;
		float tintTarget = field * fx;
		float psiTarget = Math.Clamp(level / 100.0, 0, 1) * fx;
		// knocked out by psi: the world swims behind the closed eyes
		bool psiKo = alive && player.IsUnconscious() && level >= m_Cfg.PhantomMinLevel;
		if (psiKo)
			psiTarget = Math.Max(psiTarget, 0.85 * fx);
		UpdateUnconsciousSound(player, psiKo);
		m_Tint += (tintTarget - m_Tint) * Math.Min(1, dt * 1.5);
		m_Psi += (psiTarget - m_Psi) * Math.Min(1, dt * 1.0);
		m_Flash = Math.Max(0, m_Flash - dt * 1.8);
		UpdatePPE();

		UpdateSounds(dt, player, level, field, flags);
		UpdateFog(player, field);

		for (int i = m_Phantoms.Count() - 1; i >= 0; i--)
		{
			PsiZone_Phantom ph = m_Phantoms[i];
			if (!ph || ph.IsDone())
			{
				m_Phantoms.Remove(i);
				continue;
			}
			ph.Update(dt, player);
		}

		for (int zi = m_Zombies.Count() - 1; zi >= 0; zi--)
		{
			PsiPhantom_Zombie zb = m_Zombies[zi];
			if (!zb || !zb.PsiIsVisibleHere())
			{
				m_Zombies.Remove(zi);
				continue;
			}
			zb.PsiClientFrame(dt);
		}

		if (!m_Hud)
			m_Hud = new PsiZone_Hud();
		m_Hud.Update(dt, level, field, flags, m_Cfg, hidden || !alive);
	}

	protected float LocalField(vector pos)
	{
		float best = 0;
		foreach (PsiZone_ClientZone z : m_Zones)
		{
			float f = z.FieldAt(pos, 0.25);
			if (f > best)
				best = f;
		}
		return best;
	}

	protected void UpdatePPE()
	{
		bool need = m_Tint > 0.005 || m_Psi > 0.005 || m_Flash > 0.005;
		if (!m_PPE)
			Class.CastTo(m_PPE, PPERequesterBank.GetRequester(PPERequester_PsiZone));
		if (!m_PPE)
			return;
		if (need)
		{
			if (!m_PPERunning)
			{
				m_PPE.Start();
				m_PPERunning = true;
			}
			m_PPE.SetValues(m_Tint, m_Psi, m_Flash, m_Time);
		}
		else if (m_PPERunning)
		{
			m_PPE.Stop();
			m_PPERunning = false;
		}
	}

	protected void UpdateSounds(float dt, PlayerBase player, float level, float field, int flags)
	{
		// ambient hum inside a zone (heard with protection too, quieter)
		if (field > 0.02)
		{
			// IsSoundPlaying is false until the wave loads, so only the reference is checked
			if (!m_Ambient)
				m_Ambient = SEffectManager.PlaySoundOnObject("PsiZone_Ambient_SoundSet", player, 2, 2, true);
			if (m_Ambient)
			{
				float vol = 0.25 + 0.75 * field;
				if ((flags & (PsiZoneFlag.HELMET | PsiZoneFlag.TABLETS)) != 0)
					vol *= 0.4;
				m_Ambient.SetSoundVolume(vol);
			}
		}
		else
		{
			StopAmbient();
		}

		if (!player.IsAlive())
			return;

		// whispers once the level is noticeable
		if (level >= m_Cfg.PhantomMinLevel * 0.5 && level > 5)
		{
			m_WhisperTimer -= dt;
			if (m_WhisperTimer <= 0)
			{
				// the whispering of the game's spooky areas (real voices, no synthesis)
				EffectSound w = SEffectManager.PlaySoundOnObject("SpookyArea_Whispering_SoundSet", player);
				if (w)
					w.SetSoundAutodestroy(true);
				float k = level / 100.0;
				m_WhisperTimer = Math.Lerp(22, 6, k) * Math.RandomFloatInclusive(0.6, 1.4);
			}
		}

		// heartbeat once it hurts
		if ((flags & PsiZoneFlag.DAMAGE) != 0)
		{
			m_HeartTimer -= dt;
			if (m_HeartTimer <= 0)
			{
				EffectSound h = SEffectManager.PlaySoundOnObject("PsiZone_Heartbeat_SoundSet", player);
				if (h)
					h.SetSoundAutodestroy(true);
				float hk = Math.Clamp((level - m_Cfg.DamageStartLevel) / Math.Max(1, 100 - m_Cfg.DamageStartLevel), 0, 1);
				m_HeartTimer = Math.Lerp(1.1, 0.42, hk);
			}
		}
		else
		{
			m_HeartTimer = 0;
		}
	}

	// vanilla silences every sound while unconscious; knocked out by psi, the psi sounds stay
	// (muffled by the game's unconscious filter, at UnconsciousVolume of the player's volume)
	protected bool m_KoSound;

	protected void UpdateUnconsciousSound(PlayerBase player, bool psiKo)
	{
		if (psiKo && !m_KoSound && m_Cfg.UnconsciousVolume > 0)
		{
			m_KoSound = true;
			g_Game.GetSoundScene().SetSoundVolume(g_Game.m_volume_sound * m_Cfg.UnconsciousVolume, 2);
		}
		else if (!psiKo && m_KoSound)
		{
			m_KoSound = false;
			// awake: vanilla sets the volume back itself; still unconscious (psi let go): silence as vanilla does
			if (player && player.IsUnconscious())
				g_Game.GetSoundScene().SetSoundVolume(0, 2);
		}
	}

	protected void StopAmbient()
	{
		if (m_Ambient)
		{
			m_Ambient.SoundStop();
			m_Ambient = null;
		}
	}

	protected void UpdateFog(PlayerBase player, float field)
	{
		int pid = PsiZoneUtil.ParticleId(m_Cfg.FogParticle);
		bool want = field > 0.05 && pid > 0;
		if (want && !m_Fog)
		{
			m_Fog = ParticleManager.GetInstance().PlayOnObject(pid, player);
		}
		else if (!want && m_Fog)
		{
			StopFog();
		}
	}

	protected void StopFog()
	{
		if (m_Fog)
		{
			m_Fog.Stop();
			m_Fog = null;
		}
	}
};
