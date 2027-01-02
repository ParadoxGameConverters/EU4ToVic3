#include "CountryManager/EU4Country.h"
#include "LawMapper/LawMapper.h"
#include "Loaders/LawLoader/LawLoader.h"
#include "PoliticalManager/Country/Country.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

namespace
{
const auto modFS = commonItems::ModFilesystem("TestFiles/vic3installation/game", {});
}

TEST(Mappers_LawMapperTests, LawsGroupsDefaultToEmpty)
{
	const mappers::LawMapper mapper;

	EXPECT_TRUE(mapper.getLawGroups().empty());
}

TEST(Mappers_LawMapperTests, LawsGroupsCanBeLoaded)
{
	mappers::LawMapper mapper;
	mapper.loadMappingRules("TestFiles/configurables/law_map.txt");
	const auto& lawGroups = mapper.getLawGroups();

	ASSERT_EQ(4, lawGroups.size());
	EXPECT_TRUE(lawGroups.contains("lawgroup_1"));
	EXPECT_EQ(1, lawGroups.at("lawgroup_1").size());
	EXPECT_TRUE(lawGroups.contains("lawgroup_2"));
	EXPECT_EQ(2, lawGroups.at("lawgroup_2").size());
	EXPECT_TRUE(lawGroups.contains("lawgroup_3"));
	EXPECT_EQ(1, lawGroups.at("lawgroup_3").size());
}

TEST(Mappers_LawMapperTests, MatchingDefinitionlessLawsThrowsWarningAndReturnsNullopt)
{
	mappers::LawMapper mapper;
	mapper.loadMappingRules("TestFiles/configurables/law_map.txt");

	// make a country, going for lawgroup_1's law_1 for reform1.
	const auto eu4Country = std::make_shared<EU4::Country>();
	eu4Country->addReform("reform1");
	const auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);

	std::stringstream log;
	std::streambuf* cout_buffer = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());
	const auto law = mapper.grantLawFromGroup("lawgroup_1", *country);
	std::cout.rdbuf(cout_buffer);

	EXPECT_THAT(log.str(), testing::HasSubstr(R"([WARNING] We're trying to map to law: law_1 that has no definition! Skipping.)"));
	EXPECT_FALSE(law);
}

TEST(Mappers_LawMapperTests, SimpleLawsMatchesCanBeAssigned)
{
	mappers::LawMapper mapper;
	mapper.loadMappingRules("TestFiles/configurables/law_map.txt");
	V3::LawLoader loader;
	loader.loadLaws(modFS);
	mapper.loadLawDefinitions(loader.getLaws());

	// make a country, going for lawgroup_1's law_1 for reform1.
	const auto eu4Country = std::make_shared<EU4::Country>();
	eu4Country->addReform("reform1");
	const auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);

	const auto law = mapper.grantLawFromGroup("lawgroup_1", *country);
	ASSERT_TRUE(law);
	EXPECT_EQ("law_1", *law);
}

TEST(Mappers_LawMapperTests, HavingBlockingLawsPreventsAssignment)
{
	mappers::LawMapper mapper;
	mapper.loadMappingRules("TestFiles/configurables/law_map.txt");
	V3::LawLoader loader;
	loader.loadLaws(modFS);
	mapper.loadLawDefinitions(loader.getLaws());

	// make a country, going for lawgroup_3's law_4 for reform5.
	const auto eu4Country = std::make_shared<EU4::Country>();
	eu4Country->addReform("reform5");
	const auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);
	V3::ProcessedData data;
	data.laws.emplace("law_1"); // law_1 will block law_4
	country->setProcessedData(data);

	const auto law = mapper.grantLawFromGroup("lawgroup_3", *country);
	ASSERT_FALSE(law);
}

TEST(Mappers_LawMapperTests, NotHavingBlockingLawsDoesNotPreventsAssignment)
{
	mappers::LawMapper mapper;
	mapper.loadMappingRules("TestFiles/configurables/law_map.txt");
	V3::LawLoader loader;
	loader.loadLaws(modFS);
	mapper.loadLawDefinitions(loader.getLaws());

	// make a country, going for lawgroup_3's law_4 for reform5.
	const auto eu4Country = std::make_shared<EU4::Country>();
	eu4Country->addReform("reform5");
	const auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);
	V3::ProcessedData data;
	data.laws.emplace("law_2"); // law_2 will not block law_4
	country->setProcessedData(data);

	const auto law = mapper.grantLawFromGroup("lawgroup_3", *country);
	ASSERT_TRUE(law);
	EXPECT_EQ("law_4", *law);
}

TEST(Mappers_LawMapperTests, HavingMissingTechsPreventsAssignment)
{
	mappers::LawMapper mapper;
	mapper.loadMappingRules("TestFiles/configurables/law_map.txt");
	V3::LawLoader loader;
	loader.loadLaws(modFS);
	mapper.loadLawDefinitions(loader.getLaws());

	// make a country, going for lawgroup_2's law_2 for reforms 2 and 3 (reform 4 goes to law_3 but it's 1 score less).
	const auto eu4Country = std::make_shared<EU4::Country>();
	eu4Country->addReform("reform2");
	eu4Country->addReform("reform3");
	eu4Country->addReform("reform4");
	const auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country); // we have 0 techs, we won't get either law_2 or law_3.

	const auto law = mapper.grantLawFromGroup("lawgroup_2", *country);
	ASSERT_FALSE(law);
}

TEST(Mappers_LawMapperTests, HavingMissingTechsAllowsForNextBestAssignment)
{
	mappers::LawMapper mapper;
	mapper.loadMappingRules("TestFiles/configurables/law_map.txt");
	V3::LawLoader loader;
	loader.loadLaws(modFS);
	mapper.loadLawDefinitions(loader.getLaws());

	// make a country, going for lawgroup_2's law_2 for reforms 2 and 3 (reform 4 goes to law_3 but it's 1 score less).
	const auto eu4Country = std::make_shared<EU4::Country>();
	eu4Country->addReform("reform2");
	eu4Country->addReform("reform3");
	eu4Country->addReform("reform4");
	const auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);
	V3::ProcessedData data;
	data.techs.emplace("tech2"); // tech2 only allows for law_3, not law_2 we'd prefer.
	data.laws.emplace("law_1");  // law_3 also requires law_1.
	country->setProcessedData(data);

	const auto law = mapper.grantLawFromGroup("lawgroup_2", *country);
	ASSERT_TRUE(law);
	EXPECT_EQ("law_3", *law);
}

TEST(Mappers_LawMapperTests, HavingMissingLawsBlocksMatchAssignment)
{
	mappers::LawMapper mapper;
	mapper.loadMappingRules("TestFiles/configurables/law_map.txt");
	V3::LawLoader loader;
	loader.loadLaws(modFS);
	mapper.loadLawDefinitions(loader.getLaws());

	// make a country, going for lawgroup_2's law_2 for reforms 2 and 3 (reform 4 goes to law_3 but it's 1 score less).
	const auto eu4Country = std::make_shared<EU4::Country>();
	eu4Country->addReform("reform2");
	eu4Country->addReform("reform3");
	eu4Country->addReform("reform4");
	const auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);
	V3::ProcessedData data;
	data.techs.emplace("tech2"); // tech2 only allows for law_3, not law_2 we'd prefer, but we're MISSING law_1!
	country->setProcessedData(data);

	const auto law = mapper.grantLawFromGroup("lawgroup_2", *country);
	ASSERT_FALSE(law);
}

TEST(Mappers_LawMapperTests, HavingRequiredTechsAllowsForBestAssignment)
{
	mappers::LawMapper mapper;
	mapper.loadMappingRules("TestFiles/configurables/law_map.txt");
	V3::LawLoader loader;
	loader.loadLaws(modFS);
	mapper.loadLawDefinitions(loader.getLaws());

	// make a country, going for lawgroup_2's law_2 for reforms 2 and 3 (reform 4 goes to law_3 but it's 1 score less).
	const auto eu4Country = std::make_shared<EU4::Country>();
	eu4Country->addReform("reform2");
	eu4Country->addReform("reform3");
	eu4Country->addReform("reform4");
	const auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);
	V3::ProcessedData data;
	data.techs.emplace("tech1"); // tech1 allows for law_2 which we're prefering.
	data.techs.emplace("tech2"); // tech2 allows for law_3, not law_2 we'd prefer.
	data.laws.emplace("law_1");  // law_3 also requires law_1, otherwise it's not an option.
	country->setProcessedData(data);

	const auto law = mapper.grantLawFromGroup("lawgroup_2", *country);
	ASSERT_TRUE(law);
	EXPECT_EQ("law_2", *law);
}

TEST(Mappers_LawMapperTests, LawsFromSameGroupAsExistingLawsDoNotGetConsidered)
{
	mappers::LawMapper mapper;
	mapper.loadMappingRules("TestFiles/configurables/law_map.txt");
	V3::LawLoader loader;
	loader.loadLaws(modFS);
	mapper.loadLawDefinitions(loader.getLaws());

	// make a country, going for lawgroup_2's law_2 for reforms 2 and 3, however law_3 is already assigned!
	const auto eu4Country = std::make_shared<EU4::Country>();
	eu4Country->addReform("reform2");
	eu4Country->addReform("reform3");
	eu4Country->addReform("reform4");
	const auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);
	V3::ProcessedData data;
	data.techs.emplace("tech1");
	data.techs.emplace("tech2");
	data.laws.emplace("law_1");
	data.laws.emplace("law_3");
	country->setProcessedData(data);

	const auto law = mapper.grantLawFromGroup("lawgroup_2", *country);
	ASSERT_FALSE(law);
}

TEST(Mappers_LawMapperTests, NoMatchesDefaultsToCheapestNonBlockedLaw)
{
	mappers::LawMapper mapper;
	mapper.loadMappingRules("TestFiles/configurables/law_map.txt");
	V3::LawLoader loader;
	loader.loadLaws(modFS);
	mapper.loadLawDefinitions(loader.getLaws());

	// Zero reforms and law_1 means both law_2 and law_3 are viable. Neither needs an institution, so the less progressive law_2 wins:
	// too progressive starting laws are what bankrupted converted countries.
	const auto eu4Country = std::make_shared<EU4::Country>();
	const auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);
	V3::ProcessedData data;
	data.techs.emplace("tech1");
	data.techs.emplace("tech2");
	data.laws.emplace("law_1");
	country->setProcessedData(data);

	const auto law = mapper.grantLawFromGroup("lawgroup_2", *country);
	ASSERT_TRUE(law);
	EXPECT_EQ("law_2", *law);
}

TEST(Mappers_LawMapperTests, LawsForEveryoneBeatBetterMatchesUnlessBlocked)
{
	mappers::LawMapper mapper;
	mapper.loadMappingRules("TestFiles/configurables/law_map.txt");
	V3::LawLoader loader;
	loader.loadLaws(modFS);
	mapper.loadLawDefinitions(loader.getLaws());

	// Both reforms vote for law_2. Nobody votes for law_3, it's simply for everyone.
	const auto eu4Country = std::make_shared<EU4::Country>();
	eu4Country->addReform("reform2");
	eu4Country->addReform("reform3");
	const auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);
	V3::ProcessedData data;
	data.techs = {"tech1", "tech2"};
	data.laws = {"law_1"};
	country->setProcessedData(data);
	EXPECT_EQ("law_3", mapper.grantLawFromGroup("lawgroup_4", *country));

	// Without tech2 law_3 is blocked and the votes decide.
	data.techs = {"tech1"};
	country->setProcessedData(data);
	EXPECT_EQ("law_2", mapper.grantLawFromGroup("lawgroup_4", *country));
}

TEST(Mappers_LawMapperTests, CheapestFallbackPrefersLawsWithoutInstitution)
{
	mappers::LawMapper mapper;
	std::stringstream rules;
	rules << "lawgroup_welfare = { law_with_ministry = { forms = { } } law_without_ministry = { forms = { } } }";
	mapper.loadMappingRules(rules);

	V3::Law withMinistry;
	withMinistry.name = "law_with_ministry";
	withMinistry.group = "lawgroup_welfare";
	withMinistry.institution = "institution_social_security";
	withMinistry.progressiveness = -100; // very backwards, but someone has to pay for that institution.
	V3::Law withoutMinistry;
	withoutMinistry.name = "law_without_ministry";
	withoutMinistry.group = "lawgroup_welfare";
	withoutMinistry.progressiveness = 50;
	mapper.loadLawDefinitions({{"law_with_ministry", withMinistry}, {"law_without_ministry", withoutMinistry}});

	const auto eu4Country = std::make_shared<EU4::Country>(); // a monarchy by default.
	const auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);

	const auto law = mapper.grantLawFromGroup("lawgroup_welfare", *country);
	ASSERT_TRUE(law);
	EXPECT_EQ("law_without_ministry", *law);
}

TEST(Mappers_LawMapperTests, RequiresLawOrNeedsOneOfItsLaws)
{
	// Vic3 1.15 laws can require one of several laws (requires_law_or). Without any of them the law is off the table.
	mappers::LawMapper mapper;
	std::stringstream rules;
	rules << "lawgroup_x = { law_needs_partner = { forms = { monarchy } } law_plain = { forms = { } } }";
	mapper.loadMappingRules(rules);

	V3::Law needsPartner;
	needsPartner.name = "law_needs_partner";
	needsPartner.group = "lawgroup_x";
	needsPartner.requiredLawsOr = {"law_partner_a", "law_partner_b"};
	V3::Law plain;
	plain.name = "law_plain";
	plain.group = "lawgroup_x";
	mapper.loadLawDefinitions({{"law_needs_partner", needsPartner}, {"law_plain", plain}});

	const auto eu4Country = std::make_shared<EU4::Country>(); // a monarchy by default.

	const auto withoutPartner = std::make_shared<V3::Country>();
	withoutPartner->setSourceCountry(eu4Country);
	EXPECT_EQ("law_plain", mapper.grantLawFromGroup("lawgroup_x", *withoutPartner).value_or(""));

	const auto withPartner = std::make_shared<V3::Country>();
	withPartner->setSourceCountry(eu4Country);
	V3::ProcessedData data;
	data.laws.emplace("law_partner_b");
	withPartner->setProcessedData(data);
	EXPECT_EQ("law_needs_partner", mapper.grantLawFromGroup("lawgroup_x", *withPartner).value_or(""));
}

TEST(Mappers_LawMapperTests, ExistingLawsThatDisallowACandidateBlockItToo)
{
	// Public Schools disallow State Religion. State Religion's own definition doesn't say so, but Vic3 still won't let a
	// country keep both, so once schools are in, State Religion is off the table.
	mappers::LawMapper mapper;
	std::stringstream rules;
	rules << "lawgroup_church = { law_state_religion = { forms = { monarchy } } law_freedom_of_conscience = { forms = { } } }";
	mapper.loadMappingRules(rules);

	V3::Law publicSchools;
	publicSchools.name = "law_public_schools";
	publicSchools.group = "lawgroup_education";
	publicSchools.blockingLaws = {"law_state_religion"};
	V3::Law stateReligion;
	stateReligion.name = "law_state_religion";
	stateReligion.group = "lawgroup_church";
	V3::Law freedom;
	freedom.name = "law_freedom_of_conscience";
	freedom.group = "lawgroup_church";
	mapper.loadLawDefinitions({{"law_public_schools", publicSchools}, {"law_state_religion", stateReligion}, {"law_freedom_of_conscience", freedom}});

	const auto eu4Country = std::make_shared<EU4::Country>(); // a monarchy by default, so State Religion is the match.
	const auto country = std::make_shared<V3::Country>();
	country->setSourceCountry(eu4Country);
	V3::ProcessedData data;
	data.laws.emplace("law_public_schools");
	country->setProcessedData(data);

	EXPECT_EQ("law_freedom_of_conscience", mapper.grantLawFromGroup("lawgroup_church", *country).value_or(""));
}

namespace
{
// A monarchy with Serfdom and Agrarianism that would rather have Laissez-Faire, if only its serfs didn't rule it out.
V3::ProcessedData freeTheSerfsOf(const std::set<std::string>& startingLaws)
{
	std::stringstream mappings;
	mappings << "lawgroup_economic_system = {\n";
	mappings << "	law_laissez_faire = { ideas = { trade_ideas } }\n";
	mappings << "	law_agrarianism = { forms = { monarchy } }\n";
	mappings << "	law_traditionalism = { }\n";
	mappings << "}\n";
	mappers::LawMapper mapper;
	mapper.loadMappingRules(mappings);
	std::map<std::string, V3::Law> laws;
	for (const auto* name: {"law_laissez_faire", "law_agrarianism", "law_traditionalism", "law_serfdom", "law_tenant_farmers"})
		laws[name].name = name;
	laws["law_serfdom"].blockingLaws = {"law_laissez_faire"};
	mapper.loadLawDefinitions(laws);

	std::stringstream countryStream;
	countryStream << "government = { government = monarchy }\n";
	countryStream << "active_idea_groups = { trade_ideas = 7 }\n";
	V3::Country country;
	country.setSourceCountry(std::make_shared<EU4::Country>("TAG", countryStream));
	V3::ProcessedData data;
	data.laws = startingLaws;
	country.setProcessedData(data);

	mapper.freeTheSerfs(country);
	return country.getProcessedData();
}
} // namespace

TEST(Mappers_LawMapperTests, SerfsAreFreedWithoutTraditionalismAndTheEconomyIsPickedAgain)
{
	EXPECT_THAT(freeTheSerfsOf({"law_serfdom", "law_agrarianism"}).laws, testing::UnorderedElementsAre("law_tenant_farmers", "law_laissez_faire"));
}

TEST(Mappers_LawMapperTests, TraditionalistsKeepTheirSerfs)
{
	EXPECT_THAT(freeTheSerfsOf({"law_serfdom", "law_traditionalism"}).laws, testing::UnorderedElementsAre("law_serfdom", "law_traditionalism"));
}

TEST(Mappers_LawMapperTests, CountriesWithoutSerfsKeepTheirLaws)
{
	EXPECT_THAT(freeTheSerfsOf({"law_homesteading", "law_agrarianism"}).laws, testing::UnorderedElementsAre("law_homesteading", "law_agrarianism"));
}
