// The zones for other mods (server side). Check #ifdef PSIZONE before using it:
//   array<ref PsiZoneApiZone> zones = new array<ref PsiZoneApiZone>();
//   PsiZoneApi.GetZones(zones);
//   PsiZoneApi.SetZone(id, radius, strength, "admin name");   PsiZoneApi.RemoveZone(id, "admin name");
// Changes act at once for everybody and persistent zones are written to zones.json.
class PsiZoneApiZone
{
	int Id;
	string Name;
	vector Position;
	float Radius;
	float CurrentRadius;     // smaller while a new zone grows
	float Strength;
	int ZoneShape;               // PsiZoneShape: 0 circle, 1 rectangle, 2 oval
	float Width;             // rectangle / oval: full sizes in metres and the compass heading of the length
	float Length;
	float Angle;
	bool Enabled;
	bool Phantoms;
	bool Temporary;          // created by a command, gone after a restart
	int SecondsLeft = -1;    // a zone with a timer: seconds until it disappears, -1 = no timer
	ref array<string> PlayerNames = new array<string>();   // players inside right now
	ref array<float> PlayerLevels = new array<float>();    // their psi level 0..100
};

class PsiZoneApi
{
	static bool IsRunning()
	{
		return GetGame().IsServer() && PsiZone_Server.Get().GetSettings() != null;
	}

	static void GetZones(array<ref PsiZoneApiZone> result)
	{
		if (!result || !IsRunning())
			return;
		PsiZone_Server srv = PsiZone_Server.Get();
		float now = srv.Now();
		float edge = srv.GetSettings().EdgeFade;

		array<Man> players = new array<Man>();
		GetGame().GetPlayers(players);

		foreach (PsiZoneData z : srv.GetZones())
		{
			PsiZoneApiZone a = new PsiZoneApiZone();
			a.Id = z.m_Id;
			a.Name = z.Name;
			a.Position = z.Position;
			a.Radius = z.Radius;
			a.CurrentRadius = z.CurrentRadius(now);
			a.Strength = z.Strength;
			a.ZoneShape = z.ZoneShape;
			a.Width = z.Width;
			a.Length = z.Length;
			a.Angle = z.Angle;
			a.Enabled = z.Enabled;
			a.Phantoms = z.Phantoms;
			a.Temporary = z.m_Temporary;
			if (z.m_ExpiresAt > 0)
				a.SecondsLeft = Math.Max(0, Math.Ceil(z.m_ExpiresAt - now));
			foreach (Man m : players)
			{
				PlayerBase p = PlayerBase.Cast(m);
				if (!p || !p.GetIdentity() || !p.IsAlive())
					continue;
				if (z.FieldAt(p.GetPosition(), now, edge) <= 0)
					continue;
				a.PlayerNames.Insert(p.GetIdentity().GetName());
				a.PlayerLevels.Insert(srv.GetLevel(p));
			}
			result.Insert(a);
		}
	}

	// the psi strength at a point (the strongest zone there, field x zone strength; 0 = outside every zone).
	// For other mods, e.g. bots that suffer in the field
	static float StrengthAt(vector pos)
	{
		if (!IsRunning())
			return 0;
		PsiZone_Server srv = PsiZone_Server.Get();
		float now = srv.Now();
		float edge = srv.GetSettings().EdgeFade;
		float best = 0;
		foreach (PsiZoneData z : srv.GetZones())
		{
			float f = z.FieldAt(pos, now, edge);
			if (f <= 0)
				continue;
			float st = f * z.Strength;
			if (st > best)
				best = st;
		}
		return best;
	}

	// radius / strength of a zone; a value <= 0 keeps the old one. "" = ok, else the reason in Russian
	static string SetZone(int id, float radius, float strength, string who)
	{
		if (!IsRunning())
			return "мод PsiZone не запущен";
		PsiZone_Server srv = PsiZone_Server.Get();
		PsiZoneData z = srv.ById(id);
		if (!z)
			return "зона #" + id + " не найдена";
		if (radius > 0)
			PsiZoneApi.Resize(z, radius);
		if (strength > 0)
			z.Strength = Math.Clamp(strength, 0.01, 100);
		srv.ZoneChanged(z);
		srv.Log(who + " changed zone: " + z.Describe(srv.Now()));
		return "";
	}

	// a circle takes the radius; a rectangle / oval is scaled so that its longer half-size equals it
	static void Resize(PsiZoneData z, float radius)
	{
		radius = Math.Clamp(radius, 1, 20000);
		if (z.ZoneShape == PsiZoneShape.RECT || z.ZoneShape == PsiZoneShape.OVAL)
		{
			float half = Math.Max(z.Width, z.Length) * 0.5;
			if (half > 0)
			{
				float k = radius / half;
				z.SetShape(z.ZoneShape, z.Width * k, z.Length * k, z.Angle);
			}
		}
		else
		{
			z.Radius = radius;
		}
		// no new growth: the zone simply takes the new size
		z.m_GrowSeconds = 0;
	}

	// everything of a zone at once (the VPP window): shape -1 keeps, sizes / strength <= 0 keep, name "" keeps
	static void Edit(PsiZoneData z, int shape, float radius, float width, float length, float angle, float strength, bool phantoms, string name)
	{
		if (shape < 0)
			shape = z.ZoneShape;
		if (shape == PsiZoneShape.RECT || shape == PsiZoneShape.OVAL)
		{
			float w = z.Width;
			float l = z.Length;
			if (z.ZoneShape == PsiZoneShape.CIRCLE)
			{
				w = z.Radius * 2;
				l = z.Radius * 2;
			}
			if (width > 0)
				w = width;
			if (length > 0)
				l = length;
			z.SetShape(shape, w, l, angle);
		}
		else
		{
			if (z.ZoneShape != PsiZoneShape.CIRCLE)
				z.Radius = z.BoundRadius();
			z.SetShape(PsiZoneShape.CIRCLE, 0, 0, 0);
			if (radius > 0)
				z.Radius = Math.Clamp(radius, 1, 20000);
		}
		if (strength > 0)
			z.Strength = Math.Clamp(strength, 0.01, 100);
		z.Phantoms = phantoms;
		if (name != "")
			z.Name = name;
		z.m_GrowSeconds = 0;
	}

	static string SetEnabled(int id, bool enabled, string who)
	{
		if (!IsRunning())
			return "мод PsiZone не запущен";
		PsiZone_Server srv = PsiZone_Server.Get();
		PsiZoneData z = srv.ById(id);
		if (!z)
			return "зона #" + id + " не найдена";
		z.Enabled = enabled;
		srv.ZoneChanged(z);
		srv.Log(who + " switched zone: " + z.Describe(srv.Now()));
		return "";
	}

	static string RemoveZone(int id, string who)
	{
		if (!IsRunning())
			return "мод PsiZone не запущен";
		PsiZone_Server srv = PsiZone_Server.Get();
		PsiZoneData z = srv.ById(id);
		if (!z)
			return "зона #" + id + " не найдена";
		srv.Log(who + " removes zone #" + id);
		srv.RemoveZone(z);
		return "";
	}
};
