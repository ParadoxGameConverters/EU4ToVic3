#include "HarborLoader.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <algorithm>

void V3::HarborLoader::loadHarbors(const commonItems::ModFilesystem& modFS)
{
	const auto& filePath = modFS.GetActualFileLocation("common/travel_network/naval_network.txt");
	if (!filePath)
	{
		Log(LogLevel::Warning) << "Vic3 has no common/travel_network/naval_network.txt. We know of no harbors.";
		return;
	}
	registerKeys();
	parseFile(*filePath);
	clearRegisteredKeywords();
	nodeParser.clearRegisteredKeywords();
	Log(LogLevel::Info) << "<> " << harborProvinces.size() << " harbor provinces loaded.";
}

void V3::HarborLoader::loadHarbors(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
	nodeParser.clearRegisteredKeywords();
}

void V3::HarborLoader::registerKeys()
{
	registerKeyword("nodes", [this](std::istream& theStream) {
		for (const auto& blob: commonItems::blobList(theStream).getBlobs())
		{
			auto blobStream = std::stringstream(blob);
			nodeParser.parseStream(blobStream);
			if (nodeType == "harbor" && nodeProvince.size() == 7)
			{
				std::ranges::transform(nodeProvince, nodeProvince.begin(), ::toupper);
				harborProvinces.emplace("x" + nodeProvince.substr(1));
			}
			nodeProvince.clear(); // for the next node, which may lack either.
			nodeType.clear();
		}
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);

	nodeParser.registerKeyword("province", [this](std::istream& theStream) {
		nodeProvince = commonItems::getString(theStream);
	});
	nodeParser.registerKeyword("type", [this](std::istream& theStream) {
		nodeType = commonItems::getString(theStream);
	});
	nodeParser.registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
