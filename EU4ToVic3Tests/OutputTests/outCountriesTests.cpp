#include "ClayManager/State/SubState.h"
#include "CommonFunctions.h"
#include "Output/outCountries/outCountries.h"
#include "gtest/gtest.h"
#include <fstream>

TEST(Output_OutCountriesTests, RenamedColoniesGetADecisionToTakeUpTheirColonialTagOnceFree)
{
	// The player named their colony Vinland, and it stayed Vinland (X00) under its overlord. Columbia (COL) waits for it.
	std::stringstream output;
	OUT::outColonialRenameDecision(output, "X00", "COL");

	std::stringstream expected;
	expected << "converted_X00_becomes_COL_decision = {\n";
	expected << "\tis_shown = {\n";
	expected << "\t\texists = c:X00\n";
	expected << "\t\tc:X00 ?= THIS\n";
	expected << "\t\tNOT = { exists = c:COL }\n"; // hidden for good once someone else is Columbia.
	expected << "\t}\n";
	expected << "\tpossible = {\n";
	expected << "\t\tis_subject = no\n";
	expected << "\t}\n";
	expected << "\twhen_taken = {\n";
	expected << "\t\tchange_tag = COL\n";
	expected << "\t}\n";
	expected << "\tai_chance = {\n";
	expected << "\t\tvalue = 1\n"; // the AI takes it too.
	expected << "\t}\n";
	expected << "}\n\n";
	EXPECT_EQ(expected.str(), output.str());
}

TEST(Output_OutCountriesTests, StartingLiteracyIsWrittenWithoutWealth)
{
	V3::ProcessedData data;
	data.populationEffects = {"effect_starting_pop_literacy_high", "effect_starting_pop_wealth_low"};
	V3::Country country;
	country.setTag("SWE");
	country.setProcessedData(data);

	std::stringstream output;
	OUT::outStartingLiteracy(output, country);

	EXPECT_EQ("\t\tc:SWE ?= { effect_starting_pop_literacy_high = yes }\n", output.str());
}

TEST(Output_OutCountriesTests, VanillaCountriesKeepTheirVanillaStartingLiteracy)
{
	// Vanilla nations carry over entire lines of vanilla's population history.
	V3::ProcessedData data;
	data.vanillaPopulationElements = {"effect_starting_pop_wealth_medium = yes", "effect_starting_pop_literacy_middling = yes"};
	V3::Country country;
	country.setTag("SWE");
	country.setProcessedData(data);

	std::stringstream output;
	OUT::outStartingLiteracy(output, country);

	EXPECT_EQ("\t\tc:SWE ?= { effect_starting_pop_literacy_middling = yes }\n", output.str());
}

TEST(Output_OutCountriesTests, CountriesWithoutLiteracyGetNoStartingLiteracy)
{
	V3::Country country;
	country.setTag("SWE");

	std::stringstream output;
	OUT::outStartingLiteracy(output, country);

	EXPECT_TRUE(output.str().empty());
}

TEST(Output_OutCountriesTests, StartingLiteracyIsSetOnGameStartForLandlessCountriesToo)
{
	V3::ProcessedData data;
	data.populationEffects = {"effect_starting_pop_literacy_low"};
	const auto onMap = std::make_shared<V3::Country>();
	onMap->setTag("GEN");
	onMap->setProcessedData(data);
	onMap->addSubState(std::make_shared<V3::SubState>());
	const auto landless = std::make_shared<V3::Country>();
	landless->setTag("FUG");
	landless->setProcessedData(data);

	OUT::exportStartingLiteracies("literacyTest", {{"GEN", onMap}, {"FUG", landless}});

	std::ifstream file("output/literacyTest/common/on_actions/99_converted_literacy.txt");
	std::stringstream contents;
	contents << file.rdbuf();
	file.close();
	std::filesystem::remove_all("output/literacyTest");

	std::stringstream expected;
	expected << commonItems::utf8BOM << "on_game_started_after_lobby = {\n\ton_actions = { converter_set_starting_literacy }\n}\n\n";
	expected << "converter_set_starting_literacy = {\n\teffect = {\n";
	expected << "\t\tc:FUG ?= { effect_starting_pop_literacy_low = yes }\n";
	expected << "\t\tc:GEN ?= { effect_starting_pop_literacy_low = yes }\n";
	expected << "\t}\n}\n";
	EXPECT_EQ(expected.str(), contents.str());
}
