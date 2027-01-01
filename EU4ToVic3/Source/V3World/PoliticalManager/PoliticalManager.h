#ifndef POLITICAL_MANAGER_H
#define POLITICAL_MANAGER_H
#include "AISecretGoalMapper/AISecretGoalMapper.h"
#include "AIStrategyMapper/AIStrategyMapper.h"
#include "CharacterTraitMapper/CharacterTraitMapper.h"
#include "ColonialTagMapper/ColonialTagMapper.h"
#include "Configuration.h"
#include "CountryTierMapper/CountryTierMapper.h"
#include "DatingData.h"
#include "Diplomacy/Agreement.h"
#include "Diplomacy/PowerBloc.h"
#include "Diplomacy/Treaty.h"
#include "DiplomaticMapper/DiplomaticMapper.h"
#include "IGIdeologiesMapper/IGIdeologiesMapper.h"
#include "IdeaEffectsMapper/IdeaEffectsMapper.h"
#include "LawMapper/LawMapper.h"
#include "Loaders/DefinesLoader/PoliticalDefinesLoader.h"
#include "Loaders/MajorFormablesLoader/MajorFormablesLoader.h"
#include "Loaders/ReleasablesLoader/ReleasablesLoader.h"
#include "Loaders/SubjectTypeLoader/SubjectTypeLoader.h"
#include "Loaders/TreatyArticleLoader/TreatyArticleLoader.h"
#include "Loaders/VanillaCharacterLoader/VanillaCharacterLoader.h"
#include "Loaders/VanillaCountryHistoryLoader/VanillaCountryHistoryLoader.h"
#include "Loaders/VanillaDiplomacyLoader/VanillaDiplomacyLoader.h"
#include "Loaders/VanillaDiplomaticPlayLoader/VanillaDiplomaticPlayLoader.h"
#include "Loaders/VanillaPopulationHistoryLoader/VanillaPopulationHistoryLoader.h"
#include "ModLoader/ModFilesystem.h"
#include "PopulationSetupMapper/PopulationSetupMapper.h"
#include "SecessionNationMapper/SecessionNationMapper.h"
#include "TechSetupMapper/TechSetupMapper.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace EU4
{
class EU4Agreement;
class EU4LocalizationLoader;
class Country;
class CultureLoader;
class ReligionLoader;
} // namespace EU4
namespace mappers
{
class CountryMapper;
class CultureMapper;
class ReligionMapper;
} // namespace mappers
namespace V3
{
struct Demographic;
class Country;
class SubState;
class PopManager;
class ClayManager;
class LocalizationLoader;
class PoliticalManager
{
  public:
	using CulturalSubStates = std::map<std::string, std::vector<std::shared_ptr<SubState>>>; // culture -> substates

	PoliticalManager() = default;

	void initializeVanillaCountries(const commonItems::ModFilesystem& modFS, const commonItems::ModFilesystem& vanillaFS);
	void loadCountryMapper(const std::shared_ptr<mappers::CountryMapper>& theCountryMapper);
	void loadPopulationSetupMapperRules(const std::filesystem::path& filePath);
	void loadIdeaEffectMapperRules(const std::filesystem::path& filePath);
	void loadTechSetupMapperRules(const std::filesystem::path& filePath);
	void loadLawMapperRules(const std::filesystem::path& filePath);
	void loadLawDefinitions(const commonItems::ModFilesystem& modFS);
	void loadDiplomaticMapperRules(const std::filesystem::path& filePath);
	void loadSubjectTypes(const commonItems::ModFilesystem& modFS);
	void loadSubjectTypes(std::istream& theStream);
	void loadTreatyArticles(const commonItems::ModFilesystem& modFS);
	void loadTreatyArticles(std::istream& theStream);
	void loadCharacterTraitMapperRules(const std::filesystem::path& filePath);
	void loadPoliticalDefines(const std::filesystem::path& filePath);
	void loadPoliticalDefines(std::istream& theStream);
	void loadColonialTagMapperRules(const std::filesystem::path& filePath);
	void loadCountryTierMapperRules(const std::filesystem::path& filePath);
	void loadIGIdeologiesMapperRules(const std::filesystem::path& filePath);
	void loadSecessionNationMapperRules(const std::filesystem::path& filePath);
	void loadSecessionNationMapperRules(std::istream& theStream);
	void loadReleasables(const commonItems::ModFilesystem& modFS) { releasablesLoader.loadReleasables(modFS); }
	void loadReleasables(std::istream& theStream) { releasablesLoader.loadReleasables(theStream); }
	void loadMajorFormables(const std::filesystem::path& filePath);
	void loadAIStrategies(const std::filesystem::path& filePath);
	void loadAISecretGoals(const std::filesystem::path& filePath);
	void importEU4Countries(const std::map<std::string, std::shared_ptr<EU4::Country>>& eu4Countries);
	void generateDecentralizedCountries(const ClayManager& clayManager, const PopManager& popManager);
	void convertAllCountries(const ClayManager& clayManager,
		 mappers::CultureMapper& cultureMapper,
		 const mappers::ReligionMapper& religionMapper,
		 const EU4::CultureLoader& cultureLoader,
		 const EU4::ReligionLoader& religionLoader,
		 const LocalizationLoader& v3LocLoader,
		 const EU4::EU4LocalizationLoader& eu4LocLoader,
		 bool downTiers,
		 bool vn = false) const;
	void addCountry(const std::pair<std::string, std::shared_ptr<Country>>& country) { countries.emplace(country); }

	[[nodiscard]] const auto& getCountries() const { return countries; }
	[[nodiscard]] std::shared_ptr<Country> getCountry(const std::string& v3Tag) const;
	[[nodiscard]] int getWorldPopCount() const;
	[[nodiscard]] static int getCountriesPopCount(std::vector<std::shared_ptr<Country>> theCountries);
	[[nodiscard]] bool isTagDecentralized(const std::string& v3Tag) const;
	[[nodiscard]] std::map<std::string, Law> getLawsMap() const { return lawMapper.getLaws(); }
	[[nodiscard]] const auto& getMajorFormables() const { return majorFormablesLoader.getMajorFormables(); }
	// Renamed colonies that keep their names: our tag -> the colonial tag set aside for us, should we break free.
	[[nodiscard]] const auto& getColonialRenames() const { return colonialRenames; }

	void determineAndApplyWesternization(const mappers::CultureMapper& cultureMapper,
		 const mappers::ReligionMapper& religionMapper,
		 Configuration::EUROCENTRISM eurocentrism,
		 Configuration::STARTDATE startDate,
		 const DatingData& datingData);
	void gatherScatteredTribes(const ClayManager& clayManager) const; // once westernization settles who is decentralized
	void limitCountries(const ClayManager& clayManager);
	void setupTech();
	// Vic3 lets a culture secede or be released only as a country definition that names it. A culture with a homeland and no such definition
	// but decentralized ones gets a landless nation. After westernization, which settles who is decentralized.
	void generateSecessionNations(const ClayManager& clayManager,
		 const mappers::CultureMapper& cultureMapper,
		 const LocalizationLoader& v3LocLoader,
		 const std::map<std::string, std::shared_ptr<EU4::Country>>& deadCountries);
	void setupLaws(const mappers::CultureMapper& cultureMapper, const ClayManager& clayManager);
	static void fitLawsToVic3Variants(Country& country, const ClayManager& clayManager);
	static void fitLawsToSubjects(Country& country); // once overlords are known
	void fitLawsToFrontier(Country& country, const ClayManager& clayManager) const;
	void setupInstitutions(const std::shared_ptr<Country>& country) const;
	void convertDiplomacy(const std::vector<EU4::EU4Agreement>& eu4Agreements, const date& conversionDate);
	[[nodiscard]] const auto& getAgreements() const { return agreements; }
	[[nodiscard]] const auto& getTreaties() const { return treaties; }
	void convertRivals();
	void convertTruces(const date& lastEU4Date);
	void convertCharacters(const date& conversionDate,
		 Configuration::STARTDATE startDate,
		 const ClayManager& clayManager,
		 mappers::CultureMapper& cultureMapper,
		 const mappers::ReligionMapper& religionMapper,
		 const EU4::CultureLoader& cultureLoader,
		 const EU4::ReligionLoader& religionLoader);
	void injectDynamicCulturesIntoFormables(mappers::CultureMapper& cultureMapper,
		 const ClayManager& clayManager,
		 const EU4::CultureLoader& cultureLoader,
		 const EU4::ReligionLoader& religionLoader);
	void expandReleasablesFootprint(const ClayManager& clayManager);
	void alterReleasablesReligion();
	void alterMajorFormables();
	void alterIGIdeologies(const mappers::CultureMapper& cultureMapper, const mappers::ReligionMapper& religionMapper, const ClayManager& clayManager);
	void generateAIStrategies(const ClayManager& clayManager);
	void generateAISecretGoals(const ClayManager& clayManager);
	void attemptColonialTagReplacement(const mappers::ColonialRegionMapper& colonialRegionMapper, const ClayManager& clayManager);
	void incorporateStates(const mappers::CultureMapper& cultureMapper, const ClayManager& clayManager);
	void designateTreatyPorts(const ClayManager& clayManager, const date& conversionDate);
	void distributeColonialClaims(const ClayManager& clayManager);
	void createPowerBlocs();
	void createHREPowerBloc(bool HREexists, bool decentralized);
	[[nodiscard]] const auto& getPowerBlocs() const { return powerBlocs; }

	// VN specifics
	void importVNColonialDiplomacy(const ClayManager& clayManager);
	void importVanillaDiplomacy();

  private:
	struct CultureCensus
	{
		std::map<std::string, std::map<std::string, long long>> people;	 // culture -> state -> people
		std::map<std::string, std::map<std::string, long long>> religions; // culture -> religion -> people
		std::map<std::string, long long> stateTotals;							 // state -> people
	};
	[[nodiscard]] static CultureCensus takeCultureCensus(const ClayManager& clayManager);
	[[nodiscard]] std::set<std::string> getCulturesWithNations(const mappers::CultureMapper& cultureMapper) const;
	[[nodiscard]] bool isLandedOrReleasable(const Country& country) const;
	[[nodiscard]] static std::map<std::string, std::vector<std::string>> getHomelandStates(const ClayManager& clayManager);
	[[nodiscard]] static std::shared_ptr<EU4::Country> findDeadNation(const std::string& culture,
		 const std::map<std::string, std::set<std::string>>& cultureRecord,
		 const std::map<std::string, std::shared_ptr<EU4::Country>>& deadCountries);
	[[nodiscard]] std::string getSecessionTag(const std::shared_ptr<EU4::Country>& deadNation) const;
	void foundSecessionNation(const std::string& culture,
		 const std::vector<std::string>& homelandStates,
		 const std::shared_ptr<EU4::Country>& deadNation,
		 const CultureCensus& census,
		 const ClayManager& clayManager,
		 const mappers::CultureMapper& cultureMapper,
		 const LocalizationLoader& v3LocLoader);
	void generateDecentralizedCountry(const std::string& culture, const std::vector<std::shared_ptr<SubState>>& subStates);
	[[nodiscard]] std::map<std::string, std::string> getTribalProvinces() const; // province, decentralized owner
	[[nodiscard]] static std::vector<std::vector<std::shared_ptr<SubState>>> getSeparateLands(const Country& country, const ClayManager& clayManager);
	[[nodiscard]] int mergeNeighboringTribes(int surplus, const ClayManager& clayManager) const;
	static void mergeCountry(Country& follower, const std::shared_ptr<Country>& leader);
	static CulturalSubStates sortSubStatesByCultures(const ClayManager& clayManager, const PopManager& popManager);
	static std::string getDominantDemographic(const std::vector<Demographic>& demographics);
	void grantLawFromGroup(const std::string& lawGroup, const std::shared_ptr<Country>& country) const;
	[[nodiscard]] bool isEU4CountryConvertedAndLanded(const std::string& eu4Tag) const;
	[[nodiscard]] static bool canHoldRivalry(Country& country);
	[[nodiscard]] static bool canHoldSubjectPact(const Country& country);
	[[nodiscard]] bool isVanillaCountryAndLanded(const std::string& tag) const;
	[[nodiscard]] std::vector<std::pair<std::string, std::shared_ptr<Country>>> getReplaceableColonies() const;
	[[nodiscard]] bool isValidForColonialReplacement(const std::string& tag) const;
	[[nodiscard]] bool addTreatyArticle(const Agreement& agreement);
	[[nodiscard]] static bool isTreatyPortSite(const SubState& subState);
	[[nodiscard]] static bool bordersOwnLand(const Country& holder, const SubState& port, const ClayManager& clayManager);
	[[nodiscard]] static std::optional<std::string> pickPortCeder(const Country& holder, const SubState& port);
	void changeTag(const std::string& replacement, const std::string& tag);
	// Who leads whom, and since when, as far as power blocs go.
	struct BlocChains
	{
		std::map<std::string, std::set<std::string>> ownerSubjects;
		std::map<std::string, std::string> subjectOwner;
		std::map<std::string, date> startDates;
	};
	[[nodiscard]] BlocChains collectBlocChains() const;
	[[nodiscard]] static bool isInHRE(const Country& country);
	[[nodiscard]] static std::map<std::string, std::set<std::string>> mergeBlocChains(const BlocChains& chains);
	[[nodiscard]] std::optional<PowerBloc> formPowerBloc(const std::string& overlord, const std::set<std::string>& subjects, const BlocChains& chains) const;
	[[nodiscard]] static std::optional<std::string> pickBlocIdentity(const Country& owner);
	[[nodiscard]] static std::string getBlocPrinciple(const std::string& identity);
	bool leaveIsolationismTogether(Country& owner, const std::set<std::string>& subjects) const;
	[[nodiscard]] static std::string generatePowerBlockSuffix(const std::string& tag, const std::string& identity);

	std::map<std::string, std::shared_ptr<Country>> countries;
	std::vector<Agreement> agreements;
	std::vector<Treaty> treaties;
	std::vector<PowerBloc> powerBlocs;

	std::shared_ptr<mappers::CountryMapper> countryMapper;
	mappers::PopulationSetupMapper populationSetupMapper;
	mappers::IdeaEffectsMapper ideaEffectMapper;
	mappers::TechSetupMapper techSetupMapper;
	mappers::LawMapper lawMapper;
	mappers::DiplomaticMapper diplomaticMapper;
	mappers::CharacterTraitMapper characterTraitMapper;
	PoliticalDefinesLoader politicalDefines;
	mappers::ColonialTagMapper colonialTagMapper;
	mappers::CountryTierMapper countryTierMapper;
	mappers::SecessionNationMapper secessionNationMapper;
	mappers::IGIdeologiesMapper igIdeologiesMapper;
	mappers::AIStrategyMapper aiStrategyMapper;
	mappers::AISecretGoalMapper aiSecretGoalMapper;
	VanillaDiplomacyLoader vanillaDiplomacyLoader;
	VanillaCountryHistoryLoader vanillaCountryHistoryLoader;
	VanillaPopulationHistoryLoader vanillaPopulationHistoryLoader;
	VanillaCharacterLoader vanillaCharacterLoader;
	VanillaDiplomaticPlayLoader vanillaDiplomaticPlayLoader;
	MajorFormablesLoader majorFormablesLoader;
	SubjectTypeLoader subjectTypeLoader;
	TreatyArticleLoader treatyArticleLoader;
	ReleasablesLoader releasablesLoader;

	std::map<std::string, std::string> colonialRenames; // our tag -> reserved colonial tag
};
} // namespace V3
#endif // POLITICAL_MANAGER_H