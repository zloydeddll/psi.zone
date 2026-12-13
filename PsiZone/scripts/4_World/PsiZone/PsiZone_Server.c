// Server state of one player.
class PsiZone_PlayerState
{
	float m_Level;
	float m_NextPhantomAt;      // server time (seconds)
	int m_ActivePhantoms;
	int m_PhantomGeneration;
	float m_HelmetWearAcc;      // fractional item damage not applied yet
	float m_KoPhaseEnd;         // knockout cycle: when the current phase ends (0 = no cycle)
	bool m_KoReleased;          // in the short awake phase
};

// Server side: zones, psi level of every player, damage, phantom scheduling.
// Zones can be added / removed at runtime (chat commands /psi): every change is sent to all clients at once.
class PsiZone_Server
{
	protected static ref PsiZone_Server s_Instance;

	protected ref PsiZoneSettings m_Settings;
	protected ref PsiZoneFile m_File;                         // persistent zones (zones.json)
	protected ref array<ref PsiZoneData> m_Zones;             // persistent + temporary, the live list
	protected ref map<string, ref PsiZone_PlayerState> m_States; // by Steam ID
	protected ref array<PsiPhantom_Zombie> m_Zombies = new array<PsiPhantom_Zombie>();
	protected int m_NextZoneId = 1;
	protected int m_NextPhantomId = 1;
	protected int m_NextPhantomGeneration = 1;
	protected float m_Now;                                   // seconds since the start
	protected bool m_Running;

	static PsiZone_Server Get()
	{
		if (!s_Instance)
			s_Instance = new PsiZone_Server();
		return s_Instance;
	}

	void PsiZone_Server()
	{
		m_Zones = new array<ref PsiZoneData>();
		m_States = new map<string, ref PsiZone_PlayerState>();
	}

	void Start()
	{
		if (m_Running)
			return;
		m_Running = true;
		m_Settings = PsiZoneSettings.Load();
		LoadZones(false);
		GetGame().GetCallQueue(CALL_CATEGORY_GAMEPLAY).CallLater(Tick, m_Settings.TickSeconds * 1000, true);
		Print("[PsiZone] server started, zones: " + m_Zones.Count());
	}

	PsiZoneSettings GetSettings()
	{
		return m_Settings;
	}

	float Now()
	{
		return m_Now;
	}

	// ---------------------------------------------------------------- zones

	// keepTemporary: /psi reload keeps the zones created by commands
	protected bool LoadZones(bool keepTemporary)
	{
		m_File = PsiZoneFile.Load();
		if (!m_File)
			return false;

		array<ref PsiZoneData> temp = new array<ref PsiZoneData>();
		if (keepTemporary)
		{
			foreach (PsiZoneData t : m_Zones)
			{
				if (t.m_Temporary)
					temp.Insert(t);
			}
		}
		m_Zones.Clear();
		int utcDay, utcSecond;
		PsiZoneData.UtcTime(utcDay, utcSecond);
		foreach (PsiZoneData z : m_File.Zones)
		{
			if (!z || !z.RestoreExpiry(m_Now, utcDay, utcSecond))
				continue;
			z.m_Id = m_NextZoneId++;
			z.m_Temporary = false;
			m_Zones.Insert(z);
		}
		foreach (PsiZoneData tz : temp)
		{
			m_Zones.Insert(tz);
		}
		return true;
	}

	bool Reload()
	{
		float oldTick = m_Settings.TickSeconds;
		m_Settings = PsiZoneSettings.Load();
		bool loaded = LoadZones(true);
		if (oldTick != m_Settings.TickSeconds)
		{
			GetGame().GetCallQueue(CALL_CATEGORY_GAMEPLAY).Remove(Tick);
			GetGame().GetCallQueue(CALL_CATEGORY_GAMEPLAY).CallLater(Tick, m_Settings.TickSeconds * 1000, true);
		}
		BroadcastConfig();
		BroadcastZones();
		return loaded;
	}

	array<ref PsiZoneData> GetZones()
	{
		return m_Zones;
	}

	// shape: PsiZoneShape (a rectangle / oval needs width and length in metres, angle = compass heading)
	PsiZoneData AddZone(string name, vector pos, float radius, float strength, bool phantoms, float minutes, float growSeconds, bool temporary, int shape = 0, float width = 0, float length = 0, float angle = 0)
	{
		PsiZoneData z = new PsiZoneData();
		z.m_Id = m_NextZoneId++;
		if (name == "")
			name = "Пси-зона " + z.m_Id;
		z.Name = name;
		pos[1] = GetGame().SurfaceY(pos[0], pos[2]);
		z.Position = pos;
		z.Radius = Math.Max(1, radius);
		z.SetShape(shape, width, length, angle);
		z.Strength = Math.Max(0, strength);
		z.Phantoms = phantoms;
		z.Enabled = true;
		z.m_Temporary = temporary;
		z.m_BornAt = m_Now;
		z.m_GrowSeconds = Math.Max(0, growSeconds);
		z.SetExpiry(minutes, m_Now);
		m_Zones.Insert(z);
		if (!temporary && !SaveZones())
			z.m_Temporary = true;
		Log("zone added: " + z.Describe(m_Now));
		BroadcastZones();
		return z;
	}

	bool RemoveZone(PsiZoneData z)
	{
		int i = m_Zones.Find(z);
		if (i < 0)
			return false;
		bool persistent = !z.m_Temporary;
		Log("zone removed: " + z.Describe(m_Now));
		m_Zones.Remove(i);
		if (persistent)
			SaveZones();
		BroadcastZones();
		return true;
	}

	// a temporary zone becomes persistent (written to zones.json); its timer is dropped
	bool MakePersistent(PsiZoneData z)
	{
		bool wasTemporary = z.m_Temporary;
		float expiresAt = z.m_ExpiresAt;
		int expiresOnUtcDay = z.ExpiresOnUtcDay;
		int expiresAtUtcSecond = z.ExpiresAtUtcSecond;
		z.m_Temporary = false;
		z.SetExpiry(0, m_Now);
		if (!SaveZones())
		{
			z.m_Temporary = wasTemporary;
			z.m_ExpiresAt = expiresAt;
			z.ExpiresOnUtcDay = expiresOnUtcDay;
			z.ExpiresAtUtcSecond = expiresAtUtcSecond;
			return false;
		}
		BroadcastZones();
		return true;
	}

	// call after changing fields of a zone
	void ZoneChanged(PsiZoneData z)
	{
		if (!z.m_Temporary)
			SaveZones();
		BroadcastZones();
	}

	protected bool SaveZones()
	{
		if (!m_File)
		{
			Print("[PsiZone] !!! zones.json not saved: reload a valid file first");
			return false;
		}
		m_File.Zones.Clear();
		foreach (PsiZoneData z : m_Zones)
		{
			if (!z.m_Temporary)
				m_File.Zones.Insert(z);
		}
		return m_File.Save();
	}

	// by id ("3", "#3"), by name (case-insensitive, may be partial) or "near" = the closest to pos
	PsiZoneData FindZone(string key, vector pos)
	{
		key = key.Trim();
		if (key == "")
			return null;
		string lower = key;
		lower.ToLower();
		if (lower == "near" || lower == "рядом" || lower == "ближ")
			return Nearest(pos);

		string idText = key;
		if (idText.IndexOf("#") == 0)
			idText = idText.Substring(1, idText.Length() - 1);
		int id = idText.ToInt();
		if (id > 0 && id.ToString() == idText)
		{
			foreach (PsiZoneData z : m_Zones)
			{
				if (z.m_Id == id)
					return z;
			}
			return null;
		}

		PsiZoneData partial;
		foreach (PsiZoneData n : m_Zones)
		{
			string zn = n.Name;
			zn.ToLower();
			if (zn == lower)
				return n;
			if (!partial && zn.Contains(lower))
				partial = n;
		}
		return partial;
	}

	PsiZoneData ById(int id)
	{
		foreach (PsiZoneData z : m_Zones)
		{
			if (z.m_Id == id)
				return z;
		}
		return null;
	}

	PsiZoneData Nearest(vector pos)
	{
		PsiZoneData best;
		float bestD = 1e12;
		foreach (PsiZoneData z : m_Zones)
		{
			float dx = pos[0] - z.Position[0];
			float dz = pos[2] - z.Position[2];
			float d = dx * dx + dz * dz;
			if (d < bestD)
			{
				bestD = d;
				best = z;
			}
		}
		return best;
	}

	// ---------------------------------------------------------------- players

	protected PsiZone_PlayerState State(PlayerBase p, bool create = true)
	{
		if (!p || !p.GetIdentity())
			return null;
		string id = p.GetIdentity().GetPlainId();
		PsiZone_PlayerState s;
		if (m_States.Find(id, s))
			return s;
		if (!create)
			return null;
		s = new PsiZone_PlayerState();
		s.m_PhantomGeneration = m_NextPhantomGeneration++;
		s.m_NextPhantomAt = m_Now + m_Settings.PhantomIntervalMax * 0.5;
		m_States.Insert(id, s);
		return s;
	}

	float GetLevel(PlayerBase p)
	{
		PsiZone_PlayerState s = State(p, false);
		if (!s)
			return 0;
		return s.m_Level;
	}

	void SetLevel(PlayerBase p, float level)
	{
		if (!m_Running)
			return;
		PsiZone_PlayerState s = State(p);
		if (!s)
			return;
		s.m_Level = Math.Clamp(level, 0, 100);
		if (s.m_Level <= 0)
			ClearPhantoms(p, s);
		p.PsiZone_SetState(s.m_Level, p.PsiZone_GetField(), p.PsiZone_GetFlags());
	}

	void OnPlayerDisconnected(PlayerBase p, string uid)
	{
		if (!m_Running || uid == "")
			return;
		PsiZone_PlayerState s;
		if (!m_States.Find(uid, s))
			return;
		ClearPhantoms(p, s);
		if (!m_Settings.KeepLevelOnReconnect)
			m_States.Remove(uid);
	}

	// the client is ready (sent from its PlayerBase): config + zones
	void OnHello(PlayerBase p)
	{
		if (!m_Running || !p || !p.GetIdentity())
			return;
		SendConfig(p);
		SendZones(p);
		// a respawned character starts clean; a reconnected one keeps the level
		PsiZone_PlayerState s = State(p);
		if (s)
		{
			ClearPhantoms(p, s);
			p.PsiZone_SetState(s.m_Level, 0, 0);
		}
	}

	void OnPlayerDied(PlayerBase p)
	{
		if (!m_Running)
			return;
		PsiZone_PlayerState s = State(p, false);
		if (!s)
			return;
		s.m_Level = 0;
		s.m_ActivePhantoms = 0;
		s.m_KoPhaseEnd = 0;
		s.m_KoReleased = false;
		ClearPhantoms(p, s);
	}

	// ---------------------------------------------------------------- tick

	protected void Tick()
	{
		float dt = m_Settings.TickSeconds;
		m_Now += dt;

		// expired temporary zones
		bool changed = false;
		for (int i = m_Zones.Count() - 1; i >= 0; i--)
		{
			PsiZoneData z = m_Zones[i];
			if (z.m_ExpiresAt > 0 && m_Now >= z.m_ExpiresAt)
			{
				Log("zone expired: " + z.Describe(m_Now));
				bool persistent = !z.m_Temporary;
				m_Zones.Remove(i);
				if (persistent)
					SaveZones();
				changed = true;
			}
		}
		if (changed)
			BroadcastZones();

		array<Man> players = new array<Man>();
		GetGame().GetPlayers(players);
		foreach (Man man : players)
		{
			PlayerBase p = PlayerBase.Cast(man);
			if (!p || !p.GetIdentity() || !p.IsAlive())
				continue;
			TickPlayer(p, dt);
		}
	}

	protected void PlayerField(vector pos, out float field, out float strength, out bool phantomZone)
	{
		field = 0;
		strength = 0;
		phantomZone = false;
		foreach (PsiZoneData z : m_Zones)
		{
			float f = z.FieldAt(pos, m_Now, m_Settings.EdgeFade);
			if (f <= 0)
				continue;
			float st = f * z.Strength;
			if (st > strength)
			{
				strength = st;
				field = f;
			}
			if (z.Phantoms)
				phantomZone = true;
		}
	}

	protected void TickPlayer(PlayerBase p, float dt)
	{
		PsiZone_PlayerState s = State(p);
		if (!s)
			return;

		float field, strength;
		bool phantomZone;
		PlayerField(p.GetPosition(), field, strength, phantomZone);

		// protection
		int flags = 0;
		float protection = 0;
		bool tablets = p.PsiZone_HasTablets();
		if (tablets)
		{
			protection = 1;
			flags |= PsiZoneFlag.TABLETS;
		}
		float wear;
		EntityAI gear = ProtectionItem(p, wear);
		float gearProt = 0;
		if (gear)
		{
			gearProt = m_Settings.GetProtection(gear, wear);
			if (gearProt > 0)
				flags |= PsiZoneFlag.HELMET;
			if (gearProt > protection)
				protection = gearProt;
		}

		float effective = strength * (1 - protection);
		if (field > 0)
			flags |= PsiZoneFlag.IN_ZONE;

		// helmet wear while it actually protects inside a zone
		if (gear && gearProt > 0 && field > 0 && wear > 0 && !tablets)
		{
			s.m_HelmetWearAcc += wear * dt / 60.0;
			if (s.m_HelmetWearAcc >= 1)
			{
				int whole = Math.Floor(s.m_HelmetWearAcc);
				gear.AddHealth("", "", -whole);
				s.m_HelmetWearAcc -= whole;
			}
		}

		// level
		if (effective > 0)
		{
			s.m_Level += effective * m_Settings.GainPerSecond * dt;
			flags |= PsiZoneFlag.GAINING;
		}
		else
		{
			float decay = m_Settings.DecayPerSecond;
			if (tablets)
				decay *= m_Settings.TabletsDecayMultiplier;
			s.m_Level -= decay * dt;
		}
		s.m_Level = Math.Clamp(s.m_Level, 0, 100);

		// damage by the level
		if (s.m_Level > m_Settings.DamageStartLevel)
		{
			float k = (s.m_Level - m_Settings.DamageStartLevel) / (100 - m_Settings.DamageStartLevel);
			k = Math.Pow(Math.Clamp(k, 0, 1), m_Settings.DamageCurve);
			float dmg = Math.Lerp(m_Settings.DamageMinPerSecond, m_Settings.DamageMaxPerSecond, k) * dt;
			HurtHealth(p, dmg);
			flags |= PsiZoneFlag.DAMAGE;
		}

		ApplyShock(p, s, dt);
		ApplyStamina(p, s.m_Level);

		p.PsiZone_SetState(s.m_Level, field, flags);

		// phantoms: only while psi really acts on the player
		bool phantomsAct = m_Settings.PhantomsEnabled && phantomZone && effective > 0 && s.m_Level >= m_Settings.PhantomMinLevel;
		if (phantomsAct)
		{
			if (m_Now >= s.m_NextPhantomAt)
				SpawnWave(p, s);
		}
		else
		{
			// helmet, tablets, out of the zone, low level: the phantoms already running go away
			if (s.m_ActivePhantoms > 0)
				ClearPhantoms(p, s);
			// leaving and coming back does not bring a wave at once
			if (s.m_NextPhantomAt < m_Now + 5)
				s.m_NextPhantomAt = m_Now + 5;
		}
	}

	// Shock by the level: it is pressed down towards a target that sinks with the level (the natural
	// regeneration keeps pushing it back up, psi wins). At KnockoutLevel the player falls unconscious
	// (vanilla: shock <= 25) and stays so while the level holds; the damage then finishes him.
	protected void ApplyShock(PlayerBase p, PsiZone_PlayerState s, float dt)
	{
		float level = s.m_Level;
		if (level < m_Settings.KnockoutLevel)
		{
			s.m_KoPhaseEnd = 0;
			s.m_KoReleased = false;
		}
		if (level <= m_Settings.ShockStartLevel)
			return;
		float maxShock = p.GetMaxHealth("", "Shock");
		float target;
		float rate = m_Settings.ShockPerSecond;
		if (level >= m_Settings.KnockoutLevel)
		{
			// held unconscious, let go for a few seconds now and then
			if (s.m_KoPhaseEnd <= 0)
			{
				s.m_KoReleased = false;
				s.m_KoPhaseEnd = m_Now + Math.RandomFloatInclusive(m_Settings.KnockoutHoldMin, m_Settings.KnockoutHoldMax);
			}
			else if (m_Now >= s.m_KoPhaseEnd)
			{
				s.m_KoReleased = !s.m_KoReleased;
				if (s.m_KoReleased)
				{
					// awake: the shock jumps over the vanilla wake-up threshold (50)
					p.SetHealth("", "Shock", Math.Max(p.GetHealth("", "Shock"), maxShock * 0.6));
					s.m_KoPhaseEnd = m_Now + Math.RandomFloatInclusive(m_Settings.KnockoutReleaseMin, m_Settings.KnockoutReleaseMax);
				}
				else
				{
					s.m_KoPhaseEnd = m_Now + Math.RandomFloatInclusive(m_Settings.KnockoutHoldMin, m_Settings.KnockoutHoldMax);
				}
			}
			if (s.m_KoReleased)
				return;
			target = 0;
			rate = maxShock;
		}
		else
		{
			float k = (level - m_Settings.ShockStartLevel) / Math.Max(1, m_Settings.KnockoutLevel - m_Settings.ShockStartLevel);
			target = maxShock - m_Settings.ShockBeforeKnockout * Math.Clamp(k, 0, 1);
		}
		float cur = p.GetHealth("", "Shock");
		if (cur <= target)
			return;
		p.AddHealth("", "Shock", -Math.Min(cur - target, rate * dt));
	}

	// health damage by psi: stops at MinHealth unless PsiCanKill
	protected float HurtHealth(PlayerBase p, float dmg)
	{
		if (dmg <= 0)
			return 0;
		if (!m_Settings.PsiCanKill)
		{
			float room = p.GetHealth("", "Health") - m_Settings.MinHealth;
			if (room <= 0)
				return 0;
			dmg = Math.Min(dmg, room);
		}
		p.AddHealth("", "Health", -dmg);
		return dmg;
	}

	// the maximum of the stamina shrinks with the level
	protected void ApplyStamina(PlayerBase p, float level)
	{
		StaminaHandler sh = p.GetStaminaHandler();
		if (sh)
			sh.PsiZone_SetCapFactor(1 - m_Settings.StaminaLossAtMax * Math.Clamp(level / 100.0, 0, 1));
	}

	// the tablets: the shock goes to exactly TabletsShock (up or down)
	void OnTabletsTaken(PlayerBase p)
	{
		if (!m_Running || !p)
			return;
		float maxShock = p.GetMaxHealth("", "Shock");
		p.SetHealth("", "Shock", Math.Clamp(maxShock - m_Settings.TabletsShock, 0, maxShock));
	}

	// the item in the head or mask slot that protects best (settings: Protection)
	protected EntityAI ProtectionItem(PlayerBase p, out float wear)
	{
		wear = 0;
		EntityAI best;
		float bestProt = 0;
		array<string> slots = {"Headgear", "Mask"};
		foreach (string slot : slots)
		{
			EntityAI item = p.FindAttachmentBySlotName(slot);
			if (!item || item.IsRuined())
				continue;
			float w;
			float prot = m_Settings.GetProtection(item, w);
			// a helmet with an empty or missing battery is just a helmet
			if (prot > 0 && m_Settings.GearNeedsPower && item.GetCompEM() && !item.GetCompEM().IsWorking())
				continue;
			if (prot > bestProt)
			{
				bestProt = prot;
				best = item;
				wear = w;
			}
		}
		return best;
	}

	// ---------------------------------------------------------------- phantoms

	protected float LevelFactor(float level, float from)
	{
		if (from >= 100)
			return 1;
		return Math.Clamp((level - from) / (100 - from), 0, 1);
	}

	protected void SpawnWave(PlayerBase p, PsiZone_PlayerState s)
	{
		float k = LevelFactor(s.m_Level, m_Settings.PhantomMinLevel);
		float interval = Math.Lerp(m_Settings.PhantomIntervalMax, m_Settings.PhantomIntervalMin, k);
		s.m_NextPhantomAt = m_Now + interval * Math.RandomFloatInclusive(0.7, 1.3);

		int count = 1 + Math.Round(k * (m_Settings.PhantomWaveMax - 1) * Math.RandomFloatInclusive(0.5, 1.0));
		int models = 1;
		if (m_Settings.PhantomModels && m_Settings.PhantomModels.Count() > 0)
			models = m_Settings.PhantomModels.Count();

		for (int i = 0; i < count; i++)
		{
			if (s.m_ActivePhantoms >= m_Settings.PhantomMaxActive)
				break;
			float dist = Math.RandomFloatInclusive(m_Settings.PhantomDistanceMin, m_Settings.PhantomDistanceMax);
			float angle = Math.RandomFloatInclusive(0, Math.PI2);
			float speed = m_Settings.PhantomSpeed * Math.RandomFloatInclusive(0.85, 1.15);
			float travel = dist / speed;
			// a wave does not arrive all at once
			float delay = i * Math.RandomFloatInclusive(0.4, 1.5);
			if (m_Settings.PhantomMode == 1)
			{
				GetGame().GetCallQueue(CALL_CATEGORY_GAMEPLAY).CallLater(SpawnZombie, delay * 1000, false, p, s.m_PhantomGeneration, angle, dist);
				s.m_ActivePhantoms++;
				continue;
			}

			int model = Math.RandomInt(0, models);
			int id = m_NextPhantomId++;

			s.m_ActivePhantoms++;
			GetGame().GetCallQueue(CALL_CATEGORY_GAMEPLAY).CallLater(SendPhantom, delay * 1000, false, p, s.m_PhantomGeneration, id, model, angle, dist, travel);
			GetGame().GetCallQueue(CALL_CATEGORY_GAMEPLAY).CallLater(PhantomArrived, (delay + travel) * 1000, false, p, s.m_PhantomGeneration, id);
		}
	}

	protected PsiZone_PlayerState PendingPhantom(PlayerBase p, int generation)
	{
		if (!p || !p.IsAlive() || !p.GetIdentity())
			return null;
		PsiZone_PlayerState s = State(p, false);
		if (!s || s.m_PhantomGeneration != generation)
			return null;

		float field, strength, wear;
		bool phantomZone;
		PlayerField(p.GetPosition(), field, strength, phantomZone);
		EntityAI gear = ProtectionItem(p, wear);
		bool fullyProtected = gear && m_Settings.GetProtection(gear, wear) >= 1;
		if (m_Settings.PhantomsEnabled && phantomZone && strength > 0 && s.m_Level >= m_Settings.PhantomMinLevel && !p.PsiZone_HasTablets() && !fullyProtected)
			return s;

		ClearPhantoms(p, s);
		return null;
	}

	protected void SendPhantom(PlayerBase p, int generation, int id, int model, float angle, float dist, float travel)
	{
		if (!PendingPhantom(p, generation))
			return;
		ScriptRPC rpc = PsiZoneUtil.Begin(PsiZoneMsg.PHANTOM);
		rpc.Write(id);
		rpc.Write(model);
		rpc.Write(angle);
		rpc.Write(dist);
		rpc.Write(travel);
		rpc.Send(p, PSIZONE_RPC, true, p.GetIdentity());
	}

	// the server decides the hit: the client only draws the phantom so that it arrives at the same moment
	protected void PhantomArrived(PlayerBase p, int generation, int id)
	{
		PsiZone_PlayerState s = PendingPhantom(p, generation);
		if (!s)
			return;
		if (s.m_ActivePhantoms > 0)
			s.m_ActivePhantoms--;
		if (!p.IsAlive() || s.m_Level <= 0)
			return;
		SendHit(p, id, ApplyPhantomHit(p, s));
	}

	// psi damage of one phantom hit, returns the health taken (0 = it only scared)
	protected float ApplyPhantomHit(PlayerBase p, PsiZone_PlayerState s)
	{
		// a phantom does not hurt somebody who got protected meanwhile
		if ((p.PsiZone_GetFlags() & PsiZoneFlag.GAINING) == 0)
			return 0;
		float k = LevelFactor(s.m_Level, m_Settings.PhantomMinLevel);
		float dmg = HurtHealth(p, Math.Lerp(m_Settings.PhantomDamageMin, m_Settings.PhantomDamageMax, k));
		if (m_Settings.PhantomShock > 0)
			p.AddHealth("", "Shock", -m_Settings.PhantomShock);
		s.m_Level = Math.Clamp(s.m_Level + m_Settings.PhantomLevelPerHit, 0, 100);
		return dmg;
	}

	protected void SendHit(PlayerBase p, int id, float dmg)
	{
		ScriptRPC rpc = PsiZoneUtil.Begin(PsiZoneMsg.PHANTOM_HIT);
		rpc.Write(id);
		rpc.Write(dmg);
		rpc.Send(p, PSIZONE_RPC, true, p.GetIdentity());
	}

	// ---------------------------------------------------------------- phantom zombies (PhantomMode 1)

	protected void SpawnZombie(PlayerBase p, int generation, float angle, float dist)
	{
		PsiZone_PlayerState s = PendingPhantom(p, generation);
		if (!s)
			return;

		string cls = "PsiPhantom_Mummy";
		if (m_Settings.PhantomZombies && m_Settings.PhantomZombies.Count() > 0)
			cls = m_Settings.PhantomZombies.GetRandomElement();
		// only the phantom mummy: any other class (an ordinary infected) is replaced
		if (!GetGame().IsKindOf(cls, "PsiPhantom_Mummy"))
			cls = "PsiPhantom_Mummy";

		// a dry spot around the player
		vector pp = p.GetPosition();
		vector pos;
		bool found = false;
		for (int i = 0; i < 8; i++)
		{
			float a = angle + i * 0.8;
			pos = Vector(pp[0] + Math.Cos(a) * dist, 0, pp[2] + Math.Sin(a) * dist);
			if (GetGame().SurfaceIsSea(pos[0], pos[2]) || GetGame().SurfaceIsPond(pos[0], pos[2]))
				continue;
			found = true;
			break;
		}
		if (!found)
		{
			if (s.m_ActivePhantoms > 0)
				s.m_ActivePhantoms--;
			return;
		}
		pos[1] = GetGame().SurfaceY(pos[0], pos[2]);

		PsiPhantom_Zombie z = PsiPhantom_Zombie.Cast(GetGame().CreateObjectEx(cls, pos, ECE_PLACE_ON_SURFACE | ECE_INITAI | ECE_NOLIFETIME));
		if (!z)
		{
			Print("[PsiZone] !!! phantom class " + cls + " is not a PsiPhantom_Zombie (settings PhantomZombies)");
			if (s.m_ActivePhantoms > 0)
				s.m_ActivePhantoms--;
			return;
		}
		vector look = pp - pos;
		look[1] = 0;
		if (look.Length() > 0.01)
			z.SetDirection(look.Normalized());
		z.PsiSetup(p, m_Settings.PhantomMaxLife, m_Settings.PhantomRunSpeed);
		m_Zombies.Insert(z);
	}

	// the lunge of a phantom zombie reached its victim
	void OnZombieHit(PlayerBase p, vector from)
	{
		if (!m_Running || !p || !p.GetIdentity() || !p.IsAlive())
			return;
		PsiZone_PlayerState s = State(p, false);
		if (!s)
			return;
		SendHit(p, 0, ApplyPhantomHit(p, s));
	}

	void OnZombieGone(PsiPhantom_Zombie z, PlayerBase p, bool afterHit)
	{
		int i = m_Zombies.Find(z);
		if (i >= 0)
			m_Zombies.Remove(i);
		PsiZone_PlayerState s = State(p, false);
		if (s && s.m_ActivePhantoms > 0)
			s.m_ActivePhantoms--;
	}

	protected void ClearPhantoms(PlayerBase p, PsiZone_PlayerState s)
	{
		for (int i = m_Zombies.Count() - 1; i >= 0; i--)
		{
			PsiPhantom_Zombie z = m_Zombies[i];
			if (!z)
			{
				m_Zombies.Remove(i);
				continue;
			}
			if (z.PsiGetTarget() == p || !z.PsiGetTarget())
				z.PsiVanish(false);
		}
		if (s)
		{
			s.m_ActivePhantoms = 0;
			s.m_PhantomGeneration = m_NextPhantomGeneration++;
		}
		if (!p || !p.GetIdentity())
			return;
		ScriptRPC rpc = PsiZoneUtil.Begin(PsiZoneMsg.PHANTOMS_CLEAR);
		rpc.Send(p, PSIZONE_RPC, true, p.GetIdentity());
	}

	// ---------------------------------------------------------------- network

	protected void SendConfig(PlayerBase p)
	{
		PsiZoneSettings st = m_Settings;
		ScriptRPC rpc = PsiZoneUtil.Begin(PsiZoneMsg.CONFIG);
		rpc.Write(st.EffectsStrength);
		rpc.Write(st.ZoneTint);
		rpc.Write(st.HudAlwaysVisible);
		rpc.Write(st.HudX);
		rpc.Write(st.HudY);
		rpc.Write(st.HudSize);
		rpc.Write(st.DamageStartLevel);
		rpc.Write(st.PhantomMinLevel);
		rpc.Write(st.FogParticle);
		rpc.Write(st.PhantomParticle);
		rpc.Write(st.PhantomMode);
		rpc.Write(st.PhantomTranslucent);
		rpc.Write(st.PhantomGhostTexture);
		int n = 0;
		if (st.PhantomModels)
			n = st.PhantomModels.Count();
		rpc.Write(n);
		for (int i = 0; i < n; i++)
			rpc.Write(st.PhantomModels[i]);
		rpc.Send(p, PSIZONE_RPC, true, p.GetIdentity());
	}

	protected void SendZones(PlayerBase p)
	{
		ScriptRPC rpc = PsiZoneUtil.Begin(PsiZoneMsg.ZONES);
		int n = 0;
		foreach (PsiZoneData c : m_Zones)
		{
			if (c.Enabled)
				n++;
		}
		rpc.Write(n);
		foreach (PsiZoneData z : m_Zones)
		{
			if (!z.Enabled)
				continue;
			rpc.Write(z.m_Id);
			rpc.Write(z.Position);
			rpc.Write(z.Radius);
			rpc.Write(z.Strength);
			rpc.Write(z.ZoneShape);
			rpc.Write(z.Width);
			rpc.Write(z.Length);
			rpc.Write(z.Angle);
			// growth: how many seconds are left and the full time
			float left = 0;
			if (z.m_GrowSeconds > 0)
				left = Math.Max(0, z.m_BornAt + z.m_GrowSeconds - m_Now);
			rpc.Write(left);
			rpc.Write(z.m_GrowSeconds);
		}
		rpc.Send(p, PSIZONE_RPC, true, p.GetIdentity());
	}

	void BroadcastZones()
	{
		array<Man> players = new array<Man>();
		GetGame().GetPlayers(players);
		foreach (Man man : players)
		{
			PlayerBase p = PlayerBase.Cast(man);
			if (p && p.GetIdentity())
				SendZones(p);
		}
	}

	void BroadcastConfig()
	{
		array<Man> players = new array<Man>();
		GetGame().GetPlayers(players);
		foreach (Man man : players)
		{
			PlayerBase p = PlayerBase.Cast(man);
			if (p && p.GetIdentity())
				SendConfig(p);
		}
	}

	void Log(string text)
	{
		if (m_Settings && m_Settings.LogToConsole)
			Print("[PsiZone] " + text);
	}
};
