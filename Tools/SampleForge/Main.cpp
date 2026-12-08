#include "Core/Forge/Forge.h"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string_view>
#include <thread>
#include <vector>

namespace
{
namespace fs = std::filesystem;

bool writeFile(const fs::path& path, const void* data, std::size_t size)
{
    std::ofstream stream{path, std::ios::binary};
    stream.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
    stream.close();
    return static_cast<bool>(stream);
}

bool forgeLibrary(const fs::path& output)
{
    const auto specs = ATD::Forge::buildCatalog();
    for (const auto& spec : specs)
        fs::create_directories(output / ATD::Forge::categoryInfo(spec.category).folder);

    std::atomic<std::size_t> next{0};
    std::atomic<bool> succeeded{true};
    const auto work = [&]
    {
        for (auto index = next.fetch_add(1); index < specs.size(); index = next.fetch_add(1))
        {
            const auto& spec = specs[index];
            const auto bytes = ATD::Forge::encodeWav(ATD::Forge::renderSound(spec));
            const auto path = output / ATD::Forge::categoryInfo(spec.category).folder / ATD::Forge::soundFileName(spec);
            if (!writeFile(path, bytes.data(), bytes.size()))
                succeeded = false;
        }
    };
    {
        std::vector<std::jthread> workers;
        for (unsigned i = 0; i < std::max(1U, std::thread::hardware_concurrency()); ++i)
            workers.emplace_back(work);
    }

    const auto catalog = ATD::Forge::catalogJson(specs);
    return succeeded && writeFile(output / "catalog.json", catalog.data(), catalog.size());
}
}

int main(int argumentCount, char* arguments[])
{
    if (argumentCount == 3 && std::string_view{arguments[1]} == "--list")
    {
        const auto list = ATD::Forge::soundListMarkdown(ATD::Forge::buildCatalog());
        return writeFile(arguments[2], list.data(), list.size()) ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    if (argumentCount != 2)
    {
        std::cerr << "usage: ATDSampleForge <outputDirectory> | --list <file>\n";
        return EXIT_FAILURE;
    }
    return forgeLibrary(arguments[1]) ? EXIT_SUCCESS : EXIT_FAILURE;
}
