// Psi post effects of the local player. Driven every frame by PsiZone_ClientFx.SetValues():
//  tint   0..1  violet colouring (inside a zone, even when protected)
//  psi    0..1  accumulated level: pulsing chromatic aberration, lens distortion, vignette, blur
//  flash  0..1  a phantom hit: white flash + blur, fades by itself
// Own priority layers (8xx) so nothing vanilla is overwritten.
class PPERequester_PsiZone extends PPERequester_GameplayBase
{
	static const int LAYER = 870;

	protected float m_Tint;
	protected float m_Psi;
	protected float m_Flash;
	protected float m_Time;

	void SetValues(float tint, float psi, float flash, float time)
	{
		m_Tint = Math.Clamp(tint, 0, 1);
		m_Psi = Math.Clamp(psi, 0, 1);
		m_Flash = Math.Clamp(flash, 0, 1);
		m_Time = time;
		Apply();
	}

	protected void Apply()
	{
		// colour: towards violet (the multiplier is 1 - value per channel)
		float r = 1 - 0.30 * m_Tint - 0.15 * m_Psi;
		float g = 1 - 0.45 * m_Tint - 0.30 * m_Psi;
		float b = 1 - 0.05 * m_Tint;
		SetTargetValueColor(PostProcessEffectType.Glow, PPEGlow.PARAM_COLORIZATIONCOLOR, {r, g, b, 0.0}, LAYER, PPOperators.MULTIPLICATIVE);

		// pulse: faster and deeper with the level
		float speed = 1.5 + 4.0 * m_Psi;
		float pulse = 0.5 + 0.5 * Math.Sin(m_Time * speed);
		float ab = (0.05 * m_Tint + 0.6 * m_Psi) * (0.4 + 0.6 * pulse) + 0.8 * m_Flash;
		SetTargetValueFloat(PostProcessEffectType.ChromAber, PPEChromAber.PARAM_POWERX, false, ab, LAYER, PPOperators.ADD);
		SetTargetValueFloat(PostProcessEffectType.ChromAber, PPEChromAber.PARAM_POWERY, false, ab, LAYER, PPOperators.ADD);

		float dist = 0.35 * m_Psi * pulse + 0.25 * m_Flash;
		SetTargetValueFloat(PostProcessEffectType.Distort, PPEDistort.PARAM_DISTORT, false, dist, LAYER, PPOperators.ADD);

		float vig = 0.6 * m_Psi * (0.7 + 0.3 * pulse) + 0.1 * m_Tint;
		SetTargetValueFloat(PostProcessEffectType.Glow, PPEGlow.PARAM_VIGNETTE, false, vig, LAYER, PPOperators.ADD);
		SetTargetValueColor(PostProcessEffectType.Glow, PPEGlow.PARAM_VIGNETTECOLOR, {0.15, 0.0, 0.25, 0.0}, LAYER, PPOperators.SET);

		float blur = 0;
		if (m_Psi > 0.6)
			blur = (m_Psi - 0.6) * 0.5 * pulse;
		blur += 0.6 * m_Flash;
		SetTargetValueFloat(PostProcessEffectType.GaussFilter, PPEGaussFilter.PARAM_INTENSITY, false, blur, LAYER, PPOperators.ADD);

		SetTargetValueFloat(PostProcessEffectType.Glow, PPEGlow.PARAM_OVERLAYFACTOR, false, 0.55 * m_Flash, LAYER, PPOperators.HIGHEST);
		SetTargetValueColor(PostProcessEffectType.Glow, PPEGlow.PARAM_OVERLAYCOLOR, {0.85, 0.8, 1.0, 1.0}, LAYER, PPOperators.SET);
	}

	override protected void OnStop(Param par = null)
	{
		m_Tint = 0;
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
