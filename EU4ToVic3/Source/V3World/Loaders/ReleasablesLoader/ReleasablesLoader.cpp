#include "ReleasablesLoader.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"

void V3::ReleasablesLoader::loadReleasables(const commonItems::ModFilesystem& modFS)
{
	Log(LogLevel::Info) << "-> Loading releasable countries.";
	registerKeys();
	for (const auto& fileName: modFS.GetAllFilesInFolder("common/country_creation"))
		if (fileName.extension() == ".txt")
			parseFile(fileName);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> " << releasables.size() << " releasable countries loaded.";
}

void V3::ReleasablesLoader::loadReleasables(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void V3::ReleasablesLoader::registerKeys()
{
	registerRegex(commonItems::catchallRegex, [this](const std::string& key, std::istream& theStream) {
		commonItems::ignoreItem(key, theStream);
		releasables.emplace(key.substr(key.rfind(':') + 1)); // REPLACE_OR_CREATE:ICL is still ICL.
	});
}
