// The «Psi Zones» button of the VPPAdminTools panel (the way VPP's own Example.c shows). The button and
// the window need the VPP permission "MenuPsiZones" (it appears in the Permission Editor).
modded class VPPAdminHud
{
	override void DefineButtons()
	{
		super.DefineButtons();
		// the brain of the HUD (PsiZone/data/psi_brain_ca.paa, white: VPP tints it like its own icons)
		InsertButton("MenuPsiZones", "Psi Zones", "PsiZone/data/psi_brain_ca.paa", "Пси-зоны: карта, список, создание, правка, уровень пси игроков");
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
	protected MapWidget m_Map;
	protected EditBoxWidget m_EdX;
	protected EditBoxWidget m_EdZ;
	protected ButtonWidget m_BtnCreatePoint;
	protected bool m_HasPoint;           // a point picked on the map
	protected vector m_Point;
	protected int m_FitId = -1;          // zone the map was centred on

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
		// one cursor bar and one measuring text shared by all the text fields of the window
		if (m_Content)
		{
			Widget sharedCaret = GetGame().GetWorkspace().CreateWidgets(DIR + "psivpp_caret.layout", m_Content);
			TextWidget sharedMeasure = TextWidget.Cast(GetGame().GetWorkspace().CreateWidgets(DIR + "psivpp_measure.layout", m_Content));
			PsiVppTextBox.SetShared(sharedCaret, sharedMeasure);
		}

		// left: zones and players
		MkLabel("Зоны", 0.0, 0.0, 0.3, 0.04);
		m_ZoneList = MkList(0.0, 0.045, 0.3, 0.48);
		MkLabel("Игроки: уровень пси", 0.0, 0.54, 0.3, 0.04);
		m_PlayerList = MkList(0.0, 0.585, 0.3, 0.3);
		m_EdLevel = MkEdit(0.0, 0.905, 0.06, 0.055);
		m_BtnLevel = MkButton("Выставить %", 0.065, 0.905, 0.085, 0.055);
		m_BtnClear = MkButton("Сбросить", 0.155, 0.905, 0.07, 0.055);
		m_BtnClearAll = MkButton("Всем 0", 0.23, 0.905, 0.07, 0.055);

		// middle: the map (double click = the point for «Центр в точку» / «Создать в точке»)
		Box(0.31, 0.0, 0.315, 0.92);
		m_Map = MapWidget.Cast(Make("psivpp_map.layout", 0.31, 0.0, 0.315, 0.92));
		if (m_Map)
		{
			PlayerBase me = PlayerBase.Cast(GetGame().GetPlayer());
			m_Map.SetScale(0.35);
			if (me)
				m_Map.SetMapPos(me.GetPosition());
		}
		m_Status = TextWidget.Cast(Make("psivpp_label.layout", 0.31, 0.93, 0.315, 0.06));
		if (m_Status)
		{
			m_Status.SetColor(ARGB(255, 233, 163, 61));
			m_Status.SetText("Двойной клик по карте ставит точку центра");
		}

		// right: the fields of a zone
		float lx = 0.635;
		float ix = 0.765;
		float iw = 0.235;
		float lw = 0.13;
		float h = 0.048;
		MkLabel("Имя", lx, 0.045, lw, h);
		m_EdName = MkLongEdit(ix, 0.045, iw, h);
		MkLabel("Форма", lx, 0.103, lw, h);
		m_BtnShape = MkButton("", ix, 0.103, iw, h);
		MkLabel("Радиус, м", lx, 0.161, lw, h);
		m_EdRadius = MkEdit(ix, 0.161, iw, h);
		MkLabel("Ширина × длина", lx, 0.219, lw, h);
		m_EdWidth = MkEdit(ix, 0.219, 0.114, h);
		m_EdLength = MkEdit(ix + 0.121, 0.219, 0.114, h);
		MkLabel("Угол, ° (пусто = взгляд)", lx, 0.277, lw, h);
		m_EdAngle = MkEdit(ix, 0.277, iw, h);
		MkLabel("Сила поля", lx, 0.335, lw, h);
		m_EdPower = MkEdit(ix, 0.335, iw, h);
		MkLabel("Время, мин (0 = всегда)", lx, 0.393, lw, h);
		m_EdMinutes = MkEdit(ix, 0.393, iw, h);
		MkLabel("Рост, сек", lx, 0.451, lw, h);
		m_EdGrow = MkEdit(ix, 0.451, iw, h);
		MkLabel("Фантомы", lx, 0.509, lw, h);
		m_BtnPhantoms = MkButton("", ix, 0.509, iw, h);
		MkLabel("Центр X / Z", lx, 0.567, lw, h);
		m_EdX = MkEdit(ix, 0.567, 0.114, h);
		m_EdZ = MkEdit(ix + 0.121, 0.567, 0.114, h);

		float bw = 0.18;
		float bx = lx + bw + 0.005;
		m_BtnApply = MkButton("Применить", lx, 0.635, bw, 0.052);
		m_BtnToggle = MkButton("Выключить", bx, 0.635, bw, 0.052);
		m_BtnSave = MkButton("Сохранить", lx, 0.693, bw, 0.052);
		m_BtnDelete = MkButton("Удалить", bx, 0.693, bw, 0.052);
		m_BtnMove = MkButton("Центр ко мне", lx, 0.751, bw, 0.052);
		m_BtnRefresh = MkButton("Обновить", bx, 0.751, bw, 0.052);
		m_BtnCreateHere = MkButton("Создать здесь", lx, 0.825, bw, 0.052);
		m_BtnCreateAhead = MkButton("Создать впереди", bx, 0.825, bw, 0.052);
		MkLabel("Впереди на, м", lx, 0.883, lw, h);
		m_EdAhead = MkEdit(ix, 0.883, iw, h);
		m_BtnCreatePoint = MkButton("Создать в точке X / Z", lx, 0.941, bw * 2 + 0.005, 0.052);

		SetFields(null);
		m_Init = true;
	}

	// ---------------------------------------------------------------- widget helpers

	// a thin rim behind a map: ONE panel a little bigger than the block (the engine caps how many widgets all
	// mods together may create, a 5-widget frame per block ate that up)
	protected void Box(float x, float y, float w, float h)
	{
		if (!m_Content)
			return;
		Widget b = GetGame().GetWorkspace().CreateWidgets(DIR + "psivpp_box.layout", m_Content);
		if (!b)
			return;
		b.SetPos(x - 0.002, y - 0.003);
		b.SetSize(w + 0.004, h + 0.006);
	}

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

	// fields for long text: the text is broken into lines inside the box, the mouse wheel scrolls it
	protected ref array<ref PsiVppTextBox> m_Boxes = new array<ref PsiVppTextBox>();

	protected EditBoxWidget MkLongEdit(float x, float y, float w, float h)
	{
		Widget root = Make("psivpp_tbox.layout", x, y, w, h);
		if (!root)
			return MkEdit(x, y, w, h);
		PsiVppTextBox box = new PsiVppTextBox(root);
		if (!box.m_Input)
			return null;
		m_Boxes.Insert(box);
		return box.m_Input;
	}

	override bool OnMouseWheel(Widget w, int x, int y, int wheel)
	{
		foreach (PsiVppTextBox box : m_Boxes)
		{
			if (!box.Owns(w))
				continue;
			if (wheel > 0)
				box.Scroll(-1);
			else
				box.Scroll(1);
			return true;
		}
		return super.OnMouseWheel(w, x, y, wheel);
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

	protected float EditedNumber(EditBoxWidget input, float original, float unchanged)
	{
		if (input.GetText().Trim() == original.ToString())
			return unchanged;
		return Num(input, unchanged);
	}

	// ---------------------------------------------------------------- data

	override void ShowSubMenu()
	{
		super.ShowSubMenu();
		m_RefreshIn = 0;
	}


	// ---- moving the window by its header (own dragging: the engine's drag left a ghost of the header)
	protected bool m_WinDrag;
	protected bool m_WinMouseWas;
	protected int m_WinDragX;
	protected int m_WinDragY;
	protected float m_WinStartX;
	protected float m_WinStartY;

	protected void UpdateWindowDrag()
	{
		if (!M_SUB_WIDGET || !m_TitlePanel)
			return;
		bool down = (GetMouseState(MouseState.LEFT) & MB_PRESSED_MASK) != 0;
		int mx;
		int my;
		GetMousePos(mx, my);
		if (down && !m_WinMouseWas)
		{
			float hx;
			float hy;
			float hw;
			float hh;
			m_TitlePanel.GetScreenPos(hx, hy);
			m_TitlePanel.GetScreenSize(hw, hh);
			// the close button at the right end is not a handle
			if (mx >= hx && mx <= hx + hw - 40 && my >= hy && my <= hy + hh)
			{
				m_WinDrag = true;
				m_WinDragX = mx;
				m_WinDragY = my;
				M_SUB_WIDGET.GetPos(m_WinStartX, m_WinStartY);
			}
		}
		if (!down)
			m_WinDrag = false;
		if (m_WinDrag)
			M_SUB_WIDGET.SetPos(m_WinStartX + mx - m_WinDragX, m_WinStartY + my - m_WinDragY);
		m_WinMouseWas = down;
	}

	override void OnUpdate(float timeslice)
	{
		super.OnUpdate(timeslice);
		if (!m_Init || !IsSubMenuVisible())
			return;
		UpdateWindowDrag();
		foreach (PsiVppTextBox syncBox : m_Boxes)
			syncBox.Sync();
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
			RedrawMap();
		}
	}

	protected void OnData()
	{
		if (!m_Init)
			return;
		FillZones();
		FillPlayers();
		RedrawMap();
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
				row += " | не сохранена: «Сохранить»";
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
			m_EdRadius.SetText(z.Radius.ToString());
			m_EdWidth.SetText(z.Width.ToString());
			m_EdLength.SetText(z.Length.ToString());
			m_EdAngle.SetText(z.Angle.ToString());
			m_EdPower.SetText(z.Strength.ToString());
			m_EdX.SetText(Math.Round(z.X).ToString());
			m_EdZ.SetText(Math.Round(z.Z).ToString());
			m_HasPoint = false;
			m_Phantoms = z.Phantoms;
			if (z.Id != m_FitId)
			{
				m_FitId = z.Id;
				FitZone(z);
			}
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
			if (!m_HasPoint)
			{
				m_EdX.SetText("");
				m_EdZ.SetText("");
			}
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
		RedrawMap();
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
		if (w == m_BtnCreateHere || w == m_BtnCreateAhead || w == m_BtnCreatePoint)
		{
			if (w == m_BtnCreatePoint && !PointFromFields())
			{
				OnMsg("Впишите X и Z или дважды щёлкните по карте");
				return true;
			}
			float ahead = 0;
			if (w == m_BtnCreateAhead)
				ahead = Num(m_EdAhead, 50);
			Create(ahead, w == m_BtnCreatePoint);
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
		rpc.Write(EditedNumber(m_EdRadius, z.Radius, 0));
		rpc.Write(EditedNumber(m_EdWidth, z.Width, 0));
		rpc.Write(EditedNumber(m_EdLength, z.Length, 0));
		rpc.Write(EditedNumber(m_EdAngle, z.Angle, z.Angle));
		rpc.Write(EditedNumber(m_EdPower, z.Strength, 0));
		rpc.Write(m_Phantoms);
		rpc.Write(m_EdName.GetText().Trim());
		// the centre: from the X / Z fields (a map double click fills them)
		bool hasPos = PointFromFields();
		rpc.Write(hasPos);
		rpc.Write(m_Point[0]);
		rpc.Write(m_Point[2]);
		PsiZoneVppData.Send(rpc);
		m_ReloadFields = true;   // the fields take the server's values when they come back
	}

	protected void Create(float ahead, bool atPoint)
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
		rpc.Write(atPoint);
		rpc.Write(m_Point[0]);
		rpc.Write(m_Point[2]);
		PsiZoneVppData.Send(rpc);
	}

	// ---------------------------------------------------------------- map

	// X / Z fields -> m_Point; false when they are empty
	protected bool PointFromFields()
	{
		string xs = m_EdX.GetText();
		string zs = m_EdZ.GetText();
		xs = xs.Trim();
		zs = zs.Trim();
		if (xs == "" || zs == "")
			return false;
		m_Point = Vector(Num(m_EdX, 0), 0, Num(m_EdZ, 0));
		return true;
	}

	override bool OnDoubleClick(Widget w, int x, int y, int button)
	{
		if (button == MouseState.LEFT && m_Map && w == m_Map)
		{
			int mx, my;
			GetMousePos(mx, my);
			m_Point = m_Map.ScreenToMap(Vector(mx, my, 0));
			m_HasPoint = true;
			m_EdX.SetText(Math.Round(m_Point[0]).ToString());
			m_EdZ.SetText(Math.Round(m_Point[2]).ToString());
			OnMsg("Точка X " + Math.Round(m_Point[0]) + ", Z " + Math.Round(m_Point[2]) + ": «Применить» перенесёт центр выбранной зоны, «Создать в точке» создаст новую");
			RedrawMap();
			return true;
		}
		return super.OnDoubleClick(w, x, y, button);
	}

	override void HideBrokenWidgets(bool state)
	{
		if (m_Map)
			m_Map.Show(!state);
	}

	protected void FitZone(PsiZoneVppZone z)
	{
		if (!m_Map || !z)
			return;
		float size = z.Radius * 2.6;
		m_Map.SetScale(Math.Clamp(size * 1.6 / 15360.0, 0.03, 1.0));
		m_Map.SetMapPos(Vector(z.X, 0, z.Z));
	}

	// outline points of a zone (the inverse of PsiZoneShape's rotation)
	protected void Outline(PsiZoneVppZone z, int n, array<vector> pts)
	{
		float a = z.Angle * Math.DEG2RAD;
		float ca = Math.Cos(a);
		float sa = Math.Sin(a);
		for (int k = 0; k < n; k++)
		{
			float t = k;
			t = t / n;
			float lx;
			float lz;
			if (z.ZoneShape == PsiZoneShape.RECT)
			{
				float hw = z.Width * 0.5;
				float hl = z.Length * 0.5;
				float d = t * 2 * (z.Width + z.Length);
				if (d < z.Width)
				{
					lx = -hw + d;
					lz = hl;
				}
				else if (d < z.Width + z.Length)
				{
					lx = hw;
					lz = hl - (d - z.Width);
				}
				else if (d < 2 * z.Width + z.Length)
				{
					lx = hw - (d - z.Width - z.Length);
					lz = -hl;
				}
				else
				{
					lx = -hw;
					lz = -hl + (d - 2 * z.Width - z.Length);
				}
			}
			else if (z.ZoneShape == PsiZoneShape.OVAL)
			{
				lx = Math.Cos(Math.PI2 * t) * z.Width * 0.5;
				lz = Math.Sin(Math.PI2 * t) * z.Length * 0.5;
			}
			else
			{
				pts.Insert(Vector(z.X + Math.Cos(Math.PI2 * t) * z.Radius, 0, z.Z + Math.Sin(Math.PI2 * t) * z.Radius));
				continue;
			}
			pts.Insert(Vector(z.X + lx * ca + lz * sa, 0, z.Z - lx * sa + lz * ca));
		}
	}

	protected void RedrawMap()
	{
		if (!m_Map)
			return;
		m_Map.ClearUserMarks();
		string dot = "\\PsiZone\\data\\psi_dot_ca.paa";
		string centre = "\\PsiZone\\data\\psi_center_ca.paa";
		PsiZoneVppZone sel = Selected();
		foreach (PsiZoneVppZone z : PsiZoneVppData.s_Zones)
		{
			int color = ARGB(255, 190, 160, 255);
			if (!z.Enabled)
				color = ARGB(255, 130, 130, 140);
			else if (z.Temporary)
				color = ARGB(255, 240, 160, 70);
			if (sel && sel != z)
				color = (color & 0x00FFFFFF) | 0x90000000;
			int n = Math.Clamp(Math.Round(z.Radius / 8), 24, 80);
			array<vector> ring = new array<vector>();
			Outline(z, n, ring);
			foreach (vector rp : ring)
				m_Map.AddUserMark(rp, "", color, dot);
			m_Map.AddUserMark(Vector(z.X, 0, z.Z), "#" + z.Id + " " + z.Name, color, centre);
		}
		if (m_HasPoint)
			m_Map.AddUserMark(m_Point, "точка", ARGB(255, 80, 230, 120), centre);
		PlayerBase me = PlayerBase.Cast(GetGame().GetPlayer());
		if (me)
			m_Map.AddUserMark(me.GetPosition(), "Я", ARGB(255, 255, 255, 255), "\\DZ\\gear\\navigation\\data\\map_viewpoint_ca.paa");
	}
};
