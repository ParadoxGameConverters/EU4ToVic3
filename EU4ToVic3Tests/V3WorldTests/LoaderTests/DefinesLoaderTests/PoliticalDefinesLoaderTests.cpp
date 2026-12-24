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
	input << "tribal_governments = { clan }\n";
	input << "tribal_state_reforms = { khanate great_khanate }\n";
	input << "most_countries = 7\n";
	V3::PoliticalDefinesLoader defines;
	defines.loadPoliticalDefines(input);

	EXPECT_THAT(defines.getFranchiseLaws(), ElementsAre("law_acclamation", "law_show_of_hands"));
	EXPECT_THAT(defines.getElectingParliamentCultures(), ElementsAre("icelandic"));
	EXPECT_EQ("ig_rural_folk", defines.getElectedRulerInterestGroup());
	EXPECT_THAT(defines.getTribalGovernments(), ElementsAre("clan"));
	EXPECT_THAT(defines.getTribalStateReforms(), ElementsAre("great_khanate", "khanate"));
	EXPECT_EQ(7, defines.getMostCountries());
}

TEST(V3World_PoliticalDefinesLoaderTests, MissingDefinesKeepTheirDefaults)
{
	std::stringstream input("elected_ruler_interest_group = ig_rural_folk");
	V3::PoliticalDefinesLoader defines;
	defines.loadPoliticalDefines(input);

	EXPECT_TRUE(defines.getFranchiseLaws().contains("law_landed_voting"));
	EXPECT_TRUE(defines.getElectingParliamentCultures().contains("yankee"));
	EXPECT_TRUE(defines.getTribalGovernments().contains("native"));
	EXPECT_TRUE(defines.getTribalStateReforms().contains("steppe_horde"));
	EXPECT_EQ(440, defines.getMostCountries());
}
