#include "Configuration.h"
#include "gtest/gtest.h"
#include <gmock/gmock-matchers.h>

TEST(ConfigurationTests, BrokenEU4PathThrowsException)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installationBROKE\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installation\"\n";
	const commonItems::ConverterVersion converterVersion;

	EXPECT_THROW(const auto configuration = Configuration(configurationInput, converterVersion), std::runtime_error);
}

TEST(ConfigurationTests, BrokenVic3PathThrowsException)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installation\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installationBROKE\"\n";
	const commonItems::ConverterVersion converterVersion;

	EXPECT_THROW(const auto configuration = Configuration(configurationInput, converterVersion), std::runtime_error);
}

TEST(ConfigurationTests, InstallationPathsCanBeUpdatedRetrieved)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installation\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installation\"\n"; // updated with "/game/"
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ(std::filesystem::path("TestFiles/eu4installation"), configuration.getEU4Path());
	EXPECT_EQ(std::filesystem::path("TestFiles/vic3installation/game"), configuration.getVic3Path());
}

TEST(ConfigurationTests, SaveAndDocumentsPathCanBeRetrieved)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installation\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installation\"\n";
	configurationInput << "EU4DocumentsDirectory = \"TestFiles\"\n";
	configurationInput << "SaveGame = \"C:\\autosave.eu4\"\n";
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ(std::filesystem::path("TestFiles"), configuration.getEU4DocumentsPath());
	EXPECT_EQ(std::filesystem::path("C:\\autosave.eu4"), configuration.getEU4SaveGamePath());
}

TEST(ConfigurationTests, SaveGamePathWithCyrillicIsReadAsUTF8)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installation\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installation\"\n";
	configurationInput << "SaveGame = \"C:\\Users\\\xD0\xA4\xD1\x91\xD0\xB4\xD0\xBE\xD1\x80\\autosave.eu4\"\n"; // Фёдор
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ(std::filesystem::path(u8"C:\\Users\\\u0424\u0451\u0434\u043E\u0440\\autosave.eu4"), configuration.getEU4SaveGamePath());
}

TEST(ConfigurationTests, OutputNameNormalizesSetsFromSavegameName)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installation\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installation\"\n";
#ifdef _MSC_BUILD
	configurationInput << "SaveGame = \"C:\\autosave.eu4\"\n";
#else
	configurationInput << "SaveGame = \"/autosave.eu4\"\n";
#endif
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ("autosave", configuration.getOutputName().string());
}

TEST(ConfigurationTests, OutputNameNormalizesItselfFromSavegameName)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installation\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installation\"\n";
#ifdef _MSC_BUILD
	configurationInput << "SaveGame = \"C:\\autosave - something.eu4\"\n";
#else
	configurationInput << "SaveGame = \"/autosave - something.eu4\"\n";
#endif
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ("autosave___something", configuration.getOutputName().string());
}

TEST(ConfigurationTests, OutputNameSetsFromOverrideName)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installation\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installation\"\n";
	configurationInput << "SaveGame = \"C:\\autosave.eu4\"\n";
	configurationInput << "output_name = \"ddd\"\n";
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ("ddd", configuration.getOutputName());
}

TEST(ConfigurationTests, OutputNameNormalizesItselfFromOverrideName)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installation\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installation\"\n";
	configurationInput << "SaveGame = \"C:\\autosave - something.eu4\"\n";
	configurationInput << "output_name = \"ddd - something\"\n";
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ("ddd___something", configuration.getOutputName());
}

TEST(ConfigurationTests, PlainModPathRaisesNoWarnings)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installation\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installation\"\n";
	configurationInput << "targetGameModPath = \"C:/Users/Ivan/Documents/Paradox Interactive/Victoria 3/mod\"\n";
	const commonItems::ConverterVersion converterVersion;

	std::stringstream log;
	std::streambuf* cout_buffer = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());
	const auto configuration = Configuration(configurationInput, converterVersion);
	std::cout.rdbuf(cout_buffer);

	EXPECT_EQ("C:/Users/Ivan/Documents/Paradox Interactive/Victoria 3/mod", configuration.getTargetGameModPath());
	EXPECT_THAT(log.str(), testing::Not(testing::HasSubstr("[WARNING]")));
}

TEST(ConfigurationTests, CyrillicModPathRaisesWarning)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installation\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installation\"\n";
	configurationInput << "targetGameModPath = \"C:/Users/\xD0\x98\xD0\xB2\xD0\xB0\xD0\xBD/Documents/Paradox Interactive/Victoria 3/mod\"\n"; // Иван
	const commonItems::ConverterVersion converterVersion;

	std::stringstream log;
	std::streambuf* cout_buffer = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());
	const auto configuration = Configuration(configurationInput, converterVersion);
	std::cout.rdbuf(cout_buffer);

	EXPECT_THAT(log.str(), testing::HasSubstr("has non-English characters in it. Victoria 3 may not load the converted mod from there."));
	EXPECT_THAT(log.str(), testing::Not(testing::HasSubstr("is in OneDrive")));
}

TEST(ConfigurationTests, OneDriveModPathRaisesWarning)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installation\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installation\"\n";
	configurationInput << "targetGameModPath = \"C:/Users/Ivan/OneDrive/Documents/Paradox Interactive/Victoria 3/mod\"\n";
	const commonItems::ConverterVersion converterVersion;

	std::stringstream log;
	std::streambuf* cout_buffer = std::cout.rdbuf();
	std::cout.rdbuf(log.rdbuf());
	const auto configuration = Configuration(configurationInput, converterVersion);
	std::cout.rdbuf(cout_buffer);

	EXPECT_THAT(log.str(), testing::HasSubstr("is in OneDrive. Victoria 3 may not load the converted mod from there."));
	EXPECT_THAT(log.str(), testing::Not(testing::HasSubstr("non-English characters")));
}

TEST(ConfigurationTests, EconomyDefaultsToDevPush)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installation\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installation\"\n";
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ(Configuration::ECONOMY::DevPush, configuration.configBlock.economy);
}

TEST(ConfigurationTests, EconomyCanBeSetToVanilla)
{
	std::stringstream configurationInput;
	configurationInput << "EU4directory = \"TestFiles/eu4installation\"\n";
	configurationInput << "Vic3directory = \"TestFiles/vic3installation\"\n";
	configurationInput << "economy = \"4\"\n";
	const commonItems::ConverterVersion converterVersion;
	const auto configuration = Configuration(configurationInput, converterVersion);

	EXPECT_EQ(Configuration::ECONOMY::Vanilla, configuration.configBlock.economy);
}
