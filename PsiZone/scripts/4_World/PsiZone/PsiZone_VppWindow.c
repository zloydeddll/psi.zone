// The «Psi Zones» window of the VPPAdminTools panel (MenuPsiZones in 5_Mission): its data and the server part.
// Access: the VPP permission "MenuPsiZones" (Permission Editor), the same that shows its toolbar button.

class PsiZoneVppZone
{
	int Id;
	string Name;
	int ZoneShape;
	float Radius;
	float Width;
	float Length;
	float Angle;
	float Strength;
	bool Enabled;
	bool Phantoms;
	bool Temporary;
	int SecondsLeft;
	int Inside;
	float X;
	float Z;
};

class PsiZoneVppPlayer
{
	string Name;
	string SteamId;
	float Level;
};

// client: the last data from the server, read by the window
class PsiZoneVppData
{
	static ref array<ref PsiZoneVppZone> s_Zones = new array<ref PsiZoneVppZone>();
	static ref array<ref PsiZoneVppPlayer> s_Players = new array<ref PsiZoneVppPlayer>();
	static ref ScriptInvoker s_OnData = new ScriptInvoker();   // ()
	static ref ScriptInvoker s_OnMsg = new ScriptInvoker();    // (string)
	static float s_ReceivedAt;                                  // GetTickTime of the data (timers)

	static void Request()
	{
		PlayerBase p = PlayerBase.Cast(GetGame().GetPlayer());
		if (!p)
			return;
		ScriptRPC rpc = PsiZoneUtil.Begin(PsiZoneMsg.VPP_REQUEST);
		rpc.Send(p, PSIZONE_RPC, true, null);
	}

	// a command; the server answers with a status line and fresh data
	static ScriptRPC Command(int op)
	{
		ScriptRPC rpc = PsiZoneUtil.Begin(PsiZoneMsg.VPP_CMD);
		rpc.Write(op);
		return rpc;
	}

	static void Send(ScriptRPC rpc)
	{
		PlayerBase p = PlayerBase.Cast(GetGame().GetPlayer());
		if (p)
			rpc.Send(p, PSIZONE_RPC, true, null);
	}

	static void Read(ParamsReadContext ctx)
	{
		int n;
		if (!ctx.Read(n))
			return;
		array<ref PsiZoneVppZone> zones = new array<ref PsiZoneVppZone>();
		for (int i = 0; i < n; i++)
		{
			PsiZoneVppZone z = new PsiZoneVppZone();
			if (!ctx.Read(z.Id)) return;
			if (!ctx.Read(z.Name)) return;
			if (!ctx.Read(z.ZoneShape)) return;
			if (!ctx.Read(z.Radius)) return;
			if (!ctx.Read(z.Width)) return;
			if (!ctx.Read(z.Length)) return;
			if (!ctx.Read(z.Angle)) return;
			if (!ctx.Read(z.Strength)) return;
			if (!ctx.Read(z.Enabled)) return;
			if (!ctx.Read(z.Phantoms)) return;
			if (!ctx.Read(z.Temporary)) return;
			if (!ctx.Read(z.SecondsLeft)) return;
			if (!ctx.Read(z.Inside)) return;
			if (!ctx.Read(z.X)) return;
			if (!ctx.Read(z.Z)) return;
			zones.Insert(z);
		}
		int m;
		if (!ctx.Read(m))
			return;
		array<ref PsiZoneVppPlayer> players = new array<ref PsiZoneVppPlayer>();
		for (int k = 0; k < m; k++)
		{
			PsiZoneVppPlayer p = new PsiZoneVppPlayer();
			if (!ctx.Read(p.Name)) return;
			if (!ctx.Read(p.SteamId)) return;
			if (!ctx.Read(p.Level)) return;
			players.Insert(p);
		}
		s_Zones = zones;
		s_Players = players;
		s_ReceivedAt = GetGame().GetTickTime();
		s_OnData.Invoke();
	}

	static void ReadMsg(ParamsReadContext ctx)
	{
		string text;
		if (ctx.Read(text))
			s_OnMsg.Invoke(text);
	}
};

// server
class PsiZoneVppServer
{
	static bool Allowed(PlayerBase p)
	{
		if (!p || !p.GetIdentity())
			return false;
		return GetPermissionManager().VerifyPermission(p.GetIdentity().GetPlainId(), PsiZoneVPP.PERM_WINDOW, "", false);
	}

	static void OnMessage(PlayerBase p, int msg, ParamsReadContext ctx)
	{
		if (!PsiZoneApi.IsRunning())
			return;
		if (!Allowed(p))
		{
			Say(p, "Нет права MenuPsiZones (VPP → Permission Editor)");
			return;
		}
		if (msg == PsiZoneMsg.VPP_CMD)
			Command(p, ctx);
		SendData(p);
	}

	static void Say(PlayerBase p, string text)
	{
		ScriptRPC rpc = PsiZoneUtil.Begin(PsiZoneMsg.VPP_MSG);
		rpc.Write(text);
		rpc.Send(p, PSIZONE_RPC, true, p.GetIdentity());
	}

	static void SendData(PlayerBase p)
	{
		PsiZone_Server srv = PsiZone_Server.Get();
		float now = srv.Now();
		float edge = srv.GetSettings().EdgeFade;
		array<Man> players = new array<Man>();
		GetGame().GetPlayers(players);

		ScriptRPC rpc = PsiZoneUtil.Begin(PsiZoneMsg.VPP_DATA);
		array<ref PsiZoneData> zones = srv.GetZones();
		int n = Math.Min(zones.Count(), 100);
		rpc.Write(n);
		for (int i = 0; i < n; i++)
		{
			PsiZoneData z = zones[i];
			int left = -1;
			if (z.m_ExpiresAt > 0)
				left = Math.Max(0, Math.Ceil(z.m_ExpiresAt - now));
			int inside = 0;
			foreach (Man m : players)
			{
				PlayerBase pb = PlayerBase.Cast(m);
				if (pb && pb.IsAlive() && z.FieldAt(pb.GetPosition(), now, edge) > 0)
					inside++;
			}
			rpc.Write(z.m_Id);
			rpc.Write(z.Name);
			rpc.Write(z.ZoneShape);
			rpc.Write(z.Radius);
			rpc.Write(z.Width);
			rpc.Write(z.Length);
			rpc.Write(z.Angle);
			rpc.Write(z.Strength);
			rpc.Write(z.Enabled);
			rpc.Write(z.Phantoms);
			rpc.Write(z.m_Temporary);
			rpc.Write(left);
			rpc.Write(inside);
			rpc.Write(z.Position[0]);
			rpc.Write(z.Position[2]);
		}

		array<PlayerBase> online = new array<PlayerBase>();
		foreach (Man man : players)
		{
			PlayerBase op = PlayerBase.Cast(man);
			if (op && op.GetIdentity())
				online.Insert(op);
		}
		int pc = Math.Min(online.Count(), 120);
		rpc.Write(pc);
		for (int k = 0; k < pc; k++)
		{
			rpc.Write(online[k].GetIdentity().GetName());
			rpc.Write(online[k].GetIdentity().GetPlainId());
			rpc.Write(srv.GetLevel(online[k]));
		}
		rpc.Send(p, PSIZONE_RPC, true, p.GetIdentity());
	}

	protected static void Command(PlayerBase p, ParamsReadContext ctx)
	{
		int op;
		if (!ctx.Read(op))
			return;
		PsiZone_Server srv = PsiZone_Server.Get();
		string who = "VPP " + p.GetIdentity().GetName() + " (" + p.GetIdentity().GetPlainId() + ")";

		if (op == PsiZoneVppOp.CREATE)
		{
			int shape;
			float radius, width, length, angle, strength, minutes, grow, ahead;
			bool phantoms, save, faceAngle;
			string name;
			if (!ctx.Read(shape) || !ctx.Read(radius) || !ctx.Read(width) || !ctx.Read(length)) return;
			if (!ctx.Read(angle) || !ctx.Read(faceAngle) || !ctx.Read(strength) || !ctx.Read(minutes)) return;
			if (!ctx.Read(grow) || !ctx.Read(phantoms) || !ctx.Read(save) || !ctx.Read(name) || !ctx.Read(ahead)) return;
			bool atPoint;
			float px, pz;
			if (!ctx.Read(atPoint) || !ctx.Read(px) || !ctx.Read(pz)) return;

			vector dir = p.GetDirection();
			dir[1] = 0;
			dir.Normalize();
			vector pos = p.GetPosition() + dir * Math.Max(0, ahead);
			if (atPoint)
				pos = Vector(px, 0, pz);
			if (faceAngle)
			{
				angle = dir.VectorToAngles()[0];
				if (angle < 0)
					angle += 360;
			}
			bool box = shape == PsiZoneShape.RECT || shape == PsiZoneShape.OVAL;
			if (box && (width <= 0 || length <= 0))
			{
				Say(p, "Для прямоугольника и овала нужны ширина и длина");
				return;
			}
			if (!box && radius <= 0)
			{
				Say(p, "Нужен радиус больше 0");
				return;
			}
			if (box)
				radius = PsiZoneShape.Bound(shape, 0, width, length);
			if (grow < 0)
				grow = srv.GetSettings().CommandGrowSeconds;
			if (strength <= 0)
				strength = 1;
			PsiZoneData z = srv.AddZone(name, pos, radius, strength, phantoms, minutes, grow, !save, shape, width, length, angle);
			srv.Log(who + " created zone #" + z.m_Id);
			Say(p, "Создана " + z.Describe(srv.Now()));
			return;
		}

		if (op == PsiZoneVppOp.CLEAR_ALL)
		{
			array<Man> all = new array<Man>();
			GetGame().GetPlayers(all);
			foreach (Man am : all)
			{
				PlayerBase ap = PlayerBase.Cast(am);
				if (ap)
					srv.SetLevel(ap, 0);
			}
			Say(p, "Уровень пси сброшен у всех");
			return;
		}

		if (op == PsiZoneVppOp.LEVEL)
		{
			string steamId;
			float level;
			if (!ctx.Read(steamId) || !ctx.Read(level)) return;
			array<Man> list = new array<Man>();
			GetGame().GetPlayers(list);
			foreach (Man lm : list)
			{
				PlayerBase lp = PlayerBase.Cast(lm);
				if (lp && lp.GetIdentity() && lp.GetIdentity().GetPlainId() == steamId)
				{
					srv.SetLevel(lp, level);
					Say(p, lp.GetIdentity().GetName() + ": уровень пси " + Math.Round(Math.Clamp(level, 0, 100)) + "%");
					return;
				}
			}
			Say(p, "Игрок не в сети");
			return;
		}

		int id;
		if (!ctx.Read(id))
			return;
		PsiZoneData zone = srv.ById(id);
		if (!zone)
		{
			Say(p, "Зона #" + id + " не найдена");
			return;
		}

		if (op == PsiZoneVppOp.APPLY)
		{
			int eshape;
			float eradius, ewidth, elength, eangle, estrength;
			bool ephantoms;
			string ename;
			if (!ctx.Read(eshape) || !ctx.Read(eradius) || !ctx.Read(ewidth) || !ctx.Read(elength)) return;
			if (!ctx.Read(eangle) || !ctx.Read(estrength) || !ctx.Read(ephantoms) || !ctx.Read(ename)) return;
			bool ehasPos;
			float ex, ez;
			if (!ctx.Read(ehasPos) || !ctx.Read(ex) || !ctx.Read(ez)) return;
			PsiZoneApi.Edit(zone, eshape, eradius, ewidth, elength, eangle, estrength, ephantoms, ename);
			// a new centre (map double click / X Z fields), only if it really moved
			if (ehasPos && (Math.AbsFloat(ex - zone.Position[0]) > 0.5 || Math.AbsFloat(ez - zone.Position[2]) > 0.5))
				zone.Position = Vector(ex, GetGame().SurfaceY(ex, ez), ez);
			srv.ZoneChanged(zone);
			srv.Log(who + " changed zone: " + zone.Describe(srv.Now()));
			Say(p, "Изменена " + zone.Describe(srv.Now()));
		}
		else if (op == PsiZoneVppOp.TOGGLE)
		{
			zone.Enabled = !zone.Enabled;
			if (zone.Enabled)
			{
				zone.m_BornAt = srv.Now();
				zone.m_GrowSeconds = srv.GetSettings().CommandGrowSeconds;
			}
			srv.ZoneChanged(zone);
			Say(p, zone.Describe(srv.Now()));
		}
		else if (op == PsiZoneVppOp.SAVE)
		{
			if (srv.MakePersistent(zone))
				Say(p, "Сохранена в zones.json: " + zone.Describe(srv.Now()));
			else
				Say(p, "Не удалось сохранить зону в zones.json. Подробности в журнале сервера.");
		}
		else if (op == PsiZoneVppOp.DELETE)
		{
			string d = zone.Describe(srv.Now());
			srv.Log(who + " removes zone #" + id);
			srv.RemoveZone(zone);
			Say(p, "Удалена " + d);
		}
		else if (op == PsiZoneVppOp.MOVE)
		{
			vector mp = p.GetPosition();
			mp[1] = GetGame().SurfaceY(mp[0], mp[2]);
			zone.Position = mp;
			srv.ZoneChanged(zone);
			Say(p, "Перенесена " + zone.Describe(srv.Now()));
		}
	}
};
