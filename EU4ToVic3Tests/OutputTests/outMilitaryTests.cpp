#include "Output/outMilitary/outMilitary.h"
#include "gtest/gtest.h"

TEST(Output_OutMilitaryTests, ArmiesAndFleetsAreWrittenAsMilitaryFormations)
{
	V3::MilitaryFormation army;
	army.hqRegion = "region_a";
	army.combatUnits.emplace_back(V3::CombatUnit{"combat_unit_type_line_infantry", "STATE_TEST_1", false, 8});
	army.combatUnits.emplace_back(V3::CombatUnit{"combat_unit_type_irregular_infantry", "STATE_TEST_1", true, 2});
	V3::MilitaryFormation fleet;
	fleet.fleet = true;
	fleet.hqRegion = "region_c";
	fleet.ships.emplace("ship_type_frigate", 4);

	std::stringstream output;
	OUT::outMilitaryFormations(output, {{"GBR", {army, fleet}}});

	std::stringstream expected;
	expected << "MILITARY_FORMATIONS = {\n";
	expected << "\tc:GBR ?= {\n";
	expected << "\t\tcreate_military_formation = {\n";
	expected << "\t\t\ttype = army\n";
	expected << "\t\t\thq_region = sr:region_a\n";
	expected << "\t\t\tcombat_unit = {\n";
	expected << "\t\t\t\ttype = unit_type:combat_unit_type_line_infantry\n";
	expected << "\t\t\t\tstate_region = s:STATE_TEST_1\n";
	expected << "\t\t\t\tcount = 8\n";
	expected << "\t\t\t}\n";
	expected << "\t\t\tcombat_unit = {\n";
	expected << "\t\t\t\ttype = unit_type:combat_unit_type_irregular_infantry\n";
	expected << "\t\t\t\tservice_type = conscript\n";
	expected << "\t\t\t\tstate_region = s:STATE_TEST_1\n";
	expected << "\t\t\t\tcount = 2\n";
	expected << "\t\t\t}\n";
	expected << "\t\t}\n";
	expected << "\t\tcreate_military_formation = {\n";
	expected << "\t\t\ttype = fleet\n";
	expected << "\t\t\thq_region = sr:region_c\n";
	expected << "\t\t\tship = {\n";
	expected << "\t\t\t\ttype = ship_type:ship_type_frigate\n";
	expected << "\t\t\t\tcount = 4\n";
	expected << "\t\t\t}\n";
	expected << "\t\t}\n";
	expected << "\t}\n";
	expected << "}\n";
	EXPECT_EQ(expected.str(), output.str());
}
