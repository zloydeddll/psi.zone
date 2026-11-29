// An item that protects from psi: worn in the head or mask slot (child classes count too).
class PsiZoneProtection
{
	string ClassName;
	float Protection;      // 1 = full, 0.5 = the level grows twice slower
	float WearPerMinute;   // item damage (in hit points) per minute of protecting inside a zone, 0 = none

	void PsiZoneProtection(string cls = "", float prot = 1.0, float wear = 0.0)
	{
		ClassName = cls;
		Protection = prot;
		WearPerMinute = wear;
	}
};

// $profile:PsiZone/settings.json — created with these defaults on the first start.
// Missing fields keep their defaults, so the file can be shortened by hand.
class PsiZoneSettings
{
	int Version = 1;

	// ---- psi level (0..100) ----
	float TickSeconds = 1.0;            // how often the server checks players
	float GainPerSecond = 2.5;          // growth at the centre of a zone with Strength 1 and no protection
	float DecayPerSecond = 0.6;         // outside a zone / fully protected
	float TabletsDecayMultiplier = 3.0; // the tablets speed up the decay
	float EdgeFade = 0.25;              // share of the radius where the field fades in from the edge (0 = sharp edge)
	bool KeepLevelOnReconnect = true;   // a relog does not reset the level (until the server restarts)

	// ---- damage by the accumulated level ----
	float DamageStartLevel = 30;        // below this level psi does not hurt
	float DamageMinPerSecond = 0.15;    // health per second right above DamageStartLevel
	float DamageMaxPerSecond = 3.0;     // health per second at level 100 (100 hp = about half a minute)
	float DamageCurve = 2.0;            // 1 = linear, 2 = slow at first, fast near 100
	float ShockPerSecondAtMax = 4.0;    // shock (unconsciousness) per second at level 100, 0 = none

	// ---- protection ----
	ref array<ref PsiZoneProtection> Protection;
	float TabletsDuration = 60;         // seconds; full protection while active

	// ---- phantoms: visible only to the player under psi ----
	bool PhantomsEnabled = true;
	float PhantomMinLevel = 20;         // they come only above this level
	float PhantomIntervalMax = 40;      // seconds between waves at PhantomMinLevel
	float PhantomIntervalMin = 8;       // ... and at level 100
	int PhantomWaveMax = 3;             // phantoms per wave at level 100 (1 at PhantomMinLevel)
	int PhantomMaxActive = 5;           // at most so many at once per player
	float PhantomDistanceMin = 18;      // where they appear, metres from the player
	float PhantomDistanceMax = 35;
	float PhantomSpeed = 9;             // metres per second (a sprinting player is ~7)
	float PhantomDamageMin = 4;         // health per hit at PhantomMinLevel
	float PhantomDamageMax = 15;        // ... and at level 100
	float PhantomShock = 10;            // shock per hit
	float PhantomLevelPerHit = 2;       // every hit adds to the psi level

	// client look of the phantoms: local models moved by the script (nobody else sees them)
	ref array<string> PhantomModels;
	string PhantomParticle = "";        // particle name on the phantom ("" = none), e.g. contaminated_area_gas_around_tiny

	// ---- client look ----
	string FogParticle = "DFRP_FOG_50M_A8_SLOW"; // fog around the player in a zone; needs DFRP_Tuman.pbo, else ignored
	float EffectsStrength = 1.0;        // post effects multiplier, 0 = off
	bool HudAlwaysVisible = false;      // false: the brain is shown only with a level above 0 or inside a zone
	float HudX = 0.935;                 // brain icon position, share of the screen (top left corner)
	float HudY = 0.80;
	float HudSize = 0.045;              // icon height, share of the screen height

	// ---- zones created by chat commands ----
	float CommandGrowSeconds = 15;      // a new zone grows from nothing to its radius
	bool LogToConsole = true;

	void Defaults()
	{
		if (!Protection)
		{
			Protection = new array<ref PsiZoneProtection>();
			Protection.Insert(new PsiZoneProtection("psi_helmet", 1.0, 0.0));
		}
		if (!PhantomModels)
		{
			PhantomModels = new array<string>();
			PhantomModels.Insert("ZmbM_HermitSkinny_Beige");
			PhantomModels.Insert("ZmbM_HermitSkinny_Black");
			PhantomModels.Insert("ZmbF_SurvivorNormal_Blue");
			PhantomModels.Insert("ZmbM_CommercialPilotOld_Olive");
			PhantomModels.Insert("Animal_CanisLupus_Grey");
		}
	}

	void Clamp()
	{
		TickSeconds = Math.Clamp(TickSeconds, 0.25, 10);
		EdgeFade = Math.Clamp(EdgeFade, 0, 1);
		DamageStartLevel = Math.Clamp(DamageStartLevel, 0, 99);
		if (DamageCurve <= 0)
			DamageCurve = 1;
		PhantomMinLevel = Math.Clamp(PhantomMinLevel, 0, 99);
		if (PhantomWaveMax < 1)
			PhantomWaveMax = 1;
		if (PhantomMaxActive < 1)
			PhantomMaxActive = 1;
		if (PhantomIntervalMin < 1)
			PhantomIntervalMin = 1;
		if (PhantomIntervalMax < PhantomIntervalMin)
			PhantomIntervalMax = PhantomIntervalMin;
		if (PhantomDistanceMin < 3)
			PhantomDistanceMin = 3;
		if (PhantomDistanceMax < PhantomDistanceMin)
			PhantomDistanceMax = PhantomDistanceMin;
		if (PhantomSpeed < 1)
			PhantomSpeed = 1;
		if (TabletsDuration < 1)
			TabletsDuration = 1;
	}

	// ---------------------------------------------------------------- file
	static const string DIR = "$profile:PsiZone";
	static const string FILE = "$profile:PsiZone/settings.json";

	static ref PsiZoneSettings s_Instance;

	// On the server: the file. On a client: the copy received from the server (PsiZoneMsg.CONFIG).
	static PsiZoneSettings Get()
	{
		if (!s_Instance)
		{
			s_Instance = new PsiZoneSettings();
			s_Instance.Defaults();
		}
		return s_Instance;
	}

	static PsiZoneSettings Load()
	{
		if (!FileExist(DIR))
			MakeDirectory(DIR);

		PsiZoneSettings s = new PsiZoneSettings();
		string err;
		if (FileExist(FILE))
		{
			if (!JsonFileLoader<PsiZoneSettings>.LoadFile(FILE, s, err))
			{
				Print("[PsiZone] !!! settings.json is broken, defaults are used: " + err);
				s = new PsiZoneSettings();
			}
			s.Defaults();
			s.Clamp();
			// rewrite: new fields of an update appear in the file
			JsonFileLoader<PsiZoneSettings>.SaveFile(FILE, s, err);
		}
		else
		{
			s.Defaults();
			JsonFileLoader<PsiZoneSettings>.SaveFile(FILE, s, err);
			Print("[PsiZone] settings.json created");
		}
		s_Instance = s;
		return s;
	}

	// the protection of one item class, -1 = not a protection
	float GetProtection(EntityAI item, out float wear)
	{
		wear = 0;
		if (!item || !Protection)
			return -1;
		foreach (PsiZoneProtection p : Protection)
		{
			if (p && p.ClassName != "" && item.IsKindOf(p.ClassName))
			{
				wear = p.WearPerMinute;
				return Math.Clamp(p.Protection, 0, 1);
			}
		}
		return -1;
	}
};
