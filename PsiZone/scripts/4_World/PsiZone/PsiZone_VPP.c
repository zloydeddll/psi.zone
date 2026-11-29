/*
	VPPAdminTools: the chat command /psi (VPP admin menu -> Permissions: PsiZone:Manage, PsiZone:Players).
	Zones appear / disappear at once for everybody, no restart.

	/psi add 150                      zone R=150 m where you stand (temporary: gone after a restart)
	/psi add 150 power=2 time=10 grow=30 phantoms=0 name=Выброс save
	/psi ahead 60 120 ...             the centre 60 m in front of you, R=120
	/psi at 4500 9300 200 ...         at map coordinates X Z
	/psi list                         all zones
	/psi del <id|name|near>           remove (near = the closest to you)
	/psi on|off <id|name|near>        switch on / off
	/psi phantoms <id|name|near> on|off
	/psi save <id|name|near>          a temporary zone -> zones.json (survives restarts)
	/psi reload                       re-read settings.json and zones.json (temporary zones stay)
	/psi info                         your psi level and the zones where you stand
	/psi level <0..100> [player]      set the psi level (PsiZone:Players)
	/psi clear [player|all]           psi level to 0 (PsiZone:Players)
	VPP splits arguments by commas; spaces work as well: /psi add,150,power=2 = /psi add 150 power=2
*/
class PsiZoneVPP
{
	const static string PERM_MANAGE = "PsiZone:Manage";
	const static string PERM_PLAYERS = "PsiZone:Players";

	static void Say(PlayerBase player, string text)
	{
		if (!player || !player.GetIdentity())
			return;
		GetGame().RPCSingleParam(player, ERPCs.RPC_USER_ACTION_MESSAGE, new Param1<string>("[PSI] " + text), true, player.GetIdentity());
	}
};

modded class ChatCommandManager
{
	override void OnInit()
	{
		super.OnInit();
		// the ChatCommand constructor registers the permission itself
		AddChatCommand(new PsiZoneChatModule("/psi", 0, PsiZoneVPP.PERM_MANAGE));
		GetPermissionManager().AddPermissionType({PsiZoneVPP.PERM_PLAYERS});
	}
};

// options of add / ahead / at
class PsiZoneAddOptions
{
	float Strength = 1;
	float Minutes = 0;
	float Grow = -1;        // -1 = settings CommandGrowSeconds
	bool Phantoms = true;
	bool Save;
	string Name;
	ref array<float> Numbers = new array<float>();
	string Error;
};

class PsiZoneChatModule extends ChatCommand
{
	override void ExecuteCommand(PlayerBase caller, array<Man> targets, array<string> args)
	{
		if (!caller)
			return;

		array<string> tok = Tokens(args);
		if (tok.Count() == 0)
		{
			Help(caller);
			return;
		}
		string cmd = tok[0];
		cmd.ToLower();
		tok.RemoveOrdered(0);

		PsiZone_Server srv = PsiZone_Server.Get();
		switch (cmd)
		{
			case "help":
			case "?":
				Help(caller);
				return;
			case "add":
			case "here":
				CmdAdd(caller, tok, 0);
				return;
			case "ahead":
				CmdAdd(caller, tok, 1);
				return;
			case "at":
				CmdAdd(caller, tok, 2);
				return;
			case "list":
				CmdList(caller);
				return;
			case "del":
			case "delete":
			case "remove":
				CmdDel(caller, tok);
				return;
			case "on":
				CmdEnable(caller, tok, true);
				return;
			case "off":
				CmdEnable(caller, tok, false);
				return;
			case "phantoms":
				CmdPhantoms(caller, tok);
				return;
			case "save":
				CmdSave(caller, tok);
				return;
			case "reload":
				srv.Reload();
				PsiZoneVPP.Say(caller, "настройки и zones.json перечитаны, зон: " + srv.GetZones().Count());
				return;
			case "info":
				CmdInfo(caller);
				return;
			case "level":
				CmdLevel(caller, tok);
				return;
			case "clear":
				CmdClear(caller, tok);
				return;
		}
		PsiZoneVPP.Say(caller, "неизвестная команда «" + cmd + "», /psi help");
	}

	// VPP gives either one string (no commas) or pieces split by commas: split everything by spaces too
	protected array<string> Tokens(array<string> args)
	{
		array<string> res = new array<string>();
		if (!args)
			return res;
		foreach (string a : args)
		{
			string line = a;
			line.Replace(",", " ");
			array<string> parts = new array<string>();
			line.Split(" ", parts);
			foreach (string p : parts)
			{
				string t = p.Trim();
				if (t != "")
					res.Insert(t);
			}
		}
		return res;
	}

	protected bool IsNumber(string s)
	{
		if (s == "")
			return false;
		string digits = "0123456789.-";
		for (int i = 0; i < s.Length(); i++)
		{
			if (!digits.Contains(s.Get(i)))
				return false;
		}
		return true;
	}

	protected bool ParseBool(string v)
	{
		v.ToLower();
		return v == "1" || v == "on" || v == "yes" || v == "да" || v == "вкл" || v == "true";
	}

	protected PsiZoneAddOptions ParseAdd(array<string> tok)
	{
		PsiZoneAddOptions o = new PsiZoneAddOptions();
		array<string> nameWords = new array<string>();
		foreach (string t : tok)
		{
			string lower = t;
			lower.ToLower();
			int eq = t.IndexOf("=");
			if (eq > 0)
			{
				string key = lower.Substring(0, eq);
				string val = t.Substring(eq + 1, t.Length() - eq - 1);
				switch (key)
				{
					case "power":
					case "strength":
					case "сила":
						o.Strength = val.ToFloat();
						break;
					case "time":
					case "min":
					case "время":
						o.Minutes = val.ToFloat();
						break;
					case "grow":
					case "рост":
						o.Grow = val.ToFloat();
						break;
					case "phantoms":
					case "фантомы":
						o.Phantoms = ParseBool(val);
						break;
					case "name":
					case "имя":
						nameWords.Insert(val);
						break;
					default:
						o.Error = "неизвестный параметр " + key;
						break;
				}
				continue;
			}
			if (lower == "save" || lower == "сохранить")
			{
				o.Save = true;
				continue;
			}
			if (IsNumber(t) && nameWords.Count() == 0)
			{
				o.Numbers.Insert(t.ToFloat());
				continue;
			}
			// the words after name= or without a key make the name
			nameWords.Insert(t);
		}
		string name = "";
		foreach (string w : nameWords)
		{
			if (name != "")
				name += " ";
			name += w;
		}
		o.Name = name;
		return o;
	}

	// mode: 0 here, 1 ahead (distance radius), 2 at (x z radius)
	protected void CmdAdd(PlayerBase caller, array<string> tok, int mode)
	{
		PsiZoneAddOptions o = ParseAdd(tok);
		if (o.Error != "")
		{
			PsiZoneVPP.Say(caller, o.Error);
			return;
		}
		int need = 1;
		if (mode == 1)
			need = 2;
		if (mode == 2)
			need = 3;
		if (o.Numbers.Count() < need)
		{
			if (mode == 0)
				PsiZoneVPP.Say(caller, "нужен радиус: /psi add 150 [power=1] [time=мин] [grow=сек] [phantoms=0] [name=...] [save]");
			else if (mode == 1)
				PsiZoneVPP.Say(caller, "нужно: /psi ahead <дистанция> <радиус> ...");
			else
				PsiZoneVPP.Say(caller, "нужно: /psi at <X> <Z> <радиус> ...");
			return;
		}

		vector pos = caller.GetPosition();
		float radius = o.Numbers[0];
		if (mode == 1)
		{
			vector dir = caller.GetDirection();
			dir[1] = 0;
			dir.Normalize();
			pos = pos + dir * o.Numbers[0];
			radius = o.Numbers[1];
		}
		else if (mode == 2)
		{
			pos = Vector(o.Numbers[0], 0, o.Numbers[1]);
			radius = o.Numbers[2];
		}
		if (radius <= 0)
		{
			PsiZoneVPP.Say(caller, "радиус должен быть больше 0");
			return;
		}

		PsiZone_Server srv = PsiZone_Server.Get();
		float grow = o.Grow;
		if (grow < 0)
			grow = srv.GetSettings().CommandGrowSeconds;
		PsiZoneData z = srv.AddZone(o.Name, pos, radius, o.Strength, o.Phantoms, o.Minutes, grow, !o.Save);
		PsiZoneVPP.Say(caller, "создана " + z.Describe(srv.Now()));
		srv.Log(caller.GetIdentity().GetName() + " created zone #" + z.m_Id);
	}

	protected void CmdList(PlayerBase caller)
	{
		PsiZone_Server srv = PsiZone_Server.Get();
		array<ref PsiZoneData> zones = srv.GetZones();
		if (zones.Count() == 0)
		{
			PsiZoneVPP.Say(caller, "зон нет");
			return;
		}
		PsiZoneVPP.Say(caller, "зон: " + zones.Count());
		foreach (PsiZoneData z : zones)
			PsiZoneVPP.Say(caller, z.Describe(srv.Now()));
	}

	protected PsiZoneData Pick(PlayerBase caller, array<string> tok, int from = 0)
	{
		string key = "";
		for (int i = from; i < tok.Count(); i++)
		{
			if (key != "")
				key += " ";
			key += tok[i];
		}
		if (key == "")
		{
			PsiZoneVPP.Say(caller, "укажите зону: номер, имя или near");
			return null;
		}
		PsiZoneData z = PsiZone_Server.Get().FindZone(key, caller.GetPosition());
		if (!z)
			PsiZoneVPP.Say(caller, "зона «" + key + "» не найдена, /psi list");
		return z;
	}

	protected void CmdDel(PlayerBase caller, array<string> tok)
	{
		PsiZoneData z = Pick(caller, tok);
		if (!z)
			return;
		string d = z.Describe(PsiZone_Server.Get().Now());
		PsiZone_Server.Get().RemoveZone(z);
		PsiZoneVPP.Say(caller, "удалена " + d);
	}

	protected void CmdEnable(PlayerBase caller, array<string> tok, bool on)
	{
		PsiZoneData z = Pick(caller, tok);
		if (!z)
			return;
		z.Enabled = on;
		if (on)
		{
			// switched on again: grows like a new one
			z.m_BornAt = PsiZone_Server.Get().Now();
			z.m_GrowSeconds = PsiZone_Server.Get().GetSettings().CommandGrowSeconds;
		}
		PsiZone_Server.Get().ZoneChanged(z);
		PsiZoneVPP.Say(caller, z.Describe(PsiZone_Server.Get().Now()));
	}

	protected void CmdPhantoms(PlayerBase caller, array<string> tok)
	{
		if (tok.Count() < 2)
		{
			PsiZoneVPP.Say(caller, "/psi phantoms <зона> on|off");
			return;
		}
		string last = tok[tok.Count() - 1];
		bool on = ParseBool(last);
		tok.Remove(tok.Count() - 1);
		PsiZoneData z = Pick(caller, tok);
		if (!z)
			return;
		z.Phantoms = on;
		PsiZone_Server.Get().ZoneChanged(z);
		PsiZoneVPP.Say(caller, z.Describe(PsiZone_Server.Get().Now()));
	}

	protected void CmdSave(PlayerBase caller, array<string> tok)
	{
		PsiZoneData z = Pick(caller, tok);
		if (!z)
			return;
		PsiZone_Server.Get().MakePersistent(z);
		PsiZoneVPP.Say(caller, "сохранена в zones.json: " + z.Describe(PsiZone_Server.Get().Now()));
	}

	protected void CmdInfo(PlayerBase caller)
	{
		PsiZone_Server srv = PsiZone_Server.Get();
		PsiZoneVPP.Say(caller, "ваш уровень: " + Math.Round(srv.GetLevel(caller)) + "%");
		bool any = false;
		foreach (PsiZoneData z : srv.GetZones())
		{
			float f = z.FieldAt(caller.GetPosition(), srv.Now(), srv.GetSettings().EdgeFade);
			if (f > 0)
			{
				PsiZoneVPP.Say(caller, "вы в зоне " + z.Describe(srv.Now()) + ", поле " + Math.Round(f * 100) + "%");
				any = true;
			}
		}
		if (!any)
		{
			PsiZoneData n = srv.Nearest(caller.GetPosition());
			if (n)
			{
				float d = vector.Distance(caller.GetPosition(), n.Position);
				PsiZoneVPP.Say(caller, "ближайшая: " + n.Describe(srv.Now()) + ", до центра " + Math.Round(d) + " м");
			}
		}
	}

	protected bool CanPlayers(PlayerBase caller)
	{
		string id = caller.GetIdentity().GetPlainId();
		return GetPermissionManager().VerifyPermission(id, PsiZoneVPP.PERM_PLAYERS);
	}

	// players by (part of) the name; "all"; empty = the caller
	protected array<PlayerBase> FindPlayers(PlayerBase caller, string who)
	{
		array<PlayerBase> res = new array<PlayerBase>();
		if (who == "" || who == "self" || who == "я")
		{
			res.Insert(caller);
			return res;
		}
		string w = who;
		w.ToLower();
		array<Man> players = new array<Man>();
		GetGame().GetPlayers(players);
		foreach (Man m : players)
		{
			PlayerBase p = PlayerBase.Cast(m);
			if (!p || !p.GetIdentity())
				continue;
			if (w == "all" || w == "все")
			{
				res.Insert(p);
				continue;
			}
			string n = p.GetIdentity().GetName();
			n.ToLower();
			if (n == w)
			{
				res.Clear();
				res.Insert(p);
				return res;
			}
			if (n.Contains(w))
				res.Insert(p);
		}
		return res;
	}

	protected string JoinFrom(array<string> tok, int from)
	{
		string s = "";
		for (int i = from; i < tok.Count(); i++)
		{
			if (s != "")
				s += " ";
			s += tok[i];
		}
		return s;
	}

	protected void CmdLevel(PlayerBase caller, array<string> tok)
	{
		if (!CanPlayers(caller))
			return;
		if (tok.Count() < 1 || !IsNumber(tok[0]))
		{
			PsiZoneVPP.Say(caller, "/psi level <0..100> [игрок]");
			return;
		}
		float level = tok[0].ToFloat();
		array<PlayerBase> list = FindPlayers(caller, JoinFrom(tok, 1));
		if (list.Count() == 0)
		{
			PsiZoneVPP.Say(caller, "игрок не найден");
			return;
		}
		foreach (PlayerBase p : list)
		{
			PsiZone_Server.Get().SetLevel(p, level);
			PsiZoneVPP.Say(caller, p.GetIdentity().GetName() + ": уровень " + Math.Round(Math.Clamp(level, 0, 100)) + "%");
		}
	}

	protected void CmdClear(PlayerBase caller, array<string> tok)
	{
		if (!CanPlayers(caller))
			return;
		array<PlayerBase> list = FindPlayers(caller, JoinFrom(tok, 0));
		if (list.Count() == 0)
		{
			PsiZoneVPP.Say(caller, "игрок не найден");
			return;
		}
		foreach (PlayerBase p : list)
			PsiZone_Server.Get().SetLevel(p, 0);
		PsiZoneVPP.Say(caller, "уровень сброшен: " + list.Count() + " игрок(ов)");
	}

	protected void Help(PlayerBase caller)
	{
		PsiZoneVPP.Say(caller, "/psi add <R> [power=1] [time=мин] [grow=сек] [phantoms=0] [name=...] [save]");
		PsiZoneVPP.Say(caller, "/psi ahead <дист> <R> ... | /psi at <X> <Z> <R> ...");
		PsiZoneVPP.Say(caller, "/psi list | del|on|off|save <номер|имя|near> | phantoms <зона> on|off");
		PsiZoneVPP.Say(caller, "/psi info | reload | level <0..100> [игрок] | clear [игрок|all]");
	}
};
