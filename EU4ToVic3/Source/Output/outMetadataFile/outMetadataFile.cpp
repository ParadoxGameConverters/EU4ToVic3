#include "outMetadataFile.h"
#include "Log.h"
#include <fstream>

void OUT::outMetadataFile(std::ostream& output, const std::string& outName, const GameVersion& supportedVersion)
{
	// Vanilla common/history/ai, cultures, global and political_movements hold mostly 1836 per-tag setup. blankMod ships generated copies
	// of those (vanilla minus tag-specific statements) and we replace the folders so no other vanilla file there sneaks in.
	// common/cultures stays vanilla, we only add ours on top.
	output << "{\n";
	output << "\t\"name\" : \"Converted - " << outName << "\",\n";
	output << "\t\"id\" : \"\",\n";
	output << "\t\"version\" : \"\",\n";
	output << "\t\"picture\" : \"thumbnail.png\",\n";
	output << "\t\"supported_game_version\" : \"" << supportedVersion.toWildCard() << "\",\n"; // maxTarget from version.txt: 1.15 -> 1.15.*
	output << "\t\"short_description\" : \"Conversion from EU4: " << outName << "\",\n";
	output << "\t\"tags\" : [\"Alternative History\", \"Conversion\"],\n";
	output << "\t\"relationships\" : [],\n";
	output << "\t\"game_custom_data\" : {\n";
	output << "\t\t\"multiplayer_synchronized\" : true,\n";
	output << "\t\t\"replace_paths\" : [\n";
	output << "\t\t\t\"common/country_definitions\",\n";
	output << "\t\t\t\"common/history/ai\",\n";
	output << "\t\t\t\"common/history/buildings\",\n";
	output << "\t\t\t\"common/history/characters\",\n";
	output << "\t\t\t\"common/history/countries\",\n";
	output << "\t\t\t\"common/history/cultures\",\n";
	output << "\t\t\t\"common/history/diplomacy\",\n";
	output << "\t\t\t\"common/history/diplomatic_plays\",\n";
	output << "\t\t\t\"common/history/global\",\n";
	output << "\t\t\t\"common/history/government_setup\",\n";
	output << "\t\t\t\"common/history/governments\",\n";
	output << "\t\t\t\"common/history/lobbies\",\n";
	output << "\t\t\t\"common/history/military_deployments\",\n";
	output << "\t\t\t\"common/history/military_formations\",\n";
	output << "\t\t\t\"common/history/political_movements\",\n";
	output << "\t\t\t\"common/history/pops\",\n";
	output << "\t\t\t\"common/history/population\",\n";
	output << "\t\t\t\"common/history/power_blocs\",\n";
	output << "\t\t\t\"common/history/production_methods\",\n";
	output << "\t\t\t\"common/history/states\",\n";
	output << "\t\t\t\"common/history/trade\",\n";
	output << "\t\t\t\"common/history/treaties\",\n";
	output << "\t\t\t\"common/religions\"\n";
	output << "\t\t]\n";
	output << "\t}\n";
	output << "}\n";
}

void OUT::exportMetadataFile(const std::filesystem::path& outputName, const GameVersion& supportedVersion)
{
	std::ofstream output("output" / outputName / ".metadata/metadata.json");
	if (!output.is_open())
		throw std::runtime_error("Could not create " + outputName.string() + "/.metadata/metadata.json");
	Log(LogLevel::Info) << "<< Writing to: output/" + outputName.string() + "/.metadata/metadata.json";
	outMetadataFile(output, outputName.string(), supportedVersion);
	output.close();
}
