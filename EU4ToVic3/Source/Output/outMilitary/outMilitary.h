#ifndef OUT_MILITARY_H
#define OUT_MILITARY_H
#include "MilitaryManager/MilitaryManager.h"
#include <filesystem>
#include <map>
#include <ostream>
#include <string>
#include <vector>

namespace OUT
{
void outMilitaryFormations(std::ostream& output, const std::map<std::string, std::vector<V3::MilitaryFormation>>& formations);
void exportMilitaryFormations(const std::filesystem::path& outputName, const std::map<std::string, std::vector<V3::MilitaryFormation>>& formations);
} // namespace OUT

#endif // OUT_MILITARY_H
