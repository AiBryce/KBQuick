#pragma once
#include <string>
#include <filesystem>

class DocumentLoader
{
public:
    static std::string Load(const std::filesystem::path &path);

    static bool Exists(const std::filesystem::path &path);
};
