#ifndef OUT_METADATA_FILE_H
#define OUT_METADATA_FILE_H
#include "GameVersion.h"
#include <filesystem>
#include <ostream>
#include <string>

namespace OUT
{
void outMetadataFile(std::ostream& output, const std::string& outName, const GameVersion& supportedVersion);
void exportMetadataFile(const std::filesystem::path& outputName, const GameVersion& supportedVersion);

} // namespace OUT

#endif // OUT_METADATA_FILE_H