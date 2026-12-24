#include "Loaders/DefinesLoader/PoliticalDefinesLoader.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>
#include <sstream>

using testing::ElementsAre;

TEST(V3World_PoliticalDefinesLoaderTests, PoliticalDefinesCanBeLoaded)
{
	std::stringstream input;
	input << "franchise_laws = { law_show_of_hands law_acclamation }\n";
	input << "electing_parliament_cultures = { icelandic }\n";
	input << "elected_ruler_interest_group = ig_rural_folk\n";
	V3::PoliticalDefinesLoader defines;
	defines.loadPoliticalDefines(input);

	EXPECT_THAT(defines.getFranchiseLaws(), ElementsAre("law_acclamation", "law_show_of_hands"));
	EXPECT_THAT(defines.getElectingParliamentCultures(), ElementsAre("icelandic"));
	EXPECT_EQ("ig_rural_folk", defines.getElectedRulerInterestGroup());
}

TEST(V3World_PoliticalDefinesLoaderTests, MissingDefinesKeepTheirDefaults)
{
	std::stringstream input("elected_ruler_interest_group = ig_rural_folk");
	V3::PoliticalDefinesLoader defines;
	defines.loadPoliticalDefines(input);

	EXPECT_TRUE(defines.getFranchiseLaws().contains("law_landed_voting"));
	EXPECT_TRUE(defines.getElectingParliamentCultures().contains("yankee"));
}
