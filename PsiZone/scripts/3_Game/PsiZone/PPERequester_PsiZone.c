// Psi post effects of the local player. Driven every frame by PsiZone_Client.SetValues():
//  field  0..1  inside a zone: a light ripple of the air (even when protected)
//  psi    0..1  accumulated level: the ripple grows, pulsing chromatic aberration, lens distortion, blur
//  flash  0..1  a phantom hit: a burst of ripple and blur, fades by itself
// No colour, no vignette, no overlay: the game's own screens (unconsciousness, hits) stay as they are.
// The ripple is the engine's WetDistort material (waves over the picture). Own priority layer 870.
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

		// ripple: strength of the waves over the whole screen
		float ripple = 0.15 * m_Field + 0.75 * m_Psi * (0.6 + 0.4 * pulse) + 0.8 * m_Flash;
		ripple = Math.Clamp(ripple, 0, 1);
		SetTargetValueFloat(PostProcessEffectType.WetDistort, PPEWetDistort.PARAM_EFFPOWERTOP, false, ripple, LAYER, PPOperators.HIGHEST);
		SetTargetValueFloat(PostProcessEffectType.WetDistort, PPEWetDistort.PARAM_EFFPOWERBOTTOM, false, ripple, LAYER, PPOperators.HIGHEST);
		// wave size: 0.004 (a shimmer) .. 0.016 (the world swims)
		float amp = 0.004 + 0.012 * Math.Max(m_Psi, m_Flash);
		SetTargetValueFloat(PostProcessEffectType.WetDistort, PPEWetDistort.PARAM_WAVEAMPX1, false, amp, LAYER, PPOperators.SET);
		SetTargetValueFloat(PostProcessEffectType.WetDistort, PPEWetDistort.PARAM_WAVEAMPX2, false, amp * 0.8, LAYER, PPOperators.SET);
		SetTargetValueFloat(PostProcessEffectType.WetDistort, PPEWetDistort.PARAM_WAVEAMPY1, false, amp * 1.2, LAYER, PPOperators.SET);
		SetTargetValueFloat(PostProcessEffectType.WetDistort, PPEWetDistort.PARAM_WAVEAMPY2, false, amp, LAYER, PPOperators.SET);
		// slow waves at first, faster with the level
		float wspd = 1.0 + 3.0 * m_Psi;
		SetTargetValueFloat(PostProcessEffectType.WetDistort, PPEWetDistort.PARAM_WAVSPDX1, false, wspd * 1.1, LAYER, PPOperators.SET);
		SetTargetValueFloat(PostProcessEffectType.WetDistort, PPEWetDistort.PARAM_WAVSPDX2, false, wspd, LAYER, PPOperators.SET);
		SetTargetValueFloat(PostProcessEffectType.WetDistort, PPEWetDistort.PARAM_WAVSPDY1, false, wspd * 0.7, LAYER, PPOperators.SET);
		SetTargetValueFloat(PostProcessEffectType.WetDistort, PPEWetDistort.PARAM_WAVSPDY2, false, wspd * 0.5, LAYER, PPOperators.SET);

		// colour fringes, only with the level
		float ab = 0.4 * m_Psi * (0.4 + 0.6 * pulse) + 0.6 * m_Flash;
		SetTargetValueFloat(PostProcessEffectType.ChromAber, PPEChromAber.PARAM_POWERX, false, ab, LAYER, PPOperators.ADD);
		SetTargetValueFloat(PostProcessEffectType.ChromAber, PPEChromAber.PARAM_POWERY, false, ab, LAYER, PPOperators.ADD);

		float dist = 0.25 * m_Psi * pulse + 0.2 * m_Flash;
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
