// The «Psi Zones» button of the VPPAdminTools panel (the way VPP's own Example.c shows). The button and
// the window need the VPP permission "MenuPsiZones" (it appears in the Permission Editor).
modded class VPPAdminHud
{
	override void DefineButtons()
	{
		super.DefineButtons();
		InsertButton("MenuPsiZones", "Psi Zones", "set:dayz_gui_vpp image:vpp_icon_cloud", "Пси-зоны: список, создание, правка, уровень пси игроков");
	}
};

// The window: zones on the left (list) with the players and their psi level under it, the selected zone's
// fields on the right. Widgets are made from small layouts and placed in parts of the content area.
class MenuPsiZones extends AdminHudSubMenu
{
	protected static const string DIR = "PsiZone/gui/layouts/";

	protected bool m_Init;
	protected Widget m_Content;
	protected TextListboxWidget m_ZoneList;
	protected TextListboxWidget m_PlayerList;
	protected TextWidget m_Status;

	protected EditBoxWidget m_EdName;
	protected EditBoxWidget m_EdRadius;
	protected EditBoxWidget m_EdWidth;
	protected EditBoxWidget m_EdLength;
	protected EditBoxWidget m_EdAngle;
	protected EditBoxWidget m_EdPower;
	protected EditBoxWidget m_EdMinutes;
	protected EditBoxWidget m_EdGrow;
	protected EditBoxWidget m_EdAhead;
	protected EditBoxWidget m_EdLevel;

	protected ButtonWidget m_BtnShape;
	protected ButtonWidget m_BtnPhantoms;
	protected ButtonWidget m_BtnApply;
	protected ButtonWidget m_BtnToggle;
	protected ButtonWidget m_BtnSave;
	protected ButtonWidget m_BtnDelete;
	protected ButtonWidget m_BtnMove;
	protected ButtonWidget m_BtnRefresh;
	protected ButtonWidget m_BtnCreateHere;
	protected ButtonWidget m_BtnCreateAhead;
	protected ButtonWidget m_BtnLevel;
	protected ButtonWidget m_BtnClear;
	protected ButtonWidget m_BtnClearAll;

	protected int m_Shape;
	protected bool m_Phantoms = true;
	protected int m_SelId = -1;          // zone shown in the fields
	protected int m_DelArm = -1;         // zone waiting for the second press of «Удалить»
	protected float m_RefreshIn;
	protected int m_LastRow = -2;        // list selection seen last frame
	protected bool m_ReloadFields;       // after «Применить»: the fields take the server's answer
	protected float m_TimerIn;

	void MenuPsiZones()
	{
		PsiZoneVppData.s_OnData.Insert(OnData);
		PsiZoneVppData.s_OnMsg.Insert(OnMsg);
	}

	void ~MenuPsiZones()
	{
		PsiZoneVppData.s_OnData.Remove(OnData);
		PsiZoneVppData.s_OnMsg.Remove(OnMsg);
	}

	override void OnCreate(Widget RootW)
	{
		super.OnCreate(RootW);
		M_SUB_WIDGET = CreateWidgets(DIR + "psivpp_window.layout");
		M_SUB_WIDGET.SetHandler(this);
		m_TitlePanel = M_SUB_WIDGET.FindAnyWidget("Header");
		m_closeButton = ButtonWidget.Cast(M_SUB_WIDGET.FindAnyWidget("BtnClose"));
		m_Content = M_SUB_WIDGET.FindAnyWidget("Content");

		// left: zones and players
		MkLabel("Зоны", 0.0, 0.0, 0.52, 0.04);
		m_ZoneList = MkList(0.0, 0.045, 0.52, 0.5);
		MkLabel("Игроки: уровень пси", 0.0, 0.56, 0.52, 0.04);
		m_PlayerList = MkList(0.0, 0.605, 0.52, 0.29);
		m_EdLevel = MkEdit(0.0, 0.91, 0.1, 0.055);
		m_BtnLevel = MkButton("Выставить %", 0.105, 0.91, 0.15, 0.055);
		m_BtnClear = MkButton("Сбросить", 0.26, 0.91, 0.12, 0.055);
		m_BtnClearAll = MkButton("Всем 0", 0.385, 0.91, 0.135, 0.055);

		// right: the fields of a zone
		float lx = 0.54;
		float ix = 0.71;
		float iw = 0.29;
		float h = 0.05;
		MkLabel("Имя", lx, 0.045, 0.17, h);
		m_EdName = MkEdit(ix, 0.045, iw, h);
		MkLabel("Форма", lx, 0.105, 0.17, h);
		m_BtnShape = MkButton("", ix, 0.105, iw, h);
		MkLabel("Радиус, м", lx, 0.165, 0.17, h);
		m_EdRadius = MkEdit(ix, 0.165, iw, h);
		MkLabel("Ширина × длина", lx, 0.225, 0.17, h);
		m_EdWidth = MkEdit(ix, 0.225, 0.14, h);
		m_EdLength = MkEdit(ix + 0.15, 0.225, 0.14, h);
		MkLabel("Угол, ° (пусто = взгляд)", lx, 0.285, 0.17, h);
		m_EdAngle = MkEdit(ix, 0.285, iw, h);
		MkLabel("Сила поля", lx, 0.345, 0.17, h);
		m_EdPower = MkEdit(ix, 0.345, iw, h);
		MkLabel("Время, мин (0 = всегда)", lx, 0.405, 0.17, h);
		m_EdMinutes = MkEdit(ix, 0.405, iw, h);
		MkLabel("Рост, сек", lx, 0.465, 0.17, h);
		m_EdGrow = MkEdit(ix, 0.465, iw, h);
		MkLabel("Фантомы", lx, 0.525, 0.17, h);
		m_BtnPhantoms = MkButton("", ix, 0.525, iw, h);

		float bw = 0.225;
		m_BtnApply = MkButton("Применить", lx, 0.6, bw, 0.055);
		m_BtnToggle = MkButton("Выключить", lx + bw + 0.01, 0.6, bw, 0.055);
		m_BtnSave = MkButton("Сохранить", lx, 0.665, bw, 0.055);
		m_BtnDelete = MkButton("Удалить", lx + bw + 0.01, 0.665, bw, 0.055);
		m_BtnMove = MkButton("Центр ко мне", lx, 0.73, bw, 0.055);
		m_BtnRefresh = MkButton("Обновить", lx + bw + 0.01, 0.73, bw, 0.055);
		m_BtnCreateHere = MkButton("Создать здесь", lx, 0.81, bw, 0.055);
		m_BtnCreateAhead = MkButton("Создать впереди", lx + bw + 0.01, 0.81, bw, 0.055);
		MkLabel("Впереди на, м", lx, 0.875, 0.17, h);
		m_EdAhead = MkEdit(ix, 0.875, iw, h);

		m_Status = TextWidget.Cast(Make("psivpp_label.layout", lx, 0.935, 0.46, 0.06));
		if (m_Status)
			m_Status.SetColor(ARGB(255, 233, 163, 61));

		SetFields(null);
		m_Init = true;
	}

	// ---------------------------------------------------------------- widget helpers

	protected Widget Make(string file, float x, float y, float w, float h)
	{
		Widget wd = GetGame().GetWorkspace().CreateWidgets(DIR + file, m_Content);
		if (!wd)
			return null;
		wd.SetPos(x, y);
		wd.SetSize(w, h);
		return wd;
	}

	protected TextWidget MkLabel(string text, float x, float y, float w, float h)
	{
		TextWidget t = TextWidget.Cast(Make("psivpp_label.layout", x, y, w, h));
		if (t)
			t.SetText(text);
		return t;
	}

	protected EditBoxWidget MkEdit(float x, float y, float w, float h)
	{
		return EditBoxWidget.Cast(Make("psivpp_edit.layout", x, y, w, h));
	}

	protected ButtonWidget MkButton(string text, float x, float y, float w, float h)
	{
		ButtonWidget b = ButtonWidget.Cast(Make("psivpp_button.layout", x, y, w, h));
		SetButtonText(b, text);
		return b;
	}

	protected void SetButtonText(ButtonWidget b, string text)
	{
		if (!b)
			return;
		TextWidget t = TextWidget.Cast(b.FindAnyWidget("Label"));
		if (t)
			t.SetText(text);
	}

	protected TextListboxWidget MkList(float x, float y, float w, float h)
	{
		return TextListboxWidget.Cast(Make("psivpp_list.layout", x, y, w, h));
	}

	protected float Num(EditBoxWidget e, float def)
	{
		if (!e)
			return def;
		string t = e.GetText();
		t.Replace(",", ".");
		t = t.Trim();
		if (t == "")
			return def;
		return t.ToFloat();
	}

	protected string Fmt(float v)
	{
		return (Math.Round(v * 100) / 100.0).ToString();
	}

	// ---------------------------------------------------------------- data

	override void ShowSubMenu()
	{
		super.ShowSubMenu();
		m_RefreshIn = 0;
	}

	override void OnUpdate(float timeslice)
	{
		super.OnUpdate(timeslice);
		if (!m_Init || !IsSubMenuVisible())
			return;
		// fresh data every 5 s while open, timers redrawn every second
		m_RefreshIn -= timeslice;
		if (m_RefreshIn <= 0)
		{
			m_RefreshIn = 5;
			PsiZoneVppData.Request();
		}
		// a click on the list (the selection is checked every frame)
		int row = m_ZoneList.GetSelectedRow();
		if (row != m_LastRow)
		{
			m_LastRow = row;
			PsiZoneVppZone sel = Selected();
			if (sel)
				SetFields(sel);
		}
		m_TimerIn -= timeslice;
		if (m_TimerIn <= 0)
		{
			m_TimerIn = 1;
			FillZones();
		}
	}

	protected void OnData()
	{
		if (!m_Init)
			return;
		FillZones();
		FillPlayers();
		// the selected zone takes the confirmed values (after «Применить», or another zone is under the cursor now)
		PsiZoneVppZone z = Selected();
		if (m_ReloadFields || (z && z.Id != m_SelId) || (!z && m_SelId >= 0))
		{
			m_ReloadFields = false;
			SetFields(z);
		}
		m_LastRow = m_ZoneList.GetSelectedRow();
	}

	protected void OnMsg(string text)
	{
		if (m_Status)
			m_Status.SetText(text);
	}

	protected string TimeText(int s)
	{
		int m = s / 60;
		int sec = s % 60;
		string ss = sec.ToString();
		if (sec < 10)
			ss = "0" + ss;
		return m.ToString() + ":" + ss;
	}

	protected void FillZones()
	{
		if (!m_ZoneList)
			return;
		int keep = m_ZoneList.GetSelectedRow();
		float age = GetGame().GetTickTime() - PsiZoneVppData.s_ReceivedAt;
		m_ZoneList.ClearItems();
		foreach (PsiZoneVppZone z : PsiZoneVppData.s_Zones)
		{
			string size = "R " + Math.Round(z.Radius);
			if (z.ZoneShape == PsiZoneShape.RECT)
				size = "прям. " + Math.Round(z.Width) + "x" + Math.Round(z.Length);
			else if (z.ZoneShape == PsiZoneShape.OVAL)
				size = "овал " + Math.Round(z.Width) + "x" + Math.Round(z.Length);
			string row = "#" + z.Id + " " + z.Name + " | " + size + " | сила " + Fmt(z.Strength);
			if (z.SecondsLeft >= 0)
				row += " | " + TimeText(Math.Max(0, z.SecondsLeft - Math.Floor(age)));
			else if (z.Temporary)
				row += " | до рестарта";
			if (!z.Enabled)
				row += " | выкл";
			if (z.Inside > 0)
				row += " | внутри " + z.Inside;
			int r = m_ZoneList.AddItem(row, null, 0);
			int color = ARGB(255, 190, 160, 255);
			if (!z.Enabled)
				color = ARGB(255, 130, 130, 140);
			else if (z.Temporary)
				color = ARGB(255, 240, 160, 70);
			m_ZoneList.SetItemColor(r, 0, color);
		}
		if (keep >= 0 && keep < m_ZoneList.GetNumItems())
			m_ZoneList.SelectRow(keep);
	}

	protected void FillPlayers()
	{
		if (!m_PlayerList)
			return;
		int keep = m_PlayerList.GetSelectedRow();
		m_PlayerList.ClearItems();
		foreach (PsiZoneVppPlayer p : PsiZoneVppData.s_Players)
			m_PlayerList.AddItem(p.Name + "  —  " + Math.Round(p.Level) + "%", null, 0);
		if (keep >= 0 && keep < m_PlayerList.GetNumItems())
			m_PlayerList.SelectRow(keep);
	}

	protected PsiZoneVppZone Selected()
	{
		if (!m_ZoneList)
			return null;
		int r = m_ZoneList.GetSelectedRow();
		if (r < 0 || r >= PsiZoneVppData.s_Zones.Count())
			return null;
		return PsiZoneVppData.s_Zones[r];
	}

	protected PsiZoneVppPlayer SelectedPlayer()
	{
		if (!m_PlayerList)
			return null;
		int r = m_PlayerList.GetSelectedRow();
		if (r < 0 || r >= PsiZoneVppData.s_Players.Count())
			return null;
		return PsiZoneVppData.s_Players[r];
	}

	// the fields show a zone, or the defaults for a new one
	protected void SetFields(PsiZoneVppZone z)
	{
		m_DelArm = -1;
		SetButtonText(m_BtnDelete, "Удалить");
		if (z)
		{
			m_SelId = z.Id;
			m_EdName.SetText(z.Name);
			m_Shape = z.ZoneShape;
			m_EdRadius.SetText(Math.Round(z.Radius).ToString());
			m_EdWidth.SetText(Math.Round(z.Width).ToString());
			m_EdLength.SetText(Math.Round(z.Length).ToString());
			m_EdAngle.SetText(Math.Round(z.Angle).ToString());
			m_EdPower.SetText(Fmt(z.Strength));
			m_Phantoms = z.Phantoms;
			if (z.Enabled)
				SetButtonText(m_BtnToggle, "Выключить");
			else
				SetButtonText(m_BtnToggle, "Включить");
		}
		else
		{
			m_SelId = -1;
			m_EdName.SetText("");
			m_EdRadius.SetText("100");
			m_EdWidth.SetText("200");
			m_EdLength.SetText("100");
			m_EdAngle.SetText("");
			m_EdPower.SetText("1");
			m_Phantoms = true;
			SetButtonText(m_BtnToggle, "Выключить");
		}
		if (m_EdMinutes.GetText() == "")
			m_EdMinutes.SetText("0");
		if (m_EdGrow.GetText() == "")
			m_EdGrow.SetText("15");
		if (m_EdAhead.GetText() == "")
			m_EdAhead.SetText("50");
		RefreshToggles();
	}

	protected void RefreshToggles()
	{
		SetButtonText(m_BtnShape, PsiZoneShape.Name(m_Shape));
		if (m_Phantoms)
			SetButtonText(m_BtnPhantoms, "да");
		else
			SetButtonText(m_BtnPhantoms, "нет");
	}

	// ---------------------------------------------------------------- input

	override bool OnClick(Widget w, int x, int y, int button)
	{
		if (super.OnClick(w, x, y, button))
			return true;
		if (w == m_BtnShape)
		{
			m_Shape = (m_Shape + 1) % 3;
			RefreshToggles();
			return true;
		}
		if (w == m_BtnPhantoms)
		{
			m_Phantoms = !m_Phantoms;
			RefreshToggles();
			return true;
		}
		if (w == m_BtnRefresh)
		{
			PsiZoneVppData.Request();
			return true;
		}
		if (w == m_BtnCreateHere || w == m_BtnCreateAhead)
		{
			float ahead = 0;
			if (w == m_BtnCreateAhead)
				ahead = Num(m_EdAhead, 50);
			Create(ahead);
			return true;
		}
		if (w == m_BtnClearAll)
		{
			PsiZoneVppData.Send(PsiZoneVppData.Command(PsiZoneVppOp.CLEAR_ALL));
			return true;
		}
		if (w == m_BtnLevel || w == m_BtnClear)
		{
			PsiZoneVppPlayer p = SelectedPlayer();
			if (!p)
			{
				OnMsg("Выберите игрока в списке");
				return true;
			}
			float level = 0;
			if (w == m_BtnLevel)
				level = Num(m_EdLevel, 0);
			ScriptRPC lr = PsiZoneVppData.Command(PsiZoneVppOp.LEVEL);
			lr.Write(p.SteamId);
			lr.Write(level);
			PsiZoneVppData.Send(lr);
			return true;
		}

		// the rest works on the selected zone
		if (w == m_BtnApply || w == m_BtnToggle || w == m_BtnSave || w == m_BtnDelete || w == m_BtnMove)
		{
			PsiZoneVppZone z = Selected();
			if (!z)
			{
				OnMsg("Выберите зону в списке");
				return true;
			}
			if (w == m_BtnApply)
				Apply(z);
			else if (w == m_BtnToggle)
				ZoneOp(PsiZoneVppOp.TOGGLE, z.Id);
			else if (w == m_BtnSave)
				ZoneOp(PsiZoneVppOp.SAVE, z.Id);
			else if (w == m_BtnMove)
				ZoneOp(PsiZoneVppOp.MOVE, z.Id);
			else if (w == m_BtnDelete)
			{
				if (m_DelArm != z.Id)
				{
					m_DelArm = z.Id;
					SetButtonText(m_BtnDelete, "Точно #" + z.Id + "?");
					return true;
				}
				m_DelArm = -1;
				SetButtonText(m_BtnDelete, "Удалить");
				ZoneOp(PsiZoneVppOp.DELETE, z.Id);
				m_SelId = -1;
			}
			return true;
		}
		return false;
	}

	protected void ZoneOp(int op, int id)
	{
		ScriptRPC rpc = PsiZoneVppData.Command(op);
		rpc.Write(id);
		PsiZoneVppData.Send(rpc);
	}

	protected void Apply(PsiZoneVppZone z)
	{
		ScriptRPC rpc = PsiZoneVppData.Command(PsiZoneVppOp.APPLY);
		rpc.Write(z.Id);
		rpc.Write(m_Shape);
		rpc.Write(Num(m_EdRadius, 0));
		rpc.Write(Num(m_EdWidth, 0));
		rpc.Write(Num(m_EdLength, 0));
		rpc.Write(Num(m_EdAngle, z.Angle));
		rpc.Write(Num(m_EdPower, 0));
		rpc.Write(m_Phantoms);
		rpc.Write(m_EdName.GetText().Trim());
		PsiZoneVppData.Send(rpc);
		m_ReloadFields = true;   // the fields take the server's values when they come back
	}

	protected void Create(float ahead)
	{
		string angleText = m_EdAngle.GetText();
		angleText = angleText.Trim();
		bool face = angleText == "";
		ScriptRPC rpc = PsiZoneVppData.Command(PsiZoneVppOp.CREATE);
		rpc.Write(m_Shape);
		rpc.Write(Num(m_EdRadius, 0));
		rpc.Write(Num(m_EdWidth, 0));
		rpc.Write(Num(m_EdLength, 0));
		rpc.Write(Num(m_EdAngle, 0));
		rpc.Write(face);
		rpc.Write(Num(m_EdPower, 1));
		rpc.Write(Num(m_EdMinutes, 0));
		rpc.Write(Num(m_EdGrow, -1));
		rpc.Write(m_Phantoms);
		rpc.Write(false);
		rpc.Write(m_EdName.GetText().Trim());
		rpc.Write(ahead);
		PsiZoneVppData.Send(rpc);
	}
};
