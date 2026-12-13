// Zone shapes. Width / Length are full sizes in metres; Angle turns the length axis like a compass
// heading (0 = length points north, 90 = east). A circle uses only the radius.
class PsiZoneShape
{
	static const int CIRCLE = 0;
	static const int RECT = 1;
	static const int OVAL = 2;

	static string Name(int shape)
	{
		if (shape == RECT)
			return "прямоугольник";
		if (shape == OVAL)
			return "овал";
		return "круг";
	}

	// "rect", "прямоугольник", "oval"... -> shape, -1 = unknown
	static int Parse(string text)
	{
		string t = text;
		t.ToLower();
		if (t == "circle" || t == "круг" || t == "c")
			return CIRCLE;
		if (t == "rect" || t == "rectangle" || t == "square" || t == "прямоугольник" || t == "квадрат" || t == "прям")
			return RECT;
		if (t == "oval" || t == "ellipse" || t == "овал" || t == "эллипс")
			return OVAL;
		return -1;
	}

	// 0..1 at a point (height ignored); scale shrinks the shape while a zone grows
	static float Field(int shape, vector center, float radius, float width, float length, float angle, float scale, vector pos, float edgeFade)
	{
		if (scale <= 0)
			return 0;
		float dx = pos[0] - center[0];
		float dz = pos[2] - center[2];
		float f;
		if (shape == RECT || shape == OVAL)
		{
			float hw = width * 0.5 * scale;
			float hl = length * 0.5 * scale;
			if (hw <= 0 || hl <= 0)
				return 0;
			float a = angle * Math.DEG2RAD;
			float ca = Math.Cos(a);
			float sa = Math.Sin(a);
			// local axes: x across (width), z along (length)
			float lx = dx * ca - dz * sa;
			float lz = dx * sa + dz * ca;
			if (shape == RECT)
			{
				float ax = Math.AbsFloat(lx);
				float az = Math.AbsFloat(lz);
				if (ax > hw || az > hl)
					return 0;
				if (edgeFade <= 0)
					return 1;
				float e = Math.Min(hw - ax, hl - az);
				f = e / (Math.Min(hw, hl) * edgeFade);
			}
			else
			{
				float q = Math.Sqrt((lx / hw) * (lx / hw) + (lz / hl) * (lz / hl));
				if (q > 1)
					return 0;
				if (edgeFade <= 0)
					return 1;
				f = (1 - q) / edgeFade;
			}
			return Math.Clamp(f, 0, 1);
		}

		float r = radius * scale;
		if (r <= 0)
			return 0;
		float d2 = dx * dx + dz * dz;
		if (d2 > r * r)
			return 0;
		if (edgeFade <= 0)
			return 1;
		f = (r - Math.Sqrt(d2)) / (r * edgeFade);
		return Math.Clamp(f, 0, 1);
	}

	// the radius of a circle around the shape (for "nearest", map fitting)
	static float Bound(int shape, float radius, float width, float length)
	{
		if (shape == RECT)
			return 0.5 * Math.Sqrt(width * width + length * length);
		if (shape == OVAL)
			return 0.5 * Math.Max(width, length);
		return radius;
	}
};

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
	int ZoneShape;                // PsiZoneShape: 0 circle (Radius), 1 rectangle, 2 oval (Width x Length, Angle)
	float Width;
	float Length;
	float Angle;
	int ExpiresOnUtcDay;
	int ExpiresAtUtcSecond;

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

	// Store UTC day and second separately to avoid float precision loss on absolute timestamps.
	static void UtcTime(out int utcDay, out int utcSecond)
	{
		int year, month, day, hour, minute, second;
		GetYearMonthDayUTC(year, month, day);
		GetHourMinuteSecondUTC(hour, minute, second);
		int afterYear, afterMonth, afterDay;
		GetYearMonthDayUTC(afterYear, afterMonth, afterDay);
		if (afterDay != day)
		{
			year = afterYear;
			month = afterMonth;
			day = afterDay;
			GetHourMinuteSecondUTC(hour, minute, second);
		}
		// Gregorian day number, with the leap day handled at the end of the year.
		if (month <= 2)
		{
			year--;
			month += 12;
		}
		utcDay = 365 * year + year / 4 - year / 100 + year / 400 + (153 * (month - 3) + 2) / 5 + day;
		utcSecond = hour * 3600 + minute * 60 + second;
	}

	void SetExpiry(float minutes, float now)
	{
		ExpiresOnUtcDay = 0;
		ExpiresAtUtcSecond = 0;
		m_ExpiresAt = 0;
		if (minutes <= 0)
			return;
		int utcDay, utcSecond;
		UtcTime(utcDay, utcSecond);
		float duration = minutes * 60;
		int days = Math.Floor(duration / 86400);
		int seconds = utcSecond + Math.Ceil(duration - days * 86400.0);
		ExpiresOnUtcDay = utcDay + days + seconds / 86400;
		ExpiresAtUtcSecond = seconds % 86400;
		m_ExpiresAt = now + duration;
	}

	bool RestoreExpiry(float now, int utcDay, int utcSecond)
	{
		if (ExpiresOnUtcDay == 0)
			return true;
		float left = (ExpiresOnUtcDay - utcDay) * 86400.0 + ExpiresAtUtcSecond - utcSecond;
		if (left <= 0)
			return false;
		m_ExpiresAt = now + left;
		return true;
	}

	// 0..1: how far a fresh zone has grown
	float GrowScale(float now)
	{
		if (m_GrowSeconds <= 0)
			return 1;
		return Math.Clamp((now - m_BornAt) / m_GrowSeconds, 0, 1);
	}

	// the size right now: radius of a circle, the bounding radius of a rectangle / oval
	float CurrentRadius(float now)
	{
		return BoundRadius() * GrowScale(now);
	}

	float BoundRadius()
	{
		return PsiZoneShape.Bound(ZoneShape, Radius, Width, Length);
	}

	// 0..1: how strong the field is at a point (flat, height is ignored)
	float FieldAt(vector pos, float now, float edgeFade)
	{
		if (!Enabled)
			return 0;
		return PsiZoneShape.Field(ZoneShape, Position, Radius, Width, Length, Angle, GrowScale(now), pos, edgeFade);
	}

	// a rectangle / oval with sizes; anything else is a circle
	void SetShape(int shape, float width, float length, float angle)
	{
		if ((shape == PsiZoneShape.RECT || shape == PsiZoneShape.OVAL) && width > 0 && length > 0)
		{
			ZoneShape = shape;
			Width = Math.Clamp(width, 2, 40000);
			Length = Math.Clamp(length, 2, 40000);
			Angle = angle;
			Radius = BoundRadius();
		}
		else
		{
			ZoneShape = PsiZoneShape.CIRCLE;
		}
	}

	// the size as text: "R=150" or "прямоугольник 300x100, 45°"
	string SizeText()
	{
		if (ZoneShape == PsiZoneShape.RECT || ZoneShape == PsiZoneShape.OVAL)
			return PsiZoneShape.Name(ZoneShape) + " " + Math.Round(Width) + "x" + Math.Round(Length) + " м, " + Math.Round(Angle) + "°";
		return "R=" + Math.Round(Radius);
	}

	string Describe(float now)
	{
		string s = "#" + m_Id + " «" + Name + "» " + SizeText() + " сила=" + Strength;
		s += " (" + Math.Round(Position[0]) + ", " + Math.Round(Position[2]) + ")";
		if (!Enabled)
			s += " [выкл]";
		if (!Phantoms)
			s += " [без фантомов]";
		if (m_Temporary)
			s += " [временная]";
		if (m_ExpiresAt > 0)
			s += " [ещё " + Math.Ceil((m_ExpiresAt - now) / 60.0) + " мин]";
		float g = GrowScale(now);
		if (g < 1)
			s += " [растёт: " + Math.Round(g * 100) + "%]";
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
			if (!JsonFileLoader<PsiZoneFile>.LoadFile(FILE, f, err) || !f || !f.Zones)
			{
				Print("[PsiZone] !!! zones.json could not be loaded; writes are blocked until a successful reload: " + err);
				return null;
			}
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

	bool Save()
	{
		string err;
		if (JsonFileLoader<PsiZoneFile>.SaveFile(FILE, this, err))
			return true;
		Print("[PsiZone] !!! zones.json not saved: " + err);
		return false;
	}
};

// the format of PSY_Emission (psiemissionzones.json)
class PsiZoneOldZone
{
	string name;
	vector position;
	float radius;
};
