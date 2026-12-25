#include "ClayManager/ClayManager.h"
#include "ClayManager/State/Province.h"
#include "ClayManager/State/State.h"
#include "ClayManager/State/SubState.h"
#include "CountryManager/EU4Country.h"
#include "CountryMapper/CountryMapper.h"
#include "CultureLoader/CultureLoader.h"
#include "CultureMapper/CultureMapper.h"
#include "DiplomacyParser/EU4Agreement.h"
#include "Loaders/LocLoader/LocalizationLoader.h"
#include "LocalizationLoader/EU4LocalizationLoader.h"
#include "PoliticalManager/Country/Country.h"
#include "PoliticalManager/PoliticalManager.h"
#include "PopManager/PopManager.h"
#include "ProvinceManager/ProvinceManager.h"
#include "ProvinceMapper/ProvinceMapper.h"
#include "ReligionLoader/ReligionLoader.h"
#include "ReligionMapper/ReligionMapper.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>
#include <ranges>

namespace
{
const auto modFS = commonItems::ModFilesystem("TestFiles/vic3installation/game", {});
const auto eu4FS = commonItems::ModFilesystem("TestFiles/eu4installation", {});
const auto conversionDate = date("1821.1.3");

std::tuple<V3::PoliticalManager, V3::PopManager, mappers::CultureMapper, mappers::ReligionMapper, V3::ClayManager, EU4::CultureLoader, EU4::ReligionLoader>
prepMappers()
{
	EU4::DefaultMapParser defaults;
	defaults.loadDefaultMap(eu4FS);
	EU4::DefinitionScraper definitions;
	definitions.loadDefinitions(eu4FS);
	EU4::RegionManager regionMapper;
	regionMapper.loadRegions(eu4FS);

	std::stringstream provinceStream;
	provinceStream << "-1={}\n";																																		// sea, no ownership
	provinceStream << "-2={ owner = TA2 base_tax=10 base_production=10 base_manpower=10 culture = culture1 religion = catholic }\n"; // substate TA-2&3
	provinceStream << "-3={ owner = TA3 base_tax=1 base_production=1 base_manpower=1 culture = culture2 religion = protestant }\n";	// substate TA-2&3
	provinceStream << "-4={}\n";																																		// irrelevant
	provinceStream << "-5={}\n";																																		// irrelevant
	provinceStream << "-6={}\n";																																		// irrelevant
	provinceStream << "-7={}\n";																																		// irrelevant
	provinceStream << "-8={}\n";																																		// irrelevant
	provinceStream << "-9={ owner = TA9 base_tax=1 base_production=1 base_manpower=1 culture = culture3 religion = anglican }\n";		// substate TA-9
	provinceStream << "-10={}\n";																																		// irrelevant
	EU4::ProvinceManager provinceManager;
	provinceManager.loadProvinces(provinceStream);
	provinceManager.loadDefaultMapParser(defaults);
	provinceManager.loadDefinitionScraper(definitions);
	provinceManager.classifyProvinces(regionMapper);
	provinceManager.buildProvinceWeights({});
	provinceManager.buildPopRatios({}, false);

	mappers::ProvinceMapper provinceMapper;
	provinceMapper.loadProvinceMappings("TestFiles/configurables/province_mappings_chunks.txt");

	V3::ClayManager clayManager;
	clayManager.initializeVanillaStates(modFS);
	clayManager.loadTerrainsIntoProvinces(modFS);
	clayManager.initializeSuperRegions(modFS);
	clayManager.loadStatesIntoSuperRegions();

	clayManager.generateChunks(provinceMapper, provinceManager);

	std::stringstream countryStream;
	const auto ta2 = std::make_shared<EU4::Country>("TA2", countryStream);
	const auto ta3 = std::make_shared<EU4::Country>("TA3", countryStream);
	const auto ta9 = std::make_shared<EU4::Country>("TA9", countryStream);
	const std::map<std::string, std::shared_ptr<EU4::Country>> countries = {{"TA2", ta2}, {"TA3", ta3}, {"TA9", ta9}};
	clayManager.unDisputeChunkOwnership(countries);
	clayManager.splitChunksIntoSubStates();

	auto countryMapper = std::make_shared<mappers::CountryMapper>();
	countryMapper->loadMappingRules("TestFiles/configurables/country_mappings.txt");
	V3::PoliticalManager politicalManager;
	politicalManager.loadCountryMapper(countryMapper);
	politicalManager.importEU4Countries(countries);
	clayManager.assignSubStateOwnership(politicalManager.getCountries(), *countryMapper);

	EU4::ReligionLoader religionLoader;
	religionLoader.loadReligions(eu4FS);
	EU4::CultureLoader cultureLoader;
	cultureLoader.loadCultures(eu4FS);

	mappers::ReligionMapper relMapper;
	relMapper.loadMappingRules("TestFiles/configurables/religion_map.txt");
	relMapper.expandReligionMappings(religionLoader.getAllReligions());

	mappers::CultureMapper culMapper;
	culMapper.loadMappingRules("TestFiles/configurables/culture_map.txt");
	culMapper.expandCulturalMappings(clayManager, cultureLoader, religionLoader);

	V3::PopManager popManager;
	popManager.initializeVanillaPops(modFS, 1.0);
	popManager.initializeDWPops(modFS, 1.0);
	popManager.convertDemographics(clayManager, culMapper, relMapper, cultureLoader, religionLoader);

	politicalManager.initializeVanillaCountries(modFS, modFS);
	politicalManager.loadCountryMapper(countryMapper);
	politicalManager.importEU4Countries(countries);

	return std::tuple{politicalManager, popManager, culMapper, relMapper, clayManager, cultureLoader, religionLoader};
}

// Three landed EU4 countries: TA2 -> GA2, TA3 -> X00, TA9 -> GA9 (TestFiles/configurables/country_mappings.txt).
V3::PoliticalManager prepRivals(const std::string& ta2Data, const std::string& ta3Data)
{
	auto countryMapper = std::make_shared<mappers::CountryMapper>();
	countryMapper->loadMappingRules("TestFiles/configurables/country_mappings.txt");
	std::stringstream ta2Stream(ta2Data);
	std::stringstream ta3Stream(ta3Data);
	std::stringstream ta9Stream;
	const std::map<std::string, std::shared_ptr<EU4::Country>> countries = {{"TA2", std::make_shared<EU4::Country>("TA2", ta2Stream)},
		 {"TA3", std::make_shared<EU4::Country>("TA3", ta3Stream)},
		 {"TA9", std::make_shared<EU4::Country>("TA9", ta9Stream)}};

	V3::PoliticalManager politicalManager;
	politicalManager.loadCountryMapper(countryMapper);
	politicalManager.importEU4Countries(countries);
	for (const auto& country: politicalManager.getCountries() | std::views::values)
		country->addSubState(std::make_shared<V3::SubState>());
	return politicalManager;
}

void prepSubjectTypes(V3::PoliticalManager& politicalManager)
{
	std::stringstream subjectTypes;
	subjectTypes << "subject_type_vassal = {} subject_type_puppet = {} subject_type_colony = {} subject_type_chartered_company = {}";
	politicalManager.loadSubjectTypes(subjectTypes);
}

EU4::EU4Agreement agreement(const std::string& type, const std::string& origin, const std::string& target)
{
	EU4::EU4Agreement theAgreement;
	theAgreement.setAgreementType(type);
	theAgreement.setOriginTag(origin);
	theAgreement.setTargetTag(target);
	return theAgreement;
}

void prepTreatyArticles(V3::PoliticalManager& politicalManager)
{
	std::stringstream treatyArticles;
	treatyArticles << "alliance = { kind = mutual mutual_exclusions = { alliance defensive_pact guarantee_independence } }\n";
	treatyArticles << "guarantee_independence = { kind = directed mutual_exclusions = { alliance defensive_pact guarantee_independence } }\n";
	treatyArticles << "treaty_port = { kind = directed }\n";
	politicalManager.loadTreatyArticles(treatyArticles);
	politicalManager.loadDiplomaticMapperRules("TestFiles/configurables/diplomatic_map.txt");
}

std::shared_ptr<V3::SubState> settle(const V3::PoliticalManager& politicalManager,
	 const std::shared_ptr<V3::State>& state,
	 const std::string& tag,
	 const std::vector<std::string>& provinceNames,
	 const bool port = false)
{
	V3::ProvinceMap provinces;
	for (const auto& name: provinceNames)
	{
		provinces.emplace(name, std::make_shared<V3::Province>());
		if (port)
			provinces.at(name)->setPort();
	}
	const auto subState = std::make_shared<V3::SubState>(state, provinces);
	V3::SubStatePops pops;
	pops.setPops({V3::Pop("culture", "religion", "", 1000)});
	subState->setSubStatePops(pops);
	const auto& owner = politicalManager.getCountries().at(tag);
	subState->setOwner(owner);
	state->addSubState(subState);
	owner->addSubState(subState);
	return subState;
}

void settle(const std::shared_ptr<V3::Country>& country, const std::vector<std::string>& provinceIDs)
{
	V3::ProvinceMap land;
	for (const auto& provinceID: provinceIDs)
		land.emplace(provinceID, std::make_shared<V3::Province>());
	const auto subState = std::make_shared<V3::SubState>();
	subState->setProvinces(land);
	subState->setOwner(country);
	country->addSubState(subState);
}

void settleNation(V3::PoliticalManager& politicalManager, const std::string& tag, const std::string& type, const std::string& culture, const int provinces)
{
	auto country = std::make_shared<V3::Country>();
	country->setTag(tag);
	V3::ProcessedData data;
	data.type = type;
	data.cultures = {culture};
	data.capitalStateName = "STATE_TEST_1";
	country->setProcessedData(data);
	std::vector<std::string> land;
	for (auto province = 0; province < provinces; ++province)
		land.push_back(tag + std::to_string(province));
	settle(country, land);
	politicalManager.addCountry({tag, country});
}

// Three Aborigine tribes, the Wiradjuri (WIR) with the most land, a Maori one, and a settled Aborigine nation.
V3::PoliticalManager prepAustralia(const int mostCountries)
{
	V3::PoliticalManager politicalManager;
	std::stringstream defines("most_countries = " + std::to_string(mostCountries));
	politicalManager.loadPoliticalDefines(defines);
	settleNation(politicalManager, "KOO", "decentralized", "aborigine", 1);
	settleNation(politicalManager, "WIR", "decentralized", "aborigine", 3);
	settleNation(politicalManager, "YOL", "decentralized", "aborigine", 2);
	settleNation(politicalManager, "MAO", "decentralized", "maori", 1);
	settleNation(politicalManager, "NAT", "unrecognized", "aborigine", 1);
	return politicalManager;
}

// The Koori (KOO) touch the Maori and the Wiradjuri, who also touch the Yolngu (YOL) and the settled nation (NAT).
V3::ClayManager prepBorders()
{
	V3::ClayManager clayManager;
	std::stringstream adjacencies("KOO0 = { MAO0 WIR0 } MAO0 = { KOO0 } WIR0 = { KOO0 } WIR2 = { YOL0 NAT0 } YOL0 = { WIR2 } NAT0 = { WIR2 }");
	clayManager.loadAdjacencies(adjacencies);
	return clayManager;
}

std::vector<std::string> getLandedTags(const V3::PoliticalManager& politicalManager)
{
	std::vector<std::string> tags;
	for (const auto& [tag, country]: politicalManager.getCountries())
		if (!country->getSubStates().empty())
			tags.push_back(tag);
	return tags;
}
} // namespace

TEST(V3World_PoliticalManagerTests, PoliticalManagerCanInitializeVanillaCountries)
{
	V3::PoliticalManager politicalManager;

	EXPECT_EQ(0, politicalManager.getCountries().size());

	politicalManager.initializeVanillaCountries(modFS, modFS);

	ASSERT_EQ(4, politicalManager.getCountries().size());

	const auto& country1 = politicalManager.getCountry("TAG");
	const auto& country2 = politicalManager.getCountry("GAT");
	const auto& country3 = politicalManager.getCountry("TGA");
	const auto& country4 = politicalManager.getCountry("CCC");

	EXPECT_EQ("TAG", country1->getTag());
	EXPECT_EQ("GAT", country2->getTag());
	EXPECT_EQ("TGA", country3->getTag());
	EXPECT_EQ("CCC", country4->getTag());

	EXPECT_FALSE(politicalManager.isTagDecentralized("TAG"));
	EXPECT_FALSE(politicalManager.isTagDecentralized("GAT"));
	EXPECT_FALSE(politicalManager.isTagDecentralized("TGA"));
	EXPECT_TRUE(politicalManager.isTagDecentralized("CCC"));
}

TEST(V3World_PoliticalManagerTests, PoliticalManagerCanImportCountries)
{
	const auto countryMapper = std::make_shared<mappers::CountryMapper>();
	countryMapper->loadMappingRules("TestFiles/configurables/country_mappings.txt");

	std::stringstream countryStream;
	const auto ta2 = std::make_shared<EU4::Country>("TA2", countryStream);
	const auto ta3 = std::make_shared<EU4::Country>("TA3", countryStream);
	const auto ta9 = std::make_shared<EU4::Country>("TA9", countryStream);
	const std::map<std::string, std::shared_ptr<EU4::Country>> countries = {{"TA2", ta2}, {"TA3", ta3}, {"TA9", ta9}};

	V3::PoliticalManager politicalManager;
	politicalManager.loadCountryMapper(countryMapper);
	politicalManager.importEU4Countries(countries);

	EXPECT_EQ(3, politicalManager.getCountries().size());

	const auto& country1 = politicalManager.getCountries().at("GA2");
	const auto& country2 = politicalManager.getCountries().at("X00");
	const auto& country3 = politicalManager.getCountries().at("GA9");

	EXPECT_EQ("TA2", country1->getSourceCountry()->getTag());
	EXPECT_EQ("TA3", country2->getSourceCountry()->getTag());
	EXPECT_EQ("TA9", country3->getSourceCountry()->getTag());
}

TEST(V3World_PoliticalManagerTests, PoliticalManagerCanConvertVanillaCountries)
{
	const V3::ClayManager clayManager;
	const EU4::EU4LocalizationLoader eu4LocLoader;
	const V3::LocalizationLoader v3LocLoader;

	const auto countryMapper = std::make_shared<mappers::CountryMapper>();
	countryMapper->loadMappingRules("TestFiles/configurables/country_mappings.txt");

	std::stringstream countryStream;
	const auto ta2 = std::make_shared<EU4::Country>("TA2", countryStream);
	const auto ta3 = std::make_shared<EU4::Country>("TA3", countryStream);
	const auto ta9 = std::make_shared<EU4::Country>("TA9", countryStream);
	const std::map<std::string, std::shared_ptr<EU4::Country>> countries = {{"TA2", ta2}, {"TA3", ta3}, {"TA9", ta9}};

	V3::PoliticalManager politicalManager;

	EXPECT_EQ(0, politicalManager.getCountries().size());
	politicalManager.initializeVanillaCountries(modFS, modFS);
	EXPECT_EQ(4, politicalManager.getCountries().size()); // we have 4 vanilla vic3 countries, unrelated to eu4.
	politicalManager.loadCountryMapper(countryMapper);
	politicalManager.importEU4Countries(countries);
	EXPECT_EQ(7, politicalManager.getCountries().size()); // we append the 3 imported eu4 countries.

	const auto& country1 = politicalManager.getCountries().at("GA2");
	const auto& country2 = politicalManager.getCountries().at("X00");
	const auto& country3 = politicalManager.getCountries().at("GA9");
	const auto& country4 = politicalManager.getCountries().at("TAG");
	const auto& country5 = politicalManager.getCountries().at("GAT");
	const auto& country6 = politicalManager.getCountries().at("TGA");
	const auto& country7 = politicalManager.getCountries().at("CCC");

	EXPECT_FALSE(country1->getProcessedData().color); // these 3 eu4 countries have no color.
	EXPECT_FALSE(country2->getProcessedData().color);
	EXPECT_FALSE(country3->getProcessedData().color);
	EXPECT_FALSE(country4->getProcessedData().color); // these 3 vanilla ones are also blank.
	EXPECT_FALSE(country5->getProcessedData().color);
	EXPECT_FALSE(country6->getProcessedData().color);
	EXPECT_FALSE(country7->getProcessedData().color);

	mappers::CultureMapper culMapper;
	politicalManager.convertAllCountries(clayManager, culMapper, {}, {}, {}, v3LocLoader, eu4LocLoader, false); // now we process only the 3 vanilla countries.

	EXPECT_FALSE(country1->getProcessedData().color); // these 3 eu4 countries still have no color.
	EXPECT_FALSE(country2->getProcessedData().color);
	EXPECT_FALSE(country3->getProcessedData().color);
	EXPECT_EQ(commonItems::Color(std::array{147, 130, 110}), country4->getProcessedData().color); // however these 3 vanilla ones have their color copied over.
	EXPECT_EQ(commonItems::Color(std::array{0.99f, 0.7f, 0.9f}), country5->getProcessedData().color); // since they are processed standalone.
	EXPECT_EQ(commonItems::Color(std::array{62, 122, 189}), country6->getProcessedData().color);
	EXPECT_EQ(commonItems::Color(std::array{62, 122, 190}), country7->getProcessedData().color);
}

TEST(V3World_PoliticalManagerTests, PoliticalManagerCanGenerateDecentralizedCountries)
{
	auto [politicalManager, popManager, culMapper, relMapper, clayManager, cultureLoader, religionLoader] = prepMappers();

	// link = { eu4 = 4 vic3 = x000005 } # wasteland -> land
	// We need to manually create an empty substate for this province so that it can spawn a country.
	auto state = clayManager.getStates().at("STATE_TEST_LAND3");
	auto prov5 = state->getProvinces().at("x000005");
	auto sub5 = std::make_shared<V3::SubState>(state, V3::ProvinceMap({std::pair("x000005", prov5)}));
	state->addSubState(sub5);

	politicalManager.generateDecentralizedCountries(clayManager, popManager);

	// this link will produce a decentralized state with a single substate containing 4->x5 province.
	// name will be X01 as X00 is already taken by TA3 finding no mapping in country_mappings.txt.

	ASSERT_TRUE(politicalManager.getCountries().contains("X01"));
	const auto& x01 = politicalManager.getCountries().at("X01");
	EXPECT_FALSE(x01->getSourceCountry()); // this country has no EU4 source.

	ASSERT_EQ(1, x01->getSubStates().size());
	const auto& substate = x01->getSubStates()[0];
	EXPECT_TRUE(substate->getProvinces().contains("x000005"));
	ASSERT_TRUE(substate->getOwnerTag());
	EXPECT_EQ("X01", *substate->getOwnerTag());

	// culture is based on original population of STATE_TEST_LAND3 in vanilla installation, thus, swedish.
	EXPECT_TRUE(x01->getProcessedData().cultures.contains("swedish"));
}

TEST(V3World_PoliticalManagerTests, CountriesWithinLimitStayApart)
{
	auto politicalManager = prepAustralia(5);

	politicalManager.limitCountries(prepBorders());

	EXPECT_THAT(getLandedTags(politicalManager), testing::ElementsAre("KOO", "MAO", "NAT", "WIR", "YOL"));
}

TEST(V3World_PoliticalManagerTests, SmallestSurplusTribeJoinsNeighboringKin)
{
	auto politicalManager = prepAustralia(4);

	politicalManager.limitCountries(prepBorders());

	// The Koori have the least land. They touch the Maori as well, but the Wiradjuri are kin.
	EXPECT_THAT(getLandedTags(politicalManager), testing::ElementsAre("MAO", "NAT", "WIR", "YOL"));
	const auto& wiradjuri = politicalManager.getCountry("WIR");
	ASSERT_EQ(2, wiradjuri->getSubStates().size());
	EXPECT_EQ("WIR", wiradjuri->getSubStates()[1]->getOwnerTag());
	EXPECT_TRUE(wiradjuri->getSubStates()[1]->getProvinces().contains("KOO0"));
}

TEST(V3World_PoliticalManagerTests, SurplusTribesWithoutKinJoinAnyNeighbor)
{
	auto politicalManager = prepAustralia(1);

	politicalManager.limitCountries(prepBorders());

	// A settled nation never merges, even if we're still over the limit.
	EXPECT_THAT(getLandedTags(politicalManager), testing::ElementsAre("NAT", "WIR"));
	EXPECT_EQ(4, politicalManager.getCountry("WIR")->getSubStates().size());
}

TEST(V3World_PoliticalManagerTests, SurplusIslandersMergeWithIslandersOfTheirRegion)
{
	auto politicalManager = prepAustralia(1);
	V3::ClayManager clayManager;
	clayManager.initializeVanillaStates(modFS);
	clayManager.initializeSuperRegions(modFS);
	clayManager.loadStatesIntoSuperRegions();
	std::stringstream adjacencies("KOO0 = { WIR0 } WIR0 = { KOO0 }");
	clayManager.loadAdjacencies(adjacencies);

	politicalManager.limitCountries(clayManager);

	// Yolngu and Maori have nobody to walk to. Once the Koori and Wiradjuri are one, they have no neighbors either.
	EXPECT_THAT(getLandedTags(politicalManager), testing::ElementsAre("NAT", "WIR"));
}

TEST(V3World_PoliticalManagerTests, SurplusIslandersStayIfTheirRegionIsUnknown)
{
	auto politicalManager = prepAustralia(1);

	politicalManager.limitCountries({});

	EXPECT_THAT(getLandedTags(politicalManager), testing::ElementsAre("KOO", "MAO", "NAT", "WIR", "YOL"));
}

TEST(V3World_PoliticalManagerTests, ScatteredTribesLeaveDistantLandsToNeighbors)
{
	auto politicalManager = prepAustralia(5);
	const auto& wiradjuri = politicalManager.getCountry("WIR");
	settle(wiradjuri, {"FAR0", "FAR1"}); // among the Yolngu
	settle(wiradjuri, {"ISLE"});
	settle(wiradjuri, {"NEAR"});
	V3::ClayManager clayManager;
	std::stringstream adjacencies("WIR0 = { NEAR } NEAR = { WIR0 } FAR0 = { FAR1 YOL0 } FAR1 = { FAR0 NAT0 } YOL0 = { FAR0 } NAT0 = { FAR1 }");
	clayManager.loadAdjacencies(adjacencies);

	politicalManager.gatherScatteredTribes(clayManager);

	const auto& yolngu = politicalManager.getCountry("YOL");
	ASSERT_EQ(2, yolngu->getSubStates().size());
	EXPECT_TRUE(yolngu->getSubStates()[1]->getProvinces().contains("FAR0"));
	EXPECT_EQ("YOL", yolngu->getSubStates()[1]->getOwnerTag());
	EXPECT_EQ(3, wiradjuri->getSubStates().size()); // home, what touches it, and the island nobody else lives on
}

TEST(V3World_PoliticalManagerTests, PlayersTakeNeighborsInButNeverMerge)
{
	auto politicalManager = prepAustralia(1);
	for (const auto& tag: {"KOO", "YOL"})
	{
		std::stringstream input("human = yes");
		politicalManager.getCountry(tag)->setSourceCountry(std::make_shared<EU4::Country>(tag, input));
	}

	politicalManager.limitCountries(prepBorders());

	EXPECT_THAT(getLandedTags(politicalManager), testing::ElementsAre("KOO", "NAT", "YOL"));
}

TEST(V3World_PoliticalManagerTests, DecentralizedCountriesCanBeFilled)
{
	auto [politicalManager, popManager, culMapper, relMapper, clayManager, cultureLoader, religionLoader] = prepMappers();

	// link = { eu4 = 4 vic3 = x000005 } # wasteland -> land
	// We need to manually create an empty substate for this province so that it can spawn a country.
	auto state = clayManager.getStates().at("STATE_TEST_LAND3");
	auto prov5 = state->getProvinces().at("x000005");
	auto sub5 = std::make_shared<V3::SubState>(state, V3::ProvinceMap({std::pair("x000005", prov5)}));
	state->addSubState(sub5);

	politicalManager.generateDecentralizedCountries(clayManager, popManager);
	politicalManager
		 .convertAllCountries(clayManager, culMapper, relMapper, cultureLoader, religionLoader, V3::LocalizationLoader(), EU4::EU4LocalizationLoader(), false);

	ASSERT_TRUE(politicalManager.getCountries().contains("X01"));
	const auto& x01 = politicalManager.getCountries().at("X01");

	// Name is "generated". Don't need locmappers for simple capitalization example.
	EXPECT_EQ("Swedish Federation", x01->getName("english"));
}

TEST(V3World_PoliticalManagerTests, MajorFormablesCanBeAltered)
{
	auto [politicalManager, popManager, culMapper, relMapper, clayManager, cultureLoader, religionLoader] = prepMappers();

	politicalManager.loadMajorFormables("TestFiles/vic3installation/game/common/country_formation/00_major_formables.txt");

	auto ger = std::make_shared<V3::Country>();
	V3::ProcessedData data;
	data.cultures = {"some_german"};
	ger->setProcessedData(data);
	politicalManager.addCountry({"GER", ger});

	politicalManager.alterMajorFormables();

	const auto& gerFormable = politicalManager.getMajorFormables().at("GER");

	EXPECT_THAT(gerFormable.getCultures(), testing::UnorderedElementsAre("north_german", "south_german", "weder_german", "some_german"));
}

TEST(V3World_PoliticalManagerTests, RivalriesSkipDecentralizedCountriesButKeepBadRelations)
{
	// TA2 (GA2 in Vic3) rivals TA3 (X00) and TA9 (GA9) in EU4.
	auto politicalManager = prepRivals("rival = { country = TA3 } rival = { country = TA9 }", "");
	const auto& ga2 = politicalManager.getCountries().at("GA2");
	const auto& x00 = politicalManager.getCountries().at("X00");

	// X00 ends up decentralized, and Vic3 breaks every rivalry with a decentralized country on day one.
	auto data = x00->getProcessedData();
	data.type = "decentralized";
	x00->setProcessedData(data);

	politicalManager.convertRivals();

	EXPECT_THAT(ga2->getRivals(), testing::UnorderedElementsAre("GA9"));
	// The grudge still shows in relations, both ways.
	EXPECT_EQ(-100, ga2->getRelation("X00").getRelations());
	EXPECT_EQ(-100, x00->getRelation("GA2").getRelations());
}

TEST(V3World_PoliticalManagerTests, SubjectsDoNotGetRivalries)
{
	auto politicalManager = prepRivals("rival = { country = TA9 }", "rival = { country = TA9 }");
	const auto& ga2 = politicalManager.getCountries().at("GA2");
	const auto& x00 = politicalManager.getCountries().at("X00");
	const auto& ga9 = politicalManager.getCountries().at("GA9");

	// GA2 is somebody's subject and can't run aggressive diplomacy, X00 is free.
	ga2->setOverlord("XXX");

	politicalManager.convertRivals();

	EXPECT_TRUE(ga2->getRivals().empty());
	EXPECT_THAT(x00->getRivals(), testing::UnorderedElementsAre("GA9"));
	EXPECT_EQ(-100, ga2->getRelation("GA9").getRelations());
	EXPECT_EQ(-100, ga9->getRelation("GA2").getRelations());
}

TEST(V3World_PoliticalManagerTests, SubjectPactsSkipDecentralizedCountriesButKeepTheRelationsBoost)
{
	auto politicalManager = prepRivals("", "");
	politicalManager.loadDiplomaticMapperRules("TestFiles/configurables/diplomatic_map.txt");
	prepSubjectTypes(politicalManager);
	const auto& ga2 = politicalManager.getCountries().at("GA2");
	const auto& x00 = politicalManager.getCountries().at("X00");
	const auto& ga9 = politicalManager.getCountries().at("GA9");

	// In EU4, TA2 (GA2) holds TA3 (X00) and TA9 (GA9) as vassals, and X00 ends up decentralized in Vic3.
	auto data = x00->getProcessedData();
	data.type = "decentralized";
	x00->setProcessedData(data);

	EU4::EU4Agreement overX00;
	overX00.setAgreementType("vassal");
	overX00.setOriginTag("TA2");
	overX00.setTargetTag("TA3");
	EU4::EU4Agreement overGA9;
	overGA9.setAgreementType("vassal");
	overGA9.setOriginTag("TA2");
	overGA9.setTargetTag("TA9");

	politicalManager.convertDiplomacy({overX00, overGA9}, conversionDate);

	// Vic3 has no subject type for a decentralized country, so only GA9 stays a subject.
	ASSERT_EQ(1, politicalManager.getAgreements().size());
	EXPECT_EQ("GA9", politicalManager.getAgreements()[0].second);
	EXPECT_EQ("GA2", ga9->getOverlord());
	EXPECT_TRUE(x00->getOverlord().empty());
	// The old ties still show in relations, both ways.
	EXPECT_EQ(10, ga2->getRelation("X00").getRelations());
	EXPECT_EQ(10, x00->getRelation("GA2").getRelations());
}

TEST(V3World_PoliticalManagerTests, ColoniesAreSubjectsToo)
{
	auto politicalManager = prepRivals("", "cached_liberty_desire = 70");
	prepSubjectTypes(politicalManager);
	politicalManager.loadDiplomaticMapperRules("TestFiles/configurables/diplomatic_map.txt");

	politicalManager.convertDiplomacy({agreement("viking_settlement", "TA2", "TA3"), agreement("commercial_enterprise", "TA2", "TA9")}, conversionDate);

	const auto& agreements = politicalManager.getAgreements();
	ASSERT_EQ(2, agreements.size());
	EXPECT_EQ("colony", agreements[0].type);
	EXPECT_EQ(20, agreements[0].libertyDesire); // Vic3 starts from 50.
	EXPECT_EQ("chartered_company", agreements[1].type);
	EXPECT_EQ("GA2", politicalManager.getCountries().at("X00")->getOverlord());
	EXPECT_EQ("GA2", politicalManager.getCountries().at("GA9")->getOverlord());
}

TEST(V3World_PoliticalManagerTests, ColoniesAndTheirSubjectsJoinTheirOverlordsPowerBloc)
{
	auto politicalManager = prepRivals("government = { government = monarchy }", "government = { government = monarchy }");
	prepSubjectTypes(politicalManager);
	politicalManager.loadDiplomaticMapperRules("TestFiles/configurables/diplomatic_map.txt");
	for (const auto& country: politicalManager.getCountries() | std::views::values)
	{
		auto data = country->getProcessedData();
		data.wasGP = true;
		country->setProcessedData(data);
	}

	// GA9 answers to X00, and X00 is a colony of GA2.
	politicalManager.convertDiplomacy({agreement("viking_settlement", "TA2", "TA3"), agreement("vassal", "TA3", "TA9")}, conversionDate);
	politicalManager.createPowerBlocs();

	// X00 leads no bloc of its own, however great.
	ASSERT_EQ(1, politicalManager.getPowerBlocs().size());
	EXPECT_EQ("GA2", politicalManager.getPowerBlocs()[0].owner);
	EXPECT_THAT(politicalManager.getPowerBlocs()[0].members, testing::UnorderedElementsAre("X00", "GA9"));
}

TEST(V3World_PoliticalManagerTests, GreatPowersLeadPowerBlocsByTheirGovernment)
{
	const std::map<std::string, std::pair<std::string, std::string>> expectations = {{"monarchy", {"identity_sovereign_empire", "principle_vassalization_1"}},
		 {"republic", {"identity_trade_league", "principle_internal_trade_1"}},
		 {"theocracy", {"identity_religious", "principle_divine_economics_1"}},
		 {"tribal", {"identity_military_treaty_organization", "principle_defensive_cooperation_1"}}};

	for (const auto& [government, bloc]: expectations)
	{
		auto politicalManager = prepRivals("government = { government = " + government + " }", "");
		prepSubjectTypes(politicalManager);
		politicalManager.loadDiplomaticMapperRules("TestFiles/configurables/diplomatic_map.txt");
		politicalManager.convertDiplomacy({agreement("vassal", "TA2", "TA3")}, conversionDate);

		// Lesser powers lead nobody.
		politicalManager.createPowerBlocs();
		EXPECT_TRUE(politicalManager.getPowerBlocs().empty());

		const auto& overlord = politicalManager.getCountries().at("GA2");
		auto data = overlord->getProcessedData();
		data.wasGP = true;
		overlord->setProcessedData(data);
		politicalManager.createPowerBlocs();

		ASSERT_EQ(1, politicalManager.getPowerBlocs().size());
		EXPECT_EQ(bloc.first, politicalManager.getPowerBlocs()[0].identity);
		EXPECT_EQ(bloc.second, politicalManager.getPowerBlocs()[0].principle);
	}
}

TEST(V3World_PoliticalManagerTests, AlliancesAndGuaranteesBecomeTreaties)
{
	auto politicalManager = prepRivals("", "");
	prepTreatyArticles(politicalManager);

	politicalManager.convertDiplomacy({agreement("guarantee", "TA2", "TA3"), agreement("alliance", "TA3", "TA2"), agreement("guarantee", "TA2", "TA9")},
		 conversionDate);

	EXPECT_TRUE(politicalManager.getAgreements().empty()); // Treaties are no pacts.
	const auto& treaties = politicalManager.getTreaties();
	ASSERT_EQ(2, treaties.size());
	EXPECT_EQ("GA2", treaties[0].first);
	EXPECT_EQ("X00", treaties[0].second);
	EXPECT_EQ(7, treaties[0].bindingYears);
	EXPECT_EQ(conversionDate, treaties[0].start_date);																	 // the save has no date for it.
	EXPECT_THAT(treaties[0].articles, testing::ElementsAre(V3::TreatyArticle{"alliance", "", "", ""})); // pushes out the guarantee.
	EXPECT_THAT(treaties[1].articles, testing::ElementsAre(V3::TreatyArticle{"guarantee_independence", "GA2", "GA9", ""}));
	EXPECT_EQ(75, politicalManager.getCountries().at("GA2")->getRelation("X00").getRelations());
}

TEST(V3World_PoliticalManagerTests, SubjectsAndDecentralizedCountriesSignNoTreaties)
{
	auto politicalManager = prepRivals("", "");
	prepSubjectTypes(politicalManager);
	prepTreatyArticles(politicalManager);
	const auto& ga9 = politicalManager.getCountries().at("GA9");
	auto data = ga9->getProcessedData();
	data.type = "decentralized";
	ga9->setProcessedData(data);

	// X00 is GA2's colony. That goes first, whatever the order.
	politicalManager.convertDiplomacy({agreement("alliance", "TA2", "TA3"), agreement("viking_settlement", "TA2", "TA3"), agreement("alliance", "TA2", "TA9")},
		 conversionDate);

	EXPECT_TRUE(politicalManager.getTreaties().empty());
	EXPECT_EQ(1, politicalManager.getAgreements().size());
}

TEST(V3World_PoliticalManagerTests, LonePortsAreCededByWhoeverHoldsTheLandAround)
{
	auto politicalManager = prepRivals("", "");
	prepTreatyArticles(politicalManager);
	const auto guangdong = std::make_shared<V3::State>();
	guangdong->setStateName("STATE_GUANGDONG");
	const auto china = settle(politicalManager, guangdong, "GA2", {"x000001", "x000002", "x000003"});
	settle(politicalManager, guangdong, "GA9", {"x000004", "x000005"});
	const auto macau = settle(politicalManager, guangdong, "X00", {"x000006"}, true);

	politicalManager.designateTreatyPorts(V3::ClayManager(), conversionDate);

	EXPECT_TRUE(macau->isTreatyPort());
	EXPECT_FALSE(china->isTreatyPort());
	EXPECT_EQ(200, macau->getSubStatePops().getPopCount());
	ASSERT_EQ(1, politicalManager.getTreaties().size());
	EXPECT_EQ(conversionDate, politicalManager.getTreaties()[0].start_date);
	EXPECT_THAT(politicalManager.getTreaties()[0].articles, testing::ElementsAre(V3::TreatyArticle{"treaty_port", "GA2", "X00", "STATE_GUANGDONG"}));
}

TEST(V3World_PoliticalManagerTests, PortsWithNobodyToCedeThemOrNextToOwnLandAreNoTreatyPorts)
{
	auto politicalManager = prepRivals("", "");
	prepTreatyArticles(politicalManager);
	const auto alone = settle(politicalManager, std::make_shared<V3::State>(), "X00", {"x000001"}, true);
	const auto picardy = std::make_shared<V3::State>();
	settle(politicalManager, picardy, "GA2", {"x000002", "x000003"});
	const auto calais = settle(politicalManager, picardy, "X00", {"x000004"}, true);
	settle(politicalManager, std::make_shared<V3::State>(), "X00", {"x000005"}); // across the border from Calais.
	V3::ClayManager clayManager;
	std::stringstream adjacencies("x000004 = { x000002 x000005 }\nx000005 = { x000004 }\n");
	clayManager.loadAdjacencies(adjacencies);

	politicalManager.designateTreatyPorts(clayManager, conversionDate);

	EXPECT_FALSE(alone->isTreatyPort());
	EXPECT_FALSE(calais->isTreatyPort());
	EXPECT_EQ(1000, calais->getSubStatePops().getPopCount());
	EXPECT_TRUE(politicalManager.getTreaties().empty());
}

TEST(V3World_PoliticalManagerTests, HiddenLawsAreSwappedForTheirVic3Variants)
{
	const V3::ClayManager clayManager; // no regions, so every capital counts as old world.

	V3::Country oldWorld;
	V3::ProcessedData data;
	data.laws = {"law_homesteading"};
	oldWorld.setProcessedData(data);
	V3::PoliticalManager::fitLawsToVic3Variants(oldWorld, clayManager);
	// The old world can't see Homesteading, its twin there is Peasant Proprietorship.
	EXPECT_THAT(oldWorld.getProcessedData().laws, testing::UnorderedElementsAre("law_peasant_proprietorship"));

	V3::Country colony;
	data.type = "colonial";
	data.laws = {"law_homesteading"};
	colony.setProcessedData(data);
	V3::PoliticalManager::fitLawsToVic3Variants(colony, clayManager);
	// Colonies keep Homesteading wherever they are.
	EXPECT_THAT(colony.getProcessedData().laws, testing::UnorderedElementsAre("law_homesteading"));

	V3::Country austria;
	austria.setTag("AUS");
	data.type = "recognized";
	data.laws = {"law_serfdom"};
	austria.setProcessedData(data);
	V3::PoliticalManager::fitLawsToVic3Variants(austria, clayManager);
	// Austria has Manorialism instead of Serfdom.
	EXPECT_THAT(austria.getProcessedData().laws, testing::UnorderedElementsAre("law_manorialism"));

	V3::Country japan;
	data.cultures = {"japanese"};
	data.laws = {"law_peasant_levies", "law_chiefdom"};
	japan.setProcessedData(data);
	V3::PoliticalManager::fitLawsToVic3Variants(japan, clayManager);
	// Japanese countries have the Warrior Caste, and only decentralized countries may be chiefdoms.
	EXPECT_THAT(japan.getProcessedData().laws, testing::UnorderedElementsAre("law_warrior_caste", "law_monarchy"));
}

TEST(V3World_PoliticalManagerTests, RomanianSubjectsHaveTheOrganicRegulationInsteadOfOligarchy)
{
	// Vic3 1.15 at start: "Country MOL is not permitted to retain law Oligarchy, fix this or consider Autocracy instead".
	const auto lawsFor = [](const std::string& culture, const std::string& overlord) {
		V3::ProcessedData data;
		data.cultures = {culture};
		data.laws = {"law_oligarchy", "law_monarchy"};
		V3::Country country;
		country.setProcessedData(data);
		country.setOverlord(overlord);
		V3::PoliticalManager::fitLawsToSubjects(country);
		return country.getProcessedData().laws;
	};

	EXPECT_THAT(lawsFor("romanian", "TUR"), testing::UnorderedElementsAre("law_organic_regulation", "law_monarchy"));
	EXPECT_THAT(lawsFor("romanian", ""), testing::UnorderedElementsAre("law_oligarchy", "law_monarchy"));
	EXPECT_THAT(lawsFor("serbian", "TUR"), testing::UnorderedElementsAre("law_oligarchy", "law_monarchy"));
}

TEST(V3World_PoliticalManagerTests, RenamedColoniesUnderTheirOverlordsKeepTheirTagsAndColonialTagsWaitForThem)
{
	// Two British colonies sit in British Columbia, and there's one Columbia (COL) to go around. The player named C01 Vinland, and it
	// still answers to Britain, so it stays Vinland under its generated tag. COL is set aside for Vinland, should it break free, so
	// British Columbia doesn't get it either.
	std::stringstream vinlandInput("colonial_parent = GBR overlord = GBR name = \"Vinland\"");
	const auto vinland = std::make_shared<EU4::Country>("C01", vinlandInput);
	vinland->setCustomName();
	std::stringstream britishColumbiaInput("colonial_parent = GBR overlord = GBR name = \"British Columbia\"");
	const auto britishColumbia = std::make_shared<EU4::Country>("C02", britishColumbiaInput);

	const auto countryMapper = std::make_shared<mappers::CountryMapper>();
	V3::PoliticalManager politicalManager;
	politicalManager.loadCountryMapper(countryMapper);
	politicalManager.loadColonialTagMapperRules("TestFiles/configurables/colonial_tags.txt");
	politicalManager.importEU4Countries({{"C01", vinland}, {"C02", britishColumbia}});
	for (const auto& country: politicalManager.getCountries() | std::views::values)
	{
		V3::ProcessedData data;
		data.capitalStateName = "STATE_BRITISH_COLUMBIA";
		country->setProcessedData(data);
		country->addSubState(std::make_shared<V3::SubState>());
	}
	const auto vinlandTag = *countryMapper->getV3Tag("C01");
	const auto britishColumbiaTag = *countryMapper->getV3Tag("C02");

	politicalManager.attemptColonialTagReplacement({}, {});

	EXPECT_EQ("C01", politicalManager.getCountry(vinlandTag)->getSourceCountry()->getTag());
	EXPECT_EQ("C02", politicalManager.getCountry(britishColumbiaTag)->getSourceCountry()->getTag());
	EXPECT_FALSE(politicalManager.getCountry("COL"));
	EXPECT_EQ(1, politicalManager.getColonialRenames().size());
	EXPECT_EQ("COL", politicalManager.getColonialRenames().at(vinlandTag));
}

TEST(V3World_PoliticalManagerTests, BiggerColoniesPickColonialTagsFirstAndOthersTakeTheNextFit)
{
	// Three colonies around Lima. North Peru (NPU) is the first rule for it and Peru (PEU) the second. The biggest gets NPU, the next PEU,
	// and the smallest keeps its generated tag - whatever the order of their tags.
	const std::map<std::string, int> sizes = {{"C01", 1}, {"C02", 3}, {"C03", 2}};
	std::map<std::string, std::shared_ptr<EU4::Country>> colonies;
	for (const auto& tag: sizes | std::views::keys)
	{
		std::stringstream input("colonial_parent = CAS overlord = CAS");
		colonies.emplace(tag, std::make_shared<EU4::Country>(tag, input));
	}

	const auto countryMapper = std::make_shared<mappers::CountryMapper>();
	V3::PoliticalManager politicalManager;
	politicalManager.loadCountryMapper(countryMapper);
	politicalManager.loadColonialTagMapperRules("TestFiles/configurables/colonial_tags.txt");
	politicalManager.importEU4Countries(colonies);
	for (const auto& country: politicalManager.getCountries() | std::views::values)
	{
		V3::ProcessedData data;
		data.capitalStateName = "STATE_LIMA";
		country->setProcessedData(data);
		for (auto i = 0; i < sizes.at(country->getSourceCountry()->getTag()); ++i)
			country->addSubState(std::make_shared<V3::SubState>());
	}
	const auto smallTag = *countryMapper->getV3Tag("C01");

	politicalManager.attemptColonialTagReplacement({}, {});

	ASSERT_TRUE(politicalManager.getCountry("NPU"));
	EXPECT_EQ("C02", politicalManager.getCountry("NPU")->getSourceCountry()->getTag());
	ASSERT_TRUE(politicalManager.getCountry("PEU"));
	EXPECT_EQ("C03", politicalManager.getCountry("PEU")->getSourceCountry()->getTag());
	EXPECT_EQ("C01", politicalManager.getCountry(smallTag)->getSourceCountry()->getTag());
}

TEST(V3World_PoliticalManagerTests, RenamedColoniesThatBrokeFreeTakeTheirColonialTags)
{
	// Vinland is free of Britain already. The name its player gave it doesn't stop it from becoming Columbia.
	std::stringstream vinlandInput("colonial_parent = GBR name = \"Vinland\"");
	const auto vinland = std::make_shared<EU4::Country>("C01", vinlandInput);
	vinland->setCustomName();

	const auto countryMapper = std::make_shared<mappers::CountryMapper>();
	V3::PoliticalManager politicalManager;
	politicalManager.loadCountryMapper(countryMapper);
	politicalManager.loadColonialTagMapperRules("TestFiles/configurables/colonial_tags.txt");
	politicalManager.importEU4Countries({{"C01", vinland}});
	for (const auto& country: politicalManager.getCountries() | std::views::values)
	{
		V3::ProcessedData data;
		data.capitalStateName = "STATE_BRITISH_COLUMBIA";
		country->setProcessedData(data);
		country->addSubState(std::make_shared<V3::SubState>());
	}

	politicalManager.attemptColonialTagReplacement({}, {});

	ASSERT_TRUE(politicalManager.getCountry("COL"));
	EXPECT_EQ("C01", politicalManager.getCountry("COL")->getSourceCountry()->getTag());
	EXPECT_TRUE(politicalManager.getColonialRenames().empty());
}

TEST(V3World_PoliticalManagerTests, TrucesLastAsLongAsTheyHaveLeft)
{
	// TA2 signed with TA3 in June 1500 and with TA9 in December 1495. Both truces run for five years.
	auto politicalManager = prepRivals("active_relations = { TA3 = { truce = yes last_war = 1500.6.1 } TA9 = { truce = yes last_war = 1495.12.1 } }", "");

	politicalManager.convertTruces(date("1500.12.1"));

	const auto& truces = politicalManager.getCountries().at("GA2")->getTruces();
	EXPECT_FALSE(truces.contains("GA9")); // over on the save's last day.
	EXPECT_EQ(54, truces.at("X00"));		  // to June 1505.
}
