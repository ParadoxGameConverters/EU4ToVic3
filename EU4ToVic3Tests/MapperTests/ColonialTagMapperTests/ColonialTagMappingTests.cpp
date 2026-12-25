#include "ClayManager/ClayManager.h"
#include "ClayManager/State/State.h"
#include "ClayManager/State/SubState.h"
#include "ColonialRegionMapper/ColonialRegionMapper.h"
#include "ColonialTagMapper/ColonialTagMapping.h"
#include "PoliticalManager/Country/Country.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

TEST(Mappers_ColonialTagMappingTests, MatchFailsForNoSubStates)
{
	std::stringstream input;
	input << "region = STATE_BRITISH_COLUMBIA tag = COL";
	const mappers::ColonialTagMapping mapping(input);

	const auto country = std::make_shared<V3::Country>();

	const auto& match = mapping.matchColonialTag(*country, {}, {});

	EXPECT_FALSE(match);
}

TEST(Mappers_ColonialTagMappingTests, MatchFailsForNoCapital)
{
	std::stringstream input;
	input << "region = STATE_BRITISH_COLUMBIA tag = COL";
	const mappers::ColonialTagMapping mapping(input);

	const auto country = std::make_shared<V3::Country>();
	const auto subState = std::make_shared<V3::SubState>();
	country->addSubState(subState);

	const auto& match = mapping.matchColonialTag(*country, {}, {});

	EXPECT_FALSE(match);
}

TEST(Mappers_ColonialTagMappingTests, MatchPassesForCorrectCapital)
{
	std::stringstream input;
	input << "region = STATE_BRITISH_COLUMBIA tag = COL";
	const mappers::ColonialTagMapping mapping(input);

	const auto country = std::make_shared<V3::Country>();
	const auto subState = std::make_shared<V3::SubState>();
	country->addSubState(subState);
	V3::ProcessedData data;
	data.capitalStateName = "STATE_BRITISH_COLUMBIA";
	country->setProcessedData(data);

	const auto& match = mapping.matchColonialTag(*country, {}, {});

	ASSERT_TRUE(match);
	EXPECT_EQ("COL", *match);
}

namespace
{
std::shared_ptr<V3::SubState> subStateIn(const std::string& stateName)
{
	const auto state = std::make_shared<V3::State>();
	state->setStateName(stateName);
	const auto subState = std::make_shared<V3::SubState>();
	subState->setHomeState(state);
	return subState;
}
} // namespace

TEST(Mappers_ColonialTagMappingTests, LandMatchPassesWhenMostOfTheLandIsThere)
{
	std::stringstream input;
	input << "region = STATE_BRITISH_COLUMBIA tag = COL";
	const mappers::ColonialTagMapping mapping(input);

	// Capital in Alaska, but two of three states in British Columbia.
	const auto country = std::make_shared<V3::Country>();
	country->addSubState(subStateIn("STATE_ALASKA"));
	country->addSubState(subStateIn("STATE_BRITISH_COLUMBIA"));
	country->addSubState(subStateIn("STATE_BRITISH_COLUMBIA"));
	V3::ProcessedData data;
	data.capitalStateName = "STATE_ALASKA";
	country->setProcessedData(data);

	EXPECT_FALSE(mapping.matchColonialTag(*country, {}, {}));
	const auto& match = mapping.matchColonialTagByLand(*country, {});
	ASSERT_TRUE(match);
	EXPECT_EQ("COL", *match);
}

TEST(Mappers_ColonialTagMappingTests, LandMatchFailsForHalfTheLand)
{
	std::stringstream input;
	input << "region = STATE_BRITISH_COLUMBIA tag = COL";
	const mappers::ColonialTagMapping mapping(input);

	const auto country = std::make_shared<V3::Country>();
	country->addSubState(subStateIn("STATE_ALASKA"));
	country->addSubState(subStateIn("STATE_BRITISH_COLUMBIA"));

	EXPECT_FALSE(mapping.matchColonialTagByLand(*country, {}));
}

namespace
{
V3::ClayManager prepClayManager()
{
	const auto modFS = commonItems::ModFilesystem("TestFiles/vic3installation/game", {});
	V3::ClayManager clayManager;
	clayManager.initializeVanillaStates(modFS);
	clayManager.initializeSuperRegions(modFS);
	clayManager.loadStatesIntoSuperRegions();
	return clayManager;
}

mappers::ColonialRegionMapper prepColonialRegionMapper()
{
	// region_b holds STATE_TEST_3 and STATE_TEST_LAND3.
	std::stringstream input("usa_south_colony = { region = region_b region = STATE_TEST_4 alone_name = Floridian }");
	mappers::ColonialRegionMapper colonialRegionMapper;
	colonialRegionMapper.loadMappingRules(input);
	return colonialRegionMapper;
}
} // namespace

TEST(Mappers_ColonialTagMappingTests, AloneNameGoesToAColonyPresentInEveryStateOfTheRegion)
{
	std::stringstream input("region = usa_south_colony alone = Floridian");
	const mappers::ColonialTagMapping mapping(input);
	const auto clayManager = prepClayManager();
	const auto colonialRegionMapper = prepColonialRegionMapper();

	V3::Country florida;
	florida.addSubState(subStateIn("STATE_TEST_3"));
	florida.addSubState(subStateIn("STATE_TEST_LAND3"));
	florida.addSubState(subStateIn("STATE_TEST_4"));
	V3::Country halfFlorida;
	halfFlorida.addSubState(subStateIn("STATE_TEST_3"));
	halfFlorida.addSubState(subStateIn("STATE_TEST_LAND3"));

	const auto& match = mapping.matchColonialTag(florida, colonialRegionMapper, clayManager);
	ASSERT_TRUE(match);
	EXPECT_EQ("Floridian", *match);
	EXPECT_FALSE(mapping.matchColonialTag(halfFlorida, colonialRegionMapper, clayManager));
}

TEST(Mappers_ColonialTagMappingTests, BrokenWholeRegionMappingsWarnAndFail)
{
	std::stringstream input("region = usa_south_colony");
	const mappers::ColonialTagMapping aloneless(input);
	std::stringstream input2("region = atlantis_colony alone = Atlantean");
	const mappers::ColonialTagMapping undefined(input2);
	const auto clayManager = prepClayManager();
	const auto colonialRegionMapper = prepColonialRegionMapper();
	V3::Country country;
	country.addSubState(subStateIn("STATE_TEST_3"));

	std::stringstream log;
	std::streambuf* cout_buffer = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());
	EXPECT_FALSE(aloneless.matchColonialTag(country, colonialRegionMapper, clayManager));
	EXPECT_FALSE(undefined.matchColonialTag(country, colonialRegionMapper, clayManager));
	std::cout.rdbuf(cout_buffer);

	EXPECT_THAT(log.str(), testing::HasSubstr("There is an error with usa_south_colony mapping in colonial_tags.txt. No alone entry."));
	EXPECT_THAT(log.str(),
		 testing::HasSubstr("Colonial tag Atlantean in colonial_tags.txt wants atlantis_colony, which is neither in colonial_regions.txt nor a Vic3 region!"));
}

TEST(Mappers_ColonialTagMappingTests, AloneNameCanAskForVic3RegionsAndStates)
{
	// Not a colonial region, but a Vic3 region and a state: a colony must be present in all three of their states.
	std::stringstream input("region = region_b region = STATE_TEST_4 alone = Floridian");
	const mappers::ColonialTagMapping mapping(input);
	const auto clayManager = prepClayManager();

	V3::Country florida;
	florida.addSubState(subStateIn("STATE_TEST_3"));
	florida.addSubState(subStateIn("STATE_TEST_LAND3"));
	florida.addSubState(subStateIn("STATE_TEST_4"));
	V3::Country noFour;
	noFour.addSubState(subStateIn("STATE_TEST_3"));
	noFour.addSubState(subStateIn("STATE_TEST_LAND3"));

	const auto& match = mapping.matchColonialTag(florida, {}, clayManager);
	ASSERT_TRUE(match);
	EXPECT_EQ("Floridian", *match);
	EXPECT_FALSE(mapping.matchColonialTag(noFour, {}, clayManager));
}

TEST(Mappers_ColonialTagMappingTests, AnyListedRegionCanHoldTheCapitalOrTheLand)
{
	std::stringstream input("region = STATE_ALASKA region = STATE_BRITISH_COLUMBIA tag = COL");
	const mappers::ColonialTagMapping mapping(input);

	V3::Country alaska;
	alaska.addSubState(subStateIn("STATE_ALASKA"));
	V3::ProcessedData data;
	data.capitalStateName = "STATE_ALASKA";
	alaska.setProcessedData(data);
	// Capital in Yukon, two of three states in the listed ones.
	V3::Country yukon;
	yukon.addSubState(subStateIn("STATE_YUKON_TERRITORY"));
	yukon.addSubState(subStateIn("STATE_ALASKA"));
	yukon.addSubState(subStateIn("STATE_BRITISH_COLUMBIA"));
	data.capitalStateName = "STATE_YUKON_TERRITORY";
	yukon.setProcessedData(data);

	const auto& capitalMatch = mapping.matchColonialTag(alaska, {}, {});
	ASSERT_TRUE(capitalMatch);
	EXPECT_EQ("COL", *capitalMatch);
	EXPECT_FALSE(mapping.matchColonialTag(yukon, {}, {}));
	const auto& landMatch = mapping.matchColonialTagByLand(yukon, {});
	ASSERT_TRUE(landMatch);
	EXPECT_EQ("COL", *landMatch);
}
