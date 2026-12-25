#include "outCountries.h"
#include "ClayManager/State/SubState.h"
#include "CommonFunctions.h"
#include <fstream>
#include <ranges>

namespace
{
void outMajorFormable(std::ostream& output, const std::string& tag, const V3::MajorFormablesEntry& formable)
{
	output << "REPLACE_OR_CREATE:" << tag << " ?= {\n";
	for (const auto& stanza: formable.getStanzas())
		output << "\t" << stanza << "\n";
	output << "\tpossible = {\n";
	output << "\t\tOR = {\n";
	for (const auto& culture: formable.getCultures())
		output << "\t\t\tcountry_has_primary_culture = cu:" << culture << "\n";
	for (const auto& possibleStanza: formable.getPossibleStanzas())
		output << "\t\t" << possibleStanza << "\n";
	output << "\t\t}\n";
	output << "\t\tany_country = {\n";
	output << "\t\t\tOR = {\n";
	for (const auto& culture: formable.getCultures())
		output << "\t\t\t\tcountry_has_primary_culture = cu:" << culture << "\n";
	output << "\t\t\t}\n";
	output << "\t\t\thas_technology_researched = " << formable.getRequiredTechnology() << "\n";
	output << "\t\t}\n";
	output << "\t}\n";
	output << "}\n\n";
}

void outReleasableCountry(std::ostream& output, const V3::Country& country)
{
	output << "REPLACE_OR_CREATE:" << country.getTag() << " ?= {\n";
	output << "\tprovinces = { ";
	for (const auto& province: country.getUnownedProvinces())
		output << province << " ";
	output << " }\n";
	output << "\tai_will_do = { always = no }\n";
	output << "}\n\n";
}

} // namespace

void OUT::outCommonCountry(std::ostream& output, const V3::Country& country)
{
	output << "REPLACE_OR_CREATE:" << country.getTag() << " ?= {\n";

	if (country.getProcessedData().color)
		output << "\tcolor " << *country.getProcessedData().color << "\n";
	if (country.getProcessedData().primaryUnitColor)
		output << "\tprimary_unit_color " << *country.getProcessedData().primaryUnitColor << "\n";
	if (country.getProcessedData().secondaryUnitColor)
		output << "\tsecondary_unit_color " << *country.getProcessedData().secondaryUnitColor << "\n";
	if (country.getProcessedData().tertiaryUnitColor)
		output << "\ttertiary_unit_color " << *country.getProcessedData().tertiaryUnitColor << "\n";
	if (!country.getProcessedData().type.empty())
		output << "\tcountry_type = " << country.getProcessedData().type << "\n";
	if (!country.getProcessedData().tier.empty())
		output << "\ttier = " << country.getProcessedData().tier << "\n";
	if (!country.getProcessedData().cultures.empty())
	{
		output << "\tcultures = { ";
		for (const auto& culture: country.getProcessedData().cultures)
			output << culture << " ";
		output << "}\n";
	}
	if (!country.getProcessedData().religion.empty())
		output << "\treligion = " << country.getProcessedData().religion << "\n";
	if (!country.getProcessedData().capitalStateName.empty())
		output << "\tcapital = " << country.getProcessedData().capitalStateName << "\n";
	if (country.getProcessedData().is_named_from_capital)
		output << "\tis_named_from_capital = yes\n";
	if (!country.getProcessedData().socialHierarchy.empty())
		output << "\tsocial_hierarchy = " << country.getProcessedData().socialHierarchy << "\n";

	output << "}\n\n";
}

void OUT::outHistoryCountry(std::ostream& output, const V3::Country& country)
{
	output << "\tc:" << country.getTag() << " ?= {\n";
	for (const auto& tech: country.getProcessedData().techs)
		output << "\t\tadd_technology_researched = " << tech << "\n";
	for (const auto& effect: country.getProcessedData().effects)
		output << "\t\t" << effect << " = yes\n";
	for (const auto& law: country.getProcessedData().laws)
		output << "\t\tactivate_law = law_type:" << law << "\n";
	if (!country.getProcessedData().ideaEffect.rulingInterestGroups.empty())
	{
		output << "\t\tset_ruling_interest_groups = {\n\t\t\t";
		for (const auto& ig: country.getProcessedData().ideaEffect.rulingInterestGroups)
			output << ig << " ";
		output << "\n\t\t}\n";
	}
	for (const auto& ig: country.getProcessedData().ideaEffect.boostedInterestGroups)
	{
		// Vic3 1.15 renamed set_ig_bolstering/set_ig_suppression. ?= because a mod may not have the interest group at all.
		output << "\t\tig:" << ig << " ?= {\n";
		output << "\t\t\tset_bolstering = yes\n";
		output << "\t\t}\n";
	}
	for (const auto& ig: country.getProcessedData().ideaEffect.suppressedInterestGroups)
	{
		output << "\t\tig:" << ig << " ?= {\n";
		output << "\t\t\tset_suppression = yes\n";
		output << "\t\t}\n";
	}
	for (const auto& [ig, modifier]: country.getProcessedData().igIdeologyModifiers)
	{
		if (modifier.addedIdeologies.empty() && modifier.removedIdeologies.empty())
			continue;
		output << "\t\tig:" << ig << " ?= {\n";
		for (const auto& ideology: modifier.removedIdeologies)
			output << "\t\t\tremove_ideology = " << ideology << "\n ";
		for (const auto& ideology: modifier.addedIdeologies)
			output << "\t\t\tadd_ideology = " << ideology << "\n ";
		output << "\t\t}\n";
	}
	for (const auto& element: country.getProcessedData().vanillaHistoryElements)
	{
		output << "\t\t" << element << "\n";
	}
	for (const auto& [institution, level]: country.getProcessedData().institutions)
	{
		output << "\t\tset_institution_investment_level = {\n";
		output << "\t\t\tinstitution = " << institution << "\n";
		output << "\t\t\tlevel = " << level << "\n";
		output << "\t\t}\n";
	}
	output << "\t}\n";
}

namespace
{
void outHistoryPopulations(std::ostream& output, const V3::Country& country)
{
	output << "\tc:" << country.getTag() << " ?= {\n";
	for (const auto& effect: country.getProcessedData().populationEffects)
		output << "\t\t" << effect << " = yes\n";
	for (const auto& element: country.getProcessedData().vanillaPopulationElements)
		output << "\t\t" << element << "\n";
	output << "\t}\n";
}

} // namespace

void OUT::exportCommonCountries(const std::filesystem::path& outputName, const std::map<std::string, std::shared_ptr<V3::Country>>& countries)
{
	std::ofstream output("output" / outputName / "common/country_definitions/99_converted_countries.txt");
	if (!output.is_open())
		throw std::runtime_error("Could not create " + outputName.string() + "/common/country_definitions/99_converted_countries.txt");

	output << commonItems::utf8BOM;
	for (const auto& country: countries | std::views::values)
		outCommonCountry(output, *country);
	output.close();
}

void OUT::exportHistoryCountries(const std::filesystem::path& outputName, const std::map<std::string, std::shared_ptr<V3::Country>>& countries)
{
	std::ofstream output("output" / outputName / "common/history/countries/99_converted_countries.txt");
	if (!output.is_open())
		throw std::runtime_error("Could not create " + outputName.string() + "/common/history/countries/99_converted_countries.txt");

	output << commonItems::utf8BOM << "COUNTRIES = {\n";
	for (const auto& country: countries | std::views::values)
		if (!country->getSubStates().empty())
			outHistoryCountry(output, *country);
	output << "}\n";
	output.close();
}

void OUT::exportHistoryPopulations(const std::filesystem::path& outputName, const std::map<std::string, std::shared_ptr<V3::Country>>& countries)
{
	std::ofstream output("output" / outputName / "common/history/population/99_converted_countries.txt");
	if (!output.is_open())
		throw std::runtime_error("Could not create " + outputName.string() + "/common/history/population/99_converted_countries.txt");

	output << commonItems::utf8BOM << "POPULATION = {\n";
	for (const auto& country: countries | std::views::values)
		if (!country->getSubStates().empty() &&
			 (!country->getProcessedData().populationEffects.empty() || !country->getProcessedData().vanillaPopulationElements.empty()))
			outHistoryPopulations(output, *country);
	output << "}\n";
	output.close();
}

void OUT::outStartingLiteracy(std::ostream& output, const V3::Country& country)
{
	for (const auto& effect: country.getProcessedData().populationEffects)
		if (effect.starts_with("effect_starting_pop_literacy"))
			output << "\t\tc:" << country.getTag() << " ?= { " << effect << " = yes }\n";
	for (const auto& element: country.getProcessedData().vanillaPopulationElements)
		if (element.starts_with("effect_starting_pop_literacy"))
			output << "\t\tc:" << country.getTag() << " ?= { " << element << " }\n";
}

void OUT::exportStartingLiteracies(const std::filesystem::path& outputName, const std::map<std::string, std::shared_ptr<V3::Country>>& countries)
{
	// The literacy set in population history doesn't last: in a Vic3 1.15.3 save of the very first day, pops already have what their
	// schools give them, and next to none without schools. So we set it again once the game has started, for every country with a
	// literacy effect, landless ones too, as ?= skips whoever isn't there.
	// Wealth doesn't last either, but that one we leave to the game, as it works wealth out from what pops earn.
	std::filesystem::create_directories("output" / outputName / "common/on_actions");
	std::ofstream output("output" / outputName / "common/on_actions/99_converted_literacy.txt");
	if (!output.is_open())
		throw std::runtime_error("Could not create " + outputName.string() + "/common/on_actions/99_converted_literacy.txt");

	// Vanilla's on_action has an effect block, and there can be only one, so ours hangs off it as an on_action of its own.
	output << commonItems::utf8BOM << "on_game_started_after_lobby = {\n\ton_actions = { converter_set_starting_literacy }\n}\n\n";
	output << "converter_set_starting_literacy = {\n\teffect = {\n";
	for (const auto& country: countries | std::views::values)
		outStartingLiteracy(output, *country);
	output << "\t}\n}\n";
	output.close();
}

void OUT::exportReleasables(const std::filesystem::path& outputName, const std::map<std::string, std::shared_ptr<V3::Country>>& countries)
{
	std::ofstream output("output" / outputName / "common/country_creation/99_converted_releasables.txt");
	if (!output.is_open())
		throw std::runtime_error("Could not create " + outputName.string() + "/common/country_creation/99_converted_releasables.txt");

	output << commonItems::utf8BOM;
	for (const auto& country: countries | std::views::values)
		if (country->getSubStates().empty() && !country->getUnownedProvinces().empty())
			outReleasableCountry(output, *country);
	output.close();
}

void OUT::exportMajorFormables(const std::filesystem::path& outputName, const std::map<std::string, V3::MajorFormablesEntry>& formables)
{
	std::ofstream output("output" / outputName / "common/country_formation/00_major_formables.txt");
	if (!output.is_open())
		throw std::runtime_error("Could not create " + outputName.string() + "/common/country_formation/00_major_formables.txt");

	output << commonItems::utf8BOM;
	for (const auto& [tag, formable]: formables)
		outMajorFormable(output, tag, formable);
	output.close();
}

void OUT::outColonialRenameDecision(std::ostream& output, const std::string& tag, const std::string& colonialTag)
{
	// A renamed colony kept its name and tag under its overlord. Once free, it may take up the colonial tag that was set aside for it.
	output << "converted_" << tag << "_becomes_" << colonialTag << "_decision = {\n";
	output << "\tis_shown = {\n";
	output << "\t\texists = c:" << tag << "\n";
	output << "\t\tc:" << tag << " ?= THIS\n";
	output << "\t\tNOT = { exists = c:" << colonialTag << " }\n"; // someone else got there first.
	output << "\t}\n";
	output << "\tpossible = {\n";
	output << "\t\tis_subject = no\n";
	output << "\t}\n";
	output << "\twhen_taken = {\n";
	output << "\t\tchange_tag = " << colonialTag << "\n";
	output << "\t}\n";
	output << "\tai_chance = {\n";
	output << "\t\tvalue = 1\n"; // AI colonies too: historical tags bring vanilla flavor, and HoI4 converters know them.
	output << "\t}\n";
	output << "}\n\n";
}

void OUT::exportColonialRenameDecisions(const std::filesystem::path& outputName, const std::map<std::string, std::string>& colonialRenames)
{
	std::filesystem::create_directories("output" / outputName / "common/decisions");
	std::ofstream output("output" / outputName / "common/decisions/converted_colonial_renames.txt");
	if (!output.is_open())
		throw std::runtime_error("Could not create " + outputName.string() + "/common/decisions/converted_colonial_renames.txt");

	output << commonItems::utf8BOM;
	for (const auto& [tag, colonialTag]: colonialRenames)
		outColonialRenameDecision(output, tag, colonialTag);
	output.close();
}
