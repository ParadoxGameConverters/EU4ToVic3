#include "UnitTypeMapper/UnitTypeMapper.h"
#include "gtest/gtest.h"

namespace
{
mappers::UnitTypeMapper prepMapper()
{
	std::stringstream rules;
	rules << "link = { eu4 = infantry vic3 = combat_unit_type_skirmish_infantry vic3 = combat_unit_type_line_infantry vic3 = "
				"combat_unit_type_irregular_infantry }\n";
	rules << "link = { eu4 = light_ship eu4 = galley vic3 = ship_type_frigate }\n";
	rules << "link = { eu4 = galley vic3 = ship_type_ship_of_the_line }\n"; // never reached
	rules << "link = { eu4 = artillery vic3 = combat_unit_type_unknown }\n";

	std::stringstream vic3Types;
	vic3Types << "combat_unit_type_skirmish_infantry = { group = infantry unlocking_technologies = { general_staff } }\n";
	vic3Types << "combat_unit_type_line_infantry = { unlocking_technologies = { line_infantry } }\n";
	vic3Types << "combat_unit_type_irregular_infantry = { group = infantry }\n";
	vic3Types << "ship_type_frigate = { modifier = { ship_hit_points_add = 40 ship_crew_max_add = 500 } }\n";
	vic3Types << "ship_type_ship_of_the_line = { unlocking_technologies = { drydocks } }\n";

	mappers::UnitTypeMapper mapper;
	mapper.loadMappingRules(rules);
	mapper.loadVic3UnitTypes(vic3Types);
	return mapper;
}
} // namespace

TEST(Mappers_UnitTypeMapperTests, BestUnlockedTypeIsPicked)
{
	const auto mapper = prepMapper();

	EXPECT_EQ("combat_unit_type_skirmish_infantry", mapper.matchUnitType("infantry", {"general_staff", "line_infantry"}));
	EXPECT_EQ("combat_unit_type_line_infantry", mapper.matchUnitType("infantry", {"line_infantry"}));
	EXPECT_EQ("combat_unit_type_irregular_infantry", mapper.matchUnitType("infantry", {}));
}

TEST(Mappers_UnitTypeMapperTests, FirstLinkForACategoryWins)
{
	const auto mapper = prepMapper();

	EXPECT_EQ("ship_type_frigate", mapper.matchUnitType("galley", {"drydocks"}));
	EXPECT_EQ("ship_type_frigate", mapper.matchUnitType("light_ship", {}));
}

TEST(Mappers_UnitTypeMapperTests, UnmappedCategoriesAndTypesVic3LacksGiveNothing)
{
	const auto mapper = prepMapper();

	EXPECT_FALSE(mapper.matchUnitType("marines", {}));
	EXPECT_FALSE(mapper.matchUnitType("artillery", {})); // combat_unit_type_unknown isn't a Vic3 type.
}

TEST(Mappers_UnitTypeMapperTests, ArmiesHaveNoLimitUnlessGivenOne)
{
	EXPECT_FALSE(prepMapper().getBattalionsPerMillion());

	std::stringstream rules;
	rules << "battalions_per_million = 4.5\n";
	mappers::UnitTypeMapper mapper;
	mapper.loadMappingRules(rules);
	EXPECT_EQ(4.5, mapper.getBattalionsPerMillion());
}

TEST(Mappers_UnitTypeMapperTests, ShipsHaveCrews)
{
	const auto mapper = prepMapper();

	EXPECT_EQ(500, mapper.getCrew("ship_type_frigate"));
	EXPECT_EQ(0, mapper.getCrew("combat_unit_type_line_infantry"));
	EXPECT_EQ(0, mapper.getCrew("ship_type_unknown"));
}
