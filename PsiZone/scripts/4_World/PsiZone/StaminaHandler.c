// Psi shrinks the maximum of the stamina (server side; the cap is synchronised to the client by vanilla).
modded class StaminaHandler
{
	protected float m_PsiZoneCapFactor = 1;

	// 1 = no psi, 0.25 = a quarter of the normal maximum
	void PsiZone_SetCapFactor(float factor)
	{
		factor = Math.Clamp(factor, 0.05, 1);
		if (Math.AbsFloat(factor - m_PsiZoneCapFactor) < 0.02 && !(factor == 1 && m_PsiZoneCapFactor != 1))
			return;
		m_PsiZoneCapFactor = factor;
		// vanilla recalculates the cap (and clamps the stamina, syncs it) on the next update
		m_ForceLoadRecheck = true;
	}

	override void RecalculateStaminaCap()
	{
		super.RecalculateStaminaCap();
		if (m_PsiZoneCapFactor < 1)
		{
			m_StaminaCap = Math.Max(m_StaminaCap * m_PsiZoneCapFactor, 5);
			m_StaminaCapSynced = m_StaminaCap;
		}
	}
};
