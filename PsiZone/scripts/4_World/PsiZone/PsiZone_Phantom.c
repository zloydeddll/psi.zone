// A phantom: a local (not networked) model that only the affected player sees.
// The server says where it starts (angle + distance around the player) and how long it runs; the client moves it
// in the player's frame, so it reaches him exactly when the server applies the hit, even if he runs away.
// Movement is done by the script (no AI on a local model): fast glide, flickering, a leap at the end.
class PsiZone_Phantom
{
	int m_Id;
	Object m_Body;
	Particle m_Particle;
	EffectSound m_Rush;

	protected float m_Angle;
	protected float m_Dist;
	protected float m_Travel;
	protected float m_T;
	protected float m_Flicker;
	protected bool m_Visible = true;
	protected bool m_Done;
	protected float m_Sway;

	static const float LEAP_DIST = 4.0;
	static const float LEAP_HEIGHT = 1.4;

	void PsiZone_Phantom(int id, string model, string particle, float angle, float dist, float travel, PlayerBase player)
	{
		m_Id = id;
		m_Angle = angle;
		m_Dist = dist;
		m_Travel = Math.Max(0.5, travel);
		m_Sway = Math.RandomFloatInclusive(-1, 1);

		vector pos = PositionAt(0, player);
		if (model != "")
			m_Body = GetGame().CreateObjectEx(model, pos, ECE_LOCAL | ECE_NOLIFETIME | ECE_KEEPHEIGHT);
		if (m_Body)
			FaceTo(player.GetPosition());

		int pid = PsiZoneUtil.ParticleId(particle);
		if (pid > 0)
		{
			if (m_Body)
				m_Particle = ParticleManager.GetInstance().PlayOnObject(pid, m_Body, "0 1 0");
			else
				m_Particle = ParticleManager.GetInstance().PlayInWorld(pid, pos);
		}

		// a real infected scream from the game
		if (m_Body)
			m_Rush = SEffectManager.PlaySoundOnObject("ZmbM_Normal_CallToArmsShort_Soundset", m_Body);
		else
			m_Rush = SEffectManager.PlaySound("ZmbM_Normal_CallToArmsShort_Soundset", pos);
		if (m_Rush)
			m_Rush.SetSoundAutodestroy(true);
	}

	void ~PsiZone_Phantom()
	{
		Destroy();
	}

	bool IsDone()
	{
		return m_Done;
	}

	// k: 0 at the start, 1 at the player
	protected vector PositionAt(float k, PlayerBase player)
	{
		vector pp = player.GetPosition();
		float rest = m_Dist * (1 - k);
		// a slight curve so they do not come in a dead straight line
		float a = m_Angle + m_Sway * 0.6 * Math.Sin(k * Math.PI);
		vector pos = Vector(pp[0] + Math.Cos(a) * rest, 0, pp[2] + Math.Sin(a) * rest);

		float ground = GetGame().SurfaceY(pos[0], pos[2]);
		// near the player follow his height (stairs, floors)
		float blend = Math.Clamp((k - 0.6) / 0.4, 0, 1);
		float y = Math.Lerp(ground, pp[1], blend);

		// the leap
		if (rest < LEAP_DIST)
		{
			float l = 1 - rest / LEAP_DIST;
			y += Math.Sin(l * Math.PI) * LEAP_HEIGHT;
		}
		pos[1] = y;
		return pos;
	}

	protected void FaceTo(vector target)
	{
		if (!m_Body)
			return;
		vector dir = target - m_Body.GetPosition();
		dir[1] = 0;
		if (dir.Length() < 0.01)
			return;
		m_Body.SetDirection(dir.Normalized());
	}

	void Update(float dt, PlayerBase player)
	{
		if (m_Done || !player)
			return;
		m_T += dt;
		float k = m_T / m_Travel;
		if (k >= 1)
		{
			// the server sends PHANTOM_HIT about now; if it is late, vanish anyway
			if (m_T > m_Travel + 2.0)
				Destroy();
			k = 1;
		}

		vector pos = PositionAt(k, player);
		if (m_Body)
		{
			m_Body.SetPosition(pos);
			FaceTo(player.GetPosition());

			// flicker: mostly visible, more solid when close
			m_Flicker -= dt;
			if (m_Flicker <= 0)
			{
				float solid = Math.Lerp(0.55, 0.9, k);
				bool vis = Math.RandomFloat01() < solid;
				if (vis != m_Visible)
				{
					m_Visible = vis;
					EntityAI e = EntityAI.Cast(m_Body);
					if (e)
						e.SetInvisible(!vis);
				}
				m_Flicker = Math.RandomFloatInclusive(0.04, 0.22);
			}
		}
		else if (m_Particle)
		{
			m_Particle.SetPosition(pos);
		}
	}

	void Destroy()
	{
		if (m_Done)
			return;
		m_Done = true;
		if (m_Particle)
		{
			m_Particle.Stop();
			m_Particle = null;
		}
		if (m_Rush)
		{
			m_Rush.SoundStop();
			m_Rush = null;
		}
		if (m_Body)
		{
			GetGame().ObjectDelete(m_Body);
			m_Body = null;
		}
	}
};
