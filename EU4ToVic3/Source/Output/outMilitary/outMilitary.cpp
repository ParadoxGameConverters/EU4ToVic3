#include "outMilitary.h"
#include "CommonFunctions.h"
#include <fstream>

void OUT::outMilitaryFormations(std::ostream& output, const std::map<std::string, std::vector<V3::MilitaryFormation>>& formations)
{
	output << "MILITARY_FORMATIONS = {\n";
	for (const auto& [tag, countryFormations]: formations)
	{
		// Vic3 kills landless countries before history runs, so we ask first.
		output << "\tc:" << tag << " ?= {\n";
		for (const auto& formation: countryFormations)
		{
			output << "\t\tcreate_military_formation = {\n";
			output << "\t\t\ttype = " << (formation.fleet ? "fleet" : "army") << "\n";
			output << "\t\t\thq_region = sr:" << formation.hqRegion << "\n";
			for (const auto& unit: formation.combatUnits)
			{
				output << "\t\t\tcombat_unit = {\n";
				output << "\t\t\t\ttype = unit_type:" << unit.type << "\n";
				if (unit.conscript)
					output << "\t\t\t\tservice_type = conscript\n";
				output << "\t\t\t\tstate_region = s:" << unit.stateName << "\n";
				output << "\t\t\t\tcount = " << unit.count << "\n";
				output << "\t\t\t}\n";
			}
			for (const auto& [type, count]: formation.ships)
			{
				output << "\t\t\tship = {\n";
				output << "\t\t\t\ttype = ship_type:" << type << "\n";
				output << "\t\t\t\tcount = " << count << "\n";
				output << "\t\t\t}\n";
			}
			output << "\t\t}\n";
		}
		output << "\t}\n";
	}
	output << "}\n";
}

void OUT::exportMilitaryFormations(const std::filesystem::path& outputName, const std::map<std::string, std::vector<V3::MilitaryFormation>>& formations)
{
	std::filesystem::create_directories("output" / outputName / "common/history/military_formations");
	std::ofstream output("output" / outputName / "common/history/military_formations/99_converted_military_formations.txt");
	if (!output.is_open())
		throw std::runtime_error("Could not create " + outputName.string() + "/common/history/military_formations/99_converted_military_formations.txt");

	output << commonItems::utf8BOM;
	outMilitaryFormations(output, formations);
	output.close();
}
