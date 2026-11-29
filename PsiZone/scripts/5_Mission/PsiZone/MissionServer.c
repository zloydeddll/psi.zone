modded class MissionServer
{
	override void OnInit()
	{
		super.OnInit();
		PsiZone_Server.Get().Start();
	}

	override void PlayerDisconnected(PlayerBase player, PlayerIdentity identity, string uid)
	{
		PsiZone_Server.Get().OnPlayerDisconnected(player, uid);
		super.PlayerDisconnected(player, identity, uid);
	}
};
