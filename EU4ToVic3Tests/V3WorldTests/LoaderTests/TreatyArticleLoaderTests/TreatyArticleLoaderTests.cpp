#include "Loaders/TreatyArticleLoader/TreatyArticleLoader.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

TEST(V3World_TreatyArticleLoaderTests, ArticlesAreMutualOrDirected)
{
	std::stringstream input;
	input << "alliance = { kind = mutual mutual_exclusions = { alliance defensive_pact } }\n";
	input << "military_access = { kind = directed }\n";
	V3::TreatyArticleLoader loader;
	loader.loadTreatyArticles(input);

	ASSERT_TRUE(loader.isTreatyArticle("alliance"));
	ASSERT_TRUE(loader.isTreatyArticle("military_access"));
	EXPECT_FALSE(loader.isTreatyArticle("vassal"));
	const auto& alliance = loader.getTreatyArticles().at("alliance");
	EXPECT_TRUE(alliance.isMutual());
	EXPECT_THAT(alliance.getMutualExclusions(), testing::UnorderedElementsAre("alliance", "defensive_pact"));
	const auto& access = loader.getTreatyArticles().at("military_access");
	EXPECT_FALSE(access.isMutual());
	EXPECT_TRUE(access.getMutualExclusions().empty());
	EXPECT_TRUE(access.getDLCFeatures().empty());
}

TEST(V3World_TreatyArticleLoaderTests, DLCFeaturesAreFoundAtAnyDepth)
{
	std::stringstream input;
	input << "no_tariffs = { kind = directed possible = { OR = { has_dlc_feature = mp1_treaties } } }\n";
	input << "foreign_investment_rights = {\n";
	input << "\tkind = directed\n";
	input << "\tpossible = { has_dlc_feature = foreign_investment }\n";
	input << "\tvisible = { AND = { always = yes NOT = { has_dlc_feature = mp1_treaties } } }\n";
	input << "\ttarget_country_modifier = { country_prestige_add = 5 }\n";
	input << "}\n";
	input << "amend_succession = { kind = directed has_dlc_feature = ip4_content }\n";
	V3::TreatyArticleLoader loader;
	loader.loadTreatyArticles(input);

	EXPECT_THAT(loader.getTreatyArticles().at("no_tariffs").getDLCFeatures(), testing::UnorderedElementsAre("mp1_treaties"));
	EXPECT_THAT(loader.getTreatyArticles().at("foreign_investment_rights").getDLCFeatures(),
		 testing::UnorderedElementsAre("foreign_investment", "mp1_treaties"));
	EXPECT_THAT(loader.getTreatyArticles().at("amend_succession").getDLCFeatures(), testing::UnorderedElementsAre("ip4_content"));
}

TEST(V3World_TreatyArticleLoaderTests, ComparisonsInTriggersAreQuiet)
{
	std::stringstream input;
	input << "military_assistance = {\n";
	input << "\tkind = directed\n";
	input << "\tpossible = { scope:treaty.amended_treaty != this gdp < 100 OR = { has_dlc_feature = mp1_treaties } }\n";
	input << "\tai = { evaluation_chance = { value = 0.5 if = { limit = { scope:target_country.country_rank >= rank_value:major_power } } } }\n";
	input << "}\n";
	V3::TreatyArticleLoader loader;

	std::stringstream log;
	std::streambuf* cout_buffer = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());
	loader.loadTreatyArticles(input);
	std::cout.rdbuf(cout_buffer);

	EXPECT_THAT(loader.getTreatyArticles().at("military_assistance").getDLCFeatures(), testing::UnorderedElementsAre("mp1_treaties"));
	EXPECT_THAT(log.str(), testing::Not(testing::HasSubstr("WARNING")));
}

TEST(V3World_TreatyArticleLoaderTests, LaterDefinitionsOverrideEarlierOnes)
{
	std::stringstream input;
	input << "alliance = { kind = mutual }\n";
	input << "alliance = { kind = directed }\n";
	V3::TreatyArticleLoader loader;
	loader.loadTreatyArticles(input);

	EXPECT_FALSE(loader.getTreatyArticles().at("alliance").isMutual());
}
