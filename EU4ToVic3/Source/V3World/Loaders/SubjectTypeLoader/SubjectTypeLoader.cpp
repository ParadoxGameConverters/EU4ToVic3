#include "SubjectTypeLoader.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"

namespace
{
const std::string subjectTypePrefix = "subject_type_";
}

void V3::SubjectTypeLoader::loadSubjectTypes(const commonItems::ModFilesystem& modFS)
{
	Log(LogLevel::Info) << "-> Loading subject types.";
	registerKeys();
	for (const auto& fileName: modFS.GetAllFilesInFolder("common/subject_types"))
		if (fileName.extension() == ".txt")
			parseFile(fileName);
	clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> Loaded " << subjectTypes.size() << " subject types.";
}

void V3::SubjectTypeLoader::loadSubjectTypes(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void V3::SubjectTypeLoader::registerKeys()
{
	registerRegex(commonItems::catchallRegex, [this](const std::string& name, std::istream& theStream) {
		commonItems::ignoreItem(name, theStream);
		if (name.starts_with(subjectTypePrefix))
			subjectTypes.emplace(name.substr(subjectTypePrefix.size()));
	});
}
