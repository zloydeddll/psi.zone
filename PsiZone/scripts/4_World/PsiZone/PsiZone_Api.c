// Read-only view of the zones for other mods (server side). Check #ifdef PSIZONE before using it:
//   array<ref PsiZoneApiZone> zones = new array<ref PsiZoneApiZone>();
//   PsiZoneApi.GetZones(zones);
class PsiZoneApiZone
{
	int Id;
	string Name;
	vector Position;
	float Radius;
	float CurrentRadius;     // smaller while a new zone grows
	float Strength;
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
};
