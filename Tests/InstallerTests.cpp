#include <catch2/catch_test_macros.hpp>

#include <juce_core/juce_core.h>

TEST_CASE("the installer packages 1200 samples and 100 presets", "[installer]")
{
    const auto script = juce::File{ATD_TEST_INSTALLER_SCRIPT}.loadFileAsString();
    REQUIRE(script.contains(R"(Source: "..\build\release\Content\Samples\*")"));
    REQUIRE(script.contains(R"(Source: "..\Presets\*")"));
    REQUIRE_FALSE(script.contains("{userdocs}"));
    REQUIRE(script.contains("AppId={{B7E4C1D9-3A5F-4E28-9C6B-1F0D8A2E7B43}"));

    const juce::File samples{ATD_TEST_CONTENT_DIR};
    const juce::File presets{ATD_TEST_PRESET_DIR};
    REQUIRE(samples.findChildFiles(juce::File::findFiles, true, "*.wav").size() == 1200);
    REQUIRE(presets.findChildFiles(juce::File::findFiles, true, "*.preset").size() == 100);
}
