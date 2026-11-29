// One RPC id for the whole mod; the first int of every message says what it is.
const int PSIZONE_RPC = 0x50535A31;

class PsiZoneMsg
{
	// client -> server
	static const int HELLO = 1;          // the client is ready: send it the config and the zones
	// server -> client
	static const int CONFIG = 10;        // client part of the settings
	static const int ZONES = 11;         // the full list of zones (for the ambience and the fog)
	static const int PHANTOM = 12;       // spawn one phantom for this player only
	static const int PHANTOM_HIT = 13;   // a phantom reached the player: hit effects
	static const int PHANTOMS_CLEAR = 14;// remove every phantom (death, /psi clear)
};

// bits of PlayerBase.m_PsiZoneFlags (synchronised)
class PsiZoneFlag
{
	static const int IN_ZONE = 1;        // inside a zone (protected or not)
	static const int HELMET = 2;         // protection by headgear / mask
	static const int TABLETS = 4;        // protection by the tablets
	static const int DAMAGE = 8;         // the psi level is high enough to hurt
	static const int GAINING = 16;       // the level is growing right now
};

// modifier id of the tablets: the same as in PSY_Emission, so saved characters keep their active tablets
enum PsiZoneModifiers
{
	MDF_PSITABLETS = 9204,
};

class PsiZoneUtil
{
	// a new message with its type already written
	static ScriptRPC Begin(int msg)
	{
		ScriptRPC rpc = new ScriptRPC();
		rpc.Write(msg);
		return rpc;
	}

	// id of a registered particle by its file name, 0 when there is none (no warning in the log)
	static int ParticleId(string name)
	{
		if (name == "" || !ParticleList.m_ParticleNames)
			return 0;
		string key = name;
		key.ToLower();
		int id;
		if (!ParticleList.m_ParticleNames.Find(key, id))
			return 0;
		return id;
	}
};
