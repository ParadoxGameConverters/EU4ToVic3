#include "Output/outDiplomacy/outDiplomacy.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

TEST(Output_OutDiplomacyTests, TreatiesListTheirArticlesAndWrapDLCOnes)
{
	V3::Treaty alliance;
	alliance.first = "SWE";
	alliance.second = "DAN";
	alliance.start_date = date("1330.1.1");
	alliance.bindingYears = 5;
	alliance.articles = {{"alliance", "", ""}, {"military_access", "DAN", "SWE"}};
	V3::Treaty investment;
	investment.first = "GBR";
	investment.second = "POR";
	investment.start_date = date("1834.4.22");
	investment.bindingYears = 10;
	investment.articles = {{"foreign_investment_rights", "POR", "GBR"}};
	investment.dlcFeatures = {"foreign_investment", "mp1_treaties"};

	std::stringstream output;
	OUT::outTreaties(output, {alliance, investment});

	std::stringstream expected;
	expected << "TREATIES = {\n";
	expected << "\tcreate_treaty = {\n";
	expected << "\t\tfirst_country = c:SWE\n";
	expected << "\t\tsecond_country = c:DAN\n";
	expected << "\n";
	expected << "\t\tis_draft = no\n";
	expected << "\t\tentered_into_force_on = 1330.1.1\n";
	expected << "\t\tbinding_period = { years = 5 }\n";
	expected << "\n";
	expected << "\t\tarticles_to_create = {\n";
	expected << "\t\t\t{\n";
	expected << "\t\t\t\tarticle = alliance\n";
	expected << "\t\t\t}\n";
	expected << "\t\t\t{\n";
	expected << "\t\t\t\tarticle = military_access\n";
	expected << "\t\t\t\tsource_country = c:DAN\n";
	expected << "\t\t\t\ttarget_country = c:SWE\n";
	expected << "\t\t\t}\n";
	expected << "\t\t}\n";
	expected << "\t}\n";
	expected << "\tif = {\n";
	expected << "\t\tlimit = {\n";
	expected << "\t\t\tOR = {\n";
	expected << "\t\t\t\thas_dlc_feature = foreign_investment\n";
	expected << "\t\t\t\thas_dlc_feature = mp1_treaties\n";
	expected << "\t\t\t}\n";
	expected << "\t\t}\n";
	expected << "\t\tcreate_treaty = {\n";
	expected << "\t\t\tfirst_country = c:GBR\n";
	expected << "\t\t\tsecond_country = c:POR\n";
	expected << "\n";
	expected << "\t\t\tis_draft = no\n";
	expected << "\t\t\tentered_into_force_on = 1834.4.22\n";
	expected << "\t\t\tbinding_period = { years = 10 }\n";
	expected << "\n";
	expected << "\t\t\tarticles_to_create = {\n";
	expected << "\t\t\t\t{\n";
	expected << "\t\t\t\t\tarticle = foreign_investment_rights\n";
	expected << "\t\t\t\t\tsource_country = c:POR\n";
	expected << "\t\t\t\t\ttarget_country = c:GBR\n";
	expected << "\t\t\t\t}\n";
	expected << "\t\t\t}\n";
	expected << "\t\t}\n";
	expected << "\t}\n";
	expected << "}\n";
	EXPECT_EQ(expected.str(), output.str());
}

TEST(Output_OutDiplomacyTests, TreatyPortsNameTheCedersPartOfTheState)
{
	V3::Treaty macau;
	macau.first = "CHI";
	macau.second = "POR";
	macau.articles = {{"treaty_port", "CHI", "POR", "STATE_GUANGDONG"}};

	std::stringstream output;
	OUT::outTreaties(output, {macau});

	EXPECT_THAT(output.str(), testing::HasSubstr("\t\t\t\tinputs = { { state = s:STATE_GUANGDONG.region_state:CHI } }\n"));
}
