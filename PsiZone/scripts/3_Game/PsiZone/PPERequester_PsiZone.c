// Psi post effects of the local player. Driven every frame by PsiZone_Client.SetValues():
//  field  0..1  inside a zone: a light breathing of the lens (even when protected)
//  psi    0..1  accumulated level: the ripple grows, pulsing chromatic aberration, lens distortion, blur
//  flash  0..1  a phantom hit: a burst of ripple and blur, fades by itself
// No colour, no vignette, no overlay: the game's own screens (unconsciousness, hits) stay as they are.
// Own priority layer 870.
class PPERequester_PsiZone extends PPERequester_GameplayBase
{
	static const int LAYER = 870;

	protected float m_Field;
	protected float m_Psi;
	protected float m_Flash;
	protected float m_Time;
	protected float m_Yellow;

	// yellow: ZoneTint of the settings (colour inside a zone, scaled by the field)
	void SetValues(float field, float psi, float flash, float time, float yellow = 1)
	{
		m_Yellow = Math.Clamp(yellow, 0, 2);
		m_Field = Math.Clamp(field, 0, 1);
		m_Psi = Math.Clamp(psi, 0, 1);
		m_Flash = Math.Clamp(flash, 0, 1);
		m_Time = time;
		Apply();
	}

	protected void Apply()
	{
		// inside a zone the picture turns yellow (multiplier per channel; blue goes down most).
		// The vignette colour is not touched: the unconscious screen stays the game's own.
		float y = Math.Clamp(m_Field * m_Yellow, 0, 2);
		float r = 1 - 0.02 * y;
		float g = 1 - 0.10 * y;
		float b = 1 - 0.45 * y;
		SetTargetValueColor(PostProcessEffectType.Glow, PPEGlow.PARAM_COLORIZATIONCOLOR, {r, g, b, 0.0}, LAYER, PPOperators.MULTIPLICATIVE);

		// pulse: faster and deeper with the level
		float speed = 1.2 + 3.5 * m_Psi;
		float pulse = 0.5 + 0.5 * Math.Sin(m_Time * speed);

		// no WetDistort: it draws light and dark stripes over the whole screen. The "air" is the lens distortion below.
		// colour fringes, only with the level
		float ab = 0.4 * m_Psi * (0.4 + 0.6 * pulse) + 0.6 * m_Flash;
		SetTargetValueFloat(PostProcessEffectType.ChromAber, PPEChromAber.PARAM_POWERX, false, ab, LAYER, PPOperators.ADD);
		SetTargetValueFloat(PostProcessEffectType.ChromAber, PPEChromAber.PARAM_POWERY, false, ab, LAYER, PPOperators.ADD);

		float dist = 0.03 * m_Field * (0.5 + 0.5 * pulse) + 0.25 * m_Psi * pulse + 0.2 * m_Flash;
		SetTargetValueFloat(PostProcessEffectType.Distort, PPEDistort.PARAM_DISTORT, false, dist, LAYER, PPOperators.ADD);

		float blur = 0;
		if (m_Psi > 0.6)
			blur = (m_Psi - 0.6) * 0.4 * pulse;
		blur += 0.5 * m_Flash;
		SetTargetValueFloat(PostProcessEffectType.GaussFilter, PPEGaussFilter.PARAM_INTENSITY, false, blur, LAYER, PPOperators.ADD);
	}

	override protected void OnStop(Param par = null)
	{
		m_Field = 0;
		m_Psi = 0;
		m_Flash = 0;
		super.OnStop(par);
	}
};

modded class PPERequesterRegistrations
{
	void PPERequesterRegistrations()
	{
		PPERequesterBank.RegisterRequester(PPERequester_PsiZone);
	}
};
