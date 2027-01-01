#include "ClayManager/ClayManager.h"
#include "ClayManager/State/State.h"
#include "ClayManager/State/SubState.h"
#include "CommonFunctions.h"
#include "CountryManager/EU4Country.h"
#include "CountryTierMapper/CountryTierMapper.h"
#include "CultureMapper/CultureMapper.h"
#include "DatingData.h"
#include "Loaders/CultureLoader/CultureLoader.h"
#include "Loaders/DefinesLoader/PoliticalDefinesLoader.h"
#include "Loaders/LawLoader/LawLoader.h"
#include "Loaders/LocLoader/LocalizationLoader.h"
#include "Loaders/LocalizationLoader/EU4LocalizationLoader.h"
#include "Loaders/ReligionLoader/ReligionLoader.h"
#include "Loaders/TechLoader/TechLoader.h"
#include "PoliticalManager/Country/Country.h"
#include "PopulationSetupMapper/PopulationSetupMapper.h"
#include "ProvinceManager/EU4Province.h"
#include "ReligionMapper/ReligionMapper.h"
#include "TechSetupMapper/TechSetupMapper.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>
#include <sstream>

namespace
{
const auto modFS = commonItems::ModFilesystem("TestFiles/vic3installation/game", {});

// Everyone starts out 40% literate. Cultures: vculture1 is held at civLevel 50 with literacy 4, vculture2 is the west.
double literacyOf(const std::string& culture,
	 const std::string& religion,
	 const Configuration::STARTDATE startDate,
	 const Configuration::EUROCENTRISM eurocentrism = Configuration::EUROCENTRISM::EuroCentric)
{
	mappers::CultureMapper cultureMapper;
	std::stringstream westernization;
	westernization << "link = { westernization = 5 literacy = 4 traits = { heritage_trait_1 } }\n";
	westernization << "link = { westernization = 10 literacy = 5 traits = { heritage_trait_2 } }\n";
	cultureMapper.loadWesternizationRules(westernization);
	cultureMapper.loadCultureDefinitions(modFS);
	mappers::PopulationSetupMapper populationSetupMapper;
	std::stringstream setup("link = { effect = any_literacy literacy = 0 } link = { effect = any_wealth averagedev = 0 }");
	populationSetupMapper.loadMappingRules(setup);
	DatingData datingData;
	datingData.lastEU4Date = date("1650.1.1");

	std::stringstream input;
	input << "technology = { adm_tech = 90 dip_tech = 0 mil_tech = 0 }\n";
	input << "religion = " << religion << "\n";
	V3::Country country;
	country.setSourceCountry(std::make_shared<EU4::Country>("TAG", input));
	V3::ProcessedData data;
	data.cultures = {culture};
	country.setProcessedData(data);

	country.determineWesternizationWealthAndLiteracy(90,
		 0,
		 cultureMapper,
		 mappers::ReligionMapper(),
		 eurocentrism,
		 startDate,
		 datingData,
		 populationSetupMapper,
		 V3::PoliticalDefinesLoader());
	return country.getProcessedData().literacy;
}

std::shared_ptr<V3::SubState> makeSubState(const std::string& stateName)
{
	const auto state = std::make_shared<V3::State>();
	state->setStateName(stateName);
	return std::make_shared<V3::SubState>(state, V3::ProvinceMap{});
}

// A country that got this far in EU4, in a world whose leader is at 90 techs. Cultures: vculture1 scores 5 for westernization, vculture2 10.
V3::ProcessedData westernize(const std::string& culture,
	 const std::string& government,
	 const int techs,
	 const Configuration::EUROCENTRISM eurocentrism = Configuration::EUROCENTRISM::EuroCentric,
	 const bool landed = true)
{
	mappers::CultureMapper cultureMapper;
	std::stringstream westernization;
	westernization << "link = { westernization = 5 traits = { heritage_trait_1 } }\n";
	westernization << "link = { westernization = 10 traits = { heritage_trait_2 } }\n";
	cultureMapper.loadWesternizationRules(westernization);
	cultureMapper.loadCultureDefinitions(modFS);
	mappers::PopulationSetupMapper populationSetupMapper;
	std::stringstream setup("link = { effect = any_literacy literacy = 0 } link = { effect = any_wealth averagedev = 0 }");
	populationSetupMapper.loadMappingRules(setup);

	std::stringstream input;
	input << "technology = { adm_tech = " << techs << " dip_tech = 0 mil_tech = 0 }\n";
	input << "government = { " << government << " }\n";
	V3::Country country;
	country.setSourceCountry(std::make_shared<EU4::Country>("TAG", input));
	if (landed)
		country.addSubState(std::make_shared<V3::SubState>());
	V3::ProcessedData data;
	data.cultures = {culture};
	country.setProcessedData(data);

	country.determineWesternizationWealthAndLiteracy(90,
		 0,
		 cultureMapper,
		 mappers::ReligionMapper(),
		 eurocentrism,
		 Configuration::STARTDATE::Vanilla,
		 DatingData(),
		 populationSetupMapper,
		 V3::PoliticalDefinesLoader());
	return country.getProcessedData();
}

// Tibet, whose EU4 capital was in Lhasa.
V3::Country prepTibet(V3::ClayManager& clayManager)
{
	const auto lhasa = makeSubState("STATE_LHASA");
	lhasa->addHistoricalCapitals({"TIB"});
	clayManager.addSubState(lhasa);

	const auto eu4Tibet = std::make_shared<EU4::Country>();
	eu4Tibet->setTag("TIB");
	V3::Country tibet;
	tibet.setTag("TIB");
	tibet.setSourceCountry(eu4Tibet);
	return tibet;
}

void convert(V3::Country& country, const V3::ClayManager& clayManager)
{
	mappers::CultureMapper cultureMapper;
	country.convertFromEU4Country(clayManager, cultureMapper, {}, {}, {}, {}, {}, false);
}
} // namespace

TEST(V3World_CountryTests, DefaultsDefaultToDefaults)
{
	const V3::Country country;
	EXPECT_TRUE(country.getTag().empty());
	EXPECT_FALSE(country.getVanillaData());
	EXPECT_TRUE(country.getSubStates().empty());
	EXPECT_FALSE(country.getSourceCountry());
}

TEST(V3World_CountryTests, VanillaDataSpawnsEmptyWhenInitializedFromStream)
{
	std::stringstream input;
	V3::Country country;
	country.initializeCountry(input);

	ASSERT_TRUE(country.getVanillaData());
	EXPECT_TRUE(country.getVanillaData()->type.empty());
	EXPECT_TRUE(country.getVanillaData()->tier.empty());
	EXPECT_TRUE(country.getVanillaData()->cultures.empty());
	EXPECT_TRUE(country.getVanillaData()->religion.empty());
	EXPECT_TRUE(country.getVanillaData()->capitalStateName.empty());
	EXPECT_EQ(std::nullopt, country.getVanillaData()->color);
	EXPECT_FALSE(country.getVanillaData()->is_named_from_capital);
}

TEST(V3World_CountryTests, CountryCanBeInitializedViaVanillaData)
{
	std::stringstream input;
	input << "country_type = recognized\n ";
	input << "tier = empire\n ";
	input << "cultures = { cul1 cul2 }\n ";
	input << "religion = protestant\n ";
	input << "capital = STATE_TEST_1\n ";
	input << "color = {147 130 110}\n ";
	input << "is_named_from_capital = yes\n ";
	V3::Country country;
	country.initializeCountry(input);

	EXPECT_EQ("recognized", country.getVanillaData()->type);
	EXPECT_EQ("empire", country.getVanillaData()->tier);
	EXPECT_THAT(country.getVanillaData()->cultures, testing::UnorderedElementsAre("cul1", "cul2"));
	EXPECT_EQ("protestant", country.getVanillaData()->religion);
	EXPECT_EQ("STATE_TEST_1", country.getVanillaData()->capitalStateName);
	EXPECT_EQ(commonItems::Color(std::array{147, 130, 110}), country.getVanillaData()->color);
	EXPECT_TRUE(country.getVanillaData()->is_named_from_capital);
}

TEST(V3World_CountryTests, CountryTagCanBeSetAndGet)
{
	V3::Country country;
	country.setTag("TAG");
	EXPECT_EQ("TAG", country.getTag());
}

TEST(V3World_CountryTests, CountryCanImportColorFromEU4)
{
	const V3::ClayManager clayManager;

	V3::Country country;
	country.setTag("GAT");
	const auto srcCountry = std::make_shared<EU4::Country>();
	srcCountry->setTag("TAG");
	srcCountry->setMapColor(commonItems::Color(std::array{1, 2, 3}));
	country.setSourceCountry(srcCountry);

	mappers::CultureMapper culMapper;
	country.convertFromEU4Country(clayManager, culMapper, {}, {}, {}, {}, {}, false);

	EXPECT_TRUE(country.getProcessedData().color);
	EXPECT_EQ(commonItems::Color(std::array{1, 2, 3}), country.getProcessedData().color);
}

TEST(V3World_CountryTests, CountryWillOverrideEU4ColorWithVic3Color)
{
	const V3::ClayManager clayManager;

	std::stringstream input;
	input << "color = { 4 5 6 }";
	V3::Country country;
	country.initializeCountry(input);
	country.setTag("GAT");

	const auto srcCountry = std::make_shared<EU4::Country>();
	srcCountry->setTag("TAG");
	srcCountry->setMapColor(commonItems::Color(std::array{1, 2, 3}));
	country.setSourceCountry(srcCountry);

	mappers::CultureMapper culMapper;
	country.convertFromEU4Country(clayManager, culMapper, {}, {}, {}, {}, {}, false);

	EXPECT_TRUE(country.getProcessedData().color);
	EXPECT_EQ(commonItems::Color(std::array{4, 5, 6}), country.getProcessedData().color);
}

TEST(V3World_CountryTests, CountryWillNotOverrideVic3colorWithEU4ColorIfNone)
{
	const V3::ClayManager clayManager;

	std::stringstream input;
	input << "color = { 4 5 6 }";
	V3::Country country;
	country.initializeCountry(input);
	country.setTag("GAT");

	const auto srcCountry = std::make_shared<EU4::Country>();
	srcCountry->setTag("TAG");
	country.setSourceCountry(srcCountry);

	mappers::CultureMapper culMapper;
	country.convertFromEU4Country(clayManager, culMapper, {}, {}, {}, {}, {}, false);

	EXPECT_TRUE(country.getProcessedData().color);
	EXPECT_EQ(commonItems::Color(std::array{4, 5, 6}), country.getProcessedData().color);
}

TEST(V3World_CountryTests, TierComesFromEU4RankEvenIfVic3KnowsTheCountry)
{
	const V3::ClayManager clayManager;
	mappers::CultureMapper culMapper;
	mappers::CountryTierMapper tierMapper;
	tierMapper.loadMappingRules("TestFiles/configurables/country_tiers.txt");

	V3::Country france;
	std::stringstream vanilla("country_type = recognized tier = empire");
	france.initializeCountry(vanilla);
	const auto srcCountry = std::make_shared<EU4::Country>();
	srcCountry->setTag("FRA");
	srcCountry->setGovernmentRank(2);
	france.setSourceCountry(srcCountry);

	france.convertFromEU4Country(clayManager, culMapper, {}, {}, {}, {}, tierMapper, true);
	EXPECT_EQ("grand_principality", france.getProcessedData().tier); // a kingdom without any states is a small one.
}

TEST(V3World_CountryTests, DownTieringSparesOnlyVic3Empires)
{
	const V3::ClayManager clayManager;
	mappers::CultureMapper culMapper;
	mappers::CountryTierMapper tierMapper;
	tierMapper.loadMappingRules("TestFiles/configurables/country_tiers.txt");
	const auto srcCountry = std::make_shared<EU4::Country>();
	srcCountry->setGovernmentRank(3);

	// Decentralized World has a tribal China, but in Vic3 itself it's an empire.
	V3::Country china;
	std::stringstream decentralizedChina("country_type = decentralized tier = principality");
	std::stringstream vanillaChina("country_type = unrecognized tier = empire");
	china.initializeCountry(decentralizedChina);
	china.storeVanillaCountryType(vanillaChina);
	china.setSourceCountry(srcCountry);
	china.convertFromEU4Country(clayManager, culMapper, {}, {}, {}, {}, tierMapper, true);
	EXPECT_EQ("empire", china.getProcessedData().tier);

	V3::Country spain;
	std::stringstream vanillaSpain("country_type = recognized tier = kingdom");
	spain.initializeCountry(vanillaSpain);
	spain.setSourceCountry(srcCountry);
	spain.convertFromEU4Country(clayManager, culMapper, {}, {}, {}, {}, tierMapper, true);
	EXPECT_EQ("grand_principality", spain.getProcessedData().tier); // as a kingdom without any states

	V3::Country proudSpain; // not downtiered
	std::stringstream vanillaSpain2("country_type = recognized tier = kingdom");
	proudSpain.initializeCountry(vanillaSpain2);
	proudSpain.setSourceCountry(srcCountry);
	proudSpain.convertFromEU4Country(clayManager, culMapper, {}, {}, {}, {}, tierMapper, false);
	EXPECT_EQ("empire", proudSpain.getProcessedData().tier);
}

TEST(V3World_CountryTests, OnlyLandedCountriesWarnAboutMissingReligion)
{
	const auto logFor = [](const bool landed) {
		std::stringstream input;
		const auto thirteenColonies = std::make_shared<EU4::Country>("C07", input);
		if (landed)
			thirteenColonies->addProvince(std::make_shared<EU4::Province>());
		V3::Country country;
		country.setSourceCountry(thirteenColonies);
		const V3::ClayManager clayManager;
		mappers::CultureMapper cultureMapper;

		const std::stringstream log;
		std::streambuf* coutBuffer = std::cout.rdbuf();
		std::cout.rdbuf(log.rdbuf());
		country.convertFromEU4Country(clayManager, cultureMapper, {}, {}, {}, {}, {}, false);
		std::cout.rdbuf(coutBuffer);
		return log.str();
	};

	EXPECT_THAT(logFor(true), testing::HasSubstr("EU4 C07 had no religion!"));
	EXPECT_THAT(logFor(false), testing::Not(testing::HasSubstr("had no religion!")));
}

TEST(V3World_CountryTests, LocalizationsAreAvailable)
{
	const V3::ClayManager clayManager;

	const auto srcCountry = std::make_shared<EU4::Country>();
	srcCountry->setTag("TAG");
	srcCountry->setLocalizationName("english", "Name1");
	srcCountry->setLocalizationName("albanian", "Name2");
	srcCountry->setLocalizationName("alien", "Name3");
	srcCountry->setLocalizationAdjective("english", "Adj1");
	srcCountry->setLocalizationAdjective("albanian", "Adj2");
	srcCountry->setLocalizationAdjective("alien", "Adj3");

	V3::Country country;
	country.setTag("GAT");
	country.setSourceCountry(srcCountry);
	mappers::CultureMapper culMapper;
	country.convertFromEU4Country(clayManager, culMapper, {}, {}, {}, {}, {}, false);

	EXPECT_EQ("Name1", country.getName("english"));
	EXPECT_EQ("Name2", country.getName("albanian"));
	EXPECT_EQ("Name3", country.getName("alien"));
	EXPECT_EQ("Adj1", country.getAdjective("english"));
	EXPECT_EQ("Adj2", country.getAdjective("albanian"));
	EXPECT_EQ("Adj3", country.getAdjective("alien"));
}

TEST(V3World_CountryTests, MissingLocalizationsDefaultToEnglish)
{
	const V3::ClayManager clayManager;

	const auto srcCountry = std::make_shared<EU4::Country>();
	srcCountry->setTag("TAG");
	srcCountry->setLocalizationName("english", "Name1");
	srcCountry->setLocalizationAdjective("english", "Adj1");

	V3::Country country;
	country.setTag("GAT");
	country.setSourceCountry(srcCountry);
	mappers::CultureMapper culMapper;
	country.convertFromEU4Country(clayManager, culMapper, {}, {}, {}, {}, {}, false);

	EXPECT_EQ("Name1", country.getName("english"));
	EXPECT_EQ("Name1", country.getName("albanian"));
	EXPECT_EQ("Name1", country.getName("alien"));
	EXPECT_EQ("Adj1", country.getAdjective("english"));
	EXPECT_EQ("Adj1", country.getAdjective("albanian"));
	EXPECT_EQ("Adj1", country.getAdjective("alien"));
}

TEST(V3World_CountryTests, AbsentLocalizationsDefaultToTag)
{
	const V3::ClayManager clayManager;

	const auto srcCountry = std::make_shared<EU4::Country>();
	srcCountry->setTag("TAG");

	V3::Country country;
	country.setTag("GAT");
	country.setSourceCountry(srcCountry);
	mappers::CultureMapper culMapper;
	country.convertFromEU4Country(clayManager, culMapper, {}, {}, {}, {}, {}, false);

	EXPECT_EQ("GAT", country.getName("english"));
	EXPECT_EQ("GAT_ADJ", country.getAdjective("english"));
}

TEST(V3World_CountryTests, CountryCanSpeedCopyVanillaData)
{
	std::stringstream input;
	input << "country_type = recognized\n ";
	input << "tier = empire\n ";
	input << "cultures = { cul1 cul2 }\n ";
	input << "religion = protestant\n ";
	input << "capital = STATE_TEST_1\n ";
	input << "color = {147 130 110}\n ";
	input << "is_named_from_capital = yes\n ";
	V3::Country country;
	country.setTag("AAA");
	country.initializeCountry(input);

	V3::LocalizationLoader locLoader;
	std::stringstream locInput;
	locInput << commonItems::utf8BOM << "l_english:\n";
	locInput << " AAA: \"The country\"\n";
	locInput << " AAA_ADJ: \"The adjective\"\n";
	locLoader.scrapeStream(locInput, "english");

	country.copyVanillaData(locLoader, EU4::EU4LocalizationLoader());

	EXPECT_EQ("recognized", country.getProcessedData().type);
	EXPECT_EQ("empire", country.getProcessedData().tier);
	EXPECT_THAT(country.getProcessedData().cultures, testing::UnorderedElementsAre("cul1", "cul2"));
	EXPECT_EQ("protestant", country.getProcessedData().religion);
	EXPECT_EQ("STATE_TEST_1", country.getProcessedData().capitalStateName);
	EXPECT_EQ(commonItems::Color(std::array{147, 130, 110}), country.getProcessedData().color);
	EXPECT_TRUE(country.getProcessedData().is_named_from_capital);
	EXPECT_EQ("The country", country.getProcessedData().namesByLanguage.at("english"));
	EXPECT_EQ("The adjective", country.getProcessedData().adjectivesByLanguage.at("english"));
}

TEST(V3World_CountryTests, VanillaCapitalWeLostMovesToStateWeHold)
{
	std::stringstream input;
	input << "country_type = decentralized capital = STATE_TEST_1 is_named_from_capital = yes";
	V3::Country country;
	country.setTag("AAA");
	country.initializeCountry(input);
	country.addSubState(makeSubState("STATE_TEST_2"));

	country.copyVanillaData(V3::LocalizationLoader(), EU4::EU4LocalizationLoader());

	EXPECT_EQ("STATE_TEST_2", country.getProcessedData().capitalStateName);
	EXPECT_FALSE(country.getProcessedData().is_named_from_capital);
}

TEST(V3World_CountryTests, LostCapitalMovesToStateWeHold)
{
	V3::ClayManager clayManager;
	auto tibet = prepTibet(clayManager);
	tibet.addSubState(makeSubState("STATE_NGARI")); // someone took Lhasa

	convert(tibet, clayManager);

	EXPECT_EQ("STATE_NGARI", tibet.getProcessedData().capitalStateName);
}

TEST(V3World_CountryTests, SplitStateKeepsItsHistoricalCapital)
{
	V3::ClayManager clayManager;
	auto tibet = prepTibet(clayManager);
	tibet.addSubState(makeSubState("STATE_NGARI"));
	tibet.addSubState(makeSubState("STATE_LHASA")); // the capital's province is gone, but the rest of Lhasa is ours

	convert(tibet, clayManager);

	EXPECT_EQ("STATE_LHASA", tibet.getProcessedData().capitalStateName);
}

TEST(V3World_CountryTests, LandlessCountryKeepsItsHistoricalCapital)
{
	V3::ClayManager clayManager;
	auto tibet = prepTibet(clayManager);

	convert(tibet, clayManager);

	EXPECT_EQ("STATE_LHASA", tibet.getProcessedData().capitalStateName);
}

TEST(V3World_CountryTests, CountryWontSpeedCopyMissingVanillaData)
{
	V3::Country country;

	country.copyVanillaData(V3::LocalizationLoader(), EU4::EU4LocalizationLoader());

	EXPECT_TRUE(country.getProcessedData().type.empty());
	EXPECT_TRUE(country.getProcessedData().tier.empty());
	EXPECT_TRUE(country.getProcessedData().cultures.empty());
	EXPECT_TRUE(country.getProcessedData().religion.empty());
	EXPECT_TRUE(country.getProcessedData().capitalStateName.empty());
	EXPECT_FALSE(country.getProcessedData().color);
	EXPECT_FALSE(country.getProcessedData().is_named_from_capital);
}

TEST(V3World_CountryTests, PopCounterSumsSubStatePop)
{
	V3::Country country;
	std::vector<std::shared_ptr<V3::SubState>> substates;

	EXPECT_EQ(0, country.getPopCount());
	EXPECT_EQ(0, V3::Country::getPopCount(substates));

	auto sub0 = std::make_shared<V3::SubState>();
	auto sub1 = std::make_shared<V3::SubState>();

	V3::Pop pop0, pop1;
	pop0.setSize(1000);
	pop1.setSize(500);

	sub0->addPop(pop0);
	sub1->addPop(pop1);

	substates.push_back(sub0);
	substates.push_back(sub1);

	EXPECT_EQ(0, country.getPopCount());
	EXPECT_EQ(1500, V3::Country::getPopCount(substates));

	country.addSubState(sub0);
	country.addSubState(sub1);

	EXPECT_EQ(1500, country.getPopCount());
}

TEST(V3World_CountryTests, CultureBreakdownSumsSubStateCultures)
{
	V3::Country country;
	std::vector<std::shared_ptr<V3::SubState>> substates;

	EXPECT_EQ(0, country.getPopCount());
	EXPECT_EQ(0, V3::Country::getPopCount(substates));

	auto sub0 = std::make_shared<V3::SubState>();
	auto sub1 = std::make_shared<V3::SubState>();

	V3::Pop pop0("english", "", "", 1000);
	V3::Pop pop1("german", "", "", 500);
	V3::Pop pop2("english", "", "", 500);

	sub0->addPop(pop0);
	sub1->addPop(pop1);
	sub1->addPop(pop2);

	substates.push_back(sub0);
	substates.push_back(sub1);

	country.addSubState(sub0);
	country.addSubState(sub1);

	EXPECT_THAT(country.getCultureBreakdown(), testing::UnorderedElementsAre(testing::Pair("english", 0.75), testing::Pair("german", 0.25)));
}

TEST(V3World_CountryTests, InfrastructureFromCountryTech)
{
	V3::Country country;

	V3::TechLoader techLoader;
	techLoader.loadTechs(modFS);

	V3::ProcessedData data;
	data.techs.emplace("tech_1"); // Mult 20%, Max of 40
	data.techs.emplace("tech_2"); // Mult 5%, Max of 10
	data.techs.emplace("tech_4"); // No effect

	country.setProcessedData(data);

	EXPECT_EQ(50, country.getTechInfraCap(techLoader.getTechs()));
	EXPECT_DOUBLE_EQ(0.25, country.getTechInfraMult(techLoader.getTechs()));
}

TEST(V3World_CountryTests, GetGovernmentBuildingMaxCapacities)
{
	V3::Country country;

	V3::LawLoader lawLoader;
	lawLoader.loadLaws(modFS);

	V3::TechLoader techLoader;
	techLoader.loadTechs(modFS);


	V3::ProcessedData data;
	data.laws.emplace("law_2");	// None
	data.laws.emplace("law_3");	// 70 Barracks
	data.laws.emplace("law_4");	// 30 Barracks
	data.techs.emplace("tech_2"); // 15 Bases, 2 Ports
	data.techs.emplace("tech_3"); // None
	data.techs.emplace("tech_4"); // 10 Bases, 4 Ports

	country.setProcessedData(data);

	EXPECT_EQ(100, country.getGovBuildingMax("building_barracks", lawLoader.getLaws(), techLoader.getTechs()));
	EXPECT_EQ(25, country.getGovBuildingMax("building_naval_base", lawLoader.getLaws(), techLoader.getTechs()));
	EXPECT_EQ(6, country.getGovBuildingMax("building_port", lawLoader.getLaws(), techLoader.getTechs()));
}

TEST(V3World_CountryTests, YearCapFactorHitsCurve)
{
	EXPECT_NEAR(1, V3::Country::yearCapFactor(date("1836.1.1")), 0.01);
	EXPECT_NEAR(0.85, V3::Country::yearCapFactor(date("1821.1.1")), 0.01);
	EXPECT_NEAR(0.5, V3::Country::yearCapFactor(date("1750.1.1")), 0.01);
	EXPECT_NEAR(0.3, V3::Country::yearCapFactor(date("1650.1.1")), 0.015);
	EXPECT_NEAR(0.2, V3::Country::yearCapFactor(date("1490.1.1")), 0.01);
	EXPECT_NEAR(0.15, V3::Country::yearCapFactor(date("1350.1.1")), 0.01);
}

TEST(V3World_CountryTests, HasAnyOfLawUnlockingIsTrueIfAnyOfLawsArePresent)
{
	V3::Country country;

	V3::ProcessedData data;
	data.laws.emplace("law_2");
	data.laws.emplace("law_3");
	data.laws.emplace("law_4");

	country.setProcessedData(data);

	EXPECT_TRUE(country.hasAnyOfLawUnlocking({"law_2"}));
	EXPECT_TRUE(country.hasAnyOfLawUnlocking({"law_1", "law_2"}));
	EXPECT_TRUE(country.hasAnyOfLawUnlocking({"law_2", "law_3"}));
}

TEST(V3World_CountryTests, HasAnyOfLawUnlockingIsTrueIfLawsAreEmpty)
{
	V3::Country country;

	V3::ProcessedData data;
	data.laws.emplace("law_2");
	data.laws.emplace("law_3");
	data.laws.emplace("law_4");

	country.setProcessedData(data);

	EXPECT_TRUE(country.hasAnyOfLawUnlocking({}));
}

TEST(V3World_CountryTests, HasAnyOfLawUnlockingFalseIfNoneOfLawsPresent)
{
	V3::Country country;

	V3::ProcessedData data;
	data.laws.emplace("law_2");
	data.laws.emplace("law_3");
	data.laws.emplace("law_4");

	country.setProcessedData(data);

	EXPECT_FALSE(country.hasAnyOfLawUnlocking({"law_1"}));
	EXPECT_FALSE(country.hasAnyOfLawUnlocking({"law_1", "law_5"}));
}

TEST(V3World_CountryTests, HasAnyOfLawBlockingTrueIfAnyOfLawsArePresent)
{
	V3::Country country;

	V3::ProcessedData data;
	data.laws.emplace("law_2");
	data.laws.emplace("law_3");
	data.laws.emplace("law_4");

	country.setProcessedData(data);

	EXPECT_TRUE(country.hasAnyOfLawBlocking({"law_2"}));
	EXPECT_TRUE(country.hasAnyOfLawBlocking({"law_1", "law_2"}));
	EXPECT_TRUE(country.hasAnyOfLawBlocking({"law_2", "law_3"}));
}

TEST(V3World_CountryTests, HasAnyOfLawBlockingFalseIfLawsAreEmpty)
{
	V3::Country country;

	V3::ProcessedData data;

	country.setProcessedData(data);

	EXPECT_FALSE(country.hasAnyOfLawBlocking({}));
}

TEST(V3World_CountryTests, HasAnyOfLawBlockingFalseIfNoneOfLawsPresent)
{
	V3::Country country;

	V3::ProcessedData data;
	data.laws.emplace("law_2");
	data.laws.emplace("law_3");
	data.laws.emplace("law_4");

	country.setProcessedData(data);

	EXPECT_FALSE(country.hasAnyOfLawBlocking({"law_1"}));
	EXPECT_FALSE(country.hasAnyOfLawBlocking({"law_1", "law_5"}));
}

TEST(V3World_CountryTests, GetCultureBreakdownReturnsPopulationFractions)
{
	V3::Country country;

	std::shared_ptr<V3::SubState> subState = std::make_shared<V3::SubState>();
	subState->addPop(V3::Pop("german", "no_religion", "", 650));
	subState->addPop(V3::Pop("khmer", "crusader_kings_two", "", 250));

	std::shared_ptr<V3::SubState> subState2 = std::make_shared<V3::SubState>();
	subState2->addPop(V3::Pop("english", "no_religion", "", 100));

	country.addSubState(subState);
	country.addSubState(subState2);

	EXPECT_THAT(country.getCultureBreakdown(),
		 testing::UnorderedElementsAre(testing::Pair("german", 0.65), testing::Pair("khmer", 0.25), testing::Pair("english", 0.1)));
}

TEST(V3World_CountryTests, GetJobBreakdownReturnsPopTypeFractions)
{
	V3::Country country;

	std::shared_ptr<V3::SubState> subState = std::make_shared<V3::SubState>();
	subState->addJob("peasants", 500);
	subState->addJob("machinists", 400);
	subState->addPop(V3::Pop("german", "no_religion", "", 650));
	subState->addPop(V3::Pop("khmer", "crusader_kings_two", "", 250));


	std::shared_ptr<V3::SubState> subState2 = std::make_shared<V3::SubState>();
	subState2->addJob("laborers", 100);
	subState2->addPop(V3::Pop("english", "no_religion", "", 100));

	country.addSubState(subState);
	country.addSubState(subState2);

	EXPECT_THAT(country.getJobBreakdown(),
		 testing::UnorderedElementsAre(testing::Pair("peasants", 0.5), testing::Pair("machinists", 0.4), testing::Pair("laborers", 0.1)));
}

namespace
{
std::shared_ptr<V3::Country> silkTestCountry(const std::string& arableResources)
{
	auto state = std::make_shared<V3::State>();
	state->setStateName("STATE_CAPITAL");
	std::stringstream stateInput;
	stateInput << "arable_resources = { " << arableResources << " }";
	state->loadState(stateInput);
	auto subState = std::make_shared<V3::SubState>(state, V3::ProvinceMap{});

	auto country = std::make_shared<V3::Country>();
	country->setSubStates({subState});
	V3::ProcessedData data;
	data.capitalStateName = "STATE_CAPITAL";
	country->setProcessedData(data);
	return country;
}
} // namespace

TEST(V3World_CountryTests, SericultureGoesToCountriesWhoseCapitalCanGrowSilk)
{
	const mappers::TechSetupMapper techSetupMapper;
	const auto silkCountry = silkTestCountry("\"building_rice_farm\" \"building_silk_plantation\"");
	const auto riceCountry = silkTestCountry("\"building_rice_farm\"");

	silkCountry->setTechs(techSetupMapper, 0, 0, 0);
	riceCountry->setTechs(techSetupMapper, 0, 0, 0);

	EXPECT_TRUE(silkCountry->getProcessedData().techs.contains("sericulture")); // can't be researched in 1.15, so we hand it out.
	EXPECT_FALSE(riceCountry->getProcessedData().techs.contains("sericulture"));
}

TEST(V3World_CountryTests, RelationsStayWithinVic3Bounds)
{
	V3::Country country;
	auto& relation = country.getRelation("AAA");

	relation.increaseRelations(-100); // mutual EU4 rivals hit the same relation twice.
	relation.increaseRelations(-100);
	EXPECT_EQ(-100, relation.getRelations());

	relation.setRelations(250);
	EXPECT_EQ(100, relation.getRelations());
}

TEST(V3World_CountryTests, EurocentrismCapsCivLevelButNeverRaisesIt)
{
	const std::string monarchy = "government = monarchy";

	// 6 techs behind the leader is 100, every further one takes 4.
	EXPECT_DOUBLE_EQ(50, westernize("vculture1", monarchy, 84).civLevel);  // as good as the west, capped by the culture's 5.
	EXPECT_DOUBLE_EQ(44, westernize("vculture1", monarchy, 70).civLevel);  // below the cap, stays put
	EXPECT_DOUBLE_EQ(4, westernize("vculture1", monarchy, 60).civLevel);	  // far behind, and stays there
	EXPECT_DOUBLE_EQ(100, westernize("vculture2", monarchy, 60).civLevel); // the west is the west

	// Without eurocentrism, tech is all there is.
	EXPECT_DOUBLE_EQ(100, westernize("vculture1", monarchy, 84, Configuration::EUROCENTRISM::VanillaImport).civLevel);
	EXPECT_DOUBLE_EQ(4, westernize("vculture2", monarchy, 60, Configuration::EUROCENTRISM::VanillaImport).civLevel);
}

TEST(V3World_CountryTests, OnlyTribesBecomeDecentralized)
{
	const auto typeOf = [](const std::string& government, const int techs, const bool landed = true) {
		return westernize("vculture1", government, techs, Configuration::EUROCENTRISM::EuroCentric, landed).type;
	};
	const std::string horde = "government = tribal reform_stack = { reforms = { tribe_mechanic steppe_horde } }";

	EXPECT_EQ("decentralized", typeOf("government = tribal", 60));
	EXPECT_EQ("decentralized", typeOf("government = native", 60));
	EXPECT_EQ("unrecognized", typeOf("government = tribal", 70)); // tribes that kept up are countries
	EXPECT_EQ("unrecognized", typeOf("government = monarchy", 60));
	EXPECT_EQ("unrecognized", typeOf("government = republic", 60));
	EXPECT_EQ("unrecognized", typeOf("government = theocracy", 60));
	EXPECT_EQ("unrecognized", typeOf(horde, 60));
	EXPECT_EQ("unrecognized", typeOf("government = tribal", 60, false)); // landless, they return as a country if released
}

TEST(V3World_CountryTests, OnlyElectedRulersLeadTheirInterestGroup)
{
	// Vic3 1.15 at start: "The ruler of Haiti is scripted to be Francisco Xavier de Sequeira but that character does not lead the interest
	// group of Intelligentsia that they belong to, which is required under Presidential Elective", and under Parliamentary Elective the
	// ruler "should actually be" the leader of the strongest governing group.
	const V3::PoliticalDefinesLoader defines; // franchise laws and electing cultures as political_defines.txt has them
	const auto rulerFor = [&defines](const std::set<std::string>& laws, const std::string& interestGroup, const std::string& culture = "swedish") {
		V3::Character ruler;
		ruler.ruler = true;
		ruler.interestGroup = interestGroup;
		V3::Character general; // not the ruler, stays a plain member.
		general.general = true;
		general.interestGroup = "ig_armed_forces";
		V3::ProcessedData data;
		data.laws = laws;
		data.cultures = {culture};
		data.characters = {ruler, general};
		V3::Country country;
		country.setProcessedData(data);
		country.electRuler(defines);
		EXPECT_FALSE(country.getProcessedData().characters.at(1).igLeader);
		return country.getProcessedData().characters.at(0);
	};

	const auto king = rulerFor({"law_monarchy", "law_census_voting"}, "ig_devout");
	EXPECT_TRUE(king.ruler);
	EXPECT_FALSE(king.igLeader);
	const auto president = rulerFor({"law_presidential_republic", "law_wealth_voting"}, "ig_industrialists");
	EXPECT_TRUE(president.ruler);
	EXPECT_TRUE(president.igLeader);
	EXPECT_EQ("ig_industrialists", president.interestGroup);
	const auto oligarch = rulerFor({"law_presidential_republic", "law_oligarchy"}, "ig_industrialists"); // no votes, a presidential oligarchy
	EXPECT_TRUE(oligarch.ruler);
	EXPECT_FALSE(oligarch.igLeader);
	const auto candidate = rulerFor({"law_parliamentary_republic", "law_landed_voting"}, "ig_devout"); // the game seats the strongest leader
	EXPECT_FALSE(candidate.ruler);
	EXPECT_TRUE(candidate.igLeader);
	const auto doge = rulerFor({"law_parliamentary_republic", "law_oligarchy"}, "ig_devout");
	EXPECT_TRUE(doge.ruler);
	EXPECT_FALSE(doge.igLeader);
	const auto american = rulerFor({"law_parliamentary_republic", "law_oligarchy"}, "ig_devout", "yankee"); // they elect anyway
	EXPECT_FALSE(american.ruler);
	EXPECT_TRUE(american.igLeader);
}

TEST(V3World_CountryTests, ElectedRulersWithoutAnInterestGroupLeadTheDefaultOne)
{
	V3::PoliticalDefinesLoader defines;
	std::stringstream input("elected_ruler_interest_group = ig_petty_bourgeoisie");
	defines.loadPoliticalDefines(input);
	const auto groupFor = [&defines](const std::string& governance) {
		V3::Character ruler;
		ruler.ruler = true;
		V3::ProcessedData data;
		data.laws = {governance, "law_landed_voting"};
		data.characters = {ruler};
		V3::Country country;
		country.setProcessedData(data);
		country.electRuler(defines);
		return country.getProcessedData().characters.at(0).interestGroup;
	};

	EXPECT_EQ("ig_petty_bourgeoisie", groupFor("law_presidential_republic"));
	EXPECT_EQ("ig_petty_bourgeoisie", groupFor("law_parliamentary_republic"));
	EXPECT_EQ("", groupFor("law_monarchy")); // the game picks one for kings.
}

TEST(V3World_CountryTests, SecessionNationGoesByADeadCountrysNameColorAndRank)
{
	V3::Country country;
	country.setTag("X01");
	std::stringstream deadInput;
	const auto poland = std::make_shared<EU4::Country>("POL", deadInput);
	poland->setGovernmentRank(2);
	poland->setMapColor(commonItems::Color(std::array{220, 20, 60}));
	poland->setLocalizationName("english", "Poland");
	poland->setLocalizationAdjective("english", "Polish");
	poland->setLocalizationName("french", "Pologne");
	mappers::CountryTierMapper countryTierMapper;
	countryTierMapper.loadMappingRules("TestFiles/configurables/country_tiers.txt");

	country.generateSecessionNationData(poland, countryTierMapper, 6, "Greater Poland", "polish", commonItems::Color(std::array{1, 2, 3}));

	EXPECT_EQ("Poland", country.getName("english"));
	EXPECT_EQ("Pologne", country.getName("french"));
	EXPECT_EQ("Polish", country.getAdjective("english"));
	EXPECT_EQ(commonItems::Color(std::array{220, 20, 60}), *country.getProcessedData().color);
	EXPECT_EQ("kingdom", country.getProcessedData().tier); // a kingdom of 6 states.
}

TEST(V3World_CountryTests, SecessionNationWithoutADeadCountryGoesByTheFallbacks)
{
	V3::Country country;
	country.setTag("X01");

	country.generateSecessionNationData(nullptr, mappers::CountryTierMapper(), 1, "Catalonia", "Catalan", commonItems::Color(std::array{1, 2, 3}));

	EXPECT_EQ("Catalonia", country.getName("english"));
	EXPECT_EQ("Catalan", country.getAdjective("english"));
	EXPECT_EQ(commonItems::Color(std::array{1, 2, 3}), *country.getProcessedData().color);
	EXPECT_EQ("principality", country.getProcessedData().tier);

	V3::Country colorless;
	colorless.setTag("X02");
	colorless.generateSecessionNationData(nullptr, mappers::CountryTierMapper(), 1, "Catalonia", "Catalan", std::nullopt);
	EXPECT_TRUE(colorless.getProcessedData().color); // painted ourselves, or the game would paint it black.
}

TEST(V3World_CountryTests, AdministrationsCoverTheTargetAndNoMore)
{
	const auto countLevels = [](const double target) {
		const auto state = std::make_shared<V3::State>();
		const auto subState = std::make_shared<V3::SubState>(state, V3::ProvinceMap{});
		subState->setIncorporated(true);
		subState->addPop(V3::Pop("culture", "religion", "peasants", 1000));
		V3::Country country;
		country.addSubState(subState);
		V3::Building admin;
		admin.setName("building_government_administration");
		country.distributeGovAdmins(target, 50, {}, admin);

		int levels = 0;
		for (const auto& building: subState->getBuildings())
			levels += building->getLevel();
		return levels;
	};

	EXPECT_EQ(0, countLevels(-80)); // the free bureaucracy is enough.
	EXPECT_EQ(0, countLevels(0));
	EXPECT_EQ(1, countLevels(10));
	EXPECT_EQ(1, countLevels(50));
	EXPECT_EQ(2, countLevels(60));
	EXPECT_EQ(2, countLevels(100));
}

TEST(V3World_CountryTests, EurocentrismLimitsLiteracyAtAnyStartDate)
{
	using enum Configuration::STARTDATE;

	EXPECT_NEAR(0.4, literacyOf("vculture2", "catholic", Vanilla), 0.001);	 // the west keeps all of it.
	EXPECT_NEAR(0.128, literacyOf("vculture1", "catholic", Vanilla), 0.001); // x 0.9 for the culture, x 0.355 for civLevel 50
	EXPECT_NEAR(0.36, literacyOf("vculture1", "shinto", Vanilla), 0.001);	 // japan-likes only lose the culture's share.

	// Without eurocentrism, someone as advanced as the west is as literate.
	EXPECT_NEAR(0.4, literacyOf("vculture1", "catholic", Vanilla, Configuration::EUROCENTRISM::VanillaImport), 0.001);
}

TEST(V3World_CountryTests, OnlyEarlierStartsLoseLiteracyToTheirDate)
{
	using enum Configuration::STARTDATE;

	const auto west = literacyOf("vculture2", "catholic", Dynamic);
	EXPECT_LT(west, literacyOf("vculture2", "catholic", Vanilla));
	EXPECT_NEAR(0.128 / 0.4, literacyOf("vculture1", "catholic", Dynamic) / west, 0.001); // the date takes the same share from everyone.
}
