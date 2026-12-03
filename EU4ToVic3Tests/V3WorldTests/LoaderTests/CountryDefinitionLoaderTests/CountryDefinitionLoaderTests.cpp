#include "Loaders/CountryDefinitionLoader/CountryDefinitionLoader.h"
#include "PoliticalManager/Country/Country.h"
#include "gtest/gtest.h"
#include <sstream>

namespace
{
const auto modFS = commonItems::ModFilesystem("TestFiles/vic3installation/game", {});
}

TEST(V3World_CountryDefinitionLoaderTests, CountryDefinitionLoaderCanLoadCountries)
{
	V3::CountryDefinitionLoader countryLoader;
	EXPECT_EQ(0, countryLoader.getCountries().size());
	countryLoader.loadCommonCountries(modFS);
	ASSERT_EQ(4, countryLoader.getCountries().size());

	const auto& country1 = countryLoader.getCountries().at("TAG");
	const auto& country2 = countryLoader.getCountries().at("GAT");
	const auto& country3 = countryLoader.getCountries().at("TGA");
	const auto& country4 = countryLoader.getCountries().at("CCC");

	EXPECT_EQ("TAG", country1->getTag());
	EXPECT_EQ("GAT", country2->getTag());
	EXPECT_EQ("TGA", country3->getTag());
	EXPECT_EQ("CCC", country4->getTag());
}

TEST(V3World_CountryDefinitionLoaderTests, nonTXTfilesAreIgnored)
{
	V3::CountryDefinitionLoader countryLoader;
	EXPECT_EQ(0, countryLoader.getCountries().size());
	countryLoader.loadCommonCountries(modFS);

	EXPECT_FALSE(countryLoader.getCountries().contains("IGN"));
}

TEST(V3World_CountryDefinitionLoaderTests, vanillaCountryTypeSurvivesHsv360Colors)
{
	// Vic3 1.15 writes some colors as hsv360 { }. ignoreItem does not know hsv360 and used to eat the rest of the definition,
	// so the country type stored on reload went missing for every country after the first hsv360 color.
	V3::Country country;
	std::stringstream definition;
	definition << "color = { 1 2 3 }\n";
	country.initializeCountry(definition);

	std::stringstream vanilla;
	vanilla << "color = hsv360 { 205 60 60 }\n";
	vanilla << "primary_unit_color = hsv360 { 0 0 100 }\n";
	vanilla << "secondary_unit_color = rgb { 1 2 3 }\n";
	vanilla << "tertiary_unit_color = hsv { 0.5 0.5 0.5 }\n";
	vanilla << "country_type = colonial\n";
	country.storeVanillaCountryType(vanilla);

	ASSERT_TRUE(country.getVanillaData());
	EXPECT_EQ("colonial", country.getVanillaData()->vanillaType);
}
