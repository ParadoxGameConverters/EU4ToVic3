#include "ClayManager/ClayManager.h"
#include "ClayManager/State/Province.h"
#include "ClayManager/State/SubState.h"
#include "CountryManager/EU4Country.h"
#include "MilitaryManager/MilitaryManager.h"
#include "PoliticalManager/Country/Country.h"
#include "ProvinceMapper/ProvinceMapper.h"
#include "UnitTypeMapper/UnitTypeMapper.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

namespace
{
const auto modFS = commonItems::ModFilesystem("TestFiles/vic3installation/game", {});

V3::ClayManager prepClay()
{
	// STATE_TEST_1 is in region_a, STATE_TEST_3 in region_b, STATE_TEST_4 in region_c.
	V3::ClayManager clayManager;
	clayManager.initializeVanillaStates(modFS);
	clayManager.initializeSuperRegions(modFS);
	clayManager.loadStatesIntoSuperRegions();
	return clayManager;
}

mappers::UnitTypeMapper prepMapper(const std::string& limit = {})
{
	std::stringstream rules;
	rules << limit << "\n";
	rules << "link = { eu4 = infantry vic3 = combat_unit_type_line_infantry vic3 = combat_unit_type_irregular_infantry }\n";
	rules << "link = { eu4 = artillery vic3 = combat_unit_type_cannon_artillery }\n";
	rules << "link = { eu4 = light_ship vic3 = ship_type_frigate }\n";
	std::stringstream vic3Types;
	vic3Types << "combat_unit_type_line_infantry = { unlocking_technologies = { line_infantry } }\n";
	vic3Types << "combat_unit_type_irregular_infantry = { }\n";
	vic3Types << "combat_unit_type_cannon_artillery = { }\n";
	vic3Types << "ship_type_frigate = { }\n";
	mappers::UnitTypeMapper mapper;
	mapper.loadMappingRules(rules);
	mapper.loadVic3UnitTypes(vic3Types);
	return mapper;
}

std::shared_ptr<V3::Country> prepCountry(const V3::ClayManager& clayManager,
	 const std::string& tag,
	 const std::vector<std::string>& stateNames,
	 const std::set<std::string>& techs,
	 const std::set<std::string>& coastalStates = {})
{
	auto country = std::make_shared<V3::Country>();
	country->setTag(tag);
	for (const auto& stateName: stateNames)
	{
		V3::ProvinceMap provinces;
		if (coastalStates.contains(stateName))
		{
			auto shore = std::make_shared<V3::Province>();
			shore->setCoastal();
			provinces.emplace("xSHORE" + stateName, shore);
		}
		country->addSubState(std::make_shared<V3::SubState>(clayManager.getStates().at(stateName), provinces));
	}
	V3::ProcessedData data;
	if (!stateNames.empty())
		data.capitalStateName = stateNames.front();
	data.techs = techs;
	country->setProcessedData(data);
	return country;
}
} // namespace

TEST(V3World_MilitaryManagerTests, VanillaForcesAreCountedFromHistory)
{
	std::stringstream input;
	input << "MILITARY_FORMATIONS = {\n";
	input << "\tc:PRU ?= {\n";
	input << "\t\tcreate_military_formation = {\n";
	input << "\t\t\ttype = army\n";
	input << "\t\t\tcombat_unit = { type = unit_type:combat_unit_type_line_infantry state_region = s:STATE_POMERANIA count = 9 }\n";
	input << "\t\t\tcombat_unit = { type = unit_type:combat_unit_type_hussars state_region = s:STATE_POMERANIA }\n"; // one
	input << "\t\t\tcombat_unit = { type = unit_type:combat_unit_type_mobile_artillery state_region = s:STATE_POMERANIA count = 2 }\n";
	input << "\t\t\tcombat_unit = { type = unit_type:combat_unit_type_cannon_artillery state_region = s:STATE_POMERANIA }\n";
	input << "\t\t\t# combat_unit = { count = 100 }\n";
	input << "\t\t}\n";
	input << "\t\tcreate_military_formation = {\n";
	input << "\t\t\ttype = fleet save_scope_as = fleet_scope_prussian_navy\n";
	input << "\t\t\tship = { type = ship_type:ship_type_frigate count = 5 }\n";
	input << "\t\t}\n";
	input << "\t\tcreate_ship = { type = ship_type:ship_type_frigate fleet = scope:fleet_scope_prussian_navy }\n";
	input << "\t}\n";
	input << "}\n";
	V3::MilitaryManager manager;
	manager.countVanillaForces(input);

	EXPECT_EQ(13, manager.getVanillaBattalions());
	EXPECT_EQ(3, manager.getVanillaArtillery());
	EXPECT_EQ(6, manager.getVanillaShips());
}

TEST(V3World_MilitaryManagerTests, ForcesAreScaledToVanillaAndStationedAtHome)
{
	const auto clayManager = prepClay();
	const auto gbr = prepCountry(clayManager, "GBR", {"STATE_TEST_1", "STATE_TEST_4"}, {"line_infantry"}, {"STATE_TEST_1", "STATE_TEST_4"});
	V3::MilitaryManager manager;
	manager.setVanillaForces(10, 4);

	// 40 regiments for 10 battalions: 5, 2.5 and 2.5. The leftover goes to the first in line, the troops from STATE_TEST_3, which
	// we no longer hold. They muster at the capital.
	manager.addRegiments("GBR", "STATE_TEST_1", "infantry", false, 20);
	manager.addRegiments("GBR", "STATE_TEST_3", "infantry", false, 10);
	manager.addRegiments("GBR", "STATE_TEST_4", "infantry", true, 10);
	// 8 ships for 4.
	manager.addShips("GBR", "STATE_TEST_4", "light_ship", 6);
	manager.addShips("GBR", "STATE_TEST_1", "light_ship", 2);
	manager.raiseForces({{"GBR", gbr}}, clayManager, prepMapper(), {});

	ASSERT_TRUE(manager.getFormations().contains("GBR"));
	const auto& formations = manager.getFormations().at("GBR");
	ASSERT_EQ(3, formations.size());

	EXPECT_FALSE(formations[0].fleet);
	EXPECT_EQ("region_a", formations[0].hqRegion);
	EXPECT_THAT(formations[0].combatUnits, testing::ElementsAre(V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_1", false, 8}));

	EXPECT_FALSE(formations[1].fleet);
	EXPECT_EQ("region_c", formations[1].hqRegion);
	EXPECT_THAT(formations[1].combatUnits, testing::ElementsAre(V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_4", true, 2}));

	// The fleet sits where most of its ships came from.
	EXPECT_TRUE(formations[2].fleet);
	EXPECT_EQ("region_c", formations[2].hqRegion);
	EXPECT_EQ(4, formations[2].ships.at("ship_type_frigate"));
}

TEST(V3World_MilitaryManagerTests, TechPicksTheUnitType)
{
	const auto clayManager = prepClay();
	const auto tribe = prepCountry(clayManager, "TRI", {"STATE_TEST_1"}, {});
	V3::MilitaryManager manager;
	manager.setVanillaForces(1, 0);
	manager.addRegiments("TRI", "STATE_TEST_1", "infantry", false, 1);
	manager.raiseForces({{"TRI", tribe}}, clayManager, prepMapper(), {});

	ASSERT_TRUE(manager.getFormations().contains("TRI"));
	EXPECT_THAT(manager.getFormations().at("TRI")[0].combatUnits,
		 testing::ElementsAre(V3::CombatUnit{"combat_unit_type_irregular_infantry", "STATE_TEST_1", false, 1}));
}

TEST(V3World_MilitaryManagerTests, LandlessCountriesAndUnmappedUnitsRaiseNothing)
{
	const auto clayManager = prepClay();
	const auto gbr = prepCountry(clayManager, "GBR", {"STATE_TEST_1"}, {});
	const auto exiles = prepCountry(clayManager, "EXI", {}, {});
	V3::MilitaryManager manager;
	manager.setVanillaForces(2, 0);
	manager.addRegiments("GBR", "STATE_TEST_1", "marines", false, 1);
	manager.addRegiments("EXI", "STATE_TEST_1", "infantry", false, 1);
	manager.raiseForces({{"GBR", gbr}, {"EXI", exiles}}, clayManager, prepMapper(), {});

	EXPECT_TRUE(manager.getFormations().empty());
}

TEST(V3World_MilitaryManagerTests, LandlessCountriesDoNotShrinkEverybodyElsesArmies)
{
	const auto clayManager = prepClay();
	const auto gbr = prepCountry(clayManager, "GBR", {"STATE_TEST_1"}, {}, {"STATE_TEST_1"});
	const auto exiles = prepCountry(clayManager, "EXI", {}, {});
	V3::MilitaryManager manager;
	manager.setVanillaForces(10, 4);
	manager.addRegiments("GBR", "STATE_TEST_1", "infantry", false, 20);
	manager.addRegiments("EXI", "STATE_TEST_1", "infantry", false, 20);
	manager.addShips("GBR", "STATE_TEST_1", "light_ship", 8);
	manager.addShips("EXI", "STATE_TEST_1", "light_ship", 8);
	manager.raiseForces({{"GBR", gbr}, {"EXI", exiles}}, clayManager, prepMapper(), {});

	// All of vanilla's battalions and ships go to those with land.
	const auto& formations = manager.getFormations().at("GBR");
	ASSERT_EQ(2, formations.size());
	EXPECT_THAT(formations[0].combatUnits, testing::ElementsAre(V3::CombatUnit{"combat_unit_type_irregular_infantry", "STATE_TEST_1", false, 10}));
	EXPECT_THAT(formations[1].ships, testing::UnorderedElementsAre(testing::Pair("ship_type_frigate", 4)));
}

TEST(V3World_MilitaryManagerTests, WorldHasNoMoreArtilleryThanVanilla)
{
	const auto clayManager = prepClay();
	const auto gbr = prepCountry(clayManager, "GBR", {"STATE_TEST_1"}, {"line_infantry"});
	const auto fra = prepCountry(clayManager, "FRA", {"STATE_TEST_2"}, {"line_infantry"});
	V3::MilitaryManager manager;
	manager.setVanillaForces(20, 0, 4); // 16 battalions of infantry and 4 of artillery

	// Half of the regiments are artillery, and three quarters of those are British.
	manager.addRegiments("GBR", "STATE_TEST_1", "infantry", false, 20);
	manager.addRegiments("GBR", "STATE_TEST_1", "artillery", false, 30);
	manager.addRegiments("FRA", "STATE_TEST_2", "infantry", false, 20);
	manager.addRegiments("FRA", "STATE_TEST_2", "artillery", false, 10);
	manager.raiseForces({{"GBR", gbr}, {"FRA", fra}}, clayManager, prepMapper(), {});

	EXPECT_THAT(manager.getFormations().at("GBR")[0].combatUnits,
		 testing::UnorderedElementsAre(V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_1", false, 8},
			  V3::CombatUnit{"combat_unit_type_cannon_artillery", "STATE_TEST_1", false, 3}));
	EXPECT_THAT(manager.getFormations().at("FRA")[0].combatUnits,
		 testing::UnorderedElementsAre(V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_2", false, 8},
			  V3::CombatUnit{"combat_unit_type_cannon_artillery", "STATE_TEST_2", false, 1}));
}

TEST(V3World_MilitaryManagerTests, ArmiesShortOnArtilleryGetNoMoreOfIt)
{
	const auto clayManager = prepClay();
	const auto gbr = prepCountry(clayManager, "GBR", {"STATE_TEST_1"}, {"line_infantry"});
	V3::MilitaryManager manager;
	manager.setVanillaForces(20, 0, 4);

	// One regiment in ten is artillery, half of vanilla's share.
	manager.addRegiments("GBR", "STATE_TEST_1", "infantry", false, 9);
	manager.addRegiments("GBR", "STATE_TEST_1", "artillery", false, 1);
	manager.raiseForces({{"GBR", gbr}}, clayManager, prepMapper(), {});

	EXPECT_THAT(manager.getFormations().at("GBR")[0].combatUnits,
		 testing::UnorderedElementsAre(V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_1", false, 18},
			  V3::CombatUnit{"combat_unit_type_cannon_artillery", "STATE_TEST_1", false, 2}));
}

TEST(V3World_MilitaryManagerTests, ArmiesShrinkToWhatTheirPeopleCanSupport)
{
	const auto clayManager = prepClay();
	const auto gbr = prepCountry(clayManager, "GBR", {"STATE_TEST_1", "STATE_TEST_2"}, {"line_infantry"});
	const auto fra = prepCountry(clayManager, "FRA", {"STATE_TEST_4"}, {"line_infantry"});
	V3::SubStatePops britons;
	britons.addPop(V3::Pop("british", "protestant", "", 1000000));
	gbr->getSubStates()[0]->setSubStatePops(britons);
	gbr->getSubStates()[1]->setSubStatePops(britons);
	V3::SubStatePops frenchmen;
	frenchmen.addPop(V3::Pop("french", "catholic", "", 10000000));
	fra->getSubStates()[0]->setSubStatePops(frenchmen);
	V3::MilitaryManager manager;
	manager.setVanillaForces(50, 0);

	// Two million Britons can keep 10 battalions out of 40. All of the army shrinks alike, and nobody else gets what's left.
	manager.addRegiments("GBR", "STATE_TEST_1", "infantry", false, 30);
	manager.addRegiments("GBR", "STATE_TEST_2", "infantry", false, 10);
	manager.addRegiments("FRA", "STATE_TEST_4", "infantry", false, 10);
	manager.raiseForces({{"GBR", gbr}, {"FRA", fra}}, clayManager, prepMapper("battalions_per_million = 5"), {});

	const auto& british = manager.getFormations().at("GBR")[0].combatUnits;
	ASSERT_EQ(2, british.size());
	EXPECT_EQ(10, british[0].count + british[1].count);
	EXPECT_GE(british[0].count, 7);
	EXPECT_THAT(manager.getFormations().at("FRA")[0].combatUnits,
		 testing::ElementsAre(V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_4", false, 10}));
}

TEST(V3World_MilitaryManagerTests, FullBarracksSendTroopsToOtherStatesThenToConscription)
{
	const auto clayManager = prepClay();
	const auto gbr = prepCountry(clayManager, "GBR", {"STATE_TEST_1", "STATE_TEST_2", "STATE_TEST_4"}, {"line_infantry"});
	gbr->addLaw("law_national_militia");
	V3::Law militia;
	militia.maxBuildingLevels = {{"building_barrack", 5}, {"building_conscription_center", 3}};
	V3::MilitaryManager manager;
	manager.setVanillaForces(22, 0);

	// 20 regulars and 2 levies in STATE_TEST_1, which has room for 5 and 3. The regulars fill STATE_TEST_2 next door (region_a),
	// then STATE_TEST_4 further away (region_c). The last 5 are conscripted the same way: 1 at home, 3 next door, 1 further away.
	manager.addRegiments("GBR", "STATE_TEST_1", "infantry", false, 20);
	manager.addRegiments("GBR", "STATE_TEST_1", "infantry", true, 2);
	manager.raiseForces({{"GBR", gbr}}, clayManager, prepMapper(), {{"law_national_militia", militia}});

	const auto& formations = manager.getFormations().at("GBR");
	ASSERT_EQ(2, formations.size());
	EXPECT_EQ("region_a", formations[0].hqRegion);
	EXPECT_THAT(formations[0].combatUnits,
		 testing::UnorderedElementsAre(V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_1", false, 5},
			  V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_1", true, 3},
			  V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_2", false, 5},
			  V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_2", true, 3}));
	EXPECT_EQ("region_c", formations[1].hqRegion);
	EXPECT_THAT(formations[1].combatUnits,
		 testing::UnorderedElementsAre(V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_4", false, 5},
			  V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_4", true, 1}));
}

TEST(V3World_MilitaryManagerTests, WhatFitsNowhereIsDisbanded)
{
	const auto clayManager = prepClay();
	const auto gbr = prepCountry(clayManager, "GBR", {"STATE_TEST_1"}, {"line_infantry"});
	gbr->addLaw("law_national_militia");
	V3::Law militia;
	militia.maxBuildingLevels = {{"building_barrack", 1}, {"building_conscription_center", 1}};
	V3::MilitaryManager manager;
	manager.setVanillaForces(5, 0);
	manager.addRegiments("GBR", "STATE_TEST_1", "infantry", false, 5);
	manager.raiseForces({{"GBR", gbr}}, clayManager, prepMapper(), {{"law_national_militia", militia}});

	EXPECT_THAT(manager.getFormations().at("GBR")[0].combatUnits,
		 testing::UnorderedElementsAre(V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_1", false, 1},
			  V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_1", true, 1}));
}

TEST(V3World_MilitaryManagerTests, EU4RegimentsAndShipsAreRaisedWhereTheirHomeIs)
{
	const auto clayManager = prepClay();
	mappers::ProvinceMapper provinceMapper;
	provinceMapper.loadProvinceMappings("TestFiles/configurables/province_mappings_military.txt");

	// Types are what EU4's units folder calls them (infantry, light_ship...), as the EU4 country manager sets them after loading.
	std::stringstream eu4Input;
	eu4Input << "army = {\n";
	eu4Input << "\tregiment = { home = 1 type = infantry }\n"; // STATE_TEST_1
	eu4Input << "\tregiment = { home = 1 type = infantry }\n";
	eu4Input << "\tregiment = { home = 4 type = infantry }\n";	// STATE_TEST_3, not ours anymore: musters at the capital
	eu4Input << "\tregiment = { home = 3 type = marines }\n";	// nothing in unit_map, dropped
	eu4Input << "\tregiment = { home = 99 type = infantry }\n"; // a home we can't map: musters at the capital
	eu4Input << "}\n";
	eu4Input << "navy = {\n";
	eu4Input << "\tship = { home = 3 type = light_ship }\n"; // STATE_TEST_4, region_c
	eu4Input << "\tship = { home = 3 type = light_ship }\n";
	eu4Input << "\tship = { home = 1 type = light_ship }\n";
	eu4Input << "}\n";
	const auto eu4Country = std::make_shared<EU4::Country>("GBR", eu4Input);
	const auto gbr = prepCountry(clayManager, "GBR", {"STATE_TEST_1", "STATE_TEST_4"}, {"line_infantry"}, {"STATE_TEST_1", "STATE_TEST_4"});
	gbr->setSourceCountry(eu4Country);

	V3::MilitaryManager manager;
	manager.setVanillaForces(4, 3); // 1 battalion per regiment, 1 ship per ship
	manager.convertForces({{"GBR", gbr}}, clayManager, provinceMapper, prepMapper(), {});

	ASSERT_TRUE(manager.getFormations().contains("GBR"));
	const auto& formations = manager.getFormations().at("GBR");
	ASSERT_EQ(2, formations.size());

	EXPECT_FALSE(formations[0].fleet);
	EXPECT_EQ("region_a", formations[0].hqRegion);
	EXPECT_THAT(formations[0].combatUnits, testing::ElementsAre(V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_1", false, 4}));

	EXPECT_TRUE(formations[1].fleet);
	EXPECT_EQ("region_c", formations[1].hqRegion);
	EXPECT_EQ(3, formations[1].ships.at("ship_type_frigate"));
}

TEST(V3World_MilitaryManagerTests, BarracksOurEconomyBuiltCountAgainstTheCap)
{
	const auto clayManager = prepClay();
	const auto gbr = prepCountry(clayManager, "GBR", {"STATE_TEST_1", "STATE_TEST_2"}, {"line_infantry"});
	gbr->addLaw("law_national_militia");
	V3::Law militia;
	militia.maxBuildingLevels = {{"building_barrack", 5}, {"building_conscription_center", 3}};
	// Our economy already built 3 levels of barracks in STATE_TEST_1. Vic3 adds a level for every battalion on top of those.
	auto barracks = std::make_shared<V3::Building>();
	barracks->setName("building_barrack");
	barracks->setLevel(3);
	gbr->getSubStates()[0]->addBuilding(barracks);
	V3::MilitaryManager manager;
	manager.setVanillaForces(4, 0);
	manager.addRegiments("GBR", "STATE_TEST_1", "infantry", false, 4);
	manager.raiseForces({{"GBR", gbr}}, clayManager, prepMapper(), {{"law_national_militia", militia}});

	// 2 fit at home, the other 2 go next door.
	EXPECT_THAT(manager.getFormations().at("GBR")[0].combatUnits,
		 testing::UnorderedElementsAre(V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_1", false, 2},
			  V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_2", false, 2}));
}

TEST(V3World_MilitaryManagerTests, ShipsBerthAtTheNearestCoastWeHold)
{
	const auto clayManager = prepClay();
	// Austria's capital STATE_TEST_1 is inland, its only coast is STATE_TEST_4 in region_c.
	const auto aus = prepCountry(clayManager, "AUS", {"STATE_TEST_1", "STATE_TEST_4"}, {}, {"STATE_TEST_4"});
	V3::MilitaryManager manager;
	manager.setVanillaForces(0, 4);
	// Ships of the capital and of a lost port (STATE_TEST_3, they'd muster at the capital) all sail for the coast.
	manager.addShips("AUS", "STATE_TEST_1", "light_ship", 2);
	manager.addShips("AUS", "STATE_TEST_3", "light_ship", 2);
	manager.raiseForces({{"AUS", aus}}, clayManager, prepMapper(), {});

	ASSERT_TRUE(manager.getFormations().contains("AUS"));
	const auto& formations = manager.getFormations().at("AUS");
	ASSERT_EQ(1, formations.size());
	EXPECT_TRUE(formations[0].fleet);
	EXPECT_EQ("region_c", formations[0].hqRegion);
	EXPECT_EQ(4, formations[0].ships.at("ship_type_frigate"));
}

TEST(V3World_MilitaryManagerTests, CountriesWithoutCoastRaiseNoFleet)
{
	const auto clayManager = prepClay();
	// Bohemia holds no coast at all, so its ships have nowhere to go. Vic3 would drop such a fleet anyway.
	const auto boh = prepCountry(clayManager, "BOH", {"STATE_TEST_1"}, {});
	V3::MilitaryManager manager;
	manager.setVanillaForces(0, 2);
	manager.addShips("BOH", "STATE_TEST_1", "light_ship", 2);
	manager.raiseForces({{"BOH", boh}}, clayManager, prepMapper(), {});

	EXPECT_TRUE(manager.getFormations().empty());
}
