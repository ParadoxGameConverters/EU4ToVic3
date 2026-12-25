#include "ClayManager/ClayManager.h"
#include "CountryManager/EU4Country.h"
#include "CultureMapper/CultureMapper.h"
#include "IGIdeologiesMapper/IGIdeologiesMapping.h"
#include "PoliticalManager/Country/Country.h"
#include "ReligionMapper/ReligionMapper.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

namespace
{
const auto modFS = commonItems::ModFilesystem("TestFiles/vic3installation/game", {});

V3::Country prepCountry(const std::string& eu4Script = {})
{
	std::stringstream input(eu4Script);
	V3::Country country;
	country.setTag("TAG");
	country.setSourceCountry(std::make_shared<EU4::Country>("TAG", input));
	return country;
}

// Whether the mapping applies to the country: it only ever adds an ideology when it does.
bool matches(const std::string& rules,
	 const V3::Country& country,
	 const mappers::CultureMapper& cultureMapper = {},
	 const mappers::ReligionMapper& religionMapper = {},
	 const V3::ClayManager& clayManager = {})
{
	std::stringstream input(rules + " ig_landowners = add:ideology_test");
	const mappers::IGIdeologiesMapping mapping(input);
	return !mapping.alterIdeologyMods({}, country, cultureMapper, religionMapper, clayManager).empty();
}

mappers::CultureMapper prepCultureMapper()
{
	mappers::CultureMapper cultureMapper;
	mappers::CultureDef first;
	first.heritage = "heritage_1";
	first.language = "language_1";
	first.traditions = {"tradition_1"};
	mappers::CultureDef second;
	second.heritage = "heritage_2";
	second.language = "language_2";
	second.traditions = {"tradition_2", "tradition_3"};
	cultureMapper.setV3CultureDefinitions({{"culture_1", first}, {"culture_2", second}});
	return cultureMapper;
}

V3::ClayManager prepClayManager()
{
	V3::ClayManager clayManager;
	clayManager.initializeVanillaStates(modFS);
	clayManager.initializeSuperRegions(modFS);
	clayManager.loadStatesIntoSuperRegions();
	return clayManager;
}
} // namespace

TEST(Mappers_IGIdeologiesMappingTests, EmptyLinkAltersNothing)
{
	std::map<std::string, mappers::IGIdeologyMod> mods;

	std::stringstream input;
	const mappers::IGIdeologiesMapping mapping(input);

	const auto country = std::make_shared<V3::Country>();
	const auto eu4Country = std::make_shared<EU4::Country>();
	country->setSourceCountry(eu4Country);

	mods = mapping.alterIdeologyMods(mods, *country, {}, {}, {});

	EXPECT_TRUE(mods.empty());
}

TEST(Mappers_IGIdeologiesMappingTests, LinkCanAlterMods)
{
	std::map<std::string, mappers::IGIdeologyMod> mods;

	std::stringstream input;
	input << "culturetrait = yamato eu4gov = monarchy eu4gov = theocracy ig_armed_forces = add:ideology_bakufu ig_armed_forces = add:ideology_paternalistic";
	const mappers::IGIdeologiesMapping mapping(input);

	// prep gov
	std::stringstream eu4input;
	eu4input << "government = { government = monarchy }";
	const auto eu4Country = std::make_shared<EU4::Country>("TAG", eu4input);

	// prep culture
	auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);
	V3::ProcessedData data;
	data.cultures = {"japanese", "russian"};
	country->setProcessedData(data);

	// prep cultural trait
	mappers::CultureMapper culMapper;
	mappers::CultureDef def;
	def.name = "japanese";
	def.heritage = "yamato";
	culMapper.setV3CultureDefinitions({std::pair("japanese", def)});

	// match
	mods = mapping.alterIdeologyMods(mods, *country, culMapper, {}, {});

	ASSERT_EQ(1, mods.size());
	EXPECT_THAT(mods.at("ig_armed_forces").addedIdeologies, testing::UnorderedElementsAre("ideology_bakufu", "ideology_paternalistic"));
}

TEST(Mappers_IGIdeologiesMappingTests, LinkCanNullifyExistingMods)
{
	std::map<std::string, mappers::IGIdeologyMod> mods;
	mods.emplace("ig_armed_forces", mappers::IGIdeologyMod());
	mods.at("ig_armed_forces").removedIdeologies.emplace("ideology_bakufu");

	std::stringstream input;
	input << "culturetrait = yamato eu4gov = monarchy eu4gov = theocracy ig_armed_forces = add:ideology_bakufu ig_armed_forces = add:ideology_paternalistic";
	const mappers::IGIdeologiesMapping mapping(input);

	// prep gov
	std::stringstream eu4input;
	eu4input << "government = { government = monarchy }";
	const auto eu4Country = std::make_shared<EU4::Country>("TAG", eu4input);

	// prep culture
	auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);
	V3::ProcessedData data;
	data.cultures = {"japanese"};
	country->setProcessedData(data);

	// prep cultural trait
	mappers::CultureMapper culMapper;
	mappers::CultureDef def;
	def.name = "japanese";
	def.heritage = "yamato";
	culMapper.setV3CultureDefinitions({std::pair("japanese", def)});

	// match
	mods = mapping.alterIdeologyMods(mods, *country, culMapper, {}, {});

	ASSERT_EQ(1, mods.size());
	EXPECT_THAT(mods.at("ig_armed_forces").addedIdeologies, testing::UnorderedElementsAre("ideology_paternalistic"));
}

TEST(Mappers_IGIdeologiesMappingTests, CountriesWithoutEU4SourceNeverMatch)
{
	EXPECT_TRUE(matches("", prepCountry()));
	EXPECT_FALSE(matches("", V3::Country()));
}

TEST(Mappers_IGIdeologiesMappingTests, EachKindOfCultureTraitMustBeFoundInSomeCulture)
{
	const auto cultureMapper = prepCultureMapper();
	auto country = prepCountry();
	auto data = country.getProcessedData();
	data.cultures = {"culture_1", "culture_2", "undefined_culture"};
	country.setProcessedData(data);

	// Heritage from one culture, language and tradition from the other will do.
	EXPECT_TRUE(matches("heritage = heritage_2 language = language_1 tradition = tradition_3", country, cultureMapper));
	EXPECT_TRUE(matches("heritage = heritage_3 heritage = heritage_1", country, cultureMapper));
	EXPECT_FALSE(matches("heritage = heritage_2 language = language_3", country, cultureMapper));
	EXPECT_FALSE(matches("tradition = tradition_4", country, cultureMapper));
}

TEST(Mappers_IGIdeologiesMappingTests, CulturesWithoutDefinitionsHaveNoTraits)
{
	const auto cultureMapper = prepCultureMapper();
	auto country = prepCountry();
	auto data = country.getProcessedData();
	data.cultures = {"undefined_culture"};
	country.setProcessedData(data);

	EXPECT_FALSE(matches("heritage = heritage_1", country, cultureMapper));
}

TEST(Mappers_IGIdeologiesMappingTests, EU4ReligionGovernmentIdeasAndReformsMustAllHold)
{
	auto country = prepCountry("religion = catholic government = { government = monarchy }");
	country.getSourceCountry()->setNationalIdeas({"naval_ideas"});
	country.getSourceCountry()->setReforms({"magna_carta_reform"});

	EXPECT_TRUE(matches("eu4religion = orthodox eu4religion = catholic", country));
	EXPECT_FALSE(matches("eu4religion = orthodox", country));
	EXPECT_TRUE(matches("eu4gov = monarchy eu4idea = naval_ideas eu4reform = other_reform eu4reform = magna_carta_reform", country));
	EXPECT_FALSE(matches("eu4gov = republic eu4idea = naval_ideas", country));
	EXPECT_FALSE(matches("eu4idea = naval_ideas eu4reform = other_reform", country));
	EXPECT_FALSE(matches("eu4idea = trade_ideas eu4reform = magna_carta_reform", country));
}

TEST(Mappers_IGIdeologiesMappingTests, ColoniesAndEmperorsCanBeAskedForEitherWay)
{
	auto colony = prepCountry();
	colony.getSourceCountry()->setColony(true);
	auto bohemia = prepCountry();
	bohemia.getSourceCountry()->setEmperor(true);

	EXPECT_TRUE(matches("colony = yes", colony));
	EXPECT_FALSE(matches("colony = no", colony));
	EXPECT_TRUE(matches("colony = no hremperor = yes eoc = no", bohemia));
	EXPECT_FALSE(matches("eoc = yes", bohemia));
	EXPECT_FALSE(matches("hremperor = no", bohemia));
}

TEST(Mappers_IGIdeologiesMappingTests, AnyListedCapitalRegionOrLawWillDo)
{
	const auto clayManager = prepClayManager();
	auto country = prepCountry();
	auto data = country.getProcessedData();
	data.capitalStateName = "STATE_TEST_LAND1";
	data.laws = {"law_monarchy"};
	country.setProcessedData(data);

	EXPECT_TRUE(matches("capital = region_c capital = region_a", country, {}, {}, clayManager));
	EXPECT_FALSE(matches("capital = region_c", country, {}, {}, clayManager));
	EXPECT_TRUE(matches("law = law_theocracy law = law_monarchy", country));
	EXPECT_FALSE(matches("law = law_theocracy", country));
}
