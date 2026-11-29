modded class MissionGameplay
{
	override void OnUpdate(float timeslice)
	{
		super.OnUpdate(timeslice);

		// the brain hides under menus, the inventory and the map; effects keep running
		bool hidden = GetGame().GetUIManager().GetMenu() != null;
		IngameHud hud = IngameHud.Cast(GetHud());
		if (hud && hud.GetHudVisibility().IsContextFlagActive(IngameHudVisibility.HUD_HIDE_FLAGS))
			hidden = true;
		PsiZone_Client.Get().Update(timeslice, hidden);
	}

	override void OnMissionFinish()
	{
		PsiZone_Client.Destroy();
		super.OnMissionFinish();
	}
};
