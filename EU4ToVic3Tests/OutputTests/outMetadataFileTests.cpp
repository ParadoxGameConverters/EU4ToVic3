#include "Output/outMetadataFile/outMetadataFile.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>
#include <sstream>

TEST(Output_MetadataFileTests, SupportedGameVersionComesFromVersionTxt)
{
	// version.txt says maxTarget = "1.15"; the launcher wants every 1.15 patch.
	std::stringstream output;
	OUT::outMetadataFile(output, "test", GameVersion("1.15"));

	EXPECT_THAT(output.str(), testing::HasSubstr("\"supported_game_version\" : \"1.15.*\","));
	EXPECT_THAT(output.str(), testing::HasSubstr("\"name\" : \"Converted - test\","));
}

TEST(Output_MetadataFileTests, SupportedGameVersionFollowsTheNextPatch)
{
	std::stringstream output;
	OUT::outMetadataFile(output, "test", GameVersion("1.16"));

	EXPECT_THAT(output.str(), testing::HasSubstr("\"supported_game_version\" : \"1.16.*\","));
}
