#include "BuildingMapper/ProductionMethodMapper/ProductionMethodMapper.h"
#include "ClayManager/State/SubState.h"
#include "EconomyManager/Building/Building.h"
#include "Loaders/BuildingLoader/ProductionMethodLoader/ProductionMethodGroupLoader.h"
#include "Loaders/BuildingLoader/ProductionMethodLoader/ProductionMethodLoader.h"
#include "ModLoader/ModFilesystem.h"
#include "PoliticalManager/Country/Country.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>
#include <numeric>

namespace
{
const auto modFS = commonItems::ModFilesystem("TestFiles/vic3installation/game", {});
std::pair<std::map<std::string, V3::ProductionMethod>, std::map<std::string, V3::ProductionMethodGroup>> prepPMData()
{
	V3::ProductionMethodLoader PMLoader;
	PMLoader.loadPMs(modFS);

	V3::ProductionMethodGroupLoader PMGroupLoader;
	PMGroupLoader.loadPMGroups(modFS);

	return {PMLoader.getPMs(), PMGroupLoader.getPMGroups()};
}

// Tests for specific PMs
auto sumSawmills = [](const int sum, const std::shared_ptr<V3::SubState> s) {
	if (s->getBuildings()[0]->getPMs().contains("pm_saw_mills"))
		return sum + s->getBuildings()[0]->getLevel(); // Only built logging camps
	return sum;
};

auto sumHardwoods = [](const int sum, const std::shared_ptr<V3::SubState> s) {
	if (s->getBuildings()[0]->getPMs().contains("pm_hardwood"))
		return sum + s->getBuildings()[0]->getLevel(); // Only built logging camps
	return sum;
};

auto sumForestry = [](const int sum, const std::shared_ptr<V3::SubState> s) {
	if (s->getBuildings()[0]->getPMs().contains("pm_simple_forestry"))
		return sum + s->getBuildings()[0]->getLevel(); // Only built logging camps
	return sum;
};

// Building pmgs
const std::set<std::string> lumberPmgs = {"pmg_base_building_logging_camp",
	 "pmg_hardwood",
	 "pmg_equipment",
	 "pmg_transportation_building_logging_camp",
	 "pmg_ownership_capital_building_logging_camp"};

const std::set<std::string> subsistencePmgs = {"pmg_base_building_subsistence_farm",
	 "pmg_home_workshops_building_subsistence_farm",
	 "pmg_serfdom_building_subsistence_farm"};

// The PMs the rules give a logging camp of a country with sawmill tech, when the game files lack one PM its groups list.
std::set<std::string> lumberCampPMsWithout(const std::string& unknownPM)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");

	V3::Country country;
	country.addTech("steelworking");
	const auto subState = std::make_shared<V3::SubState>();
	const auto lumberCamp = std::make_shared<V3::Building>();
	lumberCamp->setName("building_logging_camp");
	lumberCamp->setPMGroups({"pmg_base_building_logging_camp", "pmg_hardwood"});
	lumberCamp->setLevel(10);
	subState->addBuilding(lumberCamp);
	country.addSubState(subState);

	auto [PMs, PMGroups] = prepPMData();
	PMs.erase(unknownPM);
	mapper.applyRules(country, PMs, PMGroups);
	return lumberCamp->getPMs();
}
} // namespace

TEST(Mappers_ProductionMethodMapperTests, RulesCanBeLoaded)
{
	mappers::ProductionMethodMapper mapper;

	EXPECT_TRUE(mapper.getRules().empty());

	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");

	EXPECT_FALSE(mapper.getRules().contains("building_government_administration"));
	EXPECT_EQ("pm_horizontal_drawer_cabinets", mapper.getAdministrationCap()); // administrations aren't upgraded, their rule is a cap.
	EXPECT_THAT(mapper.getRules().at("building_logging_camp"),
		 testing::UnorderedElementsAre(mappers::PMRule{"pm_saw_mills"}, mappers::PMRule{"pm_hardwood", 0.65}));
}
TEST(Mappers_ProductionMethodMapperTests, ApplyRules)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");

	// Set up a country with many subStates with lumber camps
	V3::Country country;
	country.addTech("steelworking");				// Allows sawmills
	country.addTech("electrical_generation"); // Allows PMs after sawmills

	for (const int lvl: {3, 12, 14, 2, 7, 8, 9, 7, 5, 3, 5, 7, 1, 4, 6, 8, 4, 2, 1, 15}) // target 79.95
	{
		auto subState = std::make_shared<V3::SubState>();
		auto lumberCamp = std::make_shared<V3::Building>();
		lumberCamp->setName("building_logging_camp");
		lumberCamp->setPMGroups(lumberPmgs);
		lumberCamp->setLevel(lvl);
		subState->addBuilding(lumberCamp);
		country.addSubState(subState);
	}

	// Load in PM and PMGroup definitions
	const auto [PMs, PMGroups] = prepPMData();
	mapper.applyRules(country, PMs, PMGroups);

	EXPECT_EQ(123, std::accumulate(country.getSubStates().begin(), country.getSubStates().end(), 0, sumSawmills));
	EXPECT_EQ(80, std::accumulate(country.getSubStates().begin(), country.getSubStates().end(), 0, sumHardwoods));
}
TEST(Mappers_ProductionMethodMapperTests, ApplyRulesInexactOverClosest)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");

	// Set up a country with many subStates with lumber camps
	V3::Country country;

	for (const int lvl: {22, 22, 18, 22}) // TN: 54, U: 44, O: 62, Over is closer.
	{
		auto subState = std::make_shared<V3::SubState>();
		auto lumberCamp = std::make_shared<V3::Building>();
		lumberCamp->setName("building_logging_camp");
		lumberCamp->setPMGroups(lumberPmgs);
		lumberCamp->setLevel(lvl);
		subState->addBuilding(lumberCamp);
		country.addSubState(subState);
	}

	// Load in PM and PMGroup definitions
	const auto [PMs, PMGroups] = prepPMData();
	mapper.applyRules(country, PMs, PMGroups);

	EXPECT_EQ(62, std::accumulate(country.getSubStates().begin(), country.getSubStates().end(), 0, sumHardwoods));
}
TEST(Mappers_ProductionMethodMapperTests, ApplyRulesInexactUnderClosest)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");

	// Set up a country with many subStates with lumber camps
	V3::Country country;

	for (const int lvl: {15, 3, 15, 15}) // TN: 31, U: 30, O: 33. Under is closer.
	{
		auto subState = std::make_shared<V3::SubState>();
		auto lumberCamp = std::make_shared<V3::Building>();
		lumberCamp->setName("building_logging_camp");
		lumberCamp->setPMGroups(lumberPmgs);
		lumberCamp->setLevel(lvl);
		subState->addBuilding(lumberCamp);
		country.addSubState(subState);
	}

	// Load in PM and PMGroup definitions
	const auto [PMs, PMGroups] = prepPMData();
	mapper.applyRules(country, PMs, PMGroups);

	EXPECT_EQ(30, std::accumulate(country.getSubStates().begin(), country.getSubStates().end(), 0, sumHardwoods));
}
TEST(Mappers_ProductionMethodMapperTests, ApplyRulesSmallestLargeBuildingIsClosest)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");

	// Set up a country with many subStates with lumber camps
	V3::Country country;

	for (const int lvl: {9, 91}) // TN: 65, 91 is closer to 65 than 9, singe buildings larger than the TN are special cases.
	{
		auto subState = std::make_shared<V3::SubState>();
		auto lumberCamp = std::make_shared<V3::Building>();
		lumberCamp->setName("building_logging_camp");
		lumberCamp->setPMGroups(lumberPmgs);
		lumberCamp->setLevel(lvl);
		subState->addBuilding(lumberCamp);
		country.addSubState(subState);
	}

	// Load in PM and PMGroup definitions
	const auto [PMs, PMGroups] = prepPMData();
	mapper.applyRules(country, PMs, PMGroups);

	EXPECT_EQ(91, std::accumulate(country.getSubStates().begin(), country.getSubStates().end(), 0, sumHardwoods));
}
TEST(Mappers_ProductionMethodMapperTests, ApplyRulesClosestSumOverTarget)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");

	V3::Country country;
	country.addTech("steelworking");

	for (const int lvl: {5, 5, 5}) // 65% of 15 levels: target 9.75. Sums are 5, 10 and 15, so 10 is closest.
	{
		auto subState = std::make_shared<V3::SubState>();
		auto lumberCamp = std::make_shared<V3::Building>();
		lumberCamp->setName("building_logging_camp");
		lumberCamp->setPMGroups(lumberPmgs);
		lumberCamp->setLevel(lvl);
		subState->addBuilding(lumberCamp);
		country.addSubState(subState);
	}

	const auto [PMs, PMGroups] = prepPMData();
	mapper.applyRules(country, PMs, PMGroups);

	EXPECT_EQ(10, std::accumulate(country.getSubStates().begin(), country.getSubStates().end(), 0, sumHardwoods));
}
TEST(Mappers_ProductionMethodMapperTests, ApplyRulesTieTakesTheSmallerSum)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");

	V3::Country country;
	country.addTech("steelworking");

	for (const int lvl: {6, 6, 8}) // 65% of 20 levels: target 13. Sums 12 and 14 are both 1 off.
	{
		auto subState = std::make_shared<V3::SubState>();
		auto lumberCamp = std::make_shared<V3::Building>();
		lumberCamp->setName("building_logging_camp");
		lumberCamp->setPMGroups(lumberPmgs);
		lumberCamp->setLevel(lvl);
		subState->addBuilding(lumberCamp);
		country.addSubState(subState);
	}

	const auto [PMs, PMGroups] = prepPMData();
	mapper.applyRules(country, PMs, PMGroups);

	EXPECT_EQ(12, std::accumulate(country.getSubStates().begin(), country.getSubStates().end(), 0, sumHardwoods));
}
TEST(Mappers_ProductionMethodMapperTests, ApplyRulesUnderTeched)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");

	// Set up a country with many subStates with lumber camps
	V3::Country country;

	for (const int lvl: {3, 12, 14, 2, 7, 8, 9, 7, 5, 3, 5, 7, 1, 4, 6, 8, 4, 2, 1, 15})
	{
		auto subState = std::make_shared<V3::SubState>();
		auto lumberCamp = std::make_shared<V3::Building>();
		lumberCamp->setName("building_logging_camp");
		lumberCamp->setPMGroups(lumberPmgs);
		lumberCamp->setLevel(lvl);
		subState->addBuilding(lumberCamp);
		country.addSubState(subState);
	}

	// Load in PM and PMGroup definitions
	const auto [PMs, PMGroups] = prepPMData();
	mapper.applyRules(country, PMs, PMGroups);

	// No tech for sawmills
	EXPECT_EQ(0, std::accumulate(country.getSubStates().begin(), country.getSubStates().end(), 0, sumSawmills));
	EXPECT_EQ(123, std::accumulate(country.getSubStates().begin(), country.getSubStates().end(), 0, sumForestry));
}
TEST(Mappers_ProductionMethodMapperTests, ASingleLevelIsUpgradedWhenTheRuleWantsMostOfThem)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");
	V3::Country country;
	const auto subState = std::make_shared<V3::SubState>();
	const auto lumberCamp = std::make_shared<V3::Building>();
	lumberCamp->setName("building_logging_camp");
	lumberCamp->setPMGroups({"pmg_hardwood", "pmg_base_building_logging_camp"});
	lumberCamp->setLevel(1); // 65% of one level is closer to one than to none.
	subState->addBuilding(lumberCamp);
	country.addSubState(subState);

	const auto [PMs, PMGroups] = prepPMData();
	mapper.applyRules(country, PMs, PMGroups);

	EXPECT_TRUE(lumberCamp->getPMs().contains("pm_hardwood"));
}
TEST(Mappers_ProductionMethodMapperTests, RuleForAGroupTheBuildingLacksIsSkipped)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");

	V3::Country country;
	country.addTech("steelworking");
	auto subState = std::make_shared<V3::SubState>();
	auto lumberCamp = std::make_shared<V3::Building>();
	lumberCamp->setName("building_logging_camp");
	lumberCamp->setPMGroups({"pmg_hardwood"}); // no pmg_base_building_logging_camp, where the pm_saw_mills rule points
	lumberCamp->setLevel(10);
	subState->addBuilding(lumberCamp);
	country.addSubState(subState);

	const auto [PMs, PMGroups] = prepPMData();
	mapper.applyRules(country, PMs, PMGroups);

	// The pm_hardwood rule still applies, the pm_saw_mills one adds nothing, not even an empty PM.
	EXPECT_THAT(lumberCamp->getPMs(), testing::UnorderedElementsAre("pm_hardwood"));
}
TEST(Mappers_ProductionMethodMapperTests, UnknownPMPastTheTargetDoesNotMatter)
{
	// pmg_base_building_logging_camp: pm_simple_forestry, pm_saw_mills (the target), pm_electric_saw_mills
	EXPECT_THAT(lumberCampPMsWithout("pm_electric_saw_mills"), testing::UnorderedElementsAre("pm_saw_mills", "pm_hardwood"));
}
TEST(Mappers_ProductionMethodMapperTests, UnknownPMStopsTheUpgradeBeforeIt)
{
	EXPECT_THAT(lumberCampPMsWithout("pm_saw_mills"), testing::UnorderedElementsAre("pm_simple_forestry", "pm_hardwood"));
}
TEST(Mappers_ProductionMethodMapperTests, EstimateStopsBeforeAnUnknownPM)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");

	V3::Country country;
	country.addTech("steelworking");
	V3::Building lumberCamp;
	lumberCamp.setName("building_logging_camp");
	lumberCamp.setPMGroups({"pmg_base_building_logging_camp"});
	const std::map<std::string, V3::Building> buildingMap{{"building_logging_camp", lumberCamp}};

	auto [PMs, PMGroups] = prepPMData();
	PMs.erase("pm_saw_mills");

	EXPECT_THAT(mapper.estimatePMs(country, PMs, PMGroups, buildingMap),
		 testing::Contains(testing::Pair("pmg_base_building_logging_camp", std::make_tuple(0, 1.0))));
}
TEST(Mappers_ProductionMethodMapperTests, UnknownBasicPMSkipsTheRule)
{
	// Not even an empty PM is added. The pm_hardwood rule still applies.
	EXPECT_THAT(lumberCampPMsWithout("pm_simple_forestry"), testing::UnorderedElementsAre("pm_hardwood"));
}
TEST(Mappers_ProductionMethodMapperTests, EstimatesUpgradedPMs)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");

	// Set up countries with no, partial, and full tech
	V3::Country countryNoTech;
	V3::Country countrySomeTech;
	V3::Country countryAllTech;

	countrySomeTech.addTech("steelworking");
	countryAllTech.addTech("steelworking");
	countryAllTech.addTech("electrical_generation");

	// Prepare Buildings
	V3::Building lumberCamp;
	lumberCamp.setName("building_logging_camp");
	lumberCamp.setPMGroups(lumberPmgs);

	std::map<std::string, V3::Building> buildingMap;
	buildingMap.emplace("building_logging_camp", lumberCamp);

	// Load in PM and PMGroup definitions
	const auto [PMs, PMGroups] = prepPMData();

	const auto& lowPMEstimates = mapper.estimatePMs(countryNoTech, PMs, PMGroups, buildingMap);
	const auto& midPMEstimates = mapper.estimatePMs(countrySomeTech, PMs, PMGroups, buildingMap);
	const auto& highPMEstimates = mapper.estimatePMs(countryAllTech, PMs, PMGroups, buildingMap);

	// The rule says advance to saw_mills, not electric_sawmills

	EXPECT_THAT(lowPMEstimates, testing::Contains(testing::Pair("pmg_base_building_logging_camp", std::make_tuple(0, 1.0))));
	EXPECT_THAT(midPMEstimates, testing::Contains(testing::Pair("pmg_base_building_logging_camp", std::make_tuple(1, 1.0))));
	EXPECT_THAT(highPMEstimates, testing::Contains(testing::Pair("pmg_base_building_logging_camp", std::make_tuple(1, 1.0))));

	/*
	 * pmg_base_building_logging_camp = {
	 *	production_methods = {
	 *		pm_simple_forestry // countryNoTech
	 *		pm_saw_mills // countrySomeTech & countryAllTech
	 *		pm_electric_saw_mills // not countryAllTech because the rule in mapper.loadRules() limits the highest PM to saw_mills
	 *		}
	 * }
	 */
}
TEST(Mappers_ProductionMethodMapperTests, EstimatesLawBoundPMs)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");

	// Set up countries with different peasant laws
	V3::Country countrySerfdom;
	V3::Country countryHomesteading;

	countrySerfdom.addLaw("law_serfdom");
	countryHomesteading.addLaw("law_homesteading");

	// Prepare Buildings
	V3::Building subsistence;
	subsistence.setName("building_subsistence_farm");
	subsistence.setPMGroups(subsistencePmgs);

	std::map<std::string, V3::Building> buildingMap;
	buildingMap.emplace("building_subsistence_farm", subsistence);

	// Load in PM and PMGroup definitions
	const auto [PMs, PMGroups] = prepPMData();

	const auto& serfPMEstimates = mapper.estimatePMs(countrySerfdom, PMs, PMGroups, buildingMap);
	const auto& homesteadPMEstimates = mapper.estimatePMs(countryHomesteading, PMs, PMGroups, buildingMap);

	EXPECT_THAT(serfPMEstimates, testing::Contains(testing::Pair("pmg_serfdom_building_subsistence_farm", std::make_tuple(1, 1.0))));
	EXPECT_THAT(homesteadPMEstimates, testing::Contains(testing::Pair("pmg_serfdom_building_subsistence_farm", std::make_tuple(2, 1.0))));

	/*
	 * pmg_serfdom_building_subsistence_farm  = {
	 *	production_methods = {
	 *		pm_serfdom_no
	 *		pm_serfdom // countrySerfdom
	 *		pm_homesteading_building_subsistence // countryHomesteading
	 *		}
	 * }
	 */
}

TEST(Mappers_ProductionMethodMapperTests, GroupsNoRuleSpeaksForKeepTheirDefaultPM)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");
	V3::Country country;
	country.addTech("steelworking");
	country.addTech("electrical_generation");
	V3::Building lumberCamp;
	lumberCamp.setName("building_logging_camp");
	lumberCamp.setPMGroups(lumberPmgs);
	const std::map<std::string, V3::Building> buildingMap = {{"building_logging_camp", lumberCamp}};
	const auto [PMs, PMGroups] = prepPMData();

	// No logging camp rule names a PM of pmg_equipment, so its first PM it is, everywhere.
	EXPECT_THAT(mapper.estimatePMs(country, PMs, PMGroups, buildingMap), testing::Contains(testing::Pair("pmg_equipment", std::make_tuple(0, 1.0))));
}

TEST(Mappers_ProductionMethodMapperTests, UpgradesNeedTheirGoods)
{
	mappers::ProductionMethodMapper mapper;
	mapper.loadRules("TestFiles/configurables/economy/production_method_rules.txt");
	auto [PMs, PMGroups] = prepPMData();
	std::stringstream sawmillStream;
	sawmillStream << "= { unlocking_technologies = { steelworking } building_modifiers = { workforce_scaled = { goods_input_tools_add = 5 } } }";
	V3::ProductionMethod sawmills;
	sawmills.loadProductionMethod(sawmillStream);
	sawmills.setName("pm_saw_mills");
	PMs["pm_saw_mills"] = sawmills;

	const auto countSawmills = [&](const std::optional<std::set<std::string>>& availableGoods) {
		V3::Country country;
		country.addTech("steelworking"); // Allows sawmills
		auto subState = std::make_shared<V3::SubState>();
		auto lumberCamp = std::make_shared<V3::Building>();
		lumberCamp->setName("building_logging_camp");
		lumberCamp->setPMGroups(lumberPmgs);
		lumberCamp->setLevel(5);
		subState->addBuilding(lumberCamp);
		country.addSubState(subState);
		mapper.applyRules(country, PMs, PMGroups, availableGoods);
		return std::accumulate(country.getSubStates().begin(), country.getSubStates().end(), 0, sumSawmills);
	};

	EXPECT_EQ(5, countSawmills(std::set<std::string>{"tools"}));
	EXPECT_EQ(0, countSawmills(std::set<std::string>{"wood"})); // no tools, no sawmills.
	EXPECT_EQ(5, countSawmills(std::nullopt));						// nobody checked the goods.
}
