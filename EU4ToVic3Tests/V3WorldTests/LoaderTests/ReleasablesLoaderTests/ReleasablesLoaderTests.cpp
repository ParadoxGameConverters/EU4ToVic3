#include "Loaders/ReleasablesLoader/ReleasablesLoader.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

TEST(V3World_ReleasablesLoaderTests, DefaultsDefaultToDefaults)
{
	const V3::ReleasablesLoader loader;

	EXPECT_TRUE(loader.getReleasables().empty());
}

TEST(V3World_ReleasablesLoaderTests, ReleasablesCanBeLoaded)
{
	V3::ReleasablesLoader loader;
	std::stringstream input("ICL = { states = { STATE_ICELAND } ai_will_do = { always = no } } IRE = { use_culture_states = yes required_num_states = 2 }");
	loader.loadReleasables(input);

	EXPECT_THAT(loader.getReleasables(), testing::UnorderedElementsAre("ICL", "IRE"));
}

TEST(V3World_ReleasablesLoaderTests, ModPrefixesAreNotPartOfTheTag)
{
	V3::ReleasablesLoader loader;
	std::stringstream input("REPLACE_OR_CREATE:ICL = { states = { STATE_ICELAND } } IRE = { use_culture_states = yes }");
	loader.loadReleasables(input);

	EXPECT_THAT(loader.getReleasables(), testing::UnorderedElementsAre("ICL", "IRE"));
}
