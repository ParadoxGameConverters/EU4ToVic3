#include "CharacterTraitMapper/CharacterTraitMapper.h"
#include "PoliticalManager/Country/Character.h"
#include "gtest/gtest.h"

namespace
{
V3::Character convertGeneral(const int fire, const int shock, const int maneuver, const int siege)
{
	EU4::Character eu4General;
	eu4General.leaderType = "general";
	eu4General.fire = fire;
	eu4General.shock = shock;
	eu4General.maneuver = maneuver;
	eu4General.siege = siege;

	V3::Character general;
	general.convertLeadership(eu4General, mappers::CharacterTraitMapper());
	return general;
}
} // namespace

TEST(V3World_CharacterTests, averageGeneralBecomesMidRankCommander)
{
	// (3 + 3 + 3 + 3) / 4.8 = 2.5 -> rank 3.
	const auto general = convertGeneral(3, 3, 3, 3);

	EXPECT_TRUE(general.general);
	EXPECT_EQ("commander_rank_3", general.commanderRank);
}

TEST(V3World_CharacterTests, maneuverCountsTowardsCommanderRank)
{
	// Only maneuver pips: 6 / 4.8 = 1.25 -> rank 1. Before, fire was counted twice and maneuver ignored.
	const auto general = convertGeneral(0, 0, 6, 0);

	EXPECT_EQ("commander_rank_1", general.commanderRank);
}

TEST(V3World_CharacterTests, moddedSuperGeneralIsCappedAtVic3TopRank)
{
	// 40 pips would be rank 8, which Vic3 does not have. Vic3 knows commander_rank_1 to _5.
	const auto general = convertGeneral(10, 10, 10, 10);

	EXPECT_EQ("commander_rank_5", general.commanderRank);
}

TEST(V3World_CharacterTests, generalWithoutPipsGetsNoRank)
{
	const auto general = convertGeneral(0, 0, 0, 0);

	EXPECT_TRUE(general.general);
	EXPECT_TRUE(general.commanderRank.empty());
}

TEST(V3World_CharacterTests, nameKeysHoldOnlyCharactersVic3Accepts)
{
	// A comma in a loc key breaks the whole line in Vic3 ("Invalid character ',' in key name").
	EU4::Character eu4Leader;
	eu4Leader.leaderName = "Jasymimbi, Minuan (the Elder)";

	V3::Character leader;
	leader.convertName(eu4Leader);

	EXPECT_EQ("Jasymimbi__Minuan__the_Elder_", leader.firstName);
	// The text players see keeps the original spelling.
	EXPECT_EQ("Jasymimbi, Minuan (the Elder)", leader.localizations.at(leader.firstName));
}
