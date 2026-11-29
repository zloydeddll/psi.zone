// One psi zone. The fields with capital letters are stored in $profile:PsiZone/zones.json;
// the rest lives only while the server runs.
class PsiZoneData
{
	string Name;
	vector Position;
	float Radius = 100;
	float Strength = 1.0;     // multiplier of GainPerSecond at the centre
	bool Phantoms = true;     // phantoms may come to players inside
	bool Enabled = true;

	[NonSerialized()]
	int m_Id;
	[NonSerialized()]
	bool m_Temporary;         // created by a chat command and not saved: gone after a restart
	[NonSerialized()]
	float m_BornAt;           // server time (seconds) when it appeared, for the growth
	[NonSerialized()]
	float m_GrowSeconds;
	[NonSerialized()]
	float m_ExpiresAt;        // 0 = never

	// the radius right now (a fresh zone grows)
	float CurrentRadius(float now)
	{
		if (m_GrowSeconds <= 0)
			return Radius;
		float k = (now - m_BornAt) / m_GrowSeconds;
		if (k >= 1)
			return Radius;
		if (k < 0)
			k = 0;
		return Radius * k;
	}

	// 0..1: how strong the field is at a point (flat, height is ignored)
	float FieldAt(vector pos, float now, float edgeFade)
	{
		if (!Enabled)
			return 0;
		float r = CurrentRadius(now);
		if (r <= 0)
			return 0;
		float dx = pos[0] - Position[0];
		float dz = pos[2] - Position[2];
		float d2 = dx * dx + dz * dz;
		if (d2 > r * r)
			return 0;
		if (edgeFade <= 0)
			return 1;
		float d = Math.Sqrt(d2);
		float edge = r * edgeFade;
		float f = (r - d) / edge;
		if (f > 1)
			f = 1;
		return f;
	}

	string Describe(float now)
	{
		string s = "#" + m_Id + " «" + Name + "» R=" + Math.Round(Radius) + " сила=" + Strength;
		s += " (" + Math.Round(Position[0]) + ", " + Math.Round(Position[2]) + ")";
		if (!Enabled)
			s += " [выкл]";
		if (!Phantoms)
			s += " [без фантомов]";
		if (m_Temporary)
			s += " [временная]";
		if (m_ExpiresAt > 0)
			s += " [ещё " + Math.Ceil((m_ExpiresAt - now) / 60.0) + " мин]";
		float cr = CurrentRadius(now);
		if (cr < Radius)
			s += " [растёт: " + Math.Round(cr) + " м]";
		return s;
	}
};

class PsiZoneFile
{
	int Version = 1;
	ref array<ref PsiZoneData> Zones = new array<ref PsiZoneData>();

	static const string FILE = "$profile:PsiZone/zones.json";
	// PSY_Emission kept its zones here: imported once if zones.json does not exist yet
	static const string OLD_FILE = "$profile:psiemissionzones.json";

	static PsiZoneFile Load()
	{
		if (!FileExist(PsiZoneSettings.DIR))
			MakeDirectory(PsiZoneSettings.DIR);

		PsiZoneFile f = new PsiZoneFile();
		string err;
		if (FileExist(FILE))
		{
			if (!JsonFileLoader<PsiZoneFile>.LoadFile(FILE, f, err))
			{
				Print("[PsiZone] !!! zones.json is broken, no zones loaded: " + err);
				f = new PsiZoneFile();
			}
			if (!f.Zones)
				f.Zones = new array<ref PsiZoneData>();
			return f;
		}

		if (ImportOld(f))
		{
			Print("[PsiZone] imported " + f.Zones.Count() + " zones from psiemissionzones.json");
		}
		else
		{
			// an example far from the usual spawns, switched off
			PsiZoneData z = new PsiZoneData();
			z.Name = "Пример (выключена)";
			z.Position = "4500 0 4500";
			z.Radius = 150;
			z.Enabled = false;
			f.Zones.Insert(z);
		}
		f.Save();
		return f;
	}

	protected static bool ImportOld(PsiZoneFile f)
	{
		if (!FileExist(OLD_FILE))
			return false;
		array<ref PsiZoneOldZone> old = new array<ref PsiZoneOldZone>();
		string err;
		if (!JsonFileLoader<array<ref PsiZoneOldZone>>.LoadFile(OLD_FILE, old, err))
			return false;
		foreach (PsiZoneOldZone o : old)
		{
			if (!o)
				continue;
			PsiZoneData z = new PsiZoneData();
			z.Name = o.name;
			z.Position = o.position;
			z.Radius = o.radius;
			f.Zones.Insert(z);
		}
		return f.Zones.Count() > 0;
	}

	void Save()
	{
		string err;
		if (!JsonFileLoader<PsiZoneFile>.SaveFile(FILE, this, err))
			Print("[PsiZone] !!! zones.json not saved: " + err);
	}
};

// the format of PSY_Emission (psiemissionzones.json)
class PsiZoneOldZone
{
	string name;
	vector position;
	float radius;
};
