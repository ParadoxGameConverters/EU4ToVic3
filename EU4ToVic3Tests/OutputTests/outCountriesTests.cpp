#include "Output/outCountries/outCountries.h"
#include "gtest/gtest.h"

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
