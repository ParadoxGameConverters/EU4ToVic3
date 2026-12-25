#include "Loaders/HarborLoader/HarborLoader.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

TEST(V3World_HarborLoaderTests, harborProvincesCanBeLoaded)
{
	// The layout of Vic3 1.15's naval_network.txt.
	std::stringstream input;
	input << "nodes={ {\n";
	input << "province=x26CAFC x=2564 y=75 type=sea\t} {\n";
	input << "province=x0a1b2c x=2600 y=80 type=harbor\t} {\n";
	input << "province=x0A1B2C x=2601 y=81 type=harbor\t} {\n"; // a second harbor node in the same province.
	input << "province=x3D4E5F x=2610 y=90 type=sea_from_spline\t} {\n";
	input << "province=x445566 x=2620 y=95 type=harbor\t} }\n";
	input << "connections={ {\n";
	input << "from=0 to=1 \t} }\n";
	V3::HarborLoader harborLoader;
	harborLoader.loadHarbors(input);

	EXPECT_THAT(harborLoader.getHarborProvinces(), testing::UnorderedElementsAre("x0A1B2C", "x445566"));
}
