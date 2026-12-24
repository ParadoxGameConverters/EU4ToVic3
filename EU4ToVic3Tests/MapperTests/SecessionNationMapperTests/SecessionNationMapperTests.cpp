#include "ClayManager/ClayManager.h"
#include "SecessionNationMapper/SecessionNationMapper.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

namespace
{
const auto modFS = commonItems::ModFilesystem("TestFiles/vic3installation/game", {});
}

TEST(Mappers_SecessionNationMapperTests, recognizedRegionsCanBeLoaded)
{
	std::stringstream input("recognized = { europe_strategic_regions STATE_LOWER_EGYPT } unrecognized = { region_north_africa }");
	mappers::SecessionNationMapper mapper;
	mapper.loadSecessionNations(input);

	EXPECT_THAT(mapper.getRecognizedRegions(), testing::UnorderedElementsAre("europe_strategic_regions", "STATE_LOWER_EGYPT"));
}

TEST(Mappers_SecessionNationMapperTests, statesOutsideRecognizedRegionsAreUnrecognized)
{
	V3::ClayManager clayManager;
	clayManager.initializeVanillaStates(modFS);
	clayManager.initializeSuperRegions(modFS);
	clayManager.loadStatesIntoSuperRegions();
	std::stringstream input("recognized = { region_a test_2_strategic_regions STATE_TEST_3 }");
	mappers::SecessionNationMapper mapper;
	mapper.loadSecessionNations(input);

	EXPECT_EQ("recognized", mapper.getType(clayManager, "STATE_TEST_LAND1"));	 // region_a.
	EXPECT_EQ("recognized", mapper.getType(clayManager, "STATE_TEST_LAND4"));	 // region_c, in test_2_strategic_regions.
	EXPECT_EQ("recognized", mapper.getType(clayManager, "STATE_TEST_3"));		 // a state is in itself.
	EXPECT_EQ("unrecognized", mapper.getType(clayManager, "STATE_TEST_LAND3")); // region_b.
	EXPECT_EQ("unrecognized", mapper.getType(clayManager, "STATE_NOWHERE"));
}
