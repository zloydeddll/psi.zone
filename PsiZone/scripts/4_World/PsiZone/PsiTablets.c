class PSITablets: PainkillerTablets
{
	override void OnConsume(float amount, PlayerBase consumer)
	{
		// no painkiller effect: the modifier is restarted, which resets its timer
		ModifiersManager mm = consumer.GetModifiersManager();
		if (!mm)
			return;
		if (mm.IsModifierActive(PsiZoneModifiers.MDF_PSITABLETS))
			mm.DeactivateModifier(PsiZoneModifiers.MDF_PSITABLETS);
		mm.ActivateModifier(PsiZoneModifiers.MDF_PSITABLETS);
		PsiZone_Server.Get().OnTabletsTaken(consumer);
	}
};

class PsiTablets_Mdfr: ModifierBase
{
	override void Init()
	{
		m_TrackActivatedTime = true;
		m_IsPersistent = true;
		m_ID = PsiZoneModifiers.MDF_PSITABLETS;
		m_TickIntervalInactive = DEFAULT_TICK_TIME_INACTIVE;
		m_TickIntervalActive = DEFAULT_TICK_TIME_ACTIVE;
	}

	protected float Duration()
	{
		return PsiZoneSettings.Get().TabletsDuration;
	}

	override bool ActivateCondition(PlayerBase player)
	{
		return false;
	}

	override void OnReconnect(PlayerBase player)
	{
		OnActivate(player);
	}

	override string GetDebugText()
	{
		return (Duration() - GetAttachedTime()).ToString();
	}

	override void OnActivate(PlayerBase player)
	{
		if (player.GetNotifiersManager())
			player.GetNotifiersManager().ActivateByType(eNotifiers.NTF_PILLS);
	}

	override void OnDeactivate(PlayerBase player)
	{
		if (player.GetNotifiersManager())
			player.GetNotifiersManager().DeactivateByType(eNotifiers.NTF_PILLS);
	}

	override bool DeactivateCondition(PlayerBase player)
	{
		return GetAttachedTime() >= Duration();
	}
};

modded class ModifiersManager
{
	override void Init()
	{
		super.Init();
		AddModifier(new PsiTablets_Mdfr);
	}
};

modded class ModItemRegisterCallbacks
{
	override void RegisterOneHanded(DayZPlayerType pType, DayzPlayerItemBehaviorCfg pBehavior)
	{
		super.RegisterOneHanded(pType, pBehavior);
		pType.AddItemInHandsProfileIK("PSITablets", "dz/anims/workspaces/player/player_main/props/player_main_1h_tablets.asi", pBehavior, "dz/anims/anm/player/ik/gear/painkillers2.anm");
	}
};
