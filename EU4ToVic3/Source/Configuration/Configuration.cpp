#include "Configuration.h"
#include "CommonFunctions.h"
#include "CommonRegexes.h"
#include "GameVersion.h"
#include "Log.h"
#include "OSCompatibilityLayer.h"
#include "ParserHelpers.h"
#include <algorithm>
#include <cctype>
#include <fstream>

auto laFabricaDeColor = commonItems::Color::Factory();

Configuration::Configuration(const commonItems::ConverterVersion& converterVersion)
{
	Log(LogLevel::Info) << "Reading configuration file";
	registerKeys();
	parseFile("configuration.txt");
	clearRegisteredKeywords();
	setOutputName();
	verifyEU4Path();
	verifyEU4Version(converterVersion);
	verifyVic3Path();
	verifyVic3Version(converterVersion);
	verifyTargetGameModPath();
	Log(LogLevel::Progress) << "3 %";
}

Configuration::Configuration(std::istream& theStream, const commonItems::ConverterVersion& converterVersion)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
	setOutputName();
	verifyEU4Path();
	verifyEU4Version(converterVersion);
	verifyVic3Path();
	verifyVic3Version(converterVersion);
	verifyTargetGameModPath();
}

void Configuration::registerKeys()
{
	// ------ config stuff

	registerKeyword("SaveGame", [this](std::istream& theStream) {
		const auto path = commonItems::getString(theStream);
		EU4SaveGamePath = std::filesystem::u8path(path);
		Log(LogLevel::Info) << "EU4 savegame path: " << path;
	});
	registerKeyword("EU4directory", [this](std::istream& theStream) {
		const auto path = commonItems::getString(theStream);
		EU4Path = std::filesystem::u8path(path);
		Log(LogLevel::Info) << "EU4 path: " << path;
	});
	registerKeyword("EU4DocumentsDirectory", [this](std::istream& theStream) {
		const auto path = commonItems::getString(theStream);
		EU4DocumentsPath = std::filesystem::u8path(path);
		Log(LogLevel::Info) << "EU4 documents path: " << path;
	});
	registerKeyword("Vic3directory", [this](std::istream& theStream) {
		const auto path = commonItems::getString(theStream);
		Vic3Path = std::filesystem::u8path(path);
		Log(LogLevel::Info) << "Vic3 path: " << path;
	});
	registerKeyword("targetGameModPath", [this](std::istream& theStream) {
		targetGameModPath = commonItems::getString(theStream);
		Log(LogLevel::Info) << "Vic3 mod path: " << targetGameModPath;
	});

	// ------- options

	registerKeyword("start_date", [this](std::istream& theStream) {
		const auto startDateString = commonItems::getString(theStream);
		configBlock.startDate = static_cast<STARTDATE>(std::stoi(startDateString));
		Log(LogLevel::Info) << "Start Date: " << startDateString;
	});
	registerKeyword("remove_type", [this](std::istream& theStream) {
		const auto removeTypeString = commonItems::getString(theStream);
		configBlock.removeType = static_cast<DEADCORES>(std::stoi(removeTypeString));
		Log(LogLevel::Info) << "Releasables Removal: " << removeTypeString;
	});
	registerKeyword("pop_shaping", [this](std::istream& theStream) {
		const auto popShapingString = commonItems::getString(theStream);
		configBlock.popShaping = static_cast<POPSHAPES>(std::stoi(popShapingString));
		Log(LogLevel::Info) << "Pop Shaping: " << popShapingString;
	});
	registerKeyword("shaping_factor", [this](std::istream& theStream) {
		const auto shapingFactorString = commonItems::getString(theStream);
		configBlock.shapingFactor = std::stoi(shapingFactorString);
		configBlock.shapingFactor = std::max(configBlock.shapingFactor, 0.0);
		configBlock.shapingFactor = std::min(configBlock.shapingFactor, 100.0);
		configBlock.shapingFactor /= 100.0;
		Log(LogLevel::Info) << "Pop Shaping Factor: " << shapingFactorString;
	});
	registerKeyword("population_multiplier", [this](std::istream& theStream) {
		const auto populationMultiplierString = commonItems::getString(theStream);
		configBlock.populationMultiplier = std::stod(populationMultiplierString);
		configBlock.populationMultiplier = std::max(configBlock.populationMultiplier, 0.1);
		configBlock.populationMultiplier = std::min(configBlock.populationMultiplier, 10.0);
		Log(LogLevel::Info) << "Population Multiplier: " << populationMultiplierString;
	});
	registerKeyword("euro_centrism", [this](std::istream& theStream) {
		const auto euroCentrismString = commonItems::getString(theStream);
		configBlock.euroCentric = static_cast<EUROCENTRISM>(std::stoi(euroCentrismString));
		Log(LogLevel::Info) << "Eurocentrism: " << euroCentrismString;
	});
	registerKeyword("convert_all", [this](std::istream& theStream) {
		const auto convertAllString = commonItems::getString(theStream);
		configBlock.convertAll = convertAllString == "yes";
		Log(LogLevel::Info) << "Convert All: " << convertAllString;
	});
	registerKeyword("economy", [this](std::istream& theStream) {
		const auto economyString = commonItems::getString(theStream);
		configBlock.economy = static_cast<ECONOMY>(std::stoi(economyString));
		Log(LogLevel::Info) << "Economy: " << economyString;
	});
	registerKeyword("downtiers", [this](std::istream& theStream) {
		const auto downTiersString = commonItems::getString(theStream);
		configBlock.downTiers = downTiersString == "yes";
		Log(LogLevel::Info) << "Downgrade Tiers: " << downTiersString;
	});
	registerKeyword("splittcs", [this](std::istream& theStream) {
		const auto splitTCsString = commonItems::getString(theStream);
		configBlock.splitTCs = static_cast<SPLITTCS>(std::stoi(splitTCsString));
		Log(LogLevel::Info) << "Split TCs: " << splitTCsString;
	});
	registerKeyword("formblocs", [this](std::istream& theStream) {
		const auto formBlocsString = commonItems::getString(theStream);
		configBlock.formBlocs = static_cast<FORMBLOCS>(std::stoi(formBlocsString));
		Log(LogLevel::Info) << "Form Blocs: " << formBlocsString;
	});
	registerKeyword("output_name", [this](std::istream& theStream) {
		const auto nameString = commonItems::getString(theStream);
		outputName = std::filesystem::u8path(nameString);
		Log(LogLevel::Info) << "Output Name: " << nameString;
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

void Configuration::verifyEU4Path() const
{
	if (!commonItems::DoesFolderExist(EU4Path))
		throw std::runtime_error("EU4 path " + EU4Path.string() + " does not exist!");
	if (!commonItems::DoesFileExist(EU4Path / "eu4.exe") && !commonItems::DoesFileExist(EU4Path / "eu4") && !commonItems::DoesFolderExist(EU4Path / "eu4.app"))
		throw std::runtime_error(EU4Path.string() + " does not contain Europa Universalis 4!");
	if (!commonItems::DoesFileExist(EU4Path / "map/positions.txt"))
		throw std::runtime_error(EU4Path.string() + " does not appear to be a valid EU4 install!");
	Log(LogLevel::Info) << "\tEU4 install path is " << EU4Path.string();
}

void Configuration::verifyVic3Path()
{
	if (!commonItems::DoesFolderExist(Vic3Path))
		throw std::runtime_error("Vic3 path " + Vic3Path.string() + " does not exist!");
	// TODO: OSX and Linux paths are speculative
	// TODO: As a matter of fact...
	if (!commonItems::DoesFileExist(Vic3Path / "binaries/victoria3.exe") && !commonItems::DoesFileExist(Vic3Path / "Vic3game") &&
		 !commonItems::DoesFileExist(Vic3Path / "binaries/victoria3"))
		throw std::runtime_error(Vic3Path.string() + " does not contain Victoria 3!");
	if (!commonItems::DoesFileExist(Vic3Path / "game/map_data/provinces.png"))
		throw std::runtime_error(Vic3Path.string() + " does not appear to be a valid Vic3 install!");
	Log(LogLevel::Info) << "\tVic3 install path is " << Vic3Path.string();
	Vic3Path += "/game"; // We're adding "/game/" since all we ever need from now on is in that subdirectory.
}

void Configuration::verifyTargetGameModPath() const
{
	// Victoria 3 often won't load a mod from a path with non-latin letters (a cyrillic user name) or from a OneDrive folder. Nothing we
	// can do about it, but we can tell people before they spend an evening wondering where their mod went.
	if (targetGameModPath.empty())
		return;
	if (std::ranges::any_of(targetGameModPath, [](const char c) {
			 return static_cast<unsigned char>(c) > 127;
		 }))
		Log(LogLevel::Warning) << "Your Vic3 mod folder " << targetGameModPath
									  << " has non-English characters in it. Victoria 3 may not load the converted mod from there. If it doesn't show up in the "
										  "launcher, publish it to Steam Workshop as hidden and subscribe to it.";
	auto lowerPath = targetGameModPath;
	std::ranges::transform(lowerPath, lowerPath.begin(), [](const unsigned char c) {
		return static_cast<char>(std::tolower(c));
	});
	if (lowerPath.find("onedrive") != std::string::npos)
		Log(LogLevel::Warning) << "Your Vic3 mod folder " << targetGameModPath
									  << " is in OneDrive. Victoria 3 may not load the converted mod from there. If it doesn't show up in the launcher, publish "
										  "it to Steam Workshop as hidden and subscribe to it, or move your Documents out of OneDrive.";
}

void Configuration::setOutputName()
{
	std::string outputNameString;
	if (outputName.empty())
	{
		const auto& u8Name = EU4SaveGamePath.filename().stem().u8string();
		outputNameString = std::string(u8Name.begin(), u8Name.end());
	}
	else
	{
		const auto& u8Name = outputName.u8string();
		outputNameString = std::string(u8Name.begin(), u8Name.end());
	}

	outputNameString = replaceCharacter(outputNameString, '-');
	outputNameString = replaceCharacter(outputNameString, ' ');

	outputName = commonItems::normalizeUTF8Path(outputNameString);
	Log(LogLevel::Info) << "Using output name " << outputName.string();
}

void Configuration::verifyEU4Version(const commonItems::ConverterVersion& converterVersion) const
{
	const auto EU4Version = GameVersion::extractVersionFromLauncher(EU4Path / "launcher-settings.json");
	if (!EU4Version)
	{
		Log(LogLevel::Error) << "EU4 version could not be determined, proceeding blind!";
		return;
	}

	Log(LogLevel::Info) << "EU4 version: " << EU4Version->toShortString();

	if (converterVersion.getMinSource() > *EU4Version)
	{
		Log(LogLevel::Error) << "EU4 version is v" << EU4Version->toShortString() << ", converter requires minimum v"
									<< converterVersion.getMinSource().toShortString() << "!";
		throw std::runtime_error("Converter vs EU4 installation mismatch!");
	}
	if (!converterVersion.getMaxSource().isLargerishThan(*EU4Version))
	{
		Log(LogLevel::Error) << "EU4 version is v" << EU4Version->toShortString() << ", converter requires maximum v"
									<< converterVersion.getMaxSource().toShortString() << "!";
		throw std::runtime_error("Converter vs EU4 installation mismatch!");
	}
}

void Configuration::verifyVic3Version(const commonItems::ConverterVersion& converterVersion) const
{
	const auto V3Version = GameVersion::extractVersionFromLauncher(Vic3Path / "../launcher/launcher-settings.json");
	if (!V3Version)
	{
		Log(LogLevel::Error) << "Vic3 version could not be determined, proceeding blind!";
		return;
	}

	Log(LogLevel::Info) << "Vic3 version: " << V3Version->toShortString();

	if (converterVersion.getMinTarget() > *V3Version)
	{
		Log(LogLevel::Error) << "Vic3 version is v" << V3Version->toShortString() << ", converter requires minimum v"
									<< converterVersion.getMinTarget().toShortString() << "!";
		throw std::runtime_error("Converter vs Vic3 installation mismatch!");
	}
	if (!converterVersion.getMaxTarget().isLargerishThan(*V3Version))
	{
		Log(LogLevel::Error) << "Vic3 version is v" << V3Version->toShortString() << ", converter requires maximum v"
									<< converterVersion.getMaxTarget().toShortString() << "!";
		throw std::runtime_error("Converter vs Vic3 installation mismatch!");
	}
}
