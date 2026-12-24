#include "Helpers/MurmurHash.h"
#include "gtest/gtest.h"

TEST(Helpers_MurmurHashTests, textsAreHashedAsVic3HashesLocKeys)
{
	// Vic3 1.15.3 error.log: "Localization key hash collision. Key 'sn_constitution' and 'R10' have the same hash: 1606710141."
	EXPECT_EQ(1606710141U, helpers::murmurHash("sn_constitution"));
	EXPECT_EQ(1606710141U, helpers::murmurHash("R10"));
	// And "Key 'MNP' and 'dyn_et_Kupine' have the same hash: 3682005025."
	EXPECT_EQ(3682005025U, helpers::murmurHash("MNP"));
	EXPECT_EQ(3682005025U, helpers::murmurHash("dyn_et_Kupine"));
	// MurmurHash3's own test values.
	EXPECT_EQ(0U, helpers::murmurHash(""));
	EXPECT_EQ(0x2E4FF723U, helpers::murmurHash("The quick brown fox jumps over the lazy dog"));
}
