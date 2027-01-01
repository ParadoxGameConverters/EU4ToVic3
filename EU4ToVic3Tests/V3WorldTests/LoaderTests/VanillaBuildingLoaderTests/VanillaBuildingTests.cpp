#include "Loaders/VanillaBuildingLoader/VanillaBuilding.h"
#include "gtest/gtest.h"

TEST(V3World_VanillaBuildingTests, DefaultsDefaultToDefaults)
{
	const V3::VanillaBuilding building;

	EXPECT_TRUE(building.getName().empty());
	EXPECT_EQ(0, building.getLevel());
}

TEST(V3World_VanillaBuildingTests, LevelsOfAllOwnersAreSummed)
{
	std::stringstream input;
	input << "= {\n";
	input << "	building = \"building_textile_mill\"\n";
	input << "	add_ownership = {\n";
	input << "		building = { type = \"building_textile_mill\" country = \"c:SWE\" levels = 3 region = \"STATE_SVEALAND\" }\n";
	input << "		building = { type = \"building_manor_house\" country = \"c:SWE\" levels = 2 region = \"STATE_SVEALAND\" }\n";
	input << "		country = { country = \"c:SWE\" levels = 1 }\n";
	input << "		company = { type = \"company_type:company_basic_textiles\" country = \"c:SWE\" levels = 4 }\n";
	input << "	}\n";
	input << "	reserves = 1\n";
	input << "}";
	const V3::VanillaBuilding building(input);

	EXPECT_EQ("building_textile_mill", building.getName());
	EXPECT_EQ(10, building.getLevel());
}

TEST(V3World_VanillaBuildingTests, BuildingsWithoutOwnersHavePlainLevels)
{
	std::stringstream input;
	input << "= { building = building_port level = 2 }";
	const V3::VanillaBuilding building(input);

	EXPECT_EQ("building_port", building.getName());
	EXPECT_EQ(2, building.getLevel());
}
