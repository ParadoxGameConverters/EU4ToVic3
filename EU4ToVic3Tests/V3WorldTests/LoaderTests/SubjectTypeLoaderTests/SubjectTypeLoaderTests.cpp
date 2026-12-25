#include "Loaders/SubjectTypeLoader/SubjectTypeLoader.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

TEST(V3World_SubjectTypeLoaderTests, SubjectTypesLoseTheirPrefix)
{
	std::stringstream input;
	input << "subject_type_puppet = { can_start_own_diplomatic_plays = no }\n";
	input << "subject_type_protectorate = { can_start_own_diplomatic_plays = yes diplomatic_actions = { } }\n";
	input << "subject_type_colony = { }\n";
	input << "@some_value = 5\n";
	V3::SubjectTypeLoader loader;
	loader.loadSubjectTypes(input);

	EXPECT_THAT(loader.getSubjectTypes(), testing::UnorderedElementsAre("puppet", "protectorate", "colony"));
	EXPECT_TRUE(loader.isSubjectType("puppet"));
	EXPECT_FALSE(loader.isSubjectType("subject_type_puppet"));
	EXPECT_FALSE(loader.isSubjectType("alliance"));
}
