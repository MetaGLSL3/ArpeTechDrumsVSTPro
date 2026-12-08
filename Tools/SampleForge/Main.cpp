#include "Core/Product.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

int main(int argumentCount, char* arguments[])
{
    if (argumentCount != 2)
    {
        std::cerr << "usage: ATDSampleForge <outputDirectory>\n";
        return EXIT_FAILURE;
    }

    const std::filesystem::path outputDirectory{arguments[1]};
    std::error_code error;
    std::filesystem::create_directories(outputDirectory, error);

    std::ofstream catalog{outputDirectory / "catalog.json", std::ios::binary};
    catalog << ATD::emptyCatalogJson() << '\n';
    catalog.close();

    return catalog ? EXIT_SUCCESS : EXIT_FAILURE;
}
