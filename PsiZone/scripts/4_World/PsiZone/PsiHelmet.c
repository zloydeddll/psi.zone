// The psi helmet runs on a 9V battery (config: attachments BatteryD + EnergyManager). It switches itself on
// while it is worn on the head and off when taken off; the server lets it protect only while it works
// (PsiZoneSettings.GearNeedsPower). A battery put in while the helmet is worn starts it again.
class psi_helmet extends Clothing
{
	protected bool PsiWorn()
	{
		PlayerBase player = PlayerBase.Cast(GetHierarchyParent());
		return player && player.FindAttachmentBySlotName("Headgear") == this;
	}

	protected void PsiUpdatePower()
	{
		if (!GetGame().IsServer() || !GetCompEM())
			return;
		if (PsiWorn())
		{
			if (!GetCompEM().IsSwitchedOn() && GetCompEM().CanSwitchOn())
				GetCompEM().SwitchOn();
		}
		else if (GetCompEM().IsSwitchedOn())
		{
			GetCompEM().SwitchOff();
		}
	}

	override void OnWasAttached(EntityAI parent, int slot_id)
	{
		super.OnWasAttached(parent, slot_id);
		PsiUpdatePower();
	}

	override void OnWasDetached(EntityAI parent, int slot_id)
	{
		super.OnWasDetached(parent, slot_id);
		if (GetGame().IsServer() && GetCompEM() && GetCompEM().IsSwitchedOn())
			GetCompEM().SwitchOff();
	}

	override void EEItemAttached(EntityAI item, string slot_name)
	{
		super.EEItemAttached(item, slot_name);
		PsiUpdatePower();
	}

	// after a restart the worn helmet is loaded with its battery: switch it on again
	override void EEInit()
	{
		super.EEInit();
		if (GetGame().IsServer())
			GetGame().GetCallQueue(CALL_CATEGORY_SYSTEM).CallLater(PsiUpdatePower, 2000, false);
	}
};
