#include "ClayManager/ClayManager.h"
#include "ClayManager/State/Province.h"
#include "ClayManager/State/State.h"
#include "ClayManager/State/SubState.h"
#include "CountryManager/EU4Country.h"
#include "CountryMapper/CountryMapper.h"
#include "CultureLoader/CultureLoader.h"
#include "CultureMapper/CultureMapper.h"
#include "EconomyManager/EconomyManager.h"
#include "Loaders/SuperRegionLoader/V3Region.h"
#include "Loaders/SuperRegionLoader/V3SuperRegion.h"
#include "Loaders/VanillaBuildingLoader/VanillaBuildingLoader.h"
#include "MilitaryManager/MilitaryManager.h"
#include "PoliticalManager/Country/Country.h"
#include "PopManager/PopManager.h"
#include "ProvinceManager/ProvinceManager.h"
#include "ProvinceMapper/ProvinceMapper.h"
#include "ReligionLoader/ReligionLoader.h"
#include "ReligionMapper/ReligionMapper.h"
#include "UnitTypeMapper/UnitTypeMapper.h"
#include "gtest/gtest.h"
#include <algorithm>
#include <gmock/gmock-matchers.h>
#include <set>


namespace
{
const auto modFS = commonItems::ModFilesystem("TestFiles/vic3installation/game", {});
const auto eu4FS = commonItems::ModFilesystem("TestFiles/eu4installation", {Mod("Some mod", "TestFiles/mod/themod")});

std::tuple<V3::ClayManager, V3::PoliticalManager> prepManagers()
{
	EU4::DefaultMapParser defaults;
	defaults.loadDefaultMap(eu4FS);
	EU4::DefinitionScraper definitions;
	definitions.loadDefinitions(eu4FS);
	EU4::RegionManager regionManager;
	regionManager.loadRegions(eu4FS);

	std::stringstream provinceStream;
	provinceStream << "-1={}\n";																																		// sea, no ownership
	provinceStream << "-2={ owner = TA2 base_tax=10 base_production=10 base_manpower=10 culture = culture1 religion = catholic }\n"; // substate TA-2&3
	provinceStream << "-3={ owner = TA3 base_tax=1 base_production=1 base_manpower=1 culture = culture2 religion = protestant }\n";	// substate TA-2&3
	provinceStream << "-4={}\n";																																		// irrelevant
	provinceStream << "-5={}\n";																																		// irrelevant
	provinceStream << "-6={}\n";																																		// irrelevant
	provinceStream << "-7={}\n";																																		// irrelevant
	provinceStream << "-8={}\n";																																		// irrelevant
	provinceStream << "-9={ owner = TA9 base_tax=1 base_production=1 base_manpower=1 culture = culture3 religion = anglican }\n";		// substate TA-9
	provinceStream << "-10={}\n";																																		// irrelevant
	EU4::ProvinceManager provinceManager;
	provinceManager.loadProvinces(provinceStream);
	provinceManager.loadDefaultMapParser(defaults);
	provinceManager.loadDefinitionScraper(definitions);
	provinceManager.classifyProvinces(regionManager);
	provinceManager.buildProvinceWeights(regionManager);
	provinceManager.buildPopRatios({}, false);

	mappers::ProvinceMapper provinceMapper;
	provinceMapper.loadProvinceMappings("TestFiles/configurables/province_mappings_chunks.txt");

	V3::ClayManager clayManager;
	clayManager.initializeVanillaStates(modFS);
	clayManager.loadTerrainsIntoProvinces(modFS);
	clayManager.initializeSuperRegions(modFS);
	clayManager.loadStatesIntoSuperRegions();

	clayManager.generateChunks(provinceMapper, provinceManager);

	std::stringstream countryStream;
	const auto ta2 = std::make_shared<EU4::Country>("TA2", countryStream);
	const auto ta3 = std::make_shared<EU4::Country>("TA3", countryStream);
	const auto ta9 = std::make_shared<EU4::Country>("TA9", countryStream);
	const std::map<std::string, std::shared_ptr<EU4::Country>> countries = {{"TA2", ta2}, {"TA3", ta3}, {"TA9", ta9}};
	clayManager.unDisputeChunkOwnership(countries);
	clayManager.splitChunksIntoSubStates();

	auto countryMapper = std::make_shared<mappers::CountryMapper>();
	countryMapper->loadMappingRules("TestFiles/configurables/country_mappings.txt");
	V3::PoliticalManager politicalManager;
	politicalManager.loadCountryMapper(countryMapper);
	politicalManager.importEU4Countries(countries);
	clayManager.assignSubStateOwnership(politicalManager.getCountries(), *countryMapper);

	return {clayManager, politicalManager};
}

V3::PoliticalManager prepWorld()
{
	EU4::ReligionLoader religionLoader;
	religionLoader.loadReligions(eu4FS);
	EU4::CultureLoader cultureLoader;
	cultureLoader.loadCultures(eu4FS);

	auto [clayManager, politicalManager] = prepManagers();
	mappers::ReligionMapper relMapper;
	relMapper.loadMappingRules("TestFiles/configurables/religion_map.txt");
	relMapper.expandReligionMappings(religionLoader.getAllReligions());

	mappers::CultureMapper culMapper;
	culMapper.loadMappingRules("TestFiles/configurables/culture_map.txt");
	culMapper.expandCulturalMappings(clayManager, cultureLoader, religionLoader);

	V3::PopManager popManager;
	popManager.initializeVanillaPops(modFS, 1.0);
	popManager.initializeDWPops(modFS, 1.0);
	popManager.convertDemographics(clayManager, culMapper, relMapper, cultureLoader, religionLoader);
	clayManager.shoveRemainingProvincesIntoSubStates();
	politicalManager.generateDecentralizedCountries(clayManager, popManager);

	popManager.generatePops(clayManager, 1.0);

	return politicalManager;
}

} // namespace

TEST(V3World_EconomyManagerTests, EconomyManagerStoresOnlyCentralizedStates)
{
	V3::EconomyManager econManager;

	auto politicalManager = prepWorld();

	EXPECT_EQ(0, econManager.getCentralizedCountries().size());
	EXPECT_EQ(5, politicalManager.getCountries().size());

	econManager.loadCentralizedStates(politicalManager.getCountries());

	EXPECT_EQ(2, econManager.getCentralizedCountries().size());
	EXPECT_EQ("GA2", econManager.getCentralizedCountries()[0]->getTag());
	EXPECT_EQ("GA9", econManager.getCentralizedCountries()[1]->getTag());
}

TEST(V3World_EconomyManagerTests, GlobalCPScalesByPopulation)
{
	auto politicalManager = prepWorld();

	V3::EconomyManager econManager;
	econManager.loadCentralizedStates(politicalManager.getCountries());
	econManager.loadMappersAndConfigs(modFS, "TestFiles");

	EXPECT_EQ(5500, politicalManager.getWorldPopCount());
	EXPECT_EQ(4600, V3::PoliticalManager::getCountriesPopCount(econManager.getCentralizedCountries()));

	std::stringstream log;
	std::streambuf* cout_buffer = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());

	econManager.assignCountryCPBudgets(Configuration::ECONOMY::Test, Configuration::STARTDATE::Vanilla, DatingData(), politicalManager);

	std::cout.rdbuf(cout_buffer);

	EXPECT_THAT(log.str(), testing::HasSubstr(R"([INFO] <> The world is 84% Centralized by population. Adjusting global CP values by: -14%)"));
	EXPECT_THAT(log.str(), testing::HasSubstr(R"([INFO] <> The world has 1245324 CP to spend on industry.)"));
}

TEST(V3World_EconomyManagerTests, GlobalCPFactorsCompound)
{
	auto politicalManager = prepWorld();

	V3::EconomyManager econManager;
	econManager.loadCentralizedStates(politicalManager.getCountries());
	econManager.loadMappersAndConfigs(modFS, "TestFiles");

	DatingData dateData;
	dateData.lastEU4Date = date("1650.1.1");

	std::stringstream log;
	std::streambuf* cout_buffer = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());

	econManager.assignCountryCPBudgets(Configuration::ECONOMY::Test, Configuration::STARTDATE::Dynamic, dateData, politicalManager);

	std::cout.rdbuf(cout_buffer);

	// A 1650 start keeps about 31% of the CP, an 84% centralized world about 86% of that. Together that's 27% of 1451750.
	// Added up instead (1 - 0.69 - 0.14) it would be 17%, and for a 1521 save next to nothing.
	EXPECT_THAT(log.str(), testing::HasSubstr(R"([INFO] Altering global industry by -69% due to start date of 1650.1.1.)"));
	EXPECT_THAT(log.str(), testing::HasSubstr(R"([INFO] <> The world is 84% Centralized by population. Adjusting global CP values by: -14%)"));
	EXPECT_THAT(log.str(), testing::HasSubstr(R"([INFO] <> The world has 391948 CP to spend on industry.)"));
}

TEST(V3World_EconomyManagerTests, GlobalCPScalesByCivLevelOfPeopleNotCountries)
{
	auto politicalManager = prepWorld();
	V3::EconomyManager econManager;
	econManager.loadCentralizedStates(politicalManager.getCountries());
	econManager.loadMappersAndConfigs(modFS, "TestFiles");
	const auto& countries = econManager.getCentralizedCountries();
	ASSERT_EQ(2, countries.size());
	ASSERT_NE(countries[0]->getPopCount(), countries[1]->getPopCount());

	const auto civilize = [&](const std::shared_ptr<V3::Country>& civilized) {
		for (const auto& country: countries)
		{
			auto data = country->getProcessedData();
			data.civLevel = country == civilized ? 100 : 0;
			country->setProcessedData(data);
		}
		std::stringstream log;
		std::streambuf* cout_buffer = std::cout.rdbuf();
		std::cout.rdbuf(log.rdbuf());
		econManager.assignCountryCPBudgets(Configuration::ECONOMY::CivLevel, Configuration::STARTDATE::Vanilla, DatingData(), politicalManager);
		std::cout.rdbuf(cout_buffer);
		return log.str();
	};
	const auto expectedLog = [&](const std::shared_ptr<V3::Country>& civilized) {
		const double share = static_cast<double>(civilized->getPopCount()) / V3::PoliticalManager::getCountriesPopCount(countries);
		std::stringstream expected;
		expected << std::fixed << std::setprecision(0) << "The world is " << share * 100 / 80 * 100 << "% industrial";
		return expected.str();
	};

	EXPECT_THAT(civilize(countries[0]), testing::HasSubstr(expectedLog(countries[0])));
	EXPECT_THAT(civilize(countries[1]), testing::HasSubstr(expectedLog(countries[1])));
}

TEST(V3World_EconomyManagerTests, BetterTechBuildsMoreIndustry)
{
	auto politicalManager = prepWorld();
	V3::EconomyManager econManager;
	econManager.loadCentralizedStates(politicalManager.getCountries());
	econManager.loadMappersAndConfigs(modFS, "TestFiles");
	const auto& country = econManager.getCentralizedCountries().front();

	const auto weightAtPercentile = [&](const double percentile) {
		country->setProductionTechPercentile(percentile);
		econManager.assignCountryCPBudgets(Configuration::ECONOMY::DevPopVanilla, Configuration::STARTDATE::Vanilla, DatingData(), politicalManager);
		return country->getIndustryWeight();
	};
	const auto bestWeight = weightAtPercentile(100);

	ASSERT_GT(bestWeight, 0);
	EXPECT_NEAR(bestWeight * 0.7 / 1.2, weightAtPercentile(50), 0.0001);
	EXPECT_NEAR(bestWeight / 6, weightAtPercentile(0), 0.0001);
}

namespace
{
// The PMs a building of a country with these techs and laws ends up with.
std::set<std::string> pickPMs(const std::string& buildingName,
	 const std::set<std::string>& PMGroups,
	 const std::set<std::string>& techs,
	 const std::set<std::string>& laws)
{
	const auto subState = std::make_shared<V3::SubState>(std::make_shared<V3::State>(), V3::ProvinceMap{});
	subState->addPop(V3::Pop("culture1", "catholic", "peasants", 1000));
	const auto building = std::make_shared<V3::Building>();
	building->setName(buildingName);
	building->setPMGroups(PMGroups);
	building->setLevel(1);
	subState->addBuilding(building);

	const auto country = std::make_shared<V3::Country>();
	std::stringstream input;
	country->setSourceCountry(std::make_shared<EU4::Country>("AAA", input));
	country->addSubState(subState);
	V3::ProcessedData data;
	data.techs = techs;
	data.laws = laws;
	country->setProcessedData(data);

	V3::EconomyManager economyManager;
	economyManager.loadMappersAndConfigs(modFS, "TestFiles");
	economyManager.loadCentralizedStates({{"AAA", country}});
	economyManager.setPMs();
	return building->getPMs();
}
} // namespace

TEST(V3World_EconomyManagerTests, GroupsWithoutRulesRunTheMostBasicLegalPM)
{
	const std::set<std::string> PMGroups = {"pmg_base_building_logging_camp", "pmg_equipment", "pmg_ownership_capital_building_logging_camp"};
	const std::set<std::string> techs = {"steelworking", "steam_donkey", "mutual_funds"}; // could run steam donkeys. Doesn't, no rule says so.

	EXPECT_THAT(pickPMs("building_logging_camp", PMGroups, techs, {"law_traditionalism"}),
		 testing::UnorderedElementsAre("pm_saw_mills", "pm_no_equipment", "pm_merchant_guilds_building_logging_camp"));
	EXPECT_THAT(pickPMs("building_logging_camp", PMGroups, techs, {"law_command_economy"}),
		 testing::UnorderedElementsAre("pm_saw_mills", "pm_no_equipment", "pm_government_run_building_logging_camp"));
}

TEST(V3World_EconomyManagerTests, AdministrationsRunTheBestPMUpToTheCapInPMRules)
{
	const auto pickAdministrationPMs = [](const std::set<std::string>& techs) {
		return pickPMs("building_government_administration", {"pmg_base_building_government_administration"}, techs, {});
	};

	EXPECT_THAT(pickAdministrationPMs({}), testing::ElementsAre("pm_simple_organization"));
	EXPECT_THAT(pickAdministrationPMs({"centralization"}), testing::ElementsAre("pm_horizontal_drawer_cabinets"));
	// These could run vertical filing cabinets, but the rules stop them at horizontal drawers.
	EXPECT_THAT(pickAdministrationPMs({"centralization", "central_archives"}), testing::ElementsAre("pm_horizontal_drawer_cabinets"));
}

namespace
{
std::shared_ptr<V3::SubState> makeSubStateWithMine(const std::string& stateName, const int mineLevels)
{
	const auto state = std::make_shared<V3::State>();
	state->setStateName(stateName);
	const auto subState = std::make_shared<V3::SubState>(state, V3::ProvinceMap{});
	subState->addPop(V3::Pop("culture1", "catholic", "peasants", 1000));
	const auto mine = std::make_shared<V3::Building>();
	mine->setName("building_iron_mine");
	mine->setLevel(mineLevels);
	subState->addBuilding(mine);
	return subState;
}

// Shareholders that share type, owner and state are one investor written out more than once.
int countRepeatedInvestors(const V3::Building& building)
{
	std::set<std::tuple<std::string, std::string, std::string>> investors;
	int repeated = 0;
	for (const auto& shareholder: building.getShareholders())
		if (!investors.emplace(shareholder.type, shareholder.tag, shareholder.state).second)
			++repeated;
	return repeated;
}

int countLevels(const V3::Building& building)
{
	int levels = 0;
	for (const auto& shareholder: building.getShareholders())
		levels += shareholder.level;
	return levels;
}
} // namespace

TEST(V3World_EconomyManagerTests, CapitalInvestorsInTheCapitalAreOneInvestor)
{
	// Iron mines are partly owned by financial districts, and 10% of those sit in the capital (TestFiles ownership.txt).
	// 44 levels give the financial districts 12, enough to send one to the capital.
	const auto capital = makeSubStateWithMine("STATE_CAPITAL", 44);
	const auto province = makeSubStateWithMine("STATE_PROVINCE", 44);

	std::stringstream countryStream;
	const auto country = std::make_shared<V3::Country>();
	country->setTag("TAG");
	country->setSourceCountry(std::make_shared<EU4::Country>("TAG", countryStream));
	V3::ProcessedData data;
	data.type = "recognized";
	data.capitalStateName = "STATE_CAPITAL";
	country->setProcessedData(data);
	for (const auto& subState: {capital, province})
	{
		country->addSubState(subState);
		subState->setOwner(country);
	}
	const std::map<std::string, std::shared_ptr<V3::Country>> countries{{"TAG", country}};

	V3::EconomyManager econManager;
	econManager.loadCentralizedStates(countries);
	econManager.loadMappersAndConfigs(modFS, "TestFiles");
	econManager.investCapital(countries);

	// The mine in the capital has no one to send to the capital: each investor shows up once, and all of them own a share in the capital.
	const auto& capitalMine = *capital->getBuildings()[0];
	EXPECT_EQ(0, countRepeatedInvestors(capitalMine));
	EXPECT_EQ(44, countLevels(capitalMine));
	for (const auto& shareholder: capitalMine.getShareholders())
		EXPECT_EQ("STATE_CAPITAL", shareholder.state);

	// Elsewhere a financial district still sends a share to the capital.
	const auto& provinceMine = *province->getBuildings()[0];
	EXPECT_EQ(0, countRepeatedInvestors(provinceMine));
	EXPECT_EQ(44, countLevels(provinceMine));
	EXPECT_TRUE(std::ranges::any_of(provinceMine.getShareholders(), [](const V3::Shareholders& shareholder) {
		return shareholder.type == "building_financial_district" && shareholder.state == "STATE_CAPITAL";
	}));
}

namespace
{
// Iron mines are partly owned by financial districts where there are capitalists to run them (TestFiles ownership.txt).
bool financialDistrictsOwnMinesIn(const std::string& countryType)
{
	const auto subState = makeSubStateWithMine("STATE_CAPITAL", 44);
	std::stringstream countryStream;
	const auto country = std::make_shared<V3::Country>();
	country->setTag("TAG");
	country->setSourceCountry(std::make_shared<EU4::Country>("TAG", countryStream));
	V3::ProcessedData data;
	data.type = countryType;
	data.capitalStateName = "STATE_CAPITAL";
	country->setProcessedData(data);
	country->addSubState(subState);
	subState->setOwner(country);
	const std::map<std::string, std::shared_ptr<V3::Country>> countries{{"TAG", country}};

	V3::EconomyManager econManager;
	econManager.loadCentralizedStates(countries);
	econManager.loadMappersAndConfigs(modFS, "TestFiles");
	econManager.investCapital(countries);

	return std::ranges::any_of(subState->getBuildings()[0]->getShareholders(), [](const V3::Shareholders& shareholder) {
		return shareholder.type == "building_financial_district";
	});
}
} // namespace

TEST(V3World_EconomyManagerTests, ColoniesAndCompaniesHaveCapitalists)
{
	EXPECT_TRUE(financialDistrictsOwnMinesIn("recognized"));
	EXPECT_TRUE(financialDistrictsOwnMinesIn("colonial"));
	EXPECT_TRUE(financialDistrictsOwnMinesIn("company"));
}

TEST(V3World_EconomyManagerTests, UnrecognizedCountriesHaveNoCapitalists)
{
	EXPECT_FALSE(financialDistrictsOwnMinesIn("unrecognized"));
}

namespace
{
const auto supplyChainFS = commonItems::ModFilesystem("TestFiles/supply_chain/game", {});

std::shared_ptr<V3::SubState> makeSubState(const std::string& stateName, const int pops, const bool coastal, const bool incorporated)
{
	const auto state = std::make_shared<V3::State>();
	std::stringstream stateStream;
	stateStream << "= { provinces = { \"x000001\" } subsistence_building = building_subsistence_farm }";
	state->loadState(stateStream);
	state->setStateName(stateName);
	const auto shore = std::make_shared<V3::Province>();
	if (coastal)
		shore->setCoastal();
	const auto subState = std::make_shared<V3::SubState>(state, V3::ProvinceMap{{"x000001", shore}});
	subState->setIncorporated(incorporated);
	subState->addPop(V3::Pop("culture1", "catholic", "peasants", pops));
	return subState;
}

std::shared_ptr<V3::Country> makeCountry(const std::vector<std::shared_ptr<V3::SubState>>& subStates)
{
	std::stringstream countryStream;
	const auto country = std::make_shared<V3::Country>();
	country->setTag("TAG");
	country->setSourceCountry(std::make_shared<EU4::Country>("TAG", countryStream));
	for (const auto& subState: subStates)
	{
		country->addSubState(subState);
		subState->setOwner(country);
	}
	return country;
}

int countLevels(const V3::SubState& subState, const std::string& buildingName)
{
	int levels = 0;
	for (const auto& building: subState.getBuildings())
		if (building->getName() == buildingName)
			levels += building->getLevel();
	return levels;
}

// A state with room for 10 buildings that would rather have nothing but vineyards.
std::shared_ptr<V3::SubState> buildEconomy(const int administrations, const commonItems::ModFilesystem& gameFS = supplyChainFS)
{
	const auto subState = makeSubState("STATE_TEST", 100000, false, true);
	subState->setCPBudget(1000);
	subState->setOriginalCPBudget(1000);
	const auto country = makeCountry({subState});
	country->setCPBudget(1000);

	if (administrations > 0)
	{
		const auto administration = std::make_shared<V3::Building>();
		administration->setName("building_government_administration");
		administration->setPMGroups({"pmg_base_building_government_administration"});
		std::stringstream input;
		input << "= { building_group = bg_government }";
		administration->loadBuilding(input, {});
		administration->setLevel(administrations);
		subState->addBuilding(administration);
	}

	V3::EconomyManager econManager;
	econManager.loadMappersAndConfigs(gameFS, "TestFiles/supply_chain");
	econManager.loadCentralizedStates({{"TAG", country}});
	econManager.balanceNationalBudgets();
	econManager.buildBuildings({}, {}, {}, V3::Vic3DefinesLoader());
	return subState;
}
} // namespace

TEST(V3World_EconomyManagerTests, SuppliersDownTheChainAreBuiltFirst)
{
	// 8 administrations want some 86 paper (they enjoy an economy of scale), 2 mills make 80, and those want 60 wood from 2 logging camps.
	const auto subState = buildEconomy(8);

	EXPECT_EQ(2, countLevels(*subState, "building_paper_mill"));
	EXPECT_EQ(2, countLevels(*subState, "building_logging_camp"));
	EXPECT_EQ(6, countLevels(*subState, "building_vineyard"));
}

TEST(V3World_EconomyManagerTests, SuppliersNobodyNeedsAreNotBuilt)
{
	const auto subState = buildEconomy(0);

	EXPECT_EQ(0, countLevels(*subState, "building_paper_mill"));
	EXPECT_EQ(0, countLevels(*subState, "building_logging_camp"));
	EXPECT_EQ(10, countLevels(*subState, "building_vineyard"));
}

TEST(V3World_EconomyManagerTests, PeopleAreFedBeforeAnythingElseIsBuilt)
{
	// The same state, but its people eat. Wharves make a bit more food than wheat farms, and once there's plenty of fish people want bread too.
	const commonItems::ModFilesystem foodFS("TestFiles/supply_chain/game", {{"Food", "TestFiles/food_supply/"}});
	const auto subState = buildEconomy(0, foodFS);

	EXPECT_EQ(5, countLevels(*subState, "building_fishing_wharf"));
	EXPECT_EQ(4, countLevels(*subState, "building_wheat_farm"));
	EXPECT_EQ(1, countLevels(*subState, "building_vineyard"));
}

TEST(V3World_EconomyManagerTests, NavalAdministrationsCrewTheFleet)
{
	const auto inland = makeSubState("STATE_INLAND", 900000, false, true);
	const auto bigPort = makeSubState("STATE_BIG_PORT", 300000, true, true);
	const auto smallPort = makeSubState("STATE_SMALL_PORT", 100000, true, true);
	const auto colony = makeSubState("STATE_COLONY", 900000, true, false);
	const auto country = makeCountry({inland, bigPort, smallPort, colony});

	std::stringstream shipTypes;
	shipTypes << "ship_type_frigate = { modifier = { ship_crew_max_add = 500 } }\n";
	mappers::UnitTypeMapper unitTypeMapper;
	unitTypeMapper.loadVic3UnitTypes(shipTypes);
	V3::MilitaryFormation fleet;
	fleet.fleet = true;
	fleet.ships = {{"ship_type_frigate", 6}};

	V3::EconomyManager econManager;
	econManager.loadMappersAndConfigs(supplyChainFS, "TestFiles/supply_chain");
	econManager.loadCentralizedStates({{"TAG", country}});
	econManager.establishNavalAdministrations({{"TAG", {fleet}}}, unitTypeMapper);

	// 3000 sailors and a quarter in reserve are 4 levels, shared by the population of incorporated coasts.
	EXPECT_EQ(0, countLevels(*inland, "building_naval_administration"));
	EXPECT_EQ(3, countLevels(*bigPort, "building_naval_administration"));
	EXPECT_EQ(1, countLevels(*smallPort, "building_naval_administration"));
	EXPECT_EQ(0, countLevels(*colony, "building_naval_administration"));
	EXPECT_TRUE(country->getProcessedData().techs.contains("admiralty"));
}

TEST(V3World_EconomyManagerTests, CountriesWithoutShipsNeedNoNavalAdministrations)
{
	const auto port = makeSubState("STATE_PORT", 300000, true, true);
	const auto country = makeCountry({port});

	V3::EconomyManager econManager;
	econManager.loadMappersAndConfigs(supplyChainFS, "TestFiles/supply_chain");
	econManager.loadCentralizedStates({{"TAG", country}});
	econManager.establishNavalAdministrations({{"TAG", {V3::MilitaryFormation{}}}}, mappers::UnitTypeMapper());

	EXPECT_EQ(0, countLevels(*port, "building_naval_administration"));
}

namespace
{
std::shared_ptr<V3::SubState> makeInvestedSubState(const std::string& stateName, const double investment, const int population = 10000000)
{
	const auto subState = makeSubState(stateName, population, false, true);
	subState->getHomeState()->addSubState(subState);
	subState->setWeight(10);
	V3::SourceProvinceData sourceProvince;
	sourceProvince.investedWeight = investment;
	subState->setSourceProvinceData({{sourceProvince, 1.0}});
	return subState;
}

std::shared_ptr<V3::SuperRegion> makeSuperRegion(const std::vector<std::shared_ptr<V3::SubState>>& subStates)
{
	std::stringstream regionStream;
	std::map<std::string, std::shared_ptr<V3::State>> states;
	regionStream << "region_test = { states = { ";
	for (const auto& subState: subStates)
	{
		regionStream << subState->getHomeStateName() << " ";
		states.emplace(subState->getHomeStateName(), subState->getHomeState());
	}
	regionStream << "} }";
	const auto superRegion = std::make_shared<V3::SuperRegion>();
	superRegion->initializeSuperRegion(regionStream);
	superRegion->getRegions().at("region_test")->replaceStates(states);

	return superRegion;
}

// Only some of our states have vineyards (100 CP a level) in vanilla.
void assignRegionalBudgets(const std::shared_ptr<V3::Country>& country,
	 const std::map<std::string, std::shared_ptr<V3::SuperRegion>>& superRegions,
	 const std::map<std::string, int>& vanillaVineyards,
	 const Configuration::ECONOMY economy)
{
	std::stringstream buildingStream;
	buildingStream << "BUILDINGS = {\n";
	for (const auto& [stateName, level]: vanillaVineyards)
		buildingStream << "s:" << stateName << " = { region_state:ABC = { create_building = { building = building_vineyard level = " << level << " } } }\n";
	buildingStream << "}";
	V3::VanillaBuildingLoader vanillaBuildings;
	vanillaBuildings.loadVanillaBuildings(buildingStream);

	V3::EconomyManager econManager;
	econManager.loadMappersAndConfigs(supplyChainFS, "TestFiles/supply_chain");
	econManager.loadCentralizedStates({{"TAG", country}});
	econManager.loadVanillaIndustry(vanillaBuildings);
	econManager.assignRegionalCPBudgets(economy, Configuration::STARTDATE::Vanilla, DatingData(), superRegions);
}

// All our states share a superregion.
void assignRegionalBudgets(const std::vector<std::shared_ptr<V3::SubState>>& subStates,
	 const std::map<std::string, int>& vanillaVineyards,
	 const Configuration::ECONOMY economy)
{
	assignRegionalBudgets(subStates.front()->getOwner(), {{"test_strategic_regions", makeSuperRegion(subStates)}}, vanillaVineyards, economy);
}
} // namespace

TEST(V3World_EconomyManagerTests, VanillaEconomyIgnoresInvestment)
{
	const auto developed = makeInvestedSubState("STATE_DEVELOPED", 90);
	const auto neglected = makeInvestedSubState("STATE_NEGLECTED", 0);
	const auto country = makeCountry({developed, neglected});
	assignRegionalBudgets({developed, neglected}, {{"STATE_DEVELOPED", 20}, {"STATE_NEGLECTED", 30}}, Configuration::ECONOMY::Vanilla);

	EXPECT_EQ(2000, developed->getCPBudget());
	EXPECT_EQ(3000, neglected->getCPBudget());
	EXPECT_EQ(5000, country->getCPBudget());
}

TEST(V3World_EconomyManagerTests, DevPushMovesIndustryToDevelopedStates)
{
	const auto developed = makeInvestedSubState("STATE_DEVELOPED", 90);
	const auto average = makeInvestedSubState("STATE_AVERAGE", 30);
	const auto poor = makeInvestedSubState("STATE_POOR", 10);
	const auto country = makeCountry({developed, average, poor});
	assignRegionalBudgets({developed, average, poor}, {{"STATE_DEVELOPED", 100}, {"STATE_AVERAGE", 100}, {"STATE_POOR", 100}}, Configuration::ECONOMY::DevPush);

	// The poor keep a quarter. Others share what remains of 30000 by the square of their investment, 9 to 1.
	EXPECT_EQ(24750, developed->getCPBudget());
	EXPECT_EQ(2750, average->getCPBudget());
	EXPECT_EQ(2500, poor->getCPBudget());
	EXPECT_EQ(30000, country->getCPBudget());
}

TEST(V3World_EconomyManagerTests, DevPushMovesNothingBetweenEquallyDevelopedStates)
{
	const auto big = makeInvestedSubState("STATE_BIG", 50);
	const auto small = makeInvestedSubState("STATE_SMALL", 50);
	const auto country = makeCountry({big, small});
	assignRegionalBudgets({big, small}, {{"STATE_BIG", 100}, {"STATE_SMALL", 10}}, Configuration::ECONOMY::DevPush);

	EXPECT_EQ(10000, big->getCPBudget());
	EXPECT_EQ(1000, small->getCPBudget());
}

TEST(V3World_EconomyManagerTests, DevPushTakesIndustryOnlyFromItsOwnSuperRegion)
{
	const auto developed = makeInvestedSubState("STATE_DEVELOPED", 90);
	const auto neighbor = makeInvestedSubState("STATE_NEIGHBOR", 0);
	const auto overseas = makeInvestedSubState("STATE_OVERSEAS", 1);
	const auto country = makeCountry({developed, neighbor, overseas});
	assignRegionalBudgets(country,
		 {{"europe", makeSuperRegion({developed, neighbor})}, {"america", makeSuperRegion({overseas})}},
		 {{"STATE_DEVELOPED", 100}, {"STATE_NEIGHBOR", 100}, {"STATE_OVERSEAS", 100}},
		 Configuration::ECONOMY::DevPush);

	EXPECT_EQ(17500, developed->getCPBudget());
	EXPECT_EQ(2500, neighbor->getCPBudget());
	EXPECT_EQ(10000, overseas->getCPBudget()); // With no one to compete against, little is enough.
}

TEST(V3World_EconomyManagerTests, DevPushBuildsNoMoreThanThereArePeopleFor)
{
	const auto metropolis = makeInvestedSubState("STATE_METROPOLIS", 1000, 1000000);
	const auto average = makeInvestedSubState("STATE_AVERAGE", 30);
	const auto crowdedFactory = makeInvestedSubState("STATE_CROWDED_FACTORY", 1000, 1000);
	const auto country = makeCountry({metropolis, average, crowdedFactory});
	assignRegionalBudgets({metropolis, average, crowdedFactory},
		 {{"STATE_METROPOLIS", 100}, {"STATE_AVERAGE", 100}, {"STATE_CROWDED_FACTORY", 10}},
		 Configuration::ECONOMY::DevPush);

	EXPECT_EQ(12000, metropolis->getCPBudget());		// 12 for every 1000 people.
	EXPECT_EQ(8000, average->getCPBudget());			// All that's left, though hardly anyone developed it.
	EXPECT_EQ(1000, crowdedFactory->getCPBudget()); // What was there in vanilla stays.
}

TEST(V3World_EconomyManagerTests, StatesVanillaLeftEmptyGetTheAverageOfTheirRegion)
{
	const auto first = makeInvestedSubState("STATE_FIRST", 10);
	const auto second = makeInvestedSubState("STATE_SECOND", 10);
	const auto empty = makeInvestedSubState("STATE_EMPTY", 10);
	const auto country = makeCountry({first, second, empty});
	assignRegionalBudgets({first, second, empty}, {{"STATE_FIRST", 20}, {"STATE_SECOND", 40}}, Configuration::ECONOMY::Vanilla);

	EXPECT_EQ(2000, first->getCPBudget());
	EXPECT_EQ(4000, second->getCPBudget());
	EXPECT_EQ(2000, empty->getCPBudget()); // 6000 for 3 states
}

TEST(V3World_EconomyManagerTests, LandWithItsOwnVanillaBuildingsGetsNoBudget)
{
	const auto converted = makeInvestedSubState("STATE_CONVERTED", 10);
	const auto imported = makeInvestedSubState("STATE_IMPORTED", 10);
	imported->setSourceProvinceData({});
	imported->setVanillaBuildingElements({"create_building = { building = building_vineyard level = 30 }"});
	const auto country = makeCountry({converted, imported});
	assignRegionalBudgets({converted, imported}, {{"STATE_CONVERTED", 20}, {"STATE_IMPORTED", 30}}, Configuration::ECONOMY::Vanilla);

	EXPECT_EQ(2000, converted->getCPBudget());
	EXPECT_EQ(0, imported->getCPBudget());
	EXPECT_EQ(2000, country->getCPBudget());
}

TEST(V3World_EconomyManagerTests, OwnersOfASplitStateShareItsIndustryByLandAndDevelopment)
{
	const auto richHalf = makeInvestedSubState("STATE_SPLIT", 10);
	richHalf->setWeight(30);
	richHalf->setLandshare(0.5);
	const auto poorHalf = std::make_shared<V3::SubState>(richHalf->getHomeState(), V3::ProvinceMap{{"xOTHER", std::make_shared<V3::Province>()}});
	poorHalf->addPop(V3::Pop("culture1", "catholic", "peasants", 1000));
	poorHalf->setWeight(10);
	poorHalf->setLandshare(0.5);
	richHalf->getHomeState()->addSubState(poorHalf);
	const auto country = makeCountry({richHalf});
	assignRegionalBudgets({richHalf}, {{"STATE_SPLIT", 40}}, Configuration::ECONOMY::Vanilla);

	EXPECT_EQ(2136, richHalf->getCPBudget()); // Half of 4000, and a bit more for being better developed.
	EXPECT_EQ(2136, country->getCPBudget());
}
