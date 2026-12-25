#include "Helpers/LocKeyRegistry.h"
#include "gtest/gtest.h"

TEST(Helpers_LocKeyRegistryTests, keysThatWouldTakeAnotherOnesPlaceAreNotFree)
{
	helpers::LocKeyRegistry registry;
	registry.addKey("sn_constitution");

	EXPECT_FALSE(registry.isFree("sn_constitution"));
	EXPECT_FALSE(registry.isFree("R10"));
	EXPECT_TRUE(registry.isFree("R11"));
}

TEST(Helpers_LocKeyRegistryTests, claimedKeysStepAsideAndStayPut)
{
	helpers::LocKeyRegistry registry;
	registry.addKey("sn_constitution");

	EXPECT_EQ("R10_", registry.claim("R10"));
	EXPECT_EQ("R10_", registry.claim("R10")); // asked again, same answer
	EXPECT_EQ("R11", registry.claim("R11"));
	EXPECT_FALSE(registry.isFree("R11")); // claimed keys are taken for everyone else
}
