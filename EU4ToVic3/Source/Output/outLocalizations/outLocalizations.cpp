#include "outLocalizations.h"
#include "CommonFunctions.h"
#include "Loaders/LocLoader/LocalizationLoader.h"
#include <fstream>
#include <ranges>

void OUT::exportPowerBlocLocs(const std::filesystem::path& outputName, const std::vector<V3::PowerBloc>& powerBlocs)
{
	const std::set<std::string> knownVic3Localizations =
		 {"braz_por", "english", "french", "german", "japanese", "korean", "polish", "russian", "simp_chinese", "spanish", "turkish"};

	for (const auto& language: knownVic3Localizations)
	{
		std::ofstream output("output" / outputName / "localization" / language / ("replace/converted_power_blocs_l_" + language + ".yml"));
		if (!output.is_open())
			throw std::runtime_error("output/" + outputName.string() + "/localization/" + language + "/replace/converted_power_blocs_l_" + language + ".yml");

		output << commonItems::utf8BOM << "l_" << language << ":\n";
		for (const auto& bloc: powerBlocs)
		{
			if (bloc.localizations.contains(language))
				output << " " << bloc.owner << "_BLOC: \"" << bloc.localizations.at(language) << "\"\n";
		}
		output.close();
	}
}

void OUT::exportColonialRenameLocs(const std::filesystem::path& outputName, const std::map<std::string, std::string>& colonialRenames)
{
	const std::set<std::string> knownVic3Localizations =
		 {"braz_por", "english", "french", "german", "japanese", "korean", "polish", "russian", "simp_chinese", "spanish", "turkish"};

	for (const auto& language: knownVic3Localizations)
	{
		std::ofstream output("output" / outputName / "localization" / language / ("replace/converted_colonial_renames_l_" + language + ".yml"));
		if (!output.is_open())
			throw std::runtime_error("output/" + outputName.string() + "/localization/" + language + "/replace/converted_colonial_renames_l_" + language + ".yml");

		output << commonItems::utf8BOM << "l_" << language << ":\n";
		for (const auto& [tag, colonialTag]: colonialRenames)
		{
			const auto key = "converted_" + tag + "_becomes_" + colonialTag + "_decision";
			output << " " << key << ": \"Become $" << colonialTag << "$\"\n";
			output << " " << key << "_desc: \"We kept the name our founders gave us while we answered to an overlord. Now that we are free, we may "
					 << "take up the name the world knows our land by.\"\n";
		}
		output.close();
	}
}

void OUT::exportCountryNamesAdjectivesAndFlavor(const std::filesystem::path& outputName,
	 const std::map<std::string, std::shared_ptr<V3::Country>>& countries,
	 const V3::LocalizationLoader& knownLocs)
{
	const std::set<std::string> knownVic3Localizations =
		 {"braz_por", "english", "french", "german", "japanese", "korean", "polish", "russian", "simp_chinese", "spanish", "turkish"};

	for (const auto& language: knownVic3Localizations)
	{
		std::ofstream output("output" / outputName / "localization" / language / ("replace/converted_countries_l_" + language + ".yml"));
		if (!output.is_open())
			throw std::runtime_error("output/" + outputName.string() + "/localization/" + language + "/replace/converted_countries_l_" + language + ".yml");

		output << commonItems::utf8BOM << "l_" << language << ":\n";
		for (const auto& country: countries | std::views::values)
		{
			const auto& tag = country->getTag();
			if (!knownLocs.getLocMapForKey(tag))
				output << " " << tag << ": \"" << country->getName(language) << "\"\n";
			if (!knownLocs.getLocMapForKey(tag + "_ADJ"))
				output << " " << tag << "_ADJ: \"" << country->getAdjective(language) << "\"\n";
			// Always overwrite flavor to avoid anachronistic loc.
			output << " " << tag << "_FLAVOR_TEXT: \"$GENERIC_FLAVOR_TEXT$\"\n";
		}
		output.close();
	}
}

void OUT::exportCharacterLocs(const std::filesystem::path& outputName,
	 const std::map<std::string, std::shared_ptr<V3::Country>>& countries,
	 const V3::LocalizationLoader& knownLocs)
{
	const std::set<std::string> knownVic3Localizations =
		 {"braz_por", "english", "french", "german", "japanese", "korean", "polish", "russian", "simp_chinese", "spanish", "turkish"};

	for (const auto& language: knownVic3Localizations)
	{
		std::ofstream output("output" / outputName / "localization" / language / ("replace/converted_characters_l_" + language + ".yml"));
		if (!output.is_open())
			throw std::runtime_error("output/" + outputName.string() + "/localization/" + language + "/replace/converted_characters_l_" + language + ".yml");

		std::set<std::string> exportedKeys;
		output << commonItems::utf8BOM << "l_" << language << ":\n";
		for (const auto& country: countries | std::views::values)
			for (const auto& character: country->getProcessedData().characters)
				for (const auto& [key, loc]: character.localizations)
					if (!knownLocs.getLocMapForKey(key) && !exportedKeys.contains(key))
					{
						output << " " << key << ": \"" << loc << "\"\n";
						exportedKeys.emplace(key);
					}
		output.close();
	}
}

void OUT::exportReligionLocs(const std::filesystem::path& outputName,
	 const std::map<std::string, mappers::ReligionDef>& religions,
	 const V3::LocalizationLoader& knownLocs)
{
	const std::set<std::string> knownVic3Localizations =
		 {"braz_por", "english", "french", "german", "japanese", "korean", "polish", "russian", "simp_chinese", "spanish", "turkish"};

	for (const auto& language: knownVic3Localizations)
	{
		std::ofstream output("output" / outputName / "localization" / language / ("replace/99_converted_religions_l_" + language + ".yml"));
		if (!output.is_open())
			throw std::runtime_error("output/" + outputName.string() + "/localization/" + language + "/replace/99_converted_religions_l_" + language + ".yml");

		output << commonItems::utf8BOM << "l_" << language << ":\n";
		for (const auto& religion: religions | std::views::values)
		{
			if (!knownLocs.getLocMapForKey(religion.name))
			{
				if (religion.locBlock.contains(language))
					output << " " << religion.name << ": \"" << religion.locBlock.at(language) << "\"\n";
				else if (religion.locBlock.contains("english"))
					output << " " << religion.name << ": \"" << religion.locBlock.at("english") << "\"\n";
			}
		}
		output.close();
	}
}

void OUT::exportCultureLocs(const std::filesystem::path& outputName,
	 const std::map<std::string, mappers::CultureDef>& cultures,
	 const V3::LocalizationLoader& knownLocs)
{
	const std::set<std::string> knownVic3Localizations =
		 {"braz_por", "english", "french", "german", "japanese", "korean", "polish", "russian", "simp_chinese", "spanish", "turkish"};

	for (const auto& language: knownVic3Localizations)
	{
		std::ofstream output("output" / outputName / "localization" / language / ("replace/99_converted_cultures_l_" + language + ".yml"));
		if (!output.is_open())
			throw std::runtime_error("output/" + outputName.string() + "/localization/" + language + "/replace/99_converted_cultures_l_" + language + ".yml");
		std::ofstream names("output" / outputName / "localization" / language / ("replace/names/dw_converted_culture_names_l_" + language + ".yml"));
		if (!names.is_open())
			throw std::runtime_error(
				 "output/" + outputName.string() + "/localization/" + language + "/replace/names/dw_converted_culture_names_l_" + language + ".yml");

		std::set<std::string> seenNames;

		output << commonItems::utf8BOM << "l_" << language << ":\n";
		names << commonItems::utf8BOM << "l_" << language << ":\n";
		for (const auto& culture: cultures | std::views::values)
		{
			if (!knownLocs.getLocMapForKey(culture.name))
			{
				if (culture.locBlock.contains(language))
					output << " " << culture.name << ": \"" << culture.locBlock.at(language) << "\"\n";
				else if (culture.locBlock.contains("english"))
					output << " " << culture.name << ": \"" << culture.locBlock.at("english") << "\"\n";
			}
			for (const auto& [name, locName]: culture.nameLocBlock)
			{
				if (!seenNames.contains(name) && !knownLocs.getLocMapForKey(name))
				{
					names << " " << name << ": \"" << locName << "\"\n";
					seenNames.emplace(name);
				}
			}
		}
		output.close();
	}
}
