#ifndef V3_WORLD_H
#define V3_WORLD_H
#include "ClayManager/ClayManager.h"
#include "Configuration.h"
#include "CountryMapper/CountryMapper.h"
#include "CultureMapper/CultureMapper.h"
#include "EconomyManager/EconomyManager.h"
#include "FlagCrafter/FlagCrafter.h"
#include "Loaders/DefinesLoader/Vic3DefinesLoader.h"
#include "Loaders/LocLoader/LocalizationLoader.h"
#include "MilitaryManager/MilitaryManager.h"
#include "NamedColors/NamedColors.h"
#include "PoliticalManager/PoliticalManager.h"
#include "PopManager/PopManager.h"
#include "ProvinceMapper/ProvinceMapper.h"
#include "ReligionMapper/ReligionMapper.h"
#include "UnitTypeMapper/UnitTypeMapper.h"

namespace EU4
{
class World;
}

namespace V3
{
class World
{
  public:
	World(const Configuration& configuration, const EU4::World& sourceWorld);

	[[nodiscard]] const auto& getClayManager() const { return clayManager; }
	[[nodiscard]] const auto& getPoliticalManager() const { return politicalManager; }
	[[nodiscard]] const auto& getCultureMapper() const { return cultureMapper; }
	[[nodiscard]] const auto& getReligionMapper() const { return religionMapper; }
	[[nodiscard]] const auto& getDatingData() const { return datingData; }
	[[nodiscard]] const auto& getVanillaLocalizations() const { return vanillaLocalizationLoader; }
	[[nodiscard]] const auto& getMilitaryManager() const { return militaryManager; }

  private:
	void primeLaFabricaDeColor(const Configuration& configuration);

	std::filesystem::path V3Path;
	Configuration::ConfigBlock configBlock;
	DatingData datingData;

	ClayManager clayManager;
	PoliticalManager politicalManager;
	PopManager popManager;
	EconomyManager economyManager;
	MilitaryManager militaryManager;
	LocalizationLoader localizationLoader;
	LocalizationLoader vanillaLocalizationLoader;
	Vic3DefinesLoader definesLoader;

	mappers::ProvinceMapper provinceMapper;
	mappers::ReligionMapper religionMapper;
	mappers::CultureMapper cultureMapper;
	mappers::NamedColors namedColors;
	mappers::UnitTypeMapper unitTypeMapper;
	std::shared_ptr<mappers::CountryMapper> countryMapper;
	std::shared_ptr<helpers::LocKeyRegistry> locKeyRegistry = std::make_shared<helpers::LocKeyRegistry>();
	FlagCrafter flagCrafter;
};

} // namespace V3

#endif // V3_WORLD_H
