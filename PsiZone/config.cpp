class CfgPatches
{
	class PsiZone
	{
		units[] = {"psi_helmet", "PSITablets", "PsiPhantom_Mummy", "PsiPhantom_Zombie", "PsiPhantom_Zombie_Black", "PsiPhantom_Zombie_Green", "PsiPhantom_Zombie_Red"};
		weapons[] = {};
		requiredVersion = 0.1;
		// VPPAdminTools is a hard dependency: chat commands /psi and their permissions
		requiredAddons[] = {"DZ_Data", "DZ_Scripts", "DZ_Characters_Headgear", "DZ_Characters_Zombies", "DZ_Gear_Medical", "DZ_Sounds_Effects", "DZM_VPPAdminToolsScripts"};
	};
};

class CfgMods
{
	class PsiZone
	{
		dir = "PsiZone";
		name = "PsiZone";
		credits = "Helmet model, textures and ambient sound: PSY_Emission (Steam Workshop, modification allowed by the author)";
		author = "";
		authorID = "0";
		version = "1.0.0";
		extra = 0;
		type = "mod";
		hideName = 1;
		hidePicture = 1;
		picture = "";
		action = "";
		dependencies[] = {"Game", "World", "Mission"};
		// other mods check #ifdef PSIZONE (the zones list) and PSIZONE_EDIT (changing zones, PsiZoneApi.SetZone...)
		defines[] = {"PSIZONE", "PSIZONE_EDIT"};

		class defs
		{
			class gameScriptModule
			{
				value = "";
				files[] = {"PsiZone/scripts/3_Game"};
			};
			class worldScriptModule
			{
				value = "";
				files[] = {"PsiZone/scripts/4_World"};
			};
			class missionScriptModule
			{
				value = "";
				files[] = {"PsiZone/scripts/5_Mission"};
			};
		};
	};
};

class CfgVehicles
{
	class Clothing;
	class PainkillerTablets;
	class ZmbM_HermitSkinny_Beige;
	class ZmbM_HermitSkinny_Black;
	class ZmbM_HermitSkinny_Green;
	class ZmbM_HermitSkinny_Red;
	class ZmbM_Mummy;

	// Phantom infected: a vanilla body with the PsiPhantom_Zombie script (one script class per class
	// name). Spawned only by PsiZone for one victim; scope 1 keeps them out of the economy.
	// the default phantom (settings PhantomZombies)
	class PsiPhantom_Mummy: ZmbM_Mummy
	{
		scope = 1;
		displayName = "Фантом";
	};
	class PsiPhantom_Zombie: ZmbM_HermitSkinny_Beige
	{
		scope = 1;
		displayName = "Фантом";
	};
	class PsiPhantom_Zombie_Black: ZmbM_HermitSkinny_Black
	{
		scope = 1;
		displayName = "Фантом";
	};
	class PsiPhantom_Zombie_Green: ZmbM_HermitSkinny_Green
	{
		scope = 1;
		displayName = "Фантом";
	};
	class PsiPhantom_Zombie_Red: ZmbM_HermitSkinny_Red
	{
		scope = 1;
		displayName = "Фантом";
	};

	// The class names are kept from PSY_Emission, so existing types.xml / trader entries keep working.
	class psi_helmet: Clothing
	{
		scope = 2;
		displayName = "Пси-шлем";
		descriptionShort = "Опытный образец, собранный учёными для защиты от пси-излучения. Пока шлем цел, пси-поле не накапливается.";
		model = "\PsiZone\data\psi_helmet_g.p3d";
		inventorySlot[] = {"Headgear"};
		simulation = "clothing";
		itemInfo[] = {"Clothing", "Headgear"};
		itemSize[] = {4, 3};
		weight = 1300;
		hiddenSelections[] = {"camoGround", "camoMale", "camoFemale"};
		hiddenSelectionsTextures[] = {"PsiZone\data\psi_helmet_co.paa", "PsiZone\data\psi_helmet_co.paa", "PsiZone\data\psi_helmet_co.paa"};
		class ClothingTypes
		{
			male = "\PsiZone\data\psi_helmet.p3d";
			female = "\PsiZone\data\psi_helmet.p3d";
		};
		class DamageSystem
		{
			class GlobalHealth
			{
				class Health
				{
					hitpoints = 300;
					healthLevels[] =
					{
						{1.0, {"PsiZone\data\psihelmet.rvmat"}},
						{0.7, {"PsiZone\data\psihelmet.rvmat"}},
						{0.5, {"PsiZone\data\psihelmet_damage.rvmat"}},
						{0.3, {"PsiZone\data\psihelmet_damage.rvmat"}},
						{0.0, {"PsiZone\data\psihelmet_destruct.rvmat"}}
					};
				};
			};
		};
	};

	class PSITablets: PainkillerTablets
	{
		scope = 2;
		displayName = "Пси-блокада";
		descriptionShort = "Экспериментальный препарат. На время действия полностью блокирует пси-излучение и ускоряет выведение накопленного пси-воздействия.";
		model = "\dz\gear\medical\painkillers2.p3d";
		hiddenSelections[] = {"zbytek"};
		hiddenSelectionsTextures[] = {"PsiZone\data\psiblock_co.paa"};
		hiddenSelectionsMaterials[] = {"DZ\gear\medical\data\painkiller2.rvmat"};
		itemSize[] = {1, 2};
		canBeSplit = 1;
		varQuantityInit = 12;
		varQuantityMin = 0;
		varQuantityMax = 12;
		varQuantityDestroyOnMin = 1;
		weight = 20;
		weightPerQuantityUnit = 2;
		stackedUnit = "pills";
		quantityBar = 0;
	};
};

class CfgSoundShaders
{
	class PsiZone_Shader_Base
	{
		range = 50;
		volume = 1;
	};
	class PsiZone_Ambient_Shader: PsiZone_Shader_Base
	{
		samples[] = {{"PsiZone\data\sounds\psi_ambient", 1}};
		volume = 0.6;
	};
	class PsiZone_Heartbeat_Shader: PsiZone_Shader_Base
	{
		samples[] = {{"PsiZone\data\sounds\psi_heartbeat", 1}};
		volume = 0.9;
	};
};

// Whispers, the phantom's voice and the hit come from the game itself
// (SpookyArea_Whispering_SoundSet, the infected's own sounds, the player's hit reaction).
class CfgSoundSets
{
	// the same base as PSY_Emission used for its ambient sound
	class baseCharacter_SoundSet;

	// heard only by the affected player: started on his own client
	class PsiZone_Ambient_SoundSet: baseCharacter_SoundSet
	{
		soundShaders[] = {"PsiZone_Ambient_Shader"};
	};
	class PsiZone_Heartbeat_SoundSet: baseCharacter_SoundSet
	{
		soundShaders[] = {"PsiZone_Heartbeat_Shader"};
	};
};
