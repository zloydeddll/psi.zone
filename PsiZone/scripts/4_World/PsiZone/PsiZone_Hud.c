// The brain icon: fills from the bottom with the psi level, the colour goes violet -> amber -> red,
// beats when the level hurts, flashes on a phantom hit. Under it: the percent and the protection.
class PsiZone_Hud
{
	protected Widget m_Root;
	protected ImageWidget m_Back;
	protected Widget m_Clip;
	protected ImageWidget m_Fill;
	protected ImageWidget m_Outline;
	protected TextWidget m_Value;
	protected TextWidget m_State;
	protected bool m_Ok;
	protected float m_Shown;      // 0..1 fade
	protected float m_Time;
	protected float m_HitFlash;
	protected int m_LastW;
	protected int m_LastH;

	static const string LAYOUT = "PsiZone/gui/layouts/psizone_hud.layout";

	void PsiZone_Hud()
	{
		m_Root = GetGame().GetWorkspace().CreateWidgets(LAYOUT);
		if (!m_Root)
		{
			Print("[PsiZone] !!! HUD layout not found: " + LAYOUT);
			return;
		}
		m_Back = ImageWidget.Cast(m_Root.FindAnyWidget("Back"));
		m_Clip = m_Root.FindAnyWidget("Clip");
		m_Fill = ImageWidget.Cast(m_Root.FindAnyWidget("Fill"));
		m_Outline = ImageWidget.Cast(m_Root.FindAnyWidget("Outline"));
		m_Value = TextWidget.Cast(m_Root.FindAnyWidget("Value"));
		m_State = TextWidget.Cast(m_Root.FindAnyWidget("State"));
		bool a = LoadImage(m_Back, "psi_brain");
		bool b = LoadImage(m_Fill, "psi_brain");
		LoadImage(m_Outline, "psi_brain_outline");
		m_Ok = a && b;
		m_Root.SetSort(900);
		m_Root.Show(false);
	}

	void ~PsiZone_Hud()
	{
		if (m_Root)
			m_Root.Unlink();
	}

	protected bool LoadImage(ImageWidget img, string name)
	{
		if (!img)
			return false;
		array<string> paths = {"PsiZone/data/" + name + "_ca.paa", "PsiZone\\data\\" + name + "_ca.paa", "\\PsiZone\\data\\" + name + "_ca.paa"};
		foreach (string path : paths)
		{
			if (img.LoadImageFile(0, path))
			{
				img.SetImage(0);
				img.Show(true);
				return true;
			}
		}
		Print("[PsiZone] !!! HUD texture not found: " + name + "_ca.paa (convert the PNG, see README)");
		return false;
	}

	void OnHit()
	{
		m_HitFlash = 1;
	}

	protected void Place(PsiZoneSettings s)
	{
		int w, h;
		GetScreenSize(w, h);
		if (w == m_LastW && h == m_LastH)
			return;
		m_LastW = w;
		m_LastH = h;
		float size = h * s.HudSize;
		m_Root.SetPos(w * s.HudX, h * s.HudY);
		m_Root.SetSize(size, size);
	}

	// level 0..100, field 0..1 (zone at the player), flags PsiZoneFlag
	void Update(float dt, float level, float field, int flags, PsiZoneSettings s, bool hidden)
	{
		if (!m_Root)
			return;
		m_Time += dt;

		// only while psi acts: a level above zero or growing right now (a helmet in a zone shows nothing)
		bool want = !hidden && (s.HudAlwaysVisible || level >= 0.5 || (flags & PsiZoneFlag.GAINING) != 0);
		float target = 0;
		if (want)
			target = 1;
		m_Shown = Math.Clamp(m_Shown + (target - m_Shown) * Math.Min(1, dt * 4), 0, 1);
		if (m_Shown < 0.02)
		{
			if (m_Root.IsVisible())
				m_Root.Show(false);
			return;
		}
		if (!m_Root.IsVisible())
		{
			m_LastW = 0;
			m_Root.Show(true);
		}
		Place(s);

		float k = Math.Clamp(level / 100.0, 0, 1);

		// fill: a clip frame anchored at the bottom, the picture inside stays put
		float fill = Math.Max(k, 0.001);
		if (m_Clip && m_Fill)
		{
			m_Clip.SetPos(0, 1 - fill);
			m_Clip.SetSize(1, fill);
			m_Fill.SetPos(0, -(1 - fill) / fill);
			m_Fill.SetSize(1, 1 / fill);
		}

		// colour: violet -> amber (damage starts) -> red
		float dmgStart = s.DamageStartLevel / 100.0;
		float r, g, b;
		if (k < dmgStart)
		{
			float t1 = k / Math.Max(dmgStart, 0.01);
			r = Math.Lerp(0.55, 0.75, t1);
			g = Math.Lerp(0.40, 0.45, t1);
			b = Math.Lerp(1.00, 0.95, t1);
		}
		else
		{
			float t2 = (k - dmgStart) / Math.Max(1 - dmgStart, 0.01);
			r = 1.0;
			g = Math.Lerp(0.65, 0.12, t2);
			b = Math.Lerp(0.20, 0.10, t2);
		}

		// beat when it hurts: faster with the level
		float beat = 0;
		if ((flags & PsiZoneFlag.DAMAGE) != 0)
		{
			float bpm = Math.Lerp(70, 160, k);
			float ph = m_Time * bpm / 60.0;
			ph = ph - Math.Floor(ph);
			beat = Math.Pow(1 - ph, 6);
		}
		m_HitFlash = Math.Max(0, m_HitFlash - dt * 2.5);
		float glow = Math.Max(beat * 0.6, m_HitFlash);
		r = Math.Lerp(r, 1, glow * 0.5);
		g = Math.Lerp(g, 1, glow * 0.5);
		b = Math.Lerp(b, 1, glow * 0.5);

		float alpha = m_Shown;
		if (m_Fill)
			m_Fill.SetColor(ARGBF(alpha, r, g, b));
		if (m_Back)
			m_Back.SetColor(ARGBF(0.55 * alpha, 0.08, 0.07, 0.11));
		if (m_Outline)
		{
			float oa = 0.75 + 0.25 * glow;
			if ((flags & PsiZoneFlag.GAINING) != 0)
				oa = 0.6 + 0.4 * (0.5 + 0.5 * Math.Sin(m_Time * 6));
			m_Outline.SetColor(ARGBF(oa * alpha, Math.Lerp(0.85, r, 0.4), Math.Lerp(0.82, g, 0.4), Math.Lerp(1.0, b, 0.4)));
		}

		// a slight shake of the icon on a hit / at high levels
		float shake = m_HitFlash * 3 + beat * k * 1.5;
		if (shake > 0.05 && m_LastH > 0)
		{
			float size = m_LastH * s.HudSize;
			m_Root.SetPos(m_LastW * s.HudX + Math.RandomFloatInclusive(-shake, shake), m_LastH * s.HudY + Math.RandomFloatInclusive(-shake, shake));
			m_Root.SetSize(size, size);
		}

		if (m_Value)
		{
			m_Value.SetText("ПСИ " + Math.Round(level).ToString() + "%");
			m_Value.SetColor(ARGBF(alpha, Math.Lerp(0.9, r, 0.5), Math.Lerp(0.88, g, 0.5), Math.Lerp(1.0, b, 0.5)));
		}
		if (m_State)
		{
			string st = "";
			if ((flags & PsiZoneFlag.TABLETS) != 0)
				st = "БЛОКАДА";
			else if ((flags & PsiZoneFlag.HELMET) != 0 && (flags & PsiZoneFlag.IN_ZONE) != 0)
				st = "ШЛЕМ";
			else if ((flags & PsiZoneFlag.GAINING) != 0)
				st = "ПСИ-ПОЛЕ";
			m_State.SetText(st);
			m_State.SetColor(ARGBF(alpha * 0.9, 0.55, 0.75, 1.0));
		}
	}

	void Hide()
	{
		if (m_Root)
			m_Root.Show(false);
		m_Shown = 0;
	}
};
