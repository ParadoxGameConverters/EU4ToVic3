#ifndef OUT_METADATA_FILE_H
#define OUT_METADATA_FILE_H
#include <filesystem>
#include <ostream>
#include <string>

namespace OUT
{
void outMetadataFile(std::ostream& output, const std::string& outName);
void exportMetadataFile(const std::filesystem::path& outputName);

} // namespace OUT

#endif // OUT_METADATA_FILE_H